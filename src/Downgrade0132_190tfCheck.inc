    // Round 190tf (rollup 0.1.33, MASTER-0.1.33 §4): File › "Save a copy for an older LYNX..." › LYNX SHARE 0.1.32
    // (engine/ProjectDowngrade.cpp, toRelease0132). A project with every 0.1.33 file addition (rollup033/MERGES.md's running
    // list): a pinned track (190so), a pattern clip with "Show ghost notes" off and an effect slot with its own name, notes of
    // no length on a Sampler, a generator and a Layer (190tc), a DirectWave release-sample zone (190sx's record 0x4C59), a
    // Kick with a knob off its default and automation on a Snare knob (190sy), a Transistor Bass on LYNX's own data set
    // (190rh), notes of the Notes window on a Playlist track, a Mixer insert, a marker and a clip with project notes (190tj), an
    // automation clip on Slicex's master pitch and one on its channel's PITCH knob (190ti), an imported FL project's PPQ for
    // FL's automation timing (190tk: kept, no line). Checks: the project really writes each key; the copy for 0.1.32 drops / keeps each as planned, says each
    // line once and nothing else, opens again; the copies for 0.1.31 / 0.1.30 / 0.1.28 say each line once too; the default
    // song gets no line. With `dir`, the files of the round trip through the released 0.1.32 build are left there:
    // original.lynx (0.1.33's file), copy-0.1.32.lynx (+ .txt: its lines), expected-0.1.32.lynx (what 0.1.32 should play:
    // the original with the Sampler and Layer steps as ordinary one-step notes; 0.1.32 ignores every other addition).
    // Included in the app class (--selftest "downgrade0132_190tf", --copy0132test190tf <dir>).
    static juce::String copyFor0132Check (const juce::File& dir, juce::String& log)
    {
        using namespace lynx;
        if (! dir.createDirectory())
            return "ERROR no folder " + dir.getFullPathName();

        // a short decaying tone for the Sampler and the DirectWave zone
        const auto wav = dir.getChildFile ("tone190tf.wav");
        const int frames = 22050;
        {
            juce::WavAudioFormat format;
            juce::AudioBuffer<float> audio (1, frames);
            for (int i = 0; i < frames; ++i)
                audio.setSample (0, i, 0.5f * std::exp (-4.0f * (float) i / (float) frames) * std::sin (0.0627f * (float) i));
            wav.deleteFile();
            std::unique_ptr<juce::OutputStream> out (wav.createOutputStream().release());
            auto* w = out != nullptr ? format.createWriterFor (out.get(), 44100.0, 1, 16, {}, 0) : nullptr;
            if (w == nullptr)
                return "ERROR the sample was not written";
            out.release();
            std::unique_ptr<juce::AudioFormatWriter> writer (w);
            writer->writeFromAudioSampleBuffer (audio, 0, frames);
        }

        auto song = Song::makeDefault(); // Kick 0, Clap 1, Hat 2, Snare 3, Synth 4
        song.flAutomationPpq = 96; // (round 190tk: an imported FL project's automation timing; 0.1.32 ignores the key, no line)
        const int kick = 0, snare = 3, synth = 4;
        if (! lynxdrums::setValue (song.channels[(std::size_t) kick], lynxdrums::param::ampDecay, 900.0f))
            return "ERROR set-up: the Kick's Amp decay";
        const auto add = [&song] (ChannelDef c) {
            c.mixerTrack = 0;
            song.channels.push_back (std::move (c));
            return (int) song.channels.size() - 1;
        };
        ChannelDef smp;
        smp.name = "Sampler 190tf";
        smp.instrument = InstrumentKind::sampler;
        smp.samplePath = wav.getFullPathName().toStdString();
        smp.sampler.release = 0.05f; // (not one-shot: a note's end is heard)
        const auto sampler = add (smp);
        ChannelDef layer;
        layer.name = "Layer 190tf";
        layer.instrument = InstrumentKind::layer;
        const auto layerChannel = add (layer);
        // a release sample (it plays on note-off) through File › Open's sampler import (core/SamplerImport.h), which writes
        // LYNX's zone record
        msimport::Program release;
        release.name = "Release 190tf";
        msimport::Zone zone;
        zone.name = "tone";
        zone.path = wav.getFullPathName().toStdString();
        zone.frames = frames;
        zone.trigger = 1;
        release.zones.push_back (zone);
        msimport::Report imported;
        auto wave = msimport::importProgram (release, samplerImportAccess (wav), imported);
        if (! wave)
            return "ERROR set-up: the DirectWave release zone (" + juce::String (imported.error) + ")";
        wave->name = "DirectWave 190tf";
        const auto directwave = add (*wave);
        ChannelDef slx;
        slx.name = "Slicex 190ti";
        slx.instrument = InstrumentKind::slicex;
        const auto slicexChannel = add (slx);
        auto bass = natives::makeChannel (InstrumentKind::transistorbass, {});
        if (! bass || ! nativedata::isOwn (bass->samplePath))
            return "ERROR set-up: no Transistor Bass on LYNX's own data set";
        bass->name = "Bass 190tf";
        const auto bassChannel = add (*bass);

        auto& p = song.patterns[0];
        const auto note = [&p] (int channel, int key, std::int64_t start, std::int64_t length, bool held) {
            Note n;
            n.channel = channel, n.key = key, n.start = start, n.length = length, n.held = held;
            p.notes.edit().push_back (n);
        };
        note (snare, 60, 2 * ticksPerStep, ticksPerStep, false);
        note (synth, 60, 0, ticksPerStep, true);              // a generator's step: kept held
        note (synth, 64, 8 * ticksPerStep, ticksPerStep, false);
        note (sampler, 60, 0, ticksPerStep, true);            // FL's Sampler rule (no "off"): dropped, a line
        note (sampler, 60, 12 * ticksPerStep, ticksPerStep, false);
        note (layerChannel, 60, 4 * ticksPerStep, ticksPerStep, true); // a Layer's step (one step): dropped, no line
        note (directwave, 60, 0, 2 * ticksPerStep, false);
        note (directwave, 67, 8 * ticksPerStep, 2 * ticksPerStep, false);
        note (bassChannel, 36, 0, 4 * ticksPerStep, false);
        p.sortNotes();

        Clip clip;
        clip.kind = ClipKind::pattern;
        clip.pattern = 0;
        clip.track = 0;
        clip.start = 0;
        clip.length = 4 * ppq;
        clip.ghostsHidden = true;
        song.playlist.edit().push_back (clip);
        clip.start = 4 * ppq;
        clip.ghostsHidden = false;
        song.playlist.edit().push_back (clip);
        if (song.playlistTracks.empty())
            song.playlistTracks.resize (1);
        song.playlistTracks[0].pinned = true;

        auto named = makeEffectSlot (EffectKind::utility);
        named.title = "Bus utility 190tf";
        song.mixer[1].effects = { named };
        song.mixer[1].effectsOn = false; // (190to: FL's per-insert effects switch off; the slot keeps its own switch on)

        // round 190tj (issue #358): a note on a Playlist track, a Mixer insert, a marker and a clip, and project notes
        song.info.comments = "Project notes 190tj";
        song.playlistTracks[0].notes = "Track notes 190tj";
        song.mixer[1].notes = "Insert notes 190tj";
        {
            Marker marker;
            marker.tick = 4 * ppq;
            marker.name = "Chorus 190tj";
            marker.notes = "Marker notes 190tj";
            song.markers().push_back (marker);
        }
        itemnotes::set (song, { itemnotes::Kind::clip, 1 }, "Clip notes 190tj");
        if (! itemnotes::anyItemNote (song) || song.playlist[1].note == 0)
            return "ERROR set-up: the Notes window's notes";

        // round 190ti (item 88): a clip on Slicex's master pitch (FL's plugin parameter 5)
        Automation slicexPitch;
        slicexPitch.name = "Slicex pitch 190ti";
        slicexPitch.target = { AutomationTargetKind::channelParam, slicexChannel, 0, 5 };
        slicexPitch.points = { { 0, 0.5f }, { 4 * ppq, 0.75f } };
        song.automations.push_back (slicexPitch);
        Automation slicexChannelPitch; // (rollup step 25, coordinator: the channel's PITCH knob is named too)
        slicexChannelPitch.name = "Slicex channel pitch 190ti";
        slicexChannelPitch.target = { AutomationTargetKind::channelParam, slicexChannel, 0, channelPitchParam };
        slicexChannelPitch.points = { { 0, 0.5f }, { 4 * ppq, 0.625f } };
        song.automations.push_back (slicexChannelPitch);

        Automation tone;
        tone.name = "Snare tone 190tf";
        tone.target = { AutomationTargetKind::channelParam, snare, 0, lynxdrums::param::tone };
        tone.points = { { 0, 0.2f }, { 4 * ppq, 0.8f } };
        song.automations.push_back (tone);

        // what toRelease0132 drops of "heldNotes" must be what core/NoLength.h says (its JSON reading of the rule)
        for (int c : { synth, sampler, layerChannel })
        {
            const auto rule = nolength::ruleFor (&song.channels[(std::size_t) c]);
            if ((c == synth) != (rule == nolength::Rule::untilNextNote))
                return "ERROR set-up: the no-length rule of channel " + juce::String (c);
        }

        const auto original = ProjectFile::toJson (song);
        const auto parsed = juce::JSON::parse (original);
        const auto clipFields = [] (const juce::var& root) {
            int longest = 0;
            if (const auto* clips = root["playlist"].getArray())
                for (const auto& c : *clips)
                    longest = std::max (longest, c.size());
            return longest;
        };
        const auto heldOf = [] (const juce::var& root) {
            juce::StringArray held;
            const auto& pattern = root["patterns"][0];
            if (const auto* h = pattern["heldNotes"].getArray())
                for (const auto& at : *h)
                    held.add (juce::String ((int) pattern["notes"][(int) at][2]));
            return held.joinIntoString (",");
        };
        const auto zoneRecords = [] (const juce::var& channel) {
            juce::MemoryOutputStream decoded;
            if (! juce::Base64::convertFromBase64 (decoded, channel["pluginState"].toString()))
                return -1;
            const auto* bytes = static_cast<const std::uint8_t*> (decoded.getData());
            const auto doc = dw::readDoc (std::vector<std::uint8_t> (bytes, bytes + decoded.getDataSize()));
            if (! doc)
                return -1;
            const auto program = dw::program (*doc, 0);
            int records = 0;
            for (const auto& z : program.zones)
                records += z.lynx ? 1 : 0;
            return program.zones.empty() ? -1 : records;
        };
        const auto expectedHeld = juce::String (synth) + "," + juce::String (sampler) + "," + juce::String (layerChannel);
        if (! parsed.hasProperty ("playlistTracksPinned") || clipFields (parsed) != 27 || parsed["mixer"][1]["effects"][0]["title"].toString() != "Bus utility 190tf"
            || heldOf (parsed) != expectedHeld || zoneRecords (parsed["channels"][directwave]) != 1
            || ! parsed["channels"][kick].hasProperty ("modelParams") || ! nativedata::isOwn (parsed["channels"][bassChannel]["sample"].toString().toStdString())
            || ! parsed.hasProperty ("playlistTrackNotes") || ! parsed.hasProperty ("playlistClipNotes") || ! parsed["mixer"][1].hasProperty ("notes")
            || ! original.contains ("\"markerNotes\"") || (int) parsed.getProperty ("flAutomationPpq", 0) != 96
            || ! parsed["mixer"][1].hasProperty ("effectsOn") || (bool) parsed["mixer"][1]["effectsOn"] || ! (bool) parsed["mixer"][1]["effects"][0]["on"])
            return "ERROR the 0.1.33 project does not write every addition (held " + heldOf (parsed) + ", clip fields " + juce::String (clipFields (parsed)) + ")";

        // the copy for 0.1.32
        const char* const lines[] = { "These channels play LYNX SHARE's own data set", "Pinned Playlist tracks scroll with the other tracks",
                                      "\"Show ghost notes\" is on again for every Playlist track", "Effect slots show their plugin's name",
                                      "{0} FL step note(s) on Sampler and audio clip channels end after one step",
                                      "DirectWave zones imported as release samples or key switches play as plain zones",
                                      "LYNX's Kick, Snare, Clap and Hat play their default sound", "Automation and links on the Kick, Snare, Clap and Hat knobs",
                                      "{0} note(s) of the Notes window on Playlist tracks, Mixer inserts, markers and clips",
                                      "Automation of Slicex's master knobs",
                                      "Inserts with their effects switched off have every effect slot switched off instead" };
        const auto countOf = [] (const olderlynx::Copy& c, const char* begin) {
            return (int) std::count_if (c.lost.begin(), c.lost.end(), [begin] (const olderlynx::Loss& l) { return juce::String (l.text).startsWith (begin); });
        };
        const auto releases = olderlynx::releases();
        if (releases.joinIntoString (" ") != "0.1.34 0.1.33 0.1.32 0.1.31 0.1.30 0.1.29 0.1.28 0.1.27 0.1.26")
            return "ERROR the release list: " + releases.joinIntoString (" ");
        const auto copy = olderlynx::forRelease (original, "0.1.32");
        if (! copy.ok)
            return "ERROR the copy for 0.1.32: " + copy.error;
        juce::String text;
        for (const auto& l : copy.lost)
            text << (l.sound ? "sound: " : "view: ") << juce::String::fromUTF8 (l.text).replace ("{0}", l.detail) << "\n";
        log << text;
        for (const auto* l : lines)
            if (countOf (copy, l) != 1)
                return "ERROR the copy for 0.1.32: \"" + juce::String (l) + "\" " + juce::String (countOf (copy, l)) + " times";
        if (copy.lost.size() != std::size (lines))
            return "ERROR the copy for 0.1.32 has " + juce::String ((int) copy.lost.size()) + " lines:\n" + text;
        const auto root = juce::JSON::parse (copy.json);
        if (root["savedBy"].toString() != "0.1.32")
            return "ERROR the copy is stamped " + root["savedBy"].toString();
        if (root.hasProperty ("playlistTracksPinned") || clipFields (root) > 26 || root["mixer"][1]["effects"][0].hasProperty ("title"))
            return "ERROR the copy keeps a pin, a clip's index 26 or a slot's title";
        if ((int) root.getProperty ("flAutomationPpq", 0) != 96) // (round 190tk: kept, 0.1.32 ignores it)
            return "ERROR the copy does not keep flAutomationPpq";
        if (heldOf (root) != juce::String (synth))
            return "ERROR the copy's held notes: " + heldOf (root);
        if (zoneRecords (root["channels"][directwave]) != 0)
            return "ERROR the copy's DirectWave zone keeps LYNX's record (" + juce::String (zoneRecords (root["channels"][directwave])) + ")";
        if (root["channels"][kick]["modelParams"] != parsed["channels"][kick]["modelParams"] || root["channels"][bassChannel]["sample"] != parsed["channels"][bassChannel]["sample"]
            || root["automations"].size() != parsed["automations"].size())
            return "ERROR the copy does not keep the drum knobs, the own data set or the automation";
        if (root.hasProperty ("playlistTrackNotes") || root.hasProperty ("playlistClipNotes") || root["mixer"][1].hasProperty ("notes")
            || copy.json.contains ("markerNotes"))
            return "ERROR the copy keeps a note of the Notes window";
        if (! copy.json.contains ("Project notes 190tj") || copy.json.contains ("Track notes 190tj") || copy.json.contains ("Clip notes 190tj"))
            return "ERROR the copy's project notes (kept) or item notes (dropped)";
        if (const auto l = std::find_if (copy.lost.begin(), copy.lost.end(), [] (const olderlynx::Loss& x) { return juce::String (x.text).startsWith ("{0} note(s)"); });
            l == copy.lost.end() || juce::String (l->detail) != "4" || l->sound)
            return "ERROR the copy's Notes line (4 notes, a view line)";
        if (const auto l = std::find_if (copy.lost.begin(), copy.lost.end(), [] (const olderlynx::Loss& x) { return juce::String (x.text).startsWith ("Automation of Slicex's"); });
            l == copy.lost.end() || ! juce::String (l->detail).contains ("Slicex pitch 190ti") || ! juce::String (l->detail).contains ("Slicex channel pitch 190ti")
                || ! l->sound)
            return "ERROR the copy's Slicex line (both clips' names, a sound line)";
        if (root["mixer"][1].hasProperty ("effectsOn") || (bool) root["mixer"][1]["effects"][0]["on"])
            return "ERROR the copy's insert with its effects switched off (the key dropped, every slot off)";
        juce::String why;
        const auto back = ProjectFile::fromJson (copy.json, why);
        if (! back)
            return "ERROR the copy does not open: " + why;
        const auto heldBack = std::count_if (back->patterns[0].notes.begin(), back->patterns[0].notes.end(), [] (const Note& n) { return n.held; });
        if ((! back->playlistTracks.empty() && back->playlistTracks[0].pinned) || back->playlist.size() != 2 || back->playlist[0].ghostsHidden
            || back->mixer.size() < 2 || back->mixer[1].effects.size() != 1 || ! back->mixer[1].effects[0].title.empty() || heldBack != 1
            || back->channels[(std::size_t) kick].modelParams != song.channels[(std::size_t) kick].modelParams
            || itemnotes::anyItemNote (*back) || back->info.comments != "Project notes 190tj"
            || ! back->mixer[1].effectsOn || back->mixer[1].effects[0].enabled)
            return "ERROR the copy opened again";

        // the older copies run the 0.1.32 step first: each line once there too
        for (const auto* release : { "0.1.31", "0.1.30", "0.1.28" })
        {
            const auto older = olderlynx::forRelease (original, release);
            if (! older.ok)
                return "ERROR the copy for " + juce::String (release) + ": " + older.error;
            for (const auto* l : lines)
                if (countOf (older, l) != 1)
                    return "ERROR the copy for " + juce::String (release) + ": \"" + juce::String (l) + "\" " + juce::String (countOf (older, l)) + " times";
        }
        if (const auto plain = olderlynx::forRelease (Song::makeDefault(), "0.1.32"); ! plain.ok || ! plain.lost.empty())
            return "ERROR lines for the default song (" + juce::String ((int) plain.lost.size()) + ")";

        // the round trip's files
        auto expected = song;
        for (auto& n : expected.patterns[0].notes.edit())
            if (n.channel != synth)
                n.held = false;
        if (! dir.getChildFile ("original.lynx").replaceWithText (original, false, false, nullptr)
            || ! dir.getChildFile ("copy-0.1.32.lynx").replaceWithText (copy.json, false, false, nullptr)
            || ! dir.getChildFile ("copy-0.1.32.lynx.txt").replaceWithText (text, false, false, nullptr)
            || ! dir.getChildFile ("expected-0.1.32.lynx").replaceWithText (ProjectFile::toJson (expected), false, false, nullptr))
            return "ERROR the files were not written";
        return "OK";
    }

    static int runCopy0132Test190tf (const juce::String& folder)
    {
        juce::String log;
        const auto result = copyFor0132Check (juce::File (folder), log);
        juce::File (folder).getChildFile ("result.txt").replaceWithText (log + "result=" + result + "\n");
        std::printf ("%s\nresult=%s\n", log.toRawUTF8(), result.toRawUTF8());
        return result == "OK" ? 0 : 1;
    }
