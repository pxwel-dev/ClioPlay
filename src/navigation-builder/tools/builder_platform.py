"""Host-specific helpers shared by the navigation builders."""
from contextlib import contextmanager
import errno
import shutil
import sys
import time


def osmium_path():
    path = shutil.which("osmium")
    # Windows PATHEXT often supplies .EXE. Osmium dispatches on argv[0]
    # and expects the lowercase suffix. Preserve the path to the selected tool.
    if sys.platform == "win32" and path and path.lower().endswith(".exe"):
        return path[:-4] + ".exe"
    return path


@contextmanager
def cache_lock(path):
    """Serialize coastline downloads and extraction across builder processes."""
    with path.open("a+b") as lock:
        if sys.platform != "win32":
            import fcntl
            fcntl.flock(lock, fcntl.LOCK_EX)
            yield
            return

        import msvcrt
        # Windows permits locking beyond EOF. Use a fixed byte even if an
        # older cache already has a lock file. LK_LOCK gives up after 10s.
        lock.seek(0)
        while True:
            try:
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
                break
            except OSError as exc:
                if exc.errno not in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
                    raise
                time.sleep(0.25)
        try:
            yield
        finally:
            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_UNLCK, 1)
