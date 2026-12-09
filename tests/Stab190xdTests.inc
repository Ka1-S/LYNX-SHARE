// Round 190xd (0.1.35 stability batch 8, audit W6 gaps §0c): safe numbers, keys.json, the crash
// classes a release names, the save temp sweep, the crash report's update fields, the click's timing

#include "core/LatencyOffer.h"
#include "core/SafeNumbers.h"
#include "core/UpdateCheck.h"

TEST (stab190xd_safe_numbers_never_throw)
{
    using namespace lynx::safenum;
    CHECK (readInt ("42").value_or (-1) == 42);
    CHECK (readInt (" -7").value_or (0) == -7);
    CHECK (! readInt ("").has_value() && ! readInt ("abc").has_value());
    CHECK (! readInt ("99999999999").has_value());          // (std::stoi threw std::out_of_range: W6-L-4's keys.json)
    CHECK (! readLongLong ("99999999999999999999999").has_value());
    CHECK (readLongLong ("12x").value_or (0) == 12);         // (as std::stoll: the leading number)
    CHECK (! readULongLong ("-1").has_value());              // (std::stoull took "-1" as 2^64 - 1)
    CHECK (readULongLong ("18446744073709551615").value_or (0) == 18446744073709551615ull);
    CHECK (toInt ("F99999999999", 5) == 5 && toInt ("12", 5) == 12);
    CHECK (toLongLong ("", -1) == -1 && toULong ("17", 0) == 17ul);
}

TEST (stab190xd_release_names_crash)
{
    using namespace lynx::update;
    const std::string crash = "LYNX crashed\n--- frames (module+offset)\n0: LYNX+0x1eda915\n1: LYNX+0x1e2\n2: libc.so.6+0x45330\n";
    Release fixes;
    fixes.tag = "v0.1.35-beta";
    fixes.version = parseVersion ("0.1.35-beta");
    fixes.body = "Notes\n<!--\nfixes-crash: 0.1.34 LYNX+0x1EDA915 LYNX.exe+0xe6563\n-->\n";
    Release other;
    other.tag = "v0.1.36-beta";
    other.version = parseVersion ("0.1.36-beta");
    other.body = "nothing named";
    const auto running = parseVersion ("0.1.34-beta");
    CHECK (fixesCrash (fixes, running, crash));
    CHECK (! fixesCrash (fixes, parseVersion ("0.1.33-beta"), crash)); // (another version's offsets)
    Release prefix = fixes;
    prefix.body = "fixes-crash: 0.1.34 LYNX+0x1e";                    // (never a prefix of a longer offset)
    CHECK (! fixesCrash (prefix, running, crash));
    prefix.body = "fixes-crash: 0.1.34 LYNX+0x1e2";
    CHECK (fixesCrash (prefix, running, crash));
    bool named = false;
    const std::vector<Release> list { other, fixes };
    CHECK (releaseForCrash (list, running, crash, named) == 1 && named);
    CHECK (releaseForCrash (list, running, "other crash", named) == 0 && ! named); // (the newest: may still fix it)
    CHECK (releaseForCrash (list, parseVersion ("0.1.36-beta"), crash, named) == -1);
}

TEST (stab190xd_stale_save_temps)
{
    using lynx::safety::isStaleSaveTemp;
    // juce::TemporaryFile (target, useHiddenFile) names: "." + stem + "_temp" + hex + ext, numbered when taken
    CHECK (isStaleSaveTemp (".Song_temp3fa9c2.lynx", "Song"));
    CHECK (isStaleSaveTemp (".Song_tempABCDEF12(2).lynx", "Song"));
    CHECK (isStaleSaveTemp (".Song_temp3fa9c2_2.lynx", "Song"));       // (the number after a digit: "_2")
    CHECK (! isStaleSaveTemp (".Song_temp3fa9c2_x.lynx", "Song"));
    CHECK (! isStaleSaveTemp ("Song_temp3fa9c2.lynx", "Song"));   // (not hidden: a user's file)
    CHECK (! isStaleSaveTemp (".Song_temp.lynx", "Song"));        // (no hex)
    CHECK (! isStaleSaveTemp (".Song_tempzz.lynx", "Song"));
    CHECK (! isStaleSaveTemp (".Song_temp3fa9c2.flp", "Song"));   // (only .lynx)
    CHECK (! isStaleSaveTemp (".Other_temp3fa9c2.lynx", "Song"));
    CHECK (! isStaleSaveTemp (".Song_temp3fa9c2.lynx.bak", "Song"));
    CHECK (isStaleSaveTemp (".My Song (v2)_temp01.lynx", "My Song (v2)"));
}

TEST (stab190xd_crash_report_update_fields)
{
    using namespace lynx::crashreport;
    ReportInput in;
    in.id = "0b8f8d5e-2c1a-4b7e-9f3a-1c2d3e4f5a6b";
    in.kind = "crash";
    in.version = "0.1.35-beta";
    in.flavour = "appimage";
    in.updateCheck = "off";
    in.updateSkipped = "0.1.36-beta";
    const auto json = buildJson (in, report159::kauan());
    CHECK (report159::has (json, "\"flavour\":\"appimage\"") || report159::has (json, "\"flavour\": \"appimage\""));
    CHECK (report159::has (json, "updateCheck") && report159::has (json, "0.1.36-beta"));
    in.flavour.clear();
    in.updateCheck.clear();
    in.updateSkipped.clear();
    const auto plain = buildJson (in, report159::kauan());
    CHECK (! report159::has (plain, "flavour") && ! report159::has (plain, "updateCheck") && ! report159::has (plain, "updateSkipped"));
}

TEST (stab190xd_click_probe)
{
    // (probe) where a click mixed into the Master leaves the default song's output, at 44.1 / 48 / 96 kHz
    for (const auto rate : { 44100.0, 48000.0, 96000.0 })
    {
        auto song = lynx::Song::makeDefault();
        song.playlist.clear();
        for (auto& p : song.patterns)
            p.notes.clear();
        auto state = lynx::RackState::build (song, nullptr, rate);
        lynx::RackRenderer renderer;
        renderer.prepare (rate, 512);
        std::vector<float> click (256, 0.0f), silence (256, 0.0f), l (256), r (256);
        click[10] = 0.5f;
        int first = -1;
        for (int b = 0; b < 40 && first < 0; ++b)
        {
            renderer.setMetronomeInput (b == 20 ? click.data() : silence.data(), b == 20 ? click.data() : silence.data(), 0);
            renderer.process (state.get(), false, 0.0, 256, l.data(), r.data());
            if (b >= 20)
                for (int i = 0; i < 256; ++i)
                    if (std::abs (l[(std::size_t) i]) > 1.0e-4f)
                    {
                        first = (b - 20) * 256 + i - 10;
                        break;
                    }
        }
        std::printf ("click probe %g: pdc.total %d, click out after %d samples\n", rate, state->pdc.total, first);
    }
}

TEST (stab190xd_keys_json_long_numbers)
{
    using namespace lynx::keys;
    // W6-L-4: an F key with a number too long for an int threw std::out_of_range from std::stoi at every start
    CHECK (! parseChord ("F99999999999").has_value());
    CHECK (! parseChord ("Ctrl+F18446744073709551616").has_value());
    CHECK (parseChord ("F5").has_value());
    KeyMap map;
    std::vector<std::string> errors;
    CHECK (map.loadJson ("{\"$keymap\": 2, \"file.save\": \"F99999999999\"}", &errors));
    CHECK (! errors.empty());
    // the typing piano's .scr files: an octave too long for an int (UBSan: 12 * octave overflowed) is no note
    std::array<TypingKey, 47> keys;
    CHECK (! typingpiano::parseScr ("C99999999999\n99999999999999999999999\n", keys));
    CHECK (typingpiano::parseScr ("C5\nC-\n", keys) && keys[1].notes == std::vector<int> ({ 0 })); // (as atoi: "-" reads 0)
}

TEST (stab190xd_latency_offer_once_per_pair)
{
    using namespace lynx::latencyoffer;
    std::set<std::string> offered;
    std::map<std::string, int> measured;
    CHECK (shouldOffer (offered, "ALSA", "USB Audio", "USB Audio", measured));
    CHECK (! shouldOffer (offered, "ALSA", "USB Audio", "", measured));  // (no input: nothing to record)
    measured["ALSA|USB Audio|USB Audio|48000|256"] = 512;                 // (measured at some rate / buffer: no offer)
    CHECK (! shouldOffer (offered, "ALSA", "USB Audio", "USB Audio", measured));
    CHECK (shouldOffer (offered, "ALSA", "USB Audio", "USB Audio 2", measured)); // (another input)
    offered.insert (pairKey ("PipeWire", "Built-in", "Built-in"));
    CHECK (! shouldOffer (offered, "PipeWire", "Built-in", "Built-in", measured));
    CHECK (parse (format (offered)) == offered && parse ("a|b|c\r\n\nd|e|f\n").size() == 2);
}
