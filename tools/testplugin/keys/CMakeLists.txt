# LYNX's test plug-ins for the keys a plug-in leaves (discussion #345, round 192a): real JUCE plug-ins, since those are what people
# use. cmake -B out -DJUCE_DIR=<JUCE 8.0.4> tools/testplugin/keys; tools/hostkeys192a.py drives them.
#   LYNX Keys Uses   its editor uses every key;   LYNX Keys Leaves   uses none;   LYNX Keys Field   has a text field with the focus
#   LYNX Keys Faults (round 196h) uses every key; its Popup button opens a native window that faults on a hit test from outside
cmake_minimum_required (VERSION 3.22)
project (LYNX_TEST_KEYS VERSION 1.0.0 LANGUAGES C CXX)
set (CMAKE_CXX_STANDARD 17)
add_subdirectory ("${JUCE_DIR}" juce EXCLUDE_FROM_ALL)
foreach (kind Uses Leaves Field Faults)
    string (SUBSTRING ${kind} 0 1 letter)
    if (kind STREQUAL "Faults")
        set (letter X) # (F is Field's)
    endif()
    string (TOLOWER ${letter} small)
    juce_add_plugin (LynxKeys${kind} PRODUCT_NAME "LYNX Keys ${kind}" COMPANY_NAME "LYNX SHARE" BUNDLE_ID "com.lynxshare.test.keys.${small}"
        PLUGIN_MANUFACTURER_CODE Lynx PLUGIN_CODE Lk${letter}${small} FORMATS VST3 IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE COPY_PLUGIN_AFTER_BUILD FALSE VST3_AUTO_MANIFEST FALSE)
    target_sources (LynxKeys${kind} PRIVATE keys.cpp)
    target_compile_definitions (LynxKeys${kind} PRIVATE LYNX_KEYS_KIND=\"${kind}\" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries (LynxKeys${kind} PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
endforeach()
