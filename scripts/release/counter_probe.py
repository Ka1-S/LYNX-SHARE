#!/usr/bin/env python3
"""Does this machine count a program's instructions? (round 192d) The gates that compare instructions say "no instruction
counter" on GitHub's machines, but no log said why. This asks the kernel the way platform::ThreadInstructions does (this
thread, user mode only) and prints one line: the answer, errno, kernel.perf_event_paranoid and the processor. Linux only."""
import ctypes
import os
import platform
import struct


def text(path, pick=lambda s: s.strip()):
    try:
        with open(path) as f:
            return pick(f.read())
    except OSError:
        return "?"


def main():
    number = {"x86_64": 298, "aarch64": 241}.get(platform.machine())
    if platform.system() != "Linux" or number is None:
        print("instruction counter: not asked on " + platform.system() + " " + platform.machine())
        return
    # struct perf_event_attr: type HARDWARE 0, size 112, config INSTRUCTIONS 1, then flags: exclude_kernel (bit 5), exclude_hv (6)
    attr = ctypes.create_string_buffer(struct.pack("<IIQQQQQ", 0, 112, 1, 0, 0, 0, 1 << 5 | 1 << 6).ljust(112, b"\0"), 112)
    libc = ctypes.CDLL(None, use_errno=True)
    fd = libc.syscall(ctypes.c_long(number), attr, ctypes.c_int(0), ctypes.c_int(-1), ctypes.c_int(-1), ctypes.c_ulong(0))
    error = ctypes.get_errno()
    count = 0
    if fd >= 0:
        sum(range(100000))
        count = struct.unpack("<Q", os.read(fd, 8))[0]
        os.close(fd)
    said = "yes (%d instructions in a short loop)" % count if count else "no (%s)" % (os.strerror(error) if fd < 0 else "it opens but stays at 0")
    print("instruction counter: %s; perf_event_paranoid %s; %s" % (
        said, text("/proc/sys/kernel/perf_event_paranoid"),
        text("/proc/cpuinfo", lambda s: next((x.split(":")[1].strip() for x in s.splitlines() if x.startswith("model name")), "?"))))


if __name__ == "__main__":
    main()
