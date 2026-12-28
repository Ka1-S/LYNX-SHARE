# LYNX's own plugins as VST3 / CLAP (round 180b, docs/PLUGIN_EXPORT.md; LV2 on Linux behind LYNX_PLUGINS_LV2, round 190ov). Included from CMakeLists.txt only with
# -DLYNX_BUILD_PLUGINS=ON. One static library holds JUCE and the app's sources (compiled once); each VST3 adds JUCE's wrapper
# for its catalog entry, and one CLAP module holds every entry.

add_library(lynx_plugin_runtime STATIC src/plugin/ExportProcessor.cpp ${LYNX_APP_SOURCES})
set(LYNX_PLUGIN_DEFINES
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_USE_MP3AUDIOFORMAT=0
    JUCE_STANDALONE_APPLICATION=0 JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
    JUCE_APPLICATION_NAME_STRING="LYNX" JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}"
    LYNX_RELEASE_STAGE="${LYNX_RELEASE_STAGE}" # (as the app: ui/MainDiscover.cpp and ui/Updater.cpp name the release's tag)
    LYNX_EXPORT_VERSION="${PROJECT_VERSION}")
foreach(m juce_core juce_data_structures juce_events juce_graphics juce_gui_basics juce_gui_extra juce_audio_basics
          juce_audio_devices juce_audio_formats juce_audio_processors juce_audio_utils juce_dsp juce_opengl)
    list(APPEND LYNX_PLUGIN_DEFINES JUCE_MODULE_AVAILABLE_${m}=1)
endforeach()
if(WIN32)
    list(APPEND LYNX_PLUGIN_DEFINES JUCE_ASIO=1)
    target_include_directories(lynx_plugin_runtime PRIVATE third_party/asiosdk/common)
    target_link_libraries(lynx_plugin_runtime PRIVATE winhttp ws2_32 iphlpapi crypt32) # (iphlpapi, ws2_32: Ableton Link, round 190gl; crypt32: the AI assistant key, round 197d)
    target_link_libraries(lynx_plugin_runtime PRIVATE mfplat mfreadwrite mfuuid) # (Media Foundation: video decoding, M4A export)
elseif(APPLE)
    list(APPEND LYNX_PLUGIN_DEFINES JUCE_PLUGINHOST_AU=1)
    # the system's video decoder, as in the app (ui/VideoMediaMac.mm; manual retain / release)
    target_sources(lynx_plugin_runtime PRIVATE src/ui/VideoMediaMac.mm)
    set_source_files_properties(src/ui/VideoMediaMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
    target_link_libraries(lynx_plugin_runtime PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo"
                          "-framework AudioToolbox" "-framework CoreFoundation" ${CMAKE_DL_LIBS}) # (AudioToolbox: M4A export)
    # the moving marks' backend, as in the app: ui/MotionOverlay.cpp (in LYNX_APP_SOURCES) calls it (round 190nk)
    target_sources(lynx_plugin_runtime PRIVATE src/ui/MotionOverlayMac.mm)
    set_source_files_properties(src/ui/MotionOverlayMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
    # Finder's copied files (issue #366, round 190tp): platform/OsClipboardFiles.cpp is in LYNX_APP_SOURCES, its macOS half too
    # (rollup 0.1.33: without it every macOS plugin bundle failed to link, "lynx::osclip::macPasteboardChangeCount()" undefined)
    target_sources(lynx_plugin_runtime PRIVATE src/platform/OsClipboardFilesMac.mm)
    set_source_files_properties(src/platform/OsClipboardFilesMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
    # ui/OsKeysUi.cpp (in LYNX_APP_SOURCES) calls its macOS half (issue #378, round 190uk)
    target_sources(lynx_plugin_runtime PRIVATE src/platform/OsKeysMac.mm)
    set_source_files_properties(src/platform/OsKeysMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
    # ui/PluginWindow.cpp (issue #495, round 190xm) and ui/PluginArt.inc (issue #520, round 190zp) call theirs: both new in
    # 0.1.35, and missing here until the release run (a plugin bundle fails to link without them)
    target_sources(lynx_plugin_runtime PRIVATE src/platform/EditorCloseMac.mm src/platform/ReduceMotionMac.mm)
    set_source_files_properties(src/platform/EditorCloseMac.mm src/platform/ReduceMotionMac.mm PROPERTIES COMPILE_OPTIONS "-fno-objc-arc")
    target_link_libraries(lynx_plugin_runtime PRIVATE "-framework QuartzCore")
else()
    list(APPEND LYNX_PLUGIN_DEFINES JUCE_ALSA=1 JUCE_JACK=1 JUCE_PLUGINHOST_LV2=1)
    target_include_directories(lynx_plugin_runtime SYSTEM PRIVATE third_party/pipewire/include/pipewire-0.3 third_party/pipewire/include/spa-0.2)
    target_link_libraries(lynx_plugin_runtime PRIVATE ${CMAKE_DL_LIBS})
    # the moving marks' X11 backend, as in the app: ui/MotionOverlay.cpp (in LYNX_APP_SOURCES) calls it (round 190nk; the
    # 0.1.30 release run's Linux plugin link failed without it)
    target_sources(lynx_plugin_runtime PRIVATE src/ui/MotionOverlayX11.cpp)
endif()
target_compile_definitions(lynx_plugin_runtime PUBLIC ${LYNX_PLUGIN_DEFINES})
target_include_directories(lynx_plugin_runtime
    PUBLIC src third_party/clap/include "${juce_SOURCE_DIR}/modules" "${juce_SOURCE_DIR}/modules/juce_audio_processors/format_types/VST3_SDK"
    PRIVATE third_party/onnxruntime ${CMAKE_CURRENT_BINARY_DIR}/lynx_build)
target_link_libraries(lynx_plugin_runtime
    PUBLIC lynx_core
    PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_dsp juce::juce_opengl)
set_target_properties(lynx_plugin_runtime PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)

# the host's symbols are never taken for ours, and only the entry points are visible
function(lynx_finish_plugin target)
    set_target_properties(${target} PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    target_link_libraries(${target} PRIVATE lynx_plugin_runtime)
    if(TARGET ${target}_entry)
        # (round 190sh: the entry object, compiled exactly as when it was the module's own source: the module's definition
        # <target>_EXPORTS, its visibility, and the runtime's include folders and definitions after the caller's own)
        set_target_properties(${target}_entry PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
        target_compile_definitions(${target}_entry PRIVATE ${target}_EXPORTS)
        target_link_libraries(${target}_entry PRIVATE lynx_plugin_runtime)
    endif()
    if(WIN32)
        target_sources(${target} PRIVATE resources/LynxPlugin.rc)
    endif()
    if(APPLE)
        target_link_options(${target} PRIVATE -Wl,-dead_strip)
    endif()
    if(UNIX AND NOT APPLE)
        target_link_options(${target} PRIVATE -static-libstdc++ -static-libgcc -Wl,--gc-sections -Wl,--exclude-libs,ALL -Wl,-z,defs)
        target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections)
        if(TARGET ${target}_entry)
            target_compile_options(${target}_entry PRIVATE -ffunction-sections -fdata-sections)
        endif()
    endif()
endfunction()

# Round 190sh: the binary's own entry object (<entry source>, compiled as before into an OBJECT library <target>_entry) is linked
# LAST, after the engine's static libraries, and the module's first object is plugin/LinkAnchor.cpp, the same in every binary:
# so the shared engine is laid out the same way in the CLAP, each VST3 and each LV2, and the release archives' solid xz stream
# finds more of each file in the ones before it. The libraries come again after the entry object for what only it needs.
# (GCC / Clang with GNU-style linkers only; with MSVC or clang-cl the entry stays the module's own source.) Returns the OBJECT library's name in <out>.
set(LYNX_PLUGIN_STATIC_LIBS lynx_plugin_runtime lynx_core pocketpy lynx_ysfx monocypher libxmp_lite lame_encoder wavpack_decoder
    vorbis_decoder)
function(lynx_plugin_module target entry_source out)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
        add_library(${target} MODULE src/plugin/LinkAnchor.cpp)
        add_library(${target}_entry OBJECT ${entry_source}) # (lynx_finish_plugin gives it the module's settings)
        target_link_libraries(${target} PRIVATE ${LYNX_PLUGIN_STATIC_LIBS} "-Wl,$<TARGET_OBJECTS:${target}_entry>"
                              ${LYNX_PLUGIN_STATIC_LIBS})
        add_dependencies(${target} ${target}_entry)
        set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "$<TARGET_OBJECTS:${target}_entry>")
        set(${out} ${target}_entry PARENT_SCOPE)
    else()
        add_library(${target} MODULE ${entry_source})
        set(${out} ${target} PARENT_SCOPE)
    endif()
endfunction()

if(WIN32)
    set(LYNX_VST3_ARCH x86_64-win)
elseif(APPLE)
    set(LYNX_VST3_ARCH MacOS)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
    set(LYNX_VST3_ARCH aarch64-linux)
else()
    set(LYNX_VST3_ARCH x86_64-linux)
endif()

set(LYNX_PLUGIN_OUT "${CMAKE_BINARY_DIR}/plugins")
# round 190ov: the VST3 short list also as LV2 bundles on Linux (JUCE's LV2 wrapper, plugin/Lv2Entry.cpp). On since round
# 190pk (0.1.31), which fixed what made JUCE's LV2 host fail on them (cmake/LynxPatchJuce.cmake, fix 50)
option(LYNX_PLUGINS_LV2 "Linux: build the VST3 short list as LV2 bundles too" ON)
# every built entry of the one table, src/plugin/plugins.def; the index counts the built entries (plugin/ExportCatalog.h).
# built = 2: a VST3 of its own as well (built = 1: in the CLAP only)
file(STRINGS src/plugin/plugins.def LYNX_PLUGIN_LINES REGEX "^LYNX_PLUGIN .*, [12][)]$")
# (round 190pq: an edit of the table re-runs CMake, so a newly built entry gets its targets in an existing build folder)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/plugin/plugins.def")
set(index 0)
set(LYNX_PLUGIN_TARGETS lynx_clap)
foreach(line IN LISTS LYNX_PLUGIN_LINES)
    # (round 190ov: the LV2 URI comes from the clap id, read first: a REGEX REPLACE resets CMAKE_MATCH_<n>)
    string(REGEX REPLACE "^LYNX_PLUGIN [(]\"[^\"]+\", [01], [^,]+, [^,]+, \"com[.]ka1-s[.]lynx[.]([^\"]+)\", .*$" "\\1" lv2_id "${line}")
    if(NOT line MATCHES "^LYNX_PLUGIN [(]\"([^\"]+)\", ([01]), [^,]+, [^,]+, \"[^\"]+\", (0x[0-9a-f]+), \"([^\"]+)\", ([12])[)]$")
        message(FATAL_ERROR "src/plugin/plugins.def: can't read: ${line}")
    endif()
    if(CMAKE_MATCH_5 STREQUAL "2")
        set(name "${CMAKE_MATCH_1}")
        set(target "lynx_vst3_${index}")
        lynx_plugin_module(${target} src/plugin/Vst3Entry.cpp entry)
        target_compile_definitions(${entry} PRIVATE LYNX_EXPORT_INDEX=${index} JucePlugin_Name="${name}" JucePlugin_IsSynth=${CMAKE_MATCH_2}
            JucePlugin_PluginCode=${CMAKE_MATCH_3} JucePlugin_Vst3Category="${CMAKE_MATCH_4}")
        lynx_finish_plugin(${target})
        if(APPLE)
            # a bundle: <name>.vst3/Contents/{Info.plist, MacOS/<name>}
            set_source_files_properties(src/plugin/Vst3Entry.cpp PROPERTIES COMPILE_OPTIONS "-xobjective-c++")
            string(REGEX REPLACE "[^A-Za-z0-9]" "-" bundle_id "${name}")
            set_target_properties(${target} PROPERTIES BUNDLE TRUE BUNDLE_EXTENSION vst3 OUTPUT_NAME "${name}"
                LIBRARY_OUTPUT_DIRECTORY "${LYNX_PLUGIN_OUT}"
                MACOSX_BUNDLE_GUI_IDENTIFIER "com.ka1-s.lynx.vst3.${bundle_id}"
                MACOSX_BUNDLE_BUNDLE_NAME "${name}"
                MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
                MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
                MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/resources/plugin/Info.plist.in")
        else()
            set_target_properties(${target} PROPERTIES
                OUTPUT_NAME "${name}"
                LIBRARY_OUTPUT_DIRECTORY "${LYNX_PLUGIN_OUT}/${name}.vst3/Contents/${LYNX_VST3_ARCH}")
        endif()
        if(WIN32)
            set_target_properties(${target} PROPERTIES SUFFIX ".vst3")
        endif()
        list(APPEND LYNX_PLUGIN_TARGETS ${target})

        # round 190ov: on Linux the same short list as LV2 bundles (JUCE's LV2 wrapper, plugin/Lv2Entry.cpp):
        # <name with dashes>.lv2/{<name>.so, manifest.ttl, dsp.ttl, ui.ttl}, the .ttl files written by JUCE's juce_lv2_helper
        if(UNIX AND NOT APPLE AND LYNX_PLUGINS_LV2)
            set(lv2_defs LYNX_EXPORT_INDEX=${index} JucePlugin_Name="${name}" JucePlugin_IsSynth=${CMAKE_MATCH_2}
                JucePlugin_PluginCode=${CMAKE_MATCH_3} JucePlugin_Vst3Category="${CMAKE_MATCH_4}"
                JucePlugin_LV2URI="https://lynx-share.com/plugins/lv2/${lv2_id}")
            # (round 190pk: an effect's LV2 class from its VST3 category, so LV2 hosts file it; JUCE wrote lv2:Plugin)
            set(lv2_class "")
            set(lv2_category "${CMAKE_MATCH_4}") # (copied: the MATCHES below resets CMAKE_MATCH_<n>)
            if(CMAKE_MATCH_2 STREQUAL "0")
                foreach(pair "EQ=EQPlugin" "Dynamics=DynamicsPlugin" "Reverb=ReverbPlugin" "Delay=DelayPlugin" "Pitch=PitchPlugin")
                    string(REPLACE "=" ";" pair "${pair}")
                    list(GET pair 0 word)
                    list(GET pair 1 cls)
                    if(lv2_class STREQUAL "" AND lv2_category MATCHES "(^|[|])${word}")
                        set(lv2_class "lv2:${cls}")
                    endif()
                endforeach()
            endif()
            if(NOT lv2_class STREQUAL "")
                list(APPEND lv2_defs JucePlugin_LV2Class="${lv2_class}")
            endif()
            string(REGEX REPLACE "[^A-Za-z0-9]" "-" lv2_name "${name}")
            set(lv2_target "lynx_lv2_${index}")
            lynx_plugin_module(${lv2_target} src/plugin/Lv2Entry.cpp entry)
            target_compile_definitions(${entry} PRIVATE ${lv2_defs})
            target_include_directories(${entry} PRIVATE src/plugin/lv2)
            target_link_libraries(${entry} PRIVATE juce_lilv_headers)
            lynx_finish_plugin(${lv2_target})
            set_target_properties(${lv2_target} PROPERTIES OUTPUT_NAME "${lv2_name}" LIBRARY_OUTPUT_DIRECTORY "${LYNX_PLUGIN_OUT}/${lv2_name}.lv2")
            if(NOT TARGET lynx_lv2_helper)
                add_executable(lynx_lv2_helper "${juce_SOURCE_DIR}/modules/juce_audio_plugin_client/LV2/juce_LV2ManifestHelper.cpp")
                target_compile_features(lynx_lv2_helper PRIVATE cxx_std_17)
                target_link_libraries(lynx_lv2_helper PRIVATE ${CMAKE_DL_LIBS})
            endif()
            add_custom_command(TARGET ${lv2_target} POST_BUILD COMMAND lynx_lv2_helper "$<TARGET_FILE:${lv2_target}>" VERBATIM)
            list(APPEND LYNX_PLUGIN_TARGETS ${lv2_target})
        endif()
    endif()
    math(EXPR index "${index} + 1")
endforeach()

lynx_plugin_module(lynx_clap src/plugin/ClapEntry.cpp entry)
lynx_finish_plugin(lynx_clap)
if(APPLE)
    # a bundle: LYNX Plugins.clap/Contents/{Info.plist, MacOS/LYNX Plugins}
    set_target_properties(lynx_clap PROPERTIES BUNDLE TRUE BUNDLE_EXTENSION clap OUTPUT_NAME "LYNX Plugins"
        LIBRARY_OUTPUT_DIRECTORY "${LYNX_PLUGIN_OUT}"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.ka1-s.lynx.clap"
        MACOSX_BUNDLE_BUNDLE_NAME "LYNX Plugins"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/resources/plugin/Info.plist.in")
else()
    set_target_properties(lynx_clap PROPERTIES OUTPUT_NAME "LYNX Plugins" SUFFIX ".clap" LIBRARY_OUTPUT_DIRECTORY "${LYNX_PLUGIN_OUT}")
endif()

# the check: loads the built plugins as a host does (docs/PLUGIN_EXPORT.md)
add_executable(plugexporttest tools/plugexporttest.cpp)
target_link_libraries(plugexporttest PRIVATE lynx_plugin_runtime)

# every plugin of the table: cmake --build <dir> --target lynx_plugins (scripts/package-plugins.sh packs them)
add_custom_target(lynx_plugins DEPENDS ${LYNX_PLUGIN_TARGETS} plugexporttest)
