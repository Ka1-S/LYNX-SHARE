#!/usr/bin/env python3
"""Round 192e (issue #493), throw-away: how quickly LYNX's message thread answers, from outside.
  probe.py <hwnd> <out.txt> <stop file>
Every 5 ms SendMessageTimeoutW(hwnd, WM_NULL, SMTO_NORMAL, 10 s); one line per call:
  "<perf_counter at send> <round trip ms> <ok> <cycles of LYNX's message thread so far (QueryThreadCycleTime)>"
(time.perf_counter is QueryPerformanceCounter on Windows: the same clock in every process.)
<out.txt>.wmdev: the WM_DEVICECHANGE broadcasts a hidden top-level window of this process got ("<perf_counter> <wParam hex>"),
as JUCE's own hidden DeviceChangeDetector windows get them: proof that a change reached the desktop's windows."""
import ctypes as C, ctypes.wintypes as W, os, sys, threading, time

hwnd, out, stop = int(sys.argv[1]), sys.argv[2], sys.argv[3]
u, k32 = C.WinDLL('user32', use_last_error=True), C.WinDLL('kernel32', use_last_error=True)
u.SendMessageTimeoutW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM, W.UINT, W.UINT, C.POINTER(C.c_size_t)]
u.SendMessageTimeoutW.restype = C.c_size_t
u.GetWindowThreadProcessId.argtypes = [W.HWND, C.POINTER(W.DWORD)]; u.GetWindowThreadProcessId.restype = W.DWORD
k32.OpenThread.argtypes = [W.DWORD, W.BOOL, W.DWORD]; k32.OpenThread.restype = W.HANDLE
k32.QueryThreadCycleTime.argtypes = [W.HANDLE, C.POINTER(C.c_ulonglong)]
k32.GetModuleHandleW.argtypes = [W.LPCWSTR]; k32.GetModuleHandleW.restype = W.HMODULE
C.WinDLL('winmm').timeBeginPeriod(1)

# --- the WM_DEVICECHANGE listener (its own thread and message loop)
LRESULT = C.c_ssize_t
WNDPROC = C.WINFUNCTYPE(LRESULT, W.HWND, W.UINT, W.WPARAM, W.LPARAM)
u.DefWindowProcW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]; u.DefWindowProcW.restype = LRESULT
class WNDCLASSW(C.Structure):
    _fields_ = [('style', W.UINT), ('lpfnWndProc', WNDPROC), ('cbClsExtra', C.c_int), ('cbWndExtra', C.c_int), ('hInstance', W.HINSTANCE),
                ('hIcon', W.HICON), ('hCursor', W.HANDLE), ('hbrBackground', W.HBRUSH), ('lpszMenuName', W.LPCWSTR), ('lpszClassName', W.LPCWSTR)]
u.RegisterClassW.argtypes = [C.POINTER(WNDCLASSW)]
u.CreateWindowExW.argtypes = [W.DWORD, W.LPCWSTR, W.LPCWSTR, W.DWORD, C.c_int, C.c_int, C.c_int, C.c_int, W.HWND, W.HMENU, W.HINSTANCE, W.LPVOID]
u.CreateWindowExW.restype = W.HWND
u.GetMessageW.argtypes = [C.POINTER(W.MSG), W.HWND, W.UINT, W.UINT]
devlog = open(out + '.wmdev', 'w', buffering=1)
def wndproc(h, msg, wp, lp):
    if msg == 0x0219: devlog.write('%.6f 0x%04x\n' % (time.perf_counter(), wp))
    return u.DefWindowProcW(h, msg, wp, lp)
proc = WNDPROC(wndproc)
def listen():
    wc = WNDCLASSW(); wc.lpfnWndProc = proc; wc.lpszClassName = 'devchange192e'; wc.hInstance = k32.GetModuleHandleW(None)
    u.RegisterClassW(C.byref(wc))
    h = u.CreateWindowExW(0, 'devchange192e', 'devchange192e', 0, 0, 0, 0, 0, None, None, wc.hInstance, None)
    devlog.write('# listener window %s\n' % h)
    m = W.MSG()
    while u.GetMessageW(C.byref(m), None, 0, 0) > 0:
        u.TranslateMessage(C.byref(m)); u.DispatchMessageW(C.byref(m))
threading.Thread(target=listen, daemon=True).start()

# --- the message thread's cycles
tid = u.GetWindowThreadProcessId(hwnd, None)
th = k32.OpenThread(0x0800, False, tid)    # THREAD_QUERY_LIMITED_INFORMATION
cyc = C.c_ulonglong()
def cycles():
    return cyc.value if th and k32.QueryThreadCycleTime(th, C.byref(cyc)) else -1

res = C.c_size_t()
f = open(out, 'w', buffering=1 << 16)
f.write('# message thread %d, handle %s\n' % (tid, th))
nxt, n = time.perf_counter(), 0
while True:
    t0 = time.perf_counter()
    ok = u.SendMessageTimeoutW(hwnd, 0, 0, 0, 0, 10000, C.byref(res))
    t1 = time.perf_counter()
    f.write('%.6f %.3f %d %d\n' % (t0, (t1 - t0) * 1000.0, 1 if ok else 0, cycles()))
    n += 1
    if n % 100 == 0:
        f.flush()
        if os.path.exists(stop): break
    nxt += 0.005
    wait = nxt - time.perf_counter()
    if wait > 0: time.sleep(wait)
    else: nxt = time.perf_counter()
f.close()
