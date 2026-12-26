    // Round 190sr (0.1.33 small bugs, QUEUE items 42, 43, 51, 52): issue #350 (Manage shortcuts' conflict row), issue #349 (a
    // cut audio clip's fades), item 43 (Settings › Files' FL Studio folder status without the path the box shows) and item 42
    // (the AppImage's "was updated" note). Included in the app class of Main.cpp; --smallbugs190srtest <report>, --selftest
    // "smallbugs190sr", --smallbugs190srshot <prefix> (pictures) and --smallbugs190srmake <folder> (#349's test projects).

    // #349: a sine of `hz` at `level`, `seconds` long, stereo 16-bit 44.1 kHz
    static bool writeSine190sr (const juce::File& file, double hz, float level, double seconds)
    {
        constexpr double rate = 44100.0;
        const auto frames = (int) (seconds * rate);
        juce::AudioBuffer<float> buffer (2, frames);
        for (int i = 0; i < frames; ++i)
        {
            const auto v = level * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * (double) i / rate);
            buffer.setSample (0, i, v);
            buffer.setSample (1, i, v);
        }
        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> out (file.createOutputStream().release());
        if (out == nullptr)
            return false;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (out.get(), rate, 2, 16, {}, 0));
        if (writer == nullptr)
            return false;
        out.release();
        return writer->writeFromAudioSampleBuffer (buffer, 0, frames);
    }

    // #349: FL's default song with one audio clip of `wav` on track 1 from bar 1 for 4 bars (120 BPM: 8 s), fades in / out of
    // a beat each (dragged: FL's manual bit), "Automatic crossfades" on
    static lynx::Song fadedClipSong190sr (const juce::File& wav)
    {
        using namespace lynx;
        auto s = Song::makeDefault();
        s.bpm = 120.0;
        s.autoCrossfades = true;
        s.playlist.clear();
        ChannelDef c;
        c.name = "Tone";
        c.instrument = InstrumentKind::audioClip;
        c.sampler.declickMode = audioClipDeclickMode;
        c.samplePath = wav.getFullPathName().toStdString();
        c.volume = audioClipUnityVolume;
        c.mixerTrack = 1;
        s.channels.push_back (c);
        Clip clip;
        clip.kind = ClipKind::audio;
        clip.channel = (int) s.channels.size() - 1;
        clip.track = 0;
        clip.start = 0;
        clip.length = (std::int64_t) 16 * ppq;
        clip.fadeIn = ppq;
        clip.fadeOut = ppq;
        clipops::setManualFade (clip, 0, true);
        clipops::setManualFade (clip, 1, true);
        clip.fadeIn = ppq; // (setManualFade keeps an existing fade; set again for clarity)
        clip.fadeOut = ppq;
        s.playlist.push_back (clip);
        clipops::updateCrossfades (s);
        return s;
    }

    // --smallbugs190srmake <folder>: #349's projects: tone.wav, 349-orig.lynx (the faded clip), 349-oldsplit.lynx (cut at bar
    // 2.5 as LYNX 0.1.32 cut it: both pieces kept both fades), 349-split.lynx (cut by this build's splitClip)
    bool runSmallBugs190srMake (const juce::File& folder)
    {
        using namespace lynx;
        folder.createDirectory();
        const auto wav = folder.getChildFile ("tone.wav");
        if (! writeSine190sr (wav, 220.0, 0.5f, 10.0))
            return false;
        const auto cutAt = (std::int64_t) 10 * ppq; // bar 3, beat 3 (5 s)
        auto orig = fadedClipSong190sr (wav);
        auto old = orig;
        {
            auto& left = old.playlist[0];
            Clip rest = left;
            const auto head = cutAt - left.start;
            left.length = head;
            rest.start = left.start + head;
            rest.offset = left.offset + head;
            rest.length -= head;
            old.playlist.push_back (rest);
            clipops::updateCrossfades (old);
        }
        auto now = orig;
        now.playlist.push_back (splitClip (now.playlist[0], cutAt));
        clipops::updateCrossfades (now);
        juce::String error;
        return ProjectFile::save (orig, folder.getChildFile ("349-orig.lynx"), error) && ProjectFile::save (old, folder.getChildFile ("349-oldsplit.lynx"), error)
               && ProjectFile::save (now, folder.getChildFile ("349-split.lynx"), error);
    }

    // --smallbugs190srflpinfo <in.flp> <out.txt>: #349, the audio clips of an .flp as LYNX imports them (FL's slice result)
    bool runSmallBugs190srFlpInfo (const juce::File& input, const juce::File& output)
    {
        using namespace lynx;
        AudioEngine loader (false);
        juce::String error, text;
        if (! loader.importFlpFile (input, error))
            return output.replaceWithText ("import failed: " + error + "\n");
        const auto& song = loader.getSong();
        text << "bpm " << song.bpm << " autoCrossfades " << (int) song.autoCrossfades << "\n";
        for (const auto& c : song.playlist)
            if (c.kind == ClipKind::audio)
                text << "clip track " << c.track << " start " << (juce::int64) c.start << " length " << (juce::int64) c.length << " offset " << (juce::int64) c.offset
                     << " frac " << c.offsetFraction << " fadeIn " << (juce::int64) c.fadeIn << " fadeOut " << (juce::int64) c.fadeOut << " tensions "
                     << c.fadeInTension << " / " << c.fadeOutTension << " linear " << (int) c.linearFades << " flags 0x" << juce::String::toHexString ((int) c.flFadeFlags)
                     << " declick in " << clipops::declickChoice (c, 0) << " out " << clipops::declickChoice (c, 1) << " manual " << (int) clipops::manualFade (c, 0)
                     << (int) clipops::manualFade (c, 1) << " xfade " << (juce::int64) c.crossfadeIn << " / " << (juce::int64) c.crossfadeOut << "\n";
        return output.replaceWithText (text);
    }

    juce::String smallBugs190srCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto button = [] (juce::Component& root, const juce::String& text) -> juce::TextButton* {
            std::function<juce::TextButton* (juce::Component&)> find = [&] (juce::Component& c) -> juce::TextButton* {
                for (auto* child : c.getChildren())
                {
                    if (auto* b = dynamic_cast<juce::TextButton*> (child); b != nullptr && b->getButtonText() == text)
                        return b;
                    if (auto* inner = find (*child))
                        return inner;
                }
                return nullptr;
            };
            return find (root);
        };

        // ---- #350: Manage shortcuts, a key conflict: "Assign anyway" / "Cancel" as tall as the other buttons
        for (const auto height : { 620, 520, 440 }) // (the window's size, and smaller: a 150 % screen of 720 px)
        {
            auto panel = makeShortcutManagerPanel (false);
            panel->setSize (860, height);
            const auto shown = showShortcutConflictForCheck (*panel);
            auto* assign = button (*panel, tr ("Assign anyway"));
            auto* cancel = button (*panel, tr ("Cancel"));
            auto* add = button (*panel, tr ("Add shortcut"));
            const auto inside = [&] (juce::Component* b) { return b != nullptr && panel->getLocalBounds().contains (b->getBounds()); };
            const auto tall = [&] (juce::Component* b) { return b != nullptr && add != nullptr && b->getHeight() >= add->getHeight() && b->getHeight() >= 24; };
            check ("350 a conflict shows Assign anyway and Cancel (" + juce::String (height) + " px)", shown && assign != nullptr && cancel != nullptr && assign->isVisible() && cancel->isVisible());
            check ("350 both as tall as Add shortcut, inside the panel (" + juce::String (height) + " px)",
                   tall (assign) && tall (cancel) && inside (assign) && inside (cancel),
                   assign != nullptr && cancel != nullptr && add != nullptr ? assign->getBounds().toString() + " / " + cancel->getBounds().toString() + " / " + add->getBounds().toString() : juce::String ("missing"));
            check ("350 under the button row, not over it (" + juce::String (height) + " px)",
                   assign != nullptr && cancel != nullptr && add != nullptr && assign->getY() >= add->getBottom() && cancel->getY() >= add->getBottom());
        }

        // ---- #349: a cut audio clip: the left piece keeps the fade-in, the right one the fade-out
        {
            const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190sr-tone.wav");
            auto song = fadedClipSong190sr (wav);
            const auto cutAt = (std::int64_t) 10 * ppq;
            auto& left = song.playlist[0];
            const auto right = splitClip (left, cutAt);
            check ("349 splitClip: the left piece keeps its fade-in, none at the cut", left.fadeIn == ppq && left.effectiveFadeOut() == 0,
                   juce::String (left.fadeIn) + " / " + juce::String (left.fadeOut));
            check ("349 splitClip: the right piece keeps its fade-out, none at the cut", right.fadeOut == ppq && right.effectiveFadeIn() == 0,
                   juce::String (right.fadeIn) + " / " + juce::String (right.fadeOut));
            check ("349 the cut's sides are not manual fades", ! clipops::manualFade (left, 1) && ! clipops::manualFade (right, 0) && clipops::manualFade (left, 0) && clipops::manualFade (right, 1));
        }
        {
            // the Knife through the Playlist (FL look)
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190sr-tone.wav");
            engine.setSong (fadedClipSong190sr (wav));
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 500);
            playlist.setVisible (true);
            playlist.setViewForSnapshot (240.0, 0, 0);
            playlist.setToolForSnapshot (EditTool::knife);
            const auto r = playlist.clipBoundsForSnapshot (0);
            const auto x = r.getX() + r.getWidth() * 10 / 16;
            const auto mouse = [&playlist] (juce::Point<int> p) {
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto t = juce::Time::getCurrentTime();
                return juce::MouseEvent (source, p.toFloat(), juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &playlist, &playlist, t, p.toFloat(), t, 1, false);
            };
            playlist.mouseDown (mouse ({ x, r.getY() + 3 }));
            playlist.mouseDrag (mouse ({ x, r.getBottom() - 3 }));
            playlist.mouseUp (mouse ({ x, r.getBottom() - 3 }));
            const auto& clips = engine.getSong().playlist;
            const Clip* a = nullptr;
            const Clip* b = nullptr;
            for (const auto& c : clips)
                (c.start == 0 ? a : b) = &c;
            check ("349 the Knife cut the clip in two", clips.size() == 2 && a != nullptr && b != nullptr, juce::String ((int) clips.size()));
            if (a != nullptr && b != nullptr)
            {
                check ("349 Knife: left keeps the fade-in, right the fade-out", a->fadeIn == ppq && b->fadeOut == ppq);
                check ("349 Knife: no fade at the cut, both sides joined seamlessly (FL 2026's Slice tool)", a->effectiveFadeOut() == 0 && b->effectiveFadeIn() == 0
                       && clipops::declickChoice (*a, 1) == clipops::declickJoined && clipops::declickChoice (*b, 0) == clipops::declickJoined,
                       juce::String (a->effectiveFadeOut()) + " / " + juce::String (b->effectiveFadeIn()));
                check ("349 Knife: the pieces touch and continue the audio", a->end() == b->start && b->offset == a->offset + a->length);
            }
        }

        // ---- item 43: the FL Studio folder status leaves out the path the box shows
        {
            AudioEngine engine (false);
            auto panel = makeSettingsPanel (engine, SettingsPage::files, false, {});
            panel->setSize (720, 700);
            settingsShowPageForSnapshot (*panel, SettingsPage::files);
            juce::String status;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* l = dynamic_cast<juce::Label*> (child); l != nullptr && l->getText().contains ("26.1"))
                        status = l->getText();
                    walk (*child);
                }
            };
            walk (*panel);
            check ("43 the status says the version found", status.contains (tr ("FL Studio {0} found.", { "26.1" })), status.replace ("\n", " | "));
            check ("43 and not the path the box shows", status.isNotEmpty() && ! status.contains ("/mnt/windows"), status.replace ("\n", " | "));
        }

        // ---- item 42: the AppImage's note (the bar after the restart is checked headless by round 190sr's script)
        {
            update::AppImageNote note;
            note.version = "0.1.34-alpha";
            note.from = "0.1.33";
            note.oldCopy = "/home/u/Apps/LYNX 0.1.33-alpha-x86_64.AppImage";
            const auto back = update::parseAppImageNote (update::formatAppImageNote (note));
            check ("42 the note reads back", back.version == note.version && back.from == note.from && back.oldCopy == note.oldCopy && ! back.rollback);
            check ("42 the new version shows the bar, the old one keeps the note, others drop it",
                   update::appImageNoteUse (note, update::parseVersion ("0.1.34")) == update::AppImageNoteUse::show
                       && update::appImageNoteUse (note, update::parseVersion ("0.1.33-alpha")) == update::AppImageNoteUse::keep
                       && update::appImageNoteUse (note, update::parseVersion ("0.1.35")) == update::AppImageNoteUse::drop);
            check ("42 the old copy: .old when the new one took its place, the old file when it lies elsewhere",
                   update::appImageOldCopy (true, "/a/LYNX.AppImage", "/a/LYNX.AppImage") == "/a/LYNX.AppImage.old"
                       && update::appImageOldCopy (false, "/a/LYNX.AppImage", "/a/LYNX-0.1.34-alpha-x86_64.AppImage") == "/a/LYNX.AppImage"
                       && update::appImageOldCopy (false, {}, "/a/x.AppImage").empty());
        }
        return result;
    }

    // --smallbugs190srshot <prefix>: the pictures of round 190sr at 100 % and 150 %
    bool runSmallBugs190srShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto both = [&prefix] (juce::Component& c, const juce::String& name) {
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
        };
        // #350
        {
            auto panel = makeShortcutManagerPanel (false);
            panel->setSize (860, 620);
            showShortcutConflictForCheck (*panel);
            both (*panel, "350-conflict");
        }
        // #349: the clip, cut by the Knife at bar 3 beat 3
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            const auto folder = juce::File (prefix).getParentDirectory();
            const auto wav = folder.getChildFile ("tone.wav");
            if (! wav.existsAsFile())
                writeSine190sr (wav, 220.0, 0.5f, 10.0);
            for (const auto cut : { false, true })
            {
                AudioEngine engine (false);
                auto song = fadedClipSong190sr (wav);
                if (cut)
                    song.playlist.push_back (splitClip (song.playlist[0], (std::int64_t) 10 * ppq));
                clipops::updateCrossfades (song);
                engine.setSong (song);
                PlaylistComponent playlist (engine);
                playlist.setBounds (0, 0, 1300, 260);
                playlist.setVisible (true);
                playlist.setViewForSnapshot (240.0, 0, 0);
                engine.dispatchPendingMessages();
                both (playlist, cut ? "349-cut" : "349-before");
            }
        }
        // item 42: the bar after an AppImage update with its old copy
        {
            updater::UpdateBar bar;
            bar.setSize (1100, updater::UpdateBar::height);
            bar.showForSnapshot (6);
            both (bar, "42-updated-bar");
        }
        return true;
    }
