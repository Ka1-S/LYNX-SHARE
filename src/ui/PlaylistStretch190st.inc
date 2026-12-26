// Round 190st (0.1.33 block B, the owner's decisions of 2026-11-29 in /mnt/e/lynx-work/audioedit_190st/DESIGN.md):
//  - issue #316: a WAV's cue points and regions on Playlist audio clips (FL 2026's flags, core/FileMarkers.h), their
//    names in the hint bar (LYNX extra) and "Copy file markers to the Playlist";
//  - issue #314: stretch markers reachable on every audio clip (the warp markers of round 175a / 190gi, the same data):
//    the clip menu's submenu, Shift + drag slides the audio under a flag, a flag's own menu, a double click removes it,
//    the speed readout (LYNX extra) and an unbound key to add one at the mouse. Each layout speaks its DAW's language:
//    "Stretch markers" (REAPER's term) in the Pattern and Simple layouts, Live's "Warp markers" in Clip-launch;
//  - issue #291: the stretch grip (core/StretchGrip.h).
// Included at the end of PlaylistComponent.cpp.

// (stretch190st::warpWords, the layouts' words: at the top of PlaylistComponent.cpp)

// ---- #316: the file's cue points -------------------------------------------------------------------------------------

std::shared_ptr<const SampleData> PlaylistComponent::clipSampleData (int index) const
{
    const auto& song = engine.getSong();
    if (index < 0 || index >= (int) song.playlist.size())
        return nullptr;
    const auto& c = song.playlist[(std::size_t) index];
    if (c.kind != ClipKind::audio || c.channel < 0 || c.channel >= (int) song.channels.size())
        return nullptr;
    const auto& path = song.channels[(std::size_t) c.channel].samplePath;
    if (fileSampleCache.size() < song.channels.size())
        fileSampleCache.resize (song.channels.size());
    auto& slot = fileSampleCache[(std::size_t) c.channel];
    if (slot.path == path)
        if (auto data = slot.data.lock())
            return data;
    // (the engine loaded it to play it; nothing is read here)
    auto data = engine.getSampleLibrary().findLoaded (lynx::utf8text::toJuce (path));
    slot = { path, data };
    return data;
}

std::vector<filemarkers::Flag> PlaylistComponent::clipFileFlags (int index) const
{
    const auto& song = engine.getSong();
    if (index < 0 || index >= (int) song.playlist.size() || liveArrangeLook())
        return {};
    const auto& c = song.playlist[(std::size_t) index];
    if (c.kind != ClipKind::audio || c.channel < 0 || c.channel >= (int) song.channels.size())
        return {};
    const auto& channel = song.channels[(std::size_t) c.channel];
    // (only a WAV carries them: no library lookup for the other files)
    const auto& file = channel.samplePath;
    const auto wav = file.size() > 4 && file[file.size() - 4] == '.' && (file[file.size() - 3] | 0x20) == 'w' && (file[file.size() - 2] | 0x20) == 'a'
                     && (file[file.size() - 1] | 0x20) == 'v';
    if (! wav || clipops::playsBackwards (channel, c))
        return {};
    const auto data = clipSampleData (index);
    if (data == nullptr || data->fileMarkers.empty() || ! (data->sampleRate > 0.0))
        return {};
    const auto rate = data->sampleRate;
    const auto markers = clipWarpMarkers (index);
    const auto span = clipops::clipSpan (channel, data);
    const auto perTick = clipops::framesPerTick (channel, c, (double) span.frames, rate, song.bpm);
    return filemarkers::flags (data->fileMarkers, [&] (double frame) {
        double tick = 0.0;
        if (markers.size() >= 2) // (a warped clip: the frame's beat through its markers)
            tick = warpedit::clipTickOfBeat (c, warpedit::beatAt (markers, frame / rate));
        else if (perTick > 0.0)
            tick = (double) c.start - ((double) c.offset + (double) c.offsetFraction) + (frame - (double) span.first) / perTick;
        else
            return std::nan ("");
        return tick >= (double) c.start && tick <= (double) c.end() ? tick : std::nan ("");
    });
}

// FL's flags (live check 190st fl-04z): 4 x 4 px right triangles on the body's top row, the vertical side on the marker
// (mirrored for a region's end), and a 1 px dark line through the body under the waveform (`lines`)
void PlaylistComponent::paintFileFlags (juce::Graphics& g, const std::vector<filemarkers::Flag>& flags, juce::Rectangle<float> body, bool lines) const
{
    if (flags.empty() || body.getHeight() < 6.0f)
        return;
    const auto top = (int) std::round (body.getY());
    const auto draw = [&] (double tick, unsigned colour, bool end) {
        const auto x = (int) std::round (tickToX (tick));
        if ((float) x < body.getX() || (float) x >= body.getRight())
            return;
        if (lines)
        {
            g.setColour (juce::Colour (filemarkers::lineColour));
            g.fillRect (x, top + 4, 1, (int) body.getBottom() - top - 4);
            return;
        }
        g.setColour (juce::Colour (colour));
        for (int row = 0; row < 4; ++row)
            g.fillRect (end ? x - (4 - row) : x, top + row, 4 - row, 1); // (a region's end: left of its line, FL fl-04 x 795-798 | 799)
    };
    for (const auto& f : flags)
    {
        if (f.tick >= 0.0)
            draw (f.tick, f.marker.isRegion() ? filemarkers::regionStartColour : filemarkers::markerColour, false);
        if (f.endTick >= 0.0)
            draw (f.endTick, filemarkers::regionEndColour, true);
    }
}

std::optional<filemarkers::Flag> PlaylistComponent::fileFlagAt (int index, juce::Point<int> p) const
{
    if (! filemarkers::hintsOn || index < 0)
        return std::nullopt;
    const auto bounds = clipBounds (index);
    if (! bounds.contains (p) || p.y < bounds.getY() + (int) clipTitleHeight)
        return std::nullopt;
    for (const auto& f : clipFileFlags (index))
        for (const auto tick : { f.tick, f.endTick })
            if (tick >= 0.0 && std::abs (tickToX (tick) - p.x) <= 3.0)
                return f;
    return std::nullopt;
}

juce::String PlaylistComponent::fileFlagHint (const filemarkers::Flag& f, double sampleRate) const
{
    const auto name = lynx::utf8text::toJuce (f.marker.name);
    const auto at = juce::String (filemarkers::timeText ((double) f.marker.start / sampleRate));
    if (f.marker.isRegion())
    {
        const auto to = juce::String (filemarkers::timeText ((double) f.marker.end / sampleRate));
        return name.isEmpty() ? tr ("Region - {0} to {1}", { at, to }) : tr ("Region \"{0}\" - {1} to {2}", { name, at, to });
    }
    return name.isEmpty() ? tr ("Marker - {0}", { at }) : tr ("Marker \"{0}\" - {1}", { name, at });
}

void PlaylistComponent::copyFileMarkers (int index)
{
    const auto flags = clipFileFlags (index);
    if (flags.empty())
        return;
    int added = 0;
    engine.editSong ([&] (Song& s) { added = filemarkers::copyToSong (s.markers(), flags, tr ("Marker").toStdString()); });
    ui::postHint ({ tr ("{0} markers added to the Playlist", { juce::String (added) }), {}, false, false }, 2500);
    repaint();
}

// ---- #314: stretch markers ------------------------------------------------------------------------------------------

void PlaylistComponent::updateWarpHover (juce::Point<int> p)
{
    int over = -1;
    if (clipwarp::showSpeeds && drag == Drag::none && hover.clip >= 0 && warpMarkerAt (hover.clip, p) > 0)
        over = hover.clip;
    if (over == warpHoverClip)
        return;
    for (const auto clip : { warpHoverClip, over })
        if (clip >= 0 && clip < (int) engine.getSong().playlist.size())
            repaint (clipBounds (clip).expanded (2));
    warpHoverClip = over;
}

// REAPER's rate on the strip (LYNX extra playlist.stretchSpeeds): each stretch between two markers tinted (faster warm,
// slower cool) and labelled with its speed, while one of the clip's markers is pointed at or dragged
void PlaylistComponent::paintStretchSpeeds (juce::Graphics& g, const Clip& c, int index, juce::Rectangle<float> body, const std::vector<WarpPoint>& markers) const
{
    if (! clipwarp::showSpeeds || markers.size() < 2 || index < 0 || body.getHeight() < 10.0f
        || ! ((drag == Drag::warpMarker && warpClip == index) || (drag == Drag::none && warpHoverClip == index)))
        return;
    const auto speeds = clipwarp::speeds (markers, engine.getSong().bpm, c.stretch);
    g.setFont (theme::font (theme::type::caption));
    for (std::size_t k = 0; k < speeds.size(); ++k)
    {
        const auto x0 = juce::jmax (body.getX(), (float) tickToX (warpedit::clipTickOfBeat (c, markers[k].beats)));
        const auto x1 = juce::jmin (body.getRight(), (float) tickToX (warpedit::clipTickOfBeat (c, markers[k + 1].beats)));
        if (x1 - x0 < 2.0f)
            continue;
        const auto rate = speeds[k];
        if (std::abs (rate - 1.0) > 0.0005)
        {
            g.setColour (rate > 1.0 ? juce::Colour (0x2aff8c3c) : juce::Colour (0x2a5096ff));
            g.fillRect (juce::Rectangle<float> (x0, body.getY(), x1 - x0, body.getHeight()));
        }
        const auto text = "x" + juce::String (rate, 2);
        const auto width = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text);
        if (x1 - x0 < width + 8.0f)
            continue;
        const auto label = juce::Rectangle<float> ((x0 + x1 - width) * 0.5f - 3.0f, body.getY() + 9.0f, width + 6.0f, 14.0f);
        g.setColour (theme::colour::bg0.withAlpha (0.65f));
        g.fillRoundedRectangle (label, 3.0f);
        g.setColour (theme::colour::textPrimary);
        g.drawText (text, label, juce::Justification::centred, false);
    }
}

void PlaylistComponent::addStretchMarkerMenu (juce::PopupMenu& menu, int index, std::shared_ptr<const SampleData> sample, const juce::String& path, bool warpable)
{
    const auto live = stretch190st::warpWords();
    const auto has = warpable && clipWarpMarkers (index).size() >= 2;
    juce::PopupMenu sub;
    sub.addItem (live ? tr ("Edit warp markers") : tr ("Edit stretch markers"), warpable && ! has, false, [this, index, live] {
        const auto file = clipFileSeconds (index);
        engine.editSong ([&] (Song& s) { clipwarp::beginEdit (s, index, file); });
        ui::postHint ({ live ? tr ("Warp markers: double-click the strip under the title to add one, then drag it")
                             : tr ("Stretch markers: double-click the strip under the title to add one, then drag it"),
                        {}, false, false }, 4000);
        repaint();
    });
    sub.addItem (tr ("Add markers at transients"), warpable, false, [this, index, sample] {
        int added = 0;
        engine.editSong ([&] (Song& s) { added = clipwarp::addAtTransients (s, index, *sample); });
        ui::postHint ({ added > 0 ? tr ("{0} markers added at the transients", { juce::String (added) }) : tr ("No transient found"), {}, false, false }, 2500);
        repaint();
    });
    sub.addSeparator();
    // (round 190gi's two items, moved in here: the owner's decision 2026-11-29)
    sub.addItem (tr ("Auto-warp"), warpable, false, [this, index, sample, file = juce::File (path).getFileNameWithoutExtension().toStdString()] {
        // round 190wr (audit W2 X3): the analysis on a worker behind a progress window (modal: the clip stays put)
        auto found = std::make_shared<autowarp::Result>();
        const auto& song = engine.getSong();
        ui::runSmartJob (tr ("Auto-warp"), tr ("Finding the beats..."),
                         [found, sample, file, bpm = song.bpm, beats = song.beatsPerBar] (const ui::SmartJobContext&) {
                             *found = clipwarp::autoWarpAnalysis (*sample, bpm, beats, file);
                         },
                         [safe = juce::Component::SafePointer<PlaylistComponent> (this), found, sample, index] {
                             if (safe == nullptr)
                                 return;
                             int placed = 0;
                             safe->engine.editSong ([&] (Song& s) { placed = clipwarp::applyAutoWarp (s, index, *sample, *found); });
                             ui::Hint done;
                             done.text = placed > 0 ? tr ("Auto-warp: {0} markers", { juce::String (placed) }) : tr ("Auto-warp found no beat to lock to");
                             ui::postHint (done, 2500);
                             safe->repaint();
                         });
    });
    sub.addItem (tr ("Quantize audio"), warpable, false, [this, index, sample] {
        int placed = 0;
        engine.editSong ([&] (Song& s) { placed = clipwarp::quantize (s, index, *sample); });
        ui::Hint done;
        done.text = placed > 0 ? tr ("{0} warp markers placed", { juce::String (placed) }) : tr ("No attack to quantize here");
        ui::postHint (done, 2500);
        repaint();
    });
    sub.addSeparator();
    sub.addItem (live ? tr ("Remove all warp markers") : tr ("Remove all stretch markers"), has, false, [this, index] {
        engine.editSong ([index] (Song& s) { clipwarp::removeAll (s, index); });
        repaint();
    });
    menu.addSubMenu (live ? tr ("Warp markers") : tr ("Stretch markers"), sub, warpable);
}

bool PlaylistComponent::flagMenu (const juce::MouseEvent& e, int hit)
{
    if (! e.mods.isPopupMenu() || hit < 0)
        return false;
    const auto marker = warpMarkerAt (hit, e.getPosition());
    if (marker <= 0)
        return false;
    const auto markers = clipWarpMarkers (hit);
    const auto live = stretch190st::warpWords();
    const auto last = marker + 1 >= (int) markers.size();
    juce::PopupMenu menu;
    menu.addItem (tr ("Remove this marker"), ! last, false, [this, hit, marker] {
        const auto file = clipFileSeconds (hit);
        engine.editSong ([&] (Song& s) { clipwarp::removeMarker (s, hit, marker, file); });
        repaint();
    });
    menu.addItem (tr ("Snap this marker to the grid"), true, false, [this, hit, marker] {
        const auto& clip = engine.getSong().playlist[(std::size_t) hit];
        const auto markersNow = clipWarpMarkers (hit);
        if (marker >= (int) markersNow.size())
            return;
        const auto tick = (double) snapLine (warpedit::clipTickOfBeat (clip, markersNow[(std::size_t) marker].beats));
        const auto beats = (tick - warpedit::clipTickOfBeat (clip, 0.0)) / (ppq * std::clamp (clip.stretch, 0.01, 100.0));
        const auto file = clipFileSeconds (hit);
        engine.editSong ([&] (Song& s) { clipwarp::moveMarker (s, hit, marker, beats, file); });
        repaint();
    });
    menu.addSeparator();
    menu.addItem (live ? tr ("Remove all warp markers") : tr ("Remove all stretch markers"), true, false, [this, hit] {
        engine.editSong ([hit] (Song& s) { clipwarp::removeAll (s, hit); });
        repaint();
    });
    lastTouchActionForSnapshot = "flag menu " + juce::String (marker);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }));
    return true;
}

bool PlaylistComponent::flagDoubleClick (const juce::MouseEvent& e, int hit)
{
    if (hit < 0 || e.mods.isAltDown())
        return false;
    const auto marker = warpMarkerAt (hit, e.getPosition());
    const auto markers = clipWarpMarkers (hit);
    if (marker <= 0 || marker + 1 >= (int) markers.size()) // (the end marker stays: it is the clip's length)
        return marker > 0;
    const auto file = clipFileSeconds (hit);
    engine.editSong ([&] (Song& s) { clipwarp::removeMarker (s, hit, marker, file); });
    repaint();
    return true;
}

bool PlaylistComponent::runStretchAction (const std::string& id)
{
    const auto& song = engine.getSong();
    if (id == "playlist.addStretchMarker")
    {
        bool edge = false;
        const auto hit = lastMouse.x >= 0 ? clipAt (lastMouse.x, lastMouse.y, edge) : -1;
        if (hit < 0 || song.playlist[(std::size_t) hit].kind != ClipKind::audio)
        {
            ui::postHint ({ tr ("Point at an audio clip first"), {}, false, false }, 2500);
            return true;
        }
        const auto file = clipFileSeconds (hit);
        const auto tick = xToTick (lastMouse.x);
        engine.editSong ([&] (Song& s) {
            if (! clipwarp::beginEdit (s, hit, file))
                return;
            const auto& c = s.playlist[(std::size_t) hit];
            const auto markers = warpedit::editableMarkers (s.channels[(std::size_t) c.channel].sampler, file);
            const auto beats = (tick - warpedit::clipTickOfBeat (c, 0.0)) / (ppq * std::clamp (c.stretch, 0.01, 100.0));
            clipwarp::addMarker (s, hit, warpedit::secondsAt (markers, beats), file);
        });
        repaint();
        return true;
    }
    if (id == "playlist.stretchFromPosition") // round 192e (#291)
    {
        const auto on = ! stretchgrip::fromSongPosition;
        if (on) // (the pin sits on the stretch grip, which shows with STRETCH on: asked for, both come with it)
        {
            const auto patternLayout = layoutstyle::current() == layoutstyle::Style::pattern;
            if (! stretchgrip::enabled (patternLayout))
                workflowextras::setExtra (patternLayout ? "playlist.stretchGrip" : "playlist.stretchGripOther", true);
            if (! EditorGlobals::get().stretchOnResize)
                setStretchOnResize (true);
        }
        workflowextras::setExtra ("playlist.stretchFromPosition", on);
        ui::postHint ({ tr ("Stretch from the song position (LYNX)"), on ? tr ("On") : tr ("Off"), false, false });
        repaint();
        return true;
    }
    const auto longer = id == "playlist.stretchLonger" || id == "playlist.stretchLongerFine";
    const auto shorter = id == "playlist.stretchShorter" || id == "playlist.stretchShorterFine";
    if (! longer && ! shorter)
        return false;
    const auto step = (double) gridTicks() * (id.ends_with ("Fine") ? stretchgrip::fineFactor : 1.0);
    std::vector<int> audio;
    for (const auto i : selection)
        if (i >= 0 && i < (int) song.playlist.size() && song.playlist[(std::size_t) i].kind == ClipKind::audio)
            audio.push_back (i);
    if (audio.empty())
    {
        ui::postHint ({ tr ("Select audio clips first"), {}, false, false }, 2500);
        return true;
    }
    engine.editSong ([&] (Song& s) {
        for (const auto i : audio)
        {
            const auto before = s.playlist;
            const auto& c = before[(std::size_t) i];
            if (const auto anchor = stretchAnchor (c); anchor >= 0.0) // (round 192e: the end moves a step, the pin stays)
                pltracks::stretchAudioClipAround (s, before, i, anchor, stretchgrip::ratioForSteps (anchor, (double) (c.start + c.length), step, longer ? 1.0 : -1.0, c.stretch),
                                                  EditorGlobals::get().createVariants);
            else if (const auto length = stretchgrip::lengthForSteps (c.length, (double) c.length, step, longer ? 1.0 : -1.0, c.stretch); length > 0)
                pltracks::stretchAudioClip (s, before, i, c.start, length, EditorGlobals::get().createVariants);
        }
    });
    repaint();
    return true;
}

// ---- #291: the stretch grip -------------------------------------------------------------------------------------------

bool PlaylistComponent::gripActive (int index) const
{
    const auto& song = engine.getSong();
    if (index < 0 || index >= (int) song.playlist.size() || ! EditorGlobals::get().stretchOnResize
        || ! stretchgrip::enabled (layoutstyle::current() == layoutstyle::Style::pattern))
        return false;
    const auto& c = song.playlist[(std::size_t) index];
    return c.kind == ClipKind::audio && c.channel >= 0 && c.channel < (int) song.channels.size()
           && ! clipops::playsBackwards (song.channels[(std::size_t) c.channel], c);
}

juce::Rectangle<float> PlaylistComponent::gripBand (int index) const
{
    const auto r = clipBounds (index).toFloat();
    return { r.getX(), r.getY() + clipTitleHeight, r.getWidth(), juce::jmin ((float) stretchgrip::bandHeight, juce::jmax (0.0f, r.getHeight() - clipTitleHeight)) };
}

// Round 192e (#291, "playlist.stretchFromPosition"): the song tick a stretch of `c` holds, -1: its start. The position the
// Playlist's playhead shows (none in Pattern mode, or at the song's very start)
double PlaylistComponent::stretchAnchor (const Clip& c) const
{
    return stretchgrip::fromSongPosition && playheadTick >= 0.0 && stretchgrip::inside (c.start, c.length, playheadTick) ? playheadTick : -1.0;
}

// the grips the playhead crosses, where the pins are
std::vector<juce::Rectangle<float>> PlaylistComponent::stretchPins() const
{
    std::vector<juce::Rectangle<float>> pins;
    if (! stretchgrip::fromSongPosition || playheadTick < 0.0 || ! EditorGlobals::get().stretchOnResize)
        return pins;
    const auto& clips = engine.getSong().playlist;
    for (int i = 0; i < (int) clips.size(); ++i)
        if (stretchAnchor (clips[(std::size_t) i]) >= 0.0 && gripActive (i))
            if (const auto band = gripBand (i); band.getHeight() >= 4.0f && band.getBottom() > (float) gridArea().getY() && band.getY() < (float) gridArea().getBottom())
                pins.push_back (band);
    return pins;
}

// drawn with the playhead (over the cached picture), inside its column
void PlaylistComponent::paintStretchPins (juce::Graphics& g, float x) const
{
    const auto pins = stretchPins();
    if (pins.empty())
        return;
    const juce::Graphics::ScopedSaveState state (g);
    if (! g.reduceClipRegion (gridArea()))
        return;
    for (const auto& band : pins)
    {
        const auto head = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ x + 0.25f, band.getCentreY() });
        g.setColour (theme::colour::bg0);
        g.fillEllipse (head.expanded (1.5f));
        g.setColour (theme::colour::accent);
        g.fillEllipse (head);
    }
}

// faint stripes over the band (only while STRETCH is on: the paint gate's views have it off)
void PlaylistComponent::paintGrip (juce::Graphics& g, juce::Rectangle<float> band) const
{
    const auto visible = band.getIntersection (g.getClipBounds().toFloat());
    if (visible.isEmpty())
        return;
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    for (auto x = std::floor (visible.getX() / 4.0f) * 4.0f; x < visible.getRight(); x += 4.0f)
        g.drawLine (x, band.getBottom() - 1.0f, x + band.getHeight() - 2.0f, band.getY() + 1.0f, 1.0f);
}

bool PlaylistComponent::gripMouseDown (const juce::MouseEvent& e, int hit)
{
    if (! e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || ! gripActive (hit) || ! gripBand (hit).contains (e.position)
        || warpMarkerAt (hit, e.getPosition()) > 0) // (a flag keeps its own drag)
        return false;
    const auto& c = engine.getSong().playlist[(std::size_t) hit];
    gripDownTick = xToTick (e.x);
    gripGrab = gripDownTick - (double) c.start;
    if (gripGrab < 1.0)
        return false;
    drag = Drag::stretchGrip;
    gripClip = hit;
    gripLength0 = c.length;
    gripStretch0 = c.stretch;
    gripAnchor = stretchAnchor (c); // (held from here on, also while the song plays)
    gripOriginals = engine.getSong().playlist;
    postDragHint();
    return true;
}

void PlaylistComponent::gripMouseDrag (const juce::MouseEvent& e)
{
    if (gripClip < 0 || gripClip >= (int) gripOriginals.size())
        return;
    const auto& c = gripOriginals[(std::size_t) gripClip];
    auto target = stretchgrip::dragTarget (gripDownTick, gripDownTick, xToTick (e.x), e.mods.isShiftDown());
    if (! e.mods.isShiftDown() && ! e.mods.isAltDown())
        target = (double) snap (target + gridTicks() / 2.0, true);
    if (gripAnchor >= 0.0) // round 192e
    {
        const auto ratio = stretchgrip::ratioAround (gripAnchor, gripDownTick, target, gripStretch0);
        const auto span = stretchgrip::spanAround (c.start, c.length, gripAnchor, ratio);
        const auto& now = engine.getSong().playlist[(std::size_t) gripClip];
        if (ratio <= 0.0 || (span.start == now.start && span.length == now.length))
            return;
        engine.editSong ([this, ratio] (Song& s) {
            s.playlist = gripOriginals;
            pltracks::stretchAudioClipAround (s, gripOriginals, gripClip, gripAnchor, ratio, EditorGlobals::get().createVariants);
        });
        postDragHint();
        repaint();
        return;
    }
    const auto length = stretchgrip::lengthFor (gripLength0, gripGrab, target - (double) c.start, gripStretch0);
    if (length <= 0 || length == engine.getSong().playlist[(std::size_t) gripClip].length)
        return;
    engine.editSong ([this, length, start = c.start] (Song& s) {
        s.playlist = gripOriginals;
        pltracks::stretchAudioClip (s, gripOriginals, gripClip, start, length, EditorGlobals::get().createVariants);
    });
    postDragHint();
    repaint();
}

juce::String PlaylistComponent::gripText (const Clip& c) const
{
    const auto from = gripLength0 > 0 ? gripLength0 : c.length;
    return tr ("Stretch  {0} -> {1} beats  (x{2})", { juce::String ((double) from / ppq, 2), juce::String ((double) c.length / ppq, 2),
                                                      juce::String ((double) c.length / (double) juce::jmax<std::int64_t> (1, from), 3) });
}

bool PlaylistComponent::gripWheel (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (wheel.deltaY == 0.0f || flmods::ctrl (e.mods) || e.mods.isShiftDown())
        return false;
    bool edge = false;
    const auto hit = clipAt (e.x, e.y, edge);
    if (! gripActive (hit) || ! gripBand (hit).contains (e.position))
        return false;
    const auto& c = engine.getSong().playlist[(std::size_t) hit];
    const auto grab = xToTick (e.x) - (double) c.start;
    const auto step = (double) gridTicks() * (e.mods.isAltDown() ? stretchgrip::fineFactor : 1.0);
    if (const auto anchor = stretchAnchor (c); anchor >= 0.0) // round 192e
    {
        const auto ratio = stretchgrip::ratioForSteps (anchor, xToTick (e.x), step, wheel.deltaY > 0.0f ? 1.0 : -1.0, c.stretch);
        if (ratio <= 0.0)
            return true;
        gripLength0 = c.length;
        engine.editSong ([hit, anchor, ratio] (Song& s) {
            const auto before = s.playlist;
            pltracks::stretchAudioClipAround (s, before, hit, anchor, ratio, EditorGlobals::get().createVariants);
        });
        ui::postHint ({ gripText (engine.getSong().playlist[(std::size_t) hit]), {}, false, false }, 1500);
        gripLength0 = 0;
        repaint();
        return true;
    }
    const auto length = stretchgrip::lengthForSteps (c.length, grab, step, wheel.deltaY > 0.0f ? 1.0 : -1.0, c.stretch);
    if (length <= 0 || length == c.length)
        return true;
    gripLength0 = c.length;
    engine.editSong ([hit, length] (Song& s) {
        const auto before = s.playlist;
        pltracks::stretchAudioClip (s, before, hit, before[(std::size_t) hit].start, length, EditorGlobals::get().createVariants);
    });
    ui::postHint ({ gripText (engine.getSong().playlist[(std::size_t) hit]), {}, false, false }, 1500);
    gripLength0 = 0;
    repaint();
    return true;
}
