// Round 192c: Braid's page (core/PluginLayoutSynths.cpp braidLayout): each of its parameters has one control of the right
// sort, a list has as many choices as its parameter has values, everything stands inside the page and nothing on another
// control; the synced LFO rate reads as a length. No data file.

TEST (braid192c_every_parameter_has_one_control)
{
    using namespace lynx;
    using plugui::Item;
    const auto* layout = plugui::instrumentLayout (InstrumentKind::braid);
    CHECK (layout != nullptr);
    if (layout == nullptr)
        return;
    std::vector<const plugui::LayoutItem*> controls;
    for (const auto& i : layout->items)
    {
        CHECK (i.x >= 0.0f && i.y >= 0.0f && i.x + i.w <= (float) layout->width && i.y + i.h <= (float) layout->height);
        if (i.param != nullptr && i.type != Item::value)
            controls.push_back (&i);
    }
    CHECK ((int) controls.size() == braid::paramCount);
    for (int index = 0; index < braid::paramCount; ++index)
    {
        const auto name = braid::paramName (index);
        const auto* p = modelparams::find (InstrumentKind::braid, index);
        const auto count = std::count_if (controls.begin(), controls.end(), [&] (const auto* i) { return name == i->param; });
        CHECK ((int) count == 1);
        if (count != 1 || p == nullptr)
        {
            std::printf ("  %s: %d controls\n", name.c_str(), (int) count);
            continue;
        }
        const auto& i = **std::find_if (controls.begin(), controls.end(), [&] (const auto* c) { return name == c->param; });
        if (i.type == Item::menu)
        {
            const auto choices = plugui::optionLabels (i);
            CHECK ((int) choices.size() == (int) std::lround (p->high - p->low) + 1);
            for (int o = 0; o < (int) choices.size(); ++o)
                CHECK (choices[(std::size_t) o] == braid::paramText (index, (double) (p->low + (p->high - p->low) * plugui::optionValue (i, o))));
        }
        if (i.type == Item::toggle)
            CHECK (p->stepped && p->low == 0.0f && p->high == 1.0f);
        for (const auto* other : controls)
            if (other != &i)
            {
                const bool apart = i.x + i.w <= other->x || other->x + other->w <= i.x || i.y + i.h <= other->y || other->y + other->h <= i.y;
                CHECK (apart);
                if (! apart)
                    std::printf ("  %s stands on %s\n", i.param, other->param);
            }
    }
}

TEST (braid192c_a_synced_rate_reads_as_a_length)
{
    using namespace lynx;
    for (const int index : { (int) braid::eng::lfo1Synced, braid::engineBase (1) + (int) braid::eng::lfo2Synced })
    {
        CHECK (braid::paramText (index, 0) == std::string ("8 bars"));
        CHECK (braid::paramText (index, 15) == std::string ("1/8"));
        for (int step = 7; step < 22; ++step) // "a/b" is a part of a bar: the engine's beats
        {
            int a = 0, b = 1;
            std::sscanf (braid::paramText (index, step).c_str(), "%d/%d", &a, &b);
            CHECK (std::abs (4.0 * a / b - braid::lfoSyncBeats (step)) < 1e-9);
        }
    }
}
