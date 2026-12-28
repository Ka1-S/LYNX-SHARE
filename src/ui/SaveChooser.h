#pragma once

// Round 192b: every dialog that writes one file. The ending is added to the chosen name (core/SaveEnding.h), and when that is another file than the dialog
// asked about and it is there, LYNX asks before it is replaced (ui/ReplaceQuestion.h). The song export has a question of its own, about all its files
// (ExportDialog.cpp, round 193c), and Save as refuses such a name (MainComponent::chooseSaveFile).

#include "core/SaveEnding.h"
#include "engine/SafeText.h"
#include "ui/FileChoosers.h"
#include "ui/ReplaceQuestion.h"

namespace lynx::ui
{
// `endings` as in core/SaveEnding.h, a leading dot does not matter
inline juce::File withEnding (const juce::File& chosen, const juce::StringArray& endings)
{
    std::vector<std::string> list;
    for (const auto& e : endings)
        list.push_back (e.trimCharactersAtStart (".").toStdString());
    return chosen.getSiblingFile (lynx::utf8text::toJuce (saveending::withEnding (chosen.getFileName().toStdString(), list)));
}

// `write` gets the file, on the message thread, maybe after a question: what it holds on to may be gone by then (a component: SafePointer). `title`: the question's
template <typename Holder>
void launchSaveChooser (Holder& holder, const juce::String& title, const juce::StringArray& endings, std::function<void (const juce::File&)> write)
{
    const auto done = [title, endings, write = std::move (write)] (const juce::FileChooser& fc) {
        const auto chosen = fc.getResult();
        if (chosen == juce::File())
            return;
        const auto file = withEnding (chosen, endings);
        askBeforeReplacing (title, chosen, file, [write, file] { write (file); });
    };
    constexpr auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting;
    if constexpr (std::is_copy_constructible_v<Holder>) // (a shared one: its callback keeps it)
        launchChooser (holder, flags, [done, holder] (const juce::FileChooser& fc) { done (fc); });
    else
        launchChooser (holder, flags, done);
}
} // namespace lynx::ui
