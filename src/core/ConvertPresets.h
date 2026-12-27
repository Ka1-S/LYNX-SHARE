#pragma once

// Round 193c (issue #548): the choices of Tools › Convert audio files... as text, for the last ones used and for presets
// under a name. The names follow the Export window's rules (exportopts::cleanPresetName). No JUCE: tests/Convert193cTests.inc.

#include <algorithm>
#include <cstdlib>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "core/ConvertSettings.h"
#include "core/Preferences.h"

namespace lynx::convert
{
// Choices any window and any file may hold, made safe: unknown values become the defaults
inline Settings fitted (Settings s, bool m4aOffered = true)
{
    using F = exportopts::Format;
    s.out = exportopts::clamped (s.out);
    if (s.out.format == F::aac && ! m4aOffered)
        s.out.format = F::wav;
    const auto& rates = exportopts::sampleRates();
    if (std::find (rates.begin(), rates.end(), (double) s.rate) == rates.end())
        s.rate = 0;
    if (s.bits != 16 && s.bits != 24 && s.bits != 32)
        s.bits = 0;
    if (s.bits == 32 && s.out.format != F::wav)
        s.bits = 24;
    s.channels = std::clamp (s.channels, 0, 2);
    s.taken = s.taken == Taken::skip ? Taken::skip : Taken::number;
    if (s.level != Level::peak && s.level != Level::loudness)
        s.level = Level::off;
    const auto within = [] (double v, double low, double high, double other) { return v >= low && v <= high ? v : other; };
    s.levelDb = s.level == Level::loudness ? within (s.levelDb, -40.0, -5.0, -14.0) : within (s.levelDb, -40.0, 0.0, -1.0);
    s.trimDb = within (s.trimDb, -120.0, 0.0, 0.0);
    s.fadeMs = within (s.fadeMs, 0.0, 60000.0, 0.0);
    if (s.name.empty())
        s.name = "$name";
    return s;
}

inline std::string toText (const Settings& s)
{
    const auto oneLine = [] (std::string t) {
        std::erase_if (t, [] (char c) { return c == '\n' || c == '\r'; });
        return t;
    };
    std::ostringstream t;
    t.imbue (std::locale::classic());
    t << "format=" << (int) s.out.format << "\nmp3Kbps=" << s.out.mp3Kbps << "\nmp3Vbr=" << s.out.mp3Vbr << "\noggKbps=" << s.out.oggKbps
      << "\naacKbps=" << s.out.aacKbps << "\nflacLevel=" << s.out.flacLevel << "\ndither=" << (int) s.out.dither << "\nbits=" << s.bits
      << "\nrate=" << s.rate << "\nchannels=" << s.channels << "\nbeside=" << (s.besideSource ? 1 : 0)
      << "\nfolder=" << prefs::encodeSettingsPath (oneLine (s.folder)) << "\nkeepFolders=" << (s.keepFolders ? 1 : 0)
      << "\nsubfolders=" << (s.subfolders ? 1 : 0) << "\nname=" << oneLine (s.name) << "\ntaken=" << (int) s.taken
      << "\nlevel=" << (int) s.level << "\nlevelDb=" << s.levelDb << "\ntrimDb=" << s.trimDb << "\nfadeMs=" << s.fadeMs
      << "\ndetails=" << (s.details ? 1 : 0) << "\n";
    return t.str();
}

inline Settings settingsFromText (const std::string& text)
{
    const auto kv = prefs::parseKeyValues (text);
    Settings s;
    const auto number = [&kv] (const char* key, double other) {
        const auto it = kv.find (key);
        if (it == kv.end())
            return other;
        std::istringstream in (it->second);
        in.imbue (std::locale::classic());
        double v = 0.0;
        return in >> v && v > -1.0e9 && v < 1.0e9 ? v : other;
    };
    const auto whole = [&number] (const char* key, int other) { return (int) number (key, other); };
    const auto yes = [&number] (const char* key, bool other) { return number (key, other ? 1 : 0) != 0.0; };
    s.out.format = (exportopts::Format) whole ("format", (int) s.out.format);
    s.out.mp3Kbps = whole ("mp3Kbps", s.out.mp3Kbps);
    s.out.mp3Vbr = whole ("mp3Vbr", s.out.mp3Vbr);
    s.out.oggKbps = whole ("oggKbps", s.out.oggKbps);
    s.out.aacKbps = whole ("aacKbps", s.out.aacKbps);
    s.out.flacLevel = whole ("flacLevel", s.out.flacLevel);
    s.out.dither = (exportopts::DitherMode) whole ("dither", (int) s.out.dither);
    s.bits = whole ("bits", s.bits);
    s.rate = whole ("rate", s.rate);
    s.channels = whole ("channels", s.channels);
    s.besideSource = yes ("beside", s.besideSource);
    if (const auto it = kv.find ("folder"); it != kv.end())
        s.folder = prefs::decodeSettingsPath (it->second);
    s.keepFolders = yes ("keepFolders", s.keepFolders);
    s.subfolders = yes ("subfolders", s.subfolders);
    if (const auto it = kv.find ("name"); it != kv.end())
        s.name = it->second;
    s.taken = (Taken) whole ("taken", (int) s.taken);
    s.level = (Level) whole ("level", (int) s.level);
    s.levelDb = number ("levelDb", s.levelDb);
    s.trimDb = number ("trimDb", s.trimDb);
    s.fadeMs = number ("fadeMs", s.fadeMs);
    s.details = yes ("details", s.details);
    return fitted (s);
}

struct Preset
{
    std::string name;
    Settings settings;
    bool operator== (const Preset&) const = default;
};

inline std::string lowered (std::string s)
{
    for (auto& c : s)
        c = c >= 'A' && c <= 'Z' ? (char) (c - 'A' + 'a') : c;
    return s;
}

inline std::vector<Preset> withoutPreset (std::vector<Preset> list, const std::string& name)
{
    std::erase_if (list, [wanted = lowered (exportopts::cleanPresetName (name))] (const Preset& p) { return lowered (p.name) == wanted; });
    return list;
}

// The list with this preset in it, in the names' order; one of the same name (capitals or not) is replaced
inline std::vector<Preset> withPreset (std::vector<Preset> list, Preset preset)
{
    preset.name = exportopts::cleanPresetName (preset.name);
    if (preset.name.empty())
        return list;
    list = withoutPreset (std::move (list), preset.name);
    list.push_back (std::move (preset));
    std::stable_sort (list.begin(), list.end(), [] (const Preset& a, const Preset& b) { return lowered (a.name) < lowered (b.name); });
    return list;
}

inline std::string presetsToText (const std::vector<Preset>& list)
{
    std::string text;
    for (const auto& p : list)
        text += "[" + p.name + "]\n" + toText (p.settings) + "\n";
    return text;
}

inline std::vector<Preset> presetsFromText (const std::string& text)
{
    std::vector<Preset> list;
    std::string name, block, line;
    const auto keep = [&] {
        if (! name.empty())
            list = withPreset (std::move (list), { name, settingsFromText (block) });
        block.clear();
    };
    std::istringstream in (text);
    while (std::getline (in, line))
    {
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.size() >= 2 && line.front() == '[' && line.back() == ']')
        {
            keep();
            name = exportopts::cleanPresetName (line.substr (1, line.size() - 2));
        }
        else
            block += line + "\n";
    }
    keep();
    return list;
}
} // namespace lynx::convert
