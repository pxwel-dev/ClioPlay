"""No maps, Pillow, native application or network required for these checks."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[1]/'tools'
sys.path.insert(0, str(TOOLS if TOOLS.is_dir() else Path(__file__).resolve().parent))
from preview_parallel import worker_count, split_work, process_map, run_native, nonnegative


def square(n):
    return n*n


def fail(n):
    if n == 2:
        raise ValueError('test worker failure')
    return n


class PreviewParallelTests(unittest.TestCase):
    def test_worker_limit(self):
        with patch('preview_parallel.available_memory', return_value=8*1024**3):
            self.assertLessEqual(worker_count(0, 100), 4)
        self.assertEqual(worker_count(8, 2),2)
        self.assertEqual(worker_count(1, 100),1)
        self.assertEqual(worker_count(0, 0),0)
        with self.assertRaises(Exception): nonnegative('-1')

    def test_shards_cover_work_once_in_order(self):
        for n in range(1, 50):
            for workers in range(1, 12):
                tasks=list(range(n));shards=split_work(tasks,workers)
                self.assertEqual([v for group in shards for v in group],tasks)
                self.assertTrue(all(shards))
                self.assertLessEqual(max(map(len,shards))-min(map(len,shards)),1)

    def test_process_pool_and_serial_order(self):
        tasks=list(range(16))
        self.assertEqual(process_map(square,tasks,2,'Test multiprocessing'),
                         process_map(square,tasks,1,'Test serial'))
        with self.assertRaisesRegex(ValueError,'test worker failure'):
            process_map(fail,tasks,2,'Test failure')

    def test_native_shared_program_private_cwd(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d);program=root/'fake_native.py'
            program.write_text('from pathlib import Path\nimport sys\n'
                'p=Path("host/state");p.write_text(sys.argv[1]);print("day "+p.read_text())\n')
            commands=[]
            for i in range(3):
                cwd=root/str(i);(cwd/'host').mkdir(parents=True)
                commands.append(([sys.executable,program,str(i)],cwd,cwd/'log',1))
            logs=run_native(commands,'Test native isolation',timeout=10)
            self.assertEqual(logs,[f'day {i}\n' for i in range(3)])
            self.assertEqual([(root/str(i)/'host/state').read_text() for i in range(3)],['0','1','2'])

    def test_native_failure_and_timeout(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            with self.assertRaisesRegex(RuntimeError,'failed'):
                run_native([([sys.executable,'-c','raise SystemExit(4)'],root,root/'log',1)],'Test failure',timeout=5)
            with self.assertRaises(TimeoutError):
                run_native([([sys.executable,'-c','import time; time.sleep(60)'],root,root/'log2',1)],'Test timeout',timeout=.2)

if __name__=='__main__':
    unittest.main()
