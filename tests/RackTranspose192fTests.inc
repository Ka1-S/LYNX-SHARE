// Round 192f: Live's Electric and Collision keep their transposition inside a rack. 0.1.35 set it as the channel's key shift
// (Add to key), which nothing plays in a rack: Quick Start Song's two Electrics (+12) sounded an octave too low.

namespace racktranspose192f
{
using als175a::v;
using als190bq::flag;
using als190bq::par;

inline std::string transposition (const char* tag, int semitones, const std::string& inside = {})
{
    return std::string ("<") + tag + ">" + inside + v ("Manual", std::to_string (semitones)) + "<AutomationTarget Id=\"700\" /></" + tag + ">";
}
inline std::string electric (int semitones, const std::string& inside = {})
{
    return "<LoungeLizard Id=\"1\">" + als190cf::on() + v ("UserName", "") + par ("MalletStiffness", 0.5) + transposition ("KeyboardTranspose", semitones, inside) +
           par ("Volume", 1.0) + "</LoungeLizard>";
}
inline std::string collision (int semitones, const std::string& inside = {})
{
    return "<Collision Id=\"1\">" + als190cf::on() + v ("UserName", "") + "<Mallet>" + flag ("OnOff", true) + par ("Stiffness", 0.5) + "</Mallet><Noise>" +
           flag ("OnOff", false) + "</Noise><Resonator1>" + flag ("OnOff", true) + par ("Type", 1) + par ("Decay", 0.53) + transposition ("Transpose", semitones, inside) +
           par ("FineTranspose", 0) + "</Resonator1><Resonator2>" + flag ("OnOff", false) + par ("Type", 0) + "</Resonator2>" + par ("Volume", 1.0) + "</Collision>";
}
inline std::string liveRack (const std::string& devices)
{
    return "<InstrumentGroupDevice Id=\"6\">" + als190cf::on() + v ("UserName", "Keys") + "<Branches><InstrumentBranch Id=\"0\"><Name>" + v ("EffectiveName", "Keys") +
           v ("UserName", "") + "</Name>" + v ("IsSoloed", "false") + "<DeviceChain><MidiToAudioDeviceChain><Devices>" + devices +
           "</Devices></MidiToAudioDeviceChain></DeviceChain>" + als190cf::range ("BranchSelectorRange", 0, 127, 0, 127) + "<ZoneSettings>" +
           als190cf::range ("KeyRange", 0, 127, 0, 127) + als190cf::range ("VelocityRange", 1, 127, 1, 127) + "</ZoneSettings>" + als190cf::branchMixer (1.0, 0.0) +
           "</InstrumentBranch></Branches>" + als190cf::macros ({}, {}) + "</InstrumentGroupDevice>";
}
// a Drum Rack with one pad: it receives C1 (36) and plays `plays` into its devices
inline std::string drumRack (const std::string& devices, int plays)
{
    return "<DrumGroupDevice Id=\"0\">" + als190cf::on() + v ("UserName", "Kit") + "<Branches>" + drumrack190ec::pad ("Pad", 128 - 36, plays, 0, devices, "") +
           "</Branches><ReturnBranches></ReturnBranches>" + als190cf::macros ({}, {}) + "</DrumGroupDevice>";
}
inline std::optional<lynx::Song> load (const std::string& devices, int key = 60, lynx::FlpImportReport* report = nullptr, const std::string& envelopes = {})
{
    auto set = als190xe::deviceSet (devices, envelopes);
    const std::string from = v ("MidiKey", "60");
    const auto at = set.find (from);
    CHECK (at != std::string::npos);
    if (at != std::string::npos)
        set.replace (at, from.size(), v ("MidiKey", std::to_string (key)));
    auto song = als190ug::load (set, report);
    CHECK (song.has_value());
    if (song)
        song->mode = lynx::PlayMode::song;
    return song;
}

// the key (MIDI, 24 … 108) whose frequency is the strongest in the first second (0: silence)
inline int soundingKey (const std::vector<float>& x)
{
    const auto n = std::min<std::size_t> (x.size(), 44100);
    int best = 0;
    double most = 1.0e-6;
    for (int key = 24; key <= 108; ++key)
    {
        const auto w = 2.0 * 3.14159265358979323846 * 440.0 * std::pow (2.0, (key - 69) / 12.0) / 44100.0;
        double re = 0.0, im = 0.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto h = 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979323846 * (double) i / (double) n);
            re += h * x[i] * std::cos (w * (double) i);
            im += h * x[i] * std::sin (w * (double) i);
        }
        const auto level = std::sqrt (re * re + im * im) / (double) n;
        if (level > most)
            most = level, best = key;
    }
    return best;
}
struct Played
{
    int key = -1;            // soundingKey
    double level = -200.0;   // dB, the first second
    double tail = -200.0;    // dB, the last quarter second of four
    std::size_t first = 0;   // the first sample that isn't silent
    unsigned long long bits = 0; // of every sample
    bool finite = true;
};
inline Played play (const lynx::Song& song)
{
    const auto r = flclip190dz::render (song, 690); // (4 s)
    const auto db = [&] (std::size_t from, std::size_t to) {
        double sum = 0.0;
        for (auto i = from; i < to; ++i)
            sum += (double) r.l[i] * r.l[i];
        return 10.0 * std::log10 (std::max (1.0e-20, sum / (double) (to - from)));
    };
    Played p;
    p.key = soundingKey (r.l);
    p.level = db (0, 44100);
    p.tail = db (r.l.size() - 11025, r.l.size());
    p.first = (std::size_t) (std::find_if (r.l.begin(), r.l.end(), [] (float x) { return std::abs (x) > 1.0e-5f; }) - r.l.begin());
    p.bits = 1469598103934665603ull;
    for (const auto* side : { &r.l, &r.r })
        for (const auto x : *side)
        {
            std::uint32_t b = 0;
            std::memcpy (&b, &x, sizeof (b));
            p.bits = (p.bits ^ b) * 1099511628211ull;
            p.finite = p.finite && std::isfinite (x);
        }
    return p;
}
// every node of a document and of the Patchers inside it
inline void nodesOf (const lynx::PatcherDoc& doc, std::vector<const lynx::PatchNode*>& out)
{
    for (const auto& n : doc.nodes)
    {
        out.push_back (&n);
        if (n.generator && n.channel.instrument == lynx::InstrumentKind::patcher)
            nodesOf (n.channel.patcher, out);
    }
}
inline std::vector<const lynx::PatchNode*> nodesOf (const lynx::Song& song)
{
    std::vector<const lynx::PatchNode*> out;
    for (const auto& c : song.channels)
        if (c.instrument == lynx::InstrumentKind::patcher)
            nodesOf (c.patcher, out);
    return out;
}
inline int splitters (const lynx::Song& song)
{
    int n = 0;
    for (const auto* node : nodesOf (song))
        n += lynx::vfx::kindOf (node->channel) == lynx::vfx::Kind::keyboardSplitter && node->generator ? 1 : 0;
    return n;
}
using Device = std::string (*) (int, const std::string&);
constexpr std::pair<const char*, Device> devices[] { { "Electric", &electric }, { "Collision", &collision } };
} // namespace racktranspose192f

TEST (alsrack192f_transposition_plays_in_a_rack_as_on_the_channel)
{
    using namespace racktranspose192f;
    for (const auto& [name, device] : devices)
        for (const auto st : { 0, 12, -12, -5, 7 })
        {
            const auto direct = load (device (st, {})), racked = load (liveRack (device (st, {}))), nested = load (liveRack (liveRack (device (st, {}))));
            if (! direct || ! racked || ! nested)
                continue;
            const auto d = play (*direct), r = play (*racked), n = play (*nested);
            std::printf ("  %s %+d: channel %d, rack %d, rack in a rack %d; level %.3f %.3f %.3f dB, first sample %zu %zu %zu\n", name, st, d.key, r.key, n.key, d.level,
                         r.level, n.level, d.first, r.first, n.first);
            CHECK (d.key == 60 + st && r.key == 60 + st && n.key == 60 + st);
            CHECK (std::abs (r.level - d.level) < 0.01 && std::abs (n.level - d.level) < 0.01);
            CHECK (r.first == d.first && n.first == d.first && d.finite && r.finite && n.finite);
            CHECK (splitters (*direct) == 0 && splitters (*racked) == (st != 0 ? 1 : 0) && splitters (*nested) == (st != 0 ? 1 : 0));
            // (the same bits in the builds with and without the repair: tests/round/racktranspose192f.sh)
            std::printf ("  unmoved %s %+d on the channel: root %d, add %d, %016llx\n", name, st, direct->channels.front().misc.rootNote, direct->channels.front().misc.addToKey ? 1 : 0, d.bits);
            if (st == 0)
                std::printf ("  unmoved %s %+d in a rack: %zu nodes, %016llx %016llx\n", name, st, nodesOf (*racked).size(), r.bits, n.bits);
        }
}

TEST (alsrack192f_transposition_on_a_drum_pad_moves_the_sound_and_not_the_pad)
{
    using namespace racktranspose192f;
    for (const auto& [name, device] : devices)
        for (const auto& [plays, st] : { std::pair { 60, 0 }, { 60, 12 }, { 64, -5 }, { 55, 7 } })
        {
            const auto song = load (drumRack (device (st, {}), plays), 36);
            const auto other = load (drumRack (device (st, {}), plays), 37); // (a key no pad receives)
            if (! song || ! other)
                continue;
            const auto p = play (*song);
            std::printf ("  %s %+d on a pad that plays %d: %d\n", name, st, plays, p.key);
            CHECK (p.key == plays + st && play (*other).level < -190.0);
            const auto* doc = song->channels.empty() ? nullptr : lynx::rack::rackOf (song->channels.front().patcher);
            CHECK (doc != nullptr && ! doc->chains.empty() && doc->chains.front().receive == 36 && doc->chains.front().play == plays);
        }
}

TEST (alsrack192f_transposition_at_the_ends_of_the_keyboard_leaves_no_note_hanging)
{
    using namespace racktranspose192f;
    // a note moved past the end is not played (on a channel it is held at the end); its note-off does no harm
    for (const auto& [key, st] : { std::pair { 0, -12 }, { 11, -12 }, { 127, 12 }, { 116, 12 } })
        if (const auto song = load (liveRack (electric (st)), key))
            CHECK (play (*song).level < -190.0);
    for (const auto& [key, st] : { std::pair { 48, -12 }, { 84, 12 } })
    {
        const auto song = load (liveRack (electric (st)), key), direct = load (electric (st), key);
        if (! song || ! direct)
            continue;
        const auto r = play (*song), d = play (*direct);
        std::printf ("  key %d %+d: rack %.2f dB, after four seconds %.2f dB (channel %.2f, %.2f)\n", key, st, r.level, r.tail, d.level, d.tail);
        CHECK (r.key == key + st && std::abs (r.tail - d.tail) < 0.1);
    }
}

TEST (alsrack192f_transposition_in_a_rack_is_one_named_device_and_one_value)
{
    using namespace racktranspose192f;
    using namespace lynx;
    for (const auto& [name, device] : devices)
        if (const auto song = load (liveRack (device (-5, {}))))
        {
            int found = 0, instruments = 0;
            for (const auto* n : nodesOf (*song))
                if (n->generator && n->channel.instrument == InstrumentKind::vfx)
                {
                    const auto state = vfx::readState (n->channel.pluginState);
                    const auto zones = state ? vfx::parseKeyboardSplitter (state->fl) : std::nullopt;
                    found += patcher::nodeName (*n) == "Transpose -5" && zones && zones->zones[0].transpose == -5 ? 1 : 0;
                }
                else if (n->generator && n->channel.instrument == InstrumentKind::lynxModel)
                {
                    ++instruments;
                    CHECK (! n->channel.misc.addToKey && n->channel.misc.rootNote == 60); // (nothing left to be transposed again)
                }
            CHECK (found == 1 && instruments == 1);
            // back to Live: neither device can be written there; the note stays the clip's own
            const auto out = exportAls (*song);
            CHECK (out.xml.find ("<LoungeLizard") == std::string::npos && out.xml.find ("<Collision") == std::string::npos);
            CHECK (out.xml.find ("<MidiKey Value=\"60\"") != std::string::npos && out.xml.find ("<MidiKey Value=\"55\"") == std::string::npos);
            CHECK (std::count_if (out.notes.begin(), out.notes.end(), [] (const std::string& n) { return n.find ("Rack device not exported") != std::string::npos; }) == 2);
        }
}

TEST (alsrack192f_a_moving_transposition_is_reported)
{
    using namespace racktranspose192f;
    const std::string said = "a macro or an envelope on its transposition (not applied";
    const auto envelope = "<AutomationEnvelope Id=\"0\"><EnvelopeTarget>" + v ("PointeeId", "700") +
                          "</EnvelopeTarget><Automation><Events><FloatEvent Id=\"0\" Time=\"-63072000\" Value=\"0\" /><FloatEvent Id=\"1\" Time=\"0\" Value=\"0\" />"
                          "<FloatEvent Id=\"2\" Time=\"4\" Value=\"12\" /></Events></Automation></AutomationEnvelope>";
    for (const auto& [name, device] : devices)
    {
        lynx::FlpImportReport still, macro, moved, channel;
        load (liveRack (device (12, {})), 60, &still);
        const auto song = load (liveRack (device (12, als190cf::mapped (0, -12, 12))), 60, &macro);
        load (liveRack (device (12, {})), 60, &moved, envelope);
        load (device (12, {}), 60, &channel, envelope);
        CHECK (als190ug::reported (still.partialEffects, said) == 0);
        CHECK (als190ug::reported (macro.partialEffects, std::string (name) + ": " + said) == 1);
        CHECK (als190ug::reported (moved.partialEffects, std::string (name) + ": " + said) == 1);
        CHECK (als190ug::reported (channel.partialEffects, std::string (name) + ": " + said) == 1);
        CHECK (song && play (*song).key == 72); // (the saved value plays)
    }
}
