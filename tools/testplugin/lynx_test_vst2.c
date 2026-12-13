/* A minimal VST2 instrument for testing LYNX's own VST2 host (src/engine/Vst2Format.cpp) without third-party
 * plugins. Written against the VST 2.4 binary interface as LYNX declares it (no Steinberg headers):
 *   zig cc -shared -O2 -target x86_64-windows-gnu tools/testplugin/lynx_test_vst2.c -o "LYNX Test Synth.dll"
 *   LYNX.exe --vst2test "LYNX Test Synth.dll" report.txt
 * 32-bit build (round 176a, the 32-bit bridge LYNX-bridge32.exe):
 *   zig cc -shared -O2 -target x86-windows-gnu tools/testplugin/lynx_test_vst2.c -luser32 -o "LYNX Test Synth 32.dll"
 *   LYNX.exe --bridge32test "LYNX Test Synth 32.dll" report.txt
 * The wrapper's MIDI options on a running plugin (round 181c):
 *   LYNX_TEST_VST2_MIDILOG=midi.txt LYNX.exe --wrappermiditest "LYNX Test Synth.dll" report.txt
 * Sound: a sine at the played note, amplitude = parameter 0 ("Gain") × velocity.
 * Parameter 1 ("Tempo") reports the host tempo / 1000 it last read through audioMasterGetTime.
 * State: a program chunk ('LXV2' + gain + last tempo/1000), so a host must restore it with effSetChunk.
 * Parameter 2 ("Bits"): the plugin's pointer size / 64 (0.5 in a 32-bit build): which process it runs in.
 * Editor (Windows): a plain 240x120 child window. Environment (inherited by a bridge process):
 *   LYNX_TEST_VST2_CRASH=process  an access violation in the 20th processReplacing call (crash isolation tests)
 *   LYNX_TEST_VST2_LATENCY=<n>    reports n samples of latency (initialDelay)
 *   LYNX_TEST_VST2_TIMELOG=<file> the song position audioMasterGetTime gives in the first 64 playing processReplacing calls, one
 *                                 line each: "S <ppqPos> <playing>" ("S none <playing>" without ppqPos) (round 190te)
 * Round 190ww (audit W5, issue #450): built with -DLYNX_TEST_VST2_SYNTH1LIKE it is "LYNX Test Synth1like": 8 programs
 * (effSetProgram / effGetProgram / names) and Synth1's habit of keeping a heap pointer in 32 bits: every note-on allocates
 * a voice buffer, keeps (uint32_t) of its address and writes through that truncated pointer on the next block. In a host
 * whose heap lives above 4 GB (Windows x64 with high-entropy ASLR on, as LYNX.exe 0.1.34) that is an access violation on
 * the first note played; FL64.exe (no high-entropy ASLR) and LYNX after round 190wm play it:
 *   zig cc -shared -O2 -target x86_64-windows-gnu -DLYNX_TEST_VST2_SYNTH1LIKE tools/testplugin/lynx_test_vst2.c -o "LYNX Test Synth1like.dll"
 */
#ifdef _WIN32
 #include <windows.h>
#endif
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Effect Effect;
typedef intptr_t (*HostCallback) (Effect*, int32_t, int32_t, intptr_t, void*, float);

struct Effect
{
    int32_t magic;
    intptr_t (*dispatcher) (Effect*, int32_t, int32_t, intptr_t, void*, float);
    void (*process) (Effect*, float**, float**, int32_t);
    void (*setParameter) (Effect*, int32_t, float);
    float (*getParameter) (Effect*, int32_t);
    int32_t numPrograms, numParams, numInputs, numOutputs, flags;
    intptr_t resvd1, resvd2;
    int32_t initialDelay, realQualities, offQualities;
    float ioRatio;
    void* object;
    void* user;
    int32_t uniqueId, version;
    void (*processReplacing) (Effect*, float**, float**, int32_t);
    void* processDoubleReplacing;
    char future[56];
};

typedef struct
{
    int32_t type, byteSize, deltaFrames, flags, noteLength, noteOffset;
    unsigned char data[4];
    char detune, noteOffVelocity, r1, r2;
} MidiEvent;

typedef struct
{
    int32_t numEvents;
    intptr_t reserved;
    MidiEvent* events[2];
} Events;

typedef struct
{
    double samplePos, sampleRate, nanoSeconds, ppqPos, tempo, barStartPos, cycleStartPos, cycleEndPos;
    int32_t num, den, smpteOffset, smpteFrameRate, samplesToNextClock, flags;
} TimeInfo;

typedef struct
{
    Effect effect;
    HostCallback host;
    float gain, tempo, rate;
    int note;
    float amplitude;
    double phase;
    unsigned char chunk[12];
    int blocks, crash;
    void* window;
    int timed; /* round 190te: process calls written to LYNX_TEST_VST2_TIMELOG */
    int program;              /* round 190ww (SYNTH1LIKE) */
    uint32_t voice32;         /* round 190ww (SYNTH1LIKE): a voice buffer's address cut to 32 bits, as Synth1 keeps it */
} Synth;

#ifdef _WIN32
/* LYNX_TEST_VST2_KEYS=eat|pass: the view takes the keyboard focus when clicked and either consumes every key or passes it
   back to its parent, as plugins do (issue #96). LYNX_TEST_VST2_KEYLOG: a file getting one line per key it saw. */
static LRESULT CALLBACK keysViewProc (HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_LBUTTONDOWN)
    {
        SetFocus (h);
        return 0;
    }
    if (m == WM_KEYDOWN || m == WM_KEYUP)
    {
        const char* path = getenv ("LYNX_TEST_VST2_KEYLOG");
        const char* mode = getenv ("LYNX_TEST_VST2_KEYS");
        FILE* f = path != 0 ? fopen (path, "a") : 0;
        if (f != 0)
        {
            fprintf (f, "%s %d %s\n", m == WM_KEYDOWN ? "down" : "up", (int) w, mode != 0 ? mode : "");
            fclose (f);
        }
        if (mode != 0 && strcmp (mode, "pass") == 0)
            return SendMessageA (GetParent (h), m, w, l);
        return 0;
    }
    return DefWindowProcA (h, m, w, l);
}

static HWND createKeysView (HWND parent)
{
    static int registered = 0;
    if (! registered)
    {
        WNDCLASSA c;
        memset (&c, 0, sizeof (c));
        c.lpfnWndProc = keysViewProc;
        c.hInstance = GetModuleHandleA (0);
        c.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
        c.lpszClassName = "LYNXTestKeysView";
        RegisterClassA (&c);
        registered = 1;
    }
    return CreateWindowExA (0, "LYNXTestKeysView", "LYNX Test Synth", WS_CHILD | WS_VISIBLE, 0, 0, 240, 120, parent, 0, GetModuleHandleA (0), 0);
}
#endif

static intptr_t dispatch (Effect* e, int32_t op, int32_t index, intptr_t value, void* ptr, float opt)
{
    Synth* s = (Synth*) e->object;
    (void) index;
    switch (op)
    {
        case 1: free (s); return 0;                                 /* close */
        case 10: s->rate = opt; return 0;                           /* setSampleRate */
        case 8: strcpy ((char*) ptr, index == 0 ? "Gain" : index == 1 ? "Tempo" : "Bits"); return 0; /* getParamName */
#ifdef LYNX_TEST_VST2_SYNTH1LIKE
        case 2: s->program = (int) (value & 7); s->gain = 0.3f + 0.05f * (float) s->program; return 0; /* setProgram */
        case 3: return s->program;                                  /* getProgram */
        case 5: sprintf ((char*) ptr, "Program %d", s->program + 1); return 0; /* getProgramName */
        case 29: sprintf ((char*) ptr, "Program %d", (int) index + 1); return index < 8; /* getProgramNameIndexed */
#endif
#ifdef _WIN32
        case 13:                                                    /* editGetRect */
        {
            static short rect[4] = { 0, 0, 120, 240 };              /* top, left, bottom, right */
            *(short**) ptr = rect;
            return 1;
        }
        case 14:                                                    /* editOpen: a child of the host's window */
            if (getenv ("LYNX_TEST_VST2_KEYS") != 0)
            {
                s->window = createKeysView ((HWND) ptr);
                return s->window != 0;
            }
            s->window = CreateWindowExA (0, "STATIC", "LYNX Test Synth", WS_CHILD | WS_VISIBLE | SS_CENTER, 0, 0, 240, 120,
                                         (HWND) ptr, 0, GetModuleHandleA (0), 0);
            return s->window != 0;
        case 15:                                                    /* editClose */
            if (s->window != 0) DestroyWindow ((HWND) s->window);
            s->window = 0;
            return 0;
#endif
        case 23:                                                    /* getChunk */
            memcpy (s->chunk, "LXV2", 4);
            memcpy (s->chunk + 4, &s->gain, 4);
            memcpy (s->chunk + 8, &s->tempo, 4); /* what the host's time info said (for the host test) */
            *(void**) ptr = s->chunk;
            return 12;
        case 24:                                                    /* setChunk */
            if (value >= 8 && memcmp (ptr, "LXV2", 4) == 0)
                memcpy (&s->gain, (char*) ptr + 4, 4);
            return 1;
        case 25:                                                    /* processEvents */
        {
            Events* ev = (Events*) ptr;
            for (int i = 0; i < ev->numEvents; ++i)
            {
                const unsigned char* d = ev->events[i]->data;
                { /* LYNX_TEST_VST2_MIDILOG = a file: every MIDI event as the host sent it (--wrappermiditest) */
                    const char* path = getenv ("LYNX_TEST_VST2_MIDILOG");
                    FILE* log = path != 0 ? fopen (path, "a") : 0;
                    if (log != 0)
                    {
                        fprintf (log, "%p %d %d %d\n", (void*) s, d[0], d[1], d[2]);
                        fclose (log);
                    }
                }
                if ((d[0] & 0xF0) == 0x90 && d[2] > 0)
                {
                    s->note = d[1];
                    s->amplitude = d[2] / 127.0f;
#ifdef LYNX_TEST_VST2_SYNTH1LIKE
                    s->voice32 = (uint32_t) (uintptr_t) malloc (65536); /* (leaked on purpose: a fresh block per note) */
#endif
                }
                else if ((d[0] & 0xF0) == 0x80 || ((d[0] & 0xF0) == 0x90 && d[2] == 0)) { if (d[1] == s->note) s->amplitude = 0.0f; }
            }
            return 1;
        }
        case 35: return 2;                                          /* getPlugCategory: synth */
#ifdef LYNX_TEST_VST2_SYNTH1LIKE
        case 45: strcpy ((char*) ptr, "LYNX Test Synth1like"); return 1; /* getEffectName */
#else
        case 45: strcpy ((char*) ptr, "LYNX Test Synth"); return 1; /* getEffectName */
#endif
        case 47: strcpy ((char*) ptr, "LYNX"); return 1;            /* getVendorString */
        case 58: return 2400;                                       /* getVstVersion */
        default: return 0;
    }
}

static void setParam (Effect* e, int32_t i, float v)
{
    Synth* s = (Synth*) e->object;
    if (i == 0) s->gain = v;
}

static float getParam (Effect* e, int32_t i)
{
    Synth* s = (Synth*) e->object;
    return i == 0 ? s->gain : i == 1 ? s->tempo : (float) (sizeof (void*) * 8) / 64.0f;
}

static void processReplacing (Effect* e, float** in, float** out, int32_t n)
{
    Synth* s = (Synth*) e->object;
    (void) in;
    if (s->crash && ++s->blocks == 20)
        *(volatile int*) 0 = 1;                                     /* LYNX_TEST_VST2_CRASH=process */
#ifdef LYNX_TEST_VST2_SYNTH1LIKE
    if (s->voice32 != 0)
        ((volatile float*) (uintptr_t) s->voice32)[0] = s->amplitude; /* the truncated pointer, written through */
#endif
    const TimeInfo* t = (const TimeInfo*) s->host (e, 7, 0, 0, 0, 0.0f);
    if (t != 0 && (t->flags & (1 << 10)))
        s->tempo = (float) (t->tempo / 1000.0);
    /* round 190te (issue #356): the position of the first 64 playing calls (a host's warm-up runs stopped),
       kPpqPosValid = 1 << 9, kVstTransportPlaying = 1 << 1 */
    if (s->timed < 64 && t != 0 && (t->flags & (1 << 1)))
    {
#ifdef _WIN32
        /* (the process's environment as it is now: the C runtime's copy is the one of when the DLL was loaded) */
        char text[1024] = { 0 };
        const char* path = GetEnvironmentVariableA ("LYNX_TEST_VST2_TIMELOG", text, sizeof (text)) > 0 ? text : 0;
#else
        const char* path = getenv ("LYNX_TEST_VST2_TIMELOG");
#endif
        FILE* f = path != 0 ? fopen (path, "a") : 0;
        if (f != 0)
        {
            if (t != 0 && (t->flags & (1 << 9)))
                fprintf (f, "S %.9f %d\n", t->ppqPos, (t->flags & (1 << 1)) ? 1 : 0);
            else
                fprintf (f, "S none %d\n", t != 0 && (t->flags & (1 << 1)) ? 1 : 0);
            fclose (f);
        }
        ++s->timed;
    }
    const double step = 440.0 * pow (2.0, (s->note - 69) / 12.0) / (s->rate > 0 ? s->rate : 44100.0);
    for (int32_t i = 0; i < n; ++i)
    {
        const float v = s->gain * s->amplitude * (float) sin (2.0 * 3.14159265358979 * s->phase);
        s->phase += step;
        if (s->phase >= 1.0) s->phase -= 1.0;
        out[0][i] = v;
        out[1][i] = v;
    }
}

__declspec (dllexport) Effect* VSTPluginMain (HostCallback host)
{
    Synth* s = (Synth*) calloc (1, sizeof (Synth));
    if (s == 0 || host (0, 1, 0, 0, 0, 0.0f) == 0) /* audioMasterVersion */
        return 0;
    s->host = host;
    s->gain = 0.5f;
    s->rate = 44100.0f;
    s->note = 69;
    s->effect.magic = 0x56737450;
    s->effect.dispatcher = dispatch;
    s->effect.setParameter = setParam;
    s->effect.getParameter = getParam;
    s->effect.processReplacing = processReplacing;
#ifdef LYNX_TEST_VST2_SYNTH1LIKE
    s->effect.numPrograms = 8;
#else
    s->effect.numPrograms = 1;
#endif
    s->effect.numParams = 3;
    s->effect.numInputs = 0;
    s->effect.numOutputs = 2;
    s->effect.flags = (1 << 4) | (1 << 5) | (1 << 8); /* replacing, program chunks, synth */
#ifdef _WIN32
    s->effect.flags |= 1;                               /* has editor */
#endif
    {
        const char* crash = getenv ("LYNX_TEST_VST2_CRASH");
        const char* latency = getenv ("LYNX_TEST_VST2_LATENCY");
        s->crash = crash != 0 && strcmp (crash, "process") == 0;
        s->effect.initialDelay = latency != 0 ? atoi (latency) : 0;
    }
    s->effect.object = s;
#ifdef LYNX_TEST_VST2_SYNTH1LIKE
    s->effect.uniqueId = 0x4C585331;                    /* 'LXS1' */
#else
    s->effect.uniqueId = 0x4C585632;                    /* 'LXV2' */
#endif
    s->effect.version = 1;
    return &s->effect;
}
