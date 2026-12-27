// Round 193a, issue #586 (METAL-GTX): an SFZ whose sw_lokey / sw_hikey span the playable keys, a last key switch for every
// range the file declares, and fil_veltrack. Every sound here is a sine of its own pitch, so a note says which region played it.

namespace sfz193a
{
struct Kit
{
    std::string dir;
    explicit Kit (const char* name) : dir (sft::tempDir ((std::string ("sfz193a-") + name).c_str()))
    {
        sfzt::writeSine (dir + "/a.wav", 220.0, 1.0);
        sfzt::writeSine (dir + "/b.wav", 660.0, 1.0);
        sfzt::writeSine (dir + "/c.wav", 1540.0, 1.0);
    }
    ~Kit()
    {
        std::error_code ec;
        std::filesystem::remove_all (dir, ec);
    }
    std::string file (const std::string& name, const std::string& text) const { return sfzt::writeText (dir + "/" + name + ".sfz", text); }
};

// which region a short note of `key` played: 'a', 'b', 'c', '-' silence, '?' something else (two at once)
char heard (sft::Rig& rig, int key)
{
    const auto l = sfzt::play (rig, key, 0.3, 0.25);
    rig.run (0.1);
    if (sft::peak (l) < 1e-4f)
        return '-';
    const auto f = sft::frequency (l, rig.rate);
    return std::abs (f - 220.0) < 6.0 ? 'a' : std::abs (f - 660.0) < 12.0 ? 'b' : std::abs (f - 1540.0) < 25.0 ? 'c' : '?';
}
void press (sft::Rig& rig, int key) { sfzt::play (rig, key, 0.05, 0.02); }
} // namespace sfz193a

TEST (issue586_a_wide_key_switch_range_leaves_the_playable_keys_alone)
{
    using namespace sfz193a;
    const Kit kit ("wide");
    // as METAL-GTX has it: the range covers 4..108, switches at both ends, the notes in between; default f0 (17)
    const auto path = kit.file ("wide", R"(<global> sw_lokey=e-1 sw_hikey=c8 sw_default=f0
<region> sample=a.wav key=60 sw_last=f0
<region> sample=b.wav key=60 sw_last=e-1
<region> sample=c.wav key=60 sw_last=g6
<region> sample=a.wav key=62 pitch_keycenter=62
)");
    sft::Rig rig (path);
    CHECK (heard (rig, 60) == 'a'); // silent before: the note itself had become "the last switch"
    CHECK (heard (rig, 60) == 'a');
    press (rig, 4);
    CHECK (heard (rig, 60) == 'b');
    CHECK (heard (rig, 62) == 'a'); // a region without sw_last plays under every switch, and its key is none
    CHECK (heard (rig, 60) == 'b');
    press (rig, 91);
    CHECK (heard (rig, 60) == 'c');
    press (rig, 50); // inside the range, no region's sw_last: nothing changes
    CHECK (heard (rig, 60) == 'c');
    press (rig, 17);
    CHECK (heard (rig, 60) == 'a');

    // the instrument's transpose moves the switches with the notes
    sft::Rig up (path);
    up.set (lynx::sf::pTranspose, 12.0f);
    CHECK (heard (up, 48) == 'a');
    press (up, 79); // sounds as 91
    CHECK (heard (up, 48) == 'c');
}

TEST (issue586_key_switches_without_a_range_and_with_half_of_one)
{
    using namespace sfz193a;
    const Kit kit ("norange");
    const std::string regions = "<region> sample=a.wav key=60 sw_last=24\n<region> sample=b.wav key=60 sw_last=25\n";
    for (const std::string head : { "<global> sw_default=24\n", "<global> sw_default=24 sw_lokey=20\n", "<global> sw_default=24 sw_hikey=30\n" })
    {
        sft::Rig rig (kit.file ("n" + std::to_string (head.size()), head + regions));
        CHECK (heard (rig, 60) == 'a');
        press (rig, 25);
        CHECK (heard (rig, 60) == 'b');
        press (rig, 24);
        CHECK (heard (rig, 60) == 'a');
    }
    // no sw_default: nothing until a switch is pressed, as the format has it
    sft::Rig none (kit.file ("nodefault", "<global> sw_lokey=24 sw_hikey=25\n" + regions));
    CHECK (heard (none, 60) == '-');
    press (none, 25);
    CHECK (heard (none, 60) == 'b');
    // a switch whose own region has no sample (a "mute") still switches
    sft::Rig mute (kit.file ("mute", "<global> sw_default=24 sw_lokey=24 sw_hikey=26\n" + regions + "<region> sample=*silence key=60 sw_last=26\n"));
    CHECK (heard (mute, 60) == 'a');
    press (mute, 26);
    CHECK (heard (mute, 60) == '-');
    // the range in the first group only: the group that names none has the whole keyboard, which holds the same switches
    sft::Rig first (kit.file ("first", "<group> sw_lokey=24 sw_hikey=25 sw_default=24\n<region> sample=a.wav key=60 sw_last=24\n"
                                       "<group>\n<region> sample=b.wav key=60 sw_last=25\n"));
    CHECK (heard (first, 60) == 'a');
    press (first, 25);
    CHECK (heard (first, 60) == 'b');
    press (first, 24);
    CHECK (heard (first, 60) == 'a');
}

TEST (issue586_every_key_switch_range_has_its_own_last_switch)
{
    using namespace sfz193a;
    const Kit kit ("ranges");
    // as the format reads sw_last: the last key pressed within the region's own sw_lokey..sw_hikey that is some region's
    // sw_last. Each range the file declares keeps its own; it starts as the first sw_default of its regions
    sft::Rig rig (kit.file ("two", R"(<group> sw_lokey=24 sw_hikey=25 sw_default=24
<region> sample=a.wav key=60 sw_last=24
<region> sample=b.wav key=60 sw_last=25
<group> sw_lokey=36 sw_hikey=37 sw_default=37
<region> sample=b.wav key=62 sw_last=36
<region> sample=c.wav key=62 sw_last=37
)"));
    CHECK (heard (rig, 60) == 'a' && heard (rig, 62) == 'c');
    press (rig, 25);
    CHECK (heard (rig, 60) == 'b' && heard (rig, 62) == 'c');
    press (rig, 36);
    CHECK (heard (rig, 60) == 'b' && heard (rig, 62) == 'b');
    press (rig, 24);
    CHECK (heard (rig, 60) == 'a' && heard (rig, 62) == 'b');

    // two ranges that overlap: 25 lies in both; b alone, never both
    sft::Rig one (kit.file ("one", R"(<group> sw_lokey=24 sw_hikey=26 sw_default=24
<region> sample=a.wav key=60 sw_last=24
<group> sw_lokey=24 sw_hikey=25
<region> sample=b.wav key=60 sw_last=25
)"));
    CHECK (heard (one, 60) == 'a');
    press (one, 25);
    CHECK (heard (one, 60) == 'b');
    press (one, 24);
    CHECK (heard (one, 60) == 'a');

    // 24, 25 and 30 lie in both ranges, 38 only in the second; 33 is nobody's switch
    sft::Rig two (kit.file ("overlap", R"(<group> sw_lokey=24 sw_hikey=35 sw_default=24
<region> sample=a.wav key=62 sw_last=24
<region> sample=b.wav key=62 sw_last=25
<group> sw_lokey=20 sw_hikey=40 sw_default=38
<region> sample=c.wav key=64 sw_last=30
<region> sample=a.wav key=64 sw_last=38
)"));
    CHECK (heard (two, 62) == 'a' && heard (two, 64) == 'a');
    press (two, 30);
    CHECK (heard (two, 62) == '-' && heard (two, 64) == 'c');
    press (two, 25);
    CHECK (heard (two, 62) == 'b' && heard (two, 64) == '-');
    press (two, 38);
    CHECK (heard (two, 62) == 'b' && heard (two, 64) == 'a');
    press (two, 33);
    CHECK (heard (two, 62) == 'b' && heard (two, 64) == 'a');
}

TEST (issue586_no_range_is_the_whole_keyboard)
{
    using namespace sfz193a;
    const Kit kit ("whole");
    // a group without a range has 0..127, whose switches are every sw_last of the file; it starts as the file's first
    // sw_default when its regions name none and that key lies in it
    sft::Rig rig (kit.file ("whole", R"(<group> sw_lokey=24 sw_hikey=35 sw_default=24
<region> sample=a.wav key=62 sw_last=24
<region> sample=b.wav key=62 sw_last=25
<group>
<region> sample=c.wav key=64 sw_last=60
)"));
    CHECK (heard (rig, 62) == 'a' && heard (rig, 64) == '-');
    press (rig, 60);
    CHECK (heard (rig, 62) == 'a' && heard (rig, 64) == 'c');
    press (rig, 25);
    CHECK (heard (rig, 62) == 'b' && heard (rig, 64) == '-');
    // the file's sw_default on one of its keys: it plays from the start
    sft::Rig starts (kit.file ("starts", "<global> sw_default=60\n<group> sw_lokey=24 sw_hikey=35\n<region> sample=a.wav key=62 sw_last=24\n"
                                         "<group>\n<region> sample=c.wav key=64 sw_last=60\n"));
    CHECK (heard (starts, 62) == '-' && heard (starts, 64) == 'c');
    press (starts, 24);
    CHECK (heard (starts, 62) == 'a' && heard (starts, 64) == '-');
    // no range and sw_lokey=0 sw_hikey=127 are the same range; the order of the groups changes nothing
    const std::string body = "<group>\n<region> sample=a.wav key=62 sw_last=24\n<region> sample=b.wav key=62 sw_last=25\n";
    const std::string ranged = "<group> sw_lokey=24 sw_hikey=25\n<region> sample=a.wav key=62 sw_last=24\n<region> sample=b.wav key=62 sw_last=25\n";
    const std::string other = "<group>\n<region> sample=c.wav key=64 sw_last=26\n", explicitOther = "<group> sw_lokey=0 sw_hikey=127\n<region> sample=c.wav key=64 sw_last=26\n";
    const auto play = [&] (const std::string& text) {
        static int n = 0;
        sft::Rig r (kit.file ("same" + std::to_string (++n), "<global> sw_default=24\n" + text));
        std::string got;
        got += heard (r, 62), got += heard (r, 64);
        for (const int key : { 26, 25, 24, 26 })
            press (r, key), got += heard (r, 62), got += heard (r, 64);
        return got;
    };
    CHECK (play (body + other) == "a--cb-a--c");
    CHECK (play (body + explicitOther) == "a--cb-a--c");
    CHECK (play (other + body) == "a--cb-a--c");
    CHECK (play (ranged + other) == "a-acb-a-ac");
    CHECK (play (other + ranged) == "a-acb-a-ac");
    CHECK (play (ranged + explicitOther) == "a-acb-a-ac");
}

TEST (issue586_key_switch_ranges_start_and_count_as_0_1_35_1_did)
{
    using namespace sfz193a;
    const Kit kit ("start");
    // a sw_last outside its own range is never pressed within it (0.1.35.1 the same); a key inside it that is nobody's
    // sw_last does nothing
    sft::Rig out (kit.file ("out", "<global> sw_lokey=40 sw_hikey=42 sw_default=40\n<region> sample=a.wav key=60 sw_last=40\n<region> sample=b.wav key=60 sw_last=43\n"));
    CHECK (heard (out, 60) == 'a');
    press (out, 43);
    CHECK (heard (out, 60) == 'a');
    press (out, 41);
    CHECK (heard (out, 60) == 'a');

    // two sw_default in one range: the first holds, as in 0.1.35.1 (one switch for the file, from the first sw_default)
    const std::string ga = "<group> sw_default=24\n<region> sample=a.wav key=60 sw_last=24\n", gb = "<group> sw_default=25\n<region> sample=b.wav key=60 sw_last=25\n";
    sft::Rig ab (kit.file ("ab", ga + gb)), ba (kit.file ("ba", gb + ga));
    CHECK (heard (ab, 60) == 'a' && heard (ba, 60) == 'b');

    // a range whose regions name no sw_default: the file's first if it lies in the range, else none until one is pressed
    sft::Rig inside (kit.file ("inside", "<group> sw_lokey=24 sw_hikey=25 sw_default=24\n<region> sample=a.wav key=60 sw_last=24\n"
                                         "<group> sw_lokey=20 sw_hikey=40\n<region> sample=c.wav key=62 sw_last=24\n<region> sample=b.wav key=62 sw_last=36\n"
                                         "<group> sw_lokey=36 sw_hikey=37\n<region> sample=b.wav key=64 sw_last=36\n<region> sample=c.wav key=64 sw_last=37\n"));
    CHECK (heard (inside, 60) == 'a' && heard (inside, 62) == 'c' && heard (inside, 64) == '-');
    press (inside, 37);
    CHECK (heard (inside, 60) == 'a' && heard (inside, 62) == '-' && heard (inside, 64) == 'c');
    press (inside, 36);
    CHECK (heard (inside, 60) == 'a' && heard (inside, 62) == 'b' && heard (inside, 64) == 'b');

    // a region whose sample is missing switches nothing (a generated one, a "mute", does: see above)
    sft::Rig gone (kit.file ("gone", "<global> sw_default=24\n<region> sample=a.wav key=60 sw_last=24\n<region> sample=gone.wav key=60 sw_last=25\n"));
    CHECK (heard (gone, 60) == 'a');
    press (gone, 25);
    CHECK (heard (gone, 60) == 'a');

    // 40 ranges: the last ones work as the first, and each keeps its own
    std::string many = "<global> sw_default=0\n";
    for (int k = 0; k < 40; ++k)
        many += "<group> sw_lokey=" + std::to_string (2 * k) + " sw_hikey=" + std::to_string (2 * k + 1) + "\n<region> sample="
                + (k == 39 ? "c.wav key=111 pitch_keycenter=111" : k == 38 ? "b.wav key=112 pitch_keycenter=112" : "a.wav key=110 pitch_keycenter=110")
                + " sw_last=" + std::to_string (2 * k) + "\n";
    sft::Rig lots (kit.file ("many", many));
    CHECK (heard (lots, 110) == 'a' && heard (lots, 111) == '-' && heard (lots, 112) == '-');
    press (lots, 78);
    CHECK (heard (lots, 110) == 'a' && heard (lots, 111) == 'c' && heard (lots, 112) == '-');
    press (lots, 76);
    CHECK (heard (lots, 110) == 'a' && heard (lots, 111) == 'c' && heard (lots, 112) == 'b');
}

TEST (issue586_fil_veltrack_moves_the_cutoff_by_cents_at_full_velocity)
{
    using namespace sfz193a;
    const Kit kit ("fil");
    // the level of a sine above the cut-off (660 Hz through lpf_2p at 330 Hz), next to the same region with the cut-off
    // where fil_veltrack should put it: cutoff · 2^(track / 1200 · velocity / 127), and no SF2 velocity → cut-off on top
    const auto level = [&] (const std::string& opcodes, float velocity, float knob, const char* wav = "b.wav") {
        static int n = 0;
        sft::Rig rig (kit.file ("f" + std::to_string (++n), "<region> sample=" + std::string (wav) + " key=60 amp_veltrack=0 " + opcodes + "\n"));
        rig.set (lynx::sf::pVelocityToCutoff, knob);
        return sft::peak (sfzt::play (rig, 60, 0.4, 0.35, velocity));
    };
    const auto db = [] (float a, float b) { return 20.0f * std::log10 (std::max (a, 1e-9f) / std::max (b, 1e-9f)); };
    for (const float knob : { 0.0f, 1.0f })
    {
        const auto open = level ("cutoff=1320 fil_veltrack=0", 1.0f, knob);
        CHECK (std::abs (db (level ("cutoff=330 fil_veltrack=2400", 1.0f, knob), open)) < 0.02f);   // full velocity: all of it
        CHECK (std::abs (db (level ("cutoff=5280 fil_veltrack=-2400", 1.0f, knob), open)) < 0.02f); // and downwards
        const auto half = 64.0f / 127.0f;
        const auto at64 = "cutoff=" + std::to_string (330.0 * std::pow (2.0, 2.0 * 64.0 / 127.0)) + " fil_veltrack=0";
        CHECK (std::abs (db (level ("cutoff=330 fil_veltrack=2400", half, knob), level (at64, half, knob))) < 0.05f);
        CHECK (db (level ("cutoff=330 fil_veltrack=2400", half, knob), open) < -1.0f);
        // no cut-off in the region: no filter, however soft the note
        CHECK (std::abs (db (level ("fil_veltrack=2400", 0.1f, knob, "c.wav"), level ("fil_veltrack=0", 1.0f, knob, "c.wav"))) < 0.02f);
    }
    // the opcode is a known one, and a region without it keeps the player's own velocity → cut-off
    lynx::sfz::Report report;
    std::string error;
    const auto font = lynx::sfz::loadFile (kit.file ("known", "<region> sample=a.wav key=60 cutoff=500 fil_veltrack=1200\n<region> sample=a.wav key=61 cutoff=500\n"), &error, &report);
    CHECK (font != nullptr && report.unknownOpcodes == 0 && report.regions == 2);
    CHECK (level ("cutoff=500", 0.2f, 1.0f) < 0.9f * level ("cutoff=500", 0.2f, 0.0f));
}

TEST (issue586_key_switches_in_a_rendered_pattern)
{
    // a pattern as an export renders it (fresh instruments): the default articulation from the first note on, a switch
    // written into the pattern, and a switch on the same tick as the note it is for
    using namespace sfz193a;
    using namespace lynx;
    const Kit kit ("pattern");
    const auto path = kit.file ("song", R"(<global> sw_lokey=4 sw_hikey=108 sw_default=17
<region> sample=a.wav key=60 sw_last=17
<region> sample=b.wav key=60 sw_last=16
)");
    const auto keep = sf::FontLibrary::instance().getNow (path);
    const auto note = [] (int key, double beat) {
        Note n;
        n.key = key;
        n.start = (std::int64_t) (beat * ppq);
        n.length = ppq / 2;
        n.velocity = 0.8f;
        return n;
    };
    // 120 BPM: notes at 0, 0.5, 1.0 and 1.5 s
    const auto out = issue14::renderPattern (sf::makeChannel (path), { note (60, 0), note (16, 0.75), note (60, 1), note (17, 2), note (60, 2), note (60, 3) }, 0.0f, 2.0);
    const auto pitch = [&] (double at) {
        std::vector<float> part (out.begin() + (std::ptrdiff_t) ((at + 0.03) * 48000.0), out.begin() + (std::ptrdiff_t) ((at + 0.2) * 48000.0));
        return sft::peak (part) < 1e-4f ? 0.0 : (double) sft::frequency (part, 48000.0);
    };
    std::printf ("  pattern: %.0f / %.0f / %.0f / %.0f Hz\n", pitch (0), pitch (0.5), pitch (1.0), pitch (1.5));
    CHECK (std::abs (pitch (0) - 220.0) < 6.0);
    CHECK (std::abs (pitch (0.5) - 660.0) < 12.0);
    CHECK (std::abs (pitch (1.0) - 220.0) < 6.0);
    CHECK (std::abs (pitch (1.5) - 220.0) < 6.0);
}
