    // Round 190ya (issue #289: the N-channel Master, 5.1 / 7.1 beds, the fold-down, the Surround Panner). Included in the app
    // class of Main.cpp; --round190yatest <report> [<shot prefix>] and --selftest "round190ya". No audio device, no network.
    //  1. the Master's output menu has "Master channels (LYNX)" (Stereo / 5.1 / 7.1 / 7.1.4 + the fold switch); a 5.1 Master
    //     shows its channel panel right of the Master (one well per channel, its labels), none while stereo; levels fed
    //     to the meter bank light the wells; shots at 100 % and 150 %;
    //  2. the mixer track menu's "Surround bed (LYNX)": 5.1 on six selected inserts names / colours / routes them and adds
    //     the VCA, as ONE undo step; an insert's output menu offers "To Master channel (LYNX)";
    //  3. the export: "Master channels" writes a 6-channel WAV with the 5.1 mask (0x60F), a sine routed to C lands in the
    //     file's channel 3 alone; the stereo export of the same song is its ITU-R BS.775 fold-down; a project without the
    //     setting exports the same samples as before (the stereo path untouched);
    //  4. the Surround Panner's editor builds and paints at 100 % and 150 % (the ring); shots;
    //  5. the new texts are translated in every language.
    juce::String round190yaCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
        juce::ignoreUnused (check, shots);
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (30);
        };
        const auto both = [&shots] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
            if (shots.isEmpty())
                return;
            area = area.getIntersection (c.getLocalBounds());
            if (area.isEmpty())
                return;
            savePng (c.createComponentSnapshot (area, true, 1.0f), shots + "-" + name + ".png");
            savePng (c.createComponentSnapshot (area, true, 1.5f), shots + "-" + name + "@150.png");
        };
        const auto menuTexts = [] (const juce::PopupMenu& menu) {
            juce::StringArray texts;
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                texts.add (it.getItem().text.upToFirstOccurrenceOf ("\t", false, false));
            return texts;
        };
        const bool hadLook = &juce::LookAndFeel::getDefaultLookAndFeel() == &lookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);

        // a song: a synth channel on insert 1 (a held A3 for two bars), inserts 1..8
        const auto makeSong = [] {
            auto s = Song::makeDefault();
            s.bpm = 120.0;
            s.mode = PlayMode::song;
            s.mixer = Song::defaultMixer (8);
            s.channels.clear();
            ChannelDef ch;
            ch.instrument = InstrumentKind::synth;
            ch.mixerTrack = 1;
            ch.name = "Centre";
            s.channels.push_back (ch);
            s.patterns.clear();
            s.patterns.emplace_back();
            Note n;
            n.channel = 0;
            n.key = 57;
            n.start = 0;
            n.length = 4 * ppq;
            s.patterns[0].notes.push_back (n);
            Clip clip;
            clip.kind = ClipKind::pattern;
            clip.pattern = 0;
            clip.length = 4 * ppq;
            s.playlist = { clip };
            s.automations.clear();
            return s;
        };

        AudioEngine eng (false);
        eng.setSong (makeSong());
        eng.dispatchPendingMessages();
        MainComponent mainUi (eng, false);
        mainUi.setSize (1600, 900);
        mainUi.setVisible (true);
        mainUi.setLayoutStyle (layoutstyle::Style::pattern, false);
        mainUi.showPanelsForSnapshot ({ workspace::Panel::mixer });
        mainUi.resized();
        settle (60);
        auto& mixer = mainUi.getMixerForSnapshot();
        auto& strips = mixer.getStripsForSnapshot();

        // ---- 1. the Master's channels
        {
            juce::PopupMenu items;
            mixeroutput::addMasterChannelsItems (items, eng);
            const auto texts = menuTexts (items);
            check ("the Master's output menu: Stereo / 5.1 / 7.1 / 7.1.4 and the fold switch",
                   texts.contains (tr ("Stereo")) && texts.joinIntoString ("|").contains ("5.1") && texts.joinIntoString ("|").contains ("7.1.4")
                       && texts.contains (tr ("Fold down to stereo for monitoring")),
                   texts.joinIntoString ("|"));
            check ("stereo: no channel panel", strips.bedArea().isEmpty());
            eng.setMasterChannels (6);
            settle (60);
            mixer.resized();
            settle (60);
            const auto bed = strips.bedArea();
            check ("5.1: the channel panel sits right of the Master, six wells", ! bed.isEmpty() && strips.bedWellArea().getWidth() == 6 * 11 - 2, bed.toString());
            float peaks[surround::maxChannels] { 0.8f, 0.8f, 0.5f, 0.2f, 0.3f, 0.3f };
            eng.getMeters().accumulateBed (6, peaks);
            check ("the meter bank holds each channel's peak", std::abs (eng.getMeters().takeBedPeak (2) - 0.5f) < 1e-6f && eng.getMeters().takeBedPeak (2) == 0.0f);
            strips.setBedLevelsForSnapshot (peaks, 6);
            settle (30);
            both (strips, bed.expanded (160, 0).withTop (0).withBottom (strips.getHeight()), "master-5.1");
            check ("the channel panel's caption names the layout", mixeroutput::layoutText (6) == "5.1" && mixeroutput::badge (eng, 0).isEmpty());
        }

        // ---- 2. the helper and an insert's route
        {
            const auto menu = mixeroutput::surroundBedMenu (eng, 2, { 2, 3, 4, 5, 6, 7 });
            check ("the Surround bed menu offers 5.1 / 7.1 / 7.1.4", menuTexts (menu).size() >= 3, menuTexts (menu).joinIntoString ("|"));
            const auto undoBefore = eng.getHistoryPosition();
            eng.setupSurroundBed ({ 2, 3, 4, 5, 6, 7 }, 6);
            settle (30);
            const auto& s = eng.getSong();
            check ("5.1 bed: L R C LFE Ls Rs on inserts 2..7, routed to Master channels 1..6",
                   s.mixer[2].name == "L" && s.mixer[5].name == "LFE" && s.mixer[7].name == "Rs" && s.mixer[2].masterChannel == 0 && s.mixer[7].masterChannel == 5);
            check ("... and a VCA for the bed", ! s.vcas.empty() && s.vcas.back().members.size() == 6);
            check ("... as one undo step", eng.getHistoryPosition() == undoBefore + 1, juce::String (undoBefore) + " -> " + juce::String (eng.getHistoryPosition()));
            check ("the strip badge shows the Master channel", mixeroutput::badge (eng, 4).contains ("C"), mixeroutput::badge (eng, 4));
            const auto route = menuTexts (mixeroutput::masterChannelMenu (eng, 1));
            check ("an insert's To Master channel menu: the pair first, then the channels", route.size() > 6 && route[0] == tr ("The Master's pair (default)"),
                   route.joinIntoString ("|"));
            mixer.resized();
            settle (60);
            float peaks[surround::maxChannels] { 0.7f, 0.7f, 0.6f, 0.25f, 0.4f, 0.4f };
            strips.setBedLevelsForSnapshot (peaks, 6);
            settle (30);
            both (strips, juce::Rectangle<int> (0, 0, juce::jmin (strips.getWidth(), strips.bedArea().getRight() + 8 * 72), strips.getHeight()), "bed-strips");
            closeModals();
        }

        // ---- 3. the export
        {
            const auto render = [] (const Song& song, exportopts::Channels channels, juce::String& error, std::uint32_t* mask = nullptr) {
                exportopts::Options o;
                o.channels = channels;
                o.wavBits = 32;
                o.tail = exportopts::TailMode::cut;
                const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx190ya-" + juce::String (juce::Random::getSystemRandom().nextInt()) + ".wav");
                juce::AudioBuffer<float> buffer;
                ExportJob job (song, o, file);
                if (job.run ([] (double) { return true; }, error))
                {
                    if (mask != nullptr) // the fmt chunk's dwChannelMask (WAVE_FORMAT_EXTENSIBLE: offset 20 of the chunk's data)
                    {
                        juce::MemoryBlock bytes;
                        file.loadFileAsData (bytes);
                        const auto* d = static_cast<const std::uint8_t*> (bytes.getData());
                        for (size_t i = 12; i + 8 <= bytes.getSize();)
                        {
                            const auto size = (size_t) juce::ByteOrder::littleEndianInt (d + i + 4);
                            if (std::memcmp (d + i, "fmt ", 4) == 0 && size >= 24 && i + 8 + 24 <= bytes.getSize())
                            {
                                *mask = (std::uint32_t) juce::ByteOrder::littleEndianInt (d + i + 8 + 20);
                                break;
                            }
                            i += 8 + size + (size & 1);
                        }
                    }
                    juce::AudioFormatManager formats;
                    formats.registerBasicFormats();
                    if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file)); reader != nullptr)
                    {
                        buffer.setSize ((int) reader->numChannels, (int) reader->lengthInSamples);
                        reader->read (&buffer, 0, buffer.getNumSamples(), 0, true, true);
                    }
                }
                file.deleteFile();
                return buffer;
            };
            auto s = makeSong();
            const auto plainBefore = [&] {
                juce::String e;
                return render (s, exportopts::Channels::stereo, e);
            }();
            s.masterChannels = 6;
            s.mixer[1].masterChannel = 2; // C
            juce::String error;
            std::uint32_t mask = 0;
            const auto six = render (s, exportopts::Channels::masterChannels, error, &mask);
            const auto rms = [&six] (int ch) { return ch < six.getNumChannels() ? six.getRMSLevel (ch, 0, six.getNumSamples()) : -1.0f; };
            check ("Master channels: a 6-channel WAV with the 5.1 mask", six.getNumChannels() == 6 && mask == 0x60Fu,
                   error + " " + juce::String (six.getNumChannels()) + " mask 0x" + juce::String::toHexString ((int) mask));
            check ("the synth routed to C is in channel 3 alone", rms (2) > 0.01f && rms (0) < 1e-6f && rms (1) < 1e-6f && rms (3) < 1e-6f && rms (5) < 1e-6f,
                   juce::String (rms (0), 4) + " " + juce::String (rms (2), 4));
            const auto folded = render (s, exportopts::Channels::stereo, error);
            bool foldOk = folded.getNumChannels() == 2 && folded.getNumSamples() == six.getNumSamples();
            for (int i = 0; foldOk && i < folded.getNumSamples(); i += 7)
                foldOk = std::abs (folded.getSample (0, i) - 0.70710678f * six.getSample (2, i)) < 1e-5f && std::abs (folded.getSample (1, i) - folded.getSample (0, i)) < 1e-6f;
            check ("the stereo export is the ITU-R BS.775 fold-down (C at -3 dB on both sides)", foldOk);
            auto plain = makeSong();
            juce::String e2;
            const auto plainAgain = render (plain, exportopts::Channels::stereo, e2);
            bool same = plainAgain.getNumChannels() == 2 && plainAgain.getNumSamples() == plainBefore.getNumSamples();
            for (int ch = 0; same && ch < 2; ++ch)
                same = std::memcmp (plainAgain.getReadPointer (ch), plainBefore.getReadPointer (ch), sizeof (float) * (size_t) plainAgain.getNumSamples()) == 0;
            check ("a song without the setting exports the same samples", same);
        }

        // ---- 3b. the project file and the copy for an older LYNX
        {
            const auto plainJson = ProjectFile::toJson (Song::makeDefault(), false);
            check ("nothing new in a project without the setting", ! plainJson.contains ("masterChannel") && ! plainJson.contains ("masterFoldDown")
                                                                       && ! plainJson.contains ("surroundPanner"));
            auto song = makeSong();
            song.masterChannels = 8;
            song.masterFoldDown = true;
            song.mixer[2].masterChannel = 6;
            song.mixer[2].masterMode = OutputMode::monoRight;
            song.mixer[3].masterChannel = 4;
            song.mixer[3].masterMode = OutputMode::stereo;
            auto panner = makeEffectSlot (EffectKind::surroundPanner);
            panner.params[surround::panner::azimuth] = 0.25f;
            song.mixer[1].effects = { panner };
            juce::String error;
            const auto back = ProjectFile::fromJson (ProjectFile::toJson (song, false), error);
            check ("the layout, the fold switch, the routes and the panner are saved and read back",
                   back.has_value() && back->masterChannels == 8 && back->masterFoldDown && back->mixer[2].masterChannel == 6
                       && back->mixer[2].masterMode == OutputMode::monoRight && back->mixer[3].masterChannel == 4
                       && back->mixer[3].masterMode == OutputMode::stereo && back->mixer[1].masterChannel == -1
                       && back->mixer[1].effects.size() == 1 && back->mixer[1].effects[0].kind == EffectKind::surroundPanner
                       && back->mixer[1].effects[0].params[surround::panner::azimuth] == 0.25f,
                   error);
            auto odd = juce::JSON::parse (ProjectFile::toJson (song, false));
            odd.getDynamicObject()->setProperty ("masterChannels", 5);
            const auto oddBack = ProjectFile::fromJson (juce::JSON::toString (odd), error);
            check ("an odd channel count reads as stereo", oddBack.has_value() && oddBack->masterChannels == 2);
            const auto copy = olderlynx::forRelease (song, "0.1.33");
            const auto parsed = juce::JSON::parse (copy.json);
            int lines = 0;
            for (const auto& l : copy.lost)
                if (juce::String (l.text).contains ("Surround Panner") || juce::String (l.text).contains ("Master's channels"))
                    ++lines;
            check ("a copy for an older LYNX: the keys go, the panner is a switched-off Utility in its slot, two lines",
                   copy.ok && ! copy.json.contains ("masterChannel") && ! copy.json.contains ("masterFoldDown") && ! copy.json.contains ("surroundPanner")
                       && parsed["mixer"][1]["effects"].size() == 1 && parsed["mixer"][1]["effects"][0]["kind"].toString() == "utility" && lines == 2,
                   juce::String ((int) copy.lost.size()) + " lines");
            const auto plainCopy = olderlynx::forRelease (makeSong(), "0.1.33");
            check ("... and none for a song without it", plainCopy.ok && plainCopy.lost.empty(), juce::String ((int) plainCopy.lost.size()));
        }

        // ---- 4. the Surround Panner's editor
        {
            eng.editSong ([] (Song& s) { s.mixer[1].effects.clear(); s.mixer[1].effects.push_back (makeEffectSlot (EffectKind::surroundPanner)); });
            for (const auto scale : { 1.0f, 1.5f })
            {
                auto editor = makeNativeEffectEditor (eng, 1, 0, scale, 0);
                check ("the panner's editor builds at " + juce::String ((int) (scale * 100)) + " %", editor != nullptr && editor->getWidth() >= (int) (400 * scale));
                if (editor == nullptr)
                    continue;
                const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
                check ("... and paints", image.isValid());
                if (shots.isNotEmpty())
                    savePng (image, shots + "-panner" + (scale > 1.0f ? "@150" : "") + ".png");
            }
        }

        // ---- 5. translations
        {
            const auto before = i18n::current();
            juce::StringArray untranslated;
            const char* keys[] = { "Master channels (LYNX)", "Fold down to stereo for monitoring", "To Master channel (LYNX)",
                                   "The Master's pair (default)", "Surround bed (LYNX)", "Master channels, 5.1 / 7.1 / 7.1.4 (LYNX)",
                                   "Folded to stereo", "Azimuth", "Spread", "Send to",
                                   "The Surround Panner is not in this release: it becomes a switched-off Utility in its slot, and its automation does nothing ({0})" };
            for (const auto& language : i18n::languages())
            {
                const juce::String lang (language.id);
                if (lang == "en")
                    continue;
                i18n::apply (lang);
                for (const auto* key : keys)
                    if (tr (key) == juce::String (key))
                        untranslated.add (lang + ": " + key);
            }
            i18n::apply (before);
            check ("the new texts are translated in every language", untranslated.isEmpty(), untranslated.joinIntoString ("; "));
        }

        closeModals();
        layoutstyle::setCurrent (layoutBefore);
        if (! hadLook)
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return result;
#endif
    }
