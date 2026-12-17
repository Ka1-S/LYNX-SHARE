#pragma once

// Round 190zz-C (audit I-liveChat:1.5:c5fa7c and :1.0:676e6d; the 190zb decision "chat history storage": local-only,
// opt-in, per room). The rules of the live session chat's history and presence cues, no JUCE (the core tests check
// them); engine/LiveSessions.cpp sends and keeps, ui/LiveChat.cpp shows.
//
// - History: off by default. "Keep this chat on this computer" (the chat window) keeps the room's lines in a small text
//   file in the profile (Live session/Chats/<room>.txt), on this computer only — nothing is stored on the relay, and the
//   other people decide for their own computers. The file stays after the session ends (File › Online session ›
//   "Saved chats...", where it can be deleted); joining the same room again shows those lines first and goes on keeping.
// - Presence cues: the host numbers every line (its "id"); a person who has the chat open reports the last line they
//   saw ("seen"), and the host passes everybody's on ("reads"): a line of mine shows "Read by Ana, Rui". A line typed by a
//   guest shows "Sending..." until the host has passed it on (delivered). Typing sends "typing" at most every 2.5 s; the
//   others show "Ana is typing..." for 6 s after the last one. Every line has its time (the host's clock).
// Old copies ignore the new messages and fields: their lines simply have no number and no read marks.

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace lynx::livechat
{
inline constexpr std::size_t keepLines = 1000;          // lines a kept chat holds (the oldest go first)
inline constexpr std::int64_t typingEveryMs = 2500;     // a "typing" message at most this often
inline constexpr std::int64_t typingShowsMs = 6000;     // how long "is typing..." shows after the last one
inline constexpr std::int64_t relayTypingEveryMs = 1000; // the host passes on one person's "typing" at most this often

struct Line
{
    std::int64_t at = 0;      // ms since 1970
    std::string name, text;
    std::uint32_t colour = 0;
    bool mine = false;
    bool operator== (const Line&) const = default;
};

struct Log
{
    std::string room, title; // title: whose session ("Ana's session") and when, for the list
    std::vector<Line> lines;
    bool operator== (const Log&) const = default;
};

// A room id usable as a file name: letters, digits, '-' and '_', 1..64 of them.
inline bool safeRoom (std::string_view room) noexcept
{
    return ! room.empty() && room.size() <= 64
           && std::all_of (room.begin(), room.end(), [] (char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; });
}

namespace detail
{
inline std::string escape (std::string_view s)
{
    std::string out;
    for (const auto c : s)
        if (c == '\\') out += "\\\\";
        else if (c == '\t') out += "\\t";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out += c;
    return out;
}
inline std::string unescape (std::string_view s)
{
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] != '\\' || i + 1 == s.size())
        {
            out += s[i];
            continue;
        }
        const auto c = s[++i];
        out += c == 't' ? '\t' : c == 'n' ? '\n' : c == 'r' ? '\r' : c;
    }
    return out;
}
inline std::vector<std::string_view> fields (std::string_view line)
{
    std::vector<std::string_view> out;
    while (true)
    {
        const auto tab = line.find ('\t');
        out.push_back (line.substr (0, tab));
        if (tab == std::string_view::npos)
            return out;
        line.remove_prefix (tab + 1);
    }
}
template <typename T>
inline T number (std::string_view s, T fallback)
{
    T n {};
    const auto r = std::from_chars (s.data(), s.data() + s.size(), n);
    return r.ec == std::errc() && r.ptr == s.data() + s.size() ? n : fallback;
}
} // namespace detail

// "lynx-chat/1", then "room\t<id>", "title\t<text>" and one "line\t<at>\t<colour>\t<mine 0/1>\t<name>\t<text>" per line
// (tabs, line breaks and backslashes escaped). The last keepLines lines are written.
inline std::string toText (const Log& log)
{
    std::string t = "lynx-chat/1\nroom\t" + detail::escape (log.room) + "\ntitle\t" + detail::escape (log.title) + "\n";
    const auto first = log.lines.size() > keepLines ? log.lines.size() - keepLines : 0;
    for (auto i = first; i < log.lines.size(); ++i)
    {
        const auto& l = log.lines[i];
        t += "line\t" + std::to_string (l.at) + "\t" + std::to_string (l.colour) + "\t" + (l.mine ? "1" : "0") + "\t" + detail::escape (l.name) + "\t"
             + detail::escape (l.text) + "\n";
    }
    return t;
}

// Unknown or broken lines are skipped; a file that is not a kept chat gives an empty log.
inline Log fromText (std::string_view text)
{
    Log log;
    bool header = false;
    while (! text.empty())
    {
        const auto end = text.find ('\n');
        auto line = text.substr (0, end);
        text = end == std::string_view::npos ? std::string_view() : text.substr (end + 1);
        if (! line.empty() && line.back() == '\r')
            line.remove_suffix (1);
        if (! header)
        {
            if (line != "lynx-chat/1")
                return {};
            header = true;
            continue;
        }
        const auto f = detail::fields (line);
        if (f[0] == "room" && f.size() == 2)
            log.room = detail::unescape (f[1]);
        else if (f[0] == "title" && f.size() == 2)
            log.title = detail::unescape (f[1]);
        else if (f[0] == "line" && f.size() == 6 && log.lines.size() < keepLines)
        {
            Line l;
            l.at = detail::number<std::int64_t> (f[1], 0);
            l.colour = detail::number<std::uint32_t> (f[2], 0);
            l.mine = f[3] == "1";
            l.name = detail::unescape (f[4]).substr (0, 64);
            l.text = detail::unescape (f[5]).substr (0, 600);
            if (! l.text.empty())
                log.lines.push_back (std::move (l));
        }
    }
    return log;
}

// Who has read line `id` (written by `writer`): the people whose last seen line is that one or later, not the writer and
// not `me`. `reads`: person -> the last line they saw. Line 0 (not numbered) has no readers.
inline std::vector<std::uint32_t> readers (const std::map<std::uint32_t, std::uint32_t>& reads, std::uint32_t id, std::uint32_t writer, std::uint32_t me)
{
    std::vector<std::uint32_t> out;
    if (id == 0)
        return out;
    for (const auto& [who, seen] : reads)
        if (who != writer && who != me && seen >= id)
            out.push_back (who);
    return out;
}

// A newer "seen" from one person only ever moves forward (an old one arriving late changes nothing). true = changed.
inline bool noteSeen (std::map<std::uint32_t, std::uint32_t>& reads, std::uint32_t who, std::uint32_t id)
{
    auto& seen = reads[who];
    if (id <= seen)
        return false;
    seen = id;
    return true;
}
} // namespace lynx::livechat
