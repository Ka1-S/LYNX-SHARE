    // Round 190wi (audit 0.1.35 Wave 0, /mnt/e/lynx-work/audit035/protocols): the audit's headless routes. Included in
    // the app class of Main.cpp (it uses saveSnapshot / checkTextFit / savePng / lookAndFeel). Nothing here runs unless
    // one of its options is on the command line.
    //   --projectjson <in> <out.json>                 a project (any format File › Open reads) as canonical JSON
    //   --windowshots <project|-> <outdir>            the main windows and top editors offscreen (+ LYNX_TEXTFIT_LOG)
    //   --editorshots <outdir> [--only a,b]           every native editor offscreen, with index.tsv
    //   --analyse / --autowarp / --chords / --slices <in.wav> <out.json>   the smart tools without a window
    // Each writes "<out>.txt" (or <outdir>/report.txt) with result=OK / result=FAIL <why>.

    // ------------------------------------------------------------------------------------------------ --projectjson
    // a juce::var with every object's properties in name order (the .lynx text keeps its own order; a diff wants one)
    static juce::var sortedVar190wi (const juce::var& v)
    {
        if (auto* obj = v.getDynamicObject())
        {
            std::vector<std::pair<juce::String, juce::var>> props;
            for (const auto& p : obj->getProperties())
                props.push_back ({ p.name.toString(), sortedVar190wi (p.value) });
            std::sort (props.begin(), props.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
            auto out = std::make_unique<juce::DynamicObject>();
            for (auto& [name, value] : props)
                out->setProperty (name, value);
            return juce::var (out.release());
        }
        if (auto* arr = v.getArray())
        {
            juce::Array<juce::var> out;
            for (const auto& e : *arr)
                out.add (sortedVar190wi (e));
            return out;
        }
        return v;
    }

    // a project as File › Open loads it (an import for .flp / .als / … ), written as the .lynx JSON without the version stamp,
    // every object's keys sorted; the report lists each top-level class with its size (array length / object size)
    bool runProjectJson190wi (const juce::File& input, const juce::File& output)
    {
        juce::String error, report;
        auto ok = false;
        {
            lynx::AudioEngine loader (false);
            if (input.hasFileExtension ("flp;als;flm;songtmpl;band;blx;mod;xm;s3m;it;dawproject;mmp;mmpz;mid;midi"))
                ok = loader.importFlpFile (input, error);
            else if (auto song = lynx::ProjectFile::load (input, error))
            {
                loader.setSong (std::move (*song));
                ok = true;
            }
            if (ok)
            {
                const auto parsed = lynx::safejson::parse (lynx::ProjectFile::toJson (loader.getSong(), false));
                const auto sorted = sortedVar190wi (parsed);
                ok = output.replaceWithText (juce::JSON::toString (sorted, false) + "\n");
                if (! ok)
                    error = "can't write " + output.getFullPathName();
                juce::StringArray classes;
                if (auto* obj = sorted.getDynamicObject())
                    for (const auto& p : obj->getProperties())
                        classes.add (p.name.toString() + "="
                                     + juce::String (p.value.isArray() ? p.value.size() : p.value.getDynamicObject() != nullptr ? p.value.getDynamicObject()->getProperties().size() : 1));
                report << "classes=" << classes.joinIntoString (" ") << "\nbytes=" << output.getSize() << "\n";
            }
        }
        report << "result=" << (ok ? juce::String ("OK") : "FAIL " + error) << "\n";
        juce::File (output.getFullPathName() + ".txt").replaceWithText (report);
        return ok;
    }

    // ------------------------------------------------------------------------------------------------ smart tools
    static juce::String num190wi (double v, int decimals = 4) { return std::isfinite (v) ? juce::String (v, decimals) : juce::String ("null"); }

    bool runSmartTool190wi (const juce::String& tool, const juce::File& input, const juce::File& output)
    {
        juce::String error, json;
        lynx::AudioEngine loader (false);
        // round 190yw (audit G-audioDecode:3.0 "--analyse refuses files over 30 s"): a file longer than
        // SampleLibrary::streamAboveSeconds comes back memory-mapped from the disk cache with `left` empty; the tools read
        // it through frames() / leftData() / rightData() as the Analyse sample panel does (ui/AnalyseSample.cpp)
        const auto sample = loader.getSampleLibrary().load (input.getFullPathName());
        if (sample == nullptr || sample->frames() == 0)
            error = "can't read " + input.getFullPathName();
        else if (tool == "analyse")
        {
            const auto r = lynx::sampleanalysis::analyse (*sample, input.getFileName().toStdString());
            const auto& loop = r.loop;
            json << "{\"bpm\":" << num190wi (loop.bpm) << ",\"bpm_confidence\":" << num190wi (loop.tempoConfidence) << ",\"tempo_source\":" << (int) loop.tempoSource
                 << ",\"key\":\"" << (loop.key ? juce::String (lynx::loopanalysis::keyText (loop, false)).replace ("\"", "'") : juce::String()) << "\""
                 << ",\"key_root\":" << (loop.key ? juce::String (lynx::sampleanalysis::rootName (*loop.key)).quoted() : juce::String ("null"))
                 << ",\"key_confidence\":" << num190wi (loop.keyConfidence) << ",\"key_source\":" << (int) loop.keySource
                 << ",\"lufs\":" << num190wi (r.loudness.integratedLufs) << ",\"lra\":" << num190wi (r.loudness.rangeLu)
                 << ",\"true_peak_db\":" << num190wi (r.loudness.truePeakDb) << ",\"peak_db\":" << num190wi (r.loudness.samplePeakDb)
                 << ",\"length_s\":" << num190wi (r.seconds) << ",\"rate\":" << num190wi (r.sampleRate, 0) << ",\"excerpt\":" << (r.excerpt ? "true" : "false")
                 << ",\"excerpt_start\":" << num190wi (r.excerptStart) << ",\"excerpt_seconds\":" << num190wi (r.excerptSeconds)
                 << ",\"streamed\":" << (sample->isMapped() ? "true" : "false") << "}"; // (round 190yw: read from the disk cache)
        }
        else if (tool == "autowarp")
        {
            lynx::autowarp::Options o;
            o.knownBpm = lynx::autowarp::bpmInName (input.getFileName().toStdString());
            const auto r = lynx::autowarp::analyse (*sample, o);
            juce::StringArray markers, beats;
            for (const auto& m : r.markers)
                markers.add ("{\"seconds\":" + num190wi (m.seconds) + ",\"sample\":" + num190wi (m.seconds * sample->sampleRate, 1) + ",\"beat\":" + num190wi (m.beats) + "}");
            // the beat grid the markers imply: every whole beat between the first and the last marker, its time interpolated
            // linearly between the two markers around it (what the warped clip plays on each beat)
            if (r.markers.size() >= 2)
                for (auto b = std::ceil (r.markers.front().beats); b <= r.markers.back().beats + 1.0e-9; b += 1.0)
                    for (std::size_t k = 0; k + 1 < r.markers.size(); ++k)
                    {
                        const auto& a = r.markers[k];
                        const auto& c = r.markers[k + 1];
                        if (b >= a.beats - 1.0e-9 && b <= c.beats + 1.0e-9 && c.beats > a.beats)
                        {
                            beats.add (num190wi (a.seconds + (b - a.beats) / (c.beats - a.beats) * (c.seconds - a.seconds)));
                            break;
                        }
                    }
            json << "{\"bpm\":" << num190wi (r.bpm) << ",\"first_beat\":" << num190wi (r.firstBeat) << ",\"tracked\":" << (r.tracked ? "true" : "false")
                 << ",\"known_bpm\":" << num190wi (o.knownBpm) << ",\"markers\":[" << markers.joinIntoString (",") << "],\"beats\":[" << beats.joinIntoString (",") << "]}";
        }
        else if (tool == "slices")
        {
            const auto starts = lynx::flslice::autoSlice (sample->leftData(), sample->isStereo() ? sample->rightData() : nullptr,
                                                         (std::int64_t) sample->frames(), sample->sampleRate); // (round 190yw: mapped too)
            juce::StringArray onsets;
            for (const auto s : starts)
                onsets.add (num190wi ((double) s / sample->sampleRate, 5));
            json << "{\"method\":\"flslice::autoSlice\",\"slices\":" << (int) starts.size() << ",\"onsets\":[" << onsets.joinIntoString (",") << "]}";
        }
        else if (tool == "chords")
        {
            // the Chord lane's "Detect chords" on an audio clip: the notes of the polyphonic transcription (Convert to MIDI,
            // harmony), then the lane's detector one chord per beat at the file's tempo (120 BPM when none is found)
            const auto csv = output.getSiblingFile (output.getFileNameWithoutExtension() + "-notes.csv");
            error = lynx::convertFileToMidiCsv (loader, input, lynx::a2m::Mode::harmony, csv);
            if (error.isEmpty())
            {
                const auto loopResult = lynx::loopanalysis::analyse (*sample, input.getFileName().toStdString());
                const auto bpm = loopResult.bpm > 0.0 ? loopResult.bpm : 120.0;
                lynx::Song song;
                song.bpm = bpm;
                const auto ticksPerSecond = bpm / 60.0 * lynx::ppq;
                std::vector<lynx::chordlane::TimedNote> notes;
                std::int64_t end = 0;
                for (const auto& line : juce::StringArray::fromLines (csv.loadFileAsString()))
                {
                    const auto t = juce::StringArray::fromTokens (line, ",", "");
                    if (t.size() < 4 || t[0] == "bend")
                        continue;
                    lynx::chordlane::TimedNote n;
                    n.start = (std::int64_t) std::llround (t[0].getDoubleValue() * ticksPerSecond);
                    n.end = (std::int64_t) std::llround (t[1].getDoubleValue() * ticksPerSecond);
                    n.key = t[2].getIntValue();
                    end = std::max (end, n.end);
                    notes.push_back (n);
                }
                const auto chords = lynx::chordlane::detect (song, notes, 0, end, lynx::chordlane::Resolution::beat);
                juce::StringArray rows;
                static const char* roots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                for (const auto& c : chords)
                {
                    const auto iv = lynx::chordlane::intervals (c);
                    const auto minor = std::find (iv.begin(), iv.end(), 3) != iv.end() && std::find (iv.begin(), iv.end(), 4) == iv.end();
                    rows.add ("{\"t\":" + num190wi ((double) c.start / ticksPerSecond) + ",\"end\":" + num190wi ((double) c.end() / ticksPerSecond) + ",\"name\":"
                              + juce::String (lynx::chordlane::name (c)).quoted() + ",\"label\":\"" + roots[((c.root % 12) + 12) % 12] + (minor ? ":min" : ":maj") + "\"}");
                }
                json << "{\"bpm\":" << num190wi (bpm) << ",\"notes\":" << (int) notes.size() << ",\"chords\":[" << rows.joinIntoString (",") << "]}";
                csv.deleteFile();
            }
        }
        else
            error = "unknown tool " + tool;
        const auto ok = error.isEmpty() && json.isNotEmpty() && output.replaceWithText (json + "\n");
        juce::File (output.getFullPathName() + ".txt").replaceWithText ("result=" + (ok ? juce::String ("OK") : "FAIL " + error) + "\n");
        return ok;
    }

    // ------------------------------------------------------------------------------------------------ --windowshots
    // The main windows and the top editors in one run, each through saveSnapshot (so checkTextFit sees each one): the
    // default desktop, the four maximised panels, the Browser beside them, the Plugin picker, the action search (palette),
    // the setup wizard, the Clip-launch and Simple layouts and the Settings pages. Run once per language (--lang xx) and
    // scale (--shot-scale 1.5 --shot-suffix @150). With LYNX_TEXTFIT_LOG=<file.tsv> the cut texts go there as rows
    // (window, component, lang, kind, text, needed_px, available_px); <outdir>/index.tsv lists the pictures.
    bool runWindowShots190wi (const juce::String& projectPath, const juce::File& outdir)
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        outdir.createDirectory();
        juce::StringArray index { "window\tfile\twidth\theight" };
        auto ok = true;
        {
            lynx::AudioEngine offline (false);
            lynx::MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            if (projectPath.isNotEmpty() && projectPath != "-")
                ui.openFile (juce::File (projectPath));
            offline.dispatchPendingMessages();
            ui.waitForBrowserForSnapshot();
            auto shoot = [&] (juce::Component& c, const juce::String& id) {
                if (c.getWidth() <= 0 || c.getHeight() <= 0)
                {
                    index.add (id + "\t(empty)\t0\t0");
                    ok = false;
                    return;
                }
                const auto file = outdir.getChildFile (id + ".png");
                saveSnapshot (c, file.getFullPathName());
                index.add (id + "\t" + lynx::shot::file (file).getFileName() + "\t" + juce::String (c.getWidth()) + "\t" + juce::String (c.getHeight()));
            };
            ui.showDesktopForSnapshot (false);
            offline.dispatchPendingMessages();
            shoot (ui, "desktop");
            const std::pair<int, const char*> tabs[] = { { 0, "channel-rack" }, { 1, "piano-roll" }, { 2, "playlist" }, { 3, "mixer" } };
            for (const auto& [tab, id] : tabs)
            {
                ui.selectTabForSnapshot (tab);
                offline.dispatchPendingMessages();
                shoot (ui, id);
            }
            ui.showDesktopForSnapshot (true);
            offline.dispatchPendingMessages();
            shoot (ui, "desktop-panels");
            shoot (ui.getBrowserForSnapshot(), "browser");
            ui.togglePluginPickerForSnapshot();
            offline.dispatchPendingMessages();
            if (auto* picker = ui.pluginPickerForSnapshot())
                shoot (*picker, "plugin-picker");
            ui.togglePluginPickerForSnapshot();
            ui.showActionSearchForCheck();
            offline.dispatchPendingMessages();
            shoot (ui, "action-search");
            ui.closeActionSearchForSnapshot();
            ui.showSetupWizard();
            offline.dispatchPendingMessages();
            shoot (ui, "setup-wizard");
            ui.closeSetupWizardForSnapshot();
            // the other two layouts from the default desktop, as the Simple / Clip-launch shot routes do (the Playlist tab
            // first; the Simple workflow's start chooser closed so its tracks show)
            ui.showDesktopForSnapshot (false);
            ui.selectTabForSnapshot (2);
            ui.setLayoutStyle (lynx::layoutstyle::Style::clipLaunch);
            offline.dispatchPendingMessages();
            ui.resized();
            shoot (ui, "layout-cliplaunch");
            if (auto* grid = ui.getClipGridForSnapshot())
                shoot (*grid, "clip-grid");
            ui.setLayoutStyle (lynx::layoutstyle::Style::pattern);
            offline.dispatchPendingMessages();
            ui.selectTabForSnapshot (2);
            ui.setLayoutStyle (lynx::layoutstyle::Style::simple);
            offline.dispatchPendingMessages();
            if (auto* simple = ui.getSimpleWorkflowForSnapshot())
            {
                simple->hideChooser();
                offline.dispatchPendingMessages();
            }
            ui.resized();
            shoot (ui, "layout-simple");
            ui.setLayoutStyle (lynx::layoutstyle::Style::pattern);
            offline.dispatchPendingMessages();
            ui.showDesktopForSnapshot (false);
            const std::pair<lynx::SettingsPage, const char*> pages[] = { { lynx::SettingsPage::audio, "settings-audio" },     { lynx::SettingsPage::midi, "settings-midi" },
                                                                         { lynx::SettingsPage::general, "settings-general" }, { lynx::SettingsPage::theme, "settings-theme" },
                                                                         { lynx::SettingsPage::files, "settings-files" },     { lynx::SettingsPage::extras, "settings-extras" },
                                                                         { lynx::SettingsPage::project, "settings-project" }, { lynx::SettingsPage::info, "settings-info" } };
            for (const auto& [page, id] : pages)
            {
                auto panel = lynx::makeSettingsPanel (offline, page);
                if (panel == nullptr)
                    continue;
                juce::Component frame;
                frame.setSize (panel->getWidth(), panel->getHeight());
                frame.addAndMakeVisible (*panel);
                panel->setTopLeftPosition (0, 0);
                shoot (frame, id);
            }
            // round 190yv (audit C-tracker 15fb3c): the Tracker tool window too (its row hover, its text fit)
            if (auto tracker = lynx::makeTracker (offline))
            {
                tracker->setSize (900, 560);
                offline.dispatchPendingMessages();
                shoot (*tracker, "tracker");
            }
            lynx::closeAllToolWindows();
        }
        outdir.getChildFile ("index.tsv").replaceWithText (index.joinIntoString ("\n") + "\n");
        const auto log = juce::SystemStats::getEnvironmentVariable ("LYNX_TEXTFIT_LOG", {});
        if (log.isNotEmpty())
            juce::File (log).replaceWithText ("window\tcomponent\tlang\tkind\ttext\tneeded_px\tavailable_px\n" + textFitRows().joinIntoString ("\n")
                                              + (textFitRows().isEmpty() ? "" : "\n"));
        outdir.getChildFile ("textfit.txt").replaceWithText (textFitLog().joinIntoString ("\n") + "\n");
        outdir.getChildFile ("report.txt").replaceWithText ("pictures=" + juce::String (index.size() - 1) + "\ncut=" + juce::String (textFitLog().size())
                                                            + "\nlang=" + lynx::i18n::current() + "\nresult=" + (ok ? "OK" : "FAIL (an empty window)") + "\n");
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return ok;
    }

    // ------------------------------------------------------------------------------------------- editor bench (190zy-A)
    // Round 190zy-A: LYNX_EDITORBENCH=1 with --editorshots (Linux) adds <outdir>/bench.tsv, one row per editor (and a "base"
    // row: an empty window of the same kind, the loop's own floor):
    //   open_instr / open_ms   message thread: the editor's creation (make + setVisible + the engine's messages) + its first paint
    //   paint_instr            the median of LYNX_EDITORSHOT_PAINTS full off-screen paints (= paint.tsv)
    //   idle_*                 the editor in a real top-level window (DISPLAY), the message loop turning for LYNX_EDITORBENCH_MS
    //                          (default 2000) with the engine stopped: frames painted / s, painted area (the clip's bounds, px / s)
    //                          and message-thread instructions / s (timers + paints + the loop)
    //   play_*                 the same while the offline engine plays (its device callback driven from a thread at the block
    //                          rate, 512 at 48 kHz: insert 1 gets the default song's Kick, an instrument's pattern has 4 notes)
    //   heap_open / rss_open   heap in use (mallinfo2) and RSS after the creation + first paint, minus before the creation
    //   heap_left / rss_left   the same after the editor is destroyed (what stays: caches, leaks)
    struct EditorBench190zy
    {
        lynx::AudioEngine* engine = nullptr;
        long long heap0 = 0, rss0 = 0, createInstr = -1;
        double createMs = 0.0;
        juce::String pending; // the row up to the RAM-after-close columns
        juce::StringArray rows { "slug\twidth\theight\topen_instr\topen_ms\tpaint_instr\tidle_fps\tidle_area_px_s\tidle_instr_s\t"
                                 "play_fps\tplay_area_px_s\tplay_instr_s\theap_open\trss_open\theap_left\trss_left" };
        int ms = 2000;
        long long heapStart = 0, rssStart = 0; // (the run's start: memory.txt)
    };
    std::unique_ptr<EditorBench190zy> editorBench190zy;

    static long long heapBytes190zy()
    {
       #if JUCE_LINUX
        const auto m = mallinfo2();
        return (long long) (m.uordblks + m.hblkhd);
       #else
        return 0;
       #endif
    }
    static long long rssBytes190zy()
    {
       #if JUCE_LINUX
        const auto fields = juce::StringArray::fromTokens (juce::File ("/proc/self/statm").loadFileAsString(), " ", "");
        return fields.size() > 1 ? fields[1].getLargeIntValue() * (long long) sysconf (_SC_PAGESIZE) : 0;
       #else
        return 0;
       #endif
    }
    // (the hooks forEachEditor190zg calls: no-ops without LYNX_EDITORBENCH) the editor's creation starts / ends
    std::unique_ptr<lynx::platform::ThreadInstructions> benchCounter190zy;
    lynx::AudioEngine* visitEngine190zy = nullptr; // (the engine of the editor being visited: the base check edits its slot)
    void benchOpenStart190zy (lynx::AudioEngine& engine)
    {
        visitEngine190zy = &engine;
        if (editorBench190zy == nullptr)
            return;
        editorBench190zy->engine = &engine;
        editorBench190zy->pending = {};
        // LYNX_EDITORBENCH_COLD=1: each editor opens with the skin's editor caches empty (as one opened again a while after
        // the last editor closed: EditorCacheUse released them), for the open cost of that trade
        static const bool cold = juce::SystemStats::getEnvironmentVariable ("LYNX_EDITORBENCH_COLD", {}) == "1";
        if (cold)
            lynx::skin::releaseEditorCaches();
        editorBench190zy->heap0 = heapBytes190zy();
        editorBench190zy->rss0 = rssBytes190zy();
        benchCounter190zy = std::make_unique<lynx::platform::ThreadInstructions>();
        editorBench190zy->createInstr = benchCounter190zy->now();
        editorBench190zy->createMs = juce::Time::getMillisecondCounterHiRes();
    }
    // (round 191t: LYNX_EDITORBENCH_SPLIT=1: the open's parts, instructions since the open started, on stderr)
    void benchSplit191t (const char* what)
    {
        static const bool on = juce::SystemStats::getEnvironmentVariable ("LYNX_EDITORBENCH_SPLIT", {}) == "1";
        if (on && editorBench190zy != nullptr && benchCounter190zy != nullptr)
            std::fprintf (stderr, "BENCH_SPLIT %s %lld\n", what, benchCounter190zy->now() - editorBench190zy->createInstr);
    }
    void benchOpenEnd190zy()
    {
        if (editorBench190zy == nullptr || benchCounter190zy == nullptr)
            return;
        const auto now = benchCounter190zy->now();
        editorBench190zy->createInstr = editorBench190zy->createInstr >= 0 && now >= editorBench190zy->createInstr ? now - editorBench190zy->createInstr : -1;
        editorBench190zy->createMs = juce::Time::getMillisecondCounterHiRes() - editorBench190zy->createMs;
    }
    void benchAfterClose190zy (lynx::AudioEngine& engine)
    {
        if (editorBench190zy == nullptr)
            return;
        engine.dispatchPendingMessages();
        if (editorBench190zy->pending.isNotEmpty())
            editorBench190zy->rows.add (editorBench190zy->pending + "\t" + juce::String (heapBytes190zy() - editorBench190zy->heap0) + "\t"
                                        + juce::String (rssBytes190zy() - editorBench190zy->rss0));
        editorBench190zy->pending = {};
        editorBench190zy->engine = nullptr;
    }
    // the loop turned for `ms` with `c` in a real window: frames / s, area / s, instructions / s
    struct LoopFigures190zy
    {
        double fps = -1.0, area = -1.0, instr = -1.0, cpu = -1.0;
    };
    static LoopFigures190zy benchLoop190zy (juce::Component& c, int ms, lynx::AudioEngine* playing)
    {
        LoopFigures190zy f;
       #if JUCE_LINUX
        struct Host final : juce::Component
        {
            long long frames = 0;
            double area = 0.0;
            bool counting = false;
            void paintOverChildren (juce::Graphics& g) override
            {
                if (! counting)
                    return;
                ++frames;
                const auto r = g.getClipBounds();
                area += (double) r.getWidth() * (double) r.getHeight();
            }
        };
        struct StandIn final : juce::AudioIODevice
        {
            StandIn() : juce::AudioIODevice ("editorbench", "test") {}
            juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
            juce::StringArray getInputChannelNames() override { return {}; }
            juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
            juce::Array<int> getAvailableBufferSizes() override { return { 512 }; }
            int getDefaultBufferSize() override { return 512; }
            juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
            void close() override {}
            bool isOpen() override { return true; }
            void start (juce::AudioIODeviceCallback*) override {}
            void stop() override {}
            bool isPlaying() override { return true; }
            juce::String getLastError() override { return {}; }
            int getCurrentBufferSizeSamples() override { return 512; }
            double getCurrentSampleRate() override { return 48000.0; }
            int getCurrentBitDepth() override { return 32; }
            juce::BigInteger getActiveOutputChannels() const override
            {
                juce::BigInteger b;
                b.setRange (0, 2, true);
                return b;
            }
            juce::BigInteger getActiveInputChannels() const override { return {}; }
            int getOutputLatencyInSamples() override { return 0; }
            int getInputLatencyInSamples() override { return 0; }
        };
        const auto pump = [] (int forMs) {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            while (juce::Time::getMillisecondCounterHiRes() - start < forMs)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (1);
            }
        };
        auto* const oldParent = c.getParentComponent();
        const auto oldBounds = c.getBounds();
        Host host;
        host.setOpaque (false);
        host.setSize (c.getWidth(), c.getHeight());
        host.addAndMakeVisible (c);
        c.setTopLeftPosition (0, 0);
        host.addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
        host.setVisible (true);
        StandIn device;
        std::atomic<bool> run { true };
        std::thread audio;
        if (playing != nullptr)
        {
            playing->deviceCallback().audioDeviceAboutToStart (&device);
            playing->play();
            audio = std::thread ([&run, playing] {
                std::vector<float> l (512), r (512);
                float* outs[] = { l.data(), r.data() };
                juce::AudioIODeviceCallbackContext context;
                auto next = juce::Time::getMillisecondCounterHiRes();
                while (run.load())
                {
                    playing->deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                    next += 512.0 * 1000.0 / 48000.0;
                    const auto wait = next - juce::Time::getMillisecondCounterHiRes();
                    if (wait > 0.0)
                        juce::Thread::sleep ((int) wait);
                }
            });
        }
        // as the app: the Themed art moves while the song plays (MainComponent's timer tells skin), and the pointer rests
        // outside the window (on the display's far corner: an editor under the pointer animates its art)
        lynx::skin::setArtSongPlaying (playing != nullptr);
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            juce::Desktop::setMousePosition (display->totalArea.getBottomRight() - juce::Point<int> (1, 1));
        pump (600); // (the window mapped and painted, the timers started, the meters moving)
        const lynx::platform::ThreadInstructions counter;
        host.counting = true;
        const auto i0 = counter.now();
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto cpuNow = [] {
            timespec t {};
            clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t);
            return (double) t.tv_sec * 1000.0 + (double) t.tv_nsec / 1.0e6;
        };
        const auto c0 = cpuNow();
        pump (ms);
        f.cpu = (cpuNow() - c0) / ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0);
        const auto seconds = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
        const auto i1 = counter.now();
        host.counting = false;
        f.fps = (double) host.frames / seconds;
        f.area = host.area / seconds;
        f.instr = i0 >= 0 && i1 >= i0 ? (double) (i1 - i0) / seconds : -1.0;
        if (playing != nullptr)
        {
            playing->stop();
            run.store (false);
            audio.join();
            playing->deviceCallback().audioDeviceStopped();
        }
        lynx::skin::setArtSongPlaying (false);
        host.removeFromDesktop();
        host.removeChildComponent (&c);
        if (oldParent != nullptr)
            oldParent->addChildComponent (c);
        c.setBounds (oldBounds);
        c.setVisible (true);
        pump (50);
       #else
        juce::ignoreUnused (c, ms, playing);
       #endif
        return f;
    }
    // the figures of one editor (in save, after its picture and the paint median); the RAM-after-close columns follow
    juce::String benchEditor190zy (juce::Component& c, long long firstPaint, double firstPaintMs, long long heapOpen, long long rssOpen, long long paintMedian)
    {
        auto& b = *editorBench190zy;
        const auto idle = benchLoop190zy (c, b.ms, nullptr);
        const auto play = b.engine != nullptr ? benchLoop190zy (c, b.ms, b.engine) : LoopFigures190zy {};
        const auto open = b.createInstr >= 0 && firstPaint >= 0 ? b.createInstr + firstPaint : -1;
        auto n = [] (double v) { return juce::String (v, 1); };
        return juce::String (open) + "\t" + juce::String (b.createMs + firstPaintMs, 2) + "\t" + juce::String (paintMedian) + "\t" + n (idle.fps) + "\t" + n (idle.area) + "\t"
               + n (idle.instr) + "\t" + n (play.fps) + "\t" + n (play.area) + "\t" + n (play.instr) + "\t" + juce::String (heapOpen) + "\t" + juce::String (rssOpen);
    }

    // round 190zg: every editor --editorshots makes (the natives' effect editors, then the instruments' channel windows), one
    // at a time, each in its own offline engine; also the text-fit gate's (its "Make the plugin editors count")
    void forEachEditor190zg (const std::function<bool (const juce::String&)>& wanted,
                             const std::function<void (juce::Component&, const juce::String&, const juce::String&, const juce::String&)>& visit,
                             const std::function<void (const juce::String&, const juce::String&, const juce::String&)>& failed)
    {
        static const std::set<lynx::EffectKind> skipped { lynx::EffectKind::plugin, lynx::EffectKind::parallel, lynx::EffectKind::hardwareInsert };
        for (int k = 0; k <= (int) lynx::lastEffectKind; ++k)
        {
            const auto kind = (lynx::EffectKind) k;
            const auto name = juce::String::fromUTF8 (lynx::effectInfo (kind).name != nullptr ? lynx::effectInfo (kind).name : "?");
            if (skipped.count (kind) != 0 || ! wanted (name))
                continue;
            auto slot = lynx::natives::newEffect (kind, lynx::flStudioAccess());
            if (! slot)
            {
                failed ("fx", name, "needs FL Studio");
                continue;
            }
            lynx::AudioEngine offline (false);
            auto song = lynx::Song::makeDefault();
            song.mixer.resize (2);
            song.mixer[1].effects.assign (1, *slot);
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            const bool facet = kind == lynx::EffectKind::facetEq;
            const bool pro = lynx::ProEditorWindows::handles (kind)
                             && ! (kind == lynx::EffectKind::ember && slot->params[(std::size_t) lynx::mixsuite::ember::voicing] > 0.5f);
            benchOpenStart190zy (offline);
            auto editor = facet ? lynx::makeFacetEqEditor (offline, 1, 0, false) : pro ? lynx::makeProEditor (offline, 1, 0, false)
                                                                                      : lynx::makeNativeEffectEditor (offline, 1, 0, 1.0f, 0);
            benchSplit191t ("make");
            if (editor == nullptr)
            {
                failed ("fx", name, "no editor");
                continue;
            }
            editor->setVisible (true);
            benchSplit191t ("visible");
            offline.dispatchPendingMessages();
            benchSplit191t ("dispatch");
            benchOpenEnd190zy();
            visit (*editor, "fx", name, facet ? "facet" : pro ? "pro" : "native");
            editor.reset(); // (round 190zy-A: as at the scope's end, before the engine; the bench reads the memory after it)
            benchAfterClose190zy (offline);
        }
        std::vector<std::pair<juce::String, lynx::ChannelDef>> channels;
        for (const auto& [name, kind] : std::vector<std::pair<const char*, lynx::InstrumentKind>> {
                 { "LYNX Synth", lynx::InstrumentKind::synth }, { "Kick", lynx::InstrumentKind::kick }, { "Snare", lynx::InstrumentKind::snare },
                 { "Hat", lynx::InstrumentKind::hat }, { "Clap", lynx::InstrumentKind::clap } })
        {
            lynx::ChannelDef c;
            c.name = name;
            c.instrument = kind;
            channels.push_back ({ name, c });
        }
        for (const auto& e : lynx::natives::instrumentEngines())
        {
            if (! wanted (e.name))
                continue;
            auto c = lynx::natives::makeChannel (e.kind, lynx::flStudioAccess());
            if (! c)
                c = lynx::banks::defaultChannel (e.kind, e.name);
            if (! c)
            {
                failed ("inst", e.name, "no channel (needs FL Studio)");
                continue;
            }
            channels.push_back ({ e.name, *c });
        }
        for (auto& [name, channel] : channels)
        {
            if (! wanted (name))
                continue;
            lynx::AudioEngine offline (false);
            lynx::Song song;
            song.mixer = lynx::Song::defaultMixer (2);
            song.channels.push_back (channel);
            song.patterns.emplace_back();
            if (editorBench190zy != nullptr) // (round 190zy-A: notes for the bench's playing measure)
                for (int step : { 0, 4, 8, 12 })
                    song.patterns.back().toggleStep (0, step);
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            benchOpenStart190zy (offline);
            auto frame = lynx::makeChannelFrame (offline, 0, 0);
            if (frame == nullptr)
            {
                failed ("inst", name, "no channel window");
                continue;
            }
            frame->setVisible (true);
            offline.dispatchPendingMessages();
            benchOpenEnd190zy();
            visit (*frame, "inst", name, "channel window");
            frame.reset(); // (round 190zy-A: as at the scope's end, before the engine)
            benchAfterClose190zy (offline);
        }
    }

    // Round 190zy-A: LYNX_EDITORBASECHECK=1 with --editorshots: each editor painted whole with the static base pictures
    // (NativeEffectEditor / the channel pages' ModelPanel: canvas + sections drawn once) and without them, in several
    // states (effects: as made, every parameter at 0, at 1, two seeded random sets; channel windows: each page of the
    // designed panel), twice with them (the picture made, then reused); every pixel compared. Row: slug, how many base
    // pictures the editor drew from, states, paints that differ, the first differing pixel.
    juce::String editorBaseCheck190zy (juce::Component& c, const juce::String& id, bool effect)
    {
        const auto paint = [&c] { return lynx::shot::paint (c, lynx::theme::panel); };
        const auto same = [] (const juce::Image& a, const juce::Image& b, juce::String& where) {
            if (a.getWidth() != b.getWidth() || a.getHeight() != b.getHeight())
            {
                where = "size";
                return false;
            }
            const juce::Image::BitmapData pa (a, juce::Image::BitmapData::readOnly), pb (b, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < pa.height; ++y)
                for (int x = 0; x < pa.width; ++x)
                    if (pa.getPixelColour (x, y) != pb.getPixelColour (x, y))
                    {
                        where = juce::String (x) + "," + juce::String (y);
                        return false;
                    }
            return true;
        };
        int states = 0, differ = 0, using_ = 0;
        juce::String first;
        const auto compare = [&] {
            for (int k = 0; k < 40; ++k) // (displays that move with each paint, e.g. a VU needle's inertia, settle first)
            {
                paint();
                lynx::runNativeEditorBaseChecks (c); // (RC-4 191x: a new layout's deferred base check, as a window's loop runs it after a frame)
            }
            lynx::setNativeEditorBasePicture (false);
            lynx::setChannelPanelBasePicture (false);
            const auto reference = paint();
            lynx::setNativeEditorBasePicture (true);
            lynx::setChannelPanelBasePicture (true);
            const auto made = paint(), reused = paint();
            using_ = juce::jmax (using_, lynx::nativeEditorsUsingBasePicture (c) + lynx::channelPanelsUsingBasePicture (c));
            ++states;
            for (const auto* image : { &made, &reused })
                if (juce::String where; ! same (reference, *image, where))
                {
                    ++differ;
                    if (first.isEmpty())
                    {
                        first = "state " + juce::String (states) + " at " + where;
                        // LYNX_EDITORBASECHECK_SAVE=<dir>: the pair (without | with the base) of the first difference
                        if (const auto dir = juce::SystemStats::getEnvironmentVariable ("LYNX_EDITORBASECHECK_SAVE", {}); dir.isNotEmpty())
                        {
                            juce::File (dir).createDirectory();
                            juce::PNGImageFormat png;
                            for (const auto& [file, picture] : { std::pair { id + "-without.png", &reference }, std::pair { id + "-with.png", image } })
                                if (auto out = juce::File (dir).getChildFile (file).createOutputStream())
                                    png.writeImageToStream (*picture, *out);
                        }
                    }
                }
        };
        compare();
        if (effect && visitEngine190zy != nullptr)
        {
            juce::Random random (190);
            for (int state = 0; state < 4; ++state)
            {
                visitEngine190zy->editSong ([&random, state] (lynx::Song& song) {
                    if (song.mixer.size() > 1 && ! song.mixer[1].effects.empty())
                        for (auto& v : song.mixer[1].effects[0].params)
                            v = state == 0 ? 0.0f : state == 1 ? 1.0f : random.nextFloat();
                });
                visitEngine190zy->dispatchPendingMessages();
                compare();
            }
        }
        else if (! effect)
            for (int page = 1, pages = lynx::showChannelLayoutPage (c, 0); page < pages; ++page)
            {
                lynx::showChannelLayoutPage (c, page);
                compare();
            }
        return id + "\t" + juce::String (using_) + "\t" + juce::String (states) + "\t" + juce::String (differ) + "\t" + first;
    }

    // ------------------------------------------------------------------------------------------------ --editorshots
    // Every native editor offscreen: each effect kind on insert 1 (the editor the mixer opens: Facet EQ's, a Pro editor,
    // else the native one) and each instrument engine's channel window (FL's Default preset where the engine starts from
    // one, LYNX's bank otherwise). <outdir>/<slug>.png + index.tsv (kind, slug, name, file, width, height, note).
    // Round 190zv (sub-round C2): the editors in the states of the round's reference captures. (1) Distructor as each FL
    // capture project left it: LYNX_EDITORSHOT_FLP=<folder> imports every distr_*.flp there (flshot states: four modules of
    // one kind per project) and shoots the first Distructor found, "Distructor flp <name>"; then Distructor's menus (module
    // kind, algorithm, filter type, the ⚙ menu) as JUCE draws them, fx-distructor-menus.png. (2) Platter and Soundboard in
    // the Live panel shot's settings (Vinyl Distortion "Crack", Corpus "Pipe Resonator") and Soundboard's seven objects.
    template <typename Wanted, typename Save>
    void editorShots190zv (const juce::File& outdir, const Wanted& wanted, const Save& save)
    {
        const auto shoot = [&] (const lynx::EffectSlot& slot, const juce::String& variant, const juce::String& note) {
            lynx::AudioEngine offline (false);
            auto song = lynx::Song::makeDefault();
            song.mixer.resize (2);
            song.mixer[1].effects.assign (1, slot);
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            auto editor = lynx::makeNativeEffectEditor (offline, 1, 0, 1.0f, 0);
            if (editor == nullptr)
                return;
            editor->setVisible (true);
            offline.dispatchPendingMessages();
            save (*editor, "fx", variant, note);
        };
        const auto flpDir = juce::File (juce::SystemStats::getEnvironmentVariable ("LYNX_EDITORSHOT_FLP", {}));
        if (flpDir.isDirectory() && wanted ("Distructor flp"))
        {
            auto files = flpDir.findChildFiles (juce::File::findFiles, false, "distr_*.flp");
            files.sort();
            for (const auto& f : files)
            {
                juce::MemoryBlock block;
                if (! f.loadFileAsData (block))
                    continue;
                try
                {
                    const auto* b = static_cast<const std::uint8_t*> (block.getData());
                    const auto project = flp::parseProject (std::vector<std::uint8_t> (b, b + block.getSize()));
                    lynx::FlpImportOptions options;
                    const auto song = lynx::importFlp (project, options);
                    const lynx::EffectSlot* found = nullptr;
                    for (const auto& track : song.mixer)
                        for (const auto& fx : track.effects)
                            if (found == nullptr && fx.kind == lynx::EffectKind::distructor)
                                found = &fx;
                    if (found != nullptr)
                        shoot (*found, "Distructor flp " + f.getFileNameWithoutExtension(), "native (round 190zv: " + f.getFileName() + ")");
                }
                catch (const std::exception&)
                {
                }
            }
        }
        if (wanted ("Distructor menus"))
        {
            // the menus the module column opens, built as the editor builds them (ui/PluginEditors.cpp: the option list,
            // one item per option, the chosen one ticked; the cabinet list's headings as section headers)
            const auto& layout = lynx::plugui::layoutFor (lynx::EffectKind::distructor);
            juce::StringArray names;
            std::vector<juce::PopupMenu> menus;
            std::set<juce::String> seen;
            for (const auto& item : layout.items)
            {
                if (item.type != lynx::plugui::Item::menu || item.param == nullptr || item.options == nullptr || item.x > 204.0f)
                    continue; // (module 1's column only)
                const juce::String key = juce::String (item.param) + "|" + item.options;
                if (! seen.insert (key).second)
                    continue;
                juce::PopupMenu menu;
                const auto labels = lynx::plugui::optionLabels (item);
                const auto whole = juce::StringArray::fromTokens (lynx::tr (lynx::utf8text::toJuce (item.options)), "|", "");
                for (std::size_t o = 0; o < labels.size(); ++o)
                    if (labels[o].size() > 1 && labels[o][0] == '-')
                        menu.addSectionHeader (lynx::utf8text::toJuce (labels[o].substr (1)));
                    else
                        menu.addItem (whole.size() == (int) labels.size() ? whole[(int) o] : lynx::tr (lynx::utf8text::toJuce (labels[o])), true, o == 0, [] {});
                names.add (juce::String (item.param) + (item.label != nullptr ? juce::String (" / ") + item.label : juce::String()));
                menus.push_back (menu);
            }
            if (! menus.empty())
                saveMenus (names, menus, outdir.getChildFile ("fx-distructor-menus.png").getFullPathName());
        }
        // Platter as Live's "Crack" (Tracing off at 684 Hz / 0.32, Pinch on at 1 kHz / 3.00, soft, stereo, density 10)
        const auto withParams = [] (lynx::EffectKind kind, const std::vector<std::pair<const char*, float>>& values) {
            auto slot = lynx::makeEffectSlot (kind);
            for (const auto& [name, v] : values)
                if (const auto p = lynx::plugui::paramIndex (kind, name); p >= 0 && p < (int) slot.params.size())
                    slot.params[(std::size_t) p] = v;
            return slot;
        };
        if (wanted ("Platter Crack"))
        {
            namespace pl = lynx::platter;
            shoot (withParams (lynx::EffectKind::platter, { { "Drive", 0.0f }, { "Tracing", 0.0f }, { "Tracing drive", 0.5f },
                                                             { "Tracing freq.", pl::bandHzValue (684.0) }, { "Tracing width", pl::bandQValue (0.32) },
                                                             { "Pinch", 1.0f }, { "Pinch drive", 0.5f }, { "Pinch freq.", pl::bandHzValue (1000.0) },
                                                             { "Pinch width", pl::bandQValue (3.0) }, { "Hard", 0.0f }, { "Mono", 0.0f },
                                                             { "Crackle volume", 0.0f }, { "Crackle density", 0.2f } }),
                   "Platter Crack", "native (round 190zv: Live's Crack)");
        }
        // Soundboard as Live's "Pipe Resonator" (String, Decay 1.32 s, Tune 65.41 Hz, Pos. L / R 30 %), then each object
        namespace sb = lynx::soundboard;
        for (int k = -1; k < sb::kinds; ++k)
        {
            const auto variant = k < 0 ? juce::String ("Soundboard Pipe Resonator") : "Soundboard " + juce::String (sb::kindName ((sb::Kind) k));
            if (! wanted (variant))
                continue;
            auto slot = withParams (lynx::EffectKind::soundboard, { { "Type", sb::kindValue (k < 0 ? sb::Kind::string : (sb::Kind) k) },
                                                                    { "Tune", 0.2465f }, { "Decay", 0.505f }, { "Listen L", 0.3f }, { "Listen R", 0.3f } });
            if (k >= 0)
            {
                slot.params[(std::size_t) sb::listenL] = 0.3f;
                slot.params[(std::size_t) sb::listenR] = 0.7f;
                slot.params[(std::size_t) sb::hit] = 0.35f;
            }
            shoot (slot, variant, "native (round 190zv)");
        }
    }

    bool runEditorShots190wi (const juce::File& outdir, const juce::String& onlyList)
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        outdir.createDirectory();
        juce::StringArray only;
        only.addTokens (onlyList.toLowerCase(), ",", "");
        only.removeEmptyStrings();
        auto slug = [] (juce::String n) { return n.toLowerCase().retainCharacters ("abcdefghijklmnopqrstuvwxyz0123456789 -").trim().replaceCharacter (' ', '-'); };
        auto wanted = [&] (const juce::String& name) { return only.isEmpty() || only.contains (name.toLowerCase()) || only.contains (slug (name)); };
        juce::StringArray index { "kind\tslug\tname\tfile\twidth\theight\tnote" };
        auto made = 0, failed = 0;
        // Round 190zj: LYNX_EDITORSHOT_PAINTS=<n>: each editor is painted n more times off screen after its shot, and the
        // message thread's instructions per paint (the median; platform::ThreadInstructions, Linux) go to <outdir>/paint.tsv:
        // the paint gate's measure for plugin editors (--paintbench draws the main views only)
        const auto paints = juce::SystemStats::getEnvironmentVariable ("LYNX_EDITORSHOT_PAINTS", {}).getIntValue();
        // (round 190zy-C, CI's editor-paint gate scripts/editor-paint-gate.sh: a last column, the paints' median thread CPU time in
        // microseconds, for runners without the instruction counter)
        juce::StringArray paintRows { "slug\twidth\theight\tinstructions_median\tpaints\tcpu_us_median" };
        const auto baseCheck = juce::SystemStats::getEnvironmentVariable ("LYNX_EDITORBASECHECK", {}) == "1"; // (round 190zy-A)
        juce::StringArray baseRows { "slug\tbase_pictures\tstates\tdiffer\tfirst" };
        // round 190zy-A: LYNX_EDITORBENCH=1: bench.tsv (see EditorBench190zy), first its "base" row: an empty opaque window
        // of 600 x 400 on an engine like an effect's (the loop's, the window's and the engine's own floor)
        editorBench190zy.reset();
       #if JUCE_LINUX
        if (juce::SystemStats::getEnvironmentVariable ("LYNX_EDITORBENCH", {}) == "1")
        {
            editorBench190zy = std::make_unique<EditorBench190zy>();
            editorBench190zy->heapStart = heapBytes190zy();
            editorBench190zy->rssStart = rssBytes190zy();
            editorBench190zy->ms = juce::jlimit (200, 20000, juce::SystemStats::getEnvironmentVariable ("LYNX_EDITORBENCH_MS", "2000").getIntValue());
            lynx::AudioEngine offline (false);
            auto song = lynx::Song::makeDefault();
            song.mixer.resize (2);
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            struct Blank final : juce::Component
            {
                void paint (juce::Graphics& g) override { g.fillAll (lynx::theme::panel); }
            };
            benchOpenStart190zy (offline);
            auto blank = std::make_unique<Blank>();
            blank->setOpaque (true);
            blank->setSize (600, 400);
            blank->setVisible (true);
            benchOpenEnd190zy();
            const auto heapOpen = heapBytes190zy() - editorBench190zy->heap0, rssOpen = rssBytes190zy() - editorBench190zy->rss0;
            editorBench190zy->pending = "base\t600\t400\t" + benchEditor190zy (*blank, 0, 0.0, heapOpen, rssOpen, -1);
            blank.reset();
            benchAfterClose190zy (offline);
        }
       #endif
        auto save = [&] (juce::Component& c, const juce::String& kind, const juce::String& name, const juce::String& note) {
            const auto id = kind + "-" + slug (name);
            if (c.getWidth() <= 0 || c.getHeight() <= 0)
            {
                index.add (kind + "\t" + id + "\t" + name + "\t\t0\t0\tempty editor");
                ++failed;
                return;
            }
            // round 190zy-A: the bench's first paint (part of the open cost) and the memory after it, before the picture
            long long firstPaint = -1, heapOpen = 0, rssOpen = 0;
            double firstPaintMs = 0.0;
            if (editorBench190zy != nullptr)
            {
                {
                    const lynx::platform::ThreadInstructions counter;
                    const auto t0 = juce::Time::getMillisecondCounterHiRes();
                    const auto i0 = counter.now();
                    const auto image = lynx::shot::paint (c, lynx::theme::panel);
                    const auto i1 = counter.now();
                    firstPaintMs = juce::Time::getMillisecondCounterHiRes() - t0;
                    firstPaint = i0 >= 0 && i1 >= i0 && image.isValid() ? i1 - i0 : -1;
                } // (the picture itself freed before the memory is read)
                heapOpen = heapBytes190zy() - editorBench190zy->heap0;
                rssOpen = rssBytes190zy() - editorBench190zy->rss0;
            }
            const auto file = outdir.getChildFile (id + ".png");
            saveSnapshot (c, file.getFullPathName());
            long long paintMedian = -1;
            if (paints > 0)
            {
                const lynx::platform::ThreadInstructions counter;
                std::vector<long long> counts;
                std::vector<double> cpuUs;
                for (int r = 0; r < paints; ++r)
                {
                    lynx::runNativeEditorBaseChecks (c); // (RC-4 191x: between the frames, as a window's loop runs a native editor's base check)
                    const auto c0 = lynx::threadCpuSeconds();
                    const auto i0 = counter.now();
                    const auto image = lynx::shot::paint (c, lynx::theme::panel);
                    const auto i1 = counter.now();
                    const auto c1 = lynx::threadCpuSeconds();
                    if (i0 >= 0 && i1 >= i0 && image.isValid())
                        counts.push_back (i1 - i0);
                    if (image.isValid())
                        cpuUs.push_back (1.0e6 * (c1 - c0));
                }
                std::sort (counts.begin(), counts.end());
                std::sort (cpuUs.begin(), cpuUs.end());
                paintMedian = counts.empty() ? -1 : counts[counts.size() / 2];
                paintRows.add (id + "\t" + juce::String (c.getWidth()) + "\t" + juce::String (c.getHeight()) + "\t"
                               + (counts.empty() ? juce::String ("-1") : juce::String ((juce::int64) counts[counts.size() / 2])) + "\t" + juce::String ((int) counts.size())
                               + "\t" + (cpuUs.empty() ? juce::String ("-1") : juce::String (cpuUs[cpuUs.size() / 2], 1)));
            }
            if (editorBench190zy != nullptr)
                editorBench190zy->pending = id + "\t" + juce::String (c.getWidth()) + "\t" + juce::String (c.getHeight()) + "\t"
                                            + benchEditor190zy (c, firstPaint, firstPaintMs, heapOpen, rssOpen, paintMedian);
            if (baseCheck) // (round 190zy-A, after the picture and the measures: it changes the editor's state)
                baseRows.add (editorBaseCheck190zy (c, id, kind == "fx"));
            index.add (kind + "\t" + id + "\t" + name + "\t" + lynx::shot::file (file).getFileName() + "\t" + juce::String (c.getWidth()) + "\t"
                       + juce::String (c.getHeight()) + "\t" + note);
            ++made;
        };
        forEachEditor190zg (wanted, [&] (juce::Component& c, const juce::String& kind, const juce::String& name, const juce::String& note) { save (c, kind, name, note); },
                            [&] (const juce::String& kind, const juce::String& name, const juce::String& note) {
                                index.add (kind + "\t" + kind + "-" + slug (name) + "\t" + name + "\t\t0\t0\t" + note);
                                ++failed;
                            });
        // round 190zj (sub-round fxui): the editors whose page follows the slot's state, in a second state each:
        // Distructor's module pages (Aperture, a low shelf, a chorus, an empty place) and Prism's Live EQ Three face
        // (integration 5: after round 190zg's forEachEditor190zg, so only --editorshots makes them, as 190zj had it)
        for (const auto& variant : { juce::String ("Distructor modules"), juce::String ("EQ Three face") })
        {
            if (! wanted (variant))
                continue;
            const auto distr = variant.startsWith ("Distructor");
            auto slot = lynx::natives::newEffect (distr ? lynx::EffectKind::distructor : lynx::EffectKind::prismMultiband, lynx::flStudioAccess());
            if (! slot)
                continue;
            if (distr)
            {
                const auto* t = lynx::stateparams::tableFor (lynx::EffectKind::distructor);
                auto bytes = slot->state.vec();
                namespace ds = lynx::distructor;
                for (const auto& [index, raw] : std::vector<std::pair<int, int>> { { ds::stateControlIndex (0, 0), 0 }, { ds::stateControlIndex (0, 2), 15 },
                                                                                  { ds::stateControlIndex (1, 0), 1 }, { ds::stateControlIndex (1, 3), 19 },
                                                                                  { ds::stateControlIndex (2, 0), 2 }, { ds::stateControlIndex (2, 8), 2 } })
                    bytes = t->with (bytes, index, raw);
                if (const auto s = ds::parseBlob (bytes); s && s->modules.size() == 4) // (the fourth place empty: FL's "+")
                {
                    auto st = *s;
                    st.modules.pop_back();
                    bytes = ds::serialize (st);
                }
                slot->state = bytes;
            }
            else
            {
                slot->params[(std::size_t) lynx::dyn::prism::eqThreeFace] = 1.0f;
                slot->params[(std::size_t) lynx::dyn::prism::eqThreeKill0 + 1] = 1.0f; // (M killed)
                for (const auto& [p, v] : lynx::dyn::prism::eqThreeEdit (slot->params, lynx::dyn::prism::eqThreeKill0 + 1, 1.0f))
                    slot->params[(std::size_t) p] = v;
            }
            lynx::AudioEngine offline (false);
            auto song = lynx::Song::makeDefault();
            song.mixer.resize (2);
            song.mixer[1].effects.assign (1, *slot);
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            benchOpenStart190zy (offline);
            auto editor = lynx::makeNativeEffectEditor (offline, 1, 0, 1.0f, 0);
            if (editor == nullptr)
                continue;
            editor->setVisible (true);
            offline.dispatchPendingMessages();
            benchOpenEnd190zy();
            save (*editor, "fx", variant, "native (round 190zj variant)");
            editor.reset();
            benchAfterClose190zy (offline);
        }
        editorShots190zv (outdir, wanted, save);
        // round 190zz-A: Distructor's module bar and peak meters, with FL's own states of round 190zv's captions (the folder in
        // LYNX_DISTR_STATES: distr_C.bin = three choruses and a speaker, distr_A16.bin = two modules, raw FL 0xD5 states), at
        // 100 % and 150 %, and the meters with a synthetic signal (setNativeEditorDemo)
        for (const auto& variant : { juce::String ("Distructor FL C"), juce::String ("Distructor FL C 150"), juce::String ("Distructor FL A16"),
                                     juce::String ("Distructor FL A16 150"), juce::String ("Distructor meters") })
        {
            if (! wanted (variant))
                continue;
            const auto dir = juce::File (juce::SystemStats::getEnvironmentVariable ("LYNX_DISTR_STATES", {}));
            const auto name = variant.contains ("A16") ? juce::String ("distr_A16.bin") : juce::String ("distr_C.bin");
            juce::MemoryBlock raw;
            if (! dir.getChildFile (name).loadFileAsData (raw))
                continue;
            const std::vector<std::uint8_t> flState ((const std::uint8_t*) raw.getData(), (const std::uint8_t*) raw.getData() + raw.getSize());
            const auto st = lynx::distructor::parse (flState);
            if (! st)
                continue;
            auto slot = lynx::natives::newEffect (lynx::EffectKind::distructor, lynx::flStudioAccess());
            if (! slot)
                continue;
            slot->state = lynx::distructor::packBlob (flState, {});
            lynx::distructor::toParams (*st, slot->params.data());
            lynx::AudioEngine offline (false);
            auto song = lynx::Song::makeDefault();
            song.mixer.resize (2);
            song.mixer[1].effects.assign (1, *slot);
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            const auto demo = variant.contains ("meters");
            lynx::setNativeEditorDemo (demo);
            auto editor = lynx::makeNativeEffectEditor (offline, 1, 0, variant.endsWith ("150") ? 1.5f : 1.0f, 0);
            if (editor != nullptr)
            {
                editor->setVisible (true);
                offline.dispatchPendingMessages();
                save (*editor, "fx", variant, "native (round 190zz-A variant)");
            }
            lynx::setNativeEditorDemo (false);
        }
        outdir.getChildFile ("index.tsv").replaceWithText (index.joinIntoString ("\n") + "\n");
        if (paints > 0)
            outdir.getChildFile ("paint.tsv").replaceWithText (paintRows.joinIntoString ("\n") + "\n");
        if (editorBench190zy != nullptr)
        {
            outdir.getChildFile ("bench.tsv").replaceWithText (editorBench190zy->rows.joinIntoString ("\n") + "\n");
            // what the run left in memory after every editor closed, then after the skin's editor caches are emptied (as
            // EditorCacheUse does a while after the last editor closes)
            juce::String memory;
            memory << "heap_kept_after_all_editors\t" << (heapBytes190zy() - editorBench190zy->heapStart) << "\nrss_kept_after_all_editors\t"
                   << (rssBytes190zy() - editorBench190zy->rssStart) << "\n";
            lynx::skin::releaseEditorCaches();
            memory << "heap_kept_after_release\t" << (heapBytes190zy() - editorBench190zy->heapStart) << "\nrss_kept_after_release\t"
                   << (rssBytes190zy() - editorBench190zy->rssStart) << "\n";
            outdir.getChildFile ("memory.txt").replaceWithText (memory);
        }
        if (baseCheck)
            outdir.getChildFile ("basecheck.tsv").replaceWithText (baseRows.joinIntoString ("\n") + "\n");
        editorBench190zy.reset();
        benchCounter190zy.reset();
        outdir.getChildFile ("textfit.txt").replaceWithText (textFitLog().joinIntoString ("\n") + "\n");
        const auto log = juce::SystemStats::getEnvironmentVariable ("LYNX_TEXTFIT_LOG", {});
        if (log.isNotEmpty())
            juce::File (log).replaceWithText ("window\tcomponent\tlang\tkind\ttext\tneeded_px\tavailable_px\n" + textFitRows().joinIntoString ("\n")
                                              + (textFitRows().isEmpty() ? "" : "\n"));
        outdir.getChildFile ("report.txt").replaceWithText ("editors=" + juce::String (made) + "\nnot_made=" + juce::String (failed) + "\nresult="
                                                            + (made > 0 ? "OK" : "FAIL (no editor)") + "\n");
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return made > 0;
    }
