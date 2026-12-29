#pragma once

// QUEUE-0.1.37 Q98 (round 194t): the crash notice's "Last step: {0}" showed the step in English inside a translated
// sentence. The session file keeps its steps in English (crash-history.log and the reports stay readable for us); the
// notice translates the steps it knows: a fixed English start and the rest (a plug-in's or a file's name) kept as it is.
// An unknown step stays English.
//
// No JUCE: tests/Round194tTests.inc. The formats are translation keys (TR_NOOP).

#include <string>
#include <string_view>

#ifndef TR_NOOP
 #define TR_NOOP(text) text
#endif

namespace lynx::steptext
{
struct Parts
{
    const char* format = nullptr; // the translation key, "{0}" where the name goes; nullptr = not a known step
    std::string name;             // the rest of the step (a plug-in, a project, a file)
};

// The steps crashguard::note writes that a user may see as the last one (longer starts before shorter ones)
inline Parts split (std::string_view step)
{
    struct Known
    {
        std::string_view start;
        const char* format;
    };
    static constexpr Known withName[] = {
        { "opening project without plugins ", TR_NOOP ("opening the project {0} without plugins") },
        { "opening project ", TR_NOOP ("opening the project {0}") },
        { "opening the editor of ", TR_NOOP ("opening the window of {0}") },
        { "closing the editor of ", TR_NOOP ("closing the window of {0}") },
        { "making the editor of ", TR_NOOP ("making the window of {0}") },
        { "loading plugin ", TR_NOOP ("loading the plugin {0}") },
        { "loaded plugin ", TR_NOOP ("loaded the plugin {0}") },
        { "export started: ", TR_NOOP ("export started: {0}") },
    };
    static constexpr Known exact[] = {
        { "audio device opened", TR_NOOP ("the audio device opened") },
        { "closing", TR_NOOP ("closing") },
        { "start-up", TR_NOOP ("start-up") },
    };
    for (const auto& k : exact)
        if (step == k.start)
            return { k.format, {} };
    for (const auto& k : withName)
        if (step.size() > k.start.size() && step.substr (0, k.start.size()) == k.start)
            return { k.format, std::string (step.substr (k.start.size())) };
    return {};
}
} // namespace lynx::steptext
