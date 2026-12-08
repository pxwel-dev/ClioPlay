"""Bounded parallel preview work; only the parent publishes output files."""
import argparse
from concurrent.futures import ProcessPoolExecutor, as_completed
import multiprocessing as mp
import os
from pathlib import Path
import subprocess
import sys
import time


def nonnegative(value):
    try:
        n = int(value)
    except ValueError:
        raise argparse.ArgumentTypeError('expected a non-negative integer') from None
    if n < 0:
        raise argparse.ArgumentTypeError('expected a non-negative integer')
    return n


def job_option(parser, default=0):
    parser.add_argument('-j', '--jobs', type=nonnegative, default=default,
                        help='parallel worker limit (0 = automatic, 1 = serial)')


def available_memory():
    # Physical memory is a coarse budget, not a measurement of available RAM.
    if sys.platform == 'darwin':
        try:
            return int(subprocess.check_output(['sysctl', '-n', 'hw.memsize'], text=True).strip())
        except (OSError, ValueError, subprocess.CalledProcessError):
            return None
    try:
        return os.sysconf('SC_PHYS_PAGES') * os.sysconf('SC_PAGE_SIZE')
    except (OSError, ValueError, AttributeError):
        return None


def worker_count(requested, tasks):
    if not tasks:
        return 0
    cpu = (getattr(os, 'process_cpu_count', os.cpu_count)() or 1)
    memory = available_memory() if requested == 0 else None
    auto = min(cpu, 6, max(1, memory // (2 * 1024**3))) if memory else min(cpu, 4)
    return max(1, min(tasks, requested or auto))


def split_work(items, workers):
    """Contiguous balanced shards, retaining nearby scene/route cache locality."""
    if not items:
        return []
    workers = max(1, min(workers, len(items)))
    return [items[i * len(items) // workers:(i + 1) * len(items) // workers]
            for i in range(workers)]


def process_map(function, items, jobs, label):
    """Spawn-safe workers; arguments are paths/metadata, never pixel arrays."""
    items = list(items)
    workers = worker_count(jobs, len(items))
    if not workers:
        return []
    print(f'{label}: {len(items)} tasks, {workers} worker(s)', flush=True)
    start = time.monotonic()
    if workers == 1:
        result = [function(item) for item in items]
    else:
        # Spawn avoids forking an already-initialised macOS runtime.
        result = [None] * len(items)
        with ProcessPoolExecutor(max_workers=workers, mp_context=mp.get_context('spawn')) as pool:
            futures = {pool.submit(function, item): i for i, item in enumerate(items)}
            try:
                for done, future in enumerate(as_completed(futures), 1):
                    result[futures[future]] = future.result()
                    if done == len(items) or done % max(1, len(items)//20) == 0:
                        print(f'  {label}: {done}/{len(items)}', flush=True)
            except BaseException:
                for future in futures:
                    future.cancel()
                raise
    print(f'{label}: finished in {time.monotonic()-start:.1f}s', flush=True)
    return result


def run_native(commands, label, timeout=900):
    """Run all disjoint native shards concurrently, with private cwd/logs.

    commands: [(argv, cwd, log_path, task_count), ...]. Kill unfinished children
    on failure/interrupt and wait before the caller removes temporary files.
    """
    if not commands:
        return []
    start = time.monotonic()
    active = []
    logs = [None] * len(commands)
    last_progress = 0.0
    last_count = -1
    print(f'{label}: {sum(c[3] for c in commands)} tasks, {len(commands)} native worker(s)', flush=True)
    try:
        for i, (argv, cwd, log, count) in enumerate(commands):
            with Path(log).open('wb') as stream:
                process = subprocess.Popen(list(map(str, argv)), cwd=cwd, stdout=stream,
                                           stderr=subprocess.STDOUT)
            active.append((i, process, time.monotonic()))
        while active:
            for i, p, launched in list(active):
                status = p.poll()
                if status is None:
                    if time.monotonic() - launched > timeout:
                        raise TimeoutError(f'{label} worker {i+1} timed out after {timeout}s')
                    continue
                log = Path(commands[i][2]).read_text(errors='replace')
                if status:
                    raise RuntimeError(f'{label} worker {i+1} failed ({status}):\n{log[-5000:]}')
                logs[i] = log
                active.remove((i, p, launched))
                print(f'  {label}: worker {i+1}/{len(commands)} complete ({commands[i][3]} tasks)', flush=True)
            if active:
                now = time.monotonic()
                if now - last_progress >= 2:
                    count = 0
                    for i, (_, _, log, total) in enumerate(commands):
                        if logs[i] is not None:
                            count += total
                        elif Path(log).is_file():
                            lines = Path(log).read_text(errors='replace').splitlines()
                            count += min(total, sum(line.startswith(('day ', 'night ', 'story ')) for line in lines))
                    if count != last_count:
                        print(f'  {label}: {count}/{sum(c[3] for c in commands)} tasks', flush=True)
                        last_count = count
                    last_progress = now
                time.sleep(.15)
    finally:
        for _, p, _ in active:
            if p.poll() is None:
                p.terminate()
        for _, p, _ in active:
            try:
                p.wait(timeout=3)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()
    print(f'{label}: finished in {time.monotonic()-start:.1f}s', flush=True)
    return logs
