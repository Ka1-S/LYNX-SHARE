// Round 190yo (0.1.35 audit batch B14, per-plugin leftovers): FL 2026's FPC multi-sample drop (core/Fpc.h dropSamples),
// Live's Drum Rack pad copy (Ctrl-drag) and chain Cut / Copy / Paste (core/Rack.h), FL Studio Mobile's MiniSynth mod wheel
// onto OSC Mod (core/MiniSynth.h miniSynthFlmMwLaw) and the FL import's FLEX note. Uses rack183c:: and flm182c:: and
// tests.cpp's miniSynthTestOscdata / miniSynthTestState.

TEST (rest190yo_fpc_drop_fills_free_layers_then_appends)
{
    using namespace lynx;
    auto kit = fpc::emptyKit();
    CHECK (kit.pads.size() == 32 && kit.pads[0].layers.size() == 1 && kit.pads[0].layers[0].path.empty());
    auto pad = kit.pads[0];
    // three files on a fresh pad: the empty layer first, then two new layers (CREATE's values), in the files' order
    CHECK (fpc::dropSamples (pad, { "C:/s/kick a.wav", "C:/s/kick b.wav", "C:/s/kick c.wav" }, -1, { "kick a", "kick b", "kick c" }) == 2);
    CHECK (pad.layers.size() == 3 && fpc::toUtf8 (pad.layers[0].path) == "C:/s/kick a.wav" && fpc::toUtf8 (pad.layers[2].path) == "C:/s/kick c.wav");
    CHECK (fpc::toUtf8 (pad.name) == "kick a"); // (named by the first file: one layer and no name then)
    for (const auto& l : pad.layers)
        CHECK (l.velocityLow == 0 && l.velocityHigh == 127 && l.volume == 127 && l.region == -1);
    // a full pad: appended, never replaced, the name stays
    CHECK (fpc::dropSamples (pad, { "C:/s/x.wav" }, -1, { "x" }) == 3 && pad.layers.size() == 4 && fpc::toUtf8 (pad.layers[0].path) == "C:/s/kick a.wav"
           && fpc::toUtf8 (pad.name) == "kick a");
    // a hole in the middle is filled first
    pad.layers[1].path.clear();
    CHECK (fpc::dropSamples (pad, { "C:/s/y.wav", "C:/s/z.wav" }, -1, { "y", "z" }) == 4);
    CHECK (pad.layers.size() == 5 && fpc::toUtf8 (pad.layers[1].path) == "C:/s/y.wav" && fpc::toUtf8 (pad.layers[4].path) == "C:/s/z.wav");
    // on a layer's row: every file into that layer, the last one stays; nothing is added
    CHECK (fpc::dropSamples (pad, { "C:/s/r1.wav", "C:/s/r2.wav" }, 2, { "r1", "r2" }) == 2 && pad.layers.size() == 5
           && fpc::toUtf8 (pad.layers[2].path) == "C:/s/r2.wav");
    // nothing dropped: nothing changes; a named pad keeps its name; UTF-8 names survive
    const auto before = pad;
    CHECK (fpc::dropSamples (pad, {}, -1, {}) == -1 && pad == before);
    auto named = kit.pads[1];
    named.name = u"Snare";
    fpc::dropSamples (named, { "C:/s/\xc3\xa9t\xc3\xa9.wav" }, -1, { "\xc3\xa9t\xc3\xa9" });
    CHECK (fpc::toUtf8 (named.name) == "Snare" && fpc::toUtf8 (named.layers[0].path) == "C:/s/\xc3\xa9t\xc3\xa9.wav");
    auto fresh = kit.pads[2];
    fpc::dropSamples (fresh, { "C:/s/\xc3\xa9t\xc3\xa9.wav" }, -1, { "\xc3\xa9t\xc3\xa9" });
    CHECK (fpc::toUtf8 (fresh.name) == "\xc3\xa9t\xc3\xa9");
    // the kit still writes and reads back
    kit.pads[0] = pad;
    const auto again = fpc::read (fpc::write (kit));
    CHECK (again.has_value() && again->pads[0].layers.size() == 5 && again->pads[0] == pad);
}

TEST (rest190yo_drum_rack_pad_copy_replaces_the_target)
{
    using namespace lynx;
    using rack183c::synthNode;
    using rack183c::utilityNode;
    auto doc = rack::makeDrumRack();
    const auto kick = rack::addPad (doc, 36, "Kick", synthNode());
    rack::addDevice (doc, kick, utilityNode());
    rack::setPlay (doc, kick, 48);
    rack::setChoke (doc, kick, 3);
    rack::addPad (doc, 38, "Snare", synthNode());
    rack::addPad (doc, 38, "Snare layer", synthNode()); // (two chains on one pad: both go)
    CHECK (! rack::copyPadOnto (doc, 36, 36) && ! rack::copyPadOnto (doc, 40, 36)); // (the same pad; an empty source)
    CHECK (rack::copyPadOnto (doc, 36, 38));
    const auto* r = rack::rackOf (doc);
    CHECK (r != nullptr && r->chains.size() == 2);
    const auto c = rack::padChain (*r, 38);
    CHECK (c >= 0 && rack::padChain (*r, 36) >= 0 && c != rack::padChain (*r, 36));
    if (c >= 0)
    {
        const auto& copy = r->chains[(std::size_t) c];
        CHECK (copy.name == "Kick" && copy.play == 48 && copy.choke == 3 && copy.nodes.size() == 2);
        // its own devices, not the source's
        const auto& src = r->chains[(std::size_t) rack::padChain (*r, 36)];
        for (const auto n : copy.nodes)
            CHECK (std::find (src.nodes.begin(), src.nodes.end(), n) == src.nodes.end());
    }
    // onto an empty pad too
    CHECK (rack::copyPadOnto (doc, 36, 50) && rack::padChain (*rack::rackOf (doc), 50) >= 0 && rack::rackOf (doc)->chains.size() == 3);
}

TEST (rest190yo_rack_chain_paste)
{
    using namespace lynx;
    using rack183c::synthNode;
    using rack183c::utilityNode;
    // an Audio Effect Rack: a copied chain goes after the chain asked for, with its own devices, name, volume, pan and zones
    auto fx = rack::makeRack (RackDoc::Kind::audioEffect);
    rack::addDevice (fx, 0, utilityNode());
    rack::addChain (fx, "Second");
    auto* r = rack::rackOf (fx);
    r->chains[0].name = "Wide";
    r->chains[0].volume = 0.5f;
    r->chains[0].pan = -0.25f;
    r->chains[0].select = { 10, 20, 12, 18 };
    rack::compile (fx);
    const auto source = fx;
    CHECK (rack::pasteChain (source, 0, fx, 0) == 1);
    r = rack::rackOf (fx);
    CHECK (r->chains.size() == 3 && r->chains[1].name == "Wide" && r->chains[1].volume == 0.5f && r->chains[1].pan == -0.25f
           && r->chains[1].select == (RackZone { 10, 20, 12, 18 }) && r->chains[2].name == "Second" && r->selectedChain == 1);
    CHECK (r->chains[1].nodes.size() == 1 && r->chains[1].nodes[0] != r->chains[0].nodes[0] && r->chains[1].mixer >= 0
           && r->chains[1].mixer != r->chains[0].mixer && r->chains[1].gate >= 0);
    // at the end (-1), and into another rack of the same kind
    auto other = rack::makeRack (RackDoc::Kind::audioEffect);
    CHECK (rack::pasteChain (source, 0, other, -1) == 1 && rack::rackOf (other)->chains[1].name == "Wide");
    // never into another kind
    auto inst = rack::makeRack (RackDoc::Kind::instrument);
    const auto chains = rack::rackOf (inst)->chains.size();
    CHECK (rack::pasteChain (source, 0, inst, -1) == -1 && rack::rackOf (inst)->chains.size() == chains);
    CHECK (rack::pasteChain (source, 5, other, -1) == -1);
    // a Drum Rack pad: its notes come along, its audio goes to the rack's output with no sends to the new rack's returns
    auto drums = rack::makeDrumRack();
    const auto k = rack::addPad (drums, 36, "Kick", synthNode());
    rack::setPlay (drums, k, 50);
    rack::addReturn (drums);
    auto target = rack::makeDrumRack();
    rack::addReturn (target);
    rack::addReturn (target);
    const auto pasted = rack::pasteChain (drums, k, target, -1);
    CHECK (pasted == 0);
    if (pasted == 0)
    {
        const auto& p = rack::rackOf (target)->chains[0];
        CHECK (p.receive == 36 && p.play == 50 && p.audioTo == -1 && p.sends.size() == 2 && p.nodes.size() == 1);
    }
    CHECK (rack::pasteChain (drums, k, fx, -1) == -1); // (a pad never into an Audio Effect Rack)
}

TEST (rest190yo_flm_minisynth_wheel_onto_osc_mod)
{
    using namespace lynx;
    // the import: a module whose MW Dest is FLM's third step (OSC Mod) keeps FLM's value and wheel amount and asks for
    // FLM's law (modelParams { 2 }); FLM's ramp module (MW Dest 0.04 = the filter) still folds as before ({ 1 })
    auto bytes = flm182c::project();
    const auto f32 = [] (float v) { std::array<std::uint8_t, 4> b {}; std::memcpy (b.data(), &v, 4); return b; };
    const auto a = f32 (0.03f), b = f32 (0.04f), c = f32 (0.05f);
    std::vector<std::uint8_t> needle (a.begin(), a.end());
    needle.insert (needle.end(), b.begin(), b.end());
    needle.insert (needle.end(), c.begin(), c.end());
    const auto at = std::search (bytes.begin(), bytes.end(), needle.begin(), needle.end());
    CHECK (at != bytes.end());
    if (at == bytes.end())
        return;
    const auto one = f32 (1.0f);
    std::copy (one.begin(), one.end(), at + 4); // FLM's parameter 4 = MW Dest
    FlpImportReport report;
    const auto song = importFlm (bytes, flm182c::options (&report));
    CHECK (song.has_value());
    if (! song)
        return;
    const auto* lead = flm182c::channelNamed (*song, "Lead");
    CHECK (lead != nullptr && lead->instrument == InstrumentKind::minisynth && miniSynthIsFlm (*lead) && miniSynthFlmMwLaw (*lead)
           && lead->modelParams == std::vector<float> { 2.0f });
    if (lead != nullptr)
    {
        const auto p = miniSynthParams (lead->pluginState);
        CHECK (p.size() == 43 && p[3] == 1.0f && std::abs (p[4] - 0.05f) < 1e-6f); // (before: 0 and 0, the wheel did nothing)
    }
    const auto plain = importFlm (flm182c::project(), flm182c::options (nullptr));
    const auto* old = plain ? flm182c::channelNamed (*plain, "Lead") : nullptr;
    CHECK (old != nullptr && miniSynthIsFlm (*old) && ! miniSynthFlmMwLaw (*old) && old->modelParams == std::vector<float> { 1.0f });
    // a desktop channel never takes FLM's law, whatever its value
    ChannelDef desktop;
    desktop.instrument = InstrumentKind::minisynth;
    CHECK (! miniSynthIsFlm (desktop) && ! miniSynthFlmMwLaw (desktop));

    // the engine: with OSC Mod as the destination the wheel moves the oscillator mix (a synthetic oscdata.dat)
    auto values = miniSynthDefaults();
    values[3] = 1.0f;   // MW Dest: OSC Mod (FLM's int (2p) = 2)
    values[4] = 1.0f;   // MW Amount
    values[5] = 0.45f;  // two different waves, so the mix can be heard
    values[6] = 0.0f;   // OSC Mod: all of the first
    ChannelDef ch;
    ch.instrument = InstrumentKind::minisynth;
    ch.pluginState = miniSynthTestState (values);
    ch.samplePath = miniSynthTestOscdata();
    const auto render = [&] (float law, float wheel) {
        ch.modelParams = { law };
        auto inst = makeMiniSynthInstrument();
        inst->configure (ch, 120.0);
        inst->prepare (44100.0);
        inst->setParameter (midictl::ccBase + 1, wheel);
        inst->noteOn (57, 0.8f);
        std::vector<float> out;
        for (int k = 0; k < 40; ++k)
        {
            std::vector<float> l (512, 0.0f), r (512, 0.0f);
            inst->render (l.data(), r.data(), 512, 1.0f, 1.0f);
            out.insert (out.end(), l.begin(), l.end());
        }
        return out;
    };
    const auto rest = render (2.0f, 0.0f), moved = render (2.0f, 1.0f);
    double diff = 0.0, level = 0.0;
    for (std::size_t i = 4096; i < rest.size(); ++i)
        diff += std::pow ((double) rest[i] - moved[i], 2.0), level += (double) rest[i] * rest[i];
    CHECK (level > 1e-3 && diff > 0.01 * level);
    CHECK (std::all_of (moved.begin(), moved.end(), [] (float v) { return std::isfinite (v) && std::fabs (v) < 4.0f; }));
}

TEST (rest190yo_flex_import_note)
{
    using namespace lynx;
    const auto note = flextra::inertPluginNote ("FLEX");
    CHECK (note.rfind ("FLEX (", 0) == 0 && note.find ("preset") != std::string::npos);
}
