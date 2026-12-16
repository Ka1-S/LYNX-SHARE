    // Round 190zo-C (0.1.35 resource fixes after the plugin resource audit 190zl, items 4 and 10), through the real
    // SampleLibrary on files made here; no window is opened. Included in the app class of Main.cpp; --resfix190zoCtest
    // <report> and --selftest "resfix190zoC".
    //  - the decoded copies of long samples (*.L.pcm / *.R.pcm) are written under temporary names and renamed once
    //    complete (no fsync on the loading thread): the files under the cache's names are whole and pass their hash, no
    //    temporary file is left, a stereo file with equal channels keeps one channel (.R.same), a second load maps them
    //    without writing, a half-written temporary file beside them is never taken for the copy, and stale temporary files
    //    (an hour old) are pruned while fresh ones (another LYNX writing now) stay;
    //  - the RAM budget of the decoded samples (SampleLibrary::setRamBudget): past it, a sample only audio clips play is
    //    mapped from the disk cache with the same floats, loop and markers as the RAM decode; one other players read stays
    //    in RAM; a budget-mapped sample asked for when it is no longer clip-only is read into RAM again;
    //  - core/CacheView.h's RAM budget choices, and the RAM readout's breakdown rows.
    juce::String resfix190zoCCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok) {
            log << (ok ? "ok   " : "FAIL ") << what << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto cache = SampleLibrary::cacheFolder();
        const auto dir = cache.getParentDirectory().getChildFile ("selftest-190zoC-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
        dir.createDirectory();
        const auto writeWav = [&dir] (const juce::String& name, int channels, double seconds, bool sameChannels, float pitch, bool withLoop) {
            const auto wav = dir.getChildFile (name);
            const auto frames = (int) (44100.0 * seconds);
            juce::WavAudioFormat format;
            juce::AudioBuffer<float> audio (channels, frames);
            for (int i = 0; i < frames; ++i)
            {
                audio.setSample (0, i, 0.4f * std::sin (pitch * (float) i) + 0.2f * std::sin (0.0071f * (float) i));
                if (channels > 1)
                    audio.setSample (1, i, sameChannels ? audio.getSample (0, i) : 0.3f * std::sin (0.017f * (float) i) - 0.25f * std::sin (pitch * 0.5f * (float) i));
            }
            juce::StringPairArray meta;
            if (withLoop)
            {
                meta.set ("NumSampleLoops", "1");
                meta.set ("Loop0Type", "0");
                meta.set ("Loop0Start", "11025");
                meta.set ("Loop0End", "88199");
                meta.set ("NumCuePoints", "2");
                meta.set ("Cue0Identifier", "1");
                meta.set ("Cue0Offset", "22050");
                meta.set ("Cue1Identifier", "2");
                meta.set ("Cue1Offset", "66150");
            }
            std::unique_ptr<juce::OutputStream> out (wav.createOutputStream().release());
            if (auto* w = format.createWriterFor (out.get(), 44100.0, (unsigned int) channels, 16, meta, 0))
            {
                out.release();
                std::unique_ptr<juce::AudioFormatWriter> writer (w);
                writer->writeFromAudioSampleBuffer (audio, 0, frames);
            }
            return wav;
        };
        // what a plain read of the file gives (the floats any decode must hand over)
        const auto reference = [] (const juce::File& wav) {
            juce::AudioFormatManager formats;
            formats.registerBasicFormats();
            std::vector<float> v;
            if (const std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (wav)); r != nullptr)
            {
                const auto frames = (int) r->lengthInSamples;
                const auto channels = juce::jmin (2, (int) r->numChannels);
                juce::AudioBuffer<float> b (channels, frames);
                r->read (&b, 0, frames, 0, true, channels > 1);
                for (int c = 0; c < channels; ++c)
                    v.insert (v.end(), b.getReadPointer (c), b.getReadPointer (c) + frames);
            }
            return v;
        };
        const auto samplesOf = [] (const SampleData& d) {
            std::vector<float> v (d.leftData(), d.leftData() + d.frames());
            if (d.isStereo())
                v.insert (v.end(), d.rightData(), d.rightData() + d.frames());
            return v;
        };
        SampleLibrary library;
        const auto inlineBefore = false;
        SampleLibrary::setInlineCacheChecks (false); // (the copies found again are checked after the open, as in the app)

        // --- item 4: the decoded copies of long samples -------------------------------------------------------------
        {
            const auto two = writeWav ("long-two.wav", 2, 31.0, false, 0.031f, false);
            const auto same = writeWav ("long-same.wav", 2, 31.0, true, 0.023f, false);
            const auto refTwo = reference (two), refSame = reference (same);
            std::vector<float> got;
            {
                const auto a = library.load (two.getFullPathName());
                const auto b = library.load (same.getFullPathName());
                check ("31 s stereo: mapped from the disk cache, the floats of a plain read", a != nullptr && a->isMapped() && samplesOf (*a) == refTwo);
                check ("31 s, equal channels: mapped, stereo, the floats of a plain read", b != nullptr && b->isMapped() && b->isStereo() && samplesOf (*b) == refSame);
            }
            const auto frames = (std::int64_t) (44100.0 * 31.0);
            // this check's own copies, by the names SampleLibrary::loadStreamed gives them (path | size | modification
            // time; a WAV: no decoder suffix). In the full --selftest (and CI's parallel legs) other checks and processes
            // write copies of the same floats into the same cache in the same minutes: counting by time or by content
            // found 4-5 (round 190zo lead).
            const auto copyOf = [&cache] (const juce::File& wav, const char* side) {
                const auto key = juce::String::toHexString ((wav.getFullPathName() + "|" + juce::String (wav.getSize()) + "|"
                                                             + juce::String (wav.getLastModificationTime().toMilliseconds())).hashCode64());
                return cache.getChildFile (key + side);
            };
            int whole = 0;
            const auto wholeWith = [&] (const juce::File& f, const float* expected) {
                juce::MemoryBlock block;
                if (! f.loadFileAsData (block) || cachecheck::pcm::verify (block.getData(), block.getSize(), 44100.0, frames, true) != cachecheck::Verdict::ok)
                    return false;
                const auto* samples = reinterpret_cast<const float*> (static_cast<const char*> (block.getData()) + cachecheck::pcm::headerBytes);
                return std::memcmp (samples, expected, (std::size_t) frames * sizeof (float)) == 0;
            };
            const auto twoLeft = copyOf (two, ".L.pcm");
            if (refTwo.size() >= (std::size_t) frames * 2 && wholeWith (twoLeft, refTwo.data()))
                ++whole;
            if (refTwo.size() >= (std::size_t) frames * 2 && wholeWith (copyOf (two, ".R.pcm"), refTwo.data() + frames))
                ++whole;
            if (! refSame.empty() && wholeWith (copyOf (same, ".L.pcm"), refSame.data()))
                ++whole;
            check ("the copies under the cache's names are whole and pass their hash (3 files: L + R, and L of the equal pair; found "
                       + juce::String (whole) + ")",
                   whole == 3);
            const auto ownFiles = [&cache, &copyOf, &two, &same] (const char* pattern) {
                juce::Array<juce::File> list;
                for (const auto& wav : { two, same })
                    list.addArray (cache.findChildFiles (juce::File::findFiles, false,
                                                         copyOf (wav, "").getFileName() + pattern));
                return list;
            };
            check ("the equal pair keeps one channel (.R.same beside its left file)",
                   copyOf (same, ".R.same").existsAsFile() && ! copyOf (same, ".R.pcm").exists() && ownFiles ("*.R.same").size() == 1);
            check ("no temporary file is left in the cache folder", ownFiles ("*.tmp").isEmpty());

            // found again: mapped without writing
            library.forget (two.getFullPathName());
            const auto pcmBefore = ownFiles ("*.pcm").size();
            {
                const auto a = library.load (two.getFullPathName());
                check ("loaded again: mapped from the same files, nothing written", a != nullptr && a->isMapped() && samplesOf (*a) == refTwo
                                                                                         && ownFiles ("*.pcm").size() == pcmBefore);
            }
            SampleLibrary::waitForCacheChecks (20000);

            // a half-written temporary file beside the copy (a write cut short) is never taken for it
            library.forget (two.getFullPathName());
            if (twoLeft != juce::File())
            {
                const auto rightName = twoLeft.getSiblingFile (twoLeft.getFileName().replace (".L.pcm", ".R.pcm"));
                const auto partial = twoLeft.getSiblingFile (twoLeft.getFileName() + ".00c0ffee.tmp");
                juce::MemoryBlock head;
                twoLeft.loadFileAsData (head);
                head.setSize (head.getSize() / 3);
                partial.replaceWithData (head.getData(), head.getSize());
                const auto deleted = twoLeft.deleteFile() && rightName.deleteFile();
                {
                    const auto a = library.load (two.getFullPathName());
                    check ("copy gone, a third of it in a temporary file: decoded again, the floats of a plain read",
                           deleted && a != nullptr && a->isMapped() && samplesOf (*a) == refTwo && twoLeft.existsAsFile());
                }
                check ("the half-written file was left alone (not renamed, not mapped)", partial.existsAsFile() && partial.getSize() == (juce::int64) head.getSize());
                partial.deleteFile();
            }
            library.forget (two.getFullPathName());
            library.forget (same.getFullPathName());

            // stale temporary files go at the prune, fresh ones stay
            const auto stale = cache.getChildFile ("0000feedbeef0000.L.pcm.0123.tmp"), fresh = cache.getChildFile ("0000feedbeef0000.L.pcm.4567.tmp");
            stale.replaceWithText ("x");
            fresh.replaceWithText ("x");
            stale.setLastModificationTime (juce::Time::getCurrentTime() - juce::RelativeTime::hours (2));
            SampleLibrary::prunePcmCache ((juce::int64) 1 << 50);
            check ("prune: a 2-hour-old temporary file goes, a fresh one stays", ! stale.existsAsFile() && fresh.existsAsFile());
            fresh.deleteFile();
        }

        // --- item 10: the RAM budget ----------------------------------------------------------------------------------
        {
            const auto a = writeWav ("short-a.wav", 2, 5.0, false, 0.041f, false);
            const auto b = writeWav ("short-b.wav", 2, 5.0, false, 0.029f, true);
            const auto c = writeWav ("short-c.wav", 2, 5.0, false, 0.037f, false);
            const auto pa = a.getFullPathName(), pb = b.getFullPathName(), pc = c.getFullPathName();
            SampleLibrary::setRamBudget (0);
            SampleLibrary::setMappablePaths ({});
            // B decoded into RAM with no budget: what the mapped copy must equal
            std::vector<float> refB;
            std::int64_t loopStart = -2, loopEnd = -2;
            std::vector<std::int64_t> markers;
            {
                const auto ram = library.load (pb);
                check ("no budget: a 5 s sample is in RAM", ram != nullptr && ! ram->isMapped());
                if (ram != nullptr)
                    refB = samplesOf (*ram), loopStart = ram->loopStart, loopEnd = ram->loopEnd, markers = ram->markerStarts;
            }
            check ("the RAM decode read the file's loop and cue markers (11025..88200, 2 markers)", loopStart == 11025 && loopEnd == 88200 && markers.size() == 2);
            library.forget (pb);

            SampleLibrary::setMappablePaths ({ pa, pb });
            const auto heldA = library.load (pa);
            check ("A (clip-only, under the budget) in RAM", heldA != nullptr && ! heldA->isMapped());
            SampleLibrary::setRamBudget (SampleLibrary::memoryUse().sampleBytes + 1024 * 1024); // (B's 1.7 MB goes past it)
            {
                const auto mapped = library.load (pb);
                check ("B (clip-only) past the budget: mapped from the disk cache", mapped != nullptr && mapped->isMapped());
                check ("B mapped: the same floats, loop and markers as its RAM decode",
                       mapped != nullptr && samplesOf (*mapped) == refB && mapped->loopStart == loopStart && mapped->loopEnd == loopEnd && mapped->markerStarts == markers);
                const auto use = SampleLibrary::memoryUse();
                check ("memoryUse counts it as mapped by the budget", use.budgetMapped >= 1 && use.budgetMappedBytes >= (std::int64_t) refB.size() * 4);
                const auto other = library.load (pc);
                check ("C (another player reads it) past the budget: in RAM", other != nullptr && ! other->isMapped());
                // a project in which B is no longer clip-only: read into RAM again (the mapped one stays with its holder)
                SampleLibrary::setMappablePaths ({ pa });
                const auto again = library.load (pb);
                check ("B asked for when no longer clip-only: in RAM again, the same floats", again != nullptr && ! again->isMapped() && samplesOf (*again) == refB
                                                                                                    && mapped != nullptr && mapped->isMapped());
            }
            const auto resident = SampleLibrary::residentMappedBytes();
            check ("residentMappedBytes answers (" + juce::String (resident) + ")", resident >= -1);
            SampleLibrary::setRamBudget (0);
            SampleLibrary::setMappablePaths ({});
            for (const auto& p : { pa, pb, pc })
                library.forget (p);

            check ("RAM budget choices: auto / none / 5 -> 4 / 100 -> 32 / junk -> auto",
                   cacheview::parseRamBudgetGb ("auto") == 0 && cacheview::parseRamBudgetGb ("none") == -1 && cacheview::parseRamBudgetGb ("5\n") == 4
                       && cacheview::parseRamBudgetGb ("100") == 32 && cacheview::parseRamBudgetGb ("x") == 0 && cacheview::parseRamBudgetGb ("1") == 1);
            constexpr std::int64_t gib = 1024LL * 1024 * 1024;
            check ("RAM budget bytes: Automatic = a quarter (1 GB at least), none = no limit, 8 = 8 GB",
                   cacheview::ramBudgetBytes (0, 16 * gib) == 4 * gib && cacheview::ramBudgetBytes (0, 2 * gib) == gib && cacheview::ramBudgetBytes (-1, 16 * gib) == 0
                       && cacheview::ramBudgetBytes (8, 16 * gib) == 8 * gib);
        }

        // --- the RAM readout's breakdown rows -------------------------------------------------------------------------
        {
            toolbar::PerformanceMeter::MemoryParts p;
            constexpr std::int64_t mb = 1024 * 1024;
            p.self = 400 * mb, p.children = 120 * mb, p.childCount = 2;
            p.samplesRam = 100 * mb, p.samples = 12, p.stretchedRam = 20 * mb, p.mapped = 300 * mb, p.mappedResident = 50 * mb, p.mappedCount = 3;
            p.undo = 30 * mb, p.undoSteps = 7, p.ramBudget = 4096 * mb, p.diskCache = 900 * mb;
            const auto rows = toolbar::PerformanceMeter::breakdownRows (p);
            check ("breakdown: 8 rows; total 520 MB, samples 120 MB, mapped in memory 50 MB, the rest 200 MB, processes 120 MB",
                   rows.size() == 8 && rows[0][1] == "520 MB" && rows[1][1] == "120 MB" && rows[2][1] == "50 MB" && rows[4][1] == "200 MB" && rows[5][1] == "120 MB"
                       && rows[6][1] == "900 MB" && rows[7][1] == "4096 MB");
        }

        SampleLibrary::setInlineCacheChecks (inlineBefore);
        SampleLibrary::waitForCacheChecks (20000);
        dir.deleteRecursively();
        return result;
    }

    // --resfix190zoCshot <prefix> (round 190zo-C): the RAM readout's breakdown and Settings › General's Cache rows, off
    // screen at 100 % and @150 in en / de / ru / pt-BR (<prefix>-breakdown-<lang>[@150].png, <prefix>-settings-<lang>[@150].png),
    // with the text-fit check of both in all 14 languages in <prefix>-textfit.txt (a line per cut text; "none" when all fit)
    bool runResFix190zoCShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        juce::StringArray cuts;
        const auto before = i18n::current();
        lynx::AudioEngine offline (false);
        toolbar::PerformanceMeter meter;
        meter.setSize (150, 40);
        meter.memoryParts = [] {
            toolbar::PerformanceMeter::MemoryParts p;
            constexpr std::int64_t mb = 1024 * 1024;
            p.samplesRam = 412 * mb, p.samples = 87, p.stretchedRam = 64 * mb, p.mapped = 1210 * mb, p.mappedResident = 380 * mb, p.mappedCount = 24;
            p.undo = 46 * mb, p.undoSteps = 31, p.ramBudget = 4096 * mb, p.budgetMapped = 6, p.diskCache = 2300 * mb;
            p.self = 1210 * mb, p.children = 182 * mb, p.childCount = 3; // (fixed figures: the pictures don't depend on this process)
            return p;
        };
        for (const auto& language : i18n::languages())
        {
            const juce::String lang (language.id);
            i18n::apply (lang);
            const auto pictures = lang == "en" || lang == "de" || lang == "ru" || lang == "pt-BR";
            auto breakdown = meter.makeMemoryBreakdown();
            breakdown->setVisible (true);
            breakdown->resized();
            textFitLog().clear();
            checkTextFit (*breakdown, "breakdown " + lang);
            cuts.addArray (textFitLog());
            if (pictures && prefix.isNotEmpty())
            {
                savePng (breakdown->createComponentSnapshot (breakdown->getLocalBounds(), true, 1.0f), prefix + "-breakdown-" + lang + ".png");
                savePng (breakdown->createComponentSnapshot (breakdown->getLocalBounds(), true, 1.5f), prefix + "-breakdown-" + lang + "@150.png");
            }
            auto panel = makeSettingsPanel (offline, SettingsPage::general);
            juce::Component frame; // (as --windowshots: the panel at its own size)
            frame.setSize (panel->getWidth(), panel->getHeight());
            frame.addAndMakeVisible (*panel);
            panel->setTopLeftPosition (0, 0);
            // the Cache section: the panel scrolls; its content is the tallest child with the RAM budget row in it
            juce::Component* row = nullptr;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                if (auto* box = dynamic_cast<juce::ComboBox*> (&c); box != nullptr && box->getNumItems() == (int) std::size (cacheview::ramBudgetChoicesGb)
                                                                    && box->getItemId (box->getNumItems() - 1) == cacheview::ramBudgetNoLimit + 2)
                    row = &c;
                for (auto* child : c.getChildren())
                    if (row == nullptr)
                        find (*child);
            };
            find (*panel);
            if (row != nullptr)
            {
                auto* page = row->getParentComponent();
                // the page lays its rows out below its visible height (its holder scrolls it): made tall enough to paint
                // the Cache section, then laid out again
                if (row->getBottom() + 60 > page->getHeight())
                    page->setSize (page->getWidth(), row->getBottom() + 60);
                textFitLog().clear();
                checkTextFit (*page, "settings " + lang);
                for (const auto& line : textFitLog()) // (this round's rows only: the Cache section)
                    if (line.contains (tr ("Samples in RAM at most")))
                        cuts.add (line);
                // the Cache section: from 170 px above the RAM budget's row to 40 px under it
                const auto area = juce::Rectangle<int> (0, row->getY() - 170, page->getWidth(), row->getHeight() + 210).getIntersection (page->getLocalBounds());
                if (area.isEmpty())
                    cuts.add ("settings " + lang + " | the Cache section has no size (page " + page->getBounds().toString() + ", row " + row->getBounds().toString() + ")");
                else if (pictures && prefix.isNotEmpty())
                {
                    savePng (page->createComponentSnapshot (area, true, 1.0f), prefix + "-settings-" + lang + ".png");
                    savePng (page->createComponentSnapshot (area, true, 1.5f), prefix + "-settings-" + lang + "@150.png");
                }
            }
            else
                cuts.add ("settings " + lang + " | the RAM budget row was not found");
        }
        i18n::apply (before);
        juce::File (prefix + "-textfit.txt").replaceWithText (cuts.isEmpty() ? juce::String ("none\n") : cuts.joinIntoString ("\n") + "\n");
        return cuts.isEmpty();
    }
