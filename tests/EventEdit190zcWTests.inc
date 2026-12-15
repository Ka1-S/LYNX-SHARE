// --- Round 190zc-W (0.1.35 B13 tool windows, C-eventEditor 2a7f23 / c7adf7): FL's event editor Edit menu (Cut, Copy, Paste,
// Delete, Insert space, Delete space) with its main-menu switches "Relocate events" (default on) and "Auto smoothing"
// (default off); REA in docs/analise/REA_rodada190zcW.md §1.
#ifndef LYNX_MINI_HARNESS // (needs core/EventEdit)
#include "core/EventEdit.h"
#include "core/FlSettings.h"

namespace
{
lynx::PatternEvents eventLane190zcW (std::initializer_list<std::pair<int, float>> events)
{
    lynx::PatternEvents lane;
    for (const auto& [tick, value] : events)
        lane.events.push_back ({ tick, value });
    return lane;
}
} // namespace

TEST (eventedit_copy_insert_delete_space_round190zcW)
{
    using namespace lynx::eventedit;
    auto lane = eventLane190zcW ({ { 0, 0.1f }, { 24, 0.2f }, { 48, 0.3f }, { 72, 0.4f } });
    const auto clip = copyRange (lane, 24, 72);
    CHECK (clip.size() == 2u && clip[0].tick == 0 && clip[1].tick == 24 && clip[1].value == 0.3f);
    insertSpace (lane, 24, 96); // "Insert space": from 24 on, 96 ticks later
    CHECK (lane.events[0].tick == 0 && lane.events[1].tick == 120 && lane.events[3].tick == 168);
    deleteSpace (lane, 24, 120); // "Delete space": the gap closes again
    CHECK (lane == eventLane190zcW ({ { 0, 0.1f }, { 24, 0.2f }, { 48, 0.3f }, { 72, 0.4f } }));
    deleteSpace (lane, 24, 48); // the event at 24 goes, the later ones move back 24
    CHECK (lane == eventLane190zcW ({ { 0, 0.1f }, { 24, 0.3f }, { 48, 0.4f } }));
}

TEST (eventedit_paste_and_delete_with_relocate_round190zcW)
{
    using namespace lynx::eventedit;
    const auto original = eventLane190zcW ({ { 0, 0.1f }, { 24, 0.2f }, { 48, 0.3f } });
    const std::vector<lynx::PatternEvent> clip { { 0, 0.9f }, { 12, 0.8f } };

    auto relocated = original; // Relocate events on (FL's default): the paste makes room
    paste (relocated, 24, 24, clip, true);
    CHECK (relocated == eventLane190zcW ({ { 0, 0.1f }, { 24, 0.9f }, { 36, 0.8f }, { 48, 0.2f }, { 72, 0.3f } }));

    auto overwritten = original; // off: it writes over the span
    paste (overwritten, 24, 24, clip, false);
    CHECK (overwritten == eventLane190zcW ({ { 0, 0.1f }, { 24, 0.9f }, { 36, 0.8f }, { 48, 0.3f } }));

    auto removed = original; // Delete with Relocate on closes the gap, off leaves it
    remove (removed, 24, 48, true);
    CHECK (removed == eventLane190zcW ({ { 0, 0.1f }, { 24, 0.3f } }));
    auto erased = original;
    remove (erased, 24, 48, false);
    CHECK (erased == eventLane190zcW ({ { 0, 0.1f }, { 48, 0.3f } }));

    paste (erased, 0, 0, {}, true); // an empty clipboard changes nothing
    CHECK (erased == eventLane190zcW ({ { 0, 0.1f }, { 48, 0.3f } }));
}

TEST (eventedit_auto_smoothing_round190zcW)
{
    using namespace lynx::eventedit;
    // a drawn staircase 0 → 1 (one event a step, the jump at 60): smoothed into a curve through its ends, one event a step
    auto lane = eventLane190zcW ({ { 0, 0.0f }, { 12, 0.0f }, { 24, 0.0f }, { 36, 0.0f }, { 48, 0.0f }, { 60, 1.0f }, { 72, 1.0f }, { 84, 1.0f },
                                   { 96, 1.0f }, { 108, 1.0f }, { 120, 1.0f }, { 240, 0.5f } });
    autoSmooth (lane, 0, 121, 12);
    CHECK (lane.events.front().tick == 0 && lane.events.front().value == 0.0f);
    const auto end = std::find_if (lane.events.begin(), lane.events.end(), [] (const lynx::PatternEvent& e) { return e.tick == 120; });
    CHECK (end != lane.events.end() && end->value == 1.0f);
    int between = 0, outside = 0;
    for (const auto& e : lane.events)
    {
        if (e.tick > 120)
            continue;
        CHECK (e.tick % 12 == 0); // one event a step
        between += e.value > 0.05f && e.value < 0.95f ? 1 : 0;
        outside += e.value < 0.0f || e.value > 1.0f ? 1 : 0;
    }
    CHECK (between >= 1); // the jump became a slope
    const auto mid = std::find_if (lane.events.begin(), lane.events.end(), [] (const lynx::PatternEvent& e) { return e.tick == 60; });
    CHECK (mid != lane.events.end() && mid->value > 0.05f && mid->value < 0.95f);
    CHECK (outside == 0);
    CHECK (lane.events.back().tick == 240 && lane.events.back().value == 0.5f); // past the stroke: untouched
    for (std::size_t i = 1; i < lane.events.size(); ++i)
        CHECK (lane.events[i - 1].tick < lane.events[i].tick);

    auto two = eventLane190zcW ({ { 0, 0.2f }, { 24, 0.7f } }); // under three points: nothing to smooth
    autoSmooth (two, 0, 48, 12);
    CHECK (two == eventLane190zcW ({ { 0, 0.2f }, { 24, 0.7f } }));
}

TEST (flsettings_event_editor_switches_round190zcW)
{
    namespace fs = lynx::flsettings;
    fs::reset();
    CHECK (fs::options().eventRelocate.load() && ! fs::options().eventAutoSmooth.load()); // FL's defaults
    CHECK (fs::parse ("flEventRelocate", "0") && fs::parse ("flEventAutoSmooth", "1"));
    CHECK (! fs::options().eventRelocate.load() && fs::options().eventAutoSmooth.load());
    const auto text = fs::serialise();
    CHECK (text.find ("flEventRelocate=0") != std::string::npos && text.find ("flEventAutoSmooth=1") != std::string::npos);
    fs::reset();
    CHECK (fs::options().eventRelocate.load() && ! fs::options().eventAutoSmooth.load());
}
#endif
