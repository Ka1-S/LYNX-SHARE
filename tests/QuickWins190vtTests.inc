// Round 190vt (0.1.34 beta, round 190vp's REA quick wins): the core of the FL-, Live- and FL Studio Mobile-exact small
// gaps. The app check (--round190vttest, --selftest "round190vt") runs them through the real windows.

#include "core/ExportOptions.h"
#include "core/FlClipMenu.h"
#include "core/LiveKeys.h"
#include "core/MixerOps.h"
#include "core/NoteNames.h"
#include "core/ToolsGuide.h"

TEST (quickwins190vt_chop_into_regions_and_trim)
{
    using namespace lynx;
    // QW-F7: cut at every region's start and end inside the clip (ticks of the played part), each once
    Clip c;
    c.kind = ClipKind::audio;
    c.start = 10 * ppq;
    c.length = 16 * ppq;
    const std::vector<flclipmenu::ClipWindow> windows { { 2 * ppq, 4 * ppq }, { 6 * ppq, 2 * ppq }, { 8 * ppq, 4 * ppq }, { 20 * ppq, 4 * ppq } };
    const auto cuts = flclipmenu::regionCuts (windows, c);
    CHECK ((cuts == std::vector<std::int64_t> { 12 * ppq, 16 * ppq, 18 * ppq, 22 * ppq }));
    std::vector<Clip> clips { c };
    const auto pieces = flclipmenu::cutClipAt (clips, 0, cuts);
    CHECK (pieces.size() == 5 && clips.size() == 5);
    CHECK (clips[0].start == 10 * ppq && clips[0].end() == 12 * ppq);
    CHECK (clips[1].start == 12 * ppq && clips[1].offset == 2 * ppq && clips[1].end() == 16 * ppq);
    CHECK (clips[4].start == 22 * ppq && clips[4].end() == 26 * ppq && clips[4].offset == 12 * ppq);
    // a clip that starts later in its file: the regions move with its offset
    Clip later = c;
    later.offset = 6 * ppq;
    CHECK ((flclipmenu::regionCuts (windows, later) == std::vector<std::int64_t> { 12 * ppq, 16 * ppq, 24 * ppq }));
    CHECK (flclipmenu::regionCuts ({}, c).empty());

    // QW-F8: Trim outside selection keeps the part inside the time selection
    Clip t = c;
    CHECK (flclipmenu::trimToRange (t, 12 * ppq, 20 * ppq));
    CHECK (t.start == 12 * ppq && t.length == 8 * ppq && t.offset == 2 * ppq);
    Clip inside = c;
    CHECK (! flclipmenu::trimToRange (inside, 0, 40 * ppq) && inside.start == c.start && inside.length == c.length); // (nothing outside)
    Clip away = c;
    CHECK (! flclipmenu::trimToRange (away, 40 * ppq, 50 * ppq) && away.length == c.length); // (nothing inside: left as it is)
    Clip head = c;
    CHECK (flclipmenu::trimToRange (head, 0, 14 * ppq) && head.start == 10 * ppq && head.length == 4 * ppq && head.offset == 0);
}

TEST (quickwins190vt_key_labels)
{
    using namespace lynx::notenames;
    const auto modeBefore = keyLabels.load();
    const auto whiteBefore = whiteKeysOnly.load();
    // FL's default: Root notes (the Cs, or the chosen scale's roots), White notes only ticked (greyed)
    CHECK (keyLabelMode() == KeyLabels::root && whiteKeysOnly.load());
    keyLabels.store ((int) KeyLabels::root);
    whiteKeysOnly.store (false);
    CHECK (labelsKey (60, true, false, false) && ! labelsKey (62, false, false, false));
    whiteKeysOnly.store (true); // (greyed in Root notes in FL: no effect)
    CHECK (labelsKey (60, true, false, false));
    whiteKeysOnly.store (false);
    keyLabels.store ((int) KeyLabels::none);
    CHECK (! labelsKey (60, true, true, true));
    keyLabels.store ((int) KeyLabels::all);
    CHECK (labelsKey (61, false, false, false) && labelsKey (62, false, false, false) && everyKeyNamed());
    whiteKeysOnly.store (true);
    CHECK (! labelsKey (61, false, false, false) && labelsKey (62, false, false, false));
    keyLabels.store ((int) KeyLabels::highlighted);
    CHECK (labelsKey (64, false, true, true) && ! labelsKey (65, false, false, true) && ! labelsKey (66, false, true, true)); // (66: black, white only)
    CHECK (labelsKey (60, true, false, false) && ! labelsKey (64, false, false, false)); // (no scale highlighting: the roots)
    setEveryKeyNamed (true); // (LYNX's "Note names on every key": All notes, White notes only off)
    CHECK (keyLabelMode() == KeyLabels::all && ! whiteKeysOnly.load() && everyKeyNamed());
    setEveryKeyNamed (false);
    CHECK (keyLabelMode() == KeyLabels::root && ! everyKeyNamed());
    keyLabels.store (9); // (a bad saved value reads as Root notes)
    CHECK (keyLabelMode() == KeyLabels::root);
    keyLabels.store (modeBefore);
    whiteKeysOnly.store (whiteBefore);
}

TEST (quickwins190vt_keys_and_guide)
{
    using namespace lynx;
    // QW-F4: FL's Ctrl+Shift+P
    const auto* open = keys::findAction ("pattern.openInBrowser");
    CHECK (open != nullptr && ! open->defaults.empty() && open->defaults.front().key == 'P' && open->defaults.front().mods == (keys::ctrl | keys::shift));
    // QW-L2: Live's H in the Clip-launch layout only
    CHECK (livekeys::commandFor ({ 'H', keys::none }, layoutstyle::Style::clipLaunch) == livekeys::Command::optimizeHeight);
    CHECK (livekeys::commandFor ({ 'h', keys::none }, layoutstyle::Style::clipLaunch) == livekeys::Command::optimizeHeight);
    CHECK (livekeys::commandFor ({ 'H', keys::none }, layoutstyle::Style::pattern) == livekeys::Command::none);
    CHECK (livekeys::commandFor ({ 'H', keys::none }, layoutstyle::Style::simple) == livekeys::Command::none);
    CHECK (std::string (livekeys::menuKey (livekeys::Command::optimizeHeight, layoutstyle::Style::clipLaunch)) == "\tH");
    // QW-S3: a Tools guide row for each part of the Simple dock and top bar, Simple only
    for (const auto* id : { "simple.keyboard", "simple.editor", "simple.effects", "simple.pads", "simple.drumMachine", "simple.controls", "simple.tuner",
                            "simple.lyrics", "simple.automation", "simple.sections", "simple.starters" })
    {
        const auto* i = toolsguide::findItem (id);
        CHECK (i != nullptr && i->layouts == toolsguide::simple && *i->when != 0 && toolsguide::parseTarget (i->target).size() == 2);
    }
}

TEST (quickwins190vt_current_stem_and_riff_order)
{
    using namespace lynx;
    // QW-F10: FL's "Current" box (saved; off by default)
    exportopts::Options o;
    CHECK (! o.stemsIncludeCurrent);
    o.stems = exportopts::Stems::mixerTracks;
    o.stemsIncludeCurrent = true;
    CHECK (exportopts::fromText (exportopts::toText (o)).stemsIncludeCurrent);
    CHECK (! exportopts::fromText ("stems=1\n").stemsIncludeCurrent);
    auto song = Song::makeDefault();
    CHECK (! exportopts::includesCurrentStem (song, o)); // (no Current track)
    const auto c = mixerops::addCurrentTrack (song);
    CHECK (c > 0);
    song.mixer[(std::size_t) c].effects.push_back (makeEffectSlot (EffectKind::delay));
    song.mixer[2].effects.clear();
    song.mixer[2].effects.push_back (makeEffectSlot (EffectKind::eq));
    CHECK (exportopts::includesCurrentStem (song, o));
    auto channels = o;
    channels.stems = exportopts::Stems::channels;
    CHECK (! exportopts::includesCurrentStem (song, channels));
    const auto stem = exportopts::currentStemSong (song, 2); // the source's own effects, then the Current track's
    CHECK (stem.mixer[2].effects.size() == 2 && stem.mixer[2].effects[0].kind == EffectKind::eq && stem.mixer[2].effects[1].kind == EffectKind::delay);
    const auto master = exportopts::currentStemSong (song, c); // (the Current track itself selected: the Master is its source)
    CHECK (! master.mixer[0].effects.empty() && master.mixer[0].effects.back().kind == EffectKind::delay && master.mixer[(std::size_t) c].effects.empty());

    // QW-F14: FL's step order, Mirror (step 4) before Levels (step 5): previewing up to step 4 mirrors and leaves the levels
    Pattern p;
    for (int k = 0; k < 4; ++k)
    {
        Note n;
        n.channel = 0;
        n.key = 60 + k * 2;
        n.start = k * ppq;
        n.length = ppq;
        n.velocity = 0.5f;
        p.notes.push_back (n);
    }
    prtools::RiffOptions r;
    r.onExistingNotes = true;
    for (auto& e : r.enabled)
        e = false;
    r.enabled[3] = r.enabled[4] = true;
    r.flipTime = false;
    r.flipPitch = true;
    r.levels.velocity = 0.5f;
    r.stepsUpTo = 3;
    auto q = p;
    std::vector<int> all { 0, 1, 2, 3 };
    prtools::riffMachine (q, all, r, Meter (4, 4));
    bool levelsKept = true, flipped = false;
    for (const auto& n : q.notes)
    {
        levelsKept = levelsKept && std::abs (n.velocity - 0.5f) < 1.0e-6f;
        flipped = flipped || (n.start == 0 && n.key != 60); // (the first note no longer the lowest: mirrored)
    }
    CHECK (levelsKept && flipped);
}

TEST (quickwins190vt_als_device_names)
{
    using namespace lynx;
    using als190cf::v;
    using als190bq::flag;
    using als190bq::par;
    // QW-L1: Live's Rename Device is the device's UserName; LYNX keeps it as the slot's own name
    const auto eq = "<Eq8 Id=\"2\">" + als190cf::on() + v ("UserName", "Bright") + v ("Mode", "0") + par ("GlobalGain", 0.0) + par ("Scale", 1.0) + "<Bands.0><ParameterA>" +
                    flag ("IsOn", true) + par ("Mode", 3) + par ("Freq", 1000.0) + par ("Gain", 3.0) + par ("Q", 1.0) + "</ParameterA></Bands.0></Eq8>";
    xml::Document doc;
    CHECK (doc.parse (als190cf::set ({}, eq, {}, {})));
    FlpImportReport report;
    const auto song = importAlsXml (doc, als175a::options (&report));
    CHECK (song.has_value() && song->mixer.size() >= 3 && ! song->mixer[2].effects.empty() && song->mixer[2].effects[0].title == "Bright");
    // and back: a renamed rack slot is written with that name
    auto s = Song::makeDefault();
    ChannelDef ch;
    ch.name = "Bass";
    ch.instrument = InstrumentKind::synth;
    ch.mixerTrack = 1;
    s.channels = { ch };
    auto slot = rack::makeRackSlot (RackDoc::Kind::audioEffect);
    slot.title = "Glue Bus";
    s.mixer[1].effects = { slot };
    const auto out = exportAls (s);
    CHECK (out.xml.find ("<UserName Value=\"Glue Bus\" />") != std::string::npos);
}
