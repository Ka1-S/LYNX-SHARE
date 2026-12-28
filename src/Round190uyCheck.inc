    // Round 190uy (0.1.33 release, from round 190ux's VERIFY): a 0.1.32 copy still joins a 0.1.33 Online session (protocol 4)
    // but plays an insert whose effects are switched off with its effects on, shows no pinned tracks or notes, and as the
    // host puts a 0.1.33 guest's back; nobody was told. Round 190rj's host notice ("{0} uses LYNX SHARE {1}: update it...")
    // now names those items for a guest before 0.1.33 (with the tempo and project settings for one before 0.1.32), and a
    // 0.1.33 guest of an older host is told to ask the host to update; the host's version is the "savedBy" stamp at the
    // head of the snapshot's song (no protocol change, both directions still join).
    // Checks: the version gate (live::missesInsertItems, with keepsOwnSettings); this build's snapshot song (the same
    // ProjectFile::toJson the host sends) carries its version near the head and reads back silent; a 0.1.32 / 0.1.31.2
    // stamp reads back and gets the notice, an unstamped song none; the three notices in every language (translated,
    // their name and version filled in), in English as shown; and issue #396 (same round): Helix's channel window opened
    // off-screen, its Helix+ strip's macro handles (part 4).
    // Included in the app class of Main.cpp; --round190uytest <report> and --selftest "round190uy". No window, no network.
    juce::String round190uyCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const std::string self = JUCE_APPLICATION_VERSION_STRING;
        // 1. the gate
        check ("this build is 0.1.33 or later", safety::compareVersions (self, live::insertItemsSince) >= 0, juce::String (self));
        struct Case
        {
            const char* other;
            bool notice;
        };
        for (const auto& c : { Case { "0.1.32", true }, Case { "0.1.32.1", true }, Case { "0.1.31.2", true }, Case { "0.1.30", true },
                               Case { "0.1.33", false }, Case { "0.1.34", false }, Case { "", false } })
            check ("gate: the other side " + juce::String (*c.other ? c.other : "(no version)") + (c.notice ? " gets the notice" : " is silent"),
                   live::missesInsertItems (c.other, self) == c.notice && ! live::missesInsertItems (c.other, c.other));
        check ("gate: a 0.1.31.2 guest gets the combined notice, a 0.1.32 one the insert items only",
               live::keepsOwnSettings ("0.1.31.2", self) && live::missesInsertItems ("0.1.31.2", self) && ! live::keepsOwnSettings ("0.1.32", self)
                   && live::missesInsertItems ("0.1.32", self));
        // 2. the host's version from the snapshot's song (the guest reads the first 1024 characters)
        Song song = Song::makeDefault();
        const auto json = ProjectFile::toJson (song);
        const auto at = json.indexOf ("\"savedBy\"");
        const auto head = json.substring (0, 1024).toStdString();
        check ("the snapshot song carries this build's version at its head", at >= 0 && at < 200 && live::savedByOf (head) == self,
               "at " + juce::String (at) + ", read " + juce::String (live::savedByOf (head)));
        check ("a host of this version: no notice", ! live::missesInsertItems (live::savedByOf (head), self));
        for (const char* older : { "0.1.32", "0.1.31.2" })
        {
            const auto stamped = json.replaceFirstOccurrenceOf ("\"" + juce::String (self) + "\"", "\"" + juce::String (older) + "\"").substring (0, 1024).toStdString();
            check ("a host of " + juce::String (older) + ": read and noticed", live::savedByOf (stamped) == older && live::missesInsertItems (live::savedByOf (stamped), self));
        }
        check ("an unstamped song: no notice", live::savedByOf (ProjectFile::toJson (song, false).substring (0, 1024).toStdString()).empty());
        // 3. the notices in every language
        const char* const hostItems = "{0} uses LYNX SHARE {1}: update it so the Mixer's effects switches, pinned tracks and notes stay in sync";
        const char* const hostBoth = "{0} uses LYNX SHARE {1}: update it so the tempo, project settings, the Mixer's effects switches, pinned tracks and notes stay in sync";
        const char* const guestItems = "The host uses LYNX SHARE {0}: ask the host to update it so the Mixer's effects switches, pinned tracks and notes stay in sync";
        const auto languageWas = i18n::current();
        int languages = 0;
        juce::StringArray untranslated;
        for (const auto& l : i18n::languages())
        {
            const juce::String id (l.id);
            if (id == "en")
                continue;
            ++languages;
            i18n::apply (id);
            const auto a = tr (hostItems, { "Ana", "0.1.32" }), b = tr (hostBoth, { "Ana", "0.1.31.2" }), c = tr (guestItems, { "0.1.32" });
            const bool ok = a != juce::String (hostItems).replace ("{0}", "Ana").replace ("{1}", "0.1.32") && a.contains ("Ana") && a.contains ("0.1.32")
                         && b.contains ("Ana") && b.contains ("0.1.31.2") && b != a && c.contains ("0.1.32") && ! c.contains ("{0}") && ! a.contains ("{");
            if (! ok)
                untranslated.add (id);
        }
        i18n::apply ("en");
        check ("the three notices translated in " + juce::String (languages) + " languages", languages == 14 && untranslated.isEmpty(), untranslated.joinIntoString (", "));
        const auto shown = tr (guestItems, { "0.1.32" });
        check ("guest notice in English", shown == "The host uses LYNX SHARE 0.1.32: ask the host to update it so the Mixer's effects switches, pinned tracks and notes stay in sync", shown);
        check ("host notice in English", tr (hostItems, { "Ana", "0.1.32" }).startsWith ("Ana uses LYNX SHARE 0.1.32: update it so the Mixer's"));
        i18n::apply (languageWas);

        // 4. issue #396 (ycollet): Helix's channel window, LYNX's look, opened off-screen (as the LV2 manifest helper opens
        // Wavecoil's editor). Helix+'s strip filled and laid out macros 1…8 into arrays of 4 (since 190ml), writing past
        // them (libstdc++ assertions abort there; without them memory is overwritten) and making 4 more handles "M5"…"M8"
        // on top of Helix+ 2's own. Now: 8 macro handles and 2 chaos handles in the strip, each laid out inside it once.
        // (A build with -D_GLIBCXX_ASSERTIONS on src/ui/HelixEditor.cpp aborts here before the fix.)
        {
            juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
            AudioEngine offline (false);
            offline.editSong ([] (Song& s) {
                if (s.channels.empty())
                    s.channels.resize (1);
                ChannelDef c;
                c.instrument = InstrumentKind::helix;
                c.name = "Helix";
                c.mixerTrack = s.channels[0].mixerTrack;
                s.channels[0] = c;
            }, false);
            offline.dispatchPendingMessages();
            const auto newPage = helixcards::useNewPage (false); // (round 192c: this strip is the page before the new one)
            auto page = makeHelixEditor (offline, [] (Song& s) -> ChannelDef* { return s.channels.empty() ? nullptr : &s.channels[0]; }, 0);
            page->setSize (std::max (page->getWidth(), 1000), std::max (page->getHeight(), 600));
            offline.dispatchPendingMessages();
            juce::Component* strip = nullptr;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (strip == nullptr && juce::String (typeid (*child).name()).contains ("HelixPlusStrip"))
                        strip = child;
                    find (*child);
                }
            };
            find (*page);
            check ("#396: Helix+'s strip in the channel window", strip != nullptr && strip->getWidth() > 0);
            // Round 192d (JUCE fix 691): a damaged WAV, its header claiming 16642 channels, froze LYNX where a file is opened
            // directly. It is dropped on the oscillator's wave display here, and read as a metronome sound; both have to
            // come back (before the fix this check never ends), without a table and with LYNX's own click.
            {
                juce::MemoryOutputStream wav;
                wav.write ("RIFF", 4);
                wav.writeInt (548);
                wav.write ("WAVEfmt ", 8);
                wav.writeInt (16);
                wav.writeShort (3); // float
                wav.writeShort (16642); // channels
                wav.writeInt (44100);
                wav.writeInt (352800);
                wav.writeShort (8);
                wav.writeShort (32);
                wav.write ("data", 4);
                wav.writeInt ((int) 0xc6000200u); // (more than the file holds, some 49900 frames)
                wav.writeRepeatedByte (0x3e, 512);
                const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-damaged-wav", {}, false);
                const auto file = folder.getChildFile ("System").getChildFile (metronome::soundFileName (0));
                const auto written = file.create().wasOk() && file.replaceWithData (wav.getData(), wav.getDataSize());
                juce::FileDragAndDropTarget* wave = nullptr;
                std::function<void (juce::Component&)> findWave = [&] (juce::Component& c) {
                    for (auto* child : c.getChildren())
                    {
                        if (wave == nullptr && juce::String (typeid (*child).name()).contains ("WaveDisplay"))
                            wave = dynamic_cast<juce::FileDragAndDropTarget*> (child);
                        findWave (*child);
                    }
                };
                findWave (*page);
                const auto copy = file.getSiblingFile ("damaged.wav");
                const auto interested = written && file.copyFileTo (copy) && wave != nullptr && wave->isInterestedInFileDrag ({ copy.getFullPathName() });
                if (interested)
                    wave->filesDropped ({ copy.getFullPathName() }, 5, 5);
                offline.dispatchPendingMessages();
                const auto state = offline.getSong().channels[0].modelParams; // (empty while every setting is Helix's own)
                const auto at = (std::size_t) (wt::ext2Base + wt::ext2::userTable);
                check ("a damaged WAV dropped on Helix's wave display is refused",
                       interested && (state.size() <= at || state[at] == 0.0f));
                check ("a damaged WAV as a metronome sound: LYNX's own click", written && ! Metronome::loadSounds (folder)[0].fromFl);
                folder.deleteRecursively();
            }
            // Round 192d (JUCE fix 692): two WAVs that JUCE's reader never finished. One is cut off in its list of cue labels
            // (a copy that broke off): it plays, as it plays with the whole list. The other's loops claim 1.7 GB. Both have to
            // come back (before the fix this check never ends), and the files stay as they are.
            {
                juce::MemoryOutputStream wav;
                const auto start = [&wav] {
                    wav.reset();
                    wav.write ("RIFF", 4);
                    wav.writeInt (0x7ffffff0);
                    wav.write ("WAVEfmt ", 8);
                    wav.writeInt (16);
                    wav.writeShort (1); // whole numbers
                    wav.writeShort (1); // channels
                    wav.writeInt (44100);
                    wav.writeInt (88200);
                    wav.writeShort (2);
                    wav.writeShort (16);
                    wav.write ("data", 4);
                    wav.writeInt (8000);
                    for (int i = 0; i < 4000; ++i)
                        wav.writeShort ((short) (i * 7 % 20000 - 10000));
                };
                const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-cut-wav", {}, false);
                const auto plays = [&] (const char* name) {
                    const auto file = folder.getChildFile (name);
                    if (! file.create().wasOk() || ! file.replaceWithData (wav.getData(), wav.getDataSize()))
                        return false;
                    SampleLibrary library;
                    const auto sample = library.load (file.getFullPathName());
                    juce::MemoryBlock after;
                    return sample != nullptr && sample->frames() == 4000 && file.loadFileAsData (after) && after == wav.getMemoryBlock();
                };
                start();
                wav.write ("LIST", 4);
                wav.writeInt (400); // (more than the file holds)
                wav.write ("adtllabl", 8);
                wav.writeInt (10);
                wav.writeInt (1);
                wav.write ("Ver", 3);
                check ("a WAV cut off in its list of cue labels plays", plays ("cut.wav"));
                start();
                wav.write ("smpl", 4);
                wav.writeInt (0x6666733c);
                wav.writeRepeatedByte (0x53, 400);
                check ("a WAV whose loops claim 1.7 GB plays", plays ("loops.wav"));
                folder.deleteRecursively();
            }
            int handles = 0, inside = 0;
            std::set<juce::String> places;
            if (strip != nullptr)
                for (auto* child : strip->getChildren())
                    if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (child))
                        if (t->getTooltip() == tr ("Drag onto a knob to modulate it"))
                        {
                            ++handles;
                            inside += ! child->getBounds().isEmpty() && strip->getLocalBounds().contains (child->getBounds()) ? 1 : 0;
                            places.insert (child->getBounds().toString());
                        }
            check ("#396: 8 macro handles and 2 chaos handles, each laid out once inside the strip",
                   handles == wt::macroCount + wt::chaosCount && inside == handles && (int) places.size() == handles,
                   juce::String (handles) + " handles, " + juce::String (inside) + " inside, " + juce::String ((int) places.size()) + " places");
            helixcards::useNewPage (newPage);
        }
        return result;
    }
