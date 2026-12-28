#pragma once

// Round 192b: the ending LYNX adds to a name typed in a save dialog ("Song" -> "Song.wav"). Windows' and macOS' dialogs add it themselves; zenity, kdialog and
// JUCE's own one don't, so the file that is written is not the one they asked about: ui/SaveChooser.h asks then.

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace lynx::saveending
{
inline std::string lower (std::string text)
{
    for (auto& c : text)
        if (c >= 'A' && c <= 'Z')
            c = (char) (c - 'A' + 'a');
    return text;
}

// The file name to write for a typed one. `endings` (without a dot): those this dialog writes, the first is the one that is added. A name with one of them
// stays as it is. Another file type's ending is replaced ("Song.mp3" in a dialog that writes WAV), as before; anything else after a dot is part of the name
// ("Take v1.2" became "Take v1.wav").
inline std::string withEnding (std::string name, const std::vector<std::string>& endings)
{
    static const char* const others[] { "wav", "mp3", "flac", "ogg", "opus", "aif", "aiff", "m4a", "aac", "wma", "mid", "midi", "fsc", "lynx", "flp", "als", "flm", "zip",
                                        "lynxpack", "lynxpreset", "lynxchannel", "fxp", "fxb", "vstpreset", "fst", "fnv", "dwp", "dwb", "adg", "agr", "dawproject",
                                        "txt", "csv", "json", "mp4", "mov", "mkv", "avi", "webm" };
    if (endings.empty())
        return name;
    while (name.size() > 1 && name.back() == '.')
        name.pop_back();
    if (const auto dot = name.rfind ('.'); dot != std::string::npos && dot > 0)
    {
        const auto ending = lower (name.substr (dot + 1));
        if (std::any_of (endings.begin(), endings.end(), [&] (const auto& e) { return lower (e) == ending; }))
            return name;
        if (std::any_of (std::begin (others), std::end (others), [&] (const char* e) { return ending == e; }))
            name.erase (dot);
    }
    return name + "." + endings.front();
}

// Whether to ask before writing `file` when `chosen` is what the dialog asked about
inline bool asksFirst (const std::string& chosen, const std::string& file, bool isThere) { return isThere && file != chosen; }
} // namespace lynx::saveending
