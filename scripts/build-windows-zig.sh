#!/usr/bin/env bash
# Cross build of LYNX.exe (Windows x64) from Linux/WSL using Zig (clang + MinGW-w64).
# Needs neither Visual Studio nor CMake. The official build is still CMakeLists.txt.
#
# Variables: ZIG (path to zig), JUCE_DIR (JUCE 8 checkout), OUT (output folder), JOBS
set -euo pipefail
cd "$(dirname "$0")/.."

ZIG="${ZIG:-$HOME/opt/zig-x86_64-linux-0.14.1/zig}"
JUCE_DIR="${JUCE_DIR:-$HOME/opt/juce-8.0.4}"
OUT="${OUT:-build-win}"
JOBS="${JOBS:-$(nproc)}"
TARGET=x86_64-windows-gnu

# Single version source: project(LYNX VERSION x.y.z[.r]) in CMakeLists.txt (r: a hotfix, e.g. 0.1.31.1)
VERSION="$(sed -n 's/^project(LYNX VERSION \([0-9]*\.[0-9]*\.[0-9]*\(\.[0-9]*\)\{0,1\}\).*/\1/p' CMakeLists.txt)"
[[ -n "$VERSION" ]] || { echo "could not read the version from CMakeLists.txt" >&2; exit 1; }
# the release stage (round 190vr): set(LYNX_RELEASE_STAGE "beta") in CMakeLists.txt, the suffix of the release tag
STAGE="$(sed -n 's/^set(LYNX_RELEASE_STAGE "\([A-Za-z0-9.]*\)").*/\1/p' CMakeLists.txt)"

mkdir -p "$OUT/juce" "$OUT/app" "$OUT/shim"

# MinGW headers are lowercase; JUCE includes some with capitals (on Windows it does not matter).
echo '#include <dbghelp.h>' > "$OUT/shim/Dbghelp.h"
# Ableton Link (third_party/link, unmodified) includes Windows headers by their SDK capitals (round 190gl)
echo '#include <ws2tcpip.h>' > "$OUT/shim/WS2tcpip.h"
echo '#include <winsock2.h>' > "$OUT/shim/WinSock2.h"
echo '#include <windows.h>' > "$OUT/shim/Windows.h"

MODULES=(juce_core juce_data_structures juce_events juce_graphics juce_gui_basics juce_gui_extra
         juce_audio_basics juce_audio_devices juce_audio_formats juce_audio_processors juce_audio_utils juce_dsp juce_opengl)

{
    echo '#pragma once'
    echo '#define JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED 1'
    echo '#define JUCE_STANDALONE_APPLICATION 1'
    echo '#define JUCE_USE_CURL 0'
    echo '#define JUCE_WEB_BROWSER 0'
    echo '#define JUCE_USE_WINDOWS_MEDIA_FORMAT 0'
    echo '#define JUCE_PLUGINHOST_VST3 1'
    echo '#define JUCE_PLUGINHOST_ARA 1' # ARA 2 hosting (round 190kx; Celemony's ARA SDK headers in third_party/ara)
    echo '#define JUCE_ASIO 1'
    echo '#define JUCE_USE_MP3AUDIOFORMAT 0' # MP3: src/engine/Mp3Format (minimp3), round 157b
    echo '#define JUCE_APPLICATION_NAME_STRING "LYNX"'
    echo "#define JUCE_APPLICATION_VERSION_STRING \"$VERSION\""
    echo "#define LYNX_RELEASE_STAGE \"$STAGE\""
    for m in "${MODULES[@]}"; do echo "#define JUCE_MODULE_AVAILABLE_$m 1"; done
} > "$OUT/JuceConfig.h.new"
# only replace the file if it changed, so the module cache is not invalidated
cmp -s "$OUT/JuceConfig.h.new" "$OUT/JuceConfig.h" 2>/dev/null && rm "$OUT/JuceConfig.h.new" || mv "$OUT/JuceConfig.h.new" "$OUT/JuceConfig.h"

# Release optimisation (round toolchain190gt; numbers in docs/PLATFORMS.md "Release optimisation"):
#  LYNX_WIN_OPT  the optimisation flags of LYNX's and JUCE's C++, default -O2. (zig gives -O3 the same code as -O2; a
#                real -O3 is "-O2 -Xclang -O3". -fno-math-errno gained nothing on Windows (-3..0 %) and on MinGW
#                it turns sin + cos of one value into a call of the C runtime's sincos. )
#  LYNX_WIN_LTO  thin = ThinLTO for LYNX's own objects (JUCE's modules stay out), default 0: measured on Windows it gained
#                0-14 % (streaming most) but made the FL Harmless engine 1.5x slower (fixed by keeping Harmless.cpp
#                out of it), for a 15-25 minute link. Default off (local and round builds); the release (release.yml,
#                round 190kz) builds with LYNX_WIN_OPT="-O2 -Xclang -O3" LYNX_WIN_LTO=thin: about 8 more minutes on
#                a 4-thread CI runner, nothing slower beyond the noise (table in docs/PLATFORMS.md).
#  LYNX_WIN_GC   1 = the link drops unreferenced code and folds identical functions (see "Linking" below), default 1.
# -ffp-contract=off always, as CMakeLists.txt does for Linux and macOS: no fused multiply-add, so the FL-exact engines keep
# their operation order whatever CPU the code is built for (baseline x86-64 has no FMA, so today it changes nothing).
LYNX_WIN_OPT="${LYNX_WIN_OPT:--O2}"
LYNX_WIN_LTO="${LYNX_WIN_LTO:-0}"
LYNX_WIN_GC="${LYNX_WIN_GC:-1}"
read -ra WIN_OPT <<< "$LYNX_WIN_OPT"
WIN_LTO=(); [[ "$LYNX_WIN_LTO" == thin ]] && WIN_LTO=(-flto=thin)
COMMON=(-target "$TARGET" -std=c++20 "${WIN_OPT[@]}" "${WIN_LTO[@]}" -ffp-contract=off -DNDEBUG=1 -fno-sanitize=undefined
        -include "$OUT/JuceConfig.h" -include cmake/mingw/mingw_compat.h
        -I"$OUT/shim" -I"$JUCE_DIR/modules" -I"$JUCE_DIR/modules/juce_audio_processors/format_types/VST3_SDK" -Ithird_party/ara -Ithird_party/clap/include -Ithird_party/wavpack/include -Ithird_party/vorbis/include -Ithird_party/opus/include -Ithird_party/lame/include -Ithird_party/asiosdk/common -Ithird_party/sse2neon -Ithird_party/pocketpy -Ithird_party/monocypher -Ithird_party/onnxruntime -Ithird_party/ysfx/include -DYSFX_API= -Isrc)
# The plugins (LYNX_BUILD_PLUGINS=1 below) link these objects with --gc-sections: with a section per function and per
# datum the linker drops what a plugin never reaches (round 180b measured 32 % on Linux). Plugin builds only, so the app's
# objects and their cache entries stay as they are (LYNX_PLUGIN_SECTIONS=0 turns it off).
if [[ "$LYNX_WIN_GC" == 1 || ( "${LYNX_BUILD_PLUGINS:-0}" == 1 && "${LYNX_PLUGIN_SECTIONS:-1}" == 1 ) ]]; then
    COMMON+=(-ffunction-sections -fdata-sections -faddrsig)
fi

# juce_gui_basics, juce_audio_processors, juce_graphics and juce_events are compiled from patched copies
# (cmake/LynxPatchJuce.cmake: issue #11 drag & drop and menu fixes; issue #70 VST3 note ids; issue #63 VST3 note
# tuning; round 174e2 Direct2D image readback; issue #32 the message dispatch hook of the plugin window crash guard;
# juce_audio_devices: issue #134 the Windows Audio channel probe), so
# the JUCE checkout itself is never modified. The copies are only replaced when their patched sources change (module cache).
GUI_BASICS_SRC="$JUCE_DIR/modules/juce_gui_basics"
AUDIO_PROCESSORS_SRC="$JUCE_DIR/modules/juce_audio_processors"
GRAPHICS_SRC="$JUCE_DIR/modules/juce_graphics"
EVENTS_SRC="$JUCE_DIR/modules/juce_events"
AUDIO_DEVICES_SRC="$JUCE_DIR/modules/juce_audio_devices"
CORE_SRC="$JUCE_DIR/modules/juce_core" # (round 190la: fix 44, the timed waits)
AUDIO_FORMATS_SRC="$JUCE_DIR/modules/juce_audio_formats" # (round 192d: fix 691)
CMAKE="${CMAKE:-$(command -v cmake || ls "$HOME"/opt/cmake-*/bin/cmake 2>/dev/null | head -n 1)}"
if [[ -n "$CMAKE" ]]; then
    rm -rf "$OUT/juce-patched.new"
    mkdir -p "$OUT/juce-patched.new/modules"
    cp -r "$JUCE_DIR/modules/juce_gui_basics" "$JUCE_DIR/modules/juce_audio_processors" "$JUCE_DIR/modules/juce_graphics" "$JUCE_DIR/modules/juce_events" "$JUCE_DIR/modules/juce_audio_devices" "$JUCE_DIR/modules/juce_core" "$JUCE_DIR/modules/juce_audio_formats" "$OUT/juce-patched.new/modules/"
    "$CMAKE" -DJUCE_DIR="$OUT/juce-patched.new" -P cmake/LynxPatchJuce.cmake
    if diff -rq "$OUT/juce-patched.new" "$OUT/juce-patched" >/dev/null 2>&1; then
        rm -rf "$OUT/juce-patched.new"
    else
        rm -rf "$OUT/juce-patched" && mv "$OUT/juce-patched.new" "$OUT/juce-patched"
        rm -f "$OUT/juce/juce_gui_basics.o" "$OUT/juce/juce_audio_processors.o" "$OUT/juce/juce_graphics.o" "$OUT/juce/juce_events.o" "$OUT/juce/juce_audio_devices.o" "$OUT/juce/juce_core.o" "$OUT/juce/juce_audio_formats.o"
    fi
    GUI_BASICS_SRC="$OUT/juce-patched/modules/juce_gui_basics"
    AUDIO_PROCESSORS_SRC="$OUT/juce-patched/modules/juce_audio_processors"
    GRAPHICS_SRC="$OUT/juce-patched/modules/juce_graphics"
    EVENTS_SRC="$OUT/juce-patched/modules/juce_events"
    AUDIO_DEVICES_SRC="$OUT/juce-patched/modules/juce_audio_devices"
    CORE_SRC="$OUT/juce-patched/modules/juce_core"
    AUDIO_FORMATS_SRC="$OUT/juce-patched/modules/juce_audio_formats"
else
    echo "warning: cmake not found; JUCE's drag & drop fixes (cmake/LynxPatchJuce.cmake) are not applied" >&2
fi

# Shared object cache (2026-11-02): JUCE and the third-party C libraries are the same in every worktree, so each object
# is compiled once per key into $LYNX_OBJ_CACHE (default ~/.cache/lynx-objcache) and copied from there by every other
# build. The key hashes the zig version, the target, the whole compile command (with $OUT normalised), JuceConfig.h,
# mingw_compat.h, the patched juce_gui_basics and the third-party sources. Concurrent builds: one compiles a key under
# its flock, the others wait and copy; objects enter the cache by an atomic rename. LYNX_OBJ_CACHE=off disables it.
OBJ_CACHE="${LYNX_OBJ_CACHE:-$HOME/.cache/lynx-objcache}"
ZIG_VERSION="$("$ZIG" version)"
tree_hash() { (cd "$1" && find . -type f | LC_ALL=C sort | xargs -d '\n' sha256sum | sha256sum | cut -c1-64); }
# cached <obj> <key material...> -- <compile command writing <obj>...>
cached() {
    local obj="$1" parts=()
    shift
    while [[ "$1" != -- ]]; do parts+=("$1"); shift; done
    shift
    if [[ "$OBJ_CACHE" == off ]]; then "$@"; return; fi
    local cmd="$*" key name
    key="$(printf '%s\n' "$ZIG_VERSION" "$TARGET" "${parts[@]}" "${cmd//$OUT/@OUT@}" | sha256sum | cut -c1-32)"
    name="$(basename "$obj" .o)-$key"
    mkdir -p "$OBJ_CACHE"
    # a hit replays the compiler's warnings and refreshes the entry's date (entries unused for 10 days are pruned)
    # (-s, not -f: an empty object left by a crash or a full disk is not a hit; it is compiled again and replaced)
    if [[ -s "$OBJ_CACHE/$name.o" ]] && cp "$OBJ_CACHE/$name.o" "$obj.tmp$$" && mv "$obj.tmp$$" "$obj"; then
        touch "$OBJ_CACHE/$name.o"; cat "$OBJ_CACHE/$name.err" 2>/dev/null >&2 || true; return 0
    fi
    (
        flock 9
        if [[ -s "$OBJ_CACHE/$name.o" ]]; then cp "$OBJ_CACHE/$name.o" "$obj.tmp$$" && mv "$obj.tmp$$" "$obj" && { cat "$OBJ_CACHE/$name.err" 2>/dev/null >&2 || true; }; exit; fi
        "$@" 2> "$obj.err$$"; rc=$?
        cat "$obj.err$$" >&2
        [[ $rc == 0 ]] || { rm -f "$obj.err$$"; exit $rc; }
        [[ -s "$obj" ]] || { rm -f "$obj.err$$"; echo "error: $obj is empty after a successful compile (disk full?)" >&2; exit 1; }
        mv "$obj.err$$" "$OBJ_CACHE/$name.err"
        cp "$obj" "$OBJ_CACHE/.$name.$$" && mv "$OBJ_CACHE/.$name.$$" "$OBJ_CACHE/$name.o"
    ) 9> "$OBJ_CACHE/$name.lock"
}
# cached_pp <obj> -- <compile command>: for the app sources, keyed by the preprocessed source (-E -P: every header it
# includes, every macro), so an unchanged file is copied from the cache in any worktree and a header change recompiles
# exactly the files that see it. (zig does not cache -c compiles: before this, every Windows build recompiled ~260 files.)
cached_pp() {
    local obj="$1" pp=() skip=0 a h
    shift 2
    if [[ "$OBJ_CACHE" == off ]]; then "$@"; return; fi
    for a in "$@"; do
        if [[ $skip == 1 ]]; then skip=0; continue; fi
        case "$a" in -c) ;; -o) skip=1 ;; *) pp+=("$a") ;; esac
    done
    h="$("${pp[@]}" -E -P -w -o - 2>/dev/null | sha256sum | cut -c1-64)"
    # (no output: the preprocessor failed, let the compiler report it)
    [[ -n "$h" && "$h" != e3b0c44298fc1c14* ]] || { "$@"; return; }
    cached "$obj" "pp=$h" -- "$@"
}
JUCE_KEY="$JUCE_DIR $(cat "$OUT/JuceConfig.h" cmake/mingw/mingw_compat.h "$OUT/shim/Dbghelp.h" "$JUCE_DIR/modules/juce_core/system/juce_StandardHeader.h" | sha256sum | cut -c1-64)"
GUI_BASICS_KEY="$(tree_hash "$GUI_BASICS_SRC")"
AUDIO_PROCESSORS_KEY="$(tree_hash "$AUDIO_PROCESSORS_SRC")"
GRAPHICS_KEY="$(tree_hash "$GRAPHICS_SRC")"
EVENTS_KEY="$(tree_hash "$EVENTS_SRC")"
AUDIO_DEVICES_KEY="$(tree_hash "$AUDIO_DEVICES_SRC")"
CORE_KEY="$(tree_hash "$CORE_SRC")"
AUDIO_FORMATS_KEY="$(tree_hash "$AUDIO_FORMATS_SRC")"
export ZIG OUT JUCE_DIR TARGET GUI_BASICS_SRC AUDIO_PROCESSORS_SRC GRAPHICS_SRC EVENTS_SRC AUDIO_DEVICES_SRC CORE_SRC AUDIO_FORMATS_SRC OBJ_CACHE ZIG_VERSION JUCE_KEY GUI_BASICS_KEY AUDIO_PROCESSORS_KEY GRAPHICS_KEY EVENTS_KEY AUDIO_DEVICES_KEY CORE_KEY AUDIO_FORMATS_KEY
export -f cached cached_pp
mkdir -p "$OBJ_CACHE" && find "$OBJ_CACHE" -maxdepth 1 -type f -mtime +10 -delete 2>/dev/null || true
export COMMON_STR="${COMMON[*]}"
# JUCE's modules without LTO (round toolchain190gt): LYNX's audio code is in LYNX's own objects, and the big unity modules
# made the ThinLTO link several times longer for UI code
JUCE_COMMON=(); for a in "${COMMON[@]}"; do [[ "$a" == -flto* ]] || JUCE_COMMON+=("$a"); done
export JUCE_COMMON_STR="${JUCE_COMMON[*]}"
export NOLTO_COMMON_STR="$JUCE_COMMON_STR"
# LYNX_WIN_LTO_SKIP: LYNX sources compiled outside ThinLTO (plain objects in the same link), space-separated.
# LYNX_WIN_LTO_SCOPE: all = every LYNX source in ThinLTO; core = only the engine's (src/core, src/flp: the audio code),
# the UI and the rest as plain objects: the link's LTO back end then has about half the code to optimise.
export LYNX_WIN_LTO_SKIP="${LYNX_WIN_LTO_SKIP-src/core/Harmless.cpp}"
export LYNX_WIN_LTO_SCOPE="${LYNX_WIN_LTO_SCOPE:-all}"

echo "Compiling JUCE modules (cached)..."
# the modules and the extra units JUCE's CMake compiles along with them, in one parallel pool
for m in "${MODULES[@]}" juce_core_CompilationTime juce_graphics_Harfbuzz juce_graphics_Sheenbidi juce_audio_processors_ara; do echo "$m"; done | xargs -P "$JOBS" -I{} bash -c '
    m={}; obj="$OUT/juce/$m.o"
    if [[ ! -f "$obj" || ( "$OUT/JuceConfig.h" -nt "$obj" && "$m" != juce_graphics_Sheenbidi ) ]]; then
        echo "  JUCE $m"
        extra=""
        # JUCE ASIO uses MSVC __try/__except: clang accepts it with -fms-extensions, but on MinGW it does not catch
        # (a driver crashing while being opened/closed is not contained in this build; the MSVC build keeps the guard)
        [[ "$m" == juce_audio_devices ]] && extra="-fms-extensions -DJUCE_DONT_AUTOLINK_TO_WIN32_LIBRARIES=1"
        src="$JUCE_DIR/modules/$m/$m.cpp"
        key="$JUCE_KEY"
        [[ "$m" == juce_gui_basics ]] && src="$GUI_BASICS_SRC/$m.cpp" && key="$JUCE_KEY $GUI_BASICS_KEY"
        [[ "$m" == juce_audio_processors ]] && src="$AUDIO_PROCESSORS_SRC/$m.cpp" && key="$JUCE_KEY $AUDIO_PROCESSORS_KEY"
        [[ "$m" == juce_graphics ]] && src="$GRAPHICS_SRC/$m.cpp" && key="$JUCE_KEY $GRAPHICS_KEY"
        [[ "$m" == juce_events ]] && src="$EVENTS_SRC/$m.cpp" && key="$JUCE_KEY $EVENTS_KEY"
        [[ "$m" == juce_audio_devices ]] && src="$AUDIO_DEVICES_SRC/$m.cpp" && key="$JUCE_KEY $AUDIO_DEVICES_KEY"
        [[ "$m" == juce_core ]] && src="$CORE_SRC/$m.cpp" && key="$JUCE_KEY $CORE_KEY"
        [[ "$m" == juce_audio_formats ]] && src="$AUDIO_FORMATS_SRC/$m.cpp" && key="$JUCE_KEY $AUDIO_FORMATS_KEY"
        case "$m" in
            juce_core_CompilationTime) src="$JUCE_DIR/modules/juce_core/$m.cpp" ;;
            juce_graphics_Harfbuzz) src="$JUCE_DIR/modules/juce_graphics/$m.cpp" ;;
            juce_audio_processors_ara) src="$AUDIO_PROCESSORS_SRC/$m.cpp"; key="$JUCE_KEY $AUDIO_PROCESSORS_KEY" ;; # (ARA hosting, round 190kx)
        esac
        if [[ "$m" == juce_graphics_Sheenbidi ]]; then
            cached "$obj" "$JUCE_DIR" -- "$ZIG" cc -target "$TARGET" -O2 -w -DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -I"$JUCE_DIR/modules" -c "$JUCE_DIR/modules/juce_graphics/juce_graphics_Sheenbidi.c" -o "$obj"
        else
            cached "$obj" "$key" -- $ZIG c++ $JUCE_COMMON_STR $extra -w -c "$src" -o "$obj"
        fi
    fi'

APP_SOURCES=(src/Main.cpp
             src/engine/RemotePatternControl.cpp src/engine/RemoteControl.cpp src/engine/RemoteProjectControl.cpp src/engine/RemoteProjectDocument.cpp
             src/engine/RemotePluginControl.cpp src/engine/RemoteInstrumentControl.cpp src/engine/RemotePlaylistControl.cpp
             src/engine/GeneratorCatalog.cpp src/ui/RemoteControlSettings.cpp src/ui/MappingCurve.cpp
             src/engine/RemoteOsc.cpp src/engine/RemoteWeb.cpp src/ui/RemoteOscDialog.cpp
             src/engine/AudioEngine.cpp src/engine/AudioEngineSession.cpp src/engine/ChannelRackProcessor.cpp src/engine/Metronome.cpp
             src/engine/SampleLibrary.cpp src/engine/WavPackFormat.cpp src/engine/Mp3Format.cpp src/engine/ProjectFile.cpp src/engine/ProjectDowngrade.cpp src/engine/ProjectPackage.cpp src/engine/PluginHost.cpp src/engine/AraHost.cpp src/engine/AraTest.cpp src/engine/PluginSandbox.cpp src/engine/SandboxWorker.cpp src/engine/Bridge32Test.cpp src/engine/Exporter.cpp src/engine/VideoWriter.cpp src/engine/AacEncoder.cpp src/engine/AacEncoderWindows.cpp src/engine/FlStudioExport.cpp src/engine/StreamPrefetcher.cpp src/engine/DllAsioDevice.cpp src/engine/PipeWireDevice.cpp src/platform/LinuxRealtime.cpp src/engine/ClapFormat.cpp src/engine/Vst2Format.cpp src/engine/JsfxFormat.cpp src/ui/JsfxPanel.cpp src/ui/JsfxDisplay.cpp src/ui/JsfxDisplayTest.cpp src/ui/JsfxFonts.cpp src/core/Jsfx.cpp src/engine/MidiFileIo.cpp src/engine/AudioLogger.cpp src/engine/PreviewPlayer.cpp src/engine/OpusFormat.cpp
             src/ui/MainComponent.cpp src/ui/PluginKeysTest.cpp src/ui/ZOrder191Test.cpp src/ui/Lv2WindowTest.cpp src/ui/ChannelRackComponent.cpp src/ui/PianoRollComponent.cpp src/ui/PlaylistComponent.cpp src/ui/AraMenu.cpp src/ui/LoopInfo.cpp src/ui/PatternBlocksView.cpp src/ui/MixerRowsView.cpp src/ui/RoutingCablesView.cpp src/ui/MacMenuBar.cpp src/ui/ClipGridComponent.cpp src/ui/GroovePoolComponent.cpp src/ui/DetailView.cpp src/ui/ClipAudioPanel.cpp src/ui/SessionMixer.cpp src/ui/MapMode.cpp src/ui/MidiToolsPanel.cpp src/ui/MixerComponent.cpp src/ui/SlotCopyDrag.cpp src/ui/QuickPick.cpp src/ui/PluginWindow.cpp src/ui/CloseRescue.cpp src/ui/PluginPresetMenu.cpp src/ui/GeneratorPresetMenu.cpp src/ui/ProjectLoading.cpp src/ui/WindowOwner.cpp src/ui/ParametricEqEditor.cpp src/ui/FacetEqEditor.cpp src/ui/ProEditors.cpp src/ui/PluginHeader.cpp src/ui/PluginSkin.cpp src/ui/ExportDialog.cpp src/ui/FlStudioExportDialog.cpp src/ui/AlsExportDialog.cpp src/ui/DawProjectExport.cpp src/ui/FlmExportDialog.cpp src/ui/StemExtract.cpp src/ui/SmartJob.cpp src/ui/SlicePreview.cpp src/ui/AudioToMidi.cpp src/ui/AutoSamplerDialog.cpp src/ui/AutomationUi.cpp src/ui/ChannelSettings.cpp src/ui/ChordHelper.cpp src/ui/BrowserComponent.cpp src/ui/SampleProperties.cpp src/ui/Theme.cpp src/ui/Icons.cpp src/ui/I18n.cpp src/ui/EditorTools.cpp src/ui/WorkflowExtras.cpp src/ui/WriteBlockedDialog.cpp src/ui/KeyFocus.cpp src/ui/TouchInput.cpp src/ui/TextFitProbe.cpp
             src/core/RollingAudioLog.cpp src/core/ChordReadout.cpp src/core/CacheCheck.cpp src/core/Song.cpp src/core/MarkerPlan.cpp src/core/MeterGrid.cpp src/core/Scheduler.cpp src/core/ClipLauncher.cpp src/core/SessionOps.cpp src/core/DrawMode.cpp src/core/AutoPointEdit.cpp src/core/RemoteMap.cpp src/core/Groove.cpp src/core/Performance.cpp src/core/Patcherize.cpp src/core/Instruments.cpp src/core/RackRenderer.cpp src/core/LoadTrace.cpp src/core/ModuleWarmup.cpp src/core/RenderAhead.cpp
             src/core/FlpImport.cpp src/core/FlpExport.cpp src/core/XmlLite.cpp src/core/Gzip.cpp src/core/AlsImport.cpp src/core/AlsDevices.cpp src/core/AlsDevicesLot2.cpp src/core/AlsDevicesLot3.cpp src/core/AlsDevicesLot4.cpp src/core/AlsDevicesLot5.cpp src/core/AlsExport.cpp src/core/FlmFormat.cpp src/core/FlmImport.cpp src/core/FlmExport.cpp src/core/ModulatorExport.cpp src/core/BandFormat.cpp src/core/BandImport.cpp src/core/FlmEffects.cpp src/core/FlmNoteFx.cpp src/core/FlmDwSampler.cpp src/core/FlmSlicer.cpp src/flp/FlpWrite.cpp src/core/Effects.cpp src/core/NoteEdit.cpp src/core/Recorder.cpp src/core/TakeRecording.cpp src/core/WriteBlock.cpp src/core/Comping.cpp src/core/Pdc.cpp src/core/WorkerPool.cpp src/core/OverloadGuard.cpp src/core/TimeStretch.cpp src/core/SliceStretch.cpp src/core/StretchDefer.cpp src/core/WarpEngines.cpp src/core/Arpeggiator.cpp src/core/SynthPresets.cpp src/core/Slicer.cpp src/core/AudioToMidi.cpp src/core/Templates.cpp src/core/FlWrapper.cpp src/core/FlEffects.cpp src/core/Effector.cpp src/core/VintagePhaser.cpp src/core/EmphasizerFx.cpp src/core/EmphasisFx.cpp src/core/TransporterFl.cpp src/core/EmphasisEngine.cpp src/core/FreqShifterFl.cpp src/core/LowLifterFl.cpp src/core/FlLegacyFx.cpp src/core/PocketFx.cpp src/core/PocketMultiFx.cpp src/core/PocketFxC.cpp src/core/PocketFxD.cpp src/core/PocketFxE.cpp src/core/PocketReverb.cpp src/core/PocketFxB.cpp src/core/PocketFxA.cpp src/core/Reeverb2.cpp src/core/LuxeVerb.cpp src/core/IldspMath.cpp src/core/ConvolverFx.cpp src/core/EquoFx.cpp src/core/PitchShifterFl.cpp src/core/SimSynth.cpp src/core/Wasp.cpp src/core/Granulizer.cpp src/core/Drumaxx.cpp src/core/FruityFilters.cpp src/core/NewtoneFx.cpp src/core/EdisonFx.cpp src/core/VocalPitch.cpp src/core/LynxTune.cpp src/core/LynxVerbs.cpp src/core/NebulaCloud.cpp src/core/MixSuite.cpp src/core/VoiceMatch.cpp src/core/EchoSuite.cpp src/core/LovePhilter.cpp src/core/DistructorFx.cpp src/core/MultibandDelayFx.cpp src/core/FrequencySplitter.cpp src/core/Slayer.cpp src/core/FlangusFastDist.cpp src/core/FruityPhaser.cpp src/core/FruityDelayBank.cpp src/core/FruityMultiband.cpp src/core/Vocodex.cpp src/core/FruityVocoder.cpp src/core/DelphiMath.cpp src/core/MaximusFx.cpp src/core/ParametricEqFl.cpp src/core/ParametricEqLinear.cpp src/core/FruityBasicFx.cpp src/core/TransistorBass.cpp src/core/GrossBeat.cpp src/core/StereoFx.cpp src/core/FruityDelay.cpp src/core/FruityShapers.cpp src/core/ChorusFx.cpp src/core/FruityDynamics.cpp src/core/FlSamplers.cpp src/core/FlSynths.cpp src/core/FlSytrus.cpp src/core/FlGenerators.cpp src/core/PhysicalModels.cpp src/core/DrumSynthLive.cpp src/core/SytrusEngine.cpp src/core/Harmless.cpp src/core/HarmlessFx.cpp src/core/Harmor.cpp src/core/Gms.cpp src/core/Morphine.cpp src/core/Ogun.cpp src/core/Toxic.cpp src/core/ToxicFx.cpp src/core/FruitKick.cpp src/core/BassDrum.cpp src/core/MiniSynth.cpp src/core/Dx10.cpp src/core/Kepler.cpp src/core/PoiZone.cpp src/core/FlPatcher.cpp src/core/Patcher.cpp src/core/Vfx.cpp src/core/VfxSequencer.cpp src/core/Inflate.cpp src/core/WavPack.cpp src/flp/Flp.cpp src/core/EmberClassic.cpp src/core/RhythmPan.cpp src/core/VoxStrip.cpp src/core/Rack.cpp src/core/Fpc.cpp src/core/FpcInstrument.cpp src/core/FpcEnvelope.cpp src/core/BlxImport.cpp src/core/RegionLoop.cpp src/core/SmartControls.cpp src/core/FactoryContent.cpp src/core/LoopKeywords.cpp src/core/SampleProps.cpp src/core/EdisonView.cpp src/core/HarmorResynth.cpp
             src/platform/MingwFixes.cpp)

# workflow shell: core (key map, workspace layout, rack operations) and UI (workspace desktop, control contract)
APP_SOURCES+=(src/core/DrumControls.cpp src/core/BankStates.cpp src/core/DrumBanks.cpp src/core/LynxDrums.cpp)
APP_SOURCES+=(src/core/KeyMap.cpp src/core/OsKeys.cpp src/core/KeyText.cpp src/core/PresetCycle.cpp src/core/Sfz.cpp src/core/Workspace.cpp src/core/RackOps.cpp src/core/PlaylistTrackOps.cpp src/core/ChannelMiscFx.cpp src/core/MidiImport.cpp src/ui/Workspace.cpp src/ui/NativeChild.cpp src/ui/DockPaintCheck.cpp src/ui/MotionOverlay.cpp src/ui/ExternalDrag.cpp src/ui/ExternalDragX11.cpp src/ui/ValueControl.cpp src/ui/Dialogs.cpp)
# Wave Traveller (round 167f)
APP_SOURCES+=(src/core/WaveTraveller.cpp src/ui/WaveTravellerEditor.cpp)
APP_SOURCES+=(src/core/PolyEdit.cpp src/ui/PolyEditor.cpp third_party/pitchnet-poly/PolyEngine.cpp third_party/pitchnet-poly/PolyExtraction.cpp third_party/pitchnet-poly/PolyPurifier.cpp third_party/pitchnet-poly/PolyRenderer.cpp third_party/pitchnet-poly/PolySoundModel.cpp third_party/pitchnet-poly/PolySpectral.cpp third_party/pitchnet-poly/PolyLazy.cpp) # polyphonic note editor (round 190lk)
APP_SOURCES+=(src/core/DawProject.cpp src/core/ZipLite.cpp) # DAWproject import / export (round 190jf, B22)
APP_SOURCES+=(src/core/FruitySlicer.cpp src/core/FruitySlicer2.cpp src/ui/FruitySlicerEditor.cpp)
# FL's Envelope / instrument settings page of the plugin voice processor (round 190f)
APP_SOURCES+=(src/ui/FlVoicePanel.cpp)
APP_SOURCES+=(src/core/Slicex.cpp src/core/SlicexEngine.cpp)
APP_SOURCES+=(src/core/SlicexInstrument.cpp)
APP_SOURCES+=(src/ui/SlicexEditor.cpp)
APP_SOURCES+=(src/ui/FpcEditor.cpp) # round 190q
APP_SOURCES+=(src/ui/TetraEditor.cpp) # round 190hs
APP_SOURCES+=(src/ui/LynxModelEditor.cpp) # round 190ni
APP_SOURCES+=(src/ui/DirectWaveEditor.cpp) # round 190hz
APP_SOURCES+=(src/ui/HelixEditor.cpp) # round 190ja
APP_SOURCES+=(src/ui/BraidMatrix.cpp) # round 190xs
APP_SOURCES+=(src/ui/ActionSearch.cpp) # round 190nq (#228)
APP_SOURCES+=(src/ui/Onboarding.cpp src/ui/MainOnboarding.cpp src/ui/DemoMode.cpp) # round 190np (first-run onboarding, --demo)
APP_SOURCES+=(src/ui/MainDiscover.cpp) # round 191u (the discoverability package: palette rows, start-page strip, tips)
# Windows file association (.lynx) and its icon
APP_SOURCES+=(src/platform/FileTypes.cpp src/platform/Paths.cpp src/platform/DialogProbe.cpp src/platform/Package.cpp src/platform/NativeEmbed.cpp)
# SEH guard around calls into hosted plugins (round 111): the only unit built with -fms-extensions (__try / __except)
APP_SOURCES+=(src/platform/CrashGuard.cpp)
# issue #359 (round 190th): the child-process hygiene of the Linux build (an empty stub on Windows; CMakeLists.txt adds it to the executable only)
APP_SOURCES+=(src/platform/ChildHygiene.cpp)
# issue #366 (round 190tp): the files copied in Explorer (CF_HDROP), for Ctrl+V
APP_SOURCES+=(src/platform/OsClipboardFiles.cpp)
# workflow P2: core (note tools, mixer operations, history labels, browser search)
APP_SOURCES+=(src/core/NoteTools.cpp src/core/MidiTools.cpp src/core/MidiGenerate.cpp src/core/PianoRollTools.cpp src/core/EventEdit.cpp src/core/AudioEdit.cpp src/core/AudioEditTools.cpp src/core/FlAutoSlicer.cpp src/core/MixerOps.cpp src/core/History.cpp src/core/SearchQuery.cpp src/core/SearchIndex.cpp src/core/SearchService.cpp src/core/BrowserView.cpp src/core/EffectPresets.cpp src/core/PluginPresets.cpp src/core/GeneratorPresets.cpp src/core/ParamHelp.cpp)
# workflow P2: UI (note tool dialogs, tool windows, undo history, quick-add palette)
APP_SOURCES+=(src/ui/NoteToolDialogs.cpp src/ui/PianoRollScripts.cpp src/ui/MidiClipboard.cpp src/ui/AudioClipboard.cpp src/ui/EventEditor.cpp src/ui/AudioEditor.cpp src/ui/AudioEditorTools.cpp src/ui/ArticulatorTools.cpp src/ui/ToolWindow.cpp src/ui/DeleteFade.cpp src/ui/StartPage.cpp src/ui/TempoTapper.cpp src/ui/TempoDetectionDialog.cpp src/ui/HistoryPanel.cpp src/ui/VersionsPanel.cpp src/ui/PluginsOffPanel.cpp src/ui/QuickAddPalette.cpp src/ui/PluginPickerView.cpp src/ui/PickerLook.cpp src/ui/ProjectPickerView.cpp src/ui/PluginThumbs.cpp)
# start-up: splash screen and its procedurally synthesised sound
APP_SOURCES+=(src/core/StartupSound.cpp src/core/Speech.cpp src/core/SpeechRules.cpp src/ui/Splash.cpp src/ui/SpeechDialog.cpp)
# main window chrome: hint bar and toolbar widgets
APP_SOURCES+=(src/ui/HintBar.cpp src/ui/Toolbar.cpp src/ui/MenuCustomUi.cpp src/ui/MenuEditorPage.cpp) # (round 190tr: Customize › Menus)
# FL's 3x Osc engine (REA round 47)
APP_SOURCES+=(src/core/ThreeOsc.cpp)
# FL Studio Mobile's GMSynth (round 190ab)
APP_SOURCES+=(src/core/GmsMobile.cpp)
APP_SOURCES+=(src/core/PocketSuperSaw.cpp)
# Tetra: LYNX's own FM synth and the import of Live's Operator onto it (round 190hs)
APP_SOURCES+=(src/core/FmSynth.cpp src/core/AlsDevicesFm.cpp)
# LYNX Model: LYNX's own physical-modelling instrument, mallets on a modal core (round 190ni)
APP_SOURCES+=(src/core/physmod/ModalBank.cpp src/core/physmod/LynxModel.cpp src/core/LynxModelBank.cpp)
# Track clips: "Clips own their notes" on FL's instrument tracks (round 190ne)
APP_SOURCES+=(src/core/TrackClips.cpp)
# The tracker editor and the module import (round 190nw)
APP_SOURCES+=(src/core/TrackerGrid.cpp src/core/ModuleImport.cpp src/ui/TrackerComponent.cpp)
APP_SOURCES+=(src/core/LmmsImport.cpp) # LMMS .mmp / .mmpz import (round 190tx, issue #362)
# Copy and paste between LYNX SHARE windows, the Window menu and the audio device hand-over (round 190nz, #232 stage 2)
APP_SOURCES+=(src/core/CrossPaste.cpp src/engine/CrossClipboard.cpp src/ui/WindowClipboard.cpp src/ui/LynxWindows.cpp src/ui/WindowAudio.cpp)
# Track versions and the import of tracks from another project (round 190pe, research190oe P20 / P11)
APP_SOURCES+=(src/core/TrackVersions.cpp src/core/TrackImport.cpp src/ui/TrackImportDialog.cpp)
# Automatic colours and icons by name (round 190od, #239)
APP_SOURCES+=(src/ui/AutoLookEditor.cpp)
# Helix: LYNX's own wavetable synth and the import of Live's Wavetable onto it (round 190ja)
APP_SOURCES+=(src/core/WavetableSynth.cpp src/core/WavetableTables.cpp src/core/WavetableUser.cpp src/core/AlsDevicesWt.cpp)
# Braid (Live's Meld) and the spectral effects' import, round 190ko
APP_SOURCES+=(src/core/Braid.cpp src/core/BraidParams.cpp src/core/AlsDevicesLot6.cpp src/core/AlsDevicesLot7.cpp src/core/AlsDevicesLot8.cpp)
# onboarding: FL Studio integration (plugin database, sample relocation), background scan, setup wizard
APP_SOURCES+=(src/core/FlPluginDb.cpp src/engine/FlStudio.cpp src/ui/SetupWizard.cpp)
APP_SOURCES+=(src/core/PluginCatalog.cpp src/ui/PluginPicker.cpp)
APP_SOURCES+=(src/core/PluginDbFolder.cpp)
APP_SOURCES+=(src/core/FolderWatcher.cpp)
APP_SOURCES+=(src/core/MissingFiles.cpp src/core/ProjectSafety.cpp src/ui/MissingFilesDialog.cpp src/ui/SettingsDialog.cpp)
APP_SOURCES+=(src/ui/ProjectFilesWindow.cpp) # round 191k-B (191h D4): File › Project files...
# Online Sessions P1: stable ids, parts, stand-ins, packages and their dialogs (round 168a)
APP_SOURCES+=(src/core/SessionIds.cpp src/core/SessionParts.cpp src/core/StandIns.cpp src/engine/SessionPack.cpp src/ui/SessionDialogs.cpp)
# Online Sessions P2: live sessions over the relay (round 169b)
APP_SOURCES+=(src/core/LiveSession.cpp src/core/LiveCrypto.cpp src/engine/LiveLink.cpp src/engine/LiveSessions.cpp src/engine/MediaPack.cpp src/ui/LiveChat.cpp src/engine/LiveTest.cpp src/engine/LiveSoak.cpp src/ui/LiveSessionUi.cpp)
# Online Sessions P5-A1: remote plugins (round 190ai)
APP_SOURCES+=(src/core/RemotePlugins.cpp src/engine/LiveRemotePlugins.cpp src/ui/LiveRemoteUi.cpp)
# round 190c: the device-change and short-export self-tests (issues #134, #138)
APP_SOURCES+=(src/engine/DeviceChangeTest.cpp src/engine/ShortExportTest.cpp)
APP_SOURCES+=(src/engine/ExportParityTest.cpp src/engine/InsertRecord190ubTest.cpp src/engine/LoopGuard191mTest.cpp src/engine/MidiRec191nTest.cpp src/engine/SamplerPitch190udTest.cpp src/engine/TempoStretch190unTest.cpp src/engine/Export397Test.cpp src/engine/Morphine399Test.cpp src/engine/UnicodePath190viTest.cpp src/engine/MidiHotplugTest.cpp src/engine/MidiOutPortTest.cpp src/engine/PadRecordTest.cpp src/engine/ShareMemoryTest.cpp)
# round 190rp: the crash-recovery round trip and the sample-0 start with latency (--selftest "stab190rp", --recoverytest)
APP_SOURCES+=(src/engine/RecoveryTest.cpp src/engine/SampleZeroTest.cpp src/engine/DeviceGuard.cpp)
# round 190az: a CLAP plugin deleted on another thread while the message thread is blocked
APP_SOURCES+=(src/engine/ClapTeardownTest.cpp)
APP_SOURCES+=(src/engine/RenderAgainTest.cpp) # round 190ou: offline renders made again (--renderagaintest, --selftest)
APP_SOURCES+=(src/engine/Determinism190poTest.cpp) # round 190po: one render on any threads (--determinismtest190po, --selftest)
APP_SOURCES+=(src/engine/RealtimeRates192fTest.cpp) # round 192f (#577): a real-time export carries the rate of the device
APP_SOURCES+=(src/ui/ModRing.cpp src/engine/Modulators190oxTest.cpp) # round 190ox: modulation rings, --selftest modulators190ox (rollup 0.1.31 step 6)
APP_SOURCES+=(src/engine/HostingTests.cpp) # (round 190jg: --sandboxgrouptest, --sandboxbench, --clapext, --automationtimingtest)
APP_SOURCES+=(src/engine/AuditW6.cpp src/engine/AuditW6F.cpp src/engine/AuditW6I.cpp src/engine/AuditW6J.cpp src/engine/AuditW6L.cpp) # (round 190wy: the audit W6 routes; added by round 190xu, the Windows link missed them)
# LYNX substitutes for missing third-party plugins (round 98)
APP_SOURCES+=(src/core/PluginSubstitutes.cpp)
# settings pages (General/Audio/MIDI), plugin manager, shortcut manager (round 82)
APP_SOURCES+=(src/core/ThemePalette.cpp src/ui/ThemeSettings.cpp src/ui/ColourPicker.cpp src/ui/TrackIcons.cpp)
# Loop Starter, local (round 168b)
APP_SOURCES+=(src/core/LoopStarter.cpp src/ui/LoopStarterWindow.cpp)
APP_SOURCES+=(src/core/SimpleTracks.cpp src/core/SimplePads.cpp src/core/SimpleSteps.cpp src/core/KeyFollow.cpp src/core/LoopAnalysis.cpp src/ui/SimpleWorkflow.cpp src/ui/FinishDock.cpp) # Simple workflow (rounds 184a, 189k)
APP_SOURCES+=(src/core/GoalKnobs.cpp src/core/ChainPresets.cpp src/core/SoundLibrary.cpp src/ui/SimpleDock.cpp src/ui/SimpleTuner.cpp) # Simple dock: effects, sounds (round 190bu)
APP_SOURCES+=(src/core/GamepadMap.cpp src/ui/GamepadInput.cpp) # game controller control (round 184a, S16)
APP_SOURCES+=(src/core/ControllerProfile.cpp src/core/ControllerSession.cpp src/engine/ControllerIo.cpp src/ui/ControllerBridge.cpp) # MIDI controller profiles (round 190aw)
APP_SOURCES+=(src/core/ExportBundle.cpp src/ui/OtherAppsExport.cpp) # Simple workflow: Export for other apps (round 184a, S9)
APP_SOURCES+=(src/ui/LyricsPanel.cpp src/ui/ReferenceMatchPanel.cpp src/ui/StartFromPanel.cpp) # lyrics, reference match, start from (round 190ch)
APP_SOURCES+=(src/ui/NotesPanel.cpp) # the Notes window (round 190tj, issue #358)
APP_SOURCES+=(src/ui/FirstSongTour.cpp) # the Simple workflow's Welcome screen and first-song tour (round 190dv)
APP_SOURCES+=(src/ui/SupportLynx.cpp) # Help › Support LYNX SHARE..., the About button and the start-up support note (round 190fq)
APP_SOURCES+=(src/ui/LatencyNotice.cpp) # the latency ping offered once per new audio device pair (round 190xd)
APP_SOURCES+=(src/core/Preferences.cpp src/core/MidiSync.cpp src/engine/MidiSyncIo.cpp src/ui/SettingsPages.cpp src/ui/Notices.cpp src/ui/HowTo.cpp src/ui/PluginManager.cpp src/ui/ShortcutManager.cpp src/ui/OsKeysUi.cpp)
APP_SOURCES+=(src/engine/AbletonLink.cpp) # Ableton Link (round 190gl; third_party/link, its own include paths below)
# spectral waveforms: band analysis, background cache and drawing
APP_SOURCES+=(src/core/WaveAnalysis.cpp src/core/Spectrogram.cpp src/ui/WaveformView.cpp)
# FL's Plucked!, Sawer and BeepMap engines (REA round 65)
APP_SOURCES+=(src/core/Plucked.cpp src/core/BeepMap.cpp src/core/Sawer.cpp)
# LYNX Soundfont: SF2 / SF3 player with a preset search (round 158, issue #6)
APP_SOURCES+=(src/core/SoundFont.cpp src/core/SoundFontLoad.cpp src/core/SoundFontIndex.cpp src/ui/SoundFontEditor.cpp)
# other samplers' instruments as DirectWave channels, NCW samples (round 190ii, issue #149)
APP_SOURCES+=(src/core/SamplerImport.cpp src/core/GigFile.cpp src/core/Ncw.cpp src/core/KontaktFile.cpp src/core/SamplerFormats.cpp src/core/SoundFontProgram.cpp src/engine/NcwFormat.cpp src/ui/SamplerImportUi.cpp)
APP_SOURCES+=(src/ui/VfxEditors.cpp)
# the Browser's "Find similar samples" (round 190as)
APP_SOURCES+=(src/core/SampleSimilarity.cpp)
# the embedded Python (pocketpy) and FL's VFX Script (round 165d)
APP_SOURCES+=(src/core/Python.cpp src/core/VfxScript.cpp src/core/EdisonScript.cpp src/core/ScriptDialog.cpp src/core/PianoRollScript.cpp)
# FL's sampler interpolation (REA round 69)
APP_SOURCES+=(src/core/FlResampler.cpp src/core/FlKeys.cpp)
# FL's Hardcore (REA round 71)
APP_SOURCES+=(src/core/HardcoreFx.cpp)
# LYNX's Facet EQ and Apex Limiter (round 99)
APP_SOURCES+=(src/core/FacetEq.cpp src/core/ApexLimiter.cpp src/core/Mastering.cpp src/core/MasterLooks.cpp)
# LYNX's dynamics suite and FabFilter state translation (round 108)
APP_SOURCES+=(src/core/DynamicsSuite.cpp src/core/FabFilterStates.cpp src/ui/DynamicsDisplays.cpp)
# LYNX's voice tools: Quell Denoiser, Gemini Doubler (round 119)
APP_SOURCES+=(src/core/VoiceTools.cpp)
# MIDI CC automation of hosted plugins, Formula Controller (round 133, issue #3)
APP_SOURCES+=(src/core/MidiControls.cpp src/core/MidiOut.cpp src/core/FormulaController.cpp src/ui/ControllerEditors.cpp src/ui/MidiOutEditor.cpp)
# controller links: Remote control settings window, mapping formula (round 190bt)
APP_SOURCES+=(src/core/LinkFormula.cpp src/ui/RemoteControl.cpp)
APP_SOURCES+=(src/core/VoiceShift.cpp)
# FL engines usable in native projects (round 142, issue #5)
APP_SOURCES+=(src/core/NativeEngines.cpp src/core/LynxBanks.cpp src/core/ModelParams.cpp src/core/FlInstall.cpp src/core/NativeData.cpp src/core/NativeDataSets.cpp src/core/TransistorBassBank.cpp src/core/MiniSynthBank.cpp src/core/SawerBank.cpp src/core/BassDrumBank.cpp src/core/NativeWavesGms.cpp src/core/GmsBank.cpp src/core/SytrusBank.cpp src/core/OgunBank.cpp src/core/MorphineBank.cpp src/core/NativeSlots.cpp src/core/NativeCabinets.cpp src/core/NativeKeys.cpp src/core/FlKeysBank.cpp src/core/KeplerBank.cpp src/core/SlayerBank.cpp src/core/HarmorBank.cpp src/core/ToxicBank.cpp src/core/PoiZoneBank.cpp src/core/ModelParamsSynths.cpp src/core/PluginLayoutSynths.cpp src/core/HarmlessBank.cpp src/core/Dx10Bank.cpp src/core/SimSynthBank.cpp src/core/BeepMapBank.cpp src/core/GranulizerBank.cpp src/core/HelixBank.cpp src/core/EngineLayouts.cpp src/ui/NewtoneEditor.cpp)
APP_SOURCES+=(src/core/Layer.cpp src/ui/LayerEditor.cpp) # FL's Layer channel (round 164)
APP_SOURCES+=(src/core/XyController.cpp src/core/FlCurve.cpp src/core/ControlSurface.cpp src/ui/Controllers164.cpp) # X-Y (-Z) Controller, Control Surface, Dashboard (round 164)
APP_SOURCES+=(src/core/VoltageController.cpp src/ui/VoltageEditor.cpp) # Voltage Controller (round 164)
# FL's DirectWave (REA round 72)
APP_SOURCES+=(src/core/DirectWave.cpp)
APP_SOURCES+=(src/core/DirectWaveState.cpp)
# Ogg Vorbis decoding as FL does (REA round 77)
APP_SOURCES+=(src/core/OggVorbis.cpp src/core/OpusDecode.cpp)
# export options + MP3, plugin performance monitor, clip properties / arrangements, new project, touch keyboard (round 84)
APP_SOURCES+=(src/core/ExportOptions.cpp src/core/Mp3Encoder.cpp src/core/Mp3Decoder.cpp src/core/PluginMonitor.cpp src/core/PlaylistOps.cpp src/core/QuickRender.cpp src/core/ProjectContents.cpp src/core/TempoDetect.cpp src/core/AudioFeatures.cpp src/core/KeyDetect.cpp src/core/OnsetDetect.cpp src/core/ChordDetect.cpp src/core/AutoWarp.cpp src/core/ScoreLog.cpp src/core/ChannelLoops.cpp src/core/PatternBlocks.cpp src/core/ChannelBurn.cpp src/core/AutoSampler.cpp src/core/RowGrid.cpp)
APP_SOURCES+=(src/ui/NewProjectDialog.cpp src/ui/SaveProjectDialog.cpp src/ui/ClipProperties.cpp src/ui/PluginMonitorWindow.cpp src/ui/TouchKeyboard.cpp)
# native plugin editors in FL's arrangement (round 93)
APP_SOURCES+=(src/core/PluginLayout.cpp src/core/StateParams.cpp src/ui/PluginEditors.cpp src/ui/PatcherEditor.cpp src/ui/RackEditor.cpp src/ui/DrumRackShot.cpp)
# crash / freeze reports: consent, anonymiser, upload, GitHub form (round 159)
APP_SOURCES+=(src/core/CrashReport.cpp src/ui/CrashReporter.cpp)
# opt-in anonymous session counter (round 190xv)
APP_SOURCES+=(src/ui/SessionCounter.cpp)
# in-app update check + Update button (round 166b)
APP_SOURCES+=(src/core/UpdateCheck.cpp src/core/PortableUpdate.cpp src/core/Minisign.cpp src/ui/Updater.cpp)
APP_SOURCES+=(src/core/AudioCheck.cpp src/ui/AudioCheck.cpp)
# visual plugins: Wave Candy, Visualizer, video export (round 164c)
APP_SOURCES+=(src/core/VisualFx.cpp src/ui/VisualEditors.cpp)
# FL plugins LYNX lacked: Mute 2, Big Clock, Tuner, HTML NoteBook (round 165g)
APP_SOURCES+=(src/core/FlExtraFx.cpp src/core/Scratcher.cpp src/core/Dvs.cpp src/core/Transmitter.cpp src/ui/FlExtraEditors.cpp src/core/VideoPlayer.cpp src/core/VideoTime.cpp src/core/VideoTrack.cpp src/core/VideoExport.cpp src/core/Adr.cpp src/core/DialogueAlign.cpp src/ui/VideoPlayerView.cpp src/ui/VideoMedia.cpp src/ui/VideoMediaWindows.cpp src/ui/VideoTracks.cpp src/ui/AdrWindow.cpp)
APP_SOURCES+=(src/core/VisualFx.cpp src/core/FruityDance.cpp src/ui/VisualEditors.cpp src/ui/VisualGl.cpp src/ui/DanceView.cpp)
APP_SOURCES+=(src/ui/CoachFind.cpp src/ui/ToolsGuide.cpp src/ui/MainToolsGuide.cpp) # round 190vg (the Tools guide)
APP_SOURCES+=(src/core/SampleAnalysis.cpp src/ui/AnalyseSample.cpp src/ui/RecentDownloads.cpp) # round 190vj (Analyse sample, Recent downloads)
APP_SOURCES+=(src/core/SoundStreams.cpp src/core/AudioTags.cpp src/engine/AudioConvert.cpp src/ui/ConvertWindow.cpp) # round 193c (Convert audio files)
# round 190xa (0.1.35 "Get from a link", part C): the user's own downloader, GitHub and site builds only. LYNX_DOWNLOADER=0
# builds the Microsoft Store's LYNX.exe without it: no Downloader sources, and the files that call it compile those lines
# out (they alone get -DLYNX_DOWNLOADER=1, so the other objects stay the same and come from the object cache)
LYNX_DOWNLOADER="${LYNX_DOWNLOADER:-1}"
DOWNLOADER_FILES=""
if [[ "$LYNX_DOWNLOADER" != 0 ]]; then
    APP_SOURCES+=(src/core/Downloader.cpp src/ui/Downloader.cpp)
    DOWNLOADER_FILES="src/Main.cpp src/ui/AnalyseSample.cpp src/ui/SettingsDialog.cpp src/ui/MainComponent.cpp src/ui/I18n.cpp src/ui/Downloader.cpp"
fi
export DOWNLOADER_FILES
# Round 191h-C (audit J-updater 237afb): LYNX_UPDATER_TEST_KEY=1 = a CI test build whose src/ui/Updater.cpp trusts a second
# update key in test mode (CMakeLists.txt's option of the same name says why); never in a release
LYNX_UPDATER_TEST_KEY="${LYNX_UPDATER_TEST_KEY:-0}"
if [[ "$LYNX_UPDATER_TEST_KEY" == 1 ]]; then
    [[ "${GITHUB_REF:-}" == refs/tags/* ]] && { echo "LYNX_UPDATER_TEST_KEY is for CI test builds, never for a release ($GITHUB_REF)" >&2; exit 1; }
    echo "the update test key: IN (a CI test build; never ship it)"
fi
export LYNX_UPDATER_TEST_KEY
echo "the downloader: $([[ "$LYNX_DOWNLOADER" != 0 ]] && echo "in (GitHub / site build)" || echo "out (Microsoft Store build)")"
APP_SOURCES+=(src/core/ClipTools.cpp src/ui/ClipToolsDialog.cpp) # round 190xy (#367: Tame sibilance, Level the clip)
APP_SOURCES+=(src/ui/VocalAlignDialog.cpp) # round 192f (#550: Align to a lead vocal)
APP_SOURCES+=(src/ui/EditorCloseStorm.cpp) # round 192a (--editorstorm)
APP_SOURCES+=(src/core/FpcEnvelopeEdit.cpp src/core/RawMidi.cpp src/engine/RawMidiInput.cpp src/ui/WindowHints.cpp src/ui/WindowHintsX11.cpp src/ui/MacUpdateInstall.cpp src/ui/PortableUpdateInstall.cpp) # round 190xm (#472 FPC envelope, #474 raw MIDI, #487 #499 window hints, #441 mac update)
APP_SOURCES+=(src/ui/WaitClick.cpp) # round 192a (a click or Esc while a new plugin waits in line)

for lib in wavpack vorbis opus lame pocketpy monocypher; do declare "TP_KEY_$lib=$(tree_hash third_party/$lib)"; done
TP_KEY_libxmp_lite="$(tree_hash third_party/libxmp-lite)"

echo "WavPack (decoder, C)..."
mkdir -p "$OUT/wavpack"
for f in third_party/wavpack/src/*.c; do
    obj="$OUT/wavpack/$(basename "$f" .c).o"
    if [[ ! -f "$obj" || "$f" -nt "$obj" ]]; then
        cached "$obj" "$TP_KEY_wavpack" -- "$ZIG" cc -target "$TARGET" -O2 -w -fwrapv -DHAVE___BUILTIN_CLZ=1 -Ithird_party/wavpack/include -Ithird_party/wavpack/src -c "$f" -o "$obj"
    fi
done

echo "libogg + libvorbis (decoder, C)..."
mkdir -p "$OUT/vorbis"
for f in third_party/vorbis/src/*.c; do
    [[ "$(basename "$f")" == lookup.c ]] && continue # (included by lsp.c)
    obj="$OUT/vorbis/$(basename "$f" .c).o"
    if [[ ! -f "$obj" || "$f" -nt "$obj" ]]; then
        cached "$obj" "$TP_KEY_vorbis" -- "$ZIG" cc -target "$TARGET" -O2 -w -ffp-contract=off -include third_party/vorbis/include/lynx_vorbis_prefix.h -Ithird_party/vorbis/include -Ithird_party/vorbis/src -c "$f" -o "$obj"
    fi
done

echo "libopus (Ogg Opus / WebM audio, C; round 190xc)..."
mkdir -p "$OUT/opus"
for f in third_party/opus/celt/*.c third_party/opus/silk/*.c third_party/opus/silk/float/*.c third_party/opus/src/*.c; do
    obj="$OUT/opus/$(echo "$f" | tr / _ | sed 's/\.c$//').o"
    if [[ ! -f "$obj" || "$f" -nt "$obj" ]]; then
        cached "$obj" "$TP_KEY_opus" -- "$ZIG" cc -target "$TARGET" -O2 -w -DOPUS_BUILD -DUSE_ALLOCA -DPACKAGE_VERSION='"1.5.2"' -DHAVE_LRINTF=1 -DHAVE_LRINT=1 -Ithird_party/opus/include -Ithird_party/opus/celt -Ithird_party/opus/silk -Ithird_party/opus/silk/float -Ithird_party/opus/src -Ithird_party/opus -c "$f" -o "$obj"
    fi
done

echo "LAME libmp3lame (MP3 encoder, C)..."
mkdir -p "$OUT/lame"
for f in third_party/lame/src/*.c; do
    obj="$OUT/lame/$(basename "$f" .c).o"
    if [[ ! -f "$obj" || "$f" -nt "$obj" ]]; then
        cached "$obj" "$TP_KEY_lame" -- "$ZIG" cc -target "$TARGET" -O2 -w -DHAVE_CONFIG_H -Ithird_party/lame/include -Ithird_party/lame/src -c "$f" -o "$obj"
    fi
done

echo "pocketpy (embedded Python, C)..."
mkdir -p "$OUT/pocketpy"
obj="$OUT/pocketpy/pocketpy.o"
if [[ ! -f "$obj" || third_party/pocketpy/pocketpy.c -nt "$obj" || third_party/pocketpy/pocketpy.h -nt "$obj" ]]; then
    cached "$obj" "$TP_KEY_pocketpy" -- "$ZIG" cc -target "$TARGET" -O2 -w -std=c11 -DPK_ENABLE_OS=0 -DPK_ENABLE_WATCHDOG=1 -Ithird_party/pocketpy -c third_party/pocketpy/pocketpy.c -o "$obj"
fi

echo "libxmp-lite (module reader, C)..."
mkdir -p "$OUT/libxmp"
for f in third_party/libxmp-lite/src/*.c third_party/libxmp-lite/src/loaders/*.c; do
    obj="$OUT/libxmp/$(basename "$f" .c).o"
    if [[ ! -f "$obj" || "$f" -nt "$obj" ]]; then
        cached "$obj" "$TP_KEY_libxmp_lite" -- "$ZIG" cc -target "$TARGET" -O2 -w -std=c99 -DLIBXMP_CORE_PLAYER -DLIBXMP_STATIC -Ithird_party/libxmp-lite/include/libxmp-lite -Ithird_party/libxmp-lite/src -c "$f" -o "$obj"
    fi
done

echo "ysfx + EEL2 (JSFX runtime, round 190pj)..."
# (as CMakeLists.txt's lynx_ysfx: ysfx's cmake.wdl.txt / cmake.ysfx.txt flags, with LICE for @gfx, its text from LYNX; the GAS x86-64 code generator
# serves the Win64 ABI too)
TP_KEY_ysfx="$(tree_hash third_party/ysfx)"
mkdir -p "$OUT/ysfx"
YSFX_WDL=third_party/ysfx/thirdparty/WDL/source/WDL
YSFX_DEFS=(-DYSFX_API= -DLYNX_LICE_HOST_FONT -DLICE_TEXT_NONATIVE -D_LICE_NO_SYSBITMAPS_ -DSWELL_FORCE_GENERIC -DWDL_FFT_REALSIZE=8 -DWDL_LINEPARSE_ATOF=ysfx_wdl_atof -DNSEEL_ATOF=ysfx_wdl_atof -DNOMINMAX -DYSFX_NO_FTS
           -D_CRT_SECURE_NO_WARNINGS -D_CRT_NONSTDC_NO_WARNINGS -Ithird_party/ysfx/include -Ithird_party/ysfx/sources
           -Ithird_party/ysfx/thirdparty/WDL/source -Ithird_party/ysfx/thirdparty/dr_libs -Ithird_party/ysfx/thirdparty/stb)
for f in third_party/ysfx/sources/ysfx*.cpp third_party/ysfx/sources/lice_stb/*.cpp "$YSFX_WDL"/lice/*.cpp "$YSFX_WDL"/fft.c "$YSFX_WDL"/win32_utf8.c "$YSFX_WDL"/eel2/nseel-*.c \
         third_party/ysfx/sources/eel2-gas/sources/asm-nseel-x64-sse.S; do
    name="$(basename "$f")"; obj="$OUT/ysfx/${name%.*}.o"
    if [[ ! -f "$obj" || "$f" -nt "$obj" ]]; then
        case "$f" in
            *.cpp) cached "$obj" "$TP_KEY_ysfx" -- "$ZIG" c++ -target "$TARGET" -O2 -w -std=c++17 -fsigned-char "${YSFX_DEFS[@]}" -c "$f" -o "$obj" ;;
            *.S) cached "$obj" "$TP_KEY_ysfx" -- "$ZIG" cc -target "$TARGET" -O2 -w "${YSFX_DEFS[@]}" -c "$f" -o "$obj" ;;
            *) cached "$obj" "$TP_KEY_ysfx" -- "$ZIG" cc -target "$TARGET" -O2 -w -std=c11 -fsigned-char "${YSFX_DEFS[@]}" -c "$f" -o "$obj" ;;
        esac
    fi
done

echo "Monocypher (live session encryption, C)..."
mkdir -p "$OUT/monocypher"
obj="$OUT/monocypher/monocypher.o"
if [[ ! -f "$obj" || third_party/monocypher/monocypher.c -nt "$obj" || third_party/monocypher/monocypher.h -nt "$obj" ]]; then
    cached "$obj" "$TP_KEY_monocypher" -- "$ZIG" cc -target "$TARGET" -O2 -w -Ithird_party/monocypher -c third_party/monocypher/monocypher.c -o "$obj"
fi
# its optional Ed25519 (the updater's minisign check, round 190zt)
obj="$OUT/monocypher/monocypher-ed25519.o"
if [[ ! -f "$obj" || third_party/monocypher/monocypher-ed25519.c -nt "$obj" || third_party/monocypher/monocypher-ed25519.h -nt "$obj" ]]; then
    cached "$obj" "$TP_KEY_monocypher" -- "$ZIG" cc -target "$TARGET" -O2 -w -Ithird_party/monocypher -c third_party/monocypher/monocypher-ed25519.c -o "$obj"
fi

# the commit the build comes from (crash reports name it)
COMMIT="$(git rev-parse --short=10 HEAD 2>/dev/null || true)"
[[ -n "$(git status --porcelain --untracked-files=no 2>/dev/null)" ]] && COMMIT="$COMMIT-dirty"
printf '#pragma once\n#define LYNX_GIT_COMMIT "%s"\n' "$COMMIT" > "$OUT/lynx_build.h"

# -Werror=return-type (round 190ci): a value-returning function or lambda that can end without a return is undefined
# behaviour that clang compiles to "fall into the next function". A merge that dropped one `return` line shipped that
# way in the 0.1.26 release candidate (the FPC editor's channel lookup: adding an FPC channel ended LYNX) with only a
# warning in the log. It is an error in LYNX's own sources.
echo "Compiling the app..."
printf '%s\n' "${APP_SOURCES[@]}" | xargs -P "$JOBS" -I{} bash -c '
    src={}; obj="$OUT/app/$(echo "$src" | tr / _).o"
    extra=""; [[ "$src" == src/platform/CrashGuard.cpp ]] && extra="-fms-extensions"
    [[ "$src" == src/ui/CrashReporter.cpp ]] && extra="-iquote $OUT"
    [[ "$src" == src/engine/AbletonLink.cpp ]] && extra="-isystem third_party/link/include -isystem third_party/link/asio/include"
    [[ " $DOWNLOADER_FILES " == *" $src "* ]] && extra="$extra -DLYNX_DOWNLOADER=1"
    [[ "$src" == src/ui/Updater.cpp && "${LYNX_UPDATER_TEST_KEY:-0}" == 1 ]] && extra="$extra -DLYNX_UPDATER_TEST_KEY=1"
    common="$COMMON_STR"; [[ " $LYNX_WIN_LTO_SKIP " == *" $src "* ]] && common="$NOLTO_COMMON_STR"
    [[ "$LYNX_WIN_LTO_SCOPE" == core && "$src" != src/core/* && "$src" != src/flp/* ]] && common="$NOLTO_COMMON_STR"
    cached_pp "$obj" -- $ZIG c++ $common $extra -Wall -Wextra -Werror=return-type -c "$src" -o "$obj"'

# 2026-11-04: an object whose source left APP_SOURCES (another branch's build in this folder) must not be linked
# by the app/*.o glob below: it broke unrelated landings with undefined symbols.
declare -A KEEP_OBJ=(); for src in "${APP_SOURCES[@]}"; do KEEP_OBJ["$OUT/app/$(echo "$src" | tr / _).o"]=1; done
for obj in "$OUT"/app/*.o; do [[ -n "${KEEP_OBJ[$obj]:-}" ]] || { echo "removing stale object $obj"; rm -f "$obj"; }; done

echo "Resources (manifest, icons, version $VERSION)..."
OUT_ABS="$(cd "$OUT" && pwd)"
IFS=. read -r VMAJ VMIN VPAT VREV <<< "$VERSION" # (VREV: a hotfix's fourth number, "0.1.31.1"; 0 when absent)
{
    echo '#pragma once'
    echo "#define LYNX_VERSION_MAJOR $VMAJ"
    echo "#define LYNX_VERSION_MINOR $VMIN"
    echo "#define LYNX_VERSION_PATCH $VPAT"
    echo "#define LYNX_VERSION_REVISION ${VREV:-0}"
    echo "#define LYNX_VERSION_STR \"$VERSION\""
} > "$OUT/lynx_version.h"
( cd resources && "$ZIG" rc /i "$OUT_ABS" /fo "$OUT_ABS/LYNX.res" LYNX.rc )

echo "Linking..."
# only the objects of this tree's sources: an object left in $OUT/app by a build of another branch (a merge-train
# bisect step without that branch) must never be linked in
APP_OBJECTS=()
for src in "${APP_SOURCES[@]}"; do APP_OBJECTS+=("$OUT/app/$(echo "$src" | tr / _).o"); done
# (one list: the plugins of LYNX_BUILD_PLUGINS=1 below link the same app objects, so they need the same libraries)
APP_LIBS=(-lole32 -loleaut32 -luuid -lwinmm -lws2_32 -lshlwapi -lversion -lwininet -limm32 -lcomdlg32
          -lgdi32 -luser32 -lcomctl32 -lshell32 -ladvapi32 -lrpcrt4 -ldbghelp -lsetupapi -luxtheme -ldwmapi
          -ld2d1 -ldcomp -ldwrite -ldxgi -ld3d11 -ldxguid -lwsock32 -lopengl32 -lpropsys -lmfplat -lmfreadwrite -lmfuuid -lksuser -lavrt -lwinhttp -lbcrypt
          -liphlpapi) # (iphlpapi: Ableton Link's network interfaces, round 190gl)
link_start=$(date +%s)
LINK_INPUTS=("$OUT"/juce/*.o "${APP_OBJECTS[@]}" "$OUT"/wavpack/*.o "$OUT"/vorbis/*.o "$OUT"/opus/*.o "$OUT"/lame/*.o "$OUT"/pocketpy/*.o "$OUT"/monocypher/*.o "$OUT"/libxmp/*.o "$OUT"/ysfx/*.o "$OUT/LYNX.res")
plain_link() {
    "$ZIG" c++ -target "$TARGET" "${WIN_OPT[@]}" "${WIN_LTO[@]}" -o "$OUT/LYNX.exe" "${LINK_INPUTS[@]}" -Wl,--subsystem,windows "${APP_LIBS[@]}"
}
# LYNX_WIN_GC=1 (round toolchain190gt): zig links with -DEBUG (LYNX.pdb, for the crash reports) and passes no -OPT flag,
# so lld keeps every function of every object (-opt:noref -opt:noicf), and zig refuses -Wl,--gc-sections / --icf for
# COFF. So the link runs through zig's own lld-link with the command zig itself builds (taken from the link of a stub
# object with the same flags and libraries: the C runtime, libc++, the import libraries), the stub replaced by LYNX's
# objects, plus -OPT:REF (drop what nothing references) and -OPT:SAFEICF (fold identical functions whose address is never
# taken, from the objects' address-significance tables, -faddrsig). One link, ThinLTO included. If that cannot be
# done, the plain zig link runs instead.
gc_link() {
    printf 'int main() { return 0; }\n' > "$OUT/linkstub.cpp"
    "$ZIG" c++ -target "$TARGET" -c "$OUT/linkstub.cpp" -o "$OUT/linkstub.o" || return 1
    local line args=() a
    line="$(ZIG_VERBOSE_LINK=1 "$ZIG" c++ -target "$TARGET" "${WIN_OPT[@]}" "${WIN_LTO[@]}" -o "$OUT/linkstub.exe" "$OUT/linkstub.o" \
        -Wl,--subsystem,windows "${APP_LIBS[@]}" 2>&1 > /dev/null | grep -m 1 '^lld-link ')" || return 1
    read -ra LINK_CMD <<< "$line"
    for a in "${LINK_CMD[@]:1}"; do
        case "$a" in
            "$OUT/linkstub.o") args+=("${LINK_INPUTS[@]}") ;;
            -OUT:*) args+=("-OUT:$OUT/LYNX.exe") ;;
            -PDB:*) args+=("-PDB:$OUT/LYNX.pdb") ;;
            -PDBALTPATH:*) args+=("-PDBALTPATH:LYNX.pdb") ;;
            -IMPLIB:*) ;;
            *) args+=("$a") ;;
        esac
    done
    [[ " ${args[*]} " == *" $OUT/LYNX.res "* ]] || return 1
    rm -f "$OUT/linkstub".*
    # ThinLTO: one backend job per build job (lld's default is the physical cores: 2 on a 4-thread CI runner), and a cache
    # so a relink after a small change recompiles only the modules that changed
    [[ ${#WIN_LTO[@]} -gt 0 ]] && args+=("-OPT:lldltojobs=$JOBS" "-lldltocache:$OUT/ltocache")
    "$ZIG" lld-link "${args[@]}" -OPT:REF -OPT:SAFEICF -HIGHENTROPYVA:NO
}
if [[ "$LYNX_WIN_GC" == 1 ]]; then
    gc_link || { echo "warning: the -OPT:REF link did not run; plain link" >&2; plain_link; }
else
    plain_link
fi
echo "link: $(( $(date +%s) - link_start )) s"
# issue #450 (round 190wm): no high-entropy VA, as FL64.exe, so a legacy 64-bit VST2 that keeps a heap pointer in 32 bits
# (Synth1) works as it does in FL Studio. ASLR and DEP stay on; the script checks them and fails the build otherwise.
# (Both links: the plain zig link has no flag for it.) --selftest checks the running exe too (src/Round190wmCheck.inc).
python3 -I scripts/pe_no_heva.py "$OUT/LYNX.exe" || exit 1

ls -la "$OUT/LYNX.exe"

# LYNX ASIO driver (REA round 97), shipped next to LYNX.exe
OUT="$OUT" ZIG="$ZIG" scripts/build-lynx-asio.sh

# the 32-bit plugin bridge (round 176a), shipped next to LYNX.exe; it reuses the patched JUCE copies and the object cache
OUT="$OUT" ZIG="$ZIG" JUCE_DIR="$JUCE_DIR" JOBS="$JOBS" scripts/build-bridge32.sh

# The core tests as a Windows program (round 196t, QUEUE-0.1.37 line 282: no workflow built tests/tests.cpp for Windows, and it
# had stopped compiling there): only with LYNX_BUILD_CORE_TESTS=1, $OUT/lynx_tests.exe. The app's objects but src/Main.cpp go
# into an archive, so only what the tests reach is linked (as CMake's lynx_core); tests.cpp at -O0 as in the sanitizer builds
# (one huge translation unit), with the GNU extensions the CMake build has.
if [[ "${LYNX_BUILD_CORE_TESTS:-0}" == 1 ]]; then
    tests_start=$(date +%s)
    mkdir -p "$OUT/coretests"
    rm -f "$OUT/coretests/app.a"
    core_objects=()
    for src in "${APP_SOURCES[@]}"; do [[ "$src" == src/Main.cpp ]] || core_objects+=("$OUT/app/$(echo "$src" | tr / _).o"); done
    "$ZIG" ar rcs "$OUT/coretests/app.a" "${core_objects[@]}" "$OUT"/wavpack/*.o "$OUT"/vorbis/*.o "$OUT"/opus/*.o "$OUT"/lame/*.o \
        "$OUT"/pocketpy/*.o "$OUT"/monocypher/*.o "$OUT"/libxmp/*.o "$OUT"/ysfx/*.o
    rm -f "$OUT/coretests/juce.a"
    "$ZIG" ar rcs "$OUT/coretests/juce.a" "$OUT"/juce/*.o
    # shellcheck disable=SC2086 # COMMON_STR is a list of flags
    cached_pp "$OUT/coretests/tests.o" -- $ZIG c++ $COMMON_STR -std=gnu++20 -O0 -w -c tests/tests.cpp -o "$OUT/coretests/tests.o"
    "$ZIG" c++ -target "$TARGET" -o "$OUT/lynx_tests.exe" "$OUT/coretests/tests.o" "$OUT/coretests/app.a" "$OUT/coretests/juce.a" "${APP_LIBS[@]}" -lpsapi
    ls -la "$OUT/lynx_tests.exe"
    echo "core tests: $(( $(date +%s) - tests_start )) s"
fi

# LYNX's own plugins as VST3 / CLAP (round 180b, docs/PLUGIN_EXPORT.md): only with LYNX_BUILD_PLUGINS=1; the normal build stops above
if [[ "${LYNX_BUILD_PLUGINS:-0}" == 1 ]]; then
    PLUGIN_OBJECTS=()
    for src in "${APP_SOURCES[@]}"; do [[ "$src" == src/Main.cpp ]] || PLUGIN_OBJECTS+=("$OUT/app/$(echo "$src" | tr / _).o"); done
    mkdir -p "$OUT/plugin" "$OUT/plugins"
    PLUGIN_LIBS=("${APP_LIBS[@]}" -lpsapi)
    plugin_cxx() { # <obj> <source> [flags...]
        local obj="$1" source="$2"; shift 2
        cached_pp "$obj" -- $ZIG c++ $COMMON_STR -Isrc -DLYNX_EXPORT_VERSION="\"$VERSION\"" -DJUCE_MODULE_AVAILABLE_juce_audio_plugin_client=1 "$@" -c "$source" -o "$obj"
    }
    # (round 190sh: the plugin's own entry object goes last, so the shared engine before it is laid out the same way in the CLAP and
    # in every VST3, and the .7z's solid stream finds more of each VST3 in the files before it: 21.5 -> 20.2 MB locally. The zip
    # cannot use that: it packs every file alone)
    plugin_link() { # <output> <entry objects...>
        local output="$1"; shift
        "$ZIG" c++ -target "$TARGET" "${WIN_OPT[@]}" "${WIN_LTO[@]}" -shared -s -o "$output" "$OUT/plugin/ExportProcessor.o" "${PLUGIN_OBJECTS[@]}" "$OUT"/juce/*.o "$OUT"/wavpack/*.o "$OUT"/vorbis/*.o "$OUT"/opus/*.o "$OUT"/lame/*.o "$OUT"/pocketpy/*.o "$OUT"/monocypher/*.o "$OUT"/libxmp/*.o "$OUT"/ysfx/*.o "$OUT/plugin/LynxPlugin.res" "$@" "${PLUGIN_LIBS[@]}" -Wl,--gc-sections
        rm -f "$(dirname "$output")"/*.lib "$(dirname "$output")"/*.pdb # (the linker's import library: not part of a plugin)
    }
    ( cd resources && "$ZIG" rc /fo "$OUT_ABS/plugin/LynxPlugin.res" LynxPlugin.rc )
    plugin_cxx "$OUT/plugin/ExportProcessor.o" src/plugin/ExportProcessor.cpp -Wall -Wextra
    plugin_cxx "$OUT/plugin/ClapEntry.o" src/plugin/ClapEntry.cpp -Wall -Wextra
    plugin_link "$OUT/plugins/LYNX Plugins.clap" "$OUT/plugin/ClapEntry.o"
    index=0 # (one table, src/plugin/plugins.def: every built entry; the index counts them, plugin/ExportCatalog.h)
    while IFS='~' read -r name synth code category built; do
        # built = 2: a VST3 of its own as well (1: in the CLAP only)
        [[ "$built" == 2 ]] || { index=$((index + 1)); continue; }
        dir="$OUT/plugins/$name.vst3/Contents/x86_64-win"
        mkdir -p "$dir"
        plugin_cxx "$OUT/plugin/Vst3Entry$index.o" src/plugin/Vst3Entry.cpp -w -DLYNX_EXPORT_INDEX=$index "-DJucePlugin_Name=\"$name\"" -DJucePlugin_IsSynth=$synth \
            -DJucePlugin_PluginCode=$code "-DJucePlugin_Vst3Category=\"$category\""
        plugin_link "$dir/$name.vst3" "$OUT/plugin/Vst3Entry$index.o"
        index=$((index + 1))
    done < <(sed -nE 's/^LYNX_PLUGIN \("([^"]+)", ([01]), [^,]+, [^,]+, "[^"]+", (0x[0-9a-f]+), "([^"]+)", ([12])\)$/\1~\2~\3~\4~\5/p' src/plugin/plugins.def)
    plugin_cxx "$OUT/plugin/plugexporttest.o" tools/plugexporttest.cpp -Wall -Wextra
    plugin_cxx_link=("$OUT/plugin/plugexporttest.o" "$OUT/plugin/ExportProcessor.o" "${PLUGIN_OBJECTS[@]}" "$OUT"/juce/*.o "$OUT"/wavpack/*.o "$OUT"/vorbis/*.o "$OUT"/opus/*.o "$OUT"/lame/*.o "$OUT"/pocketpy/*.o "$OUT"/monocypher/*.o "$OUT"/libxmp/*.o "$OUT"/ysfx/*.o "$OUT/LYNX.res")
    "$ZIG" c++ -target "$TARGET" "${WIN_OPT[@]}" "${WIN_LTO[@]}" -o "$OUT/plugexporttest.exe" "${plugin_cxx_link[@]}" "${PLUGIN_LIBS[@]}"
    ls -la "$OUT"/plugins/*.clap "$OUT"/plugins/*/Contents/x86_64-win/*
fi
