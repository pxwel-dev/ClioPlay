"""Bounded CI subprocess concurrency with isolated test roots and grouped logs.

Threads only supervise independent compiler/test processes; no CPU-heavy
Python work is shared between threads. POSIX process groups permit cleanup of
compiler and test descendants on failure, timeout or Ctrl-C.
"""
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
import os
from pathlib import Path
import shlex
import signal
import subprocess
import threading
import time

from preview_parallel import worker_count


@dataclass(frozen=True)
class Task:
    name: str
    directory: Path
    cwd: Path
    commands: tuple


@dataclass(frozen=True)
class Result:
    name: str
    status: str
    seconds: float
    log: str


def stop_group(process):
    """Best-effort group cleanup; always try to reap the owned child.

    macOS can report EPERM rather than ESRCH when a group is disappearing.
    A denied group signal must not mask the failed test or recursively enter
    cleanup. If the owned child is still alive, signal it directly instead.
    Return diagnostics; callers retain the original command result.
    """
    warnings = []

    def send(sig):
        try:
            os.killpg(process.pid, sig)
            return
        except ProcessLookupError:
            pass
        except OSError as exc:
            warnings.append(f"group {process.pid} {sig.name}: {exc}")
        # poll() may reap an already finished leader. Never signal a stale PID.
        if process.poll() is None:
            try:
                process.send_signal(sig)
            except ProcessLookupError:
                pass
            except OSError as exc:
                warnings.append(f"child {process.pid} {sig.name}: {exc}")

    send(signal.SIGTERM)
    try:
        process.wait(timeout=2)
    except subprocess.TimeoutExpired:
        pass
    # A compiler helper may outlive the leader; still attempt group cleanup.
    send(signal.SIGKILL)
    try:
        process.wait(timeout=2)
    except subprocess.TimeoutExpired:
        warnings.append(f"child {process.pid} did not exit after SIGKILL")
    return warnings


def execute(task, stop, timeout=0):
    start = time.monotonic()
    task.directory.mkdir(parents=True, exist_ok=True)
    # Isolate temp files produced by the compiler, Python tests and tools.
    scratch = task.directory / 'tmp'
    scratch.mkdir(exist_ok=True)
    env = {**os.environ, 'TMPDIR': str(scratch), 'TMP': str(scratch), 'TEMP': str(scratch)}
    log = task.directory / 'task.log'
    status = 'PASS'
    with log.open('w', encoding='utf-8') as stream:
        for command in task.commands:
            if stop.is_set():
                status = 'CANCELLED'
                break
            argv = list(map(str, command))
            stream.write('$ ' + shlex.join(argv) + '\n'); stream.flush()
            process = None
            try:
                process = subprocess.Popen(argv, cwd=task.cwd, env=env, stdout=stream,
                                           stderr=subprocess.STDOUT, start_new_session=True)
                launched = time.monotonic()
                while True:
                    code = process.poll()
                    if code is not None:
                        if code:
                            status = 'FAIL'
                            stream.write(f'\nCommand exited with status {code}\n')
                        break
                    if stop.is_set():
                        status = 'CANCELLED'
                        break
                    if timeout and time.monotonic() - launched >= timeout:
                        status = 'FAIL'
                        stream.write(f'\nCommand timed out after {timeout:g}s\n'); stream.flush()
                        break
                    stop.wait(.05)
                if status != 'PASS':
                    break
            except BaseException as exc:
                status = 'FAIL'
                stream.write(f'\n{type(exc).__name__}: {exc}\n')
            finally:
                if process is not None and status != 'PASS':
                    for warning in stop_group(process):
                        stream.write(f'\nCleanup warning: {warning}\n')
                    if process.poll() is None:
                        status = 'FAIL'
                        stream.write('\nCleanup failed: owned subprocess still running\n')
            if status != 'PASS':
                break
    return Result(task.name, status, time.monotonic()-start, log.read_text(errors='replace'))


def run_tasks(tasks, jobs, label, *, verbose=False, keep_going=False, timeout=0):
    """Return ordered results; propagate failures after cancelling/reaping peers."""
    tasks = list(tasks)
    workers = worker_count(jobs, len(tasks))
    if not tasks:
        return []
    if len({t.directory for t in tasks}) != len(tasks):
        raise ValueError('CI tasks must have disjoint working roots')
    stop = threading.Event()
    results = [None] * len(tasks)
    print(f'{label}: {len(tasks)} checks, {workers} worker(s)', flush=True)
    started = time.monotonic()
    failed = False
    # Keep the 1-worker path in the same scheduler so logging, isolation and
    # cancellation semantics are identical to the parallel path.
    pool = ThreadPoolExecutor(max_workers=workers)
    futures = {}
    try:
        futures = {pool.submit(execute, task, stop, timeout): i for i, task in enumerate(tasks)}
        done = 0
        for future in as_completed(futures):
            if future.cancelled():
                continue
            i = futures[future]
            result = future.result()
            results[i] = result
            done += 1
            print(f'  [{done}/{len(tasks)}] {result.status:9} {result.name} ({result.seconds:.1f}s)', flush=True)
            if verbose or result.status == 'FAIL' or 'Cleanup warning:' in result.log:
                print(f'--- {result.name} ---\n{result.log.rstrip()}\n--- end {result.name} ---', flush=True)
            if result.status == 'FAIL':
                failed = True
                if not keep_going:
                    stop.set()
                    for pending in futures:
                        pending.cancel()
    except BaseException:
        stop.set()
        for pending in futures:
            pending.cancel()
        raise
    finally:
        pool.shutdown(wait=True, cancel_futures=True)
    passed = sum(r is not None and r.status == 'PASS' for r in results)
    failures = [r.name for r in results if r is not None and r.status == 'FAIL']
    print(f'{label}: {passed}/{len(tasks)} passed in {time.monotonic()-started:.1f}s', flush=True)
    if failed or passed != len(tasks):
        raise RuntimeError(f'{label} failed: {", ".join(failures) or "cancelled"}; '
                           f'{len(tasks)-passed-len(failures)} cancelled/not run')
    return results
