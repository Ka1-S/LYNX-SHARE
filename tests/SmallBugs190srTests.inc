// Round 190sr (0.1.33 small bugs): issue #349 (a cut audio clip's fades and what the cut sounds like) and QUEUE item 42 (the
// AppImage's "was updated to" note and its old copy). The Playlist / Settings / Manage shortcuts parts are checked in the
// app: --smallbugs190srtest (src/SmallBugs190srCheck.inc).
#include "core/ClipOps.h"
#include "core/UpdateCheck.h"
#include "core/KnobWheel.h"
#include "core/EditorGestures.h"

namespace smallbugs190sr
{
// a 220.05 Hz sine at 0.5 (10 s at 48 kHz: at 5 s, the cut below, it is at its peak), played by one audio clip channel (FL's audio clip template: declick mode 1) from
// tick 0 for 16 beats at 120 BPM (8 s), faded in and out over a beat
inline lynx::Song sineSong()
{
    using namespace lynx;
    Song s;
    s.bpm = 120.0;
    s.mode = PlayMode::song;
    s.mixer = Song::defaultMixer (1);
    s.autoCrossfades = true;
    ChannelDef c;
    c.instrument = InstrumentKind::audioClip;
    c.samplePath = "sine.wav";
    c.volume = 1.0f;
    c.mixerTrack = 1;
    c.sampler.declickMode = audioClipDeclickMode;
    s.channels.push_back (c);
    s.patterns.emplace_back();
    Clip clip;
    clip.kind = ClipKind::audio;
    clip.channel = 0;
    clip.length = (std::int64_t) 16 * ppq;
    clip.fadeIn = ppq;
    clip.fadeOut = ppq;
    clipops::setManualFade (clip, 0, true);
    clipops::setManualFade (clip, 1, true);
    clip.fadeIn = clip.fadeOut = ppq;
    s.playlist = { clip };
    return s;
}

// the left output, `frames` samples from tick 0
inline std::vector<float> render (const lynx::Song& s, int frames)
{
    auto provider = [] (const std::string&) {
        auto d = std::make_shared<lynx::SampleData>();
        d->left.resize (48000 * 10);
        for (std::size_t i = 0; i < d->left.size(); ++i)
            d->left[i] = 0.5f * (float) std::sin (2.0 * 3.14159265358979323846 * 220.05 * (double) i / 48000.0);
        d->sampleRate = 48000.0;
        return std::shared_ptr<const lynx::SampleData> (d);
    };
    auto state = lynx::RackState::build (s, nullptr, 48000.0, provider);
    lynx::RackRenderer r;
    r.prepare (48000.0, 512);
    std::vector<float> all, l (512), rr (512);
    const auto tps = lynx::ticksPerSample (s.bpm, 48000.0);
    for (int done = 0; done < frames; done += 512)
    {
        r.process (state.get(), true, done * tps, 512, l.data(), rr.data());
        all.insert (all.end(), l.begin(), l.end());
    }
    all.resize ((std::size_t) frames);
    return all;
}

// the largest |sample| in [from, to)
inline float peak (const std::vector<float>& x, int from, int to)
{
    float p = 0.0f;
    for (int i = std::max (0, from); i < std::min ((int) x.size(), to); ++i)
        p = std::max (p, std::abs (x[(std::size_t) i]));
    return p;
}

// the largest difference between two renders in [from, to)
inline float maxDiff (const std::vector<float>& a, const std::vector<float>& b, int from, int to)
{
    float d = 0.0f;
    for (int i = std::max (0, from); i < std::min ({ (int) a.size(), (int) b.size(), to }); ++i)
        d = std::max (d, std::abs (a[(std::size_t) i] - b[(std::size_t) i]));
    return d;
}

// the largest step from one sample to the next in [from, to) (the sine steps at most 0.0144 at 48 kHz)
inline float maxStep (const std::vector<float>& x, int from, int to)
{
    float d = 0.0f;
    for (int i = std::max (1, from); i < std::min ((int) x.size(), to); ++i)
        d = std::max (d, std::abs (x[(std::size_t) i] - x[(std::size_t) i - 1]));
    return d;
}
} // namespace smallbugs190sr

TEST (issue349_190sr_a_cut_keeps_the_fade_in_left_and_the_fade_out_right)
{
    using namespace lynx;
    auto s = smallbugs190sr::sineSong();
    auto& left = s.playlist[0];
    left.fadeInTension = 0.3f;
    left.fadeOutTension = -0.4f;
    left.linearFades = 3;
    const auto right = splitClip (left, (std::int64_t) 10 * ppq);
    CHECK (left.length == 10 * ppq && right.start == 10 * ppq && right.offset == 10 * ppq && right.length == 6 * ppq);
    // 0.1.32: both pieces kept both fades (the left piece's fade-out of a beat started 9 beats in; the right one faded in at
    // the cut)
    CHECK (left.fadeIn == ppq && left.fadeInTension == 0.3f && (left.linearFades & 1) != 0 && clipops::manualFade (left, 0));
    CHECK (left.fadeOut == 0 && left.fadeOutTension == 0.0f && (left.linearFades & 2) == 0 && ! clipops::manualFade (left, 1));
    CHECK (clipops::declickChoice (left, 0) == clipops::declickAutomatic && clipops::declickChoice (left, 1) == clipops::declickJoined);
    CHECK (right.fadeOut == ppq && right.fadeOutTension == -0.4f && (right.linearFades & 2) != 0 && clipops::manualFade (right, 1));
    CHECK (right.fadeIn == 0 && right.fadeInTension == 0.0f && (right.linearFades & 1) == 0 && ! clipops::manualFade (right, 0));
    // a fade longer than its piece is cut to it
    auto big = smallbugs190sr::sineSong().playlist[0];
    big.fadeIn = 12 * ppq;
    big.fadeOut = 3 * ppq;
    const auto tail = splitClip (big, 4 * ppq);
    CHECK (big.fadeIn == 4 * ppq && big.fadeOut == 0 && tail.fadeIn == 0 && tail.fadeOut == 3 * ppq);
    // pattern and automation clips have no fades: unchanged
    Clip pattern;
    pattern.kind = ClipKind::pattern;
    pattern.length = 8 * ppq;
    const auto rest = splitClip (pattern, 3 * ppq);
    CHECK (pattern.length == 3 * ppq && rest.start == 3 * ppq && rest.length == 5 * ppq && rest.offset == 3 * ppq);
}

TEST (appimage_190sr_the_note_after_an_appimage_update)
{
    using namespace lynx::update;
    AppImageNote note;
    note.version = "0.1.34-alpha";
    note.from = "0.1.33";
    note.rollback = false;
    note.oldCopy = "/home/u/My Apps/LYNX-0.1.33-alpha-x86_64.AppImage";
    const auto text = formatAppImageNote (note);
    const auto back = parseAppImageNote (text);
    CHECK (back.version == note.version && back.from == note.from && back.oldCopy == note.oldCopy && ! back.rollback);
    CHECK (parseAppImageNote ("version=0.1.30\r\nrollback=1\r\nold=/x/y.AppImage\r\n").oldCopy == "/x/y.AppImage");
    CHECK (parseAppImageNote ("version=0.1.30\nrollback=1\n").rollback);
    // the version it names shows the bar ("0.1.34" is CMake's name of "0.1.34-alpha"); the version it replaced keeps the note
    // (the old copy was started again: the new one may still start later); any other version drops it
    CHECK (appImageNoteUse (note, parseVersion ("0.1.34")) == AppImageNoteUse::show);
    CHECK (appImageNoteUse (note, parseVersion ("0.1.34-alpha")) == AppImageNoteUse::show);
    CHECK (appImageNoteUse (note, parseVersion ("0.1.33")) == AppImageNoteUse::keep);
    CHECK (appImageNoteUse (note, parseVersion ("0.1.35")) == AppImageNoteUse::drop);
    CHECK (appImageNoteUse (note, parseVersion ("0.1.32")) == AppImageNoteUse::drop);
    CHECK (appImageNoteUse (AppImageNote {}, parseVersion ("0.1.34")) == AppImageNoteUse::drop);
    // going back: the older version named, the newer one it left
    AppImageNote back2;
    back2.version = "0.1.32-alpha";
    back2.from = "0.1.33";
    back2.rollback = true;
    CHECK (appImageNoteUse (back2, parseVersion ("0.1.32")) == AppImageNoteUse::show);
    CHECK (parseAppImageNote (formatAppImageNote (back2)).rollback);
    // the old copy: "<file>.old" when the new AppImage took its place (issue #576), else the old AppImage itself
    CHECK (appImageOldCopy (true, "/a/LYNX.AppImage", "/a/LYNX.AppImage") == "/a/LYNX.AppImage.old");
    CHECK (appImageOldCopy (false, "/a/LYNX-0.1.33-alpha-x86_64.AppImage", "/a/LYNX-0.1.34-alpha-x86_64.AppImage") == "/a/LYNX-0.1.33-alpha-x86_64.AppImage");
    CHECK (appImageOldCopy (false, "/a/x.AppImage", "/a/x.AppImage").empty());
    CHECK (appImageOldCopy (true, "", "").empty() && appImageOldCopy (false, "", "/d/x.AppImage").empty());
}

TEST (issue349_190sr_what_a_cut_sounds_like)
{
    using namespace lynx;
    using namespace smallbugs190sr;
    const auto whole = sineSong();
    const auto frames = 48000 * 8;
    const auto before = render (whole, frames);
    const auto cutAt = (std::int64_t) 10 * ppq; // 5 s, the sine at its peak
    const int cutFrame = 48000 * 5;
    auto s = whole;
    s.playlist.push_back (splitClip (s.playlist[0], cutAt));
    // FL 2026's Slice tool marks both sides of the cut "Automatic, joined seamlessly"
    CHECK (clipops::declickChoice (s.playlist[0], 1) == clipops::declickJoined && clipops::declickChoice (s.playlist[1], 0) == clipops::declickJoined);
    clipops::updateCrossfades (s); // ("Automatic crossfades" on, as in the report: the pieces touch, no crossfade; the marks stay)
    CHECK (s.playlist[0].crossfadeOut == 0 && s.playlist[1].crossfadeIn == 0);
    CHECK (clipops::declickChoice (s.playlist[0], 1) == clipops::declickJoined && clipops::declickChoice (s.playlist[1], 0) == clipops::declickJoined);
    const auto after = render (s, frames);
    // the cut plays as the uncut clip, as FL 2026 renders its own cut (its render equals the uncut one within 3e-5). 0.1.32:
    // the left piece kept the fade-out (a fade over its last beat, or all of it with a longer fade-out) and the right one
    // faded in; with the fades moved but the right piece's 4 ms attack still played, a step of 0.5 at the cut
    CHECK (maxDiff (before, after, 0, frames) < 1.0e-4f);
    CHECK (maxStep (after, cutFrame - 480, cutFrame + 480) < 0.03f);
    // the right piece moved a beat later: no longer joined, so its start is an ordinary clip start again (the attack)
    auto moved = s;
    moved.playlist[1].start += ppq;
    clipops::updateCrossfades (moved);
    CHECK (clipops::declickChoice (moved.playlist[1], 0) == clipops::declickAutomatic && clipops::declickChoice (moved.playlist[0], 1) == clipops::declickAutomatic);
    const auto apart = render (moved, frames);
    CHECK (std::abs (apart[(std::size_t) cutFrame + 48000 / 2]) < 0.05f); // (the attack takes the first value away)
    // moved back: the mark is not set again by itself (only a cut marks a join); FL resets it the same way
    moved.playlist[1].start -= ppq;
    clipops::updateCrossfades (moved);
    CHECK (clipops::declickChoice (moved.playlist[1], 0) == clipops::declickAutomatic);
    // a different channel, pitch or a gap in the audio is no join
    auto other = s;
    other.playlist[1].offset += ppq;
    clipops::updateCrossfades (other);
    CHECK (clipops::declickChoice (other.playlist[1], 0) == clipops::declickAutomatic);
}

TEST (knobwheel_190sr_issue302_modes)
{
    using namespace lynx::knobwheel;
    CHECK (turns (always, false) && turns (always, true));       // FL Studio
    CHECK (! turns (withCtrl, false) && turns (withCtrl, true));
    CHECK (! turns (never, false) && ! turns (never, true));
    CHECK (ctrlIsFine (always) && ! ctrlIsFine (withCtrl) && ctrlIsFine (never));
    CHECK (clamp (-3) == always && clamp (7) == never && clamp (1) == withCtrl);
    CHECK (mode() == always); // (the default)
}

TEST (selecttool_190sr_issue273_resizes_only_with_the_extra)
{
    using namespace lynx;
    using namespace lynx::gesture;
    const Mods none {};
    CHECK (! selectToolResizes()); // off by default: FL's Select tool only selects
    CHECK (leftAction (EditTool::lasso, Target::rightEdge, none, true) == Action::boxSelect);
    selectToolResizes() = true;
    CHECK (leftAction (EditTool::lasso, Target::rightEdge, none, true) == Action::resizeRight);
    CHECK (leftAction (EditTool::lasso, Target::leftEdge, none, false) == Action::resizeLeft);
    CHECK (leftAction (EditTool::lasso, Target::item, none, true) == Action::boxSelect); // (the body still selects)
    CHECK (leftAction (EditTool::lasso, Target::rightEdge, Mods { true, false, false }, true) == Action::boxSelect); // (Shift adds to the selection)
    CHECK (! selectResizesAt (EditTool::pencil, true, true, false, false)); // (the Pencil resizes by itself)
    selectToolResizes() = false;
}
