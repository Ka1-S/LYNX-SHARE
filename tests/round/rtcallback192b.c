// gcc -O2 -fPIC -shared rtcallback192b.c -o rtcallback192b.so -ldl -lpthread; for tests/round/rtcallback192b.py
// LD_PRELOAD probe (round 192b; Linux, JACK): what every audio callback of a program that loads libjack with dlopen costs and does: its time, the CPU time
// of its thread, and how often that thread asked for memory, gave some back, took a lock (and had to wait for it) or waited for something, while inside the
// callback. Any build, the released ones too. RTCB_OUT=<file>: written there (a mapped file: nothing is lost when the program is ended by force).
// RTCB_PROVE=1: every 100th callback asks for memory and takes a lock itself, seven times, which has to show up (the probe's own check).
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <execinfo.h>
#include <fcntl.h>
#include <link.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

enum { asked, given, locked, contended, waited, kinds, most = 400000, stacks = 256, depth = 24 };
struct Call { double at; float wall, cpu; uint16_t n[kinds], frames; };                 // 32 bytes
struct Stack { uint64_t hash; uint32_t kind, count; uint64_t from[depth]; };            // 208 bytes; offsets in the program, or 0
struct File { char magic[8]; uint64_t calls, base; struct Stack seen[stacks]; struct Call call[most]; };
static struct File* file;
static __thread int inside __attribute__ ((tls_model ("initial-exec")));
static __thread uint16_t count[kinds] __attribute__ ((tls_model ("initial-exec")));

extern void* __libc_malloc (size_t);
extern void* __libc_calloc (size_t, size_t);
extern void* __libc_realloc (void*, size_t);
extern void* __libc_memalign (size_t, size_t);
extern void __libc_free (void*);
static void* (*realDlsym) (void*, const char*);
static void* next (const char* name)
{
    if (! realDlsym)
        for (const char* const* v = (const char* const[]) { "GLIBC_2.34", "GLIBC_2.2.5", "GLIBC_2.17", NULL }; *v && ! realDlsym; ++v)
            *(void**) &realDlsym = dlvsym (RTLD_NEXT, "dlsym", *v);
    return realDlsym (RTLD_NEXT, name);
}

static void note (int kind)
{
    if (! inside)
        return;
    const int was = inside;
    inside = 0; // (what this does itself is not the program's)
    ++count[kind];
    if (kind != locked && kind != given && file)
    {
        void* st[depth];
        const int n = backtrace (st, depth);
        uint64_t h = 1469598103934665603ull + (uint64_t) kind;
        for (int i = 0; i < n; ++i) h = (h ^ (uint64_t) st[i]) * 1099511628211ull;
        for (int i = 0; i < stacks; ++i)
        {
            struct Stack* s = &file->seen[i];
            if (! s->hash)
            {
                s->hash = h; s->kind = (uint32_t) kind;
                for (int k = 0; k < n; ++k) s->from[k] = (uint64_t) st[k] - file->base;
            }
            if (s->hash == h) { ++s->count; break; }
        }
    }
    inside = was;
}

void* malloc (size_t n) { note (asked); return __libc_malloc (n); }
void* calloc (size_t n, size_t m) { note (asked); return __libc_calloc (n, m); }
void* realloc (void* p, size_t n) { note (asked); return __libc_realloc (p, n); }
void* memalign (size_t a, size_t n) { note (asked); return __libc_memalign (a, n); }
void* aligned_alloc (size_t a, size_t n) { note (asked); return __libc_memalign (a, n); }
int posix_memalign (void** p, size_t a, size_t n) { note (asked); void* q = __libc_memalign (a, n); if (! q) return ENOMEM; *p = q; return 0; }
void free (void* p) { if (p) note (given); __libc_free (p); }

int pthread_mutex_lock (pthread_mutex_t* m)
{
    static int (*lock) (pthread_mutex_t*), (*tryLock) (pthread_mutex_t*);
    if (! tryLock) { *(void**) &lock = next ("pthread_mutex_lock"); *(void**) &tryLock = next ("pthread_mutex_trylock"); }
    if (! inside)
        return lock (m);
    note (locked);
    const int r = tryLock (m);
    if (r != EBUSY)
        return r;
    note (contended);
    return lock (m);
}
#define WAITS(name, kind, args, call) \
    int name args { static int (*real) args; if (! real) *(void**) &real = next (#name); note (kind); return real call; }
WAITS (pthread_rwlock_rdlock, locked, (pthread_rwlock_t* l), (l))
WAITS (pthread_rwlock_wrlock, locked, (pthread_rwlock_t* l), (l))
WAITS (pthread_cond_wait, waited, (pthread_cond_t* c, pthread_mutex_t* m), (c, m))
WAITS (pthread_cond_timedwait, waited, (pthread_cond_t* c, pthread_mutex_t* m, const struct timespec* t), (c, m, t))
WAITS (pthread_cond_clockwait, waited, (pthread_cond_t* c, pthread_mutex_t* m, clockid_t k, const struct timespec* t), (c, m, k, t))
WAITS (sem_wait, waited, (sem_t* s), (s))
WAITS (nanosleep, waited, (const struct timespec* a, struct timespec* b), (a, b))
WAITS (clock_nanosleep, waited, (clockid_t k, int f, const struct timespec* a, struct timespec* b), (k, f, a, b))

typedef int (*Process) (uint32_t, void*);
static Process process;
static int prove;
static double seconds (clockid_t k) { struct timespec t; clock_gettime (k, &t); return (double) t.tv_sec + (double) t.tv_nsec * 1e-9; }
static int timed (uint32_t frames, void* arg)
{
    if (! arg)
        return process (frames, arg);
    memset (count, 0, sizeof count);
    const double at = seconds (CLOCK_REALTIME), wall = seconds (CLOCK_MONOTONIC), cpu = seconds (CLOCK_THREAD_CPUTIME_ID);
    inside = 1;
    if (prove && file->calls % 100 == 0)
    {
        static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
        for (int i = 0; i < 7; ++i)
        {
            void* volatile p = malloc (100);
            free (p);
            pthread_mutex_lock (&m);
            pthread_mutex_unlock (&m);
        }
    }
    const int r = process (frames, arg);
    inside = 0;
    if (file->calls < most)
    {
        struct Call* c = &file->call[file->calls];
        c->cpu = (float) (1e6 * (seconds (CLOCK_THREAD_CPUTIME_ID) - cpu));
        c->wall = (float) (1e6 * (seconds (CLOCK_MONOTONIC) - wall));
        c->at = at; c->frames = (uint16_t) frames;
        memcpy (c->n, count, sizeof count);
        ++file->calls;
    }
    return r;
}
static int programBase (struct dl_phdr_info* i, size_t n, void* p) { (void) n; *(uint64_t*) p = i->dlpi_addr; return 1; } // (the first one is the program)
static int setProcess (void* client, Process p, void* arg)
{
    static int (*real) (void*, Process, void*);
    if (! real) *(void**) &real = realDlsym (dlopen ("libjack.so.0", RTLD_LAZY), "jack_set_process_callback");
    const char* name = getenv ("RTCB_OUT");
    if (! p || ! name)
        return real (client, p, arg);
    if (! file)
    {
        void* warm[4];
        backtrace (warm, 4); // (its first call loads a library)
        const int fd = open (name, O_RDWR | O_CREAT | O_TRUNC, 0644);
        if (fd < 0 || ftruncate (fd, sizeof (struct File)) != 0) return real (client, p, arg);
        struct File* f = mmap (NULL, sizeof (struct File), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, fd, 0);
        close (fd);
        if (f == MAP_FAILED) return real (client, p, arg);
        memset (f, 0, sizeof *f); // (every page touched before the audio thread writes to it)
        memcpy (f->magic, "rtcb192b", 8);
        dl_iterate_phdr (programBase, &f->base);
        prove = getenv ("RTCB_PROVE") != NULL;
        file = f;
    }
    process = p;
    return real (client, timed, arg);
}
void* dlsym (void* handle, const char* name)
{
    if (! realDlsym) next ("malloc");
    return strcmp (name, "jack_set_process_callback") == 0 ? (void*) setProcess : realDlsym (handle, name);
}
