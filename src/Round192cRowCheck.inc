    // Round 192c: the Channel rack's "+ add channel" row and its step lights stay in view, as FL's bottom panel does. While
    // the row is below the view it stands at the view's lower edge: the same picture as in its own place, the same hint, the
    // same drops; a selected channel never ends up behind it. A rack whose rows all fit paints as it does on its own.
    // --round192crowtest <report> [folder for pictures] runs it alone; --selftest runs it too.
    juce::String round192cRowCheck (juce::String& log, const juce::File& pictures = {})
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
        const auto songOf = [] (int channels, int steps) {
            Song song;
            song.mixer = Song::defaultMixer (2);
            for (int c = 0; c < channels; ++c)
            {
                song.channels.emplace_back();
                song.channels.back().instrument = InstrumentKind::kick;
                song.channels.back().name = "Channel " + std::to_string (c + 1);
            }
            song.patterns.emplace_back();
            song.patterns.front().lengthTicks = steps * ticksPerStep;
            song.mode = PlayMode::pattern;
            return song;
        };
        struct Rack
        {
            Rack (Song song, int width, int height) : engine (false)
            {
                engine.setSong (std::move (song));
                engine.dispatchPendingMessages();
                rack = std::make_unique<ChannelRackComponent> (engine);
                view = std::make_unique<ChannelRackViewport> (*rack);
                view->setViewedComponent (rack.get(), false);
                view->setScrollBarsShown (true, true);
                view->setSize (width, height);
                rack->updateSize();
            }
            void settle()
            {
                engine.dispatchPendingMessages();
                rack->updateSize();
            }
            int count() const { return (int) engine.getSong().channels.size(); }
            int rowHeight() const { return rack->rowTopForSnapshot (1) - rack->rowTopForSnapshot (0); }
            int height() const { return view->getMaximumVisibleHeight(); }
            int top (int row) const { return rack->rowTopForSnapshot (row) + rack->getY(); } // in the view
            bool ownRowShows() const { return top (count()) + rowHeight() <= height(); }
            bool clear (int row) const { return top (row) >= 0 && top (row) + rowHeight() <= height() - (ownRowShows() ? 0 : rowHeight()); }
            juce::Image picture() const
            {
                juce::Image image (juce::Image::ARGB, view->getMaximumVisibleWidth(), height(), true, juce::SoftwareImageType());
                juce::Graphics g (image);
                view->paintEntireComponent (g, true);
                return image;
            }
            // what the rack paints when no view cuts it, moved to where the view shows it
            juce::Image alone() const
            {
                juce::Image image (juce::Image::ARGB, view->getMaximumVisibleWidth(), height(), true, juce::SoftwareImageType());
                juce::Graphics g (image);
                const auto x = rack->getX(), y = rack->getY();
                g.addTransform (juce::AffineTransform::translation ((float) x, (float) y));
                g.reduceClipRegion (rack->getLocalBounds()); // (as the view: nothing beside or below the rack)
                view->setViewedComponent (nullptr, false);
                rack->setTopLeftPosition (x, y); // (the names' column stands at the view's left edge)
                rack->paintEntireComponent (g, true);
                view->setViewedComponent (rack.get(), false);
                view->setViewPosition (-x, -y);
                return image;
            }
            juce::String hint (int x, int y) const { return rack->hintAt (rack->getLocalPoint (view.get(), juce::Point<int> (x, y))).text; }
            AudioEngine engine;
            std::unique_ptr<ChannelRackComponent> rack;
            std::unique_ptr<ChannelRackViewport> view;
        };
        // how many pixels differ in `rows` lines from line `a` of one picture and `b` of the other
        const auto differ = [] (const juce::Image& one, int a, const juce::Image& two, int b, int rows) {
            const juce::Image::BitmapData p (one, juce::Image::BitmapData::readOnly), q (two, juce::Image::BitmapData::readOnly);
            int n = 0;
            for (int y = 0; y < rows; ++y)
                for (int x = 0; x < juce::jmin (one.getWidth(), two.getWidth()); ++x)
                    n += p.getPixelColour (x, a + y).withAlpha (1.0f) != q.getPixelColour (x, b + y).withAlpha (1.0f) ? 1 : 0;
            return n;
        };
        const auto save = [&pictures] (const juce::Image& image, const juce::String& name) {
            if (pictures == juce::File())
                return;
            pictures.createDirectory();
            const auto file = pictures.getChildFile (name + ".png");
            file.deleteFile();
            if (auto out = file.createOutputStream())
                juce::PNGImageFormat().writeImageToStream (image, *out);
        };
        constexpr int width = 610, height = 500;

        // ---- a rack whose rows all fit
        for (const auto channels : { 1, 5, 12 })
        {
            Rack r (songOf (channels, 16), width, height);
            const auto now = r.picture();
            save (now, "rack-" + juce::String (channels));
            const auto n = differ (now, 0, r.alone(), 0, now.getHeight());
            check (juce::String (channels) + " channels, all in view: painted as the rack alone", n == 0 && r.ownRowShows(), juce::String (n) + " pixels differ");
        }

        // ---- 40 channels: the row at the lower edge is the row at the end of the list
        for (const auto sideways : { 0, 200 })
        {
            Rack r (songOf (40, sideways > 0 ? 64 : 16), width, height);
            const auto h = r.rowHeight();
            r.view->setViewPosition (sideways, 0);
            const auto top = r.picture();
            const auto above = r.height() - h;
            const auto rows = differ (top, 0, r.alone(), 0, above);
            r.view->setViewPosition (sideways, 1 << 20);
            const auto end = r.picture();
            const auto endTop = r.top (r.count());
            const auto name = "40 channels" + juce::String (sideways > 0 ? ", scrolled sideways" : "");
            save (top, "rack-40" + juce::String (sideways > 0 ? "-sideways" : ""));
            save (end, "rack-40" + juce::String (sideways > 0 ? "-sideways" : "") + "-end");
            // (its first line is the edge drawn over the channels behind it)
            const auto n = differ (top, above + 1, end, r.top (r.count()) + 1, h - 1);
            check (name + ": the add row stands at the lower edge", n == 0, juce::String (n) + " pixels differ from the row at the end of the list");
            check (name + ": the rows above it are as they were", rows == 0, juce::String (rows) + " pixels differ");
            const auto m = differ (end, 0, r.alone(), 0, end.getHeight());
            check (name + ", at the end: painted as the rack alone", m == 0 && r.ownRowShows(), juce::String (m) + " pixels differ");
            // a place between: the rows move under it
            r.view->setViewPosition (sideways, 317);
            const auto between = r.picture();
            const auto k = differ (between, above + 1, end, endTop + 1, h - 1) + differ (between, 0, r.alone(), 0, above);
            check (name + ", 317 px down: the add row there too", k == 0, juce::String (k) + " pixels differ");
        }

        // ---- the mouse: the hint, a drop
        {
            Rack r (songOf (40, 16), width, height);
            const auto h = r.rowHeight(), x = 190;
            r.view->setViewPosition (0, 1 << 20);
            const auto add = r.hint (x, r.top (r.count()) + h / 2);
            r.view->setViewPosition (0, 0);
            const auto there = r.hint (x, r.height() - h / 2), over = r.hint (x, r.height() - h - 2);
            const auto seen = (r.height() - h - 2 - r.top (0)) / h;
            check ("the hint over the row at the lower edge is the add row's", add.isNotEmpty() && there == add, there.quoted() + ", not " + add.quoted());
            check ("the hint just above it is the channel's seen there", over.contains ("Channel " + juce::String (seen + 1)), over.quoted());

            const juce::TemporaryFile temp (".wav");
            {
                auto out = std::make_unique<juce::FileOutputStream> (temp.getFile());
                juce::AudioBuffer<float> sound (1, 4410);
                sound.clear();
                juce::WavAudioFormat format;
                if (out->openedOk())
                    if (const std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (out.get(), 44100.0, 1, 16, {}, 0)); writer != nullptr)
                    {
                        out.release(); // (the writer's now)
                        writer->writeFromAudioSampleBuffer (sound, 0, sound.getNumSamples());
                    }
            }
            const auto path = temp.getFile().getFullPathName();
            const auto using_ = [&r, &path] { // the channels that play the file
                juce::StringArray rows;
                for (int c = 0; c < r.count(); ++c)
                    if (lynx::utf8text::toJuce (r.engine.getSong().channels[(std::size_t) c].samplePath) == path)
                        rows.add (juce::String (c + 1));
                return rows.joinIntoString (",");
            };
            r.view->filesDropped ({ path }, x, r.height() - h - 2);
            r.settle();
            closeChannelSettings();
            check ("a sample dropped just above it goes to the channel seen there", r.count() == 40 && using_() == juce::String (seen + 1),
                   juce::String (r.count()) + " channels, the sample in " + using_());
            r.view->setViewPosition (0, 0);
            r.view->filesDropped ({ path }, x, r.height() - h / 2);
            r.settle();
            closeChannelSettings();
            check ("a sample dropped on it makes a new channel, and that one is in view", r.count() == 41 && using_().endsWith (",41") && r.clear (40),
                   juce::String (r.count()) + " channels, the sample in " + using_() + ", the new one at " + juce::String (r.top (40)));
        }

        // ---- a selected channel is never behind it
        {
            Rack r (songOf (40, 16), width, height);
            const auto h = r.rowHeight();
            r.engine.setSelectedChannel (0);
            r.settle();
            juce::StringArray hidden;
            for (int i = 0; i < 39; ++i)
            {
                r.rack->selectRelative (1, false);
                r.settle();
                if (! r.clear (r.engine.getSelectedChannel()))
                    hidden.add ("down " + juce::String (r.engine.getSelectedChannel() + 1));
            }
            check ("the arrow keys down the whole list", hidden.isEmpty() && r.engine.getSelectedChannel() == 39, hidden.joinIntoString (", "));
            hidden.clear();
            for (int i = 0; i < 39; ++i)
            {
                r.rack->selectRelative (-1, false);
                r.settle();
                if (! r.clear (r.engine.getSelectedChannel()))
                    hidden.add ("up " + juce::String (r.engine.getSelectedChannel() + 1));
            }
            check ("... and up again", hidden.isEmpty() && r.engine.getSelectedChannel() == 0, hidden.joinIntoString (", "));
            hidden.clear();
            for (int i = 0; i < 39; ++i)
            {
                r.rack->moveSelected (1);
                r.settle();
                if (! r.clear (r.engine.getSelectedChannel()))
                    hidden.add (juce::String (r.engine.getSelectedChannel() + 1));
            }
            check ("a channel moved down the whole list", hidden.isEmpty() && r.engine.getSelectedChannel() == 39, hidden.joinIntoString (", "));

            hidden.clear();
            for (int down = 0; down < 2 * h; down += 7) // selected elsewhere: whatever row is behind the add row, or cut by it
            {
                r.engine.setSelectedChannel (0);
                r.settle();
                r.view->setViewPosition (0, down);
                const auto edge = r.height() - h;
                for (int row = 1; row < r.count(); ++row)
                    if (r.top (row) + h > edge && r.top (row) < r.height())
                    {
                        r.engine.setSelectedChannel (row);
                        r.settle();
                        if (! r.clear (row))
                            hidden.add (juce::String (row + 1) + " at " + juce::String (down));
                        r.engine.setSelectedChannel (0);
                        r.settle();
                        r.view->setViewPosition (0, down);
                    }
            }
            check ("a channel behind it, selected in another window, comes up", hidden.isEmpty(), hidden.joinIntoString (", "));
            r.view->setViewPosition (0, 0);
            ChannelDef c;
            c.instrument = InstrumentKind::kick;
            const auto made = r.rack->addChannel (c, false);
            r.settle();
            check ("a new channel is in view", made == 40 && r.clear (made), "channel " + juce::String (made + 1) + " at " + juce::String (made >= 0 ? r.top (made) : -1));
        }

        // ---- a rack two rows high keeps them
        {
            Rack r (songOf (40, 16), width, 80);
            const auto n = differ (r.picture(), 0, r.alone(), 0, r.height());
            check ("a rack two rows high shows its channels", n == 0, juce::String (n) + " pixels differ");
        }

        // ---- what a step's light costs: the column of one step repainted, the add row in it
        {
            Rack r (songOf (40, 16), width, height);
            juce::Image image (juce::Image::ARGB, width, height, true, juce::SoftwareImageType());
            const auto run = [&] (int y) {
                r.view->setViewPosition (0, y);
                const auto from = juce::Time::getHighResolutionTicks();
                for (int i = 0; i < 400; ++i)
                {
                    juce::Graphics g (image);
                    g.reduceClipRegion (300 + 18 * (i % 16), 0, 19, r.height());
                    r.view->paintEntireComponent (g, true);
                }
                return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - from) * 1.0e6 / 400.0;
            };
            run (0);
            log << "     a step's column, 40 channels: " << juce::String (run (0), 1) << " us with the add row at the edge, " << juce::String (run (1 << 20), 1) << " us at the end of the list\n";
        }
        return result;
    }
