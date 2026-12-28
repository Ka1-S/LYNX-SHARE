#!/usr/bin/env python3
"""Round 192b, for deadmount192b.py (Linux, FUSE, fusepy): a folder shown through a mount that stops answering, as a server that is gone.

  python3 hangfs192b.py <real folder> <mount point> <switch file>

While the switch file says "all", no request is answered; "write": none that writes, flushes or renames;
"slow": each takes 0.3 s longer, "slow 3": 3 s. Anything else: as the real folder."""
import os, sys, time

try:
    from fuse import FUSE, FuseOSError, Operations
except ImportError:  # (Debian and Ubuntu name it so)
    from fusepy import FUSE, FuseOSError, Operations

root, mount, switch = os.path.abspath(sys.argv[1]), sys.argv[2], sys.argv[3]
WRITES = {"write", "flush", "fsync", "release", "rename", "fsyncdir"}


def wait(op):
    while True:
        try:
            now = open(switch).read().strip()
        except OSError:
            return
        if now.startswith("slow"):
            return time.sleep(float(now[4:] or 0.3))
        if now != "all" and not (now == "write" and op in WRITES):
            return
        time.sleep(0.1)


class Folder(Operations):
    def __call__(self, op, path, *args):
        wait(op)
        if not hasattr(self, op):
            raise FuseOSError(38)
        try:
            return getattr(self, op)(root + path, *args)
        except OSError as e:
            raise FuseOSError(e.errno)

    def access(self, p, mode):
        if not os.access(p, mode):
            raise FuseOSError(13)

    def getattr(self, p, fh=None):
        s = os.lstat(p)
        return {k: getattr(s, k) for k in ("st_atime", "st_ctime", "st_gid", "st_mode", "st_mtime", "st_nlink", "st_size", "st_uid")}

    def readdir(self, p, fh):
        return [".", ".."] + os.listdir(p)

    def statfs(self, p):
        s = os.statvfs(p)
        return {k: getattr(s, k) for k in ("f_bavail", "f_bfree", "f_blocks", "f_bsize", "f_favail", "f_ffree", "f_files", "f_flag", "f_frsize", "f_namemax")}

    def create(self, p, mode, fi=None):
        return os.open(p, os.O_RDWR | os.O_CREAT | os.O_TRUNC, mode)

    def open(self, p, flags):
        return os.open(p, flags)

    def read(self, p, size, offset, fh):
        return os.pread(fh, size, offset)

    def write(self, p, data, offset, fh):
        return os.pwrite(fh, data, offset)

    def truncate(self, p, length, fh=None):
        os.truncate(p, length)

    def flush(self, p, fh):
        return 0

    def fsync(self, p, datasync, fh):
        return os.fsync(fh)

    def fsyncdir(self, p, datasync, fh):
        return 0

    def release(self, p, fh):
        return os.close(fh)

    def rename(self, a, b):
        return os.rename(a, root + b)

    def unlink(self, p):
        return os.unlink(p)

    def mkdir(self, p, mode):
        return os.mkdir(p, mode)

    def rmdir(self, p):
        return os.rmdir(p)

    def chmod(self, p, mode):
        return os.chmod(p, mode)

    def chown(self, p, uid, gid):
        return 0

    def utimens(self, p, times=None):
        return os.utime(p, times)


FUSE(Folder(), mount, foreground=True, nothreads=False)
