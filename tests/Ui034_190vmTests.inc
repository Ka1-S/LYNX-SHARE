// Round 190vm (0.1.34 UI round, part 1): #399 follow-up (a native's preset changed while its notes sound). The menu keys
// (#405) and the Playlist's keys (#412) are checked in the app: --round190vmtest (src/Round190vmCheck.inc).

#include "core/LiveKeys.h"
#include "core/RulerGestures.h"
#include "core/LynxBanks.h"

namespace ui190vm
{
using namespace lynx;

// one channel of `kind` (its bank's preset `preset`), `keys` held over the whole one-bar pattern, Pattern mode, 120 BPM
inline std::optional<Song> song (InstrumentKind kind, int preset, const std::vector<int>& keys)
{
    auto c = banks::defaultChannel (kind, "Native");
    if (! c)
        return std::nullopt;
    if (preset > 0)
    {
        auto p = banks::withPreset (*c, preset);
        if (! p)
            return std::nullopt;
        c = p;
    }
    Song s;
    s.bpm = 120.0;
    s.mixer = Song::defaultMixer (2);
    s.channels.push_back (*c);
    auto& p = s.patterns.emplace_back();
    for (const auto k : keys)
    {
        Note n;
        n.channel = 0;
        n.start = 0;
        n.length = 4 * ppq;
        n.key = k;
        n.velocity = 0.78f;
        p.notes.push_back (n);
    }
    s.mode = PlayMode::pattern;
    s.currentPattern = 0;
    return s;
}

// The preset arrows' change (ChannelSettings' ◀ ▶: banks::withPreset / natives::withPreset, then editSong replaces the
// channel) while the pattern plays: rendered on the real-time path or with render-ahead; `stopAt`: the transport stops
// (the Play / Pause button). Returns {energy while playing before the change, energy from 1.5 s after the stop to the end}
struct Result
{
    double playing = 0.0, afterStop = 0.0;
    int litAfterStop = -1;
};
inline Result run (const Song& a, const Song& b, bool ahead, int changeAt, int stopAt, int blocks)
{
    Result res;
    std::vector<float> l, r;
    const auto look = [&] (int k, const float* x, int n, const NoteMask& keys) {
        const auto e = ra190gq::energy (x, n);
        if (k > 100 && k < changeAt)
            res.playing += e;
        if (k >= stopAt + 1030) // (1.5 s at 64-sample blocks)
            res.afterStop += e;
        if (k == blocks - 1)
            res.litAfterStop = morphine399::lit (keys);
    };
    if (! ahead)
    {
        auto sa = RackState::build (a, nullptr, 44100.0);
        auto sb = RackState::build (b, sa.get(), 44100.0);
        RackRenderer renderer;
        renderer.prepare (44100.0, 2048);
        LiveEventQueue live;
        MeterBank meters;
        ra190gq::Callback cb (a, 64, 0.0);
        cb.run (blocks, l, r, [&] (double start, int n, double, float* x, float* y, int k) {
            renderer.process (k < changeAt ? sa.get() : sb.get(), k < stopAt, start, n, x, y, &live, &meters, nullptr);
            look (k, x, n, renderer.soundingKeys (0));
        });
    }
    else
    {
        ra190gq::AheadRig rig (a, 0, {});
        ra190gq::Callback cb (a, 64, 0.0);
        cb.beforeBlock = [&] (int k) {
            if (k == changeAt)
                rig.exchange.publish (RackState::build (b, rig.ahead.currentState(), 44100.0));
        };
        cb.run (blocks, l, r, [&] (double start, int n, double tps, float* x, float* y, int k) {
            std::this_thread::sleep_for (std::chrono::microseconds (20));
            rig.block (cb, start, n, tps, x, y, k < stopAt);
            look (k, x, n, rig.ahead.rendererOf (0).soundingKeys (0));
        });
    }
    return res;
}
} // namespace ui190vm

// #399 follow-up (Jan12139): "I moved the preset to the next one (right arrow) and it kept going with the next preset"
// through Pause. Every native with a LYNX bank (Morphine in Mono and with voices too): a chord held over the looping
// pattern, the preset changed mid-note (at the wrap and mid-bar), then Stop: after Stop nothing sounds and no key is lit,
// on the real-time path and with render-ahead.
TEST (ui190vm_preset_change_while_notes_sound_then_stop)
{
    using namespace lynx;
    int kinds = 0;
    for (const auto kind : banks::kindsWithBanks())
    {
        if (banks::bankOf (kind).size() < 2)
            continue;
        ++kinds;
        for (const auto ahead : { false, true })
            for (const auto changeAt : { 700, 1377 }) // mid-bar; at the pattern's wrap (block 1378)
            {
                auto a = ui190vm::song (kind, 0, { 60, 64, 67 });
                auto b = ui190vm::song (kind, 1, { 60, 64, 67 });
                if (! a || ! b)
                    continue;
                const int blocks = 4600, stopAt = 2600;
                const auto res = ui190vm::run (*a, *b, ahead, changeAt, stopAt, blocks);
                // what the new preset leaves after Stop on its own (a bell's release, a reverb's tail): the same song with the
                // new preset from the start. The change must leave no more than that (and nothing that keeps sounding)
                const auto base = ui190vm::run (*b, *b, ahead, changeAt, stopAt, blocks);
                // (render-ahead's hand-over moves with the machine's load: a tail a little longer or shorter than the
                // baseline's; a stuck voice stays near the playing level, many orders of magnitude above either bound)
                const auto silent = res.afterStop <= std::max (res.playing, 1.0e-6) * 1.0e-5 // (-50 dB 1.5 s after Stop)
                                    || res.afterStop <= base.afterStop * 3.0 + 1.0e-9;
                if (! silent || res.litAfterStop != 0)
                    std::printf ("  %s, ahead %d, change at %d: playing %.3g, after Stop %.3g (the new preset alone %.3g), lit %d\n",
                                 banks::bankOf (kind)[0].name.c_str(), (int) ahead, changeAt, res.playing, res.afterStop, base.afterStop, res.litAfterStop);
                CHECK (silent);
                CHECK (res.litAfterStop == 0);
            }
    }
    CHECK (kinds >= 3);
    // Morphine Mono and with 32 voices (round 190vd's channels): the next bank preset over each
    for (const auto mono : { true, false })
        for (const auto ahead : { false, true })
        {
            auto a = morphine399::song (mono, { 60, 64, 67 });
            auto b = a;
            if (auto next = banks::withPreset (a.channels[0], 1))
                b.channels[0] = *next;
            const auto res = ui190vm::run (a, b, ahead, 1377, 2600, 4600);
            const auto base = ui190vm::run (b, b, ahead, 1377, 2600, 4600);
            CHECK (res.afterStop <= res.playing * 1.0e-5 || res.afterStop <= base.afterStop * 3.0 + 1.0e-9);
            CHECK (res.litAfterStop == 0);
        }
}

// #412: Live's Ctrl+D (Duplicate) in the Clip-launch layout; FL's Ctrl+D (Deselect) and Ctrl+B elsewhere
TEST (ui190vm_live_ctrl_d_duplicates)
{
    const KeyNamesAs190zp windowsKeyNames; // (integration 190zw: round 190zp-B's captions come from keytext, "⌘D" on macOS; Windows names here)
    using namespace lynx;
    using keys::Chord;
    CHECK (livekeys::commandFor (Chord { 'D', keys::ctrl }, layoutstyle::Style::clipLaunch) == livekeys::Command::duplicate);
    CHECK (livekeys::commandFor (Chord { 'd', keys::ctrl }, layoutstyle::Style::clipLaunch) == livekeys::Command::duplicate);
    CHECK (livekeys::commandFor (Chord { 'D', keys::ctrl }, layoutstyle::Style::pattern) == livekeys::Command::none);
    CHECK (livekeys::commandFor (Chord { 'D', keys::ctrl }, layoutstyle::Style::simple) == livekeys::Command::none);
    CHECK (livekeys::commandFor (Chord { 'D', keys::ctrl | keys::shift }, layoutstyle::Style::clipLaunch) == livekeys::Command::none);
    CHECK (std::string (livekeys::menuKey (livekeys::Command::duplicate, layoutstyle::Style::clipLaunch)) == "\tCtrl+D");
}

// #409: the extra's plain press on the selection; FL's table otherwise
TEST (ui190vm_ruler_selection_drag)
{
    using namespace lynx;
    using ruler::SelectionPart;
    CHECK (ruler::selectionPartAt (100.0, 100.0, 300.0) == SelectionPart::startEdge);
    CHECK (ruler::selectionPartAt (104.0, 100.0, 300.0) == SelectionPart::startEdge);
    CHECK (ruler::selectionPartAt (96.0, 100.0, 300.0) == SelectionPart::startEdge);
    CHECK (ruler::selectionPartAt (200.0, 100.0, 300.0) == SelectionPart::inside);
    CHECK (ruler::selectionPartAt (298.0, 100.0, 300.0) == SelectionPart::endEdge);
    CHECK (ruler::selectionPartAt (320.0, 100.0, 300.0) == SelectionPart::none);
    CHECK (ruler::selectionPartAt (50.0, 100.0, 300.0) == SelectionPart::none);
    CHECK (ruler::selectionPartAt (105.0, 100.0, 112.0) == SelectionPart::inside); // (narrow: the reach shrinks)
    ruler::Press p;
    p.hasSelection = true;
    p.insideSelection = true;
    p.part = (int) SelectionPart::inside;
    CHECK (ruler::press (p) == ruler::Action::seek); // FL: plain press = song position
    p.selectionDrag = true;
    CHECK (ruler::press (p) == ruler::Action::moveSelection);
    p.part = (int) SelectionPart::endEdge;
    CHECK (ruler::press (p) == ruler::Action::adjust);
    p.part = (int) SelectionPart::none;
    p.insideSelection = false;
    CHECK (ruler::press (p) == ruler::Action::seek);
    p.part = (int) SelectionPart::inside;
    p.mods.shift = true; // (FL's own Shift+drag: unchanged)
    CHECK (ruler::press (p) == ruler::Action::moveSelection);
    p.mods.shift = false;
    p.mods.right = true; // (FL's right-drag: the nearer edge)
    CHECK (ruler::press (p) == ruler::Action::adjust);
    p.mods.right = false;
    p.clicks = 2; // (FL's double-click drag: a new selection)
    CHECK (ruler::press (p) == ruler::Action::select);
    CHECK (! ruler::timeSelectionDrag());                                  // off by default (FL's plain press)
    CHECK (! ruler::selectionDragsIn (true) && ruler::selectionDragsIn (false)); // always on outside the Pattern layout
}
