// LYNX's own presets for FL's native effects whose settings live in the plugin's state (round 190tn, issue #363): EQUO's
// curves and Fruity Convolver's rooms are built here; the table's "{control} = raw" entries (core/EffectBanks190tn.inc) of
// every state-backed effect (core/StateParams.h) are resolved here, on top of LYNX's own start of the effect
// (core/NativeSlots.h). Designed for LYNX; nothing is taken from FL's preset files. (Inside core/EffectPresets.cpp's unnamed
// namespace, after EffectBanks190sn.inc.)

// the slot's parameters as "#value" by name, so apply() starts from them (a state preset's parameters are its own start's)
std::vector<std::pair<std::string, std::string>> paramValues190tn (EffectKind kind, const EffectParams& params)
{
    std::vector<std::pair<std::string, std::string>> out;
    const auto& info = effectInfo (kind).params;
    for (std::size_t i = 0; i < info.size(); ++i)
    {
        char t[32];
        std::snprintf (t, sizeof (t), "#%.9g", (double) params[i]);
        out.emplace_back (info[i].name, t);
    }
    return out;
}

EffectSlot ownStart190tn (EffectKind kind)
{
    if (auto slot = nativeslots::make (kind))
        return *slot;
    return makeEffectSlot (kind);
}

// Fruity Convolver: rooms of LYNX's own (nativeslots::Room); a longer room is a little quieter, so a pick keeps about the
// level of the own start. Built on their own, the first time Convolver's bank is asked for (≈17 ms: 6 impulses), not with
// the rest of the table (presets::factory)
std::vector<Preset> convolverRooms190tn()
{
    std::vector<Preset> list;
    {
        struct RoomPick
        {
            const char* name;
            nativeslots::Room room;
        };
        const auto room = [] (double seconds, int gap, double low, double high, double smoothing) {
            nativeslots::Room r;
            r.seconds = seconds, r.gap = gap, r.lowDecay = low, r.highDecay = high, r.lowSmoothing = smoothing;
            r.level = 0.16 * std::sqrt (1.3 / low);
            r.steppedDecay = true;
            return r;
        };
        const std::vector<RoomPick> rooms {
            { "Ambience", room (0.4, 44, 0.35, 0.2, 0.25) },
            { "Small room", room (0.6, 110, 0.5, 0.25, 0.25) },
            { "Medium room", room (1.0, 330, 0.9, 0.45, 0.25) },
            { "Bright plate", room (2.0, 44, 1.8, 1.6, 0.6) },
            { "Dark chamber", room (2.2, 440, 2.0, 0.5, 0.1) },
            { "Large hall", room (3.0, 880, 2.8, 1.4, 0.25) },
        };
        for (const auto& r : rooms)
            if (auto slot = nativeslots::convolverRoom (r.room))
            {
                Preset p;
                p.name = r.name;
                p.state = slot->state.vec();
                p.values = paramValues190tn (EffectKind::convolver, slot->params);
                p.values.emplace_back ("Wet", "-27.2dB"); // (the own start's wet is −36.6 dB: a room preset is meant to be heard)
                list.push_back (std::move (p));
            }
    }
    return list;
}

void addOwnStateBanks190tn (Table& table)
{
    // --- EQUO: bank 1's 31 band volumes (20 Hz · 2^(b/3)) drawn from a curve in dB; a band's volume is linear, 1000 = 0 dB,
    // 2000 = +6 dB (core/EquoFx.h)
    if (const auto* t = stateparams::tableFor (EffectKind::equo))
    {
        const auto start = ownStart190tn (EffectKind::equo);
        const auto bell = [] (double f, double centre, double octaves) {
            const auto x = std::log2 (f / centre) / octaves;
            return std::exp (-0.5 * x * x);
        };
        const auto lowShelf = [] (double f, double corner) { return 1.0 / (1.0 + std::pow (f / corner, 2.0)); };
        const auto highShelf = [] (double f, double corner) { return 1.0 / (1.0 + std::pow (corner / f, 2.0)); };
        struct Curve
        {
            const char* name;
            std::function<double (double)> db;
        };
        const std::vector<Curve> curves {
            { "Smile", [&] (double f) { return 4.0 * lowShelf (f, 120.0) + 4.0 * highShelf (f, 6000.0) - 1.5 * bell (f, 1000.0, 1.2); } },
            { "Vocal presence", [&] (double f) { return -24.0 * lowShelf (f, 60.0) - 2.5 * bell (f, 300.0, 0.8) + 3.0 * bell (f, 3000.0, 1.0) + 2.0 * highShelf (f, 10000.0); } },
            { "Warm", [&] (double f) { return 2.5 * lowShelf (f, 200.0) - 3.0 * highShelf (f, 5000.0); } },
            { "Air", [&] (double f) { return 5.0 * highShelf (f, 10000.0); } },
            { "Mid scoop", [&] (double f) { return -4.0 * bell (f, 800.0, 1.3); } },
            { "Bass cut", [&] (double f) { return -30.0 * lowShelf (f, 70.0); } },
            { "Telephone", [&] (double f) { return f < 400.0 ? -30.0 * (1.0 - lowShelf (400.0 / f, 1.5)) : f > 3200.0 ? -30.0 * (1.0 - lowShelf (f / 3200.0, 1.5)) : 0.0; } },
        };
        auto& list = table.presets[EffectKind::equo];
        for (const auto& c : curves)
        {
            auto state = start.state.vec();
            for (int b = 0; b < 31; ++b)
            {
                const auto f = 20.0 * std::pow (2.0, b / 3.0);
                const auto db = std::min (6.0, c.db (f));
                const auto raw = (int) std::lround (std::clamp (1000.0 * std::pow (10.0, db / 20.0), 0.0, 2000.0));
                if (const auto s = t->index (("Bank 1 volume " + std::to_string (b + 1)).c_str()); s >= 0)
                    state = t->with (state, s, raw);
            }
            Preset p;
            p.name = c.name;
            p.state = std::move (state);
            p.values = paramValues190tn (EffectKind::equo, start.params);
            list.push_back (std::move (p));
        }
    }

    // --- the "{control} = raw" entries of the state-backed effects: LYNX's own start, then the controls
    for (auto& [kind, list] : table.presets)
    {
        const auto* t = stateparams::tableFor (kind);
        if (t == nullptr)
            continue;
        for (auto& p : list)
        {
            if (! p.state.empty()) // (a preset with no "{control}" entry also starts from the own start)
                continue;
            const auto start = ownStart190tn (kind);
            auto state = start.state.vec();
            std::vector<std::pair<std::string, std::string>> unknown;
            for (const auto& [name, raw] : p.stateEdits)
            {
                const auto s = t->index (name.c_str());
                if (s < 0)
                    unknown.emplace_back ("{" + name + "}", std::to_string (raw)); // (reported by apply() as unresolved)
                else
                    state = t->with (state, s, raw);
            }
            auto values = paramValues190tn (kind, start.params);
            values.insert (values.end(), p.values.begin(), p.values.end());
            values.insert (values.end(), unknown.begin(), unknown.end());
            p.values = std::move (values);
            p.state = std::move (state);
        }
    }
}
