/* Round 192b: an LV2 effect that never comes back from its block: after STUCK192B_AFTER seconds of audio (default 5) run() sleeps for
   good. For the rows "stuck-cancel" and "stuck-quit" of exportfreeze192b.py; stuckplug192b.sh builds the bundle. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "lv2/core/lv2.h"

typedef struct { const float* in[2]; float* out[2]; const float* gain; double done, rate, after; } Plug;

static LV2_Handle make (const LV2_Descriptor* d, double rate, const char* path, const LV2_Feature* const* f)
{
    (void) d; (void) path; (void) f;
    Plug* p = calloc (1, sizeof (Plug));
    const char* s = getenv ("STUCK192B_AFTER");
    p->rate = rate;
    p->after = s ? atof (s) : 5.0;
    return p;
}
static void connect (LV2_Handle h, uint32_t port, void* data)
{
    Plug* p = h;
    if (port < 2) p->in[port] = data;
    else if (port < 4) p->out[port - 2] = data;
    else p->gain = data;
}
static void run (LV2_Handle h, uint32_t n)
{
    Plug* p = h;
    p->done += n / p->rate;
    while (p->done > p->after)
        usleep (100000);
    for (int c = 0; c < 2; ++c)
        for (uint32_t i = 0; i < n; ++i)
            p->out[c][i] = p->in[c][i] * *p->gain;
}
static void clean (LV2_Handle h) { free (h); }
static const LV2_Descriptor plug = { "urn:lynx:test:stuck192b", make, connect, NULL, run, NULL, clean, NULL };
LV2_SYMBOL_EXPORT const LV2_Descriptor* lv2_descriptor (uint32_t i) { return i == 0 ? &plug : NULL; }
