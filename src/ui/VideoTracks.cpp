#include "ui/VideoTracks.h"
#include "engine/SafeText.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <thread>

#include <juce_audio_formats/juce_audio_formats.h>

#include "core/CacheCheck.h"
#include "core/SessionIds.h"
#include "core/Song.h"
#include "engine/AudioEngine.h"
#include "engine/OpusFormat.h"
#include "platform/Paths.h"
#include "ui/Dialogs.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"
#include "ui/Icons.h"
#include "ui/ImageReadback.h"
#include "ui/KeyText.h"
#include "ui/NativeChild.h"
#include "ui/Notices.h"
#include "ui/PlaylistComponent.h"
#include "ui/TextCache.h"
#include "ui/Theme.h"
#include "ui/VideoMedia.h"
#include "ui/VisualEditors.h"
#include "ui/WindowClosers.h"
#include "ui/WindowPlaces.h"

namespace lynx
{
namespace
{
// ---------------------------------------------------------------------------------------------------------------
// Filmstrip thumbnails: up to ~300 small frames per file, decoded once in the background (low priority)
struct ThumbStrip
{
    double interval = 1.0; // seconds between thumbnails
    int w = 0, h = 0;
    std::vector<juce::Image> images;
    std::atomic<int> ready { 0 };
    std::atomic<bool> done { false };
    std::atomic<bool> looked { false }; // (round 193c) the disk has answered
    std::mutex lock;
};

std::mutex stripLock;
std::map<juce::String, std::shared_ptr<ThumbStrip>> strips;

// (round 193c) A film that was missing, unreadable or half copied when its thumbnails were made: they are made again
std::atomic<bool> thumbsDropped { false }; // (the Playlist is drawn again: there are, or will be, others)
void dropThumbs (const juce::String& path, bool again)
{
    std::lock_guard<std::mutex> lock (stripLock);
    const auto it = strips.find (path);
    if (it == strips.end())
        return;
    if (! again)
    {
        std::lock_guard<std::mutex> l (it->second->lock);
        if (! it->second->done || ! it->second->images.empty())
            return;
    }
    strips.erase (it);
    thumbsDropped = true;
}
const bool thumbsListen = (media::setWatchListener (dropThumbs), true);

// Round 193c (Q57): FFmpeg crashed reading a film (at the import, when a project opens, in the video window, while an export
// reads it): a notice says what of the film is lost, once for each film and kind, until it is closed
void sayFfmpegFailure (const juce::String& path, const media::FfmpegFailure& failure)
{
    ui::Notice n;
    n.kind = ui::Notice::Kind::problem;
    n.id = "video.ffmpegCrash." + path;
    n.text = media::ffmpegFailureText (path, failure);
    n.detail = tr ("Another FFmpeg build may read it (Video player menu: Locate ffmpeg...).");
    n.holdMs = -1;
    juce::Logger::writeToLog ("LYNX notice: " + n.text); // (the checks read it in the log; tests/round/ffcrash193c.sh)
    ui::notify (std::move (n));
}
const bool failuresListen = (media::setFfmpegFailureListener (sayFfmpegFailure), true);

media::AsideQueue& thumbQueue()
{
    static media::AsideQueue queue (juce::Thread::Priority::background);
    return queue;
}

void makeThumbs (const juce::String& path, std::shared_ptr<ThumbStrip> strip, int stride = 8)
{
    const auto pr = media::probe (path);
    const auto& info = pr.info;
    if (! info.hasVideo || info.duration <= 0.0 || info.width <= 0 || info.height <= 0)
    {
        strip->done = true;
        return;
    }
    const int h = 54;
    const int w = juce::jlimit (24, 128, juce::roundToInt (h * (double) info.width / info.height)) & ~1;
    const auto interval = std::max (0.5, info.duration / 300.0);
    const auto count = (int) std::ceil (info.duration / interval);
    if (stride == 8)
    {
        std::lock_guard<std::mutex> l (strip->lock);
        strip->w = w;
        strip->h = h;
        strip->interval = interval;
        strip->images.resize ((std::size_t) count);
    }
    auto store = [&] (int i, const std::uint8_t* bgra, int sw, int sh) {
        juce::Image img (juce::Image::ARGB, w, h, false, juce::SoftwareImageType());
        {
            juce::Image::BitmapData data (img, juce::Image::BitmapData::writeOnly);
            media::scaleBgra (bgra, sw, sh, sw * 4, data.getLinePointer (0), w, h, data.lineStride);
        }
        std::lock_guard<std::mutex> l (strip->lock);
        if (i >= 0 && i < (int) strip->images.size())
            strip->images[(std::size_t) i] = img;
        strip->ready = std::max (strip->ready.load(), i + 1);
    };
    if (pr.backend != "ffmpeg")
    {
        if (auto reader = media::openNative (juce::File (path)))
        {
            std::vector<std::uint8_t> bgra;
            const auto frameDur = 1.0 / (info.fps > 1.0 ? info.fps : 30.0);
            // coarse to fine (every 8th thumbnail, then 4th, 2nd, all), each pass a new job: every video on the
            // Playlist gets a whole strip quickly, not one file's strip after another's (round 174d review)
            for (int i = 0; i < count && ! media::asideEnding(); i += stride)
            {
                {
                    std::lock_guard<std::mutex> l (strip->lock);
                    if (strip->images[(std::size_t) i].isValid())
                        continue;
                }
                const auto t = std::min (info.duration - frameDur, i * interval + interval * 0.5);
                reader->seek (t);
                int fw = 0, fh = 0, reads = 0;
                double ft = -1.0;
                bool got = false;
                // (a seek lands on a key frame before t: decode on to t, at most a few seconds' worth)
                while (reads++ < 240 && reader->next (bgra, fw, fh, ft))
                {
                    got = true;
                    if (ft + frameDur > t)
                        break;
                }
                if (got)
                    store (i, bgra.data(), fw, fh);
            }
            if (stride > 1)
                thumbQueue().add ([path, strip, stride] { makeThumbs (path, strip, stride / 2); });
            else
                strip->done = true;
            return;
        }
    }
    // ffmpeg: one process for the whole strip
    const auto ffmpeg = findFfmpeg();
    if (ffmpeg.existsAsFile())
    {
        juce::ChildProcess proc;
        if (proc.start (juce::StringArray { ffmpeg.getFullPathName(), "-nostdin", "-v", "quiet", "-i", path, "-an", "-sn", "-vf",
                                            "fps=1/" + juce::String (interval, 6) + ",scale=" + juce::String (w) + ":" + juce::String (h),
                                            "-pix_fmt", "bgra", "-f", "rawvideo", "-" },
                        juce::ChildProcess::wantStdOut))
        {
            std::vector<std::uint8_t> bytes ((std::size_t) w * (std::size_t) h * 4);
            for (int i = 0; i < count && ! media::asideEnding(); ++i)
            {
                std::size_t got = 0;
                while (got < bytes.size())
                {
                    const auto n = proc.readProcessOutput (bytes.data() + got, (int) (bytes.size() - got));
                    if (n <= 0)
                        break;
                    got += (std::size_t) n;
                }
                if (got < bytes.size())
                    break;
                store (i, bytes.data(), w, h);
            }
            proc.kill();
        }
    }
    strip->done = true;
}

std::shared_ptr<ThumbStrip> thumbsFor (const juce::String& path)
{
    std::lock_guard<std::mutex> lock (stripLock);
    auto& s = strips[path];
    if (s == nullptr)
    {
        s = std::make_shared<ThumbStrip>();
        media::runAside ([path, strip = s] {
            (void) juce::File (path).existsAsFile(); // (a drive that is gone holds up no other file's thumbnails)
            strip->looked = true;
            thumbsDropped = true;
            thumbQueue().add ([path, strip] { makeThumbs (path, strip); });
        });
    }
    return s;
}

juce::Image thumbAt (ThumbStrip& strip, double fileSeconds)
{
    std::lock_guard<std::mutex> l (strip.lock);
    if (strip.images.empty())
        return {};
    const auto n = (int) strip.images.size();
    const auto i = juce::jlimit (0, n - 1, (int) std::floor (fileSeconds / strip.interval));
    // a thumbnail is made as a software image (on the thumbnails' thread) and drawn on every paint of the Playlist: the
    // first time it is drawn it becomes the window's kind of image, so its GPU copy is made once (round 190gv)
    auto shown = [&] (int k) -> juce::Image {
        auto& image = strip.images[(std::size_t) k];
        image = ui::forScreen (image);
        return image;
    };
    // (not decoded yet: the nearest decoded one, earlier first)
    for (int d = 0; d < n; ++d)
    {
        if (i - d >= 0 && strip.images[(std::size_t) (i - d)].isValid())
            return shown (i - d);
        if (i + d < n && strip.images[(std::size_t) (i + d)].isValid())
            return shown (i + d);
    }
    return {};
}

juce::String trackName (const Song& song, int track)
{
    const auto& n = song.videoTracks[(std::size_t) track].name;
    return n.empty() ? tr ("Video {0}", { juce::String (track + 1) }) : lynx::utf8text::toJuce (n);
}

juce::Colour trackColour (const Song& song, int track)
{
    const auto c = song.videoTracks[(std::size_t) track].colour;
    return c != 0 ? juce::Colour (c) : juce::Colour (0xff4f7a8f); // (a steel blue: video, apart from the audio clips)
}

videotracks::Overlay& overlay()
{
    static videotracks::Overlay o;
    return o;
}

videotracks::Transport& transportOf()
{
    static videotracks::Transport t;
    return t;
}

double playheadSeconds (AudioEngine& engine)
{
    return engine.getSong().secondsForTicks ((std::int64_t) std::llround (std::max (0.0, engine.songPlayheadTicks())));
}

// ---------------------------------------------------------------------------------------------------------------
// The video window of one track
class VideoWindow final : public juce::DocumentWindow, private juce::Timer
{
public:
    VideoWindow (AudioEngine& e, int t) : juce::DocumentWindow ("Video", juce::Colours::black, juce::DocumentWindow::allButtons), track (t), engine (e)
    {
        setUsingNativeTitleBar (true);
        setResizable (true, true);
        setContentNonOwned (&content, false);
        surface.owner = this;
        centreWithSize (640, 360 + Strip::height);
        nativechild::forwardUnusedKeys (*this); // (Space and the other keys do what they do in the main window)
        decoder.startThread (juce::Thread::Priority::low);
        setVisible (true);
        // round 190xt (audit C-videoTracks "always 640x360 centred"): back where it was, at its size, kept with the
        // project as the other windows' places (ui/WindowPlaces.h)
        windowplaces::tag (*this, "video:" + juce::String (track));
        startTimerHz (60);
        timerCallback();
    }

    ~VideoWindow() override { setContentNonOwned (nullptr, false); }

    void closeButtonPressed() override
    {
        juce::MessageManager::callAsync ([t = track] { closeWindow (t); });
    }

    int track;
    static std::map<int, std::unique_ptr<VideoWindow>>& all()
    {
        static std::map<int, std::unique_ptr<VideoWindow>> windows;
        return windows;
    }
    static void closeWindow (int t) { all().erase (t); }
    static inline const bool closesWithLynx = ui::registerWindowCloser ([] { all().clear(); });

private:
    struct Surface final : public juce::Component
    {
        VideoWindow* owner = nullptr;
        juce::Image image;
        double seconds = 0.0;
        juce::String message, timecode, title;
        bool keepAspect = true;

        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colours::black);
            if (image.isValid())
            {
                if (keepAspect)
                    g.drawImageWithin (image, 0, 0, getWidth(), getHeight(), juce::RectanglePlacement::centred, false);
                else
                    g.drawImage (image, getLocalBounds().toFloat());
            }
            else
            {
                g.setColour (theme::colour::textSecondary);
                g.setFont (theme::font (theme::type::body));
                g.drawFittedText (message, getLocalBounds().reduced (16), juce::Justification::centred, 12);
            }
            if (overlay())
            {
                auto picture = getLocalBounds();
                if (image.isValid() && keepAspect)
                    picture = juce::RectanglePlacement (juce::RectanglePlacement::centred)
                                  .appliedTo (image.getBounds().toDouble(), getLocalBounds().toDouble()).toNearestInt();
                overlay() (g, picture, seconds);
            }
            if (timecode.isNotEmpty())
            {
                // the burn-in: white on a black box, bottom centre (as a video editor's window burn)
                const auto fh = juce::jlimit (14.0f, 48.0f, (float) getHeight() * 0.06f);
                g.setFont (theme::monoFont (fh).boldened()); // (round 190zp-a: the theme's monospaced face, as the tracker's)
                const auto w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), timecode)) + 16;
                const auto box = juce::Rectangle<int> ((getWidth() - w) / 2, getHeight() - (int) (fh * 1.9f), w, (int) (fh * 1.4f));
                g.setColour (juce::Colours::black.withAlpha (0.75f));
                g.fillRect (box);
                g.setColour (juce::Colours::white);
                g.drawText (timecode, box, juce::Justification::centred, false);
            }
        }

        void resized() override
        {
            if (owner != nullptr)
                owner->sizeDecoder();
        }

        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            if (owner != nullptr)
                owner->setFullScreen (! owner->isFullScreen());
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (owner != nullptr && e.mods.isPopupMenu())
                owner->showMenu();
        }
    };

    // Round 193c (discussion #404): under the picture: a frame back, play / stop, a frame on, the timecode and the frame's
    // number. Not in full screen
    struct Strip final : public juce::Component, public juce::SettableTooltipClient
    {
        static constexpr int height = 36;
        IconButton back { "frameBack", Icon::frameBack }, play { "playStop", Icon::play }, forward { "frameForward", Icon::frameForward };
        juce::String timecode, frame;
        bool playing = false;

        explicit Strip (VideoWindow& w)
        {
            back.setComponentID ("video.frameBack");
            play.setComponentID ("video.playStop");
            forward.setComponentID ("video.frameForward");
            for (auto* b : { &back, &play, &forward })
            {
                b->setWantsKeyboardFocus (false); // (Space stays Play / stop after a click on one)
                b->setMouseClickGrabsKeyboardFocus (false);
                addAndMakeVisible (b);
            }
            for (auto* b : { &back, &forward }) // (held: frame after frame)
                b->setRepeatSpeed (350, 60);
            back.onClick = [&w] { w.stepFrame (-1); };
            forward.onClick = [&w] { w.stepFrame (1); };
            play.onClick = [&w] { w.playStop(); };
            const auto name = [] (juce::Button& b, const juce::String& text, const juce::String& key) {
                b.setTitle (text);
                b.setTooltip (key.isEmpty() ? text : text + " (" + key + ")");
            };
            name (back, tr ("Previous frame"), ui::keytext::chordText ("Left"));
            name (forward, tr ("Next frame"), ui::keytext::chordText ("Right"));
            name (play, tr ("Play / stop"), ui::keytext::action ("transport.playStop"));
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (8, 4);
            for (auto* b : { &back, &play, &forward })
            {
                b->setBounds (r.removeFromLeft (32));
                r.removeFromLeft (4);
            }
            r.removeFromLeft (8);
            text = r;
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (theme::colour::bg2);
            auto r = text;
            g.setFont (theme::monoFont (theme::type::body));
            g.setColour (theme::colour::textPrimary);
            const auto wide = (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), timecode)) + 2;
            g.drawText (timecode, r.removeFromLeft (wide), juce::Justification::centredLeft, false);
            r.removeFromLeft (16);
            g.setFont (theme::font (theme::type::body));
            g.setColour (theme::colour::textSecondary);
            g.drawText (frame, r, juce::Justification::centredLeft, true);
        }

        void show (const Song& song, double seconds, bool isPlaying)
        {
            if (isPlaying != playing)
            {
                playing = isPlaying;
                play.setIcon (playing ? Icon::stop : Icon::play);
            }
            const auto& v = song.video;
            const auto number = videotrack::frameNumber (v, seconds);
            if (number == shownNumber && v == shownSettings)
                return;
            timecode = vtime::format (videotrack::timecodeOf (v, seconds), v.rate);
            frame = tr ("Frame {0}", { juce::String (number) }) + "  \xc2\xb7  " + lynx::utf8text::toJuce (vtime::rateName (v.rate));
            if (! (v == shownSettings) || shownNumber < 0)
                setTooltip (tr ("Frames since {0}, where the song starts, at the project's rate ({1}; the video file can have another)",
                                { juce::String (vtime::format (v.startTimecode, v.rate)), lynx::utf8text::toJuce (vtime::rateName (v.rate)) })
                            + (v.rate.drop ? "\n" + tr ("Drop frame leaves out numbers in the timecode, not pictures: every frame is counted here") : juce::String()));
            shownNumber = number;
            shownSettings = v;
            repaint (text);
        }

    private:
        juce::Rectangle<int> text;
        std::int64_t shownNumber = -1;
        VideoSettings shownSettings;
    };

    // The picture over the strip. It has the keyboard: Left and Right step a frame here, what it leaves goes to the main window
    struct Content final : public juce::Component
    {
        explicit Content (VideoWindow& w) : owner (w)
        {
            setWantsKeyboardFocus (true);
            addAndMakeVisible (w.surface);
            addAndMakeVisible (w.strip);
        }

        void resized() override
        {
            auto r = getLocalBounds();
            owner.strip.setVisible (! owner.isFullScreen());
            if (owner.strip.isVisible())
                owner.strip.setBounds (r.removeFromBottom (Strip::height));
            owner.surface.setBounds (r);
        }

        bool keyPressed (const juce::KeyPress& key) override
        {
            if (key.getModifiers().isAnyModifierKeyDown())
                return false;
            const auto by = key.isKeyCode (juce::KeyPress::leftKey) ? -1 : key.isKeyCode (juce::KeyPress::rightKey) ? 1 : 0;
            if (by != 0)
                owner.stepFrame (by);
            return by != 0;
        }

        VideoWindow& owner;
    };

    void playStop()
    {
        if (const auto& t = transportOf(); t.playStop)
            t.playStop();
        else if (engine.getTransport().playing.load())
            engine.stop();
        else
            engine.play();
    }

    void stepFrame (int by)
    {
        auto& transport = engine.getTransport();
        if (engine.isRecording() && transport.playing.load())
            return; // (a step would end the take)
        if (transport.playing.load()) // (it stays on the frame then)
        {
            if (const auto& t = transportOf(); t.playPause)
                t.playPause();
            else
                engine.stop();
        }
        // (a step a moment ago: the audio thread hasn't moved there yet)
        const auto pending = transport.seekRequest.load();
        const auto from = pending >= 0.0 ? pending : std::max (0.0, engine.songPlayheadTicks());
        engine.seek ((double) videotrack::stepFrames (engine.getSong(), (std::int64_t) std::llround (from), by));
    }

    void sizeDecoder()
    {
        const auto scale = (double) juce::jmax (1.0f, juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                                                          ? (float) juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->scale
                                                          : 1.0f);
        auto w = surface.getWidth(), h = surface.getHeight();
        if (info.width > 0 && info.height > 0)
        {
            const auto fit = std::min ((double) w / info.width, (double) h / info.height);
            w = juce::roundToInt (info.width * fit);
            h = juce::roundToInt (info.height * fit);
        }
        decoder.setSize (juce::roundToInt (w * scale), juce::roundToInt (h * scale));
    }

    void showMenu()
    {
        juce::PopupMenu m;
        const auto& song = engine.getSong();
        m.addItem (tr ("Burn-in timecode"), true, song.video.burnIn, [this] {
            engine.editSong (undonames::Action::videoSettings, [] (Song& s) { s.video.burnIn = ! s.video.burnIn; });
        });
        m.addItem (tr ("Keep aspect ratio"), true, surface.keepAspect, [this] {
            surface.keepAspect = ! surface.keepAspect;
            surface.repaint();
        });
        m.addItem (tr ("Always on top"), true, isAlwaysOnTop(), [this] { setAlwaysOnTop (! isAlwaysOnTop()); });
        m.addItem (tr ("Full screen"), true, isFullScreen(), [this] { setFullScreen (! isFullScreen()); });
        m.addSeparator();
        for (const auto pct : { 50, 100, 200 })
            m.addItem (tr ("Video size {0}%", { juce::String (pct) }), info.width > 0, false, [this, pct] {
                setFullScreen (false);
                const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
                const auto scale = d != nullptr ? d->scale : 1.0;
                const auto border = getBorderThickness();
                setSize (juce::roundToInt (info.width * pct / 100.0 / scale) + border.getLeftAndRight(),
                         juce::roundToInt (info.height * pct / 100.0 / scale) + border.getTopAndBottom() + getTitleBarHeight() + Strip::height);
            });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&surface).withMousePosition());
    }

    void timerCallback() override
    {
        const auto& song = engine.getSong();
        if (track < 0 || track >= (int) song.videoTracks.size())
        {
            juce::MessageManager::callAsync ([t = track] { closeWindow (t); });
            stopTimer();
            return;
        }
        const auto seconds = playheadSeconds (engine);
        if (strip.isVisible() == isFullScreen()) // (some systems size the window before they say it is full screen)
            content.resized();
        if (strip.isVisible())
            strip.show (song, seconds, engine.getTransport().playing.load());
        if (overlay() && std::abs (seconds - surface.seconds) > 1e-6)
            surface.repaint(); // (the cue signals move with the play position)
        surface.seconds = seconds;
        const auto& vt = song.videoTracks[(std::size_t) track];
        const auto title = trackName (song, track);
        const auto show = videotrack::showing (vt, seconds);
        juce::String path;
        if (show)
            path = lynx::utf8text::toJuce (vt.clips[(std::size_t) show->clip].path);
        // (round 193c: no disk access here, at 60 times a second; watch() looks on a thread, once a second)
        media::Watched seen;
        const auto known = path.isEmpty() || media::watch (path, seen);
        if (known && (path != shownPath || seen.version != shownVersion))
        {
            shownPath = path;
            shownVersion = seen.version;
            info = seen.probe.info;
            decoder.setSource (info.hasVideo ? seen.file : juce::String(), info, seen.version);
            sizeDecoder();
            frames = -1;
        }
        const auto name = title + (show ? juce::String (" - ") + juce::File (seen.file).getFileName() : juce::String());
        if (known && name != getName())
            setName (name);
        if (show && info.hasVideo)
        {
            decoder.request (show->fileSeconds, engine.getTransport().playing.load());
            double ft = 0.0;
            auto img = decoder.frame (ft);
            if (img.getPixelData() != surface.image.getPixelData() || frames != decoder.frameCount())
            {
                frames = decoder.frameCount();
                surface.image = img;
                surface.repaint();
            }
            surface.message = {};
        }
        else
        {
            juce::String msg;
            if (! show)
                msg = vt.muted ? tr ("This video track is muted") : tr ("No video at this position");
            else if (! known)
                msg = surface.message; // (it is being looked at)
            else if (seen.missing)
                msg = tr ("The video was not found:") + "\n" + (seen.file.isNotEmpty() ? seen.file : path);
            else
                msg = media::cannotReadMessage (seen.file);
            if (surface.image.isValid() || msg != surface.message)
            {
                surface.image = {};
                surface.message = msg;
                surface.repaint();
            }
        }
        const auto tc = song.video.burnIn ? juce::String (vtime::format (videotrack::timecodeOf (song.video, seconds), song.video.rate)) : juce::String();
        if (tc != surface.timecode)
        {
            surface.timecode = tc;
            surface.repaint();
        }
    }

    AudioEngine& engine;
    Surface surface;
    Strip strip { *this };
    Content content { *this };
    media::DecoderPtr ownDecoder { new media::FrameDecoder };
    media::FrameDecoder& decoder { *ownDecoder };
    juce::String shownPath;
    int shownVersion = 0;
    video::Info info;
    int frames = -1;
};

const juce::StringArray videoExtensions { "mp4", "m4v", "mov", "mkv", "webm", "avi", "wmv", "mxf", "mpg", "mpeg", "m2v", "ts", "m2ts", "mts", "3gp", "flv", "dv", "ogv" };

// round 190zc-W (C-videoTracks 763da0, UX-videoTracks-D03): without ffmpeg the box names it as the cause and offers
// "Locate ffmpeg..." (as the Video player does); `again` runs once a program was chosen. With ffmpeg: OK only.
std::function<int()> ffmpegBoxAnswerForCheck; // (checks: set = no box is shown; nullptr = ask)
juce::String lastFfmpegBoxForCheck;
void problemBox (const juce::String& title, const juce::String& message, std::function<void()> again)
{
    lastFfmpegBoxForCheck = (findFfmpeg().existsAsFile() ? "" : "[Locate ffmpeg] ") + message;
    if (findFfmpeg().existsAsFile())
    {
        if (ffmpegBoxAnswerForCheck == nullptr)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, title, message);
        return;
    }
    auto done = [again] (int answer) {
        if (answer != 1)
            return;
        static std::shared_ptr<juce::FileChooser> chooser;
        chooser = lynx::ui::makeFileChooser (tr ("Locate ffmpeg"), juce::File(),
#if JUCE_WINDOWS
                                             "ffmpeg.exe");
#else
                                             "*");
#endif
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [again] (const juce::FileChooser& fc) {
            if (! fc.getResult().existsAsFile())
                return;
            setFfmpegLocation (fc.getResult());
            media::clearCaches();
            if (again)
                again();
        });
    };
    if (ffmpegBoxAnswerForCheck != nullptr) // (the check: no box, no file chooser)
        return;
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withIconType (juce::MessageBoxIconType::WarningIcon)
                                      .withTitle (title)
                                      .withMessage (message)
                                      .withButton (tr ("Locate ffmpeg..."))
                                      .withButton (tr ("OK")),
                                  done);
}
} // namespace

juce::String videoProblemBoxForCheck (std::function<int()> answer)
{
    ffmpegBoxAnswerForCheck = std::move (answer);
    return std::exchange (lastFfmpegBoxForCheck, juce::String());
}

// ---------------------------------------------------------------------------------------------------------------
namespace videotracks
{
bool isVideoFile (const juce::File& file)
{
    // (round 190xc: a .webm / .mkv with no video track is a sample, engine/OpusFormat)
    return videoExtensions.contains (file.getFileExtension().trimCharactersAtStart (".").toLowerCase()) && ! isAudioOnlyMatroska (file);
}

namespace
{
// A decoded copy of `source` as a WAV in the cache folder `folderName` (made by `extract` the first time; blocking, any
// thread); a file that does not exist when it could not be made. Round 190tg: the WAV must stay a WAV, so its hash is in a
// file beside it (core/CacheCheck.h sidecarText), checked once a session; a WAV that fails it (or one from before 190tg,
// without the file) is made again, and logged. (Round 190ud: shared by the video sound tracks and the M4A / AAC samples.)
juce::File cachedWav (const juce::File& source, const char* folderName, const juce::String& nameSuffix,
                      const std::function<bool (const juce::File& source, const juce::File& wav)>& extract)
{
    static std::mutex lock; // (two loads of the same file must not write one WAV together)
    const std::scoped_lock hold (lock);
    auto folder = platform::cacheFolder (folderName);
    folder.createDirectory();
    const auto key = juce::String::toHexString (source.getFullPathName().hashCode64()) + "-"
                     + juce::String::toHexString (source.getLastModificationTime().toMilliseconds()) + "-" + juce::String::toHexString (source.getSize());
    const auto wav = folder.getChildFile (source.getFileNameWithoutExtension() + nameSuffix + juce::String::toHexString (key.hashCode64()) + ".wav");
    const auto check = wav.getSiblingFile (wav.getFileName() + ".check");
    static std::set<juce::String> checked; // (under `lock`)
    if (wav.existsAsFile() && wav.getSize() > 44)
    {
        if (checked.count (wav.getFullPathName()) > 0)
            return wav;
        juce::MemoryBlock data;
        const auto verdict = wav.loadFileAsData (data) ? cachecheck::sidecarMatches (check.loadFileAsString().toStdString(), data.getData(), data.getSize())
                                                       : cachecheck::Verdict::unreadable;
        if (verdict == cachecheck::Verdict::ok)
        {
            checked.insert (wav.getFullPathName());
            return wav;
        }
        wav.deleteFile();
        check.deleteFile();
        cachecheck::reportRebuilt (wav.getFullPathName().toStdString(), verdict);
    }
    const auto temp = wav.getSiblingFile (wav.getFileNameWithoutExtension() + ".part.wav");
    juce::MemoryBlock data;
    if (extract (source, temp) && temp.loadFileAsData (data))
    {
        const auto side = cachecheck::sidecarText (data.getData(), data.getSize());
        if (check.replaceWithData (side.data(), side.size()) && temp.moveFileTo (wav))
        {
            checked.insert (wav.getFullPathName());
            return wav;
        }
    }
    temp.deleteFile();
    check.deleteFile();
    return {};
}
} // namespace

juce::File soundTrackWav (const juce::File& video)
{
    return cachedWav (video, "video-audio", " (sound) ", [] (const juce::File& v, const juce::File& wav) { return media::extractAudioToWav (v, wav); });
}

juce::File soundFileWav (const juce::File& file)
{
    if (! file.existsAsFile())
        return {};
    bool noDecoder = false;
    const auto wav = cachedWav (file, "decoded-audio", " ", [&noDecoder] (const juce::File& f, const juce::File& out) {
        return media::extractSoundFileToWav (f, out, noDecoder);
    });
    if (! wav.existsAsFile())
        soundFileProblem (file, noDecoder);
    return wav;
}

void soundFileProblem (const juce::File& file, bool noDecoder)
{
    // once per file and session (a project with many such files, or a load repeated by every edit, tells it once)
    {
        static std::mutex lock;
        static std::set<juce::String> told;
        const std::scoped_lock hold (lock);
        if (! told.insert (file.getFullPathName() + (noDecoder ? "|n" : "|r")).second)
            return;
    }
    juce::MessageManager::callAsync ([file, noDecoder] {
        ui::Notice n;
        n.kind = ui::Notice::Kind::problem;
        n.id = "sample.decoder." + file.getFullPathName();
        if (noDecoder)
        {
            n.text = tr ("{0} needs ffmpeg to play here", { file.getFileName() });
            n.detail = tr ("Install ffmpeg (free), then load the file again.");
            n.actionText = tr ("How to install");
            n.action = [file] {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, file.getFileName(), media::soundFileMessage (file, true));
            };
        }
        else
            n.text = media::soundFileMessage (file, false);
        ui::notify (n);
    });
}

bool importVideo (AudioEngine& engine, const juce::File& file, double songSeconds, int track)
{
    if (! file.existsAsFile())
        return false;
    const auto pr = media::probe (file.getFullPathName());
    if (! pr.info.hasVideo)
    {
        // (round 190zc-W, 763da0: with "Locate ffmpeg..." when ffmpeg is what is missing; the import runs again after it)
        problemBox (tr ("Import video file"), file.getFileName() + "\n\n" + media::cannotReadMessage (file.getFullPathName()),
                    [&engine, file, songSeconds, track] { importVideo (engine, file, songSeconds, track); });
        return false;
    }
    const auto path = file.getFullPathName().toStdString();
    const auto duration = pr.info.duration > 0.0 ? pr.info.duration : 10.0;
    const auto fps = pr.info.fps;
    const auto start = std::max (0.0, songSeconds);
    engine.editSong (undonames::Action::videoClipAdd, [=] (Song& s) {
        auto t = track;
        if (t < 0 || t >= (int) s.videoTracks.size())
        {
            // the first track with nothing in the clip's span, else a new one
            t = -1;
            for (int i = 0; i < (int) s.videoTracks.size() && t < 0; ++i)
                if (std::none_of (s.videoTracks[(std::size_t) i].clips.begin(), s.videoTracks[(std::size_t) i].clips.end(),
                                  [&] (const VideoClip& c) { return c.start < start + duration && c.end() > start; }))
                    t = i;
            if (t < 0)
            {
                s.videoTracks.push_back ({});
                t = (int) s.videoTracks.size() - 1;
            }
        }
        if (s.video.rateFromVideo)
            if (const auto r = vtime::nearestRate (fps))
            {
                s.video.rate = *r;
                s.video.rateFromVideo = false; // (the first video decides; then it is the user's)
            }
        videotrack::addClip (s.videoTracks[(std::size_t) t], path, videotrack::snapToFrame (s.video, start), duration, uids::next (s));
        s.mode = PlayMode::song;
    });
    return true;
}

void chooseAndImport (AudioEngine& engine, juce::Component*)
{
    static std::unique_ptr<juce::FileChooser> chooser;
    juce::StringArray patterns;
    for (const auto& e : videoExtensions)
        patterns.add ("*." + e);
    chooser = ui::makeFileChooser (tr ("Import video file"), juce::File(), patterns.joinIntoString (";"));
    ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [&engine] (const juce::FileChooser& fc) {
        if (fc.getResult().existsAsFile())
            importVideo (engine, fc.getResult(), engine.getSong().mode == PlayMode::song ? playheadSeconds (engine) : 0.0);
    });
}

void showWindow (AudioEngine& engine, int track)
{
    auto& windows = VideoWindow::all();
    if (auto it = windows.find (track); it != windows.end())
    {
        it->second->toFront (true);
        return;
    }
    if (track < 0 || track >= (int) engine.getSong().videoTracks.size())
        return;
    windows[track] = std::make_unique<VideoWindow> (engine, track);
}

bool isWindowOpen() { return ! VideoWindow::all().empty(); }

void toggleWindow (AudioEngine& engine)
{
    if (isWindowOpen())
    {
        VideoWindow::all().clear();
        return;
    }
    const auto& tracks = engine.getSong().videoTracks;
    for (int t = 0; t < (int) tracks.size(); ++t)
        if (! tracks[(std::size_t) t].clips.empty())
        {
            showWindow (engine, t);
            return;
        }
}

void setTransport (Transport t) { transportOf() = std::move (t); }

void setOverlay (Overlay o)
{
    overlay() = std::move (o);
    for (auto& [t, w] : VideoWindow::all())
        w->repaint();
}

void syncWindows (AudioEngine& engine)
{
    auto& windows = VideoWindow::all();
    for (auto it = windows.begin(); it != windows.end();)
        if (it->first >= (int) engine.getSong().videoTracks.size())
            it = windows.erase (it);
        else
            ++it;
}
} // namespace videotracks

// ---------------------------------------------------------------------------------------------------------------
VideoLanesView::VideoLanesView (AudioEngine& e, PlaylistComponent& p) : engine (e), playlist (p)
{
    setOpaque (true);
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    refresh();
    // (round 190rn: the timer runs only while the lanes are shown — the Playlist hides the view when the song has no
    // video track, where its 30 wake-ups a second did nothing)
}

VideoLanesView::~VideoLanesView() = default;

void VideoLanesView::visibilityChanged()
{
    if (isVisible())
    {
        startTimerHz (30);
        timerCallback();
    }
    else
        stopTimer();
}

int VideoLanesView::contentHeight (const Song& song)
{
    if (song.videoTracks.empty())
        return 0;
    int h = dividerHeight + (song.video.showTimecodeRuler ? timecodeHeight : 0);
    for (const auto& t : song.videoTracks)
        h += t.height > 0 ? t.height : defaultLaneHeight;
    return h;
}

void VideoLanesView::refresh()
{
    const auto& song = engine.getSong();
    map = videotrack::TempoMap (song, std::max (videotrack::videoEnd (song.videoTracks), song.secondsForTicks (song.songLength())) + 600.0);
    videotracks::syncWindows (engine);
    repaint();
}

int VideoLanesView::laneHeight (int track) const
{
    const auto& tracks = engine.getSong().videoTracks;
    if (track < 0 || track >= (int) tracks.size())
        return defaultLaneHeight;
    return tracks[(std::size_t) track].height > 0 ? tracks[(std::size_t) track].height : defaultLaneHeight;
}

int VideoLanesView::laneTop (int track) const
{
    int y = engine.getSong().video.showTimecodeRuler ? timecodeHeight : 0;
    for (int i = 0; i < track; ++i)
        y += laneHeight (i);
    return y;
}

double VideoLanesView::secondsAt (int x) const { return map.seconds (std::max (0.0, playlist.xToTick (x))); }

int VideoLanesView::xOf (double songSeconds) const { return (int) std::floor (playlist.tickToX (map.ticks (songSeconds))); }

VideoLanesView::Hit VideoLanesView::hitAt (juce::Point<int> p) const
{
    Hit h;
    const auto& song = engine.getSong();
    if (p.y >= getHeight() - dividerHeight)
    {
        h.part = Hit::divider;
        return h;
    }
    if (song.video.showTimecodeRuler && p.y < timecodeHeight)
    {
        h.part = p.x >= playlist.headerWidth ? Hit::timecode : Hit::none;
        return h;
    }
    for (int t = 0; t < (int) song.videoTracks.size(); ++t)
        if (p.y >= laneTop (t) && p.y < laneTop (t) + laneHeight (t))
        {
            h.track = t;
            if (p.x < playlist.headerWidth)
            {
                h.part = p.x < 18 ? Hit::mute : Hit::header;
                return h;
            }
            const auto& clips = song.videoTracks[(std::size_t) t].clips;
            for (int c = (int) clips.size() - 1; c >= 0; --c)
            {
                const auto x0 = xOf (clips[(std::size_t) c].start), x1 = xOf (clips[(std::size_t) c].end());
                if (p.x >= x0 - 1 && p.x <= x1 + 1)
                {
                    h.clip = c;
                    const auto edge = std::min (6, std::max (2, (x1 - x0) / 4));
                    h.part = p.x <= x0 + edge ? Hit::head : p.x >= x1 - edge ? Hit::tail : Hit::body;
                    return h;
                }
            }
            h.part = Hit::none;
            return h;
        }
    return h;
}

void VideoLanesView::paint (juce::Graphics& g)
{
    using namespace theme;
    const auto& song = engine.getSong();
    const auto gridX = playlist.headerWidth;
    const auto gridW = getWidth() - gridX - PlaylistComponent::scrollBarSize;
    const auto lanesBottom = getHeight() - dividerHeight;
    g.fillAll (colour::bg1);
    const auto rate = song.video.rate;

    // --- the timecode row ------------------------------------------------------------------------------------------
    if (song.video.showTimecodeRuler)
    {
        const auto row = juce::Rectangle<int> (gridX, 0, gridW, timecodeHeight);
        g.setColour (colour::bg2);
        g.fillRect (0, 0, getWidth(), timecodeHeight);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption));
        textcache::drawText (g, "TC " + juce::String (vtime::rateName (rate)), 4, 0, gridX - 6, timecodeHeight, juce::Justification::centredLeft, true);
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (row);
        const auto from = secondsAt (gridX), to = secondsAt (gridX + gridW);
        const auto pxPerSecond = std::max (1e-6, (double) gridW / std::max (1e-6, to - from));
        // label spacing: frames, then seconds, then minutes, at least ~90 px apart
        const double frame = 1.0 / rate.fps();
        double step = 3600.0;
        for (const auto s : { frame, 2 * frame, 5 * frame, 10 * frame, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0, 600.0, 900.0, 1800.0, 3600.0 })
            if (s * pxPerSecond >= 90.0)
            {
                step = s;
                break;
            }
        const auto tcFrom = videotrack::timecodeOf (song.video, std::max (0.0, from));
        for (auto tc = std::floor (tcFrom / step) * step; videotrack::songOf (song.video, tc) <= to; tc += step)
        {
            const auto x = xOf (videotrack::songOf (song.video, tc));
            g.setColour (colour::borderStrong);
            g.fillRect (x, timecodeHeight - 5, 1, 5);
            g.setColour (colour::textSecondary);
            textcache::drawText (g, vtime::format (tc, rate), x + 3, 0, 110, timecodeHeight, juce::Justification::centredLeft, false);
        }
        g.setColour (colour::border);
        g.fillRect (0, timecodeHeight - 1, getWidth(), 1);
    }

    // --- the lanes -------------------------------------------------------------------------------------------------
    for (int t = 0; t < (int) song.videoTracks.size(); ++t)
    {
        const auto& vt = song.videoTracks[(std::size_t) t];
        const auto top = laneTop (t), lh = laneHeight (t);
        if (top >= lanesBottom)
            break;
        const auto lane = juce::Rectangle<int> (gridX, top, gridW, std::min (lh, lanesBottom - top));
        g.setColour (t % 2 == 0 ? colour::bg0 : colour::bg0.brighter (0.03f));
        g.fillRect (lane);
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (lane);
            const auto base = trackColour (song, t);
            for (int c = 0; c < (int) vt.clips.size(); ++c)
            {
                const auto& clip = vt.clips[(std::size_t) c];
                const auto x0 = xOf (clip.start), x1 = std::max (x0 + 2, xOf (clip.end()));
                if (x1 < lane.getX() || x0 > lane.getRight())
                    continue;
                const auto box = juce::Rectangle<int> (x0, top + 1, x1 - x0, lh - 3);
                const auto colour = vt.muted ? colour::noteMuted : base;
                const auto hovered = hover.track == t && hover.clip == c;
                // FL's clip: a title bar in the clip's colour and a darker body
                const auto titleH = std::min (14, box.getHeight() / 3);
                g.setColour (colour.darker (0.75f));
                g.fillRect (box);
                const auto body = box.withTrimmedTop (titleH).reduced (1, 1);
                if (auto strip = thumbsFor (lynx::utf8text::toJuce (clip.path)); strip->h > 0 && body.getHeight() > 6)
                {
                    juce::Graphics::ScopedSaveState s2 (g);
                    g.reduceClipRegion (body);
                    const auto tw = std::max (8, juce::roundToInt ((double) strip->w * body.getHeight() / strip->h));
                    // slots aligned to the clip's start; only the visible ones
                    const auto first = std::max (0, (lane.getX() - body.getX()) / tw);
                    for (int x = body.getX() + first * tw; x < std::min (body.getRight(), lane.getRight()); x += tw)
                    {
                        const auto songT = secondsAt (x + tw / 2);
                        const auto fileT = clip.offset + (songT - clip.start);
                        if (auto img = thumbAt (*strip, fileT); img.isValid())
                        {
                            g.setOpacity (vt.muted ? 0.35f : 1.0f);
                            g.drawImage (img, juce::Rectangle<float> ((float) x, (float) body.getY(), (float) tw, (float) body.getHeight()),
                                         juce::RectanglePlacement::stretchToFit);
                        }
                    }
                    g.setOpacity (1.0f);
                }
                g.setColour (colour.withAlpha (hovered ? 1.0f : 0.92f));
                g.fillRect (box.withHeight (titleH));
                g.setColour (colour::textPrimary);
                g.setFont (font (type::caption));
                // the menu icon (FL's clip menu) and the file name
                g.fillRect (box.getX() + 3, box.getY() + titleH / 2 - 3, 6, 1);
                g.fillRect (box.getX() + 3, box.getY() + titleH / 2, 6, 1);
                g.fillRect (box.getX() + 3, box.getY() + titleH / 2 + 3, 6, 1);
                textcache::drawText (g, juce::File (lynx::utf8text::toJuce (clip.path)).getFileName(), box.getX() + 12, box.getY(),
                                     box.getWidth() - 14, titleH, juce::Justification::centredLeft, true);
                g.setColour (hovered ? colour::textPrimary.withAlpha (0.8f) : colour.brighter (0.2f).withAlpha (0.8f));
                g.drawRect (box, 1);
                if (hovered && (hover.part == Hit::head || hover.part == Hit::tail))
                {
                    g.setColour (colour::accent);
                    g.fillRect (hover.part == Hit::head ? box.getX() : box.getRight() - 2, box.getY(), 2, box.getHeight());
                }
            }
        }
        g.setColour (colour::border);
        g.fillRect (gridX, top + lh - 1, gridW, 1);

        // the header (FL's track header: a plate with the name; the LED mutes)
        const auto plate = juce::Rectangle<float> (2.0f, (float) top + 1.0f, (float) playlist.headerWidth - 4.0f, (float) lh - 2.0f);
        g.setColour (colour::bg2);
        g.fillRect (0, top, playlist.headerWidth, lh);
        g.setColour (hover.track == t && hover.part == Hit::header ? colour::bg4 : colour::bg3);
        g.fillRoundedRectangle (plate, radius::sm);
        g.setColour (trackColour (song, t));
        g.fillRoundedRectangle (plate.withX (plate.getRight() - 4.0f).withWidth (3.0f).reduced (0.0f, 3.0f), 1.5f);
        g.setColour (vt.muted ? colour::ledOff : colour::ledOn);
        g.fillEllipse (6.0f, (float) top + 7.0f, 7.0f, 7.0f);
        g.setColour (vt.muted ? colour::textSecondary : colour::textPrimary);
        g.setFont (font (type::caption));
        textcache::drawFittedText (g, trackName (song, t), 18, top + 2, playlist.headerWidth - 26, 16, juce::Justification::centredLeft, 1, 1.0f);
        // the frame shown at the playhead, small, under the name (when there is room)
        if (lh >= 44)
        {
            g.setColour (colour::textSecondary);
            g.setFont (font (type::caption).withHeight (10.0f));
            juce::String status = vt.clips.empty() ? tr ("empty") : tr ("{0} clips", { juce::String ((int) vt.clips.size()) });
            textcache::drawText (g, status, 8, top + 20, playlist.headerWidth - 16, 14, juce::Justification::centredLeft, true);
        }
    }
    g.setColour (colour::border);
    g.fillRect (playlist.headerWidth - 1, 0, 1, lanesBottom);

    // --- the playhead ----------------------------------------------------------------------------------------------
    if (playlist.playheadTick >= 0.0)
    {
        g.setColour (colour::playhead);
        const auto x = (float) playlist.tickToX (playlist.playheadTick);
        if (x >= (float) gridX)
            g.fillRect (juce::Rectangle<float> (x - 0.5f, 0.0f, 1.5f, (float) lanesBottom));
    }

    // --- the divider -----------------------------------------------------------------------------------------------
    const auto strip = juce::Rectangle<int> (0, lanesBottom, getWidth(), dividerHeight);
    g.setColour (hover.part == Hit::divider || drag == Drag::divider ? colour::bg5 : colour::bg3);
    g.fillRect (strip);
    g.setColour (colour::borderStrong);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
}

bool VideoLanesView::waitForThumbnails (int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounterHiRes() + timeoutMs;
    for (;;)
    {
        bool pending = false;
        {
            std::lock_guard<std::mutex> lock (stripLock);
            for (const auto& [path, s] : strips)
                pending = pending || ! s->done;
        }
        if (! pending)
            return true;
        if (juce::Time::getMillisecondCounterHiRes() > end)
            return false;
        juce::Thread::sleep (20);
    }
}

void VideoLanesView::timerCallback()
{
    // the playhead (moves with the Playlist's) and thumbnails arriving
    const auto x = playlist.playheadTick >= 0.0 ? (int) playlist.tickToX (playlist.playheadTick) : -1;
    if (x != lastPlayheadX)
    {
        repaint (juce::Rectangle<int> (std::min (x, lastPlayheadX) - 2, 0, std::abs (x - lastPlayheadX) + 5, getHeight()));
        lastPlayheadX = x;
    }
    bool pending = false;
    {
        std::lock_guard<std::mutex> lock (stripLock);
        for (const auto& [path, s] : strips)
            if (! s->done && s->looked) // (not again and again while a drive does not answer)
                pending = true;
    }
    if (thumbsDropped.exchange (false) || pending || std::exchange (thumbsWerePending, pending))
        repaint();
}

void VideoLanesView::mouseMove (const juce::MouseEvent& e)
{
    const auto h = hitAt (e.getPosition());
    if (h.track != hover.track || h.clip != hover.clip || h.part != hover.part)
    {
        hover = h;
        repaint();
    }
    switch (h.part)
    {
        case Hit::head:
        case Hit::tail: setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); break;
        case Hit::divider: setMouseCursor (juce::MouseCursor::UpDownResizeCursor); break;
        case Hit::body: setMouseCursor (juce::MouseCursor::DraggingHandCursor); break;
        default: setMouseCursor (juce::MouseCursor::NormalCursor); break;
    }
}

void VideoLanesView::mouseExit (const juce::MouseEvent&)
{
    hover = {};
    repaint();
}

void VideoLanesView::mouseDown (const juce::MouseEvent& e)
{
    const auto h = hitAt (e.getPosition());
    drag = Drag::none;
    const auto& song = engine.getSong();
    if (h.part == Hit::divider)
    {
        drag = Drag::divider;
        dragStartHeight = getHeight();
        return;
    }
    if (h.part == Hit::timecode)
    {
        // click on the timecode row: the play position there (as on the Playlist's ruler)
        engine.seek (map.ticks (secondsAt (e.x)));
        return;
    }
    if (h.part == Hit::mute && ! e.mods.isPopupMenu())
    {
        engine.editSong (undonames::Action::videoTrackEdit, [t = h.track] (Song& s) { s.videoTracks[(std::size_t) t].muted = ! s.videoTracks[(std::size_t) t].muted; });
        return;
    }
    if (h.part == Hit::header || h.part == Hit::mute)
    {
        if (e.mods.isPopupMenu())
            showHeaderMenu (h.track);
        return;
    }
    if (h.track < 0)
        return;
    if (e.mods.isPopupMenu())
    {
        if (h.clip >= 0 && ! e.mods.isShiftDown())
        {
            // FL's Playlist: right click deletes the clip
            engine.editSong (undonames::Action::videoClipDelete, [t = h.track, c = h.clip] (Song& s) {
                auto& clips = s.videoTracks[(std::size_t) t].clips;
                if (c < (int) clips.size())
                    clips.erase (clips.begin() + c);
            });
            hover = {};
            return;
        }
        showMenu (h, e.getPosition());
        return;
    }
    if (h.clip < 0)
        return;
    const auto& clip = song.videoTracks[(std::size_t) h.track].clips[(std::size_t) h.clip];
    // the title bar's menu icon
    if (e.x < xOf (clip.start) + 12 && e.y < laneTop (h.track) + 15 && h.part != Hit::head)
    {
        showMenu (h, e.getPosition());
        return;
    }
    dragTrack = h.track;
    dragClip = h.clip;
    grabOffset = secondsAt (e.x) - clip.start;
    drag = h.part == Hit::head ? Drag::head : h.part == Hit::tail ? Drag::tail : Drag::move;
}

void VideoLanesView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::divider)
    {
        playlist.setVideoHeight (dragStartHeight + e.getDistanceFromDragStartY());
        return;
    }
    if (drag == Drag::none)
        return;
    const auto& song = engine.getSong();
    if (dragTrack >= (int) song.videoTracks.size() || dragClip >= (int) song.videoTracks[(std::size_t) dragTrack].clips.size())
        return;
    const auto free = e.mods.isAltDown();
    auto at = secondsAt (e.x);
    if (drag == Drag::move)
        at -= grabOffset;
    if (! free)
        at = videotrack::snapToFrame (song.video, std::max (0.0, at));
    const auto frame = 1.0 / song.video.rate.fps();
    const auto kind = drag;
    auto newIndex = dragClip;
    engine.editSong (undonames::Action::videoClipEdit, [t = dragTrack, c = dragClip, at, frame, kind, &newIndex] (Song& s) {
        auto& vt = s.videoTracks[(std::size_t) t];
        if (kind == Drag::move)
            newIndex = videotrack::moveClip (vt, c, at);
        else if (kind == Drag::head)
            videotrack::trimStart (vt.clips[(std::size_t) c], at, frame);
        else
            videotrack::trimEnd (vt.clips[(std::size_t) c], at, frame);
    });
    if (newIndex >= 0)
        dragClip = newIndex;
}

void VideoLanesView::mouseUp (const juce::MouseEvent&)
{
    drag = Drag::none;
    dragTrack = dragClip = -1;
}

void VideoLanesView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto h = hitAt (e.getPosition());
    if (h.part == Hit::divider)
    {
        playlist.setVideoHeight (0); // fit the lanes
        return;
    }
    if (h.part == Hit::header)
    {
        showHeaderMenu (h.track);
        return;
    }
    if (h.track >= 0)
        videotracks::showWindow (engine, h.track);
}

// issue #290 (round 190sv): a touchpad pinch zooms the Playlist's time line, as Ctrl+wheel over here does
void VideoLanesView::mouseMagnify (const juce::MouseEvent& e, float scale)
{
    playlist.mouseMagnify (e.getEventRelativeTo (&playlist), scale);
}

void VideoLanesView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    playlist.mouseWheelMove (e.getEventRelativeTo (&playlist), wheel); // (time scroll and zoom: the Playlist's)
}

bool VideoLanesView::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (videotracks::isVideoFile (juce::File (f)))
            return true;
    return false;
}

void VideoLanesView::filesDropped (const juce::StringArray& files, int x, int y)
{
    const auto h = hitAt ({ x, y });
    auto track = h.track;
    for (const auto& f : files)
        if (videotracks::isVideoFile (juce::File (f)) && videotracks::importVideo (engine, juce::File (f), secondsAt (std::max (x, playlist.headerWidth)), track))
            track = -1; // (more files: where there is room)
}

void VideoLanesView::showHeaderMenu (int track)
{
    if (track < 0)
        return;
    headerMenu (track).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

// round 191i (C-videoTracks 2da502): the header and lane menus are builders, so the checks name and run their rows
juce::PopupMenu VideoLanesView::headerMenu (int track)
{
    juce::PopupMenu m;
    if (track < 0 || track >= (int) engine.getSong().videoTracks.size())
        return m;
    const auto& song = engine.getSong();
    m.addItem (tr ("Rename and color..."), [this, track] {
        const auto& s = engine.getSong();
        if (track >= (int) s.videoTracks.size())
            return;
        showNameAndColourDialog (tr ("Rename video track"), trackName (s, track), s.videoTracks[(std::size_t) track].colour,
                                 [this, track] (const juce::String& name, std::uint32_t colour) {
                                     engine.editSong (undonames::Action::videoTrackEdit, [track, n = name.trim().toStdString(), colour] (Song& s2) {
                                         if (track < (int) s2.videoTracks.size())
                                         {
                                             s2.videoTracks[(std::size_t) track].name = n;
                                             s2.videoTracks[(std::size_t) track].colour = colour;
                                         }
                                     });
                                 });
    });
    m.addItem (tr ("Mute"), true, song.videoTracks[(std::size_t) track].muted, [this, track] {
        engine.editSong (undonames::Action::videoTrackEdit, [track] (Song& s) { s.videoTracks[(std::size_t) track].muted = ! s.videoTracks[(std::size_t) track].muted; });
    });
    m.addItem (tr ("Open the video window"), [this, track] { videotracks::showWindow (engine, track); });
    juce::PopupMenu size;
    for (const auto px : { 36, 60, 90, 140 })
        size.addItem (juce::String (px) + " px", true, laneHeight (track) == px, [this, track, px] {
            engine.editSong (undonames::Action::videoTrackEdit, [track, px] (Song& s) { s.videoTracks[(std::size_t) track].height = px; });
            playlist.setVideoHeight (0);
        });
    m.addSubMenu (tr ("Size"), size);
    m.addSeparator();
    m.addItem (tr ("Add a video track"), [this] {
        engine.editSong (undonames::Action::videoTrackAdd, [] (Song& s) { s.videoTracks.push_back ({}); });
    });
    m.addItem (tr ("Delete this video track"), [this, track] {
        engine.editSong (undonames::Action::videoTrackDelete, [track] (Song& s) {
            if (track < (int) s.videoTracks.size())
                s.videoTracks.erase (s.videoTracks.begin() + track);
        });
    });
    return m;
}

void VideoLanesView::showMenu (const Hit& h, juce::Point<int> at)
{
    laneMenu (h, at).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

juce::PopupMenu VideoLanesView::headerMenuForCheck (int track)
{
    return headerMenu (track);
}

juce::PopupMenu VideoLanesView::laneMenuForCheck (int track, int clip, int x)
{
    Hit h;
    h.track = track;
    h.clip = clip;
    h.part = clip >= 0 ? Hit::body : Hit::none;
    return laneMenu (h, { x, 0 });
}

juce::PopupMenu VideoLanesView::laneMenu (const Hit& h, juce::Point<int> at)
{
    juce::PopupMenu m;
    const auto& song = engine.getSong();
    const auto when = secondsAt (at.x);
    if (h.track >= 0 && h.clip >= 0)
    {
        const auto t = h.track, c = h.clip;
        m.addSectionHeader (juce::File (lynx::utf8text::toJuce (song.videoTracks[(std::size_t) t].clips[(std::size_t) c].path)).getFileName());
        m.addItem (tr ("Split at the play position"), [this, t, c] {
            const auto split = videotrack::snapToFrame (engine.getSong().video, playheadSeconds (engine));
            engine.editSong (undonames::Action::videoClipSplit, [t, c, split] (Song& s) {
                if (t < (int) s.videoTracks.size())
                    videotrack::splitClip (s.videoTracks[(std::size_t) t], c, split, uids::next (s));
            });
        });
        m.addItem (tr ("Move the clip's start to the play position"), [this, t, c] {
            const auto start = videotrack::snapToFrame (engine.getSong().video, playheadSeconds (engine));
            engine.editSong (undonames::Action::videoClipEdit, [t, c, start] (Song& s) {
                if (t < (int) s.videoTracks.size())
                    videotrack::moveClip (s.videoTracks[(std::size_t) t], c, start);
            });
        });
        m.addItem (tr ("Clip start timecode..."), [this, t, c] {
            const auto& s = engine.getSong();
            const auto& clip = s.videoTracks[(std::size_t) t].clips[(std::size_t) c];
            auto* w = new juce::AlertWindow (tr ("Clip start timecode"), tr ("Where the clip starts (hours:minutes:seconds:frames)"), juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("tc", vtime::format (videotrack::timecodeOf (s.video, clip.start), s.video.rate));
            w->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, t, c] (int r) {
                if (r != 1)
                    return;
                const auto& s2 = engine.getSong();
                if (const auto tc = vtime::parseSeconds (w->getTextEditorContents ("tc").toStdString(), s2.video.rate))
                    engine.editSong (undonames::Action::videoClipEdit, [t, c, start = videotrack::songOf (s2.video, *tc)] (Song& s3) {
                        if (t < (int) s3.videoTracks.size() && c < (int) s3.videoTracks[(std::size_t) t].clips.size())
                            videotrack::moveClip (s3.videoTracks[(std::size_t) t], c, std::max (0.0, start));
                    });
            }), true);
        });
        m.addItem (tr ("Extract the sound to an audio clip"), [this, t, c] { extractAudio (t, c); });
        m.addItem (tr ("Delete"), [this, t, c] {
            engine.editSong (undonames::Action::videoClipDelete, [t, c] (Song& s) {
                auto& clips = s.videoTracks[(std::size_t) t].clips;
                if (c < (int) clips.size())
                    clips.erase (clips.begin() + c);
            });
        });
        m.addSeparator();
    }
    m.addItem (tr ("Import video file..."), [this, track = h.track, when] {
        static std::unique_ptr<juce::FileChooser> chooser;
        juce::StringArray patterns;
        for (const auto& ext : videoExtensions)
            patterns.add ("*." + ext);
        chooser = ui::makeFileChooser (tr ("Import video file"), juce::File(), patterns.joinIntoString (";"));
        juce::Component::SafePointer<VideoLanesView> self (this);
        ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                           [self, track, when] (const juce::FileChooser& fc) {
                               if (self != nullptr && fc.getResult().existsAsFile())
                                   videotracks::importVideo (self->engine, fc.getResult(), when, track);
                           });
    });
    m.addItem (tr ("Add a video track"), [this] { engine.editSong (undonames::Action::videoTrackAdd, [] (Song& s) { s.videoTracks.push_back ({}); }); });
    if (h.track >= 0)
        m.addItem (tr ("Open the video window"), [this, track = h.track] { videotracks::showWindow (engine, track); });
    m.addSeparator();
    juce::PopupMenu rates;
    for (int i = 0; i < vtime::rateCount; ++i)
    {
        const auto r = vtime::rateAt (i);
        rates.addItem (juce::String (vtime::rateName (r)), true, song.video.rate == r, [this, r] {
            engine.editSong (undonames::Action::videoSettings, [r] (Song& s) {
                s.video.rate = r;
                s.video.rateFromVideo = false;
            });
        });
    }
    m.addSubMenu (tr ("Frame rate"), rates);
    m.addItem (tr ("Start timecode..."), [this] {
        const auto& s = engine.getSong();
        auto* w = new juce::AlertWindow (tr ("Start timecode"), tr ("The timecode at the song's start (hours:minutes:seconds:frames)"), juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("tc", vtime::format (s.video.startTimecode, s.video.rate));
        w->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r) {
            if (r != 1)
                return;
            if (const auto tc = vtime::parseSeconds (w->getTextEditorContents ("tc").toStdString(), engine.getSong().video.rate); tc && ! (*tc < 0.0))
                engine.editSong (undonames::Action::videoSettings, [v = *tc] (Song& s2) { s2.video.startTimecode = v; });
        }), true);
    });
    m.addItem (tr ("Timecode ruler"), true, song.video.showTimecodeRuler, [this] {
        engine.editSong (undonames::Action::videoSettings, [] (Song& s) { s.video.showTimecodeRuler = ! s.video.showTimecodeRuler; });
    });
    m.addItem (tr ("Burn-in timecode"), true, song.video.burnIn, [this] {
        engine.editSong (undonames::Action::videoSettings, [] (Song& s) { s.video.burnIn = ! s.video.burnIn; });
    });
    return m;
}

void VideoLanesView::extractAudio (int track, int clipIndex)
{
    const auto& song = engine.getSong();
    if (track >= (int) song.videoTracks.size() || clipIndex >= (int) song.videoTracks[(std::size_t) track].clips.size())
        return;
    const auto clip = song.videoTracks[(std::size_t) track].clips[(std::size_t) clipIndex];
    const auto file = platform::localFile (clip.path);
    auto folder = platform::cacheFolder ("video-audio");
    folder.createDirectory();
    const auto key = juce::String::toHexString (file.getFullPathName().hashCode64()) + "-" + juce::String::toHexString (file.getLastModificationTime().toMilliseconds());
    const auto wav = folder.getChildFile (file.getFileNameWithoutExtension() + " (" + tr ("audio") + ") " + key.substring (0, 8) + ".wav");
    juce::Component::SafePointer<VideoLanesView> self (this);
    std::thread ([self, file, wav, clip] {
        const bool ok = wav.existsAsFile() || media::extractAudioToWav (file, wav);
        juce::MessageManager::callAsync ([self, wav, ok, clip, name = file.getFileName()] {
            if (self == nullptr)
                return;
            if (! ok)
            {
                // (round 190zc-W, 763da0: without ffmpeg the cause is ffmpeg, not the video: it said "no sound")
                problemBox (tr ("Extract the sound to an audio clip"),
                            name + "\n\n"
                                + (findFfmpeg().existsAsFile() ? tr ("This video has no sound that can be read.")
                                                               : tr ("Extracting the sound needs ffmpeg.") + "\n" + media::ffmpegInstallHelp()),
                            {});
                return;
            }
            auto& eng = self->engine;
            if (eng.getSampleLibrary().load (wav.getFullPathName()) == nullptr)
                return;
            const auto& s = eng.getSong();
            const videotrack::TempoMap m (s, clip.end() + 60.0);
            const auto start = (std::int64_t) std::llround (m.ticks (clip.start));
            const auto end = (std::int64_t) std::llround (m.ticks (clip.end()));
            const auto offset = (std::int64_t) std::llround (clip.offset * std::max (1.0, s.bpm) / 60.0 * ppq);
            const auto path = wav.getFullPathName().toStdString();
            const auto chName = wav.getFileNameWithoutExtension().toStdString();
            eng.editSong ([=] (Song& song2) {
                int t = 0;
                for (;; ++t)
                    if (std::none_of (song2.playlist.begin(), song2.playlist.end(), [&] (const Clip& c) { return c.track == t && c.start < end && c.end() > start; }))
                        break;
                ChannelDef ch;
                ch.name = chName;
                ch.instrument = InstrumentKind::audioClip;
                ch.sampler.declickMode = audioClipDeclickMode; // FL's AudioTrack.fst
                ch.samplePath = path;
                ch.mixerTrack = song2.claimFreeInsert();
                song2.channels.push_back (ch);
                Clip c;
                c.kind = ClipKind::audio;
                c.channel = (int) song2.channels.size() - 1;
                c.track = t;
                c.start = start;
                c.length = std::max<std::int64_t> (1, end - start);
                c.offset = offset;
                song2.playlist.push_back (c);
                song2.mode = PlayMode::song;
            });
        });
    }).detach();
}

ui::Hint VideoLanesView::hintAt (juce::Point<int> p)
{
    const auto h = hitAt (p);
    const auto& song = engine.getSong();
    switch (h.part)
    {
        case Hit::divider: return { tr ("Video tracks: drag to resize, double-click to fit the tracks"), {} };
        case Hit::timecode: return { tr ("Timecode (click sets the play position, right-click the lane for the frame rate and the start timecode)"), {} };
        case Hit::mute: return { tr ("Mute the video track"), {} };
        case Hit::header: return { tr ("Video track: double-click or right-click for its menu"), trackName (song, h.track), false, true };
        case Hit::head: case Hit::tail: return { tr ("Drag to trim the video clip (Alt: off the frame grid)"), {} };
        case Hit::body:
        {
            const auto& c = song.videoTracks[(std::size_t) h.track].clips[(std::size_t) h.clip];
            return { tr ("Video clip: drag to move (Alt: off the frame grid), double-click opens the video window, right-click deletes, Shift+right-click for its menu"),
                     vtime::format (videotrack::timecodeOf (song.video, c.start), song.video.rate), false, true };
        }
        default: break;
    }
    if (h.track >= 0)
        return { tr ("Video track: drop video files here, double-click opens the video window, right-click for the menu"), trackName (song, h.track), false, true };
    return {};
}
namespace videotracks
{
namespace
{
const VideoClip* exportClip (const Song& song)
{
    for (const auto& t : song.videoTracks)
        if (! t.muted && ! t.clips.empty())
            return &t.clips.front();
    return nullptr;
}

} // namespace

bool hasVideo (const Song& song) { return exportClip (song) != nullptr; }

juce::File videoFileFor (const Song& song, const juce::File& audio)
{
    juce::String ext = ".mp4";
    if (const auto* c = exportClip (song))
    {
        const auto source = juce::File (lynx::utf8text::toJuce (c->path)).getFileExtension().toLowerCase();
        if (source == ".mov" || source == ".mkv" || source == ".m4v" || source == ".mp4")
            ext = source;
    }
    // (issue #579, round 193c: never a video the project itself uses: "clip.wav" beside its "clip.mp4" replaced that one)
    const auto taken = [&] (const juce::File& f) {
        if (f == audio)
            return true;
        for (const auto& t : song.videoTracks)
            for (const auto& c : t.clips)
                if (f == juce::File (lynx::utf8text::toJuce (c.path)))
                    return true;
        return false;
    };
    auto f = audio.withFileExtension (ext);
    for (int n = 1; taken (f); ++n)
        f = audio.getSiblingFile (audio.getFileNameWithoutExtension() + (n == 1 ? juce::String (" (video)") : " (video " + juce::String (n) + ")") + ext);
    return f;
}

void offerFfmpeg (std::function<void()> again)
{
    problemBox (tr ("Needs FFmpeg"), media::ffmpegInstallHelp (true), std::move (again));
}
} // namespace videotracks
} // namespace lynx
