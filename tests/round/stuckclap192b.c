/* Round 192b: tools/testplugin's gain as a CLAP effect that never comes back from its block: after STUCK192B_AFTER seconds of audio
   (default 5) process() sleeps for good. For the stuck rows of exportstopwin192b.py (the LV2 one, stuckplug192b.c, is Linux only).
   Build: cc -shared -O2 -I third_party/clap/include tests/round/stuckclap192b.c -o "Never Returns.clap" (Windows: zig cc -target x86_64-windows-gnu) */
#define clap_entry gain_entry
#include "../../tools/testplugin/lynx_test_gain.c"
#undef clap_entry
#include <stdlib.h>
#ifdef _WIN32
__declspec (dllimport) void __stdcall Sleep (unsigned long);
#define REST() Sleep (100)
#else
#include <unistd.h>
#define REST() usleep (100000)
#endif

static clap_plugin_descriptor_t mine;
static double done;
static clap_process_status stuck (const clap_plugin_t* p, const clap_process_t* c)
{
    const char* s = getenv ("STUCK192B_AFTER");
    done += c->frames_count / 44100.0;
    while (done > (s ? atof (s) : 5.0))
        REST();
    return p_process (p, c);
}
static const clap_plugin_descriptor_t* own (void)
{
    mine = descriptor;
    mine.id = "test.lynx.never-returns-192b";
    mine.name = "Never Returns";
    return &mine;
}
static uint32_t own_count (const clap_plugin_factory_t* f) { (void) f; return 1; }
static const clap_plugin_descriptor_t* own_descriptor (const clap_plugin_factory_t* f, uint32_t i) { (void) f; return i == 0 ? own() : NULL; }
static const clap_plugin_t* own_create (const clap_plugin_factory_t* f, const clap_host_t* h, const char* id)
{
    if (strcmp (id, own()->id) != 0) return NULL;
    clap_plugin_t* p = (clap_plugin_t*) f_create (f, h, descriptor.id);
    if (p != NULL) { p->desc = &mine; p->process = stuck; }
    return p;
}
static const clap_plugin_factory_t own_factory = { own_count, own_descriptor, own_create };
static const void* own_entry (const char* id) { return strcmp (id, CLAP_PLUGIN_FACTORY_ID) == 0 ? &own_factory : NULL; }
CLAP_EXPORT const clap_plugin_entry_t clap_entry = { CLAP_VERSION_INIT, e_init, e_deinit, own_entry };
