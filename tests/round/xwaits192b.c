// gcc -O2 -fPIC -shared xwaits192b.c -o xwaits192b.so -ldl -lpthread; for tests/round/exportfreeze192b.py
// LD_PRELOAD probe (round 192b, #517): who waits for an answer of the X server, by thread and display; waits over 200 ms with the stack
#define _GNU_SOURCE
#include <dlfcn.h>
#include <execinfo.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <sys/syscall.h>
#include <pthread.h>
#include <signal.h>
#include <dirent.h>
#include <fcntl.h>
static struct { void* d; long n; } mains[16]; static volatile int met; // (XR_BUSY 0, below: the window thread's connections, by use)
static FILE* out; static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static struct { void* d; long t; void* from[8]; long n; } seen[4096]; static int used;
static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void line (const char* what, void* d, long tid, double ms, void** st, int n)
{
    char name[32] = ""; pthread_getname_np (pthread_self(), name, sizeof name);
    if (! out) { const char* f = getenv ("XR_LOG"); char p[600]; snprintf (p, sizeof p, "%s.%d", f ? f : "/tmp/xr", getpid()); out = fopen (p, "w"); if (! out) return; }
    fprintf (out, "%.3f %s display %p thread %ld%s %s %.0f ms:", now(), what, d, tid, tid == getpid() ? " (main)" : "", name, ms);
    for (int i = 0; i < n; ++i)
    {
        Dl_info in; const char* b = "?"; unsigned long o = (unsigned long) st[i];
        if (dladdr (st[i], &in) && in.dli_fname) { b = strrchr (in.dli_fname, '/'); b = b ? b + 1 : in.dli_fname; o -= (unsigned long) in.dli_fbase; }
        fprintf (out, " %s+0x%lx", b, o);
    }
    fputc ('\n', out); fflush (out);
}
// kill -50 <pid>: the stack of every thread (the handler asks the others with the same signal)
static int dumpFd = -1;
static void onDump (int sig, siginfo_t* info, void* u)
{
    void* st[40]; const int n = backtrace (st, 40); const long tid = syscall (SYS_gettid); char b[96], name[32] = "";
    (void) sig; (void) u;
    if (dumpFd < 0) { const char* f = getenv ("XR_LOG"); char p[600]; snprintf (p, sizeof p, "%s.stacks.%d", f ? f : "/tmp/xr", getpid()); dumpFd = open (p, O_CREAT | O_APPEND | O_WRONLY, 0644); }
    pthread_getname_np (pthread_self(), name, sizeof name);
    const int k = snprintf (b, sizeof b, "\n== thread %ld%s %s\n", tid, tid == getpid() ? " (main)" : "", name); if (write (dumpFd, b, k) < 0) return;
    backtrace_symbols_fd (st, n, dumpFd);
    if (info->si_code == SI_USER && info->si_pid != getpid())
    {
        DIR* d = opendir ("/proc/self/task"); struct dirent* e;
        while (d && (e = readdir (d))) { const long t = atol (e->d_name); if (t > 0 && t != tid) { syscall (SYS_tgkill, getpid(), t, sig); usleep (20000); } }
        if (d) closedir (d);
    }
}
__attribute__ ((constructor)) static void start (void)
{
    void* st[4]; backtrace (st, 4); // (loads libgcc now, not in the handler)
    struct sigaction a; memset (&a, 0, sizeof a); a.sa_sigaction = onDump; a.sa_flags = SA_SIGINFO | SA_RESTART; sigaction (50, &a, 0);
}
void* xcb_wait_for_reply64 (void* d, unsigned long seq, void** e)
{
    static void* (*real) (void*, unsigned long, void**);
    if (! real) real = dlsym (RTLD_NEXT, "xcb_wait_for_reply64");
    if (! real) { void* h = dlopen ("libxcb.so.1", RTLD_LAZY); real = dlsym (h, "xcb_wait_for_reply64"); }
    const long tid = syscall (SYS_gettid); void* st[14]; const int n = backtrace (st, 14);
    if (tid != getpid())
    {
        pthread_mutex_lock (&m); int i = 0;
        for (; i < used; ++i) if (seen[i].d == d && seen[i].t == tid && ! memcmp (seen[i].from, st + 1, sizeof seen[i].from)) break;
        const int fresh = i == used && used < 4096;
        if (fresh) { seen[i].d = d; seen[i].t = tid; memcpy (seen[i].from, st + 1, sizeof seen[i].from); ++used; }
        if (fresh) line ("other-thread", d, tid, 0, st, n);
        pthread_mutex_unlock (&m);
    }
    int most = 0; for (int i = 1; i < 16; ++i) if (mains[i].n > mains[most].n) most = i;
    if (tid != getpid()) { if (d == mains[most].d) met = 1; }
    else for (int i = 0; i < 16; ++i) if (! mains[i].d || mains[i].d == d) { mains[i].d = d; ++mains[i].n; break; }
    const double t = now(); void* r = real (d, seq, e); const double ms = (now() - t) * 1000;
    if (ms > 200) { pthread_mutex_lock (&m); line ("SLOW", d, tid, ms, st, n); pthread_mutex_unlock (&m); }
    return r;
}
// XR_BUSY="<ms>,<ms>...": as an export's thread starts, the window thread is busy for that long (the n-th export: the n-th
// time); 0: until another thread waits for an answer on the window thread's own X connection, at most 30 s. It sleeps where its event loop polls, so it holds no lock: the same as a long piece of work there.
#include <poll.h>
#include <stdatomic.h>
static atomic_int busyMs = -1; static atomic_int exportsSeen;
int pthread_setname_np (pthread_t t, const char* name)
{
    static int (*real) (pthread_t, const char*); if (! real) real = dlsym (RTLD_NEXT, "pthread_setname_np");
    const char* b = getenv ("XR_BUSY");
    if (b && strstr (name, "ThreadWithProgressWindow"))
    {
        int n = atomic_fetch_add (&exportsSeen, 1); const char* p = b;
        while (n-- > 0) { const char* q = strchr (p, ','); if (! q) break; p = q + 1; }
        atomic_store (&busyMs, atoi (p));
        char s[80]; int k = snprintf (s, sizeof s, "XR export thread starts, window thread busy %d ms\n", atoi (p)); if (write (2, s, k) < 0) return 0;
    }
    return real (t, name);
}
static void work (void* from)
{
    Dl_info in; if (atomic_load (&busyMs) < 0 || ! dladdr (from, &in) || ! in.dli_fname || strstr (in.dli_fname, ".so")) return; // (LYNX's own loop, not a poll of libxcb's with the X lock held)
    if (syscall (SYS_gettid) != getpid()) return;
    const int ms = atomic_exchange (&busyMs, -1); if (ms < 0) return;
    met = 0;
    for (int i = 0; i < 16 && mains[i].d; ++i) { char s[80]; const int k = snprintf (s, sizeof s, "XR window thread's connection %p: %ld waits\n", mains[i].d, mains[i].n); if (write (2, s, k) < 0) return; }
    const double t = now(), end = t + (ms ? ms / 1000.0 : 30.0); while (now() < end && (ms || ! met)) usleep (ms ? 2000 : 100);
    char s[80]; const int k = snprintf (s, sizeof s, "XR window thread back after %.2f s%s\n", now() - t, met ? ", another thread on its X connection" : "");
    if (write (2, s, k) < 0) return;
}
int poll (struct pollfd* f, nfds_t n, int ms)
{
    static int (*real) (struct pollfd*, nfds_t, int); if (! real) real = dlsym (RTLD_NEXT, "poll");
    work (__builtin_return_address (0)); return real (f, n, ms);
}
int __poll_chk (struct pollfd* f, nfds_t n, int ms, size_t s) { (void) s; work (__builtin_return_address (0)); return poll (f, n, ms); }
