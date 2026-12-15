    // Round 190zj (190yz's follow-ups for the formats): File › "Save a copy for an older LYNX..." of a project with 0.1.35's
    // rack variation commands mapped to keys / MIDI (RemoteAction rackVariation…, 190yz rackcmd) and a Utility using its
    // Live controls (hidden parameters 7 … 12, 190yz dspfix; an .als import puts Bass Mono and wide widths there since
    // 190zj). The copy for 0.1.33 (and so every older one) drops the rack commands' mappings with one line (the other
    // mappings stay) and cuts the Utility's [7 …] with one line naming the slot; a project without them gets neither line.
    // Included in the app class (--selftest "formats190zj").
    static juce::String formats190zjCheck (juce::String& log)
    {
        using namespace lynx;
        const auto rackLine = juce::String ("{0} key / MIDI mapping(s) of rack variation commands are left out");
        const auto utilityLine = juce::String ("Utility's Live controls (Phase L / R, Width, Bass Mono, Live's balance) are not in this release: "
                                               "the Utility plays its matrix and balance only: {0}");
        const auto count = [] (const olderlynx::Copy& copy, const juce::String& text, juce::String* detail = nullptr) {
            int n = 0;
            for (const auto& l : copy.lost)
                if (text == l.text)
                {
                    ++n;
                    if (detail != nullptr)
                        *detail = l.detail;
                }
            return n;
        };

        auto song = Song::makeDefault();
        ChannelDef keys;
        keys.name = "Keys";
        keys.instrument = InstrumentKind::patcher;
        keys.patcher = rack::makeRack (RackDoc::Kind::instrument);
        song.channels.push_back (keys);
        const auto rackChannel = (int) song.channels.size() - 1;
        RemoteMapping launch;
        launch.source = RemoteMapping::Source::key;
        launch.key = 'V';
        launch.action = RemoteAction::rackVariationLaunch;
        launch.target.kind = AutomationTargetKind::channelParam;
        launch.target.index = rackChannel;
        auto select = launch;
        select.source = RemoteMapping::Source::midi;
        select.channel = 0;
        select.number = 21;
        select.action = RemoteAction::rackVariationSelect;
        RemoteMapping scene;
        scene.source = RemoteMapping::Source::key;
        scene.key = 'S';
        scene.action = RemoteAction::sceneLaunch;
        scene.scene = 0;
        song.remoteMappings = { launch, scene, select };
        auto utility = makeEffectSlot (EffectKind::utility);
        utility.params[(std::size_t) utilstage::width] = utilstage::storedOf (0.5f); // (200 %)
        utility.params[(std::size_t) utilstage::bassMono] = 1.0f;
        song.mixer[1].effects = { makeEffectSlot (EffectKind::utility), utility };

        const auto own = juce::JSON::parse (ProjectFile::toJson (song));
        if (own["remoteMappings"].size() != 3 || own["mixer"][1]["effects"][1]["params"].size() <= 7)
            return "ERROR the project does not write the rack commands or the Utility's Live controls (mappings "
                   + juce::String (own["remoteMappings"].size()) + ")";
        for (const auto* release : { "0.1.33", "0.1.30" })
        {
            const auto copy = olderlynx::forRelease (song, release);
            const auto parsed = juce::JSON::parse (copy.json);
            juce::String detail;
            const auto& mappings = parsed["remoteMappings"];
            if (! copy.ok || count (copy, rackLine, &detail) != 1 || detail != "2" || mappings.size() != 1
                || (int) mappings[0]["action"] != (int) RemoteAction::sceneLaunch)
                return "ERROR the copy for " + juce::String (release) + " keeps the rack commands' mappings or misses their line (mappings "
                       + juce::String (mappings.size()) + ", lines " + juce::String (count (copy, rackLine)) + ", detail " + detail + ")";
            const auto& fx = parsed["mixer"][1]["effects"];
            if (count (copy, utilityLine, &detail) != 1 || fx.size() != 2 || fx[1]["params"].size() > 7 || fx[0]["params"].size() > 7
                || ! detail.isNotEmpty())
                return "ERROR the copy for " + juce::String (release) + " keeps the Utility's Live controls or misses their line (params "
                       + juce::String (fx[1]["params"].size()) + ", lines " + juce::String (count (copy, utilityLine)) + ")";
            log << release << ": rack line " << detail << ", Utility cut to " << fx[1]["params"].size() << " values\n";
        }
        // a project without either: no line
        const auto plain = olderlynx::forRelease (Song::makeDefault(), "0.1.33");
        if (count (plain, rackLine) != 0 || count (plain, utilityLine) != 0)
            return "ERROR the default song gets a rack command or Utility line";
        return "OK";
    }
