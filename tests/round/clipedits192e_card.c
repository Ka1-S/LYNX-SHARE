// Round 192e: a sound card that isn't there. ALSA's null device, paced by the clock; what LYNX plays goes straight to
// $LYNX_CARD_OUT (stereo 32-bit float), and for every block "<clock> <frames so far>" to $LYNX_CARD_OUT.clock.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static int format = 14; static unsigned channels = 2; static double next; static long frames; static FILE *out, *clocks;
static double now (void) { struct timespec s; clock_gettime (CLOCK_MONOTONIC, &s); return s.tv_sec + s.tv_nsec * 1e-9; }
int snd_pcm_hw_params_set_format (void* p, void* h, int f) { int (*real) (void*, void*, int) = dlsym (RTLD_NEXT, "snd_pcm_hw_params_set_format"); int r = real (p, h, f); if (r == 0) format = f; return r; }
int snd_pcm_hw_params_set_channels (void* p, void* h, unsigned c) { int (*real) (void*, void*, unsigned) = dlsym (RTLD_NEXT, "snd_pcm_hw_params_set_channels"); int r = real (p, h, c); if (r == 0) channels = c; return r; }
static void pace (unsigned long f) { double w; if (next < now() - 0.5) next = now(); next += (double) f / 44100.0; w = next - now(); if (w > 0) usleep ((useconds_t) (w * 1e6)); }
static float value (const void* b, unsigned long i) { return format == 14 ? ((const float*) b)[i] : format == 10 ? (float) (((const int*) b)[i] / 2147483648.0) : (float) (((const short*) b)[i] / 32768.0); }
static void put (float l, float r) { float v[2]; v[0] = l; v[1] = r; if (out) fwrite (v, 4, 2, out); }
static void begin (void) {
  const char* n = getenv ("LYNX_CARD_OUT"); char c[4096];
  if (! out && n) { out = fopen (n, "wb"); snprintf (c, sizeof c, "%s.clock", n); clocks = fopen (c, "w"); }
  if (clocks) fprintf (clocks, "%.6f %ld\n", now(), frames); }
static void done (unsigned long f) { frames += (long) f; if (out) fflush (out); if (clocks) fflush (clocks); }
long snd_pcm_writei (void* p, const void* b, unsigned long f) { unsigned long i; pace (f); begin(); for (i = 0; i < f; ++i) put (value (b, i * channels), value (b, i * channels + (channels > 1))); done (f); return (long) f; }
long snd_pcm_writen (void* p, void** b, unsigned long f) { unsigned long i; pace (f); begin(); for (i = 0; i < f; ++i) put (value (b[0], i), value (b[channels > 1], i)); done (f); return (long) f; }
long snd_pcm_readi (void* p, void* b, unsigned long f) { memset (b, 0, f * channels * (format == 2 ? 2 : 4)); return (long) f; }
long snd_pcm_readn (void* p, void** b, unsigned long f) { unsigned c; for (c = 0; c < channels; ++c) memset (b[c], 0, f * (format == 2 ? 2 : 4)); return (long) f; }
