    // Round 190zd (review of PR #448, test only): where the click lands with PR #448's PDC shift. `LYNX --metronomepdc190zd
    // <report>` writes one line per case and "metronomepdc190zd=OK" when every case is where it should be.
    //  - unit: lynx::Metronome on its own Transport at 140 bpm 4/4, the audio callback's count-in split mimicked. Each click
    //    is found by its first samples: the voice is monophonic and a trigger restarts the sound, so a click's first
    //    samples are exact whatever came before (a second trigger 50 ms after the first one is found too).
    //  - engine: AudioEngine::renderOffline with the click in. A real latency on an insert comes from LYNX's Hardware
    //    insert, which renders its dry signal at its round trip offline (and reports it to the PDC); the music is a Sampler
    //    channel hitting every beat. The click should leave with the music.
    struct Prtest190zdClick
    {
        int at = 0;
        bool accent = false;
    };
    static std::vector<Prtest190zdClick> prtest190zdUnit (double rate, double startTick, int offset, double countIn, int block,
                                                          bool bypassWhenIdle, bool recording, double seconds = 3.0)
    {
        using namespace lynx;
        Transport t;
        t.sampleRate = rate;
        t.bpm = 140.0;
        t.beatsPerBar = 4;
        t.beatUnit = 4;
        t.songMode = false;
        t.metronome = true;
        t.metronomeSound = 1;
        t.metronomeVolume = 1.0f;
        t.positionTicks = startTick;
        t.countIn = countIn;
        t.playing = countIn <= 0.0;
        t.recording = recording;
        t.metronomeOffsetSamples = offset;
        t.metronomeOffsetBypassWhenRecording = bypassWhenIdle;
        Metronome m (t, juce::File());
        m.prepare (rate, block);
        const auto total = (int) (rate * seconds);
        std::vector<float> out ((std::size_t) total, 0.0f);
        for (int done = 0; done < total;)
        {
            auto n = std::min (block, total - done);
            const auto left = t.countIn.load();
            const auto counting = left > 0.0 && ! t.playing.load();
            const auto tps = t.ticksPerSample();
            if (counting) // (AudioEngine's callback: the block is split where the count-in ends)
                n = std::max (1, std::min (n, (int) std::ceil (left / tps - 1.0e-6)));
            m.render (m.bufferLeft(), m.bufferRight(), n);
            std::copy (m.bufferLeft(), m.bufferLeft() + n, out.begin() + done);
            if (counting)
            {
                if (left - n * tps <= 1.0e-6)
                {
                    t.countIn = 0.0;
                    t.playing = true;
                }
                else
                    t.countIn = left - n * tps;
            }
            else
                t.positionTicks = t.positionTicks.load() + n * tps;
            done += n;
        }
        // the click's first samples, accented (downbeat) and not
        const auto level = controls::metronomeGain (1.0);
        const auto reference = [&] (bool accent) {
            metronome::Voice v;
            v.setOutputRate (rate);
            v.trigger (&m.sound (1), accent);
            std::vector<float> r;
            int nonZero = 0;
            while ((int) r.size() < 4096 && (nonZero < 24 || r.size() < 32))
            {
                float l = 0.0f, rr = 0.0f;
                if (! v.next (level, l, rr))
                    break;
                r.push_back (l);
                nonZero += l != 0.0f ? 1 : 0;
            }
            return r;
        };
        const auto accent = reference (true), plain = reference (false);
        const auto matches = [&out] (int at, const std::vector<float>& r) {
            if (r.empty() || at + (int) r.size() > (int) out.size())
                return false;
            return std::equal (r.begin(), r.end(), out.begin() + at);
        };
        std::vector<Prtest190zdClick> clicks;
        for (int i = 0; i < total; ++i)
        {
            if (matches (i, accent))
                clicks.push_back ({ i, true });
            else if (matches (i, plain))
                clicks.push_back ({ i, false });
        }
        return clicks;
    }
    static std::vector<int> prtest190zdOnsets (const std::vector<float>& x, int quiet = 1000)
    {
        std::vector<int> at;
        auto q = quiet;
        for (int i = 0; i < (int) x.size(); ++i)
        {
            if (std::abs (x[(std::size_t) i]) > 1.0e-4f)
            {
                if (q >= quiet)
                    at.push_back (i);
                q = 0;
            }
            else
                ++q;
        }
        return at;
    }
    // A song at 140 bpm with nothing in it but: a Hardware insert of `latency` samples (and `manualMs` of FL's manual track
    // latency) on insert `latencyTrack` (> 0), the Master's own limiter when `masterLimiter`, insert 1 routed to insert 3
    // instead of the Master when `chain`, and a Sampler channel on insert `musicTrack` (>= 0) hitting the four beats of a bar
    static lynx::Song prtest190zdSong (const juce::File& wav, int musicTrack, int latencyTrack, int latency, float manualMs, bool chain,
                                       bool masterLimiter, bool bypassWhenIdle)
    {
        auto song = lynx::Song::makeDefault();
        song.bpm = 140.0;
        song.channels.clear();
        song.playlist.clear();
        for (auto& p : song.patterns)
            p.notes.clear();
        if (! masterLimiter)
            song.mixer[0].effects.clear();
        if (latencyTrack > 0)
        {
            if (latency > 0)
            {
                auto fx = lynx::makeEffectSlot (lynx::EffectKind::hardwareInsert);
                fx.params[lynx::hwinsert::roundTrip] = lynx::hwinsert::roundTripValue (latency);
                song.mixer[(std::size_t) latencyTrack].effects.push_back (fx);
            }
            song.mixer[(std::size_t) latencyTrack].latencyMs = manualMs;
            if (bypassWhenIdle)
                song.mixer[(std::size_t) latencyTrack].latencyBypass = lynx::LatencyBypass::whenRecordingOrStopped;
        }
        if (chain)
        {
            song.mixer[1].toMaster = false;
            lynx::MixerSend send;
            send.target = 3;
            song.mixer[1].sends.push_back (send);
            if (bypassWhenIdle)
                song.mixer[3].latencyBypass = lynx::LatencyBypass::whenRecordingOrStopped;
        }
        if (musicTrack >= 0)
        {
            lynx::ChannelDef d;
            d.instrument = lynx::InstrumentKind::sampler;
            d.samplePath = wav.getFullPathName().toStdString();
            d.mixerTrack = musicTrack;
            song.channels.push_back (d);
            for (int k = 0; k < 4; ++k)
            {
                lynx::Note note;
                note.start = (std::int64_t) k * lynx::ppq;
                note.length = lynx::ppq / 4;
                note.channel = 0;
                note.key = 60;
                note.velocity = 0.8f;
                song.patterns[0].notes.push_back (note);
            }
        }
        return song;
    }
    struct Prtest190zdRender
    {
        std::vector<int> onsets;
        int inAlign = -1, offset = -1, total = -1;
        bool bypass = false;
    };
    static Prtest190zdRender prtest190zdRender (lynx::Song song, double rate, int metronomeTrack, bool click)
    {
        Prtest190zdRender result;
        lynx::AudioEngine e (false);
        e.setSong (std::move (song));
        e.dispatchPendingMessages();
        auto& t = e.getTransport();
        t.metronome = click;
        t.metronomeSound = 1;
        e.setMetronomeTrack (metronomeTrack);
        lynx::AudioEngine::RenderOptions o;
        o.seconds = 2.0;
        o.sampleRate = rate;
        o.pluginWarmUp = false;
        o.includeMetronome = click;
        std::vector<float> out;
        out.reserve ((std::size_t) (rate * 3.0));
        o.capture = [&out] (const float* l, const float*, int n) { out.insert (out.end(), l, l + n); };
        e.renderOffline (o);
        const auto& plan = e.getPdcPlan();
        result.inAlign = metronomeTrack < (int) plan.inAlign.size() ? plan.inAlign[(std::size_t) metronomeTrack] : -1;
        result.offset = t.metronomeOffsetSamples.load();
        result.bypass = t.metronomeOffsetBypassWhenRecording.load();
        result.total = plan.total;
        result.onsets = prtest190zdOnsets (out);
        return result;
    }
    static int prtest190zdMetronome (juce::String& log)
    {
        int failures = 0;
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail) {
            log << (ok ? "ok   " : "FAIL ") << what << ": " << detail << "\n";
            failures += ok ? 0 : 1;
        };
        const auto list = [] (const std::vector<Prtest190zdClick>& c, double rate) {
            juce::String s;
            for (std::size_t i = 0; i < c.size() && i < 7; ++i)
                s << (i > 0 ? " " : "") << c[i].at << (c[i].accent ? "A" : "") << " (" << juce::String ((double) c[i].at / rate, 4) << ")";
            return s;
        };
        const auto onsets = [] (const std::vector<int>& c, double rate) {
            juce::String s;
            for (std::size_t i = 0; i < c.size() && i < 5; ++i)
                s << (i > 0 ? " " : "") << c[i] << " (" << juce::String ((double) c[i] / rate, 4) << " s)";
            return s;
        };
        // ---- unit: the Metronome on its own (140 bpm: a beat is 60 / 140 s) ----
        for (const auto rate : { 44100.0, 48000.0 })
            for (const auto block : { 64, 256, 1024 })
            {
                const auto beat = 60.0 / 140.0 * rate;
                const auto tps = 140.0 * lynx::ppq / (60.0 * rate);
                const auto tag = juce::String (rate / 1000.0, 1) + " kHz / " + juce::String (block) + ": ";
                // expected: clicks at `first` + k beats (accent every 4th from `accentAt`), nothing else
                const auto expect = [&] (const juce::String& what, const std::vector<Prtest190zdClick>& c, double first, int count, int accentFrom) {
                    auto ok = (int) c.size() >= count;
                    for (int k = 0; ok && k < count; ++k)
                    {
                        const auto want = first + k * beat;
                        ok = std::abs ((double) c[(std::size_t) k].at - want) <= 1.0 && c[(std::size_t) k].accent == ((k - accentFrom) % 4 == 0 && k >= accentFrom);
                    }
                    check (tag + what, ok, "clicks at " + list (c, rate) + " (want " + juce::String (first, 1) + " + k * " + juce::String (beat, 2) + " samples)");
                };
                const auto ms = [rate] (double m) { return (int) std::lround (m * rate / 1000.0); };
                expect ("offset 0, start on beat 1", prtest190zdUnit (rate, 0.0, 0, 0.0, block, false, false), 0.0, 6, 0);
                expect ("offset 50 ms, start on beat 1", prtest190zdUnit (rate, 0.0, ms (50.0), 0.0, block, false, false), ms (50.0), 6, 0);
                expect ("offset 6.25 ms, start on beat 1", prtest190zdUnit (rate, 0.0, ms (6.25), 0.0, block, false, false), ms (6.25), 6, 0);
                // a start 3 ms into beat 2: with 6.25 ms the shifted first sample is in beat 1, so the crossing into beat 2 clicks
                // (3.25 ms later); with 2 ms it stays in beat 2 and clicks at once, as without a shift
                {
                    const auto start = lynx::ppq + 3.0e-3 * rate * tps;
                    const auto c = prtest190zdUnit (rate, start, ms (6.25), 0.0, block, false, false);
                    check (tag + "offset 6.25 ms, start 3 ms into beat 2", ! c.empty() && std::abs (c[0].at - (ms (6.25) - 3.0e-3 * rate)) <= 1.0 && ! c[0].accent,
                           "clicks at " + list (c, rate));
                    const auto d = prtest190zdUnit (rate, start, ms (2.0), 0.0, block, false, false);
                    check (tag + "offset 2 ms, start 3 ms into beat 2 (stays in beat 2: at once, as before)", ! d.empty() && d[0].at == 0 && ! d[0].accent
                                                                                                                  && (d.size() < 2 || std::abs (d[1].at - (beat - 3.0e-3 * rate + ms (2.0))) <= 1.0),
                           "clicks at " + list (d, rate));
                }
                // count-in of one bar (4 beats), then the song
                expect ("count-in 1 bar, offset 0", prtest190zdUnit (rate, 0.0, 0, 4.0 * lynx::ppq, block, false, true), 0.0, 6, 0);
                expect ("count-in 1 bar, offset 50 ms", prtest190zdUnit (rate, 0.0, ms (50.0), 4.0 * lynx::ppq, block, false, false), ms (50.0), 6, 0);
                expect ("count-in 1 bar, offset 6.25 ms", prtest190zdUnit (rate, 0.0, ms (6.25), 4.0 * lynx::ppq, block, false, false), ms (6.25), 6, 0);
                // "When recording or not playing": no shift while recording (the renderer skips that track's compensation)
                expect ("bypass when recording, recording, offset 50 ms", prtest190zdUnit (rate, 0.0, ms (50.0), 0.0, block, true, true), 0.0, 6, 0);
                expect ("bypass when recording, count-in + recording, offset 50 ms", prtest190zdUnit (rate, 0.0, ms (50.0), 4.0 * lynx::ppq, block, true, true), 0.0, 6, 0);
                expect ("bypass when recording, playing (not recording), offset 50 ms", prtest190zdUnit (rate, 0.0, ms (50.0), 0.0, block, true, false), ms (50.0), 6, 0);
            }

        // ---- engine: offline renders, the click against the music ----
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-metronomepdc190zd");
        folder.createDirectory();
        const auto wav = folder.getChildFile ("hit.wav");
        {
            wav.deleteFile();
            juce::WavAudioFormat format;
            if (auto stream = wav.createOutputStream())
                if (std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), 44100.0, 1, 16, {}, 0)); writer != nullptr)
                {
                    stream.release();
                    juce::AudioBuffer<float> b (1, 1000);
                    for (int i = 0; i < 1000; ++i)
                        b.setSample (0, i, 0.5f);
                    writer->writeFromAudioSampleBuffer (b, 0, 1000);
                }
        }
        for (const auto rate : { 44100.0, 48000.0 })
        {
            const auto tag = juce::String (rate / 1000.0, 1) + " kHz render: ";
            const auto beat = 60.0 / 140.0 * rate;
            const auto first = [] (const Prtest190zdRender& r) { return r.onsets.empty() ? -1 : r.onsets.front(); };
            // none: no latency anywhere, the click on the Master: at 0
            {
                const auto r = prtest190zdRender (prtest190zdSong (wav, -1, 0, 0, 0.0f, false, false, false), rate, 0, true);
                check (tag + "no PDC, click on the Master", first (r) == 0 && r.offset == 0, "onsets " + onsets (r.onsets, rate) + ", offset " + juce::String (r.offset));
            }
            // the Master's own limiter (its look-ahead delays the click and the music alike; no shift). (The engine's plan
            // stays at the rate it was published at, 44.1 kHz here: compared with the music, not with the plan's PDC.)
            {
                const auto r = prtest190zdRender (prtest190zdSong (wav, -1, 0, 0, 0.0f, false, true, false), rate, 0, true);
                const auto music = prtest190zdRender (prtest190zdSong (wav, 0, 0, 0, 0.0f, false, true, false), rate, 0, false);
                check (tag + "Master limiter only, click and music on the Master", r.offset == 0 && first (r) > 0 && std::abs (first (r) - first (music)) <= 3,
                       "click " + onsets (r.onsets, rate) + " | music " + onsets (music.onsets, rate) + " | offset " + juce::String (r.offset)
                           + ", plan PDC " + juce::String (r.total));
            }
            // a latency of 50 ms / 6.25 ms on insert 1 (where the music plays), the click on the Master, on insert 1, on
            // insert 2 (an empty insert) and on insert 3 (insert 1 routed into it)
            for (const auto latencyMs : { 50.0, 6.25 })
            {
                const auto latency = (int) std::lround (latencyMs * rate / 1000.0);
                for (const auto [clickTrack, chain] : { std::pair { 0, false }, std::pair { 1, false }, std::pair { 2, false }, std::pair { 3, true } })
                {
                    const auto music = prtest190zdRender (prtest190zdSong (wav, 1, 1, latency, 0.0f, chain, false, false), rate, clickTrack, false);
                    const auto click = prtest190zdRender (prtest190zdSong (wav, -1, 1, latency, 0.0f, chain, false, false), rate, clickTrack, true);
                    auto aligned = ! music.onsets.empty() && music.onsets.size() >= 3 && click.onsets.size() >= 3;
                    for (std::size_t k = 0; aligned && k < 3; ++k)
                        aligned = std::abs (music.onsets[k] - click.onsets[k]) <= 3 && std::abs (click.onsets[k] - (latency + k * beat)) <= 3;
                    check (tag + juce::String (latencyMs) + " ms on insert 1, click on " + (clickTrack == 0 ? juce::String ("the Master") : "insert " + juce::String (clickTrack))
                               + (chain ? " (insert 1 -> 3)" : ""),
                           aligned,
                           "music " + onsets (music.onsets, rate) + " | click " + onsets (click.onsets, rate) + " | inAlign " + juce::String (click.inAlign)
                               + ", offset " + juce::String (click.offset) + ", PDC " + juce::String (click.total));
                }
            }
            // FL's manual track latency (50 ms on insert 1, no real delay): the other paths wait for it; the click on the
            // Master is shifted by it as the music of the other inserts is (both by the plan's samples: the engine's plan was
            // published at 44.1 kHz, so 2205 samples in a 48 kHz render too; pre-existing, the click and the music agree)
            {
                const auto r = prtest190zdRender (prtest190zdSong (wav, -1, 1, 0, 50.0f, false, false, false), rate, 0, true);
                const auto other = prtest190zdRender (prtest190zdSong (wav, 2, 1, 0, 50.0f, false, false, false), rate, 0, false);
                check (tag + "manual latency 50 ms on insert 1, click on the Master, music on insert 2",
                       r.offset > 0 && std::abs (first (r) - r.offset) <= 3 && std::abs (first (other) - first (r)) <= 3,
                       "click " + onsets (r.onsets, rate) + " | music " + onsets (other.onsets, rate) + " | offset " + juce::String (r.offset) + ", PDC " + juce::String (r.total));
            }
            // "When recording or not playing" on the click's track: an export plays, so the shift stays
            {
                const auto latency = (int) std::lround (50.0 * rate / 1000.0);
                const auto r = prtest190zdRender (prtest190zdSong (wav, -1, 1, latency, 0.0f, true, false, true), rate, 3, true);
                check (tag + "50 ms, insert 1 -> 3, insert 3 bypasses when recording / stopped, click on insert 3 (playing)",
                       std::abs (first (r) - latency) <= 3 && r.bypass,
                       "click " + onsets (r.onsets, rate) + " | offset " + juce::String (r.offset) + ", bypass flag " + juce::String ((int) r.bypass));
            }
        }
        folder.deleteRecursively();
        return failures;
    }
