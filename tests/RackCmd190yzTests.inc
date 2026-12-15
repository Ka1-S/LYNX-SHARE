// Round 190yz, sub-round rackcmd (0.1.35 B14 part 2): Live 12's mappable rack variation commands (core/Rack.h
// variationCommand, core/RemoteMap.h RemoteAction::rackVariation…, the .lynx's "remoteMappings") and Live's chain / pad
// extract onto the tracks (core/Rack.h extractChain / extractPad, core/PluginDrop.h's drops). Uses rack183c::.

namespace rackcmd190yz
{
using namespace lynx;

// a rack with three variations: macro 0 (on chain 1's volume: a variation holds the mapped macros) at 10 / 60 / 110
PatcherDoc rackWithVariations (RackDoc::Kind kind = RackDoc::Kind::instrument)
{
    auto doc = rack::makeRack (kind);
    rack::map (doc, 0, RackMapping { RackMapping::Target::chainVolume, -1, 0, 0, 0.0f, 1.0f });
    for (const auto v : { 10.0f, 60.0f, 110.0f })
    {
        rack::setMacro (doc, 0, v);
        rack::storeVariation (doc);
    }
    rack::setMacro (doc, 0, 0.0f);
    return doc;
}

Song songWithRackChannel()
{
    Song song;
    ChannelDef c;
    c.name = "Keys";
    c.instrument = InstrumentKind::patcher;
    c.patcher = rackWithVariations();
    song.channels.push_back (c);
    return song;
}

AutomationTarget channelRack (int channel)
{
    AutomationTarget t;
    t.kind = AutomationTargetKind::channelParam;
    t.index = channel;
    return t;
}
} // namespace rackcmd190yz

TEST (rackcmd190yz_variation_commands_move_select_and_launch)
{
    using namespace lynx;
    using rack::VariationCommand;
    auto doc = rackcmd190yz::rackWithVariations();
    const auto* r = rack::rackOf (doc);
    CHECK (r->variations.size() == 3 && r->selectedVariation == 2 && r->latestVariation.value == 2); // (New: saved last)
    // Up / Down move the highlight only; at the ends they stay
    CHECK (rack::variationCommand (doc, VariationCommand::up) == -1 && rack::rackOf (doc)->selectedVariation == 1);
    rack::variationCommand (doc, VariationCommand::up);
    rack::variationCommand (doc, VariationCommand::up);
    CHECK (rack::rackOf (doc)->selectedVariation == 0 && rack::rackOf (doc)->macros[0].value == 0.0f);
    rack::variationCommand (doc, VariationCommand::down);
    CHECK (rack::rackOf (doc)->selectedVariation == 1);
    // Launch: the highlighted one (the caller launches it)
    CHECK (rack::variationCommand (doc, VariationCommand::launch) == 1);
    CHECK (rack::launchVariation (doc, 1) && rack::rackOf (doc)->macros[0].value == 60.0f && rack::rackOf (doc)->latestVariation.value == 1);
    // Select: a controller value picks the variation at that place (128 / 3 values each)
    CHECK (rack::variationAtValue (0, 3) == 0 && rack::variationAtValue (42, 3) == 0 && rack::variationAtValue (43, 3) == 1
           && rack::variationAtValue (127, 3) == 2 && rack::variationAtValue (64, 0) == -1);
    rack::variationCommand (doc, VariationCommand::select, 127);
    CHECK (rack::rackOf (doc)->selectedVariation == 2 && rack::rackOf (doc)->macros[0].value == 60.0f); // (nothing launched)
    rack::variationCommand (doc, VariationCommand::select, -1); // (a key: no value, nothing moves)
    CHECK (rack::rackOf (doc)->selectedVariation == 2);
    // Latest: the one recalled last (1), not the highlighted one (2)
    CHECK (rack::variationCommand (doc, VariationCommand::latest) == 1);
    // overwriting one makes it the latest; New stores a fourth and makes it the latest
    rack::overwriteVariation (doc, 0);
    CHECK (rack::variationCommand (doc, VariationCommand::latest) == 0);
    CHECK (rack::variationCommand (doc, VariationCommand::store) == -1 && rack::rackOf (doc)->variations.size() == 4
           && rack::variationCommand (doc, VariationCommand::latest) == 3);
    // deleting the latest forgets it (Latest then launches the highlighted one); duplicating before it moves it along
    rack::deleteVariation (doc, 3);
    rack::rackOf (doc)->selectedVariation = 2;
    CHECK (rack::rackOf (doc)->latestVariation.value == -1 && rack::variationCommand (doc, VariationCommand::latest) == 2);
    rack::launchVariation (doc, 2);
    rack::duplicateVariation (doc, 0);
    CHECK (rack::rackOf (doc)->latestVariation.value == 3);
    // the session's latest is neither compared nor saved: two racks that differ only there are equal
    auto other = doc;
    rack::rackOf (other)->latestVariation.value = 0;
    CHECK (*rack::rackOf (other) == *rack::rackOf (doc));
    // no variations: Up / Down / Select / Launch do nothing
    auto empty = rack::makeRack (RackDoc::Kind::audioEffect);
    CHECK (rack::variationCommand (empty, VariationCommand::down) == -1 && rack::rackOf (empty)->selectedVariation == -1
           && rack::variationCommand (empty, VariationCommand::launch) == -1 && rack::variationCommand (empty, VariationCommand::latest) == -1);
    // every mapped action has its command, the others none
    CHECK (rack::variationCommandOf (RemoteAction::rackVariationLaunch) == VariationCommand::launch
           && rack::variationCommandOf (RemoteAction::rackVariationUp) == VariationCommand::up
           && rack::variationCommandOf (RemoteAction::rackVariationDown) == VariationCommand::down
           && rack::variationCommandOf (RemoteAction::rackVariationSelect) == VariationCommand::select
           && rack::variationCommandOf (RemoteAction::rackVariationLatest) == VariationCommand::latest
           && rack::variationCommandOf (RemoteAction::rackVariationNew) == VariationCommand::store
           && ! rack::variationCommandOf (RemoteAction::play).has_value());
}

TEST (rackcmd190yz_mapping_fires_and_follows_its_rack)
{
    using namespace lynx;
    using namespace lynx::remotemap;
    // appended after gap190og's actions: saved projects and settings keep their numbers
    CHECK ((int) RemoteAction::punchOut == 21 && (int) RemoteAction::rackVariationLaunch == 22 && (int) RemoteAction::rackVariationNew == 27);
    CHECK (isRackCommand (RemoteAction::rackVariationSelect) && ! isRackCommand (RemoteAction::punchOut) && ! isRackCommand (RemoteAction::parameter));
    auto song = rackcmd190yz::songWithRackChannel();
    const auto launch = Target::rackCommand (RemoteAction::rackVariationLaunch, rackcmd190yz::channelRack (0));
    const auto select = Target::rackCommand (RemoteAction::rackVariationSelect, rackcmd190yz::channelRack (0));
    CHECK (valid (launch) && ! valid (Target::of (RemoteAction::rackVariationLaunch)) && ! canBeGlobal (launch));
    CHECK (rack::rackAt (song, launch.param) == &song.channels[0].patcher && rack::rackAt (song, rackcmd190yz::channelRack (1)) == nullptr);
    CHECK (assignMidi (song, launch, { 0, 20, -1 }) == Refusal::none && assignMidi (song, select, { 0, 21, -1 }) == Refusal::none);
    CHECK (assignKey (song, Target::rackCommand (RemoteAction::rackVariationUp, rackcmd190yz::channelRack (0)), 'U') == Refusal::none);
    CHECK (song.remoteMappings.size() == 3 && song.remoteMappings[0].target == rackcmd190yz::channelRack (0));
    CHECK (midiOf (song, launch).found && midiOf (song, launch).number == 20 && keyOf (song, launch).found == false);
    // Launch acts on its press (and its release comes as a release); a move under 64 fires nothing
    auto fires = midiFires (song, 0, 20, 127, 0, -1);
    CHECK (fires.size() == 1 && fires[0].target == launch && fires[0].edge == Edge::press && fires[0].value == 127);
    CHECK (midiFires (song, 0, 20, 30, 0, -1).empty());
    // Select follows every new value of its controller (an endless encoder), presses or not
    fires = midiFires (song, 0, 21, 40, 30, -1);
    CHECK (fires.size() == 1 && fires[0].target == select && fires[0].edge == Edge::none && fires[0].value == 40);
    CHECK (midiFires (song, 0, 21, 40, 40, -1).empty()); // (the same value again)
    fires = keyFires (song, 'U', true);
    CHECK (fires.size() == 1 && fires[0].target.action == RemoteAction::rackVariationUp && fires[0].value == -1);
    // the Mapping Browser lists them (MIDI rows; no Min / Max)
    const auto midiRows = rows (song, Mode::midi);
    CHECK (midiRows.size() == 2 && midiRows[0].target == launch && ! midiRows[0].hasRange);
    // a channel inserted / removed before the rack: the mapping follows it; the rack's channel removed: it goes
    ChannelDef first;
    first.name = "Kick";
    song.channels.insert (song.channels.begin(), first);
    song.forEachTarget ([] (AutomationTarget& t) {
        if (t.kind == AutomationTargetKind::channelParam)
            ++t.index;
    });
    CHECK (song.remoteMappings[0].target.index == 1 && targetOf (song.remoteMappings[0]).param.index == 1);
    song.removeChannel (0);
    CHECK (song.remoteMappings.size() == 3 && song.remoteMappings[0].target.index == 0);
    song.removeChannel (0);
    CHECK (song.remoteMappings.empty());
    // unmap
    auto again = rackcmd190yz::songWithRackChannel();
    assignMidi (again, launch, { 0, 20, -1 });
    CHECK (unmap (again, launch, Mode::midi) == 1 && again.remoteMappings.empty());
}

TEST (rackcmd190yz_rack_command_mappings_follow_mixer_slots)
{
    using namespace lynx;
    using namespace lynx::remotemap;
    // (the .lynx save / load round trip is checked in the app: --rackcmd190yztest, src/RackCmd190yzCheck.inc)
    Song song;
    song.mixer.resize (3);
    song.mixer[2].effects.push_back (makeEffectSlot (EffectKind::utility));
    song.mixer[2].effects.push_back (rack::makeRackSlot (RackDoc::Kind::audioEffect));
    AutomationTarget slotRack;
    slotRack.kind = AutomationTargetKind::effectParam;
    slotRack.index = 2;
    slotRack.slot = 1;
    CHECK (rack::rackAt (song, slotRack) == &song.mixer[2].effects[1].patcher);
    slotRack.slot = 0;
    CHECK (rack::rackAt (song, slotRack) == nullptr); // (a plain effect is no rack)
    slotRack.slot = 1;
    CHECK (assignKey (song, Target::rackCommand (RemoteAction::rackVariationNew, slotRack), 'N') == Refusal::none);
    CHECK (song.remoteMappings.size() == 1 && song.remoteMappings[0].target == slotRack);
    // the slot before it goes: the mapping follows the rack to slot 0; the rack goes: so does the mapping
    song.removeEffectSlot (2, 0);
    CHECK (song.remoteMappings.size() == 1 && song.remoteMappings[0].target.slot == 0
           && rack::rackAt (song, song.remoteMappings[0].target) == &song.mixer[2].effects[0].patcher);
    song.removeEffectSlot (2, 0);
    CHECK (song.remoteMappings.empty());
}

TEST (rackcmd190yz_extract_chain_and_pad_to_new_tracks)
{
    using namespace lynx;
    using rack183c::synthNode;
    using rack183c::utilityNode;
    // an Instrument Rack chain: alone in a new Instrument Rack, on a new channel (a new MIDI track in the Clip-launch grid)
    auto inst = rack::makeRack (RackDoc::Kind::instrument);
    rack::addDevice (inst, 0, synthNode());
    const auto lead = rack::addChain (inst, "Lead");
    rack::addDevice (inst, lead, synthNode());
    rack::addDevice (inst, lead, utilityNode());
    rack::setChainVolume (inst, lead, 0.5f);
    rack::setChainPan (inst, lead, -0.25f);
    rack::map (inst, 0, RackMapping { RackMapping::Target::chainVolume, -1, lead, 0, 0.0f, 1.0f });
    rack::storeVariation (inst);
    CHECK (! rack::extractChain (inst, 5).has_value());
    const auto doc = rack::extractChain (inst, lead);
    CHECK (doc.has_value());
    const auto* r = rack::rackOf (*doc);
    CHECK (r != nullptr && r->kind == RackDoc::Kind::instrument && ! r->drum && r->chains.size() == 1 && r->name == "Lead");
    CHECK (r->chains[0].name == "Lead" && r->chains[0].nodes.size() == 2 && std::abs (r->chains[0].volume - 0.5f) < 1.0e-6f
           && std::abs (r->chains[0].pan + 0.25f) < 1.0e-6f);
    CHECK (doc->nodes[(std::size_t) r->chains[0].nodes[0]].generator && doc->nodes[(std::size_t) r->chains[0].nodes[1]].effect.kind == EffectKind::utility);
    CHECK (r->variations.empty() && r->macros[0].mappings.empty()); // (the macros and variations stay with the source rack)
    CHECK (rack::rackOf (inst)->chains.size() == 2); // (the source keeps the chain)
    CHECK (rack::extractName (inst, lead) == "Lead");

    Song song;
    song.mixer.resize (4);
    const auto before = song.channels.size();
    const auto track = trackmodes::firstFreeTrack (song);
    const auto result = plugindrop::instrumentOnSessionTrack (song, rack::extractedChannel (*doc, "Lead"), track);
    CHECK (result.ok() && song.channels.size() == before + 1 && result.channels.size() == 1);
    const auto& made = song.channels[(std::size_t) result.channels[0]];
    CHECK (made.name == "Lead" && made.instrument == InstrumentKind::patcher && rack::isRack (made) && rack::rackOf (made.patcher)->chains.size() == 1);
    CHECK (song.playlistTracks[(std::size_t) track].mode == PlaylistTrackMode::instrument && made.mixerTrack > 0);

    // an Audio Effect Rack chain: a new audio track holding the one-chain rack
    auto fx = rack::makeRack (RackDoc::Kind::audioEffect);
    rack::addDevice (fx, 0, utilityNode());
    const auto fxDoc = rack::extractChain (fx, 0);
    CHECK (fxDoc.has_value() && rack::rackOf (*fxDoc)->kind == RackDoc::Kind::audioEffect && rack::rackOf (*fxDoc)->chains.size() == 1);
    Song audio;
    audio.mixer.resize (4);
    const auto t = trackmodes::firstFreeTrack (audio);
    const auto fxResult = plugindrop::effectOnSessionTrack (audio, rack::extractedSlot (*fxDoc), t);
    CHECK (fxResult.ok() && fxResult.insert > 0);
    const auto& slot = audio.mixer[(std::size_t) fxResult.insert].effects[(std::size_t) fxResult.effect];
    CHECK (rack::isRack (slot) && rack::rackOf (slot.patcher)->chains[0].nodes.size() == 1
           && audio.playlistTracks[(std::size_t) t].mode == PlaylistTrackMode::audio);

    // a Drum Rack pad: every chain of its note in a new Drum Rack, on the same pad, with its Play note and choke group
    auto drums = rack::makeDrumRack();
    const auto kick = rack::addPad (drums, 36, "Kick", synthNode());
    rack::setPlay (drums, kick, 48);
    rack::setChoke (drums, kick, 2);
    rack::addPad (drums, 36, "Kick layer", synthNode());
    rack::addPad (drums, 38, "Snare", synthNode());
    CHECK (! rack::extractPad (drums, 40).has_value() && ! rack::extractPad (inst, 36).has_value());
    const auto pad = rack::extractPad (drums, 36);
    CHECK (pad.has_value());
    const auto* p = rack::rackOf (*pad);
    CHECK (p->drum && p->chains.size() == 2 && p->name == "Kick" && rack::padChain (*p, 36) >= 0 && rack::padChain (*p, 38) < 0);
    CHECK (p->chains[0].play == 48 && p->chains[0].choke == 2 && p->chains[1].name == "Kick layer");
    // a Drum Rack's chain list row: that chain alone, still on its pad
    const auto one = rack::extractChain (drums, 2);
    CHECK (one.has_value() && rack::rackOf (*one)->drum && rack::rackOf (*one)->chains.size() == 1 && rack::padChain (*rack::rackOf (*one), 38) == 0);
    Song drumSong;
    drumSong.mixer.resize (4);
    const auto dr = plugindrop::instrumentOnSessionTrack (drumSong, rack::extractedChannel (*pad, "Kick"), trackmodes::firstFreeTrack (drumSong));
    CHECK (dr.ok() && rack::isDrumRack (drumSong.channels[(std::size_t) dr.channels[0]]));
}
