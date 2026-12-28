// Round 194t (after #594; FL 2026.1.7 live 12-28, gui-batch-fl/594/c-vol-after.png): FL's Channel rack has an "Automation"
// group, the automation clips' channels, and switches to it on a knob's Create automation clip. LYNX: the view
// rackfilter::automation lists the automation rows (core/RackAutomation.h) and hides the channels.

TEST (autofilter194t_automation_view_shows_the_clips_only)
{
    using namespace lynx;
    Song s;
    s.channels.resize (3);
    s.channelGroups = { "Leads" };
    s.channels[2].group = 0;
    s.automations.push_back (Automation {});
    // the channels are hidden, the automation rows shown
    for (int c = 0; c < 3; ++c)
        CHECK (! rackfilter::shows (s, c, rackfilter::automation));
    CHECK (rackauto::shownUnder (s, rackfilter::automation));
    CHECK (rackfilter::clamp (s, rackfilter::automation) == rackfilter::automation);
    CHECK (rackfilter::groupForNewChannel (rackfilter::automation) == -1); // (a new channel joins no group there)
    // FL's own group of that name (an imported .flp) belongs to the view
    s.channelGroups.push_back ("Automation clips");
    s.channels[1].group = 1;
    CHECK (rackfilter::shows (s, 1, rackfilter::automation) && ! rackfilter::shows (s, 0, rackfilter::automation));
    CHECK (rackfilter::isAutomationName ("Automation") && rackfilter::isAutomationName ("Automation clips") && ! rackfilter::isAutomationName ("Leads"));
    // the other views keep their meaning
    CHECK (! rackauto::shownUnder (s, rackfilter::audioClips) && ! rackauto::shownUnder (s, rackfilter::unsorted));
    CHECK (rackfilter::shows (s, 0, rackfilter::all));
}
