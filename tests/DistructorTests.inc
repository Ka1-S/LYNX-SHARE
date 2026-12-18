#include "core/DistructorFx.h"
#include "core/StateParams.h"

// Distructor, exact (REA_rodada71): goldens of the installation's Distructor module (Module_x64.dll, run unmodified)
// on module states of our own and this test's input, state loaded before the rate, blocks of 512. Every module type
// except the Harmor shapes (IPP vector math, last-bit differences) and the cabinet (float FFT) is bit-identical; the
// goldens below were printed with 9–17 significant digits, hence the small tolerances.
TEST (distructor_engine)
{
    using namespace lynx::distructor;
    constexpr int n = 6000;
    std::vector<float> inL (n), inR (n);
    std::uint32_t s = 12345;
    for (int i = 0; i < n; ++i)
    {
        const double env = (double) (i % 8192) / 8192.0;
        for (int c = 0; c < 2; ++c)
        {
            s = s * 1664525u + 1013904223u;
            const auto v = (float) ((double) (std::int32_t) s * 4.656612873077393e-10 * 0.6 * env);
            (c == 0 ? inL : inR)[(std::size_t) i] = v;
        }
    }
    struct Case
    {
        const char* name;
        int type, algo, os;
        bool dc;
        int ftype;
        bool smooth;
        int mode;
        std::vector<std::pair<int, int>> set;
        double ss, y100, y2500, y5999, tol;
    };
    const std::vector<Case> cases {
        { "blood", 0, 0, 0, true, 0, true, 0, { { 0, 3000 }, { 1, 7000 }, { 2, 6000 }, { 3, 5000 }, { 4, 4000 }, { 5, 1 } }, 2001.1990785276823, 0.0278644934, -0.601555288, 0.168672472, 1e-8 },
        { "fastdist", 0, 1, 1, true, 0, true, 0, { { 16, 150 }, { 17, 6 }, { 18, 100 }, { 19, 90 }, { 20, 1 } }, 143.82232147647986, 0.00746897794, -0.0530273616, 0.117043905, 1e-8 },
        { "softclip", 0, 2, 0, false, 0, true, 0, { { 21, 60 }, { 22, 140 }, { 36, 9000 } }, 1312.7187293429124, 0.00815192796, -0.242243469, 0.569292426, 1e-8 },
        { "wavefolder", 0, 14, 0, true, 0, true, 0, { { 6, 4000 }, { 7, 6000 }, { 8, 3000 }, { 9, 5000 } }, 1236.1941906718992, -0.49445802, 0.268441975, -0.121243574, 1e-8 },
        { "aperture", 0, 15, 0, false, 0, true, 0, { { 10, 3000 }, { 11, 4000 }, { 12, 6000 }, { 13, 3000 }, { 14, 7000 }, { 15, 1 } }, 1090.3262624138356, 0.0248198062, 0.312451929, -0.366700262, 1e-8 },
        { "abrasive", 0, 16, 0, true, 0, true, 0, { { 28, 3000 }, { 29, 1000 }, { 30, 7000 }, { 31, 4000 }, { 32, 6000 }, { 33, 1 } }, 239.01098844425007, 0.00306873373, -0.061636474, -0.081221506, 1e-8 },
        { "crusher", 0, 17, 2, false, 0, true, 0, { { 34, 4000 }, { 35, 6000 } }, 215.42537704839316, 0.0, -0.0133385342, 0.0485080183, 1e-8 },
        { "lp6smooth", 1, 0, 0, true, 0, true, 0, { { 39, 3000 }, { 40, 5000 } }, 3.1195923783758652, 5.37097258e-05, 0.00172995729, -0.0229271241, 1e-8 },
        { "peak", 1, 0, 0, true, 12, false, 0, { { 39, 5500 }, { 40, 8000 } }, 592.80632262414531, 0.00598734571, 0.0257016197, -0.0100544095, 1e-8 },
        { "lp24alt", 1, 0, 0, true, 11, true, 0, { { 39, 6000 }, { 40, 7000 } }, 9.1666408914450805, 0.0779398531, -0.0234151389, 0.0129876016, 1e-8 },
        { "vowel", 1, 0, 0, true, 15, false, 0, { { 39, 4000 }, { 40, 6000 } }, 1284.2456911154554, -0.00385778164, 0.211883456, 1.1561923, 1e-8 },
        { "phaser2", 1, 0, 0, true, 17, true, 0, { { 39, 5000 }, { 40, 3000 } }, 532.58466069000406, 0.00691025518, 0.0993106291, -0.175770327, 1e-8 },
        { "combminus", 1, 0, 0, true, 14, false, 0, { { 39, 3000 }, { 40, 8000 } }, 327.17195266393452, 0.00354568847, -0.145344049, 0.0769093186, 1e-8 },
        { "chorus", 2, 0, 0, true, 0, true, 2, { { 43, 60 }, { 44, 1500 }, { 45, 2500 }, { 46, 2000 }, { 47, 800 }, { 48, 500 } }, 138.33688823977343, 0.00275966898, -0.143275425, 0.00370971859, 1e-8 },
        { "flathat", 0, 5, 0, true, 0, true, 0, { { 23, 400 }, { 24, 100 }, { 25, 900 }, { 26, -300 }, { 27, 900 } }, 13.957440036846645, 0.00286740158, -0.028486846, 0.0676169544, 1e-6 },
    };
    for (const auto& c : cases)
    {
        auto m = defaultModule ((ModuleType) c.type);
        m.algorithm = c.algo, m.oversample = c.os, m.removeDc = c.dc, m.filterType = c.ftype, m.smoothFilter = c.smooth;
        m.chorusMode = c.mode;
        for (const auto& [k, v] : c.set)
            m.p[(std::size_t) k] = v;
        State st;
        st.modules.push_back (m);
        st.clip = false;
        // the FL layout round trip
        const auto parsed = parse (serialize (st));
        CHECK (parsed && parsed->modules.size() == 1 && parsed->modules[0].p == m.p && parsed->modules[0].filterType == m.filterType);
        Engine e;
        e.prepare (44100.0, 512);
        e.set (st);
        auto l = inL, r = inR;
        for (int i = 0; i < n; i += 512)
            e.process (l.data() + i, r.data() + i, std::min (512, n - i));
        double ss = 0;
        for (int i = 0; i < n; ++i)
            ss += (double) l[(std::size_t) i] * l[(std::size_t) i] + (double) r[(std::size_t) i] * r[(std::size_t) i];
        const bool ok = std::abs (ss - c.ss) < c.tol * std::max (1.0, c.ss) && std::abs (l[100] - c.y100) < c.tol + 1e-9
                        && std::abs (r[2500] - c.y2500) < c.tol + 1e-9 && std::abs (l[5999] - c.y5999) < c.tol + 1e-9;
        if (! ok)
            std::printf ("  %s: ss %.17g y %.9g %.9g %.9g\n", c.name, ss, l[100], r[2500], l[5999]);
        CHECK (ok);
    }
    // the slot blob keeps the FL state and the impulse files; the slot parameters follow FL's controls
    State st;
    st.modules.push_back (defaultModule (ModuleType::ampCab));
    st.modules.push_back (defaultModule (ModuleType::distortion));
    st.modules[0].impulse = 21;
    const auto fl = serialize (st);
    const auto blob = packBlob (fl, { { 21, std::vector<std::uint8_t> { 1, 2, 3 } } });
    const auto back = parseBlob (blob);
    CHECK (back && back->modules.size() == 2 && back->modules[0].impulseFile.size() == 3 && back->modules[1].impulseFile.empty());
    CHECK (impulsesUsed (st) == std::vector<int> { 21 } && impulsePath (21).find ("IMP Cabinet Mono Closest.wv") != std::string::npos);
    std::array<float, effectParams> p {};
    toParams (st, p.data());
    CHECK (p[0] == 0.5f && p[1] == 1.0f && p[2] == 0.5f && p[12] == 1.0f && p[6] == 0.0f);
    // with the installation: the cabinet impulses decode and every demo-project Distructor imports exactly (see the
    // real-FLP survey); here the Amp/Cab module must produce sound from an installation impulse
    if (! realFlpDir.empty())
    {
        const auto folder = std::filesystem::path (realFlpDir).parent_path() / "Plugins" / "Fruity" / "Effects" / "Distructor" / "module" / "impulses";
        if (std::filesystem::exists (folder))
        {
            setImpulseFolder (folder.string());
            State cab;
            cab.modules.push_back (defaultModule (ModuleType::ampCab));
            cab.modules[0].impulse = 1;
            cab.modules[0].p[37] = 10000;
            Engine e;
            e.prepare (44100.0, 512);
            e.set (cab);
            auto l = inL, r = inR;
            for (int i = 0; i < n; i += 512)
                e.process (l.data() + i, r.data() + i, std::min (512, n - i));
            double ss = 0;
            for (int i = 0; i < n; ++i)
                ss += (double) l[(std::size_t) i] * l[(std::size_t) i];
            CHECK (ss > 1.0);
            setImpulseFolder ({});
        }
    }
}

// Round 190zj (B-Distructor:4.0): the modules' own controls are state controls (core/StateParams.h): read and written in
// the slot's blob (the cabinet files kept), shown per module kind / algorithm on the editor page, and heard by the
// engine built from the edited state
TEST (distructor190zj_module_controls_in_the_state)
{
    using namespace lynx;
    using namespace lynx::distructor;
    State st;
    auto dist = defaultModule (ModuleType::distortion);
    dist.algorithm = 1; // Fast dist
    st.modules = { dist, defaultModule (ModuleType::filter), defaultModule (ModuleType::ampCab) };
    st.modules[2].impulse = 3;
    st.clip = false;
    const std::vector<std::uint8_t> impulse { 1, 2, 3, 4, 5 };
    const auto blob = packBlob (serialize (st), { { 3, impulse } });

    const auto* table = stateparams::tableFor (EffectKind::distructor);
    CHECK (table != nullptr);
    CHECK ((int) table->params.size() == maxModules * stateControlsPerModule + 1); // (round 190zz-A: + SHOW PEAKMETERS)
    CHECK (table->name (stateControlOfControl (0, 16)) == std::string ("M1 Fast dist pre amp"));
    CHECK (table->name (stateControlIndex (3, 0)) == std::string ("M4 Type"));
    CHECK (stateControlOfControl (0, 37) == -1); // In / Mix / Out stay slot parameters
    CHECK (table->get (blob, stateControlIndex (0, 0)).value_or (-1) == 0);
    CHECK (table->get (blob, stateControlIndex (0, 2)).value_or (-1) == 1);
    CHECK (table->get (blob, stateControlIndex (1, 0)).value_or (-1) == 1);
    CHECK (table->get (blob, stateControlIndex (2, 7)).value_or (-1) == 3);
    CHECK (table->get (blob, stateControlIndex (3, 0)).value_or (-1) == 4); // no fourth module
    CHECK (! table->get (blob, stateControlOfControl (3, 16)).has_value());
    CHECK (table->get (blob, stateControlOfControl (0, 16)).value_or (-1) == 128);

    // a control: only that value changes, the cabinet file stays with its module
    const auto edited = table->with (blob, stateControlOfControl (0, 16), 180);
    CHECK (edited != blob);
    CHECK (table->get (edited, stateControlOfControl (0, 16)).value_or (-1) == 180);
    const auto back = parseBlob (edited);
    CHECK (back.has_value() && back->modules.size() == 3);
    if (back && back->modules.size() == 3)
    {
        CHECK (back->modules[2].impulseFile == impulse);
        CHECK (back->modules[0].algorithm == 1 && back->modules[1].type == 1 && ! back->clip);
        auto expect = st.modules[0].p;
        expect[16] = 180;
        CHECK (back->modules[0].p == expect);
    }
    // the range is FL's (Fast dist's pre amp 64…192); an unchanged value or a missing module leaves the bytes alone
    CHECK (table->get (table->with (blob, stateControlOfControl (0, 16), 9999), stateControlOfControl (0, 16)).value_or (-1) == 192);
    CHECK (table->with (blob, stateControlOfControl (3, 16), 100) == blob);
    CHECK (table->with (blob, stateControlIndex (0, 0), 0) == blob);
    // another kind: a new module of it (Module_x64's initial controls); a kind on the empty place adds a module
    const auto chorus = table->with (blob, stateControlIndex (1, 0), 2);
    CHECK (table->get (chorus, stateControlIndex (1, 0)).value_or (-1) == 2);
    CHECK (table->get (chorus, stateControlOfControl (1, 43)).value_or (-1) == 108);
    const auto four = table->with (blob, stateControlIndex (3, 0), 1);
    CHECK (table->get (four, stateControlIndex (3, 0)).value_or (-1) == 1);
    // another cabinet: the old file goes (the slot no longer uses it)
    const auto cab = parseBlob (table->with (blob, stateControlIndex (2, 7), 5));
    CHECK (cab.has_value() && cab->modules.size() == 3 && cab->modules[2].impulse == 5 && cab->modules[2].impulseFile.empty());
    // a bare FL state stays bare
    const auto bare = serialize (st);
    const auto bareEdited = table->with (bare, stateControlIndex (0, 5), 0);
    CHECK (bareEdited.size() >= 4 && std::memcmp (bareEdited.data(), "LXDT", 4) != 0);
    CHECK (table->get (bareEdited, stateControlIndex (0, 5)).value_or (-1) == 0);
    CHECK (table->text (blob, stateControlIndex (0, 2), 15) == "Aperture");
    CHECK (table->text (blob, stateControlOfControl (0, 20), 1) == "B");

    // the editor page: Fast dist's own knobs shown, Aperture's hidden; the filter column shows Cutoff + Resonance
    const auto& l = plugui::layoutFor (EffectKind::distructor);
    EffectParams params {};
    auto shown = [&] (const std::vector<std::uint8_t>& state, const char* name) {
        for (const auto& item : l.items)
            if (item.type == plugui::Item::knob && item.param != nullptr && std::strcmp (item.param, name) == 0
                && plugui::isShown (EffectKind::distructor, item, 0, params, &state))
                return true;
        return false;
    };
    CHECK (shown (blob, "M1 Fast dist pre amp"));
    CHECK (shown (blob, "M1 Fast dist mix"));
    CHECK (! shown (blob, "M1 Aperture warp point"));
    CHECK (shown (blob, "M2 Filter cutoff") && ! shown (blob, "M2 Filter resonance")); // (a new filter module: LP6, one big knob)
    const auto lp12 = table->with (blob, stateControlIndex (1, 3), 2);
    CHECK (shown (lp12, "M2 Filter cutoff") && shown (lp12, "M2 Filter resonance"));
    CHECK (shown (blob, "M3 Stereo separation in"));
    CHECK (! shown (blob, "M4 Filter cutoff"));
    const auto aperture = table->with (blob, stateControlIndex (0, 2), 15);
    CHECK (shown (aperture, "M1 Aperture warp point") && ! shown (aperture, "M1 Fast dist pre amp"));
    const auto lp6 = table->with (blob, stateControlIndex (1, 3), 0);
    CHECK (shown (lp6, "M2 Filter cutoff") && ! shown (lp6, "M2 Filter resonance"));

    // the engine built from the edited state sounds different; the unedited one as before
    auto render = [] (const std::vector<std::uint8_t>& state) {
        auto fx = make (state);
        fx->prepare (44100.0);
        EffectParams p {};
        float tmp[effectParams];
        toParams (*parseBlob (state), tmp);
        for (int k = 0; k < effectParams; ++k)
            p[(std::size_t) k] = tmp[k];
        std::vector<float> l (2048), r (2048);
        for (int i = 0; i < 2048; ++i)
            l[(std::size_t) i] = r[(std::size_t) i] = 0.4f * (float) std::sin (i * 0.05);
        fx->process (l.data(), r.data(), 2048, p, 120.0);
        return l;
    };
    const auto a = render (blob), b = render (blob), c = render (edited);
    CHECK (a == b);
    CHECK (a != c);

    // round 190zj (FxAudit173d lists them as acting only in context): an algorithm's own control acts once the module
    // plays that algorithm and its own context is set — Blood's x100 scales the pre amp (above 0), Abrasive's noise band
    // shapes the noise of a wet Abrasive with its filter on and the gate open — on module 1 and module 4
    auto algorithmOf = [&] (const char* prefix) {
        for (int v = 0; v < 64; ++v)
            if (table->text (blob, stateControlIndex (0, 2), v).rfind (prefix, 0) == 0)
                return v;
        return -1;
    };
    const auto bloodAlg = algorithmOf ("Blood"), abrasiveAlg = algorithmOf ("Abrasive");
    CHECK (bloodAlg >= 0 && abrasiveAlg >= 0);
    for (const auto module : { 0, 3 })
        for (const auto& [alg, control, on] : { std::tuple { bloodAlg, std::string ("Blood x100"), 1 }, std::tuple { abrasiveAlg, std::string ("Abrasive noise band"), 9000 } })
        {
            auto withModule = table->with (blob, stateControlIndex (module, 0), 0); // (a distortion module there)
            withModule = table->with (withModule, stateControlIndex (module, 2), alg);
            const auto m = "M" + std::to_string (module + 1) + " ";
            for (const auto& [name, value] : { std::pair { std::string ("Blood pre amp"), 6000 }, std::pair { std::string ("Blood post gain"), 6000 }, std::pair { std::string ("Abrasive dry/wet"), 8000 },
                                               std::pair { std::string ("Abrasive filter"), 1 }, std::pair { std::string ("Abrasive gate threshold"), 1000 } })
                if (const auto k = table->index ((m + name).c_str()); k >= 0)
                    withModule = table->with (withModule, k, value);
            const auto index = table->index (("M" + std::to_string (module + 1) + " " + control).c_str());
            CHECK (index >= 0);
            if (index < 0)
                continue;
            const auto moved = table->with (withModule, index, on == 1 ? 1 - table->get (withModule, index).value_or (0) : on);
            CHECK (moved != withModule);
            CHECK (render (withModule) != render (moved));
        }
}

// Round 190zz-A (190zv decision O4): FL's module bar (Distructor_x64.dll's editor, REA in the round's NOTES): ◀ / ▶ swap
// neighbouring modules (wrapping), the ⚙ menu removes / adds one, every module keeps its FL parameter block (the state's
// processing-order list), SHOW PEAKMETERS is the state's last byte; the meters read the input and each module's output
TEST (distructor190zz_module_bar_and_meters)
{
    using namespace lynx;
    using namespace lynx::distructor;
    // FL's own saved states: the blocks of moved modules (presets Smooth fold, Subtle) and SHOW PEAKMETERS
    {
        State st;
        st.modules = { defaultModule (ModuleType::filter), defaultModule (ModuleType::distortion) };
        st.order = { 1, 0, 2, 3 };
        const auto bytes = serialize (st);
        CHECK (bytes.back() == 1); // (on: what LYNX always wrote)
        const auto back = parse (bytes);
        CHECK (back && back->order == st.order && back->meters);
        auto off = st;
        off.meters = false;
        const auto offBytes = serialize (off);
        CHECK (offBytes.size() == bytes.size() && offBytes.back() == 0);
        CHECK (parse (offBytes) && ! parse (offBytes)->meters);
        auto v4 = offBytes; // a version-4 state has no such byte: on
        v4[0] = 4;
        v4.pop_back();
        CHECK (parse (v4) && parse (v4)->meters);
        CHECK (columnOfBlock (st, 0) == 1 && columnOfBlock (st, 1) == 0 && columnOfBlock (st, 3) == 3);
        // FL's automation follows the module's block: FL parameter 49 + 37 (block 1's Mix) is column 0's slot parameter 1
        CHECK (slotParamOfFlParam (st, 49 + 37) == 1 && slotParamOfFlParam (st, 36) == 3 && slotParamOfFlParam (st, 5) == -1);
        CHECK (flParamOfSlotParam (st, 1) == 49 + 37 && flParamOfSlotParam (st, 5) == 38 && flParamOfSlotParam (st, 12) == -1);
        // an .flp of an edited slot: the columns' In / Mix / Out in their modules
        std::array<float, effectParams> gains {};
        gains[0] = 0.25f, gains[1] = 0.5f, gains[2] = 1.0f;
        const auto fl = parse (flStateOf (packBlob (serialize (st), {}), gains.data()));
        CHECK (fl && fl->modules[0].p[36] == 2500 && fl->modules[0].p[37] == 5000 && fl->modules[0].p[38] == 10000 && fl->order == st.order);
        CHECK (flStateOf ({ 1, 2, 3 }, gains.data()).empty());
    }
    // ◀ / ▶: the neighbours wrap; only two filled columns swap
    CHECK (neighbourColumn (0, false) == 3 && neighbourColumn (3, true) == 0 && neighbourColumn (1, true) == 2 && neighbourColumn (2, false) == 1);
    State st;
    auto dist = defaultModule (ModuleType::distortion);
    dist.algorithm = 1;
    st.modules = { dist, defaultModule (ModuleType::filter), defaultModule (ModuleType::chorus), defaultModule (ModuleType::ampCab) };
    st.modules[3].impulse = 3;
    const std::vector<std::uint8_t> impulse { 9, 8, 7 };
    const auto blob = packBlob (serialize (st), { { 3, impulse } });
    const auto swapped = withModulesSwapped (blob, 0, 3); // column 1's ◀
    const auto s1 = parseBlob (swapped);
    CHECK (s1 && s1->modules.size() == 4);
    if (s1 && s1->modules.size() == 4)
    {
        CHECK (s1->modules[0].type == 3 && s1->modules[3].type == 0 && s1->modules[3].algorithm == 1);
        CHECK ((s1->order == std::array<int, 4> { 3, 1, 2, 0 })); // (each module keeps its block)
        CHECK (s1->modules[0].impulseFile == impulse); // (the cabinet file moves with its module)
    }
    CHECK (withModulesSwapped (swapped, 0, 3) == blob); // (swapped back: the same bytes)
    // the FL state round trip of a moved module: what LYNX writes reads back the same
    if (s1)
    {
        const auto again = parse (serialize (*s1));
        CHECK (again && again->order == s1->order && again->modules.size() == 4 && again->modules[0].type == 3);
    }
    // Remove: the modules after it move left, the freed block goes to the empty column (FL: Smooth fold's [1, 0, 2, 3]
    // shape); the slot parameters of the columns move along
    const auto removed = parseBlob (withModuleRemoved (blob, 1));
    CHECK (removed && removed->modules.size() == 3);
    if (removed && removed->modules.size() == 3)
    {
        CHECK (removed->modules[0].type == 0 && removed->modules[1].type == 2 && removed->modules[2].type == 3);
        CHECK ((removed->order == std::array<int, 4> { 0, 2, 3, 1 }));
        CHECK (removed->modules[2].impulseFile == impulse);
    }
    // a swap with an empty column does nothing; Add fills the first empty column
    const auto three = withModuleRemoved (blob, 3);
    CHECK (withModulesSwapped (three, 2, 3) == three);
    CHECK (withModulesSwapped (three, 0, 3) == three);
    const auto added = parseBlob (withModuleAdded (three, ModuleType::chorus));
    CHECK (added && added->modules.size() == 4 && added->modules[3].type == 2);
    CHECK (withModuleAdded (blob, ModuleType::chorus) == blob); // (four already)
    // FL's block rule on its own: a module that moves keeps its block; blocks of emptied columns go right
    CHECK ((reassignBlocks ({ 0, 1, 2, 3 }, { 0, 1, 2, 3 }, { 1, 0, 2, 3 }) == std::array<int, 4> { 1, 0, 2, 3 }));
    CHECK ((reassignBlocks ({ 0, 1, -1, -1 }, { 1, 0, 2, 3 }, { 1, 0, -1, -1 }) == std::array<int, 4> { 0, 1, 2, 3 }));
    CHECK ((reassignBlocks ({ 0, 1, 2, 3 }, { 0, 1, 2, 3 }, { 0, 2, 3, -1 }) == std::array<int, 4> { 0, 2, 3, 1 }));
    // the slot parameters of the columns
    std::array<float, effectParams> p {};
    for (int i = 0; i < 12; ++i)
        p[(std::size_t) i] = (float) i;
    swapColumnParams (p.data(), 0, 3);
    CHECK (p[0] == 9.0f && p[2] == 11.0f && p[9] == 0.0f && p[11] == 2.0f && p[3] == 3.0f);
    removeColumnParams (p.data(), 1, 4);
    CHECK (p[3] == 6.0f && p[6] == 0.0f && p[9] == 0.5f && p[10] == 1.0f && p[11] == 0.5f);
    // SHOW PEAKMETERS is a state control (index metersControl), on by default
    const auto* table = stateparams::tableFor (EffectKind::distructor);
    CHECK (table != nullptr && table->name (metersControl) == std::string ("Show peakmeters"));
    CHECK (table->get (blob, metersControl).value_or (-1) == 1);
    const auto hidden = table->with (blob, metersControl, 0);
    CHECK (table->get (hidden, metersControl).value_or (-1) == 0 && parseBlob (hidden) && parseBlob (hidden)->modules[3].impulseFile == impulse);
    CHECK (table->with (hidden, metersControl, 1) == blob);
    // FL's meter law: 0 dB at the top, the scale's 39 dB at 10.1 % of the height
    CHECK (std::abs (meterFraction (1.0f) - 1.0f) < 1e-6f && meterFraction (0.0f) == 0.0f);
    CHECK (std::abs (meterFraction (std::pow (10.0f, -39.0f / 20.0f)) - 0.1012f) < 0.002f);
    CHECK (std::abs (meterLevel (meterFraction (0.3f)) - 0.3f) < 1e-5f);
    // the meters: the input and each module's output; the sound is the same with or without them
    {
        State m;
        auto d = defaultModule (ModuleType::distortion);
        d.algorithm = 1;
        m.modules = { d, defaultModule (ModuleType::filter) };
        Engine a, b;
        a.prepare (44100.0, 512), b.prepare (44100.0, 512);
        a.set (m), b.set (m);
        std::vector<float> l1 (512), r1 (512), l2 (512), r2 (512);
        for (int i = 0; i < 512; ++i)
            l1[(std::size_t) i] = l2[(std::size_t) i] = 0.5f * std::sin (0.05f * (float) i), r1[(std::size_t) i] = r2[(std::size_t) i] = 0.25f * std::sin (0.03f * (float) i);
        std::array<float, 2 * PeakView::meters> peaks {};
        a.process (l1.data(), r1.data(), 512);
        b.process (l2.data(), r2.data(), 512, peaks.data());
        CHECK (l1 == l2 && r1 == r2);
        CHECK (std::abs (peaks[0] - 0.5f) < 0.01f && std::abs (peaks[1] - 0.25f) < 0.01f);
        CHECK (peaks[2] > 0.0f && peaks[4] > 0.0f && peaks[6] == 0.0f && peaks[8] == 0.0f); // (two modules)
        float outPeak = 0.0f;
        for (auto x : l2)
            outPeak = std::max (outPeak, std::abs (x));
        CHECK (peaks[4] >= outPeak - 1e-6f); // (the last module's output before the clipper)
    }
    // the effect measures only while an editor asks
    {
        State one;
        one.modules = { defaultModule (ModuleType::distortion) };
        auto fx = make (serialize (one));
        auto* view = peaksOf (fx.get());
        CHECK (view != nullptr && peaksOf (nullptr) == nullptr);
        if (view != nullptr)
        {
            fx->prepare (44100.0);
            EffectParams p2 {};
            toParams (one, p2.data());
            std::vector<float> l (256, 0.3f), r (256, -0.2f);
            fx->process (l.data(), r.data(), 256, p2, 0.0);
            CHECK (view->peak[0].load() == 0.0f);
            view->want = 4;
            std::fill (l.begin(), l.end(), 0.3f), std::fill (r.begin(), r.end(), -0.2f);
            fx->process (l.data(), r.data(), 256, p2, 0.0);
            CHECK (std::abs (view->peak[0].load() - 0.3f) < 1e-6f && std::abs (view->peak[1].load() - 0.2f) < 1e-6f && view->want.load() == 3);
        }
    }
}

#include "core/FlpExport.h" // (round 191f: freshNativeState)

TEST (distructor191f_fl_automation_follows_the_module_block_and_an_edited_slot_exports)
{
    // round 191f (190zz-A's note for the integration): FL automation of a module's In / Mix / Out (block · 49 + 36…38)
    // lands on the column that holds that block, and an edited slot goes back to FL as FL's own Distructor
    using namespace lynx;
    using namespace lynx::distructor;
    State st;
    st.modules = { defaultModule (ModuleType::filter), defaultModule (ModuleType::distortion), defaultModule (ModuleType::chorus) };
    st.order = { 1, 0, 2, 3 }; // (block 1 in column 0, block 0 in column 1)
    auto slot = makeEffectSlot (EffectKind::distructor);
    slot.state = packBlob (serialize (st), {});
    toParams (st, slot.params.data());
    const auto mix0 = effectParamFromFl ("Distructor", 37, slot);      // block 0's Mix: column 1
    const auto in1 = effectParamFromFl ("Distructor", 49 + 36, slot);  // block 1's In: column 0
    CHECK (mix0 && mix0->param == 4 && in1 && in1->param == 0);
    CHECK (effectParamFromFl ("Distructor", 49 + 36) && effectParamFromFl ("Distructor", 49 + 36)->param == 3); // (by name alone: the column)
    State plain = st;
    plain.order = { 0, 1, 2, 3 };
    auto same = slot;
    same.state = packBlob (serialize (plain), {});
    for (int k : { 36, 37, 38, 49 + 36, 2 * 49 + 38, 3 * 49 + 37 })
        CHECK (effectParamFromFl ("Distructor", k, same) && effectParamFromFl ("Distructor", k, same)->param == effectParamFromFl ("Distructor", k)->param);
    // an edited slot: FL's Distructor with the columns' gains and the clipper
    slot.params[4] = 0.25f;
    slot.params[12] = 0.0f;
    const auto out = flpexport::freshNativeState (slot);
    CHECK (out && out->first == "Distructor");
    if (out)
    {
        const auto back = parse (out->second);
        CHECK (back && back->order == st.order && back->modules.size() == 3 && back->modules[1].p[37] == 2500 && ! back->clip);
    }
}
