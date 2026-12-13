#pragma once

// Round 190ss (#300, LYNX extra; 0.1.33 block C): which controls the linked Playlist track headers show (Settings › LYNX
// extras › "Link Playlist tracks to mixer tracks": M, S, record arm, volume and pan, the insert effects column) and what a
// wider or taller header does with its room. FL's own headers (the default, FL-exact), the Simple headers (BandLab) and the
// Live headers keep their DAWs' look: this applies to the linked headers only.
//
// The model: Logic's "Configure Track Header" (a checklist of elements), REAPER's Theme Adjuster (its TCP keeps the fader
// at a set size and gives the room of a wide panel to the FX and I/O columns; knob or fader), Live's arrangement mixer
// controls (I/O, sends, mixer shown as the lane grows). yannik's pictures (issue #300, 11-29): a wider header made the
// volume fader longer and nothing else.
//
// A per-user preference (ui-options.txt "trackHeader"), never the project's. The default is the header as it was, so
// nothing changes until the user touches it, but for a header made wider by hand (Settings › LYNX extras › "Drag the track
// header column's right edge"): its fader stops at `faderMax` and an I/O column takes the room. The insert effects column
// keeps its own switch (PlaylistComponent::showTrackInserts) and the level meters theirs (widemeter::on): the Customize
// dialog's checklist switches those same settings. No JUCE: tests/Custom190ssTests.inc.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#ifndef TR_NOOP
 #define TR_NOOP(text) text
#endif

namespace lynx::trackheader
{
enum class Element : std::uint8_t
{
    mute,
    solo,
    arm,    // an audio track's record arm and its input button
    volume,
    pan,
    io,     // the I/O column: input, output and sends (only where the header has the room)
    count_
};
constexpr int elementCount = (int) Element::count_;

inline const char* elementId (Element e)
{
    static constexpr std::array<const char*, elementCount> ids { "mute", "solo", "arm", "volume", "pan", "io" };
    return ids[(std::size_t) e];
}

inline const char* elementName (Element e)
{
    static constexpr std::array<const char*, elementCount> names { TR_NOOP ("Mute"), TR_NOOP ("Solo"), TR_NOOP ("Record arm and input (audio tracks)"),
                                                                   TR_NOOP ("Volume"), TR_NOOP ("Pan"),
                                                                   TR_NOOP ("I/O: input, output and sends (where the header has the room)") };
    return names[(std::size_t) e];
}

struct Layout
{
    std::array<bool, elementCount> shown { true, true, true, true, true, true };
    bool volumeKnob = false; // the volume as a small knob beside the pan knob, on the first row (else the fader under it)

    bool isShown (Element e) const noexcept { return shown[(std::size_t) e]; }
    void setShown (Element e, bool on) noexcept { shown[(std::size_t) e] = on; }
    bool isDefault() const noexcept { return *this == Layout {}; }
    bool operator== (const Layout&) const = default;

    // "hide=io,pan;volume=knob" (empty for the default)
    std::string toString() const
    {
        std::string hidden;
        for (int i = 0; i < elementCount; ++i)
            if (! shown[(std::size_t) i])
                hidden += std::string (hidden.empty() ? "" : ",") + elementId ((Element) i);
        std::string s;
        if (! hidden.empty())
            s = "hide=" + hidden;
        if (volumeKnob)
            s += std::string (s.empty() ? "" : ";") + "volume=knob";
        return s;
    }

    static Layout fromString (const std::string& text)
    {
        Layout l;
        std::size_t start = 0;
        while (start <= text.size())
        {
            const auto end = std::min (text.find (';', start), text.size());
            const auto part = text.substr (start, end - start);
            if (part.rfind ("hide=", 0) == 0)
            {
                auto list = part.substr (5) + ",";
                std::size_t at = 0;
                for (auto comma = list.find (','); comma != std::string::npos; at = comma + 1, comma = list.find (',', at))
                    for (int i = 0; i < elementCount; ++i)
                        if (list.substr (at, comma - at) == elementId ((Element) i))
                            l.shown[(std::size_t) i] = false;
            }
            else if (part == "volume=knob")
                l.volumeKnob = true;
            start = end + 1;
        }
        return l;
    }
};

inline Layout& current()
{
    static Layout layout;
    return layout;
}

// Issue #476 (round 190wm, LYNX extra "playlist.ioOneClick", off): a plain click on the I/O column opens the insert's
// routing in the Mixer, as before 0.1.35. Off: a plain click selects the track like the rest of the header and
// Ctrl+click opens the routing (ui-options.txt "ioOneClick", message thread)
inline bool& ioOneClick() noexcept
{
    static bool on = false;
    return on;
}
inline bool ioOpensRouting (bool ctrl) noexcept { return ctrl || ioOneClick(); }

// --- the room -----------------------------------------------------------------------------------------------------------
constexpr int faderMax = 150;  // REAPER's TCP fader stops growing; a longer bar gains nothing (issue #300)
constexpr int ioMin = 96;      // the I/O column's least width ("Out: Master" in the caption font, with its margins)
constexpr int ioMax = 220;
constexpr int knob = 14;       // the linked headers' small knobs (the pan knob's size)

// The second row of a linked header, from x `left` to x `right` (left of the inserts column and the selection strip):
// the fader, the pan knob 6 px after it, then (when shown and there is room) the I/O column 10 px after the knob.
struct Body
{
    int faderX = 0, faderWidth = 0; // 0: no fader (hidden, or the knob)
    int panX = -1;                  // -1: no pan knob on this row
    int ioX = 0, ioWidth = 0;       // 0: no I/O column
};

inline Body body (const Layout& l, int left, int right, int cap = faderMax)
{
    Body b;
    const auto room = right - left;
    auto x = left;
    const auto fader = l.isShown (Element::volume) && ! l.volumeKnob;
    const auto pan = l.isShown (Element::pan) && ! l.volumeKnob; // (with the knob, volume and pan sit on the first row)
    const auto tail = pan ? 6 + knob + 6 : 6;                   // what follows the fader (the pan knob and its gaps)
    if (fader)
    {
        b.faderX = x;
        // today's bar: the whole room left of the knob; now never past faderMax
        b.faderWidth = std::max (20, std::min (cap, room - tail));
        x += b.faderWidth;
    }
    if (pan)
    {
        b.panX = x + 6;
        x = b.panX + knob;
    }
    if (l.isShown (Element::io))
    {
        const auto ioX = fader || pan ? x + 10 : x;
        const auto width = std::min (ioMax, right - 4 - ioX);
        if (width >= ioMin)
        {
            b.ioX = ioX;
            b.ioWidth = width;
        }
    }
    return b;
}

// The I/O column's rows for a track of `rows` text rows of room: the input (audio tracks), the output, then the sends,
// as many as fit. Returns how many sends show (the last row says "+N more" when some do not).
struct IoRows
{
    bool input = false;
    int sends = 0;
    bool more = false;
};

inline IoRows ioRows (int rows, bool hasInput, int sendCount)
{
    IoRows r;
    if (rows <= 0)
        return r;
    auto left = rows - 1; // (the output's row)
    if (hasInput && left > 0)
    {
        r.input = true;
        --left;
    }
    if (sendCount <= left)
        r.sends = sendCount;
    else
    {
        r.sends = std::max (0, left - 1);
        r.more = true;
    }
    return r;
}
} // namespace lynx::trackheader
