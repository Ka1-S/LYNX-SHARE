// Round 190zv (sub-round C2): Distructor's module pages against FL's captures (kind names, per-kind colours, FL's
// captions and filter names) and the own pages of Platter (Live's Vinyl Distortion) and Soundboard (Live's Corpus)
#include "core/DistructorFx.h"
#include "core/MixSuite.h"
#include "core/Platter.h"
#include "core/Soundboard.h"

TEST (fxcap190zv_c2_platter_and_soundboard_pages)
{
    using namespace lynx;
    for (const auto kind : { EffectKind::platter, EffectKind::soundboard })
    {
        const auto& own = plugui::ownLayoutKinds();
        CHECK (std::find (own.begin(), own.end(), kind) != own.end());
        const auto& l = plugui::layoutFor (kind);
        CHECK (l.width > 0 && l.height > 0);
        // every control names one of the engine's parameters, and every parameter has a control on the page
        std::set<int> shown;
        int displays = 0;
        for (const auto& item : l.items)
        {
            if (item.type == plugui::Item::display)
            {
                ++displays;
                continue;
            }
            CHECK (item.x >= 0.0f && item.y >= 0.0f && item.x + item.w <= (float) l.width + 0.5f && item.y + item.h <= (float) l.height + 0.5f);
            if (item.param == nullptr)
                continue;
            const auto p = plugui::paramIndex (kind, item.param);
            if (p < 0)
                std::printf ("  %s: unknown parameter '%s'\n", effectInfo (kind).name, item.param);
            CHECK (p >= 0);
            shown.insert (p);
        }
        CHECK (shown.size() == effectInfo (kind).params.size());
        CHECK (displays == (kind == EffectKind::platter ? 2 : 1));
    }
    // Platter prints Live's 0.00 … 1.00 for the drives
    CHECK (mixsuite::paramText (EffectKind::platter, platter::tracingDrive, 0.5f) == "0.50");
    CHECK (mixsuite::paramText (EffectKind::platter, platter::drive, 0.0f) == "0.00");
    // Soundboard: Ratio on the beam … plate, Radius in its place on a pipe / tube
    const auto& sb = plugui::layoutFor (EffectKind::soundboard);
    const auto visible = [&] (const char* name, float type) {
        for (const auto& item : sb.items)
            if (item.param != nullptr && std::strcmp (item.param, name) == 0 && item.type == plugui::Item::knob
                && (item.whenParam == nullptr || (type >= item.whenMin && type <= item.whenMax)))
                return true;
        return false;
    };
    CHECK (visible ("Ratio", soundboard::kindValue (soundboard::Kind::plate)) && ! visible ("Radius", soundboard::kindValue (soundboard::Kind::plate)));
    CHECK (visible ("Radius", soundboard::kindValue (soundboard::Kind::pipe)) && ! visible ("Ratio", soundboard::kindValue (soundboard::Kind::tube)));
}

TEST (fxcap190zv_c2_distructor_fl_names_and_colours)
{
    using namespace lynx;
    namespace ds = distructor;
    // FL's filter menu names and kind names (flshots/distr_F00 … F20, dm_kind.png)
    CHECK (std::string (ds::filterTypeName (0)) == "Low pass 6" && std::string (ds::filterTypeName (7)) == "Notch"
           && std::string (ds::filterTypeName (13)) == "Comb +" && std::string (ds::filterTypeName (21)) == "All pass");
    CHECK (ds::stateControlText (ds::stateControlIndex (0, 0), 3) == "Speaker");
    // FL's captions: POSTGAIN (Fast dist), WET VOL (Harmor), GATE THRESH (Abrasive)
    const auto& l = plugui::layoutFor (EffectKind::distructor);
    std::set<std::string> captions;
    int tinted[4] = {};
    for (const auto& item : l.items)
    {
        if (item.type == plugui::Item::label && item.label != nullptr)
            captions.insert (item.label);
        static constexpr int kindColours[4] = { 0, 3, 5, 6 };
        for (int k = 0; k < 4; ++k)
            if (item.colour == kindColours[k])
                ++tinted[k];
        if (item.type == plugui::Item::menu && item.options != nullptr)
            CHECK (std::string (item.options).find ("Amp/Cab") == std::string::npos);
    }
    CHECK (captions.count ("Postgain") == 1 && captions.count ("Wet vol") == 1 && captions.count ("Gate thresh") == 1);
    CHECK (captions.count ("Wet volume") == 0 && captions.count ("Gate threshold") == 0);
    for (const auto n : tinted)
        CHECK (n > 0);
}
