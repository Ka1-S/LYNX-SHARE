// LYNX's own presets for the FL effects whose settings live in the plugin's state (round 190sn, QUEUE-0.1.33 item 78):
// Maximus and Distructor. Each preset is the whole state, written from the documented layouts (core/NativeSlots.h,
// core/DistructorFx.h); designed for LYNX, nothing taken from FL's preset files. Included by core/EffectPresets.cpp; FL's
// own presets stay listed beside them when FL Studio is installed. (Inside core/EffectPresets.cpp's unnamed namespace.)
void addOwnStateBanks (Table& table)
{
    using nativeslots::Law;
    using nativeslots::MaximusDesign;
    // the slot's parameters as "#value" by name, so apply() restores them as they were
    const auto values = [] (EffectKind kind, const EffectParams& params) {
        std::vector<std::pair<std::string, std::string>> out;
        const auto& info = effectInfo (kind).params;
        for (std::size_t i = 0; i < info.size(); ++i)
        {
            char t[32];
            std::snprintf (t, sizeof (t), "#%.6g", (double) params[i]);
            out.emplace_back (info[i].name, t);
        }
        return out;
    };
    {
        auto& list = table.presets[EffectKind::maximus];
        const auto add = [&] (const char* name, const char* folder, const MaximusDesign& d) {
            maximusfx::Blob blob;
            blob.state = nativeslots::maximusState (d);
            Preset p;
            p.name = name, p.folder = folder;
            p.state = maximusfx::pack (blob);
            list.push_back (std::move (p));
        };
        add ("Clean, 0 dB ceiling", "", nativeslots::defaultMaximus());
        MaximusDesign d;
        d.band[3].law = Law { -16.0, 1.8, 12.0, 1.0, -0.3 };
        add ("Gentle glue", "Mix bus", d);
        d = {};
        for (int b = 0; b < 3; ++b)
            d.band[(std::size_t) b].law = Law { -24.0, 3.0, 10.0, 1.5, 9.5 };
        d.band[3].law = Law { -6.0, 10.0, 3.0, 2.0, -0.3 };
        add ("Loud master", "Mastering", d);
        d = {};
        d.band[3].law = Law { -1.5, 50.0, 1.0, 0.0, -0.3 };
        add ("Brickwall", "Mastering", d);
        d = {};
        d.band[0].law = Law { -26.0, 4.0, 8.0, 3.0, 9.5 };
        d.band[0].p[9] = 3000;
        d.band[3].law = Law { -3.0, 8.0, 3.0, 0.0, -0.3 };
        add ("Tight low end", "Mix bus", d);
        d = {};
        d.band[1].law = Law { -24.0, 3.0, 12.0, 2.0, 9.5 };
        d.band[2].law = Law { -30.0, 4.0, 8.0, 0.0, 9.5 }; // (calms the harsh top)
        d.band[3].law = Law { -10.0, 2.0, 8.0, 0.0, -0.3 };
        add ("Smooth vocal", "Vocals", d);
        d = {};
        for (int b = 0; b < 3; ++b)
        {
            d.band[(std::size_t) b].law = Law { -18.0, 3.0, 6.0, 2.0, 9.5 };
            d.band[(std::size_t) b].p[6] = 3000; // a slower attack lets the hits through
            d.band[(std::size_t) b].p[9] = 3500;
        }
        d.band[3].law = Law { -4.0, 6.0, 3.0, 0.0, -0.3 };
        add ("Drum punch", "Drums", d);
        d = {};
        d.global[5] = 500; // half the bands' sound, half the dry: parallel compression
        for (int b = 0; b < 3; ++b)
            d.band[(std::size_t) b].law = Law { -36.0, 8.0, 6.0, 8.0, 9.5 };
        d.band[3].law = Law { -3.0, 6.0, 3.0, 0.0, -0.3 };
        add ("Parallel squash", "Drums", d);
        d = {};
        d.band[2].law = Law { -40.0, 1.0, 6.0, 3.0, 9.5 }; // (no compression: the top band 3 dB up)
        d.band[2].p[3] = -400;                              // and wider
        d.band[3].law = Law { -3.0, 8.0, 3.0, 0.0, -0.3 };
        add ("Wide air", "Mastering", d);
    }
    {
        auto& list = table.presets[EffectKind::distructor];
        using distructor::ModuleType;
        const auto add = [&] (const char* name, const char* folder, std::vector<distructor::ModuleState> modules) {
            distructor::State s;
            s.modules = std::move (modules);
            const auto state = distructor::serialize (s);
            EffectParams params {};
            if (const auto parsed = distructor::parse (state))
                distructor::toParams (*parsed, params.data());
            Preset p;
            p.name = name, p.folder = folder;
            p.state = distructor::packBlob (state, {});
            p.values = values (EffectKind::distructor, params);
            list.push_back (std::move (p));
        };
        const auto module = [] (ModuleType t, int algorithm = 0, int filter = 0, int impulse = 1, int output = 5000) {
            auto m = distructor::defaultModule (t);
            m.algorithm = algorithm, m.filterType = filter, m.impulse = impulse;
            m.p[38] = output; // (the module's output volume, 5000 = unity)
            return m;
        };
        // the impulses are FL's when FL is installed, else LYNX's own (core/NativeCabinets.h)
        add ("Crunch combo", "Guitar", { module (ModuleType::distortion, 1), module (ModuleType::ampCab, 0, 0, 6) });
        add ("Heavy stack", "Guitar", { module (ModuleType::distortion, 4), module (ModuleType::distortion, 2), module (ModuleType::ampCab, 0, 0, 43) });
        add ("Clean chorus", "Guitar", { module (ModuleType::chorus), module (ModuleType::ampCab, 0, 0, 11) });
        add ("Far room amp", "Guitar", { module (ModuleType::distortion, 1), module (ModuleType::ampCab, 0, 0, 25) });
        add ("Small box", "Lo-fi", { module (ModuleType::distortion, 7, 0, 1, 2400), module (ModuleType::ampCab, 0, 0, 4) });
        add ("Fuzz chorus", "Synth", { module (ModuleType::distortion, 9, 0, 1, 1400), module (ModuleType::chorus) });
    }
}
