    // Round 190yw (audit 0.1.35 G-presets:3.0 "no headless preset-load route: per-file time, batch checks"). Included in
    // the app class of Main.cpp, after AuditRoutes190wi.inc. Nothing here runs unless --presetload is on the command line.
    //   --presetload <preset file | folder> <report.txt>
    // Each preset is read the way the Browser / the Mixer / the rack read it (ui/BrowserComponent.cpp openFile,
    // ui/MixerComponent.cpp EffectsPanel::dropPreset, ui/RackEditor.cpp nodeFromFile): LYNX's generator presets
    // (genpresetui::read), LYNX's effect presets (core/EffectPresets.h), FL's mixer track states and LYNX's .lynxtrack
    // (mixerpresets::read), FL's generator presets (natives::channelFromAnyPreset, else synthFromFlPreset: LYNX's synth
    // approximation), FL's effect presets (effectFromFlPreset with the FL installation's data files), Live's .adv / .adg
    // (importLiveDevicePreset, else importLiveInstrumentPreset, with the import report's notes). Presets of hosted plugins
    // (a plugin's .lynxpreset, .fxp / .fxb, .vstpreset, FL's .fst of a third-party plugin) are parsed only: the plugin
    // itself is not loaded without a window (status PARSED). A folder: every preset under it (subfolders too), by path.
    // The report: one tab-separated line per file (status, kind, ms, name, params, state bytes, notes), then the totals
    // and result=OK (no file failed and at least one was read) / result=FAIL <why>.

    struct PresetLoad190yw
    {
        juce::String status = "FAIL"; // OK, PARSED (hosted plugin's preset: read, not applied) or FAIL
        juce::String kind, name, notes;
        int params = -1;              // parameters the loaded engine / effect carries (−1: not applicable)
        std::int64_t stateBytes = -1; // the raw state it carries (−1: none)
    };

    static bool isPresetPath190yw (const juce::File& f)
    {
        return f.hasFileExtension ("fst;gmsynth;lynxpreset;lynxtrack;adv;adg;fxp;fxb;vstpreset");
    }

    static juce::String reportNotes190yw (const lynx::FlpImportReport& r)
    {
        juce::StringArray out;
        auto add = [&out] (const char* label, const std::map<std::string, int>& items) {
            for (const auto& [what, count] : items)
                out.add (juce::String (label) + ":" + lynx::utf8text::toJuce (what) + "x" + juce::String (count));
        };
        add ("converted", r.converted);
        add ("approximated", r.approximated);
        add ("unsupported", r.unsupported);
        add ("not_reproduced", r.notReproduced);
        add ("dropped_effect", r.droppedEffects);
        add ("partial_effect", r.partialEffects);
        if (r.missingSamples > 0)
            out.add ("missing_samples:" + juce::String (r.missingSamples));
        return out.joinIntoString ("; ");
    }

    static void describeChannel190yw (const lynx::ChannelDef& c, PresetLoad190yw& r)
    {
        r.name = lynx::utf8text::toJuce (c.name);
        if (c.instrument == lynx::InstrumentKind::plugin)
            r.notes = (r.notes.isEmpty() ? juce::String() : r.notes + "; ") + "plugin:" + lynx::utf8text::toJuce (c.plugin.name);
        r.kind << " / " << lynx::utf8text::toJuce (lynx::genpresets::engineName (c.instrument));
        r.params = (int) c.modelParams.size();
        r.stateBytes = (std::int64_t) c.pluginState.size();
    }

    static void describeEffect190yw (const lynx::EffectSlot& e, PresetLoad190yw& r)
    {
        r.kind << " / " << (e.kind == lynx::EffectKind::plugin ? "plugin " + lynx::utf8text::toJuce (e.plugin.name) : juce::String::fromUTF8 (lynx::effectInfo (e.kind).name));
        r.params = (int) lynx::savedEffectParamCount (e);
        r.stateBytes = (std::int64_t) e.state.size();
        if (! e.branches.empty())
            r.notes = (r.notes.isEmpty() ? juce::String() : r.notes + "; ") + "rack_branches:" + juce::String ((int) e.branches.size());
    }

    PresetLoad190yw loadPreset190yw (const juce::File& file)
    {
        using namespace lynx;
        PresetLoad190yw r;
        juce::MemoryBlock data;
        if (! file.loadFileAsData (data))
        {
            r.notes = "can't read the file";
            return r;
        }
        const auto* bytes = static_cast<const std::uint8_t*> (data.getData());
        const std::vector<std::uint8_t> v (bytes, bytes + data.getSize());
        const auto path = file.getFullPathName().toStdString();
        const auto fileName = file.getFileNameWithoutExtension().toStdString();

        // LYNX's generator preset (the Browser: genpresetui::addChannel)
        if (genpresetui::isPresetFile (file))
        {
            r.kind = "LYNX generator preset";
            if (const auto p = genpresetui::read (file))
            {
                describeChannel190yw (genpresets::newChannel (*p), r);
                r.status = "OK";
            }
            else
                r.notes = "not a generator preset LYNX SHARE can read";
            return r;
        }
        // LYNX's effect preset ("LYNX preset 1", "engine = <effect>": the effect windows' preset menus)
        if (file.hasFileExtension ("lynxpreset") && file.loadFileAsString().trimStart().startsWith ("LYNX preset"))
        {
            r.kind = "LYNX effect preset";
            const auto text = file.loadFileAsString().toStdString();
            juce::String engineName;
            for (const auto& line : juce::StringArray::fromLines (file.loadFileAsString()))
                if (line.upToFirstOccurrenceOf ("=", false, false).trim() == "engine")
                    engineName = line.fromFirstOccurrenceOf ("=", false, false).trim();
            for (int k = 0; k <= (int) lastEffectKind; ++k)
                if (const auto* kindName = effectInfo ((EffectKind) k).name; kindName != nullptr && engineName.isNotEmpty() && engineName.equalsIgnoreCase (juce::String::fromUTF8 (kindName)))
                    if (const auto loaded = presets::fromText ((EffectKind) k, text))
                    {
                        auto slot = makeEffectSlot ((EffectKind) k);
                        slot.params = loaded->params;
                        if (loaded->hasState)
                            slot.state = loaded->state;
                        describeEffect190yw (slot, r);
                        r.name = utf8text::toJuce (loaded->name);
                        r.status = "OK";
                        return r;
                    }
            r.notes = "no LYNX effect named \"" + engineName + "\"";
            return r;
        }
        // a hosted plugin's preset: parsed, not applied (that needs the plugin hosted)
        if (file.hasFileExtension ("lynxpreset;fxp;fxb;vstpreset"))
        {
            r.kind = "plugin preset";
            if (file.hasFileExtension ("lynxpreset"))
            {
                if (const auto p = pluginpresetui::readLynxPreset (file))
                {
                    r.name = utf8text::toJuce (p->name);
                    r.notes = "plugin:" + utf8text::toJuce (p->pluginName) + " " + utf8text::toJuce (p->format);
                    r.stateBytes = (std::int64_t) p->state.size();
                    r.status = "PARSED";
                }
                else
                    r.notes = "not a preset LYNX SHARE can read";
            }
            else if (file.hasFileExtension ("fxp;fxb"))
            {
                if (const auto fx = pluginpresets::parseFx (v))
                {
                    r.kind = fx->isBank() ? "VST2 bank (.fxb)" : "VST2 program (.fxp)";
                    r.name = utf8text::toJuce (fx->isChunk() ? fx->programName : fx->programs.empty() ? std::string() : fx->programs.front().name);
                    r.params = fx->programs.empty() ? -1 : (int) fx->programs.front().params.size();
                    r.stateBytes = fx->isChunk() ? (std::int64_t) fx->chunk.size() : -1;
                    r.notes = "plugin_id:0x" + juce::String::toHexString ((int) fx->pluginId) + (fx->isBank() ? "; programs:" + juce::String ((int) std::max<std::size_t> (fx->programs.size(), (std::size_t) fx->bankPrograms)) : juce::String());
                    r.status = "PARSED";
                }
                else
                    r.notes = "not an .fxp / .fxb file";
            }
            else
            {
                // VST3's .vstpreset ("VST3" header, the class id, then the chunks): read by the VST3 host itself
                const auto ok = data.getSize() >= 48 && juce::String::fromUTF8 (reinterpret_cast<const char*> (bytes), 4) == "VST3";
                r.kind = "VST3 preset (.vstpreset)";
                r.stateBytes = (std::int64_t) data.getSize();
                if (ok)
                {
                    r.notes = "class_id:" + juce::String::fromUTF8 (reinterpret_cast<const char*> (bytes) + 8, 32);
                    r.status = "PARSED";
                }
                else
                    r.notes = "no VST3 preset header";
            }
            return r;
        }
        // FL's mixer track state / LYNX's .lynxtrack (the Browser: onOpenMixerPreset)
        if (file.hasFileExtension ("fst;lynxtrack") && mixerpresets::isMixerPreset (file))
        {
            r.kind = "mixer track state";
            if (const auto track = mixerpresets::read (file))
            {
                r.name = utf8text::toJuce (track->name);
                r.params = (int) track->effects.size();
                juce::StringArray names;
                for (const auto& e : track->effects)
                    names.add (e.kind == EffectKind::plugin ? utf8text::toJuce (e.plugin.name) : juce::String::fromUTF8 (effectInfo (e.kind).name));
                r.notes = "effects:" + names.joinIntoString (",");
                r.status = "OK";
            }
            else
                r.notes = "not a mixer track state LYNX SHARE can read";
            return r;
        }
        // FL's generator / effect presets (the Browser for generators, the Mixer's drop for effects)
        if (file.hasFileExtension ("fst;gmsynth"))
        {
            if (pluginpresetui::isFlPresetOfPlugin (file))
            {
                r.kind = "FL preset of a hosted plugin";
                r.stateBytes = (std::int64_t) data.getSize();
                r.notes = "the plugin is loaded with a window only";
                r.status = "PARSED";
                return r;
            }
            if (auto native = natives::channelFromAnyPreset (path, fileName, flStudioAccess()))
            {
                r.kind = "FL generator preset (native)";
                describeChannel190yw (*native, r);
                r.status = "OK";
                return r;
            }
            if (auto fx = effectFromFlPreset (v, 120.0, natives::flDataReader (flStudioAccess())))
            {
                r.kind = "FL effect preset";
                r.name = utf8text::toJuce (fileName);
                describeEffect190yw (*fx, r);
                r.status = "OK";
                return r;
            }
            if (auto synth = synthFromFlPreset (v))
            {
                r.kind = "FL generator preset (approximated by LYNX's synth)";
                r.name = utf8text::toJuce (fileName);
                r.notes = "approximated";
                r.status = "OK";
                return r;
            }
            r.kind = "FL preset";
            r.notes = "no LYNX generator or effect reads this preset";
            return r;
        }
        // Live's device / rack presets (the Mixer and the rack: importLiveDevicePreset, then importLiveInstrumentPreset)
        if (file.hasFileExtension ("adv;adg"))
        {
            FlpImportReport report;
            auto options = livePresetImportOptions (file);
            options.common.report = &report;
            std::string error;
            if (auto fx = importLiveDevicePreset (v, options, &error))
            {
                r.kind = fx->rack ? "Live Audio Effect Rack" : "Live audio effect";
                r.name = utf8text::toJuce (fx->name);
                describeEffect190yw (fx->slot, r);
                r.status = "OK";
            }
            else
            {
                FlpImportReport instrumentReport;
                options.common.report = &instrumentReport;
                std::string instrumentError;
                if (auto inst = importLiveInstrumentPreset (v, options, &instrumentError))
                {
                    r.kind = inst->rack ? "Live Instrument / Drum Rack" : "Live instrument";
                    describeChannel190yw (inst->channel, r);
                    r.name = utf8text::toJuce (inst->name);
                    r.status = "OK";
                    report = instrumentReport;
                }
                else
                {
                    r.kind = "Live preset";
                    r.notes = utf8text::toJuce (instrumentError.empty() ? error : instrumentError);
                    return r;
                }
            }
            const auto notes = reportNotes190yw (report);
            if (notes.isNotEmpty())
                r.notes = (r.notes.isEmpty() ? juce::String() : r.notes + "; ") + notes;
            return r;
        }
        r.notes = "not a preset";
        return r;
    }

    bool runPresetLoad190yw (const juce::File& input, const juce::File& reportFile)
    {
        juce::Array<juce::File> files;
        if (input.isDirectory())
        {
            for (const auto& entry : juce::RangedDirectoryIterator (input, true, "*", juce::File::findFiles))
                if (isPresetPath190yw (entry.getFile()))
                    files.add (entry.getFile());
            files.sort();
        }
        else if (input.existsAsFile())
            files.add (input);

        juce::String report;
        report << "input=" << input.getFullPathName() << "\n"
               << "columns=status\tms\tkind\tname\tparams\tstate_bytes\tnotes\tfile\n";
        int ok = 0, parsed = 0, failed = 0;
        const auto started = juce::Time::getMillisecondCounterHiRes();
        for (const auto& f : files)
        {
            const auto t = juce::Time::getMillisecondCounterHiRes();
            PresetLoad190yw r;
            try
            {
                r = loadPreset190yw (f);
            }
            catch (const std::exception& e)
            {
                r.status = "FAIL";
                r.notes = juce::String ("exception: ") + e.what();
            }
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t;
            (r.status == "OK" ? ok : r.status == "PARSED" ? parsed : failed) += 1;
            auto clean = [] (const juce::String& s) { return s.replaceCharacters ("\t\r\n", "   "); };
            report << r.status << "\t" << juce::String (ms, 2) << "\t" << clean (r.kind) << "\t" << clean (r.name) << "\t" << r.params << "\t" << r.stateBytes
                   << "\t" << clean (r.notes) << "\t" << f.getFullPathName() << "\n";
        }
        const auto total = juce::Time::getMillisecondCounterHiRes() - started;
        const auto good = failed == 0 && (ok + parsed) > 0;
        report << "files=" << files.size() << " ok=" << ok << " parsed=" << parsed << " failed=" << failed << " total_ms=" << juce::String (total, 1) << "\n"
               << "result=" << (good ? juce::String ("OK")
                                     : "FAIL " + (files.isEmpty() ? juce::String ("no preset at ") + input.getFullPathName() : juce::String (failed) + " preset(s) not loaded"))
               << "\n";
        reportFile.replaceWithText (report);
        return good;
    }
