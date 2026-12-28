cmake_minimum_required(VERSION 3.22)

# macOS: Big Sur or newer (universal builds pass -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"); set before project()
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(LYNX VERSION 0.1.35.1 LANGUAGES C CXX)

# The release stage (round 190vr): 0.1.34 is the first beta ("LYNX SHARE 0.1.34 beta", tag v0.1.34-beta). The app's
# own version stays the bare number above (savedBy stamps, crash reports, the update check, live sessions); the stage
# names the release tag, the package files (LYNX-<version>-<stage>-...) and the site's Updates anchor (#v<version>-<stage>).
# release.yml refuses a tag whose suffix is not this stage. Earlier releases were "alpha" (v0.1.0-alpha ... v0.1.33-alpha).
set(LYNX_RELEASE_STAGE "beta")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The same float results with every compiler and CPU: no fused multiply-add contraction (arm64 and newer x86 have
# FMA; the exact FL engines rely on the plain operation order, as the Windows build compiles them)
if(NOT MSVC)
    add_compile_options(-ffp-contract=off)
endif()

# Sanitizer builds (round 190rb, the 0.1.32 quality release): -DLYNX_SANITIZE=address,undefined (any -fsanitize= list:
# address, undefined, thread, leak ...) for every target, app, tests and tools alike. GCC / Clang only. Use with
# -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O1 -g -DNDEBUG" -DLYNX_LTO=OFF (scripts/build-sanitize.sh).
# UBSan reports and goes on (the run lists every report); ASan stops at its first error, as always.
set(LYNX_SANITIZE "" CACHE STRING "Build everything with -fsanitize=<list> (e.g. address,undefined); empty = off")
if(LYNX_SANITIZE AND NOT MSVC)
    add_compile_options(-fsanitize=${LYNX_SANITIZE} -fno-omit-frame-pointer -fno-optimize-sibling-calls)
    add_link_options(-fsanitize=${LYNX_SANITIZE})
    add_compile_definitions(LYNX_SANITIZER_BUILD=1)
    # tests/tests.cpp is one huge translation unit: at -O1 under ASan + UBSan g++ 15 passed 20 GB for it alone (round
    # 190rb), so it is compiled without optimisation there (the code it tests, lynx_core, keeps -O1)
    set_source_files_properties(tests/tests.cpp PROPERTIES COMPILE_OPTIONS "-O0")
endif()

# Linux on ARM makes a plain `char` unsigned (x86 and Apple arm64: signed). The readers of FL's, Live's and the other
# formats were written and tested with a signed char: Linux arm64 builds keep it (round 190oy)
if(NOT MSVC AND NOT APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
    add_compile_options(-fsigned-char)
endif()

# FL Slayer's exact engine (x87 arithmetic under its own control word): with GCC 15 at -O1 and above, inlining in this
# file breaks it (some presets silent or NaN against the DLL goldens; Clang and GCC -O0 / -fno-inline are exact; root
# cause not isolated, REA round 117). Linux GCC builds compile it without inlining (Slayer about 1.7x slower there).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|i.86")
    set_source_files_properties(src/core/Slayer.cpp PROPERTIES COMPILE_OPTIONS "-fno-inline")
endif()

# Round 190pz: the FL engines whose files say `#pragma GCC optimize ("fp-contract=off", "rounding-math")` give their own
# functions other optimisation settings than the header templates they call (std::min / std::max / std::clamp ...), and
# GCC does not inline across that: Kepler called std::min / std::max out of line for ~9 % of its time. The whole file
# with -frounding-math has one setting, so they inline again (the arithmetic is the same: bit-identical renders).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set_source_files_properties(src/core/Kepler.cpp src/core/ChorusFx.cpp src/core/MultibandDelayFx.cpp src/core/LovePhilter.cpp
                                src/core/FlangusFastDist.cpp PROPERTIES COMPILE_OPTIONS "-frounding-math")
endif()

# The plugins are shared libraries: everything they link must be position independent (the option is declared below)
if(LYNX_BUILD_PLUGINS)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    if(NOT MSVC)
        add_compile_options(-ffunction-sections -fdata-sections) # (what the plugins' --gc-sections can drop)
    endif()
endif()

# ---------------------------------------------------------------------------
# JUCE-free core: model, sequencer, built-in instruments and .flp reader

add_library(lynx_core STATIC
    src/flp/Flp.cpp
    src/core/MeterGrid.cpp
    src/core/Song.cpp
    src/core/Scheduler.cpp
    src/core/MarkerPlan.cpp
    src/core/Performance.cpp
    src/core/ClipLauncher.cpp
    src/core/SessionOps.cpp
    src/core/TrackClips.cpp
    src/core/TrackerGrid.cpp
    src/core/ModuleImport.cpp
    src/core/LmmsImport.cpp
    src/core/CrossPaste.cpp
    src/core/TrackVersions.cpp
    src/core/TrackImport.cpp
    src/core/RemoteMap.cpp
    src/core/DrawMode.cpp
    src/core/AutoPointEdit.cpp
    src/core/Groove.cpp
    src/core/Patcherize.cpp
    src/core/Instruments.cpp
    src/core/RackRenderer.cpp
    src/core/RenderAhead.cpp
    src/core/RollingAudioLog.cpp
    src/core/ChordReadout.cpp
    src/core/LoadTrace.cpp
    src/core/CacheCheck.cpp # round 190tg: the disk caches' integrity check (xxHash, third_party/xxhash)
    src/core/ModuleWarmup.cpp
    src/core/FlpImport.cpp
    src/core/FlpExport.cpp
    src/core/XmlLite.cpp
    src/core/Gzip.cpp
    src/core/AlsImport.cpp
    src/core/AlsDevices.cpp
    src/core/AlsDevicesLot2.cpp
    src/core/AlsDevicesLot3.cpp
    src/core/AlsDevicesLot4.cpp
    src/core/AlsDevicesLot5.cpp
    src/core/FlmFormat.cpp
    src/core/FlmImport.cpp
    src/core/FlmExport.cpp
    src/core/BandFormat.cpp
    src/core/BandImport.cpp
    src/core/BlxImport.cpp
    src/core/RegionLoop.cpp
    src/core/SmartControls.cpp
    src/core/FactoryContent.cpp
    src/core/FlmEffects.cpp
    src/core/FlmNoteFx.cpp
    src/core/FlmDwSampler.cpp
    src/core/FlmSlicer.cpp
    src/core/AlsExport.cpp
    src/core/DawProject.cpp src/core/ZipLite.cpp
    src/flp/FlpWrite.cpp
    src/core/Effects.cpp
    src/core/NoteEdit.cpp
    src/core/Recorder.cpp
    src/core/TakeRecording.cpp
    src/core/WriteBlock.cpp
    src/core/Comping.cpp
    src/core/Pdc.cpp
    src/core/WorkerPool.cpp
    src/core/OverloadGuard.cpp
    src/core/TimeStretch.cpp
    src/core/SliceStretch.cpp
    src/core/StretchDefer.cpp
    src/core/WarpEngines.cpp
    src/core/Arpeggiator.cpp
    src/core/SynthPresets.cpp
    src/core/Slicer.cpp
    src/core/AudioToMidi.cpp
    src/core/PolyEdit.cpp
    # PitchNet's polyphonic engine (round 190lk; AGPL-3.0, third_party/pitchnet-poly/README-LYNX.md)
    third_party/pitchnet-poly/PolyEngine.cpp
    third_party/pitchnet-poly/PolyExtraction.cpp
    third_party/pitchnet-poly/PolyPurifier.cpp
    third_party/pitchnet-poly/PolyRenderer.cpp
    third_party/pitchnet-poly/PolySoundModel.cpp
    third_party/pitchnet-poly/PolySpectral.cpp
    third_party/pitchnet-poly/PolyLazy.cpp
    src/core/Templates.cpp
    src/core/FlWrapper.cpp
    src/core/FlPluginDb.cpp
    src/core/MissingFiles.cpp
    src/core/PluginCatalog.cpp
    src/core/PluginDbFolder.cpp
    src/core/FolderWatcher.cpp
    src/core/ProjectSafety.cpp
    src/core/SessionIds.cpp
    src/core/SessionParts.cpp
    src/core/StandIns.cpp
    src/core/LiveSession.cpp
    src/core/LiveCrypto.cpp
    src/core/RemotePlugins.cpp
    src/core/PluginSubstitutes.cpp
    src/core/Preferences.cpp
    src/core/MidiSync.cpp
    src/core/ThemePalette.cpp
    src/core/LoopStarter.cpp
    src/core/SimpleTracks.cpp
    src/core/SimplePads.cpp
    src/core/SimpleSteps.cpp
    src/core/KeyFollow.cpp
    src/core/LoopAnalysis.cpp
    src/core/SampleAnalysis.cpp
    src/core/Downloader.cpp # round 190xa: the user's downloader, its logic (only linked where ui/Downloader.cpp calls it)
    src/core/LoopKeywords.cpp
    src/core/GoalKnobs.cpp
    src/core/ChainPresets.cpp
    src/core/SoundLibrary.cpp
    src/core/GamepadMap.cpp
    src/core/ControllerProfile.cpp
    src/core/ControllerSession.cpp
    src/core/ExportBundle.cpp
    src/core/PluginLayout.cpp
    src/core/StateParams.cpp
    src/core/FlEffects.cpp
    src/core/Effector.cpp
    src/core/FlSamplers.cpp
    src/core/Fpc.cpp
    src/core/FpcInstrument.cpp
    src/core/FpcEnvelope.cpp
    src/core/FpcEnvelopeEdit.cpp
    src/core/RawMidi.cpp
    src/core/FlSynths.cpp
    src/core/FlSytrus.cpp
    src/core/FlGenerators.cpp
    src/core/PhysicalModels.cpp
    src/core/DrumSynthLive.cpp
    src/core/Harmless.cpp
    src/core/Harmor.cpp
    src/core/HarmorResynth.cpp
    src/core/Gms.cpp
    src/core/GmsMobile.cpp
    src/core/PocketSuperSaw.cpp
    src/core/FmSynth.cpp
    src/core/physmod/ModalBank.cpp
    src/core/physmod/LynxModel.cpp
    src/core/AlsDevicesFm.cpp
    src/core/WavetableSynth.cpp
    src/core/WavetableTables.cpp
    src/core/WavetableUser.cpp
    src/core/AlsDevicesWt.cpp
    src/core/Braid.cpp
    src/core/BraidParams.cpp
    src/core/AlsDevicesLot6.cpp
    src/core/AlsDevicesLot7.cpp
    src/core/AlsDevicesLot8.cpp
    src/core/Morphine.cpp
    src/core/FruitKick.cpp
    src/core/BassDrum.cpp
    src/core/Ogun.cpp
    src/core/MiniSynth.cpp
    src/core/SimSynth.cpp
    src/core/Wasp.cpp
    src/core/Granulizer.cpp
    src/core/WaveTraveller.cpp
    src/core/FruitySlicer.cpp
    src/core/FruitySlicer2.cpp
    src/core/Slicex.cpp
    src/core/SlicexEngine.cpp
    src/core/SlicexInstrument.cpp
    src/core/Drumaxx.cpp
    src/core/Slayer.cpp
    src/core/Dx10.cpp
    src/core/Kepler.cpp
    src/core/TransistorBass.cpp
    src/core/PoiZone.cpp
    src/core/Toxic.cpp
    src/core/ToxicFx.cpp
    src/core/HarmlessFx.cpp
    src/core/SytrusEngine.cpp
    src/core/VintagePhaser.cpp
    src/core/EmphasizerFx.cpp
    src/core/EmphasisFx.cpp
    src/core/EmphasisEngine.cpp
    src/core/FreqShifterFl.cpp
    src/core/LowLifterFl.cpp
    src/core/TransporterFl.cpp
    src/core/FlLegacyFx.cpp
    src/core/PocketFx.cpp
    src/core/PocketMultiFx.cpp
    src/core/PocketFxA.cpp src/core/PocketFxB.cpp src/core/PocketFxC.cpp src/core/PocketFxD.cpp src/core/PocketFxE.cpp src/core/PocketReverb.cpp
    src/core/VisualFx.cpp
    src/core/FlExtraFx.cpp
    src/core/Scratcher.cpp
    src/core/Dvs.cpp
    src/core/Transmitter.cpp
    src/core/VideoPlayer.cpp
    src/core/VideoTime.cpp
    src/core/VideoTrack.cpp
    src/core/VideoExport.cpp
    src/core/Adr.cpp
    src/core/DialogueAlign.cpp
    src/core/FruityDance.cpp
    src/core/Reeverb2.cpp
    src/core/LuxeVerb.cpp
    src/core/IldspMath.cpp
    src/core/ConvolverFx.cpp
    src/core/Vocodex.cpp
    src/core/MaximusFx.cpp
    src/core/GrossBeat.cpp
    src/core/LovePhilter.cpp
    src/core/FruityDynamics.cpp
    src/core/ParametricEqFl.cpp
    src/core/ParametricEqLinear.cpp
    src/core/EquoFx.cpp
    src/core/MultibandDelayFx.cpp
    src/core/PitchShifterFl.cpp
    src/core/FruityShapers.cpp
    src/core/FruityDelay.cpp
    src/core/StereoFx.cpp
    src/core/FrequencySplitter.cpp
    src/core/DistructorFx.cpp
    src/core/ChorusFx.cpp
    src/core/FruityBasicFx.cpp
    src/core/FruityDelayBank.cpp
    src/core/FruityVocoder.cpp
    src/core/DelphiMath.cpp
    src/core/FruityMultiband.cpp
    src/core/FlangusFastDist.cpp
    src/core/FruityPhaser.cpp
    src/core/FruityFilters.cpp
    src/core/NewtoneFx.cpp
    src/core/EdisonFx.cpp
    src/core/MixSuite.cpp
    src/core/EmberClassic.cpp
    src/core/VoxStrip.cpp
    src/core/RhythmPan.cpp
    src/core/VoiceMatch.cpp
    src/core/EchoSuite.cpp
    src/core/VocalPitch.cpp
    src/core/LynxTune.cpp
    src/core/LynxVerbs.cpp
    src/core/NebulaCloud.cpp
    src/core/FlPatcher.cpp
    src/core/Patcher.cpp
    src/core/Rack.cpp
    src/core/Vfx.cpp
    src/core/VfxSequencer.cpp
    src/core/ThreeOsc.cpp
    src/core/Plucked.cpp
    src/core/SoundFont.cpp
    src/core/SoundFontLoad.cpp
    src/core/SoundFontIndex.cpp
    src/core/HardcoreFx.cpp
    src/core/FacetEq.cpp
    src/core/ApexLimiter.cpp
    src/core/Mastering.cpp
    src/core/MasterLooks.cpp
    src/core/DynamicsSuite.cpp
    src/core/VoiceTools.cpp
    src/core/MidiControls.cpp
    src/core/LinkFormula.cpp
    src/core/MidiOut.cpp
    src/core/FormulaController.cpp
    src/core/VoiceShift.cpp
    src/core/NativeEngines.cpp
    src/core/LynxBanks.cpp
    src/core/HelixBank.cpp
    src/core/LynxModelBank.cpp
    src/core/ModelParams.cpp
    src/core/FlInstall.cpp
    src/core/NativeData.cpp
    src/core/NativeDataSets.cpp
    src/core/TransistorBassBank.cpp
    src/core/MiniSynthBank.cpp
    src/core/SawerBank.cpp
    src/core/BassDrumBank.cpp
    src/core/NativeWavesGms.cpp
    src/core/GmsBank.cpp
    src/core/SytrusBank.cpp
    src/core/OgunBank.cpp
    src/core/MorphineBank.cpp
    src/core/NativeSlots.cpp
    src/core/NativeCabinets.cpp
    src/core/NativeKeys.cpp
    src/core/FlKeysBank.cpp
    src/core/KeplerBank.cpp
    src/core/SlayerBank.cpp
    src/core/HarmorBank.cpp
    src/core/ToxicBank.cpp
    src/core/BeepMapBank.cpp
    src/core/GranulizerBank.cpp
    src/core/EngineLayouts.cpp
    src/core/PoiZoneBank.cpp
    src/core/ModelParamsSynths.cpp
    src/core/PluginLayoutSynths.cpp
    src/core/HarmlessBank.cpp
    src/core/Dx10Bank.cpp
    src/core/SimSynthBank.cpp
    src/core/Layer.cpp
    src/core/XyController.cpp
    src/core/FlCurve.cpp
    src/core/ControlSurface.cpp
    src/core/VoltageController.cpp
    src/core/FabFilterStates.cpp
    src/core/FlResampler.cpp
    src/core/FlKeys.cpp
    src/core/DirectWave.cpp
    src/core/DirectWaveState.cpp
    src/core/OggVorbis.cpp
    src/core/OpusDecode.cpp
    src/core/BeepMap.cpp
    src/core/Sawer.cpp
    src/core/Inflate.cpp
    src/core/SamplerImport.cpp
    src/core/GigFile.cpp
    src/core/Ncw.cpp
    src/core/KontaktFile.cpp
    src/core/SamplerFormats.cpp
    src/core/SoundFontProgram.cpp
    src/core/WavPack.cpp)
target_include_directories(lynx_core PUBLIC src third_party/sse2neon)

# workflow shell (key map, workspace layout, rack operations)
target_sources(lynx_core PRIVATE
    src/core/KeyMap.cpp
    src/core/OsKeys.cpp
    src/core/KeyText.cpp
    src/core/PresetCycle.cpp
    src/core/DrumControls.cpp
    src/core/DrumBanks.cpp
    src/core/LynxDrums.cpp
    src/core/BankStates.cpp
    src/core/Sfz.cpp
    src/core/Workspace.cpp
    src/core/RackOps.cpp
    src/core/PlaylistTrackOps.cpp
    src/core/ChannelMiscFx.cpp
    src/core/MidiImport.cpp
    src/core/StartupSound.cpp
    src/core/Speech.cpp
    src/core/SpeechRules.cpp)

# workflow P2 (note tools, mixer operations, history labels, browser search)
target_sources(lynx_core PRIVATE
    src/core/NoteTools.cpp
    src/core/MidiTools.cpp
    src/core/MidiGenerate.cpp
    src/core/PianoRollTools.cpp
    src/core/EventEdit.cpp
    src/core/AudioEdit.cpp
    src/core/AudioEditTools.cpp
    src/core/SampleProps.cpp
    src/core/EdisonView.cpp
    src/core/FlAutoSlicer.cpp
    src/core/MixerOps.cpp
    src/core/History.cpp
    src/core/EffectPresets.cpp
    src/core/PluginPresets.cpp
    src/core/GeneratorPresets.cpp
    src/core/ParamHelp.cpp
    src/core/SearchQuery.cpp src/core/SearchIndex.cpp src/core/SearchService.cpp src/core/BrowserView.cpp)

# spectral waveforms: band analysis and multi-resolution peak cache
target_sources(lynx_core PRIVATE
    src/core/WaveAnalysis.cpp
    src/core/Spectrogram.cpp)

# export options + MP3, plugin performance monitor, clip properties / arrangements (round 84)
target_sources(lynx_core PRIVATE
    src/core/ExportOptions.cpp
    src/core/Mp3Encoder.cpp
    src/core/Mp3Decoder.cpp
    src/core/AudioTags.cpp
    src/core/SoundStreams.cpp
    src/core/PluginMonitor.cpp
    src/core/ProjectContents.cpp
    src/core/PlaylistOps.cpp
    src/core/ModulatorExport.cpp
    src/core/QuickRender.cpp
    src/core/TempoDetect.cpp
    src/core/AudioFeatures.cpp
    src/core/KeyDetect.cpp
    src/core/OnsetDetect.cpp
    src/core/ChordDetect.cpp
    src/core/ClipTools.cpp
    src/core/AutoWarp.cpp
    src/core/ScoreLog.cpp
    src/core/ChannelLoops.cpp
    src/core/RowGrid.cpp
    src/core/PatternBlocks.cpp
    src/core/ChannelBurn.cpp
    src/core/AutoSampler.cpp)

# crash / freeze reports: consent, anonymiser, report JSON, GitHub issue URL (round 159)
target_sources(lynx_core PRIVATE
    src/core/CrashReport.cpp)

# in-app update check: versions, release list, build flavours, checksums, release notes (round 166b)
target_sources(lynx_core PRIVATE
    src/core/UpdateCheck.cpp
    src/core/PortableUpdate.cpp
    src/core/Minisign.cpp) # (round 190zt: the signed SHA256SUMS.txt check)
# the first-start audio check: verdict and the devices to try (round 190gh, B23)
target_sources(lynx_core PRIVATE
    src/core/AudioCheck.cpp)
# the Browser's "Find similar samples" (round 190as)
target_sources(lynx_core PRIVATE
    src/core/SampleSimilarity.cpp)

# the embedded Python (pocketpy) and FL's VFX Script (round 165d)
target_sources(lynx_core PRIVATE
    src/core/Python.cpp
    src/core/VfxScript.cpp
    src/core/EdisonScript.cpp
    src/core/ScriptDialog.cpp
    src/core/PianoRollScript.cpp)

# JSFX scripts' identity, file policy and saved state (round 190pj, issue #241; core/Jsfx.h)
target_sources(lynx_core PRIVATE
    src/core/Jsfx.cpp)

# pocketpy 2.2 (MIT; third_party/pocketpy, LYNX's changes marked "LYNX"): a small embeddable Python 3 interpreter,
# sandboxed (no os module / files) and interruptible (the watchdog)
add_library(pocketpy STATIC third_party/pocketpy/pocketpy.c)
target_include_directories(pocketpy PUBLIC third_party/pocketpy)
target_compile_definitions(pocketpy PUBLIC PK_ENABLE_OS=0 PK_ENABLE_WATCHDOG=1)
set_target_properties(pocketpy PROPERTIES C_STANDARD 11)
target_compile_options(pocketpy PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>)
target_link_libraries(lynx_core PUBLIC pocketpy)

# ysfx 0.0.47 (Apache-2.0; third_party/ysfx at JoepVanlier/ysfx 5c3452fe, trimmed: no plugin; LYNX's changes marked
# "LYNX"), with WDL's EEL2 (zlib-style; y.tab.c GPL-2+ with the Bison exception), dr_libs (Unlicense / MIT-0), and for the
# scripts' own displays (@gfx, issue #568, round 193a) WDL's LICE (zlib-style) and stb_image (MIT / Unlicense): the JSFX
# runtime behind engine/JsfxFormat.h (issue #241, round 190pj). Flags as ysfx's cmake.wdl.txt / cmake.ysfx.txt.
# LICE draws into memory only; its text comes from LYNX (LYNX_LICE_HOST_FONT), so SWELL is there as a header for its types
# and nothing of GDI, Cocoa, GTK, fontconfig or FreeType is needed: the same code on every system.
set(YSFX_DIR third_party/ysfx)
set(YSFX_WDL ${YSFX_DIR}/thirdparty/WDL/source/WDL)
file(GLOB YSFX_SOURCES ${YSFX_DIR}/sources/ysfx*.cpp ${YSFX_DIR}/sources/lice_stb/*.cpp ${YSFX_WDL}/lice/*.cpp)
add_library(lynx_ysfx STATIC ${YSFX_SOURCES} ${YSFX_WDL}/fft.c
    ${YSFX_WDL}/eel2/nseel-caltab.c ${YSFX_WDL}/eel2/nseel-cfunc.c ${YSFX_WDL}/eel2/nseel-compiler.c ${YSFX_WDL}/eel2/nseel-eval.c
    ${YSFX_WDL}/eel2/nseel-lextab.c ${YSFX_WDL}/eel2/nseel-ram.c ${YSFX_WDL}/eel2/nseel-yylex.c)
if(WIN32)
    target_sources(lynx_ysfx PRIVATE ${YSFX_WDL}/win32_utf8.c)
endif()
if(NOT MSVC)
    # the GAS port of EEL2's x86-64 code generator (empty on other CPUs, which have theirs in nseel-compiler.c)
    target_sources(lynx_ysfx PRIVATE ${YSFX_DIR}/sources/eel2-gas/sources/asm-nseel-x64-sse.S)
    enable_language(ASM)
endif()
target_include_directories(lynx_ysfx PUBLIC ${YSFX_DIR}/include PRIVATE ${YSFX_DIR}/sources ${YSFX_DIR}/thirdparty/WDL/source ${YSFX_DIR}/thirdparty/dr_libs
    ${YSFX_DIR}/thirdparty/stb)
target_compile_definitions(lynx_ysfx PUBLIC YSFX_API= PRIVATE LYNX_LICE_HOST_FONT LICE_TEXT_NONATIVE _LICE_NO_SYSBITMAPS_ SWELL_FORCE_GENERIC WDL_FFT_REALSIZE=8 WDL_LINEPARSE_ATOF=ysfx_wdl_atof NSEEL_ATOF=ysfx_wdl_atof
    $<$<BOOL:${WIN32}>:NOMINMAX YSFX_NO_FTS _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS> $<$<NOT:$<BOOL:${WIN32}>>:_FILE_OFFSET_BITS=64>)
set_target_properties(lynx_ysfx PROPERTIES CXX_STANDARD 17 C_STANDARD 11 POSITION_INDEPENDENT_CODE ON
    C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden)
target_compile_options(lynx_ysfx PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:-fsigned-char -w>)
if(NOT MSVC)
    # A script's display may pass any number: LICE's fixed point counts wrap around instead of being undefined (it checks each
    # pixel after that). Only the drawing files: the sound's code keeps its flags.
    set(YSFX_DRAWING ${YSFX_SOURCES})
    list(FILTER YSFX_DRAWING INCLUDE REGEX "/lice/|/ysfx_api_gfx\\.cpp$")
    set_source_files_properties(${YSFX_DRAWING} PROPERTIES COMPILE_OPTIONS -fwrapv)
endif()
if(LYNX_SANITIZE MATCHES "undefined" AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # EEL2 writes machine code at odd addresses and copies nothing from a null pointer by design; LICE turns floats into ints
    target_compile_options(lynx_ysfx PRIVATE -fno-sanitize=alignment,nonnull-attribute,pointer-overflow,shift,float-cast-overflow)
endif()
find_package(Threads REQUIRED)
target_link_libraries(lynx_ysfx PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
target_link_libraries(lynx_core PUBLIC lynx_ysfx)

# Monocypher 4.0.2 (BSD-2 / CC0; third_party/monocypher): Argon2id, BLAKE2b and XChaCha20-Poly1305 for the live
# sessions' end-to-end encryption (round 169b); its optional Ed25519 (monocypher-ed25519.c, SHA-512) for the updater's
# minisign check (round 190zt)
add_library(monocypher STATIC third_party/monocypher/monocypher.c third_party/monocypher/monocypher-ed25519.c)
target_include_directories(monocypher PUBLIC third_party/monocypher)
target_compile_options(monocypher PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>)
target_link_libraries(lynx_core PUBLIC monocypher)

# libxmp-lite 4.7.4 (MIT; third_party/libxmp-lite, LYNX's read-only accessors in src/lynx_xmp_extra.c): reads .mod, .xm,
# .s3m and .it for the module import (round 190nw, core/ModuleImport.h)
file(GLOB LIBXMP_SOURCES third_party/libxmp-lite/src/*.c third_party/libxmp-lite/src/loaders/*.c)
add_library(libxmp_lite STATIC ${LIBXMP_SOURCES})
target_include_directories(libxmp_lite PUBLIC third_party/libxmp-lite/include/libxmp-lite PRIVATE third_party/libxmp-lite/src)
target_compile_definitions(libxmp_lite PUBLIC LIBXMP_STATIC PRIVATE LIBXMP_CORE_PLAYER $<IF:$<C_COMPILER_ID:MSVC>,_USE_MATH_DEFINES,_REENTRANT>)
set_target_properties(libxmp_lite PROPERTIES C_STANDARD 99)
target_compile_options(libxmp_lite PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>)
target_link_libraries(lynx_core PUBLIC libxmp_lite)

# LAME's libmp3lame (LGPL; third_party/lame, encoder only, configured by third_party/lame/src/config.h)
file(GLOB LAME_SOURCES third_party/lame/src/*.c)
add_library(lame_encoder STATIC ${LAME_SOURCES})
target_include_directories(lame_encoder PUBLIC third_party/lame/include PRIVATE third_party/lame/src)
target_compile_definitions(lame_encoder PRIVATE HAVE_CONFIG_H)
target_compile_options(lame_encoder PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>)
target_link_libraries(lynx_core PUBLIC lame_encoder)

# WavPack decoder (BSD; read-only) for the .wv samples in the FL packs
file(GLOB WAVPACK_SOURCES third_party/wavpack/src/*.c)
add_library(wavpack_decoder STATIC ${WAVPACK_SOURCES})
target_include_directories(wavpack_decoder PUBLIC third_party/wavpack/include PRIVATE third_party/wavpack/src)
target_compile_definitions(wavpack_decoder PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:HAVE___BUILTIN_CLZ=1>)
# (round 190yb, fuzzing: WavPack's decorrelation of a damaged stream overflows int, as upstream expects it to wrap;
# -fwrapv makes that wrap defined behaviour. Valid files never overflow there and decode the same.)
target_compile_options(wavpack_decoder PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:-fwrapv>)
target_link_libraries(lynx_core PUBLIC wavpack_decoder)

# libogg + libvorbis decoder (BSD; third_party/vorbis, mdct.c modified as FL builds it, REA_rodada77) for FL's
# Ogg-in-WAV samples; no FMA contraction so the float operation order stays libvorbis'
file(GLOB VORBIS_SOURCES third_party/vorbis/src/*.c)
list(FILTER VORBIS_SOURCES EXCLUDE REGEX "/lookup\\.c$") # (included by lsp.c)
add_library(vorbis_decoder STATIC ${VORBIS_SOURCES})
target_include_directories(vorbis_decoder PUBLIC third_party/vorbis/include PRIVATE third_party/vorbis/src)
target_compile_options(vorbis_decoder PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:-ffp-contract=off -w>
    # every symbol gets a lynx_ prefix (JUCE links its own copy with the same C names)
    $<IF:$<C_COMPILER_ID:MSVC>,/FI${CMAKE_CURRENT_SOURCE_DIR}/third_party/vorbis/include/lynx_vorbis_prefix.h,-include${CMAKE_CURRENT_SOURCE_DIR}/third_party/vorbis/include/lynx_vorbis_prefix.h>)
target_link_libraries(lynx_core PUBLIC vorbis_decoder)

# libopus 1.5.2 (BSD; third_party/opus, the release's float sources without SIMD, DNN or demos; round 190xc) for Ogg
# Opus (.opus) and WebM / Matroska audio (core/OpusDecode): the downloader's Opus pages need no ffmpeg. The encoder
# sources are only linked by the tests (they make the Opus test files).
file(GLOB OPUS_SOURCES third_party/opus/celt/*.c third_party/opus/silk/*.c third_party/opus/silk/float/*.c third_party/opus/src/*.c)
add_library(opus_codec STATIC ${OPUS_SOURCES})
target_include_directories(opus_codec PUBLIC third_party/opus/include
    PRIVATE third_party/opus/celt third_party/opus/silk third_party/opus/silk/float third_party/opus/src third_party/opus)
target_compile_definitions(opus_codec PRIVATE OPUS_BUILD USE_ALLOCA PACKAGE_VERSION="1.5.2" $<$<NOT:$<C_COMPILER_ID:MSVC>>:HAVE_LRINTF=1 HAVE_LRINT=1>)
target_compile_options(opus_codec PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:-w -fvisibility=hidden>)
target_link_libraries(lynx_core PUBLIC opus_codec)

# Developer-only executables. Both default ON (CI and the release builds use them); a package build from source can
# switch them off to skip their links: -DLYNX_BUILD_TESTS=OFF -DLYNX_BUILD_TOOLS=OFF (issue #368). The app is unaffected.
option(LYNX_BUILD_TESTS "Build the test executables (lynx_tests, lynx_remote_*_tests, lynx_crossclipboard_tests) and register them with ctest" ON)
option(LYNX_BUILD_TOOLS "Build the developer tools (flpdump, renderwav, modrender, perfbench, nativebench, recbench, physmodrender and the audit tools genrender, fxrender, stretchrender, meterconformance, notetoolsrun, flpgen)" ON)

if(LYNX_BUILD_TESTS)
add_executable(lynx_tests tests/tests.cpp)
target_link_libraries(lynx_tests PRIVATE lynx_core)
add_executable(lynx_remote_playlist_tests tests/RemotePlaylistEditsTests.cpp)
target_link_libraries(lynx_remote_playlist_tests PRIVATE lynx_core)
add_executable(lynx_remote_instrument_tests tests/RemoteInstrumentEditsTests.cpp)
target_link_libraries(lynx_remote_instrument_tests PRIVATE lynx_core)
add_executable(lynx_remote_pattern_tests tests/RemotePatternEditsTests.cpp)
target_link_libraries(lynx_remote_pattern_tests PRIVATE lynx_core)
endif()

if(LYNX_BUILD_TOOLS)
add_executable(flpdump tools/flpdump.cpp)
target_link_libraries(flpdump PRIVATE lynx_core)

add_executable(renderwav tools/renderwav.cpp)
target_link_libraries(renderwav PRIVATE lynx_core)

# a tracker module rendered by libxmp-lite's own player (round 190nw): the reference for the module import's renders
add_executable(modrender tools/modrender.cpp)
target_link_libraries(modrender PRIVATE libxmp_lite)

# the audio engine's CPU per block, headless (round 190ge): perfbench <scenario> [--block N] [--threads N] ...
add_executable(perfbench tools/perfbench.cpp)
target_link_libraries(perfbench PRIVATE lynx_core)
target_include_directories(perfbench PRIVATE tools)

# every LYNX native effect and instrument: CPU per block, silence, automation, memory (round 190pz): nativebench [--fl <Data>] ...
add_executable(nativebench tools/nativebench.cpp)
target_link_libraries(nativebench PRIVATE lynx_core)
target_include_directories(nativebench PRIVATE tools)
# the native effects' sleep in silence, bit for bit: sleep off vs on over a script (round 190yf): sleepcheck [--fl <Data>] ...
add_executable(sleepcheck tools/sleepcheck.cpp)
target_link_libraries(sleepcheck PRIVATE lynx_core)
target_include_directories(sleepcheck PRIVATE tools)
# the recording path (take streams + WAV writers) without an audio device (round 190pz): recbench --dir <folder> [--takes N] ...
add_executable(recbench tools/recbench.cpp)
target_link_libraries(recbench PRIVATE lynx_core)

# LYNX Model (round 190ni): renders notes for the timbre score / calibration and measures the cost per voice
add_executable(physmodrender tools/physmodrender.cpp)
target_link_libraries(physmodrender PRIVATE lynx_core)

# The audit 0.1.35's renderers and probes (round 190wi, /mnt/e/lynx-work/audit035/TOOLS.md): genrender (any instrument,
# note scripts, presets, parameter sweeps), fxrender (any effect; --fst presets), stretchrender (the warp modes),
# meterconformance (EBU 3341 / 3342 against core/Loudness), notetoolsrun (Piano roll tools on note fixtures), flpgen
# (the engine audit's synthetic .flp projects), alsrender (a Live set, one WAV per MIDI track)
foreach(audit_tool genrender fxrender alsrender stretchrender meterconformance notetoolsrun flpgen)
    add_executable(${audit_tool} tools/${audit_tool}.cpp)
    target_link_libraries(${audit_tool} PRIVATE lynx_core)
    target_include_directories(${audit_tool} PRIVATE tools)
endforeach()
endif()

if(LYNX_BUILD_TESTS)
enable_testing()
add_test(NAME lynx_tests COMMAND lynx_tests)
add_test(NAME lynx_remote_playlist_tests COMMAND lynx_remote_playlist_tests)
add_test(NAME lynx_remote_instrument_tests COMMAND lynx_remote_instrument_tests)
add_test(NAME lynx_remote_pattern_tests COMMAND lynx_remote_pattern_tests)
endif()

# ---------------------------------------------------------------------------
# App (JUCE)

# libFuzzer harnesses of the file readers (round 190yb, tests/fuzz, scripts/fuzz-readers.sh): Clang only, configured with
# -DLYNX_SANITIZE=address,undefined,fuzzer-no-link -DLYNX_BUILD_FUZZERS=ON. Off by default (nothing of it is built in the
# normal builds); the readers that go through JUCE (MIDI files, .lynx projects, JUCE's audio formats) are with the app below.
option(LYNX_BUILD_FUZZERS "Build the libFuzzer harnesses of the file readers (Clang; scripts/fuzz-readers.sh)" OFF)
if(LYNX_BUILD_FUZZERS)
    target_compile_definitions(lynx_core PUBLIC LYNX_XML_LOOKUPS=1) # (fuzz_seeds learns the names in a Live set from the reader)
    target_compile_definitions(lynx_ysfx PRIVATE LYNX_FUZZING) # (small pictures: 64 million pixels take 15 s under ASan)
    foreach(reader flp flpstate als containers flm dawproject otherprojects sf2 sfz audio jsfximage jsfxdraw)
        add_executable(fuzz_${reader} tests/fuzz/fuzz_${reader}.cpp)
        target_include_directories(fuzz_${reader} PRIVATE src)
        target_link_libraries(fuzz_${reader} PRIVATE lynx_core)
        target_link_options(fuzz_${reader} PRIVATE -fsanitize=fuzzer)
    endforeach()
    add_executable(fuzz_seeds tests/fuzz/fuzz_seeds.cpp) # (seed corpora, not a fuzzer)
    target_include_directories(fuzz_seeds PRIVATE src)
    target_link_libraries(fuzz_seeds PRIVATE lynx_core)
endif()

option(LYNX_BUILD_APP "Build the app with JUCE" ON)

if(LYNX_BUILD_APP)
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)

    # JUCE fixes LYNX needs (Linux drag & drop from Wayland file managers, issue #11); see the file for details
    option(LYNX_PATCH_JUCE "Apply cmake/LynxPatchJuce.cmake to the JUCE sources" ON)
    if(LYNX_PATCH_JUCE)
        include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/LynxPatchJuce.cmake)
        lynx_patch_juce("${juce_SOURCE_DIR}")
    endif()

    # round 190yw: the macOS document types come from resources/file-types.tsv (tools/make_file_types.py writes this
    # file): LYNX owns .lynx / .lynxpack and is only an alternate for .flp, .als, .mid... (JUCE's DOCUMENT_EXTENSIONS
    # made LYNX the default program of .flp and .mid)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/LynxFileTypes.cmake)

    juce_add_gui_app(LYNX
        PRODUCT_NAME "LYNX"
        COMPANY_NAME "Ka1-S"
        COMPANY_COPYRIGHT "Copyright (C) 2026 Ka1-S. Licensed under the GNU AGPL-3.0."
        DESCRIPTION "LYNX SHARE digital audio workstation"
        # macOS bundle (Info.plist, .icns made from the 1024 and 256 px icons on Apple's icon grid, written by
        # tools/make_logo.py); ignored elsewhere
        BUNDLE_ID "com.ka1-s.lynx"
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/macos/lynx-icon-1024.png"
        ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/resources/macos/lynx-icon-256.png"
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "LYNX SHARE records audio from your microphone or audio interface when you arm a track and press Record."
        HARDENED_RUNTIME_ENABLED FALSE
        PLIST_TO_MERGE "<plist><dict><key>CFBundleName</key><string>LYNX SHARE</string><key>CFBundleDisplayName</key><string>LYNX SHARE</string><key>LSMinimumSystemVersion</key><string>11.0</string><key>NSHighResolutionCapable</key><true/>${LYNX_MAC_DOCUMENT_TYPES}</dict></plist>")

    # (a list: the plugin build, cmake/LynxPlugins.cmake, compiles the same sources without Main.cpp)
    set(LYNX_APP_SOURCES
        src/platform/FileTypes.cpp
        src/platform/CrashGuard.cpp
        src/platform/Paths.cpp
        src/platform/DialogProbe.cpp
        src/platform/Package.cpp
        src/platform/NativeEmbed.cpp
        src/engine/AudioEngine.cpp
        src/engine/RemoteControl.cpp
        src/engine/McpServer.cpp
        src/engine/AiHttp.cpp
        src/engine/AiProvider.cpp
        src/engine/AiAnthropic.cpp
        src/engine/AiOpenAi.cpp
        src/engine/AiSettings.cpp
        src/engine/AiSession.cpp
        src/engine/AiToolsMcp.cpp
        src/ui/AiAssistantUi.cpp
        src/engine/RemoteProjectControl.cpp
        src/engine/RemoteProjectDocument.cpp
        src/ui/RemoteControlSettings.cpp
        src/engine/RemoteOsc.cpp
        src/engine/RemoteWeb.cpp
        src/ui/RemoteOscDialog.cpp
        src/ui/MappingCurve.cpp
        src/engine/RemotePluginControl.cpp
        src/engine/RemoteInstrumentControl.cpp
        src/engine/RemotePatternControl.cpp
        src/engine/GeneratorCatalog.cpp
        src/engine/RemotePlaylistControl.cpp
        src/engine/AudioEngineSession.cpp
        src/engine/ChannelRackProcessor.cpp
        src/engine/Metronome.cpp
        src/engine/SampleLibrary.cpp
    src/engine/WavPackFormat.cpp
    src/engine/NcwFormat.cpp
    src/engine/Mp3Format.cpp
    src/engine/OpusFormat.cpp
        src/engine/ProjectFile.cpp
        src/engine/ProjectDowngrade.cpp
        src/engine/ProjectPackage.cpp
        src/engine/SessionPack.cpp
        src/ui/SessionDialogs.cpp
        src/engine/LiveLink.cpp
        src/engine/LiveSessions.cpp
        src/engine/MediaPack.cpp
        src/engine/LiveTest.cpp
        src/engine/LiveSoak.cpp
        src/engine/DeviceChangeTest.cpp
        src/engine/ShortExportTest.cpp
        src/engine/ExportParityTest.cpp
        src/engine/InsertRecord190ubTest.cpp
        src/engine/LoopGuard191mTest.cpp
        src/engine/MidiRec191nTest.cpp
        src/engine/SamplerPitch190udTest.cpp
        src/engine/TempoStretch190unTest.cpp
        src/engine/Export397Test.cpp
        src/engine/RealtimeRates192fTest.cpp
        src/engine/Morphine399Test.cpp
        src/engine/UnicodePath190viTest.cpp
        src/engine/DeviceGuard.cpp
        src/engine/RecoveryTest.cpp
        src/engine/SampleZeroTest.cpp
        src/engine/MidiHotplugTest.cpp
        src/engine/MidiOutPortTest.cpp
        src/engine/PadRecordTest.cpp
        src/engine/ShareMemoryTest.cpp
        src/ui/LiveSessionUi.cpp
        src/ui/LiveChat.cpp
        src/engine/LiveRemotePlugins.cpp
        src/ui/LiveRemoteUi.cpp
        src/engine/PluginHost.cpp
        src/engine/AraHost.cpp
        src/engine/AraTest.cpp
        src/engine/FlStudio.cpp
        src/engine/PluginSandbox.cpp
        src/engine/SandboxWorker.cpp
        src/engine/Bridge32Test.cpp
        src/engine/ClapTeardownTest.cpp
        src/engine/RenderAgainTest.cpp
        src/engine/Determinism190poTest.cpp
        src/engine/HostingTests.cpp
        src/engine/AuditW6.cpp
        src/engine/AuditW6F.cpp
        src/engine/AuditW6I.cpp
        src/engine/AuditW6J.cpp
        src/engine/AuditW6L.cpp
        src/engine/Modulators190oxTest.cpp
        src/engine/Exporter.cpp
        src/engine/VideoWriter.cpp
        # M4A export through the system's AAC encoder (owner decision D5): each file compiles on its own platform only
        # (Windows: Media Foundation, linked below; macOS: AudioToolbox; elsewhere: not available)
        src/engine/AacEncoder.cpp
        src/engine/AacEncoderWindows.cpp
        src/engine/AacEncoderMac.cpp
        src/engine/FlStudioExport.cpp
        src/engine/StreamPrefetcher.cpp
        src/engine/DllAsioDevice.cpp
        src/engine/PipeWireDevice.cpp
        src/platform/LinuxRealtime.cpp
        src/engine/ClapFormat.cpp
        src/engine/Vst2Format.cpp
        src/engine/JsfxFormat.cpp
        src/ui/JsfxPanel.cpp
        src/ui/JsfxDisplay.cpp
        src/ui/JsfxDisplayTest.cpp
        src/ui/JsfxFonts.cpp
        src/engine/MidiFileIo.cpp
        src/engine/AudioLogger.cpp
        src/engine/MidiSyncIo.cpp
        src/engine/RawMidiInput.cpp
        src/engine/AbletonLink.cpp
        src/engine/ControllerIo.cpp
        src/engine/PreviewPlayer.cpp
        src/ui/MainComponent.cpp
        src/ui/ChannelRackComponent.cpp
        src/ui/PianoRollComponent.cpp
        src/ui/PlaylistComponent.cpp
        src/ui/AraMenu.cpp
        src/ui/PatternBlocksView.cpp
        src/ui/MixerRowsView.cpp
        src/ui/RoutingCablesView.cpp
        src/ui/MacMenuBar.cpp
        src/ui/MixerComponent.cpp
        src/ui/SlotCopyDrag.cpp
        src/ui/QuickPick.cpp
        src/ui/EditorCloseStorm.cpp
        src/ui/PluginWindow.cpp
        src/ui/CloseRescue.cpp
        src/ui/PluginPresetMenu.cpp
        src/ui/GeneratorPresetMenu.cpp
        src/ui/ProjectLoading.cpp
        src/ui/WindowOwner.cpp
        src/ui/PluginKeysTest.cpp
        src/ui/ZOrder191Test.cpp
        src/ui/Lv2WindowTest.cpp
        src/ui/ParametricEqEditor.cpp
        src/ui/FacetEqEditor.cpp
        src/ui/ProEditors.cpp
        src/ui/PluginHeader.cpp
        src/ui/PluginSkin.cpp
        src/ui/PluginEditors.cpp
        src/ui/PatcherEditor.cpp
        src/ui/RackEditor.cpp
        src/ui/DrumRackShot.cpp
        src/ui/DynamicsDisplays.cpp
        src/ui/ExportDialog.cpp
        src/ui/FlStudioExportDialog.cpp
        src/ui/AlsExportDialog.cpp
        src/ui/DawProjectExport.cpp
        src/ui/FlmExportDialog.cpp
        src/ui/TrackImportDialog.cpp
        src/ui/GamepadInput.cpp
        src/ui/ControllerBridge.cpp
        src/ui/OtherAppsExport.cpp
        src/ui/AutoSamplerDialog.cpp
        src/ui/AutomationUi.cpp
        src/ui/ModRing.cpp
        src/ui/RemoteControl.cpp
        src/ui/ControllerEditors.cpp
        src/ui/MidiOutEditor.cpp
        src/ui/VisualEditors.cpp
        src/ui/FlExtraEditors.cpp
        src/ui/VisualGl.cpp
        src/ui/DanceView.cpp
        src/ui/VideoPlayerView.cpp
        src/ui/VideoMedia.cpp
        src/ui/VideoMediaWindows.cpp
        src/ui/VideoTracks.cpp
        src/ui/AdrWindow.cpp
        src/ui/WaveTravellerEditor.cpp
        src/ui/FpcEditor.cpp
        src/ui/TetraEditor.cpp
        src/ui/LynxModelEditor.cpp
        src/ui/DirectWaveEditor.cpp
        src/ui/HelixEditor.cpp
        src/ui/BraidMatrix.cpp # round 190xs: Braid's modulation matrix page
        src/ui/FruitySlicerEditor.cpp
        src/ui/FlVoicePanel.cpp
        src/ui/SlicexEditor.cpp
        src/ui/NewtoneEditor.cpp
        src/ui/ChannelSettings.cpp
        src/ui/LayerEditor.cpp
        src/ui/Controllers164.cpp
        src/ui/VoltageEditor.cpp
        src/ui/SoundFontEditor.cpp
        src/ui/SamplerImportUi.cpp
        src/ui/VfxEditors.cpp
        src/ui/BrowserComponent.cpp
        src/ui/Theme.cpp
        src/ui/ThemeSettings.cpp
        src/ui/ColourPicker.cpp
        src/ui/AutoLookEditor.cpp
        src/ui/TrackIcons.cpp
        src/ui/Icons.cpp
        src/ui/I18n.cpp
        src/ui/EditorTools.cpp)

    # workflow shell: workspace desktop, control contract, dialogs
    list(APPEND LYNX_APP_SOURCES
        src/ui/Workspace.cpp
        src/ui/NativeChild.cpp
        src/ui/DockPaintCheck.cpp
        src/ui/MotionOverlay.cpp
        src/ui/ExternalDrag.cpp
        src/ui/ExternalDragX11.cpp
        src/ui/WindowHints.cpp # issues #487 / #499 (round 190xm): secondary windows on X11
        src/ui/WindowHintsX11.cpp
        src/ui/WaitClick.cpp
        src/platform/OsClipboardFiles.cpp # issue #366 (round 190tp): files copied in the file manager, for Ctrl+V
        src/ui/ValueControl.cpp
        src/ui/Dialogs.cpp
        src/ui/SetupWizard.cpp
        src/ui/Onboarding.cpp
        src/ui/MainOnboarding.cpp
        src/ui/DemoMode.cpp
        src/ui/Splash.cpp)

    # main window chrome: hint bar and toolbar widgets
    list(APPEND LYNX_APP_SOURCES
        src/ui/HintBar.cpp
        src/ui/Toolbar.cpp
        src/ui/MenuCustomUi.cpp    # round 190tr (#300): Customize › Menus
        src/ui/MenuEditorPage.cpp)

    # spectral waveforms: background analysis cache and drawing
    list(APPEND LYNX_APP_SOURCES
        src/ui/WaveformView.cpp)

    # workflow P2: note tool dialogs, tool windows, undo history, quick-add palette
    list(APPEND LYNX_APP_SOURCES
        src/ui/NoteToolDialogs.cpp
        src/ui/PianoRollScripts.cpp
        src/ui/MidiClipboard.cpp
        src/ui/WindowClipboard.cpp
        src/ui/LynxWindows.cpp
        src/ui/WindowAudio.cpp
        src/engine/CrossClipboard.cpp
        src/ui/AudioClipboard.cpp
        src/ui/EventEditor.cpp
        src/ui/TrackerComponent.cpp
        src/ui/AudioEditor.cpp
        src/ui/AudioEditorTools.cpp
        src/ui/ArticulatorTools.cpp
        src/ui/SampleProperties.cpp
        src/ui/ToolWindow.cpp
        src/ui/DeleteFade.cpp
        src/ui/StartPage.cpp
        src/ui/SpeechDialog.cpp
        src/ui/TempoTapper.cpp
        src/ui/TempoDetectionDialog.cpp
        src/ui/SmartJob.cpp
        src/ui/SlicePreview.cpp
        src/ui/ClipToolsDialog.cpp
        src/ui/VocalAlignDialog.cpp
        src/ui/LoopStarterWindow.cpp
        src/ui/SimpleWorkflow.cpp
        src/ui/LoopInfo.cpp
        src/ui/AnalyseSample.cpp
        src/engine/AudioConvert.cpp
        src/ui/ConvertWindow.cpp
        src/ui/RecentDownloads.cpp
        src/ui/FinishDock.cpp
        src/ui/SimpleDock.cpp
        src/ui/SimpleTuner.cpp
        src/ui/HistoryPanel.cpp
        src/ui/TextFitProbe.cpp
        src/ui/VersionsPanel.cpp
        src/ui/LyricsPanel.cpp
        src/ui/NotesPanel.cpp
        src/ui/ReferenceMatchPanel.cpp
        src/ui/StartFromPanel.cpp
        src/ui/FirstSongTour.cpp
        src/ui/SupportLynx.cpp
        src/ui/LatencyNotice.cpp
        src/ui/PluginsOffPanel.cpp
        src/ui/MissingFilesDialog.cpp
        src/ui/ProjectFilesWindow.cpp # round 191k-B (191h D4): File › Project files...
        src/ui/SettingsDialog.cpp
        src/ui/SettingsPages.cpp
        src/ui/Notices.cpp
        src/ui/HowTo.cpp
        src/ui/CoachFind.cpp
        src/ui/ToolsGuide.cpp
        src/ui/MainToolsGuide.cpp
        src/ui/WriteBlockedDialog.cpp
        src/ui/MainDiscover.cpp
        src/ui/WorkflowExtras.cpp
        src/ui/KeyFocus.cpp
        src/ui/PluginManager.cpp
        src/ui/ShortcutManager.cpp
        src/ui/OsKeysUi.cpp
        src/ui/ActionSearch.cpp
        src/ui/NewProjectDialog.cpp
        src/ui/SaveProjectDialog.cpp
        src/ui/ClipProperties.cpp
        src/ui/PluginMonitorWindow.cpp
        src/ui/ClipGridComponent.cpp
        src/ui/GroovePoolComponent.cpp
        src/ui/DetailView.cpp
        src/ui/ClipAudioPanel.cpp
        src/ui/SessionMixer.cpp
        src/ui/MapMode.cpp
        src/ui/MidiToolsPanel.cpp
        src/ui/ChordHelper.cpp
        src/ui/TouchKeyboard.cpp
        src/ui/TouchInput.cpp
        src/ui/QuickAddPalette.cpp
        src/ui/PluginPickerView.cpp
        src/ui/PickerLook.cpp
        src/ui/ProjectPickerView.cpp
        src/ui/PluginThumbs.cpp
        src/ui/PluginPicker.cpp
        src/ui/CrashReporter.cpp
        src/ui/SessionCounter.cpp
        src/ui/Updater.cpp
        src/ui/MacUpdateInstall.cpp
        src/ui/PortableUpdateInstall.cpp
        src/ui/AudioCheck.cpp
        src/ui/StemExtract.cpp
        src/ui/AudioToMidi.cpp
        src/ui/PolyEditor.cpp)
    # Round 190xa (0.1.35 "Get from a link", part C): the user's own downloader, in the GitHub and site builds only. OFF builds
    # carry none of it: no ui/Downloader.cpp, and the few files that call it compile those lines out (the Microsoft Store
    # package is built with LYNX_DOWNLOADER=0 by scripts/build-windows-zig.sh; scripts/make-msix-layout.py checks the exe)
    option(LYNX_DOWNLOADER "The user's own downloader for Get from a link (OFF for the Microsoft Store package)" ON)
    if(LYNX_DOWNLOADER)
        list(APPEND LYNX_APP_SOURCES src/ui/Downloader.cpp)
        set_property(SOURCE src/Main.cpp src/ui/AnalyseSample.cpp src/ui/SettingsDialog.cpp src/ui/MainComponent.cpp src/ui/I18n.cpp src/ui/Downloader.cpp
                     APPEND PROPERTY COMPILE_DEFINITIONS LYNX_DOWNLOADER=1)
    endif()
    target_sources(LYNX PRIVATE src/Main.cpp ${LYNX_APP_SOURCES})
    # issue #359 (round 190th): LYNX's own waitpid, exported for the plugins it hosts (src/platform/ChildHygiene.h). In the
    # executable only, never in LYNX's plugin build (it must not reach another host's process)
    target_sources(LYNX PRIVATE src/platform/ChildHygiene.cpp)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_options(LYNX PRIVATE "LINKER:--export-dynamic-symbol=waitpid")
        # the Flatpak portal's D-Bus calls (src/platform/FlatpakPortal.cpp) use the host's libgio-2.0, opened when the
        # monitor starts (round 190ys: dlopen, not linked, so a start outside Flatpak loads no GLib); its headers at build
        # time. The app's alone (not in LYNX_APP_SOURCES), so the plugins' runtime (cmake/LynxPlugins.cmake) needs no GIO
        target_sources(LYNX PRIVATE src/platform/FlatpakPortal.cpp)
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(GIO REQUIRED gio-2.0)
        target_include_directories(LYNX SYSTEM PRIVATE ${GIO_INCLUDE_DIRS})
        target_link_libraries(LYNX PRIVATE ${CMAKE_DL_LIBS})
    endif()
    # Round 191h-C (audit J-updater 237afb): CI test builds only. ON compiles a second trusted update key into
    # src/ui/Updater.cpp, read in test mode from LYNX_UPDATER_TEST_PUBKEY (.github/workflows/updater-windows.yml signs its
    # fixture release with a key made for that run). Never in a release: a tag build refuses it here, and the release
    # workflows check that the shipped binaries hold no "LYNX-UPDATER-TEST-KEY" marker.
    option(LYNX_UPDATER_TEST_KEY "CI test builds only: trust a second update key from LYNX_UPDATER_TEST_PUBKEY in test mode" OFF)
    if(LYNX_UPDATER_TEST_KEY)
        if("$ENV{GITHUB_REF}" MATCHES "^refs/tags/")
            message(FATAL_ERROR "LYNX_UPDATER_TEST_KEY is for CI test builds, never for a release (GITHUB_REF $ENV{GITHUB_REF})")
        endif()
        message(WARNING "LYNX_UPDATER_TEST_KEY=ON: a CI test build that trusts a second update key in test mode; never ship it")
        set_source_files_properties(src/ui/Updater.cpp PROPERTIES COMPILE_DEFINITIONS LYNX_UPDATER_TEST_KEY=1)
    endif()
    # Round 193a (#568): test builds only. ON lets the JSFX display test hold the watch-dog between its decision to stop a frame and
    # the stop (tests/round/193a-moment.sh, 193a-tsan.sh). Never in a release: refused for a tag; marker "LYNX-JSFX-TEST-HOOKS".
    option(LYNX_JSFX_TEST_HOOKS "Test builds only: a hook in the JSFX displays' watch-dog" OFF)
    if(LYNX_JSFX_TEST_HOOKS)
        if("$ENV{GITHUB_REF}" MATCHES "^refs/tags/")
            message(FATAL_ERROR "LYNX_JSFX_TEST_HOOKS is for test builds, never for a release (GITHUB_REF $ENV{GITHUB_REF})")
        endif()
        set_source_files_properties(src/ui/JsfxDisplay.cpp src/ui/JsfxDisplayTest.cpp PROPERTIES COMPILE_DEFINITIONS LYNX_JSFX_TEST_HOOKS=1)
    endif()
    # Ableton Link 4.1.1 (GPL-2.0-or-later, used under the GPLv3; third_party/link, round 190gl) with its bundled Asio
    # (Boost licence): header-only, used by src/engine/AbletonLink.cpp alone (it sets Link's and Asio's macros itself)
    set_source_files_properties(src/engine/AbletonLink.cpp PROPERTIES COMPILE_OPTIONS
        "$<IF:$<CXX_COMPILER_ID:MSVC>,/external:I${CMAKE_CURRENT_SOURCE_DIR}/third_party/link/include;/external:I${CMAKE_CURRENT_SOURCE_DIR}/third_party/link/asio/include;/external:W0,-isystem;${CMAKE_CURRENT_SOURCE_DIR}/third_party/link/include;-isystem;${CMAKE_CURRENT_SOURCE_DIR}/third_party/link/asio/include>")
    target_include_directories(LYNX PRIVATE third_party/onnxruntime) # loaded at run time, never linked

    target_include_directories(LYNX PRIVATE third_party/clap/include)
    target_include_directories(LYNX PRIVATE third_party/ara) # (ARA_API / ARA_Library, round 190kx)
    # the commit the build comes from (crash reports name it, round 159)
    execute_process(COMMAND git rev-parse --short=10 HEAD WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                    OUTPUT_VARIABLE LYNX_GIT_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/lynx_build/lynx_build.h "#pragma once\n#define LYNX_GIT_COMMIT \"${LYNX_GIT_COMMIT}\"\n")
    target_include_directories(LYNX PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/lynx_build)

    target_compile_definitions(LYNX PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1
        # ARA 2 hosting (round 190kx): Celemony's ARA SDK 2.1 headers and library sources in third_party/ara (Apache-2.0)
        JUCE_PLUGINHOST_ARA=1
        # MP3 is read by LYNX (src/engine/Mp3Format, minimp3; round 157b), not by JUCE's MP3AudioFormat
        JUCE_USE_MP3AUDIOFORMAT=0
        JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:LYNX,JUCE_PRODUCT_NAME>"
        JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:LYNX,JUCE_VERSION>"
        LYNX_RELEASE_STAGE="${LYNX_RELEASE_STAGE}")

    # per-platform audio drivers and plugin formats (docs/PLATFORMS.md)
    if(WIN32)
        target_include_directories(LYNX PRIVATE third_party/asiosdk/common)
        target_compile_definitions(LYNX PRIVATE JUCE_ASIO=1) # ASIO SDK headers in third_party/asiosdk (GPLv3 option)
        target_link_libraries(LYNX PRIVATE winhttp bcrypt advapi32 crypt32) # live sessions' WebSocket (engine/LiveLink.cpp); crypt32: the AI assistant key (DPAPI, round 197d)
        target_link_libraries(LYNX PRIVATE ws2_32 iphlpapi) # Ableton Link's sockets and network interfaces (round 190gl)
        # the system's video decoder (round 174d) and AAC encoder (M4A export, engine/AacEncoderWindows.cpp)
        target_link_libraries(LYNX PRIVATE mfplat mfreadwrite mfuuid propsys)
    elseif(APPLE)
        target_compile_definitions(LYNX PRIVATE JUCE_PLUGINHOST_AU=1)
        # the system's video decoder (round 174d, ui/VideoMediaMac.mm; manual retain / release)
        target_sources(LYNX PRIVATE src/ui/VideoMediaMac.mm)
        set_source_files_properties(src/ui/VideoMediaMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
        # the moving marks as Core Animation layers (round 190jx, ui/MotionOverlayMac.h; off by default: LYNX_OVERLAY_MAC=1)
        # Finder's copied files for Ctrl+V (issue #366, round 190tp, platform/OsClipboardFiles.h)
        target_sources(LYNX PRIVATE src/platform/OsClipboardFilesMac.mm)
        set_source_files_properties(src/platform/OsClipboardFilesMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
        # the system's reserved keys reach it (issue #378, round 190uk, ui/OsKeysUi.h): the key monitor
        target_sources(LYNX PRIVATE src/platform/OsKeysMac.mm)
        set_source_files_properties(src/platform/OsKeysMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
        # LYNX's helper processes (plugin sandbox, scan, indexer, thumbnails) stay out of the Dock and ⌘Tab (issue #385,
        # round 190ur, platform/HelperDock.h)
        target_sources(LYNX PRIVATE src/platform/HelperDockMac.mm)
        set_source_files_properties(src/platform/HelperDockMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
        # a plugin's view gives up the window's first responder before its editor is deleted (issue #495, round 190xm)
        target_sources(LYNX PRIVATE src/platform/EditorCloseMac.mm)
        set_source_files_properties(src/platform/EditorCloseMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
        target_sources(LYNX PRIVATE src/ui/MotionOverlayMac.mm)
        # issue #520 (round 190zp): the system's "Reduce motion" for ui/Motion.h's "Follow system"
        target_sources(LYNX PRIVATE src/platform/ReduceMotionMac.mm)
        set_source_files_properties(src/platform/ReduceMotionMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
        set_source_files_properties(src/ui/MotionOverlayMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
        target_link_libraries(LYNX PRIVATE "-framework QuartzCore")
        target_link_libraries(LYNX PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo")
        target_link_libraries(LYNX PRIVATE "-framework AudioToolbox" "-framework CoreFoundation") # M4A export (engine/AacEncoderMac.cpp)
        target_link_libraries(LYNX PRIVATE ${CMAKE_DL_LIBS}) # (libcurl loaded at run time: engine/LiveLink.cpp)
        # the main thread's stack: 32 MB instead of macOS's fixed 8 MB (rollup 0.1.31 step 6). --selftest keeps its items'
        # engines and songs on the main thread's stack (round 190mo: 7.4 MB; GCC's frame is 9.2 MB at step 6) and Linux
        # raises its limit at run time (platform::allowMainThreadStack); on macOS only the linker sets it, and CI's App
        # macOS self-test was killed at its first line. Reserved address space only
        target_link_options(LYNX PRIVATE "LINKER:-stack_size,0x2000000")
    else()
        # ALSA (linked) + JACK (loaded at run time; PipeWire serves JACK clients through pipewire-jack)
        target_compile_definitions(LYNX PRIVATE JUCE_ALSA=1 JUCE_JACK=1 JUCE_PLUGINHOST_LV2=1)
        # LYNX's own PipeWire driver (round 161): vendored MIT headers, libpipewire-0.3.so.0 loaded at run time
        target_include_directories(LYNX SYSTEM PRIVATE third_party/pipewire/include/pipewire-0.3 third_party/pipewire/include/spa-0.2)
        target_link_libraries(LYNX PRIVATE ${CMAKE_DL_LIBS})
        # the X server draws the moving marks (round 190jx, ui/MotionOverlayX11.h; libX11 / libXrender loaded at run time
        # as JUCE loads them: only their headers are needed)
        target_sources(LYNX PRIVATE src/ui/MotionOverlayX11.cpp)
        # round 190sk (issues #332 / #333): an XDND drag source on its own connection, for the self-test of file drops
        target_sources(LYNX PRIVATE src/ui/XdndTestSourceX11.cpp)
    endif()

    # the UI font on Linux and the BSDs (src/ui/Theme.cpp); Windows and macOS use their own and don't carry the files
    if(UNIX AND NOT APPLE)
        juce_add_binary_data(LynxFontData
            HEADER_NAME LynxFontData.h
            NAMESPACE lynxfontdata
            SOURCES resources/fonts/OpenSans-Regular.ttf resources/fonts/OpenSans-Bold.ttf
                    # round 190zp-a (audit K-typography e4efdd): Noto Sans CJK SC cut to the CJK tables' characters
                    # (tools/make_cjk_subset.py), used only when Linux has no CJK font installed
                    resources/fonts/LynxCJK-Regular.otf resources/fonts/LynxCJK-Bold.otf)
        target_link_libraries(LYNX PRIVATE LynxFontData)
        target_compile_definitions(LYNX PRIVATE LYNX_BUNDLED_FONT=1)
    endif()

    target_link_libraries(LYNX
        PRIVATE
            lynx_core
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_dsp
            juce::juce_opengl
        PUBLIC
            juce::juce_recommended_config_flags)
    # LTO for the shipped app; the Tests workflow builds without it (round speed185a: the LTO link was 7 of the 8.5
    # minutes of a cached CI App build). -DLYNX_LTO=OFF
    option(LYNX_LTO "Link the app with link-time optimisation" ON)
    if(LYNX_LTO)
        target_link_libraries(LYNX PUBLIC juce::juce_recommended_lto_flags)
    endif()
    if(LYNX_BUILD_TESTS)
        add_executable(lynx_remote_project_tests
            tests/RemoteProjectControlTests.cpp
            src/engine/RemoteProjectDocument.cpp
            src/engine/ProjectFile.cpp
            tests/TrEnglish.cpp) # (ProjectFile.cpp's tr(), rollup 0.1.32 step 5)
        target_include_directories(lynx_remote_project_tests PRIVATE src)
        target_compile_definitions(lynx_remote_project_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
            JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
        target_link_libraries(lynx_remote_project_tests PRIVATE lynx_core juce::juce_core)
        if(WIN32)
            target_link_libraries(lynx_remote_project_tests PRIVATE bcrypt advapi32)
        endif()
        add_test(NAME lynx_remote_project_tests COMMAND lynx_remote_project_tests)
        # round 197d: the AI assistant's framing and error texts, and Settings > Export leaving its files out
        add_executable(lynx_ai_tests tests/AiAssistantTests.cpp src/engine/AiProvider.cpp tests/TrEnglish.cpp)
        target_include_directories(lynx_ai_tests PRIVATE src)
        target_compile_definitions(lynx_ai_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
        target_link_libraries(lynx_ai_tests PRIVATE juce::juce_core)
        add_test(NAME lynx_ai_tests COMMAND lynx_ai_tests)
        # round 190wx (W6-I-2): outside UTF-8 through JUCE's text, a sanitizer regression test (the hostile relay's frame)
        add_executable(lynx_utf8_text_tests tests/Utf8TextJuceTests.cpp)
        target_include_directories(lynx_utf8_text_tests PRIVATE src)
        target_compile_definitions(lynx_utf8_text_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
            JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
        target_link_libraries(lynx_utf8_text_tests PRIVATE juce::juce_core)
        if(WIN32)
            target_link_libraries(lynx_utf8_text_tests PRIVATE bcrypt advapi32)
        endif()
        add_test(NAME lynx_utf8_text_tests COMMAND lynx_utf8_text_tests)
        # round 192a (JUCE fix 641): a small message (the ping) never lands inside a large one (a plugin's state) on a pipe
        add_executable(lynx_named_pipe_tests tests/NamedPipeJuceTests.cpp)
        target_compile_definitions(lynx_named_pipe_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
            JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
        target_link_libraries(lynx_named_pipe_tests PRIVATE juce::juce_core)
        if(WIN32)
            target_link_libraries(lynx_named_pipe_tests PRIVATE bcrypt advapi32)
        endif()
        add_test(NAME lynx_named_pipe_tests COMMAND lynx_named_pipe_tests)
        # round 192f (JUCE fix 670): text on several threads while typefaces are opened, closed and emptied from the cache
        if(UNIX AND NOT APPLE)
            add_executable(lynx_font_thread_tests tests/FontThreadsJuceTests.cpp)
            target_compile_definitions(lynx_font_thread_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
                JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
            target_link_libraries(lynx_font_thread_tests PRIVATE juce::juce_graphics)
            add_test(NAME lynx_font_thread_tests COMMAND lynx_font_thread_tests
                ${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts/OpenSans-Regular.ttf 5)
        endif()
        # round 190nz (issue #232 stage 2): the cross-window clipboard's documents and side file
        add_executable(lynx_crossclipboard_tests
            tests/CrossClipboardTests.cpp
            src/engine/CrossClipboard.cpp
            src/engine/ProjectFile.cpp
            tests/TrEnglish.cpp) # (ProjectFile.cpp's tr(), rollup 0.1.32 step 5)
        target_include_directories(lynx_crossclipboard_tests PRIVATE src)
        target_compile_definitions(lynx_crossclipboard_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
            JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
        target_link_libraries(lynx_crossclipboard_tests PRIVATE lynx_core juce::juce_core)
        if(WIN32)
            target_link_libraries(lynx_crossclipboard_tests PRIVATE bcrypt advapi32)
        endif()
        add_test(NAME lynx_crossclipboard_tests COMMAND lynx_crossclipboard_tests)
    endif()
    if(LYNX_BUILD_FUZZERS) # round 190yb: the readers that go through JUCE (see above)
        add_executable(fuzz_midi tests/fuzz/fuzz_midi.cpp src/engine/MidiFileIo.cpp tests/TrEnglish.cpp)
        target_link_libraries(fuzz_midi PRIVATE lynx_core juce::juce_audio_basics)
        add_executable(fuzz_lynx tests/fuzz/fuzz_lynx.cpp src/engine/ProjectFile.cpp tests/TrEnglish.cpp)
        target_link_libraries(fuzz_lynx PRIVATE lynx_core juce::juce_core)
        add_executable(fuzz_juceaudio tests/fuzz/fuzz_juceaudio.cpp src/engine/Mp3Format.cpp src/engine/NcwFormat.cpp src/engine/OpusFormat.cpp
            src/engine/WavPackFormat.cpp) # (round 192d: registerAudioFormats lists the Opus reader since round 190xc)
        target_link_libraries(fuzz_juceaudio PRIVATE lynx_core juce::juce_audio_formats)
        foreach(reader midi lynx juceaudio)
            target_include_directories(fuzz_${reader} PRIVATE src)
            target_compile_definitions(fuzz_${reader} PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_USE_MP3AUDIOFORMAT=0
                JUCE_STANDALONE_APPLICATION=0 JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
            target_link_options(fuzz_${reader} PRIVATE -fsanitize=fuzzer)
        endforeach()
    endif()
endif()

# LYNX's own effects and instruments as VST3 / CLAP plugins for other hosts (round 180b, docs/PLUGIN_EXPORT.md). Off by
# default: nothing of it is configured or compiled in the normal build.
option(LYNX_BUILD_PLUGINS "Build LYNX's own plugins as VST3 and CLAP" OFF)
if(LYNX_BUILD_APP AND LYNX_BUILD_PLUGINS)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/LynxPlugins.cmake)
endif()

if(LYNX_BUILD_APP AND UNIX AND NOT APPLE)
    # one binary for many distributions: the C++ runtime goes inside (glibc and the desktop libraries stay shared)
    target_link_options(LYNX PRIVATE -static-libstdc++ -static-libgcc)
endif()

# LYNX ASIO: universal ASIO driver on WASAPI (REA round 97), an in-process COM DLL registered with regsvr32
if(WIN32)
    add_library(lynx-asio SHARED asio/LynxAsio.cpp asio/lynx-asio.def)
    target_include_directories(lynx-asio PRIVATE third_party/asiosdk/common)
    target_compile_definitions(lynx-asio PRIVATE UNICODE _UNICODE)
    target_link_libraries(lynx-asio PRIVATE ole32 uuid avrt user32 gdi32 advapi32)
endif()
