#!/usr/bin/env python3
"""Round 192e (issue #493), throw-away: how quickly LYNX's message thread answers, from outside.
  probe.py <hwnd> <out.txt> <stop file>
Every 5 ms SendMessageTimeoutW(hwnd, WM_NULL, SMTO_NORMAL, 10 s); one line per call: "<perf_counter at send> <round trip ms> <ok>".
(time.perf_counter is QueryPerformanceCounter on Windows: the same clock in every process.)"""
import ctypes as C, ctypes.wintypes as W, os, sys, time

hwnd, out, stop = int(sys.argv[1]), sys.argv[2], sys.argv[3]
u = C.WinDLL('user32', use_last_error=True)
u.SendMessageTimeoutW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM, W.UINT, W.UINT, C.POINTER(C.c_size_t)]
u.SendMessageTimeoutW.restype = C.c_size_t
C.WinDLL('winmm').timeBeginPeriod(1)
res = C.c_size_t()
f = open(out, 'w', buffering=1 << 16)
nxt, n = time.perf_counter(), 0
while True:
    t0 = time.perf_counter()
    ok = u.SendMessageTimeoutW(hwnd, 0, 0, 0, 0, 10000, C.byref(res))
    t1 = time.perf_counter()
    f.write('%.6f %.3f %d\n' % (t0, (t1 - t0) * 1000.0, 1 if ok else 0))
    n += 1
    if n % 100 == 0:
        f.flush()
        if os.path.exists(stop): break
    nxt += 0.005
    wait = nxt - time.perf_counter()
    if wait > 0: time.sleep(wait)
    else: nxt = time.perf_counter()
f.close()
