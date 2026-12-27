// Round 193a, issue #586 (METAL-GTX): an SFZ whose sw_lokey / sw_hikey span the playable keys, key switches as sfizz plays
// them (one last switch for the whole file), and fil_veltrack. Every sound here is a sine of its own pitch, so a note says which region played it.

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
    // the range in the first group only: it holds for the regions that name none
    sft::Rig first (kit.file ("first", "<group> sw_lokey=24 sw_hikey=25 sw_default=24\n<region> sample=a.wav key=60 sw_last=24\n"
                                       "<group>\n<region> sample=b.wav key=60 sw_last=25\n"));
    CHECK (heard (first, 60) == 'a');
    press (first, 25);
    CHECK (heard (first, 60) == 'b');
    press (first, 24);
    CHECK (heard (first, 60) == 'a');
}

TEST (issue586_one_last_key_switch_for_the_whole_file)
{
    using namespace sfz193a;
    const Kit kit ("ranges");
    // as sfizz plays it: ONE last switch for the whole file, whatever ranges the groups name; it starts as the file's last
    // sw_default
    sft::Rig rig (kit.file ("two", R"(<group> sw_lokey=24 sw_hikey=25 sw_default=24
<region> sample=a.wav key=60 sw_last=24
<region> sample=b.wav key=60 sw_last=25
<group> sw_lokey=36 sw_hikey=37 sw_default=37
<region> sample=b.wav key=62 sw_last=36
<region> sample=c.wav key=62 sw_last=37
)"));
    CHECK (heard (rig, 60) == '-' && heard (rig, 62) == 'c');
    press (rig, 25);
    CHECK (heard (rig, 60) == 'b' && heard (rig, 62) == '-');
    press (rig, 36);
    CHECK (heard (rig, 60) == '-' && heard (rig, 62) == 'b');
    press (rig, 24);
    CHECK (heard (rig, 60) == 'a' && heard (rig, 62) == '-');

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

    sft::Rig two (kit.file ("overlap", R"(<group> sw_lokey=24 sw_hikey=35 sw_default=24
<region> sample=a.wav key=62 sw_last=24
<region> sample=b.wav key=62 sw_last=25
<group> sw_lokey=20 sw_hikey=40 sw_default=38
<region> sample=c.wav key=64 sw_last=30
<region> sample=a.wav key=64 sw_last=38
)"));
    CHECK (heard (two, 62) == '-' && heard (two, 64) == 'a'); // (the last sw_default: 38)
    press (two, 30);
    CHECK (heard (two, 62) == '-' && heard (two, 64) == 'c');
    press (two, 25);
    CHECK (heard (two, 62) == 'b' && heard (two, 64) == '-');
    press (two, 33); // inside both ranges, no region's sw_last: nothing changes
    CHECK (heard (two, 62) == 'b' && heard (two, 64) == '-');
}

TEST (issue586_a_region_without_a_range_switches_with_the_others)
{
    using namespace sfz193a;
    const Kit kit ("whole");
    // a group that names no range and no sw_default beside one that does: one state for both; that group plays once its
    // own switch is the last one pressed, as in sfizz
    sft::Rig rig (kit.file ("whole", R"(<group> sw_lokey=24 sw_hikey=35 sw_default=24
<region> sample=a.wav key=62 sw_last=24
<region> sample=b.wav key=62 sw_last=25
<group>
<region> sample=c.wav key=64 sw_last=60
)"));
    CHECK (heard (rig, 62) == 'a' && heard (rig, 64) == '-');
    press (rig, 60);
    CHECK (heard (rig, 62) == '-' && heard (rig, 64) == 'c');
    press (rig, 25);
    CHECK (heard (rig, 62) == 'b' && heard (rig, 64) == '-');
    // with the file's sw_default on one of its keys, it plays from the start
    sft::Rig starts (kit.file ("starts", "<global> sw_default=60\n<group> sw_lokey=24 sw_hikey=35\n<region> sample=a.wav key=62 sw_last=24\n"
                                         "<group>\n<region> sample=c.wav key=64 sw_last=60\n"));
    CHECK (heard (starts, 62) == '-' && heard (starts, 64) == 'c');
    press (starts, 24);
    CHECK (heard (starts, 62) == 'a' && heard (starts, 64) == '-');
}

TEST (issue586_key_switch_ranges_as_sfizz_reads_them)
{
    using namespace sfz193a;
    const Kit kit ("sfizz");
    // a sw_last outside the range still switches; a key inside it that is nobody's sw_last does nothing
    sft::Rig out (kit.file ("out", "<global> sw_lokey=40 sw_hikey=42 sw_default=40\n<region> sample=a.wav key=60 sw_last=40\n<region> sample=b.wav key=60 sw_last=43\n"));
    CHECK (heard (out, 60) == 'a');
    press (out, 43);
    CHECK (heard (out, 60) == 'b');
    press (out, 41);
    CHECK (heard (out, 60) == 'b');

    // the start is the last sw_default of the file, in either order of the groups
    const std::string ga = "<group> sw_default=24\n<region> sample=a.wav key=60 sw_last=24\n", gb = "<group> sw_default=25\n<region> sample=b.wav key=60 sw_last=25\n";
    sft::Rig ab (kit.file ("ab", ga + gb)), ba (kit.file ("ba", gb + ga));
    CHECK (heard (ab, 60) == 'b' && heard (ba, 60) == 'a');

    // a region whose sample is missing switches nothing (a generated one, a "mute", does: see above)
    sft::Rig gone (kit.file ("gone", "<global> sw_default=24\n<region> sample=a.wav key=60 sw_last=24\n<region> sample=gone.wav key=60 sw_last=25\n"));
    CHECK (heard (gone, 60) == 'a');
    press (gone, 25);
    CHECK (heard (gone, 60) == 'a');

    // sw_lokey=0 sw_hikey=127 and no range at all are the same; so are the two orders of a range and a group without one
    const std::string body = "<region> sample=a.wav key=62 sw_last=24\n<region> sample=b.wav key=62 sw_last=25\n";
    const std::string other = "<group>\n<region> sample=c.wav key=62 sw_last=26\n";
    for (const auto& text : { "<global> sw_default=24\n<group>\n" + body + other, "<global> sw_default=24\n<group> sw_lokey=0 sw_hikey=127\n" + body + other,
                              "<global> sw_default=24\n" + other + "<group> sw_lokey=24 sw_hikey=25\n" + body })
    {
        static int n = 0;
        sft::Rig rig (kit.file ("same" + std::to_string (++n), text));
        std::string got;
        got += heard (rig, 62);
        for (const int key : { 26, 25, 24, 26 })
            press (rig, key), got += heard (rig, 62);
        CHECK (got == "acbac");
    }

    // 40 ranges: the switches of the last ones work as those of the first
    std::string many = "<global> sw_default=0\n";
    for (int k = 0; k < 40; ++k)
        many += "<group> sw_lokey=" + std::to_string (2 * k) + " sw_hikey=" + std::to_string (2 * k + 1) + "\n<region> sample="
                + (k == 39 ? "c" : k == 38 ? "b" : "a") + ".wav key=110 pitch_keycenter=110 sw_last=" + std::to_string (2 * k) + "\n";
    sft::Rig lots (kit.file ("many", many));
    CHECK (heard (lots, 110) == 'a');
    press (lots, 78);
    CHECK (heard (lots, 110) == 'c');
    press (lots, 76);
    CHECK (heard (lots, 110) == 'b');
    press (lots, 2);
    CHECK (heard (lots, 110) == 'a');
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
