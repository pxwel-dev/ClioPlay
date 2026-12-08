"""Dependency-light tests for the parallel CI supervisor."""
from contextlib import redirect_stdout
import io
from pathlib import Path
import sys
import tempfile
import time
import unittest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/'tools'))
from ci_parallel import Task, run_tasks


class ParallelCI(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='ci-pool-test-')
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)

    def task(self, name, *snippets):
        return Task(name, self.root/name, self.root,
                    tuple((sys.executable, '-c', snippet) for snippet in snippets))

    def run_quiet(self, tasks, jobs=2, **kw):
        with redirect_stdout(io.StringIO()):
            return run_tasks(tasks, jobs, 'test', **kw)

    def test_order_and_private_temporary_files(self):
        snippet = ('import os, pathlib, time; '
                   'p=pathlib.Path(os.environ["TMPDIR"])/"same-name"; '
                   'assert not p.exists(); p.write_text("ok"); time.sleep(.08); '
                   'assert p.read_text()=="ok"; print(p)')
        tasks = [self.task(str(i), snippet) for i in range(4)]
        results = self.run_quiet(tasks)
        self.assertEqual([r.name for r in results], ['0','1','2','3'])
        self.assertTrue(all(r.status == 'PASS' for r in results))
        self.assertEqual(len(list(self.root.glob('*/tmp/same-name'))), 4)
        self.assertTrue(all(str(t.directory/'tmp/same-name') in r.log for t,r in zip(tasks,results)))

    def test_failed_command_never_executes_followup(self):
        task = self.task('compile', 'raise SystemExit(3)',
                         'from pathlib import Path; Path("unexpected").touch()')
        with self.assertRaisesRegex(RuntimeError, 'compile'):
            self.run_quiet([task])
        self.assertFalse((self.root/'unexpected').exists())
        self.assertIn('status 3', (task.directory/'task.log').read_text())

    def test_fail_fast_cancels_running_child(self):
        fail = self.task('failed', 'import time; time.sleep(.15); raise SystemExit(7)')
        slow = self.task('slow', 'import time; time.sleep(20); print("unexpected completion")')
        start = time.monotonic()
        with self.assertRaisesRegex(RuntimeError, 'failed'):
            self.run_quiet([fail,slow])
        self.assertLess(time.monotonic()-start, 10)
        if (slow.directory/'task.log').exists():
            self.assertNotIn('\nunexpected completion\n', (slow.directory/'task.log').read_text())

    def test_keep_going_runs_remaining_tasks(self):
        with self.assertRaises(RuntimeError):
            self.run_quiet([self.task('fail', 'raise SystemExit(1)'), self.task('pass', 'print("finished")')],
                           jobs=1, keep_going=True)
        self.assertIn('\nfinished\n', (self.root/'pass/task.log').read_text())

    def test_timeout_and_duplicate_roots(self):
        with self.assertRaisesRegex(RuntimeError, 'timeout'):
            self.run_quiet([self.task('timeout', 'import time; time.sleep(20)')], timeout=.15)
        self.assertIn('timed out', (self.root/'timeout/task.log').read_text())
        task = self.task('duplicate', 'pass')
        with self.assertRaisesRegex(ValueError, 'disjoint'):
            self.run_quiet([task,task])


if __name__ == '__main__':
    unittest.main()
