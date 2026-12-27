/* A minimal CLAP instrument that is slow on purpose, as a sampler with a large library is, and that logs what the host sends
 * it (round 191p, a user's report on 0.1.34: notes cut at tempo changes, separate processes given up on while Kontakt loads).
 *   cc -shared -fPIC -O2 -Ithird_party/clap/include tools/testplugin/lynx_test_slow.c -o "LYNX Test Slow.clap"
 * A held note plays a 0.1 level (constant) tone; a note off ends its key, a choke / CC 120 / 123 every key.
 * LYNX_TEST_SLOW_LOG=<file>: one line per event ("on key", "off key", "cc n", "program n", "pressure n", "reset", "tempo bpm", "silent" / "sound"), each
 * with the instance's own sample count and the song position in beats.
 * LYNX_TEST_SLOW_NOTEVALUE=<v>: a note on sets Value to v without telling the host (a change made inside the plugin).
 * LYNX_TEST_SLOW_CREATE=<ms>: the time init() takes. The saved state is text, "load=<ms> save=<ms> block=<ms> value=<v>
 * busy=<0/1>": how long the next state load and each save take, one process() call's one-time wait right after a load, the
 * plugin's only parameter (Value, 0..1), which is what a host must not lose, and whether it works while it waits (busy=1:
 * about half of a CPU, as a sampler that reads its library; else it does nothing, as one that hangs on a lock).
 * " fail=<n>" after it (round 192a): from the moment Value is above 0.5 every save fails: 1 = it says so and writes nothing,
 * 2 = it says so after half of the state, 3 = it says it worked and wrote nothing. LYNX_TEST_SLOW_FAIL=<n>: the same for a
 * plugin that has no saved state yet, whatever Value is.
 * LYNX_TEST_SLOW_DESTROY=<ms> (round 192a): the time destroy() takes, doing nothing (a plugin that hangs while it closes).
 * LYNX_TEST_SLOW_ACTIVATE=<ms> (round 192a): the time activate() takes, doing nothing, once the plugin has played (a set-up
 * for an export, or at another rate, that takes long). LYNX_TEST_SLOW_ACTIVATE_BUSY=1: it works meanwhile, as busy=1.
 * LYNX_TEST_SLOW_MEMORY=<MB> (round 192a): the memory each instance holds, as a sampler with a loaded library.
 * Built with -DLYNX_TEST_SLOW_EFFECT (round 192a2): "LYNX Test Slow FX", the same as an effect that lets the sound through.
 * LYNX_TEST_SLOW_GAIN=<g>: times g, so that a file made without the effect can be told from one made with it.
 */
#include <clap/clap.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
 #include <windows.h>
static void waitMs (int ms) { if (ms > 0) Sleep ((DWORD) ms); }
#else
static void waitMs (int ms)
{
    struct timespec t = { ms / 1000, (long) (ms % 1000) * 1000000L };
    if (ms > 0) nanosleep (&t, NULL);
}
#endif

/* LYNX_TEST_SLOW_EVERY=<n>[,<times>[,<steady>]]: the block's wait comes again every n blocks, <times> times (0: for ever),
   and every other block takes <steady> ms (a plugin that is slow again and again, or heavy and then slow twice) */
/* `ms` of waiting, idle or at about half of a CPU */
static void slowly (int ms, int busy)
{
    volatile double work = 0;
    if (! busy) { waitMs (ms); return; }
    for (; ms > 0; ms -= 20)
    {
        const clock_t until = clock() + CLOCKS_PER_SEC / 100;
        while (clock() < until) work += 1.0;
        waitMs (10);
    }
}

#ifdef LYNX_TEST_SLOW_EFFECT
 #define SLOW_KIND CLAP_PLUGIN_FEATURE_AUDIO_EFFECT
 #define SLOW_ID "org.lynx.test-slow-fx"
 #define SLOW_NAME "LYNX Test Slow FX"
 #define SLOW_IN 1
#else
 #define SLOW_KIND CLAP_PLUGIN_FEATURE_INSTRUMENT
 #define SLOW_ID "org.lynx.test-slow"
 #define SLOW_NAME "LYNX Test Slow"
 #define SLOW_IN 0
#endif
static const char* const features[] = { SLOW_KIND, NULL };
static const clap_plugin_descriptor_t descriptor = { CLAP_VERSION_INIT, SLOW_ID, SLOW_NAME, "LYNX", "https://github.com/Ka1-S/LYNX-SHARE", "", "",
                                                     "1.0.0", "A slow instrument that logs its events (host test)", features };

typedef struct
{
    clap_plugin_t plugin;
    int id, loadMs, saveMs, wasSounding, busy, blocks, fail;
    atomic_int blockMs;
    double value, tempo;
    long long samples;
    unsigned char held[128];
    char* memory;
    FILE* log;
} Slow;

static atomic_int instances;
static Slow* self (const clap_plugin_t* p) { return (Slow*) p->plugin_data; }
static void line (Slow* s, long long at, double beat, const char* what, double v)
{
    if (s->log == NULL) return;
    fprintf (s->log, "%d %lld %.4f %s %g\n", s->id, at, beat, what, v);
    fflush (s->log);
}

static uint32_t ports_count (const clap_plugin_t* p, bool in) { (void) p; return in ? SLOW_IN : 1; }
static bool ports_get (const clap_plugin_t* p, uint32_t index, bool in, clap_audio_port_info_t* info)
{
    (void) p;
    if (index != 0 || (in && ! SLOW_IN)) return false;
    memset (info, 0, sizeof (*info));
    strcpy (info->name, in ? "In" : "Out");
    info->flags = CLAP_AUDIO_PORT_IS_MAIN;
    info->channel_count = 2;
    info->port_type = CLAP_PORT_STEREO;
    info->in_place_pair = CLAP_INVALID_ID;
    return true;
}
static const clap_plugin_audio_ports_t audio_ports = { ports_count, ports_get };
static uint32_t notes_count (const clap_plugin_t* p, bool in) { (void) p; return in && ! SLOW_IN ? 1 : 0; }
static bool notes_get (const clap_plugin_t* p, uint32_t index, bool in, clap_note_port_info_t* info)
{
    (void) p;
    if (index != 0 || ! in || SLOW_IN) return false;
    memset (info, 0, sizeof (*info));
    info->supported_dialects = info->preferred_dialect = CLAP_NOTE_DIALECT_MIDI;
    strcpy (info->name, "Notes");
    return true;
}
static const clap_plugin_note_ports_t note_ports = { notes_count, notes_get };

static uint32_t par_count (const clap_plugin_t* p) { (void) p; return 1; }
static bool par_info (const clap_plugin_t* p, uint32_t i, clap_param_info_t* info)
{
    (void) p;
    if (i != 0) return false;
    memset (info, 0, sizeof (*info));
    info->id = 1;
    info->flags = CLAP_PARAM_IS_AUTOMATABLE;
    strcpy (info->name, "Value");
    info->max_value = 1.0;
    return true;
}
static bool par_value (const clap_plugin_t* p, clap_id id, double* v) { *v = self (p)->value; return id == 1; }
static bool par_text (const clap_plugin_t* p, clap_id id, double v, char* out, uint32_t n) { (void) p; snprintf (out, n, "%.4f", v); return id == 1; }
static bool par_parse (const clap_plugin_t* p, clap_id id, const char* t, double* v) { (void) p; *v = atof (t); return id == 1; }
static void events (Slow* s, const clap_input_events_t* in, double beat);
static void par_flush (const clap_plugin_t* p, const clap_input_events_t* in, const clap_output_events_t* out) { (void) out; events (self (p), in, -1.0); }
static const clap_plugin_params_t params = { par_count, par_info, par_value, par_text, par_parse, par_flush };

static bool state_save (const clap_plugin_t* p, const clap_ostream_t* out)
{
    Slow* s = self (p);
    char text[128];
    const char* always = getenv ("LYNX_TEST_SLOW_FAIL");
    const int fail = always != NULL && *always != 0 ? atoi (always) : s->value > 0.5 ? s->fail : 0;
    slowly (s->saveMs, s->busy);
    int n = snprintf (text, sizeof (text), "load=%d save=%d block=0 value=%.4f busy=%d", s->loadMs, s->saveMs, s->value, s->busy);
    if (s->fail > 0) n += snprintf (text + n, sizeof (text) - (size_t) n, " fail=%d", s->fail);
    if (fail > 0)
    {
        line (s, s->samples, -1.0, "savefailed", fail);
        if (fail == 2) out->write (out, text, (uint64_t) n / 2);
        return fail == 3;
    }
    line (s, s->samples, -1.0, "saved", s->value);
    return out->write (out, text, (uint64_t) n) == n;
}
static bool state_load (const clap_plugin_t* p, const clap_istream_t* in)
{
    Slow* s = self (p);
    char text[256];
    int64_t got = 0, n;
    while (got < (int64_t) sizeof (text) - 1 && (n = in->read (in, text + got, sizeof (text) - 1 - (uint64_t) got)) > 0) got += n;
    text[got] = 0;
    int block = 0;
    s->fail = 0;
    sscanf (text, "load=%d save=%d block=%d value=%lf busy=%d fail=%d", &s->loadMs, &s->saveMs, &block, &s->value, &s->busy, &s->fail);
    slowly (s->loadMs, s->busy);
    atomic_store (&s->blockMs, block);
    line (s, s->samples, -1.0, "loaded", s->value);
    return true;
}
static const clap_plugin_state_t state = { state_save, state_load };

static bool p_init (const clap_plugin_t* p)
{
    Slow* s = self (p);
    const char* path = getenv ("LYNX_TEST_SLOW_LOG");
    const char* wait = getenv ("LYNX_TEST_SLOW_CREATE");
    s->id = atomic_fetch_add (&instances, 1);
    if (path != NULL && *path != 0) s->log = fopen (path, "a");
    const char* memory = getenv ("LYNX_TEST_SLOW_MEMORY");
    if (wait != NULL) waitMs (atoi (wait));
    if (memory != NULL && atoi (memory) > 0 && (s->memory = malloc ((size_t) atoi (memory) << 20)) != NULL)
        memset (s->memory, 1 + s->id % 100, (size_t) atoi (memory) << 20); /* (touched: it counts) */
    line (s, 0, -1.0, "made", 0.0);
    return true;
}
static void p_destroy (const clap_plugin_t* p)
{
    Slow* s = self (p);
    const char* wait = getenv ("LYNX_TEST_SLOW_DESTROY");
    line (s, s->samples, -1.0, "destroyed", 0.0);
    if (wait != NULL) waitMs (atoi (wait));
    if (s->log != NULL) fclose (s->log);
    free (s->memory);
    free (s);
}
static bool p_activate (const clap_plugin_t* p, double rate, uint32_t a, uint32_t b)
{
    const char* wait = getenv ("LYNX_TEST_SLOW_ACTIVATE");
    const char* busy = getenv ("LYNX_TEST_SLOW_ACTIVATE_BUSY");
    (void) a; (void) b;
    line (self (p), self (p)->samples, -1.0, "activate", rate);
    if (wait != NULL && self (p)->samples > 0) slowly (atoi (wait), busy != NULL && atoi (busy) != 0);
    return true;
}
static void p_deactivate (const clap_plugin_t* p) { line (self (p), self (p)->samples, -1.0, "deactivate", 0.0); }
static bool p_start (const clap_plugin_t* p) { (void) p; return true; }
static void p_stop (const clap_plugin_t* p) { (void) p; }
static void p_reset (const clap_plugin_t* p) { memset (self (p)->held, 0, 128); line (self (p), self (p)->samples, -1.0, "reset", 0.0); }

static void noteOn (Slow* s, long long at, double beat, int key)
{
    const char* own = getenv ("LYNX_TEST_SLOW_NOTEVALUE");
    s->held[key] = 1;
    line (s, at, beat, "on", key);
    if (own != NULL) { s->value = atof (own); line (s, at, beat, "own", s->value); }
}

static void events (Slow* s, const clap_input_events_t* in, double beat)
{
    const uint32_t n = in != NULL ? in->size (in) : 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        const clap_event_header_t* h = in->get (in, i);
        const long long at = s->samples + h->time;
        if (h->space_id != CLAP_CORE_EVENT_SPACE_ID) continue;
        if (h->type == CLAP_EVENT_PARAM_VALUE) { s->value = ((const clap_event_param_value_t*) h)->value; line (s, at, beat, "value", s->value); }
        else if (h->type == CLAP_EVENT_NOTE_ON) { noteOn (s, at, beat, ((const clap_event_note_t*) h)->key & 127); }
        else if (h->type == CLAP_EVENT_NOTE_OFF || h->type == CLAP_EVENT_NOTE_CHOKE)
        {
            const int k = ((const clap_event_note_t*) h)->key;
            if (k < 0) memset (s->held, 0, 128); else s->held[k & 127] = 0;
            line (s, at, beat, h->type == CLAP_EVENT_NOTE_OFF ? "off" : "choke", k);
        }
        else if (h->type == CLAP_EVENT_MIDI)
        {
            const uint8_t* d = ((const clap_event_midi_t*) h)->data;
            const int kind = d[0] & 0xF0;
            if (kind == 0x90 && d[2] > 0) noteOn (s, at, beat, d[1] & 127);
            else if (kind == 0x80 || kind == 0x90) { s->held[d[1] & 127] = 0; line (s, at, beat, "off", d[1]); }
            else if (kind == 0xB0)
            {
                if (d[1] == 120 || d[1] == 123) memset (s->held, 0, 128);
                line (s, at, beat, "cc", d[1]);
            }
            else if (kind == 0xC0) line (s, at, beat, "program", d[1]);
            else if (kind == 0xD0) line (s, at, beat, "pressure", d[1]);
        }
    }
}

static clap_process_status p_process (const clap_plugin_t* p, const clap_process_t* proc)
{
    Slow* s = self (p);
    const clap_event_transport_t* t = proc->transport;
    const double beat = t != NULL && (t->flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE) ? (double) t->song_pos_beats / (double) CLAP_BEATTIME_FACTOR : -1.0;
    const char* every = getenv ("LYNX_TEST_SLOW_EVERY");
    int n = 0, times = 0, steady = 0, wait = 0;
    if (every != NULL && sscanf (every, "%d,%d,%d", &n, &times, &steady) > 0 && n > 0)
    {
        if (s->blocks % n == 0 && (times == 0 || s->blocks / n < times)) wait = atomic_load (&s->blockMs);
        ++s->blocks;
        if (wait == 0 && steady > 0) waitMs (steady);
    }
    else wait = atomic_exchange (&s->blockMs, 0);
    if (wait > 0) { line (s, s->samples, beat, "blockwait", wait); slowly (wait, s->busy); }
    if (t != NULL && (t->flags & CLAP_TRANSPORT_HAS_TEMPO) && t->tempo != s->tempo) { s->tempo = t->tempo; line (s, s->samples, beat, "tempo", t->tempo); }
    events (s, proc->in_events, beat);
    int sounding = 0;
    for (int k = 0; k < 128; ++k) sounding += s->held[k];
    if ((sounding > 0) != s->wasSounding) { s->wasSounding = sounding > 0; line (s, s->samples, beat, sounding ? "sound" : "silent", sounding); }
   #ifdef LYNX_TEST_SLOW_EFFECT
    const char* times_ = getenv ("LYNX_TEST_SLOW_GAIN");
    const float gain = times_ != NULL ? (float) atof (times_) : 1.0f;
   #endif
    if (proc->audio_outputs_count > 0)
        for (uint32_t c = 0; c < proc->audio_outputs[0].channel_count; ++c)
            for (uint32_t i = 0; i < proc->frames_count; ++i)
               #ifdef LYNX_TEST_SLOW_EFFECT
                proc->audio_outputs[0].data32[c][i] = proc->audio_inputs_count > 0 && c < proc->audio_inputs[0].channel_count ? gain * proc->audio_inputs[0].data32[c][i] : 0.0f;
               #else
                proc->audio_outputs[0].data32[c][i] = sounding ? (i & 32 ? 0.1f : -0.1f) : 0.0f;
               #endif
    s->samples += proc->frames_count;
    return CLAP_PROCESS_CONTINUE;
}
static const void* p_extension (const clap_plugin_t* p, const char* id)
{
    (void) p;
    if (strcmp (id, CLAP_EXT_AUDIO_PORTS) == 0) return &audio_ports;
    if (strcmp (id, CLAP_EXT_NOTE_PORTS) == 0) return &note_ports;
    if (strcmp (id, CLAP_EXT_PARAMS) == 0) return &params;
    if (strcmp (id, CLAP_EXT_STATE) == 0) return &state;
    return NULL;
}
static void p_main_thread (const clap_plugin_t* p) { (void) p; }

static uint32_t f_count (const clap_plugin_factory_t* f) { (void) f; return 1; }
static const clap_plugin_descriptor_t* f_descriptor (const clap_plugin_factory_t* f, uint32_t i) { (void) f; return i == 0 ? &descriptor : NULL; }
static const clap_plugin_t* f_create (const clap_plugin_factory_t* f, const clap_host_t* host, const char* id)
{
    (void) f; (void) host;
    if (strcmp (id, descriptor.id) != 0) return NULL;
    Slow* s = (Slow*) calloc (1, sizeof (Slow));
    s->value = 0.5;
    clap_plugin_t* p = &s->plugin;
    p->desc = &descriptor;
    p->plugin_data = s;
    p->init = p_init; p->destroy = p_destroy; p->activate = p_activate; p->deactivate = p_deactivate;
    p->start_processing = p_start; p->stop_processing = p_stop; p->reset = p_reset; p->process = p_process;
    p->get_extension = p_extension; p->on_main_thread = p_main_thread;
    return p;
}
static const clap_plugin_factory_t factory = { f_count, f_descriptor, f_create };
static bool e_init (const char* path) { (void) path; return true; }
static void e_deinit (void) {}
static const void* e_factory (const char* id) { return strcmp (id, CLAP_PLUGIN_FACTORY_ID) == 0 ? &factory : NULL; }
CLAP_EXPORT const clap_plugin_entry_t clap_entry = { CLAP_VERSION_INIT, e_init, e_deinit, e_factory };
