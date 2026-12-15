// Round 190zc (audit 0.1.35 C-automation a324c5): the mixer track's stereo separation knob is an automation target (FL's
// 0x1FC2, ±64), so FL projects' clips on it play and LYNX can make its own. New in 0.1.35: no older project holds it.

namespace views190zc
{
// issue311's one-channel song (its slightly stereo sampler tone) with the channel's insert linked, and a clip on that
// insert's separation holding `value` the whole song (none when value < 0)
inline lynx::Song withStereoClip (float value)
{
    using namespace lynx;
    auto c = issue311::sampler();
    c.mixerTrack = 1;
    auto s = issue311::song (c);
    s.mode = PlayMode::song;
    if (value < 0.0f)
        return s;
    Automation a;
    a.name = "Separation";
    a.target = { AutomationTargetKind::mixerStereo, 1, 0, 0 };
    AutomationPoint p0, p1;
    p0.tick = 0;
    p0.value = value;
    p1.tick = s.playlist[0].length;
    p1.value = value;
    a.points = { p0, p1 };
    s.automations.push_back (a);
    Clip k;
    k.kind = ClipKind::automation;
    k.automation = 0;
    k.track = 1;
    k.start = 0;
    k.length = s.playlist[0].length;
    s.playlist.push_back (k);
    return s;
}

inline double sideOf (const issue311::Rendered& r)
{
    double side = 0.0;
    for (std::size_t i = 0; i < r.left.size(); ++i)
        side = std::max (side, (double) std::abs (r.left[i] - r.right[i]));
    return side;
}
} // namespace views190zc

TEST (views190zc_mixer_stereo_is_an_automation_target)
{
    using namespace lynx;
    // the song's value both ways (0..1 = −1..1, as the pan)
    auto s = Song::makeDefault();
    while (s.mixer.size() < 3)
        s.mixer.emplace_back();
    const AutomationTarget sep { AutomationTargetKind::mixerStereo, 2, 0, 0 };
    CHECK (s.setTargetValue (sep, 1.0f) && std::abs (s.mixer[2].stereo - 1.0f) < 1e-6f);
    CHECK (std::abs (s.targetValue (sep) - 1.0f) < 1e-6f);
    CHECK (s.setTargetValue (sep, 0.25f) && std::abs (s.mixer[2].stereo + 0.5f) < 1e-6f);
    CHECK (! s.setTargetValue ({ AutomationTargetKind::mixerStereo, 99, 0, 0 }, 0.5f));

    // the project keeps the clip's target by name, read back the same
    const auto song = views190zc::withStereoClip (1.0f);
    juce::String error;
    const auto back = ProjectFile::fromJson (ProjectFile::toJsonExact (song), error);
    CHECK (back.has_value() && ! back->automations.empty() && back->automations[0].target == AutomationTarget { AutomationTargetKind::mixerStereo, 1, 0, 0 });
    CHECK (ProjectFile::toJsonExact (song).contains ("\"mixerStereo\""));

    // played: a clip at +100 % (mono) folds the tone's two sides into one; at the knob's own value (0.5 = normal) nothing
    // changes, bit for bit
    const auto none = issue311::render (views190zc::withStereoClip (-1.0f));
    const auto mono = issue311::render (views190zc::withStereoClip (1.0f));
    const auto normal = issue311::render (views190zc::withStereoClip (0.5f));
    std::printf ("  separation clip: side %.5f without, %.7f at mono\n", views190zc::sideOf (none), views190zc::sideOf (mono));
    CHECK (views190zc::sideOf (none) > 0.001);
    CHECK (views190zc::sideOf (mono) < 1.0e-5);
    CHECK (normal.left == none.left && normal.right == none.right);
}
