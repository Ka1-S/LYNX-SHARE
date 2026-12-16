// Round 190zp-a (0.1.35 UX part 4, the look): the room a plugin editor's caption takes beside its item when it does not
// fit (core/CaptionRoom.h; the text-fit gate's editor captions).

#include "core/CaptionRoom.h"

TEST (look190zpa_caption_room_stops_halfway_to_each_neighbour)
{
    using namespace lynx::captionroom;
    // three knobs in a row, 30 wide, 10 apart; the middle one's caption (its own width) grows 5 on each side: halfway
    // to each neighbour, so the neighbours' own grown captions never meet it
    const std::vector<Box> items { { 0, 0, 30, 50 }, { 40, 0, 70, 50 }, { 80, 0, 110, 50 } };
    const auto others = [&items] (std::size_t self) {
        return [&items, self] (auto&& visit) {
            for (std::size_t i = 0; i < items.size(); ++i)
                if (i != self)
                    visit (items[i], false);
        };
    };
    const Box bounds { 0, 0, 200, 100 };
    const auto mid = widen (Box { 40, 38, 70, 50 }, items[1], bounds, 36.0f, 0.0f, Align::centre, others (1));
    CHECK (std::abs (mid.left - 35.0f) < 1e-4f && std::abs (mid.right - 75.0f) < 1e-4f);
    // the last one: 5 to the left, and to the right the editor's edge minus the pad, but centred: 5 on each side
    const auto last = widen (Box { 80, 38, 110, 50 }, items[2], bounds, 36.0f, 0.0f, Align::centre, others (2));
    CHECK (std::abs (last.left - 75.0f) < 1e-4f && std::abs (last.right - 115.0f) < 1e-4f);
    // left aligned: only to the right
    const auto leftAligned = widen (Box { 80, 38, 110, 50 }, items[2], bounds, 36.0f, 0.0f, Align::left, others (2));
    CHECK (std::abs (leftAligned.left - 80.0f) < 1e-4f && std::abs (leftAligned.right - 146.0f) < 1e-4f); // (36 past its side)
    // a neighbour above or below the caption's rows does not count
    const std::vector<Box> stacked { { 0, 0, 30, 50 }, { 32, 60, 62, 90 } };
    const auto alone = widen (Box { 0, 38, 30, 50 }, stacked[0], bounds, 36.0f, 0.0f, Align::left, [&] (auto&& visit) { visit (stacked[1], false); });
    CHECK (std::abs (alone.right - 66.0f) < 1e-4f);
}

TEST (look190zpa_caption_room_keeps_inside_its_section_and_never_shrinks)
{
    using namespace lynx::captionroom;
    const Box section { 10, 0, 60, 100 }, knob { 20, 10, 50, 60 };
    const auto grown = widen (Box { 20, 48, 50, 60 }, knob, Box { 0, 0, 300, 300 }, 36.0f, 2.0f, Align::centre,
                              [&] (auto&& visit) { visit (section, true); });
    CHECK (std::abs (grown.left - 12.0f) < 1e-4f && std::abs (grown.right - 58.0f) < 1e-4f);
    // neighbours that overlap the item: the caption keeps the box it was given
    const auto kept = widen (Box { 15, 48, 55, 60 }, knob, Box { 0, 0, 300, 300 }, 36.0f, 0.0f, Align::centre,
                             [&] (auto&& visit) { visit (Box { 0, 10, 22, 60 }, false); visit (Box { 48, 10, 80, 60 }, false); });
    CHECK (std::abs (kept.left - 15.0f) < 1e-4f && std::abs (kept.right - 55.0f) < 1e-4f);
    // an item behind this one (a display it sits on) is no neighbour
    const auto behind = widen (Box { 20, 48, 50, 60 }, knob, Box { 0, 0, 300, 300 }, 10.0f, 0.0f, Align::centre,
                               [&] (auto&& visit) { visit (Box { 0, 0, 200, 200 }, false); });
    CHECK (std::abs (behind.left - 10.0f) < 1e-4f && std::abs (behind.right - 60.0f) < 1e-4f);
}

TEST (look190zpa_the_rest_of_the_colour_information_is_counted)
{
    // audit K-a11yVision 432f83: the colour pairs beyond the controls' states (190zg-c's statePairs) are counted, each with
    // its second cue; the colour-only ones (FL's velocity shading, the muted note) stay apart under every simulation in
    // every built-in theme
    using namespace lynx::themes;
    int colourOnly = 0, withCue = 0;
    for (const auto& spec : builtInThemes())
    {
        const auto palette = adjustedPalette (spec);
        for (const auto& pair : otherPairs (palette))
        {
            if (pair.secondCue != nullptr)
            {
                ++withCue;
                continue;
            }
            for (const auto v : visions)
            {
                const auto d = visionDifference (pair.a, pair.b, v);
                CHECK (d >= mergedBelow);
                if (d < mergedBelow)
                    std::printf ("  colour-only pair merges: %s, %s, %s (%.1f)\n", spec.name.c_str(), visionName (v), pair.name, d);
            }
            if (spec.name == "LYNX")
                ++colourOnly;
        }
    }
    CHECK (colourOnly == 2);
    CHECK (withCue > 0);
}

TEST (look190zpa_enable_midi_remote_control_is_kept)
{
    // FL's Options › "Enable MIDI remote control": on by default (nothing written), off kept in the MIDI settings file
    lynx::prefs::MidiPrefs p;
    CHECK (p.remoteControl);
    CHECK (p.toText().find ("remoteControl") == std::string::npos);
    p.remoteControl = false;
    const auto text = p.toText();
    CHECK (text.find ("remoteControl=0") != std::string::npos);
    CHECK (! lynx::prefs::MidiPrefs::fromText (text).remoteControl);
    CHECK (lynx::prefs::MidiPrefs::fromText ("pickup=1\n").remoteControl);
}
