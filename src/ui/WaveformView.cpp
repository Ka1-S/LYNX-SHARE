#include "ui/WaveformView.h"
#include "core/EditorGestures.h" // (issue #290, round 190sv: gesture::pinchZoomFactor)
#include "engine/SafeWrite.h"
#include "engine/SampleLibrary.h" // (round 190wv: Job::build's own library)

#include "core/FileReads.h"
#include "core/SamplerPage.h"
#include "core/Spectrogram.h"
#include "platform/Paths.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

#include "core/Sha256.h"
#include "engine/FileSort.h"
#include "core/Mp3Decoder.h"
#include "engine/Mp3Format.h"
#include "engine/WavPackFormat.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx::ui
{
namespace
{
constexpr double longestDecodedSeconds = 20.0 * 60.0; // files decoded here (Browser): longer ones are skipped
constexpr int diskCacheMaxFiles = 600;

// path + size + modification time: a changed file gets a new entry
juce::String diskKey (const juce::File& file)
{
    const auto text = (file.getFullPathName() + "|" + juce::String (file.getSize()) + "|" + juce::String (file.getLastModificationTime().toMilliseconds())
                       + "|" + juce::String ((int) wave::formatVersion)
                       // MP3s: waveforms drawn from JUCE's decoder (before round 157b) are drawn again
                       + (file.hasFileExtension ("mp3;mp2;mpga") ? juce::String ("|") + mp3::decoderId : juce::String()))
                          .toStdString();
    return juce::String (sha256Hex (reinterpret_cast<const std::uint8_t*> (text.data()), text.size())).substring (0, 40);
}

void pruneDiskCache (const juce::File& folder)
{
    // one prune at a time (the pool's threads finish waveforms together), and not after every single new file
    static std::mutex pruning;
    static std::atomic<int> writes { 0 };
    if (writes.fetch_add (1) % 16 != 0)
        return;
    const std::lock_guard<std::mutex> guard (pruning);
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.lwv");
    if (files.size() <= diskCacheMaxFiles)
        return;
    filesort::byTime (files, filesort::By::accessTime); // (times read once: issue #12's crash)
    for (int i = 0; i < files.size() - diskCacheMaxFiles * 3 / 4; ++i)
        files.getReference (i).deleteFile();
}
} // namespace

// --- cache ---------------------------------------------------------------------------------------

class WaveformCache::Job final : public juce::ThreadPoolJob
{
public:
    Job (WaveformCache& c, juce::String p, std::shared_ptr<const SampleData> d)
        : juce::ThreadPoolJob ("waveform"),
          cache (c),
          path (std::move (p)),
          data (std::move (d))
    {
    }

    JobStatus runJob() override
    {
        cache.finished (path, build());
        return jobHasFinished;
    }

private:
    std::shared_ptr<const wave::Summary> build()
    {
        const filereads::Scope reads; // (round 193c)
        if (filereads::ending())
            return nullptr;
        const juce::File file (path);
        const auto onDisk = file.existsAsFile();
        const auto folder = diskFolder();
        const auto cacheFile = onDisk ? folder.getChildFile (diskKey (file) + ".lwv") : juce::File();

        // 1. the disk cache
        if (onDisk && cacheFile.existsAsFile())
        {
            juce::MemoryBlock block;
            wave::Summary s;
            if (cacheFile.loadFileAsData (block) && wave::deserialise (static_cast<const std::uint8_t*> (block.getData()), block.getSize(), s))
            {
                cacheFile.setLastAccessTime (juce::Time::getCurrentTime());
                return std::make_shared<const wave::Summary> (std::move (s));
            }
            cacheFile.deleteFile();
        }

        // 2. the audio: from the engine, or decoded here
        if (data == nullptr && onDisk)
            data = decode (file);
        // (round 190wv, W4 P9: the Playlist no longer loads a file the engine does not hold on the message thread to give
        // it here; what this job's reader can't take — longer than longestDecodedSeconds, a format only the library
        // reads — comes through a SampleLibrary of the job's own, as the engine would have loaded it)
        if (data == nullptr && onDisk && ! cache.cancel.load())
        {
            SampleLibrary own;
            data = own.load (path);
        }
        if (data == nullptr || data->frames() == 0 || cache.cancel.load() || filereads::ending())
            return nullptr;

        auto s = wave::analyse (data->leftData(), data->isStereo() ? data->rightData() : nullptr, data->frames(), data->sampleRate, &cache.cancel);
        data.reset();
        if (s.levels.empty())
            return nullptr;

        // 3. kept for the next session
        if (onDisk && folder.createDirectory())
        {
            const auto bytes = wave::serialise (s);
            const auto temp = cacheFile.withFileExtension ("tmp");
            if (safewrite::replaceWithData (temp, bytes.data(), bytes.size()))
                temp.moveFileTo (cacheFile);
            pruneDiskCache (folder);
        }

        return std::make_shared<const wave::Summary> (std::move (s));
    }

    std::shared_ptr<const SampleData> decode (const juce::File& file)
    {
        std::unique_ptr<juce::AudioFormatReader> reader (cache.formats.createReaderFor (file));
        if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0
            || (double) reader->lengthInSamples / reader->sampleRate > longestDecodedSeconds)
            return nullptr;

        const auto frames = (int) reader->lengthInSamples;
        const auto stereo = reader->numChannels > 1;
        juce::AudioBuffer<float> buffer (stereo ? 2 : 1, frames);
        if (! reader->read (&buffer, 0, frames, 0, true, stereo))
            return nullptr;

        auto out = std::make_shared<SampleData>();
        out->sampleRate = reader->sampleRate;
        out->left.assign (buffer.getReadPointer (0), buffer.getReadPointer (0) + frames);
        if (stereo)
            out->right.assign (buffer.getReadPointer (1), buffer.getReadPointer (1) + frames);
        return out;
    }

    WaveformCache& cache;
    juce::String path;
    std::shared_ptr<const SampleData> data;
};

WaveformCache::WaveformCache()
{
    registerAudioFormats (formats); // LYNX's MP3 reader first (round 157b)
    formats.registerFormat (new WavPackAudioFormat(), false);
}

WaveformCache::~WaveformCache()
{
    cancel = true;
    pool.removeAllJobs (true, 10000);
    clearSingletonInstance();
}

juce::File WaveformCache::diskFolder()
{
    return lynx::platform::cacheFolder ("wavecache");
}

std::shared_ptr<const wave::Summary> WaveformCache::find (const juce::String& path, const Source& source)
{
    if (path.isEmpty())
        return nullptr;

    {
        std::lock_guard<std::mutex> guard (lock);
        if (auto it = ready.find (path); it != ready.end())
            return it->second;
        if (state.count (path) != 0)
            return nullptr;
        state[path] = true;
    }

    // UI thread: the engine's copy (usually already loaded, so no decoding here)
    auto data = source ? source() : nullptr;
    pool.addJob (new Job (*this, path, std::move (data)), true);
    return nullptr;
}

void WaveformCache::runInBackground (std::function<void()> work)
{
    if (work != nullptr && ! cancel.load())
        pool.addJob (std::move (work));
}

bool WaveformCache::isPending (const juce::String& path) const
{
    std::lock_guard<std::mutex> guard (lock);
    const auto it = state.find (path);
    return it != state.end() && it->second;
}

bool WaveformCache::hasFailed (const juce::String& path) const
{
    std::lock_guard<std::mutex> guard (lock);
    const auto it = state.find (path);
    return it != state.end() && ! it->second;
}

void WaveformCache::finished (const juce::String& path, std::shared_ptr<const wave::Summary> summary)
{
    {
        std::lock_guard<std::mutex> guard (lock);
        if (stale.erase (path) != 0) // (round 190tm: made from the file as it was before a reload)
            state.erase (path);
        else if (summary != nullptr)
        {
            ready[path] = std::move (summary);
            state.erase (path);
        }
        else
            state[path] = false;
    }
    if (! cancel.load())
        sendChangeMessage(); // any thread; delivered on the message thread
}

void WaveformCache::forget (const juce::String& path)
{
    {
        std::lock_guard<std::mutex> guard (lock);
        ready.erase (path);
        if (const auto it = state.find (path); it != state.end() && it->second)
            stale.insert (path);
        else
            state.erase (path);
    }
    ++repaintAll; // (round 190y7: every view repaints)
    sendChangeMessage();
}

bool WaveformCache::waitUntilIdle (int timeoutMs)
{
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (pool.getNumJobs() > 0)
    {
        if (juce::Time::getMillisecondCounter() > until)
            return false;
        juce::Thread::sleep (5);
    }
    return true;
}

// --- drawing -------------------------------------------------------------------------------------

WaveStyle currentWaveStyle (juce::Colour classic, float gain)
{
    WaveStyle s;
    s.classic = classic;
    s.spectral = WaveformCache::spectral;
    s.stereo = WaveformCache::stereo;
    s.gain = gain;
    return s;
}

float normalisingGain (const wave::Summary& summary)
{
    return summary.peak > 0.0f ? std::min (1.0f / summary.peak, 15.85f) : 1.0f;
}

namespace
{
// Issue #277 (round 190qr): the samples themselves (WaveStyle::samples), zoomed far in: per lane and physical pixel
// column the highest and lowest value the signal takes over the column (its frames, and the line between frames at the
// column's edges), filled at least one physical pixel thick, so single cycles and the exact frame a cut lands on show.
// A stereo view draws each channel, a merged one the mean of the two.
void appendSampleWaveform (juce::Path& wave, float scale, juce::Rectangle<float> body, juce::Rectangle<float> visible, const SampleData& data,
                           double startFrame, double framesPerPixel, const WaveStyle& style)
{
    const auto columns = (int) std::ceil (visible.getWidth() * scale) + 1;
    const auto framesPerColumn = framesPerPixel / scale;
    const auto firstFrame = startFrame + (double) (visible.getX() - body.getX()) * framesPerPixel;
    const auto stereo = style.stereo && data.isStereo();
    const auto lanes = stereo ? 2 : 1;
    const auto laneHeight = body.getHeight() / (float) lanes;
    const auto frames = (std::int64_t) data.frames();
    const float* const left = data.leftData();
    const float* const right = data.rightData();
    std::vector<float> hi ((std::size_t) columns), lo ((std::size_t) columns);
    std::vector<char> valid ((std::size_t) columns);

    for (int lane = 0; lane < lanes; ++lane)
    {
        const auto at = [&] (std::int64_t f) {
            f = std::clamp<std::int64_t> (f, 0, frames - 1);
            return stereo ? (lane == 0 ? left[f] : right[f]) : (left[f] + right[f]) * 0.5f;
        };
        const auto atFraction = [&] (double f) {
            const auto i = (std::int64_t) std::floor (f);
            const auto t = (float) (f - (double) i);
            return at (i) + (at (i + 1) - at (i)) * t;
        };
        for (int x = 0; x < columns; ++x)
        {
            auto from = firstFrame + (double) x * framesPerColumn;
            auto to = from + framesPerColumn;
            if (to < from)
                std::swap (from, to);
            if (to < 0.0 || from > (double) (frames - 1) || frames < 2)
            {
                valid[(std::size_t) x] = 0;
                continue;
            }
            from = std::max (0.0, from);
            to = std::min ((double) (frames - 1), to);
            auto top = std::max (atFraction (from), atFraction (to)), bottom = std::min (atFraction (from), atFraction (to));
            for (auto f = (std::int64_t) std::ceil (from); (double) f <= to; ++f)
            {
                top = std::max (top, at (f));
                bottom = std::min (bottom, at (f));
            }
            auto gain = style.gain;
            if (style.envelope) // (#230: a fade's gain, column by column)
                gain *= juce::jlimit (0.0f, 1.0f, style.envelope (visible.getX() + (float) x / scale));
            valid[(std::size_t) x] = 1;
            hi[(std::size_t) x] = juce::jlimit (-1.0f, 1.0f, top * gain);
            lo[(std::size_t) x] = juce::jlimit (-1.0f, 1.0f, bottom * gain);
        }

        auto centre = body.getY() + laneHeight * ((float) lane + 0.5f);
        if (! style.silenceLine.isTransparent())
            centre = (std::floor (centre * scale) + 0.5f) / scale;
        const auto half = laneHeight * 0.5f - 1.0f;
        const auto thick = juce::jmax (1.0f, style.sampleLine) / scale; // (at least one physical pixel: a flat stretch stays a visible line)
        const auto px = [&] (int i) { return visible.getX() + (float) i / scale; };
        const auto yTop = [&] (int i) { return centre - hi[(std::size_t) i] * half - thick * 0.5f; };
        const auto yBottom = [&] (int i) { return std::max (centre - lo[(std::size_t) i] * half + thick * 0.5f, yTop (i) + thick); };
        int x = 0;
        while (x < columns)
        {
            while (x < columns && ! valid[(std::size_t) x])
                ++x;
            if (x >= columns)
                break;
            const auto runStart = x;
            while (x < columns && valid[(std::size_t) x])
                ++x;
            const auto runEnd = x;
            wave.startNewSubPath (px (runStart), yTop (runStart));
            for (int i = runStart + 1; i < runEnd; ++i)
                wave.lineTo (px (i), yTop (i));
            wave.lineTo (px (runEnd), yTop (runEnd - 1));
            wave.lineTo (px (runEnd), yBottom (runEnd - 1));
            for (int i = runEnd - 1; i >= runStart; --i)
                wave.lineTo (px (i), yBottom (i));
            wave.closeSubPath();
        }
    }
}

// The clean style: per lane, the peak envelope mirrored around the centre and filled as one anti-aliased
// path in a single colour; no RMS layer, no outline, so it reads calmly at any zoom. The envelope is computed
// per physical pixel and lightly smoothed (a 1-2-1 blend that never goes below the true peak), which removes
// one-pixel spikes without hiding transients.
void appendCleanWaveform (juce::Path& wave, float scale, juce::Rectangle<float> body, juce::Rectangle<float> visible, const wave::Summary& summary,
                          double startFrame, double framesPerPixel, const WaveStyle& style)
{
    if (style.samples != nullptr && std::abs (framesPerPixel) < sampleDetailFrames && style.samples->frames() == summary.frames)
    {
        appendSampleWaveform (wave, scale, body, visible, *style.samples, startFrame, framesPerPixel, style);
        return;
    }
    const auto columns = (int) std::ceil (visible.getWidth() * scale) + 1;
    const auto framesPerColumn = framesPerPixel / scale;
    const auto firstFrame = startFrame + (double) (visible.getX() - body.getX()) * framesPerPixel;
    const auto lanes = style.stereo && summary.channels > 1 ? 2 : 1;
    const auto laneHeight = body.getHeight() / (float) lanes;

    std::vector<float> peak ((std::size_t) columns), smooth ((std::size_t) columns);
    std::vector<char> valid ((std::size_t) columns);

    for (int lane = 0; lane < lanes; ++lane)
    {
        for (int x = 0; x < columns; ++x)
        {
            auto from = firstFrame + (double) x * framesPerColumn;
            auto to = from + framesPerColumn;
            if (to < from)
                std::swap (from, to);
            // zoomed in closer than the summary's finest columns: look at least one column wide, centred, so the
            // envelope stays a smooth outline instead of beading along single cycles
            if (const auto minWidth = (double) summary.bucket * 1.5; to - from < minWidth)
            {
                const auto centre = (from + to) * 0.5;
                const auto end = (double) summary.frames;
                const auto inside = centre >= 0.0 && centre < end;
                from = std::max (0.0, centre - minWidth * 0.5);
                to = std::min (end, centre + minWidth * 0.5);
                if (! inside)
                    from = to = -1.0;
            }
            const auto p = from < 0.0 ? wave::Point {} : summary.query (from, to, lanes == 2 ? lane : -1);
            valid[(std::size_t) x] = p.valid ? 1 : 0;
            peak[(std::size_t) x] = p.valid ? std::min (1.0f, std::max (std::abs (p.hi), std::abs (p.lo)) * style.gain) : 0.0f;
            if (style.envelope && p.valid) // #230 (round 190nq): a fade's gain, column by column
                peak[(std::size_t) x] *= juce::jlimit (0.0f, 1.0f, style.envelope (visible.getX() + (float) x / scale));
        }

        for (int x = 0; x < columns; ++x)
        {
            const auto l = peak[(std::size_t) std::max (0, x - 1)], c = peak[(std::size_t) x], r = peak[(std::size_t) std::min (columns - 1, x + 1)];
            smooth[(std::size_t) x] = std::max (c, (l + 2.0f * c + r) * 0.25f);
        }

        auto centre = body.getY() + laneHeight * ((float) lane + 0.5f);
        const auto half = laneHeight * 0.5f - 1.0f;
        auto minHalf = 0.5f; // silence still shows as a hairline
        if (! style.silenceLine.isTransparent()) // (round 190ig: FL's 1 px silence line carries silence; the centre on a pixel)
        {
            centre = (std::floor (centre * scale) + 0.5f) / scale;
            minHalf = 0.0f;
        }

        // one closed path per run of valid columns: the top edge left to right, the bottom edge back
        int x = 0;
        while (x < columns)
        {
            while (x < columns && ! valid[(std::size_t) x])
                ++x;
            if (x >= columns)
                break;
            const auto runStart = x;
            while (x < columns && valid[(std::size_t) x])
                ++x;
            const auto runEnd = x; // exclusive

            auto px = [&] (int i) { return visible.getX() + (float) i / scale; };
            wave.startNewSubPath (px (runStart), centre - std::max (minHalf, smooth[(std::size_t) runStart] * half));
            for (int i = runStart + 1; i < runEnd; ++i)
                wave.lineTo (px (i), centre - std::max (minHalf, smooth[(std::size_t) i] * half));
            wave.lineTo (px (runEnd), centre - std::max (minHalf, smooth[(std::size_t) (runEnd - 1)] * half));
            wave.lineTo (px (runEnd), centre + std::max (minHalf, smooth[(std::size_t) (runEnd - 1)] * half));
            for (int i = runEnd - 1; i >= runStart; --i)
                wave.lineTo (px (i), centre + std::max (minHalf, smooth[(std::size_t) i] * half));
            wave.closeSubPath();
        }
    }
}

void paintCleanWaveform (juce::Graphics& g, juce::Rectangle<float> body, juce::Rectangle<float> visible, const wave::Summary& summary,
                         double startFrame, double framesPerPixel, const WaveStyle& style)
{
    const auto scale = juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    juce::Path wave;
    appendCleanWaveform (wave, scale, body, visible, summary, startFrame, framesPerPixel, style);
    if (! style.silenceLine.isTransparent()) // FL's silence line: one physical pixel row per lane, under the waveform
    {
        const auto lanes = style.stereo && summary.channels > 1 ? 2 : 1;
        g.setColour (style.silenceLine);
        for (int lane = 0; lane < lanes; ++lane)
        {
            const auto centre = std::floor ((body.getY() + body.getHeight() / (float) lanes * ((float) lane + 0.5f)) * scale) / scale;
            g.fillRect (juce::Rectangle<float> (visible.getX(), centre, visible.getWidth(), 1.0f / scale));
        }
    }
    g.setColour (style.classic);
    g.fillPath (wave);
}
} // namespace

bool appendWaveformPath (juce::Path& out, float scale, juce::Rectangle<float> body, juce::Rectangle<float> clip, const wave::Summary& summary,
                         double startFrame, double framesPerPixel, const WaveStyle& style)
{
    if (style.spectral)
        return false;
    const auto visible = body.getIntersection (clip);
    if (! visible.isEmpty() && ! summary.levels.empty() && framesPerPixel != 0.0 && body.getHeight() >= 2.0f)
        appendCleanWaveform (out, juce::jlimit (1.0f, 4.0f, scale), body, visible, summary, startFrame, framesPerPixel, style);
    return true;
}

void paintWaveform (juce::Graphics& g, juce::Rectangle<float> body, const wave::Summary& summary, double startFrame, double framesPerPixel,
                    const WaveStyle& style)
{
    auto visible = body.getIntersection (g.getClipBounds().toFloat());
    if (visible.isEmpty() || summary.levels.empty() || framesPerPixel == 0.0 || body.getHeight() < 2.0f)
        return;
    // the columns on the body's own pixel grid, two more on each side (the clean style smooths over neighbours): a
    // repaint of part of the body (a scrolled strip, round 174f) draws the same pixels as a paint of the whole body
    {
        const auto gridScale = juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const auto first = juce::jmax (0.0f, std::floor ((visible.getX() - body.getX()) * gridScale) - 2.0f);
        const auto last = juce::jmin (std::ceil (body.getWidth() * gridScale), std::ceil ((visible.getRight() - body.getX()) * gridScale) + 2.0f);
        visible = visible.withX (body.getX() + first / gridScale).withWidth (juce::jmax (0.0f, last - first) / gridScale);
        if (visible.isEmpty())
            return;
    }

    if (! style.spectral)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (body.getSmallestIntegerContainer());
        paintCleanWaveform (g, body, visible, summary, startFrame, framesPerPixel, style);
        return;
    }

    // one pixel buffer at physical resolution (sharp on high-DPI screens), reused between calls
    const auto scale = juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto width = (int) std::ceil (visible.getWidth() * scale);
    const auto height = (int) std::ceil (body.getHeight() * scale);
    auto& scratch = WaveformCache::getInstance()->scratchImage();
    if (! scratch.isValid() || scratch.getWidth() < width || scratch.getHeight() < height)
        scratch = juce::Image (juce::Image::ARGB, std::max (width, scratch.isValid() ? scratch.getWidth() : 0),
                               std::max (height, scratch.isValid() ? scratch.getHeight() : 0), false, juce::SoftwareImageType());

    const auto lanes = style.stereo && summary.channels > 1 ? 2 : 1;
    const auto laneHeight = (float) height / (float) lanes;
    const auto framesPerColumn = framesPerPixel / scale;
    const auto firstFrame = startFrame + (double) (visible.getX() - body.getX()) * framesPerPixel;
    const auto classic = style.classic;
    bool drewAny = false;

    {
        juce::Image::BitmapData pixels (scratch, 0, 0, width, height, juce::Image::BitmapData::writeOnly);

        for (int x = 0; x < width; ++x)
        {
            auto from = firstFrame + (double) x * framesPerColumn;
            auto to = from + framesPerColumn;
            if (to < from)
                std::swap (from, to);

            for (int lane = 0; lane < lanes; ++lane)
            {
                const auto top = (int) std::round ((float) lane * laneHeight);
                const auto bottom = (int) std::round ((float) (lane + 1) * laneHeight);
                auto p = summary.query (from, to, lanes == 2 ? lane : -1);
                if (style.envelope && p.valid) // #230 (round 190nq): a fade's gain, column by column
                {
                    const auto k = juce::jlimit (0.0f, 1.0f, style.envelope (visible.getX() + (float) x / scale));
                    p.hi *= k;
                    p.lo *= k;
                    p.rms *= k;
                }

                if (! p.valid)
                {
                    for (int y = top; y < bottom; ++y)
                        reinterpret_cast<juce::PixelARGB*> (pixels.getPixelPointer (x, y))->setARGB (0, 0, 0, 0);
                    continue;
                }

                drewAny = true;
                float r, gr, b;
                if (style.spectral)
                {
                    const auto c = wave::spectralColour (p);
                    r = c.r;
                    gr = c.g;
                    b = c.b;
                }
                else
                {
                    r = classic.getFloatRed();
                    gr = classic.getFloatGreen();
                    b = classic.getFloatBlue();
                }

                // louder = a little brighter
                const auto level = std::min (1.0f, p.rms * style.gain * 2.5f);
                const auto shade = 0.72f + 0.28f * level;

                const auto half = (float) (bottom - top) * 0.5f - 0.5f;
                const auto centre = (float) top + (float) (bottom - top) * 0.5f;
                const auto hi = std::clamp (p.hi * style.gain, -1.0f, 1.0f), lo = std::clamp (p.lo * style.gain, -1.0f, 1.0f);
                auto peakTop = centre - hi * half, peakBottom = centre - lo * half;
                if (peakBottom - peakTop < 1.0f) // never thinner than one pixel (the centre line)
                {
                    const auto mid = (peakTop + peakBottom) * 0.5f;
                    peakTop = mid - 0.5f;
                    peakBottom = mid + 0.5f;
                }
                const auto rms = std::min (p.rms * style.gain, 1.0f) * half;
                const auto rmsTop = std::max (peakTop, centre - rms), rmsBottom = std::min (peakBottom, centre + rms);

                auto cover = [] (float y, float a, float b2) { return std::clamp (std::min (y + 1.0f, b2) - std::max (y, a), 0.0f, 1.0f); };

                for (int y = top; y < bottom; ++y)
                {
                    const auto fy = (float) y;
                    const auto hull = cover (fy, peakTop, peakBottom);
                    auto* px = reinterpret_cast<juce::PixelARGB*> (pixels.getPixelPointer (x, y));
                    if (hull <= 0.0f)
                    {
                        px->setARGB (0, 0, 0, 0);
                        continue;
                    }

                    const auto body2 = rmsBottom > rmsTop ? cover (fy, rmsTop, rmsBottom) : 0.0f;
                    const auto edge = std::min (1.0f, cover (fy, peakTop, peakTop + 1.0f) + cover (fy, peakBottom - 1.0f, peakBottom));
                    // RMS body opaque; the peak hull translucent with a brighter one-pixel outline
                    const auto hullAlpha = (hull - body2) * (0.42f + 0.4f * edge);
                    const auto alpha = std::min (1.0f, body2 + hullAlpha);
                    const auto lift = 1.0f + 0.25f * edge * (1.0f - body2); // the outline is lighter
                    const auto k = alpha * shade;
                    px->setARGB ((juce::uint8) std::lround (alpha * 255.0f),
                                 (juce::uint8) std::lround (std::min (alpha, r * k * lift) * 255.0f),
                                 (juce::uint8) std::lround (std::min (alpha, gr * k * lift) * 255.0f),
                                 (juce::uint8) std::lround (std::min (alpha, b * k * lift) * 255.0f));
                }
            }
        }
    }

    if (! drewAny)
        return;

    juce::Graphics::ScopedSaveState save (g);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.drawImage (scratch, visible.getX(), body.getY(), visible.getWidth(), body.getHeight(), 0, 0, width, height);
}

// --- display component ---------------------------------------------------------------------------

WaveformDisplay::WaveformDisplay()
{
    setOpaque (true);
    WaveformCache::getInstance()->addChangeListener (this);
}

WaveformDisplay::~WaveformDisplay()
{
    if (auto* cache = WaveformCache::getInstanceWithoutCreating())
        cache->removeChangeListener (this);
}

void WaveformDisplay::setFile (const juce::String& newPath, WaveformCache::Source newSource)
{
    if (newPath == path)
        return;
    path = newPath;
    source = std::move (newSource);
    repaint();
}

void WaveformDisplay::setRegion (float start, float end)
{
    if (start == regionStart && end == regionEnd)
        return;
    regionStart = start;
    regionEnd = end;
    repaint();
}

void WaveformDisplay::setReversed (bool r)
{
    if (r != reversed)
    {
        reversed = r;
        repaint();
    }
}

void WaveformDisplay::setStartOffset (float fraction)
{
    fraction = juce::jlimit (0.0f, 1.0f, fraction);
    if (fraction != startOffset)
    {
        startOffset = fraction;
        repaint();
    }
}

float WaveformDisplay::displayX (double fraction) const
{
    const auto inner = getLocalBounds().toFloat().reduced (1.0f);
    return inner.getX() + inner.getWidth() * (float) ((fraction - viewStart) / juce::jmax (1.0e-9, viewEnd - viewStart));
}

float WaveformDisplay::regionX (float fraction) const
{
    const auto x0 = displayX (juce::jlimit (0.0f, 1.0f, reversed ? 1.0f - regionEnd : regionStart));
    const auto x1 = displayX (juce::jlimit (0.0f, 1.0f, reversed ? 1.0f - regionStart : regionEnd));
    return x0 + (x1 - x0) * juce::jlimit (0.0f, 1.0f, fraction);
}

double WaveformDisplay::fileFractionAt (float x) const
{
    const auto inner = getLocalBounds().toFloat().reduced (1.0f);
    const auto shown = viewStart + (double) ((x - inner.getX()) / juce::jmax (1.0f, inner.getWidth())) * (viewEnd - viewStart);
    return juce::jlimit (0.0, 1.0, reversed ? 1.0 - shown : shown);
}

WaveformDisplay::Handle WaveformDisplay::handleAt (juce::Point<float> p) const
{
    if (! handlesEditable || path.isEmpty())
        return Handle::none;
    constexpr float reach = 4.0f;
    // (the loop's lines first: drawn over the start marker; the nearer one when both are in reach)
    if (loopStart >= 0.0f && loopEnd >= loopStart)
    {
        const auto xa = displayX (reversed ? 1.0 - (double) loopEnd : (double) loopStart);
        const auto xb = displayX (reversed ? 1.0 - (double) loopStart : (double) loopEnd);
        const auto da = std::abs (p.x - xa), db = std::abs (p.x - xb);
        if (juce::jmin (da, db) <= reach)
        {
            const auto onA = da < db || (da == db && p.y > (float) getHeight() * 0.5f); // (start = end: the lower half takes the start)
            return (onA != reversed) ? Handle::loopStart : Handle::loopEnd;
        }
    }
    if (std::abs (p.x - regionX (startOffset)) <= reach)
        return Handle::start;
    return Handle::none;
}

float WaveformDisplay::handleXForSnapshot (Handle h) const
{
    if (h == Handle::start)
        return regionX (startOffset);
    if (loopStart < 0.0f || loopEnd < loopStart)
        return -1.0f;
    const auto atStart = (h == Handle::loopStart) != reversed;
    return displayX (reversed ? 1.0 - (double) (atStart ? loopEnd : loopStart) : (double) (atStart ? loopStart : loopEnd));
}

void WaveformDisplay::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (handleAt (e.position) != Handle::none ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void WaveformDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged == Handle::none || onHandleDrag == nullptr)
        return;
    if (dragged == Handle::start)
    {
        const auto x0 = regionX (0.0f), x1 = regionX (1.0f);
        onHandleDrag (Handle::start, juce::jlimit (0.0, 1.0, (double) ((e.position.x - x0) / (std::abs (x1 - x0) < 1.0f ? 1.0f : x1 - x0))), e.mods.isShiftDown());
        return;
    }
    onHandleDrag (dragged, fileFractionAt (e.position.x), e.mods.isShiftDown());
}

void WaveformDisplay::mouseUp (const juce::MouseEvent&)
{
    if (dragged == Handle::none)
        return;
    const auto was = dragged;
    dragged = Handle::none;
    if (onHandleDragEnd != nullptr)
        onHandleDragEnd (was);
}

void WaveformDisplay::setWatermark (const juce::String& text)
{
    if (text != watermark)
    {
        watermark = text;
        repaint();
    }
}

void WaveformDisplay::setCaptionVisible (bool shown)
{
    if (shown != captionShown)
    {
        captionShown = shown;
        repaint();
    }
}

void WaveformDisplay::setLoop (float start, float end)
{
    if (start != loopStart || end != loopEnd)
    {
        loopStart = start;
        loopEnd = end;
        repaint();
    }
}

void WaveformDisplay::setView (double start, double end)
{
    // at least 1/512 of the file shown, inside the file
    const auto width = juce::jlimit (1.0 / 512.0, 1.0, end - start);
    start = juce::jlimit (0.0, 1.0 - width, start);
    if (start == viewStart && start + width == viewEnd)
        return;
    viewStart = start;
    viewEnd = start + width;
    repaint();
    if (onViewChanged != nullptr)
        onViewChanged();
}

void WaveformDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! zoomEnabled || w.deltaY == 0.0f)
    {
        juce::Component::mouseWheelMove (e, w);
        return;
    }
    // the fraction under the mouse stays where it is
    const auto inner = getLocalBounds().toFloat().reduced (1.0f);
    const auto at = juce::jlimit (0.0, 1.0, (double) ((e.position.x - inner.getX()) / juce::jmax (1.0f, inner.getWidth())));
    const auto anchor = viewStart + at * (viewEnd - viewStart);
    const auto factor = std::pow (0.8, (double) w.deltaY * 4.0); // (wheel up = closer)
    const auto width = juce::jlimit (1.0 / 512.0, 1.0, (viewEnd - viewStart) * factor);
    setView (anchor - at * width, anchor - at * width + width);
}

// issue #290 (round 190sv): a touchpad pinch zooms as the wheel does (fingers apart: closer)
void WaveformDisplay::mouseMagnify (const juce::MouseEvent& e, float scale)
{
    if (! zoomEnabled)
    {
        juce::Component::mouseMagnify (e, scale);
        return;
    }
    const auto inner = getLocalBounds().toFloat().reduced (1.0f);
    const auto at = juce::jlimit (0.0, 1.0, (double) ((e.position.x - inner.getX()) / juce::jmax (1.0f, inner.getWidth())));
    const auto anchor = viewStart + at * (viewEnd - viewStart);
    const auto width = juce::jlimit (1.0 / 512.0, 1.0, (viewEnd - viewStart) / gesture::pinchZoomFactor (scale));
    setView (anchor - at * width, anchor - at * width + width);
}

juce::Rectangle<int> WaveformDisplay::locatorArea (float fraction) const
{
    if (fraction < 0.0f)
        return {};
    const auto x = (int) regionX (fraction);
    return { x - locatorTrail - 1, 0, locatorTrail + 4, getHeight() };
}

void WaveformDisplay::setLocator (float fraction)
{
    fraction = fraction < 0.0f ? -1.0f : juce::jmin (1.0f, fraction);
    if (fraction == locator)
        return;
    const auto before = locatorArea (locator);
    locator = fraction;
    const auto after = locatorArea (locator);
    if (! before.isEmpty() && ! after.isEmpty() && before.intersects (after.expanded (locatorTrail)))
        repaint (before.getUnion (after));
    else
    {
        if (! before.isEmpty()) repaint (before);
        if (! after.isEmpty()) repaint (after);
    }
}

void WaveformDisplay::setCornerText (const juce::String& text)
{
    if (text == cornerText)
        return;
    cornerText = text;
    repaint();
}

void WaveformDisplay::setCaption (const juce::String& text)
{
    caption = text;
    repaint();
}

void WaveformDisplay::setEmptyText (const juce::String& text)
{
    emptyText = text;
    repaint();
}

void WaveformDisplay::setFollowsSamplerViews (bool follows)
{
    samplerViews = follows;
    repaint();
}

void WaveformDisplay::paintSpectrum (juce::Graphics& g, juce::Rectangle<float> inner, const SampleData& data)
{
    // one analysis column per pixel of the view (display order: a reversed sample reads backwards), kept until the
    // file, the view or the size changes
    const auto width = juce::jmax (1, juce::roundToInt (inner.getWidth())), height = juce::jmax (1, juce::roundToInt (inner.getHeight()));
    const auto frames = (double) data.frames();
    const auto key = path + "|" + juce::String (data.frames()) + "|" + juce::String (viewStart, 6) + "|" + juce::String (viewEnd, 6) + "|"
                     + juce::String (width) + "x" + juce::String (height) + (reversed ? "|r" : "");
    if (key != spectrumKey || ! spectrumImage.isValid())
    {
        const auto from = reversed ? frames * (1.0 - viewEnd) : frames * viewStart;
        const auto to = reversed ? frames * (1.0 - viewStart) : frames * viewEnd;
        const auto cells = spectrogram::compute (data.leftData(), data.isStereo() ? data.rightData() : nullptr, (std::int64_t) data.frames(), from, to, width);
        spectrumImage = juce::Image (juce::Image::RGB, width, height, true);
        if (cells.columns == width && cells.bins > 0)
        {
            juce::Image::BitmapData pixels (spectrumImage, juce::Image::BitmapData::writeOnly);
            for (int x = 0; x < width; ++x)
            {
                const auto column = reversed ? width - 1 - x : x;
                for (int y = 0; y < height; ++y)
                {
                    // frequency up, linear: the bottom row is 0 Hz, the top one the highest bin
                    const auto bin = juce::jlimit (0, cells.bins - 1, (int) ((double) (height - 1 - y) / (double) height * cells.bins));
                    const auto level = cells.level[(std::size_t) column * (std::size_t) cells.bins + (std::size_t) bin];
                    pixels.setPixelColour (x, y, juce::Colour (spectrogram::colourOf (level)));
                }
            }
        }
        spectrumKey = key;
    }
    g.setOpacity (1.0f); // (drawImage takes the current colour's alpha: the centre line's is faint)
    g.drawImage (spectrumImage, inner);
}

void WaveformDisplay::paint (juce::Graphics& g)
{
    using namespace theme;
    const auto bounds = getLocalBounds().toFloat();
    g.fillAll (colour::bg0);
    g.setColour (colour::border);
    g.drawRect (getLocalBounds());

    const auto inner = bounds.reduced (1.0f);
    g.setColour (colour::gridBeat);
    g.fillRect (inner.getX(), inner.getCentreY() - 0.5f, inner.getWidth(), 1.0f);

    auto& cache = *WaveformCache::getInstance();
    const auto summary = cache.find (path, source);
    g.setFont (font (type::small));

    if (summary == nullptr)
    {
        g.setColour (colour::textDisabled);
        const auto text = path.isEmpty() ? emptyText
                          : cache.hasFailed (path) ? tr ("Could not read this audio file: try another one")
                                                   : tr ("Analysing...");
        g.drawText (text, getLocalBounds(), juce::Justification::centred);
        return;
    }

    const auto frames = (double) summary->frames;
    const auto perPixel = frames * (viewEnd - viewStart) / (double) inner.getWidth();
    const juce::Graphics::ScopedSaveState clipToInner (g);
    g.reduceClipRegion (inner.toNearestInt());
    // round 190dh: the faded name behind the waveform (FL's Sampler page)
    if (watermark.isNotEmpty())
    {
        g.setColour (colour::textSecondary.withAlpha (0.22f));
        g.setFont (font (juce::jlimit (14.0f, 34.0f, inner.getHeight() * 0.24f)));
        g.drawText (watermark, inner.reduced (10.0f, 4.0f).removeFromTop (juce::jlimit (18.0f, 44.0f, inner.getHeight() * 0.32f)),
                    juce::Justification::centredRight, false);
        g.setFont (font (type::small));
    }
    // round 190gw: FL's Sampler view switches (the spectrogram wins when both are on)
    const auto& views = samplerpage::waveViews();
    const auto data = samplerViews && views.spectrum && source != nullptr ? source() : nullptr;
    if (data != nullptr && data->frames() > 0)
    {
        paintSpectrum (g, inner, *data);
        if (watermark.isNotEmpty()) // (FL's faded name shows over the spectrogram too)
        {
            g.setColour (colour::textSecondary.withAlpha (0.22f));
            g.setFont (font (juce::jlimit (14.0f, 34.0f, inner.getHeight() * 0.24f)));
            g.drawText (watermark, inner.reduced (10.0f, 4.0f).removeFromTop (juce::jlimit (18.0f, 44.0f, inner.getHeight() * 0.32f)),
                        juce::Justification::centredRight, false);
            g.setFont (font (type::small));
        }
    }
    else
    {
        auto style = currentWaveStyle (colour::audioClip.brighter (0.3f), normalisingGain (*summary));
        if (samplerViews && views.multichannel)
            style.stereo = true;
        paintWaveform (g, inner, *summary, reversed ? frames * (1.0 - viewStart) : frames * viewStart, reversed ? -perPixel : perPixel, style);
    }

    // the part outside the region is dimmed; its edges are marked in the accent colour
    if (regionStart > 0.0f || regionEnd < 1.0f)
    {
        const auto x0 = displayX (juce::jlimit (0.0f, 1.0f, reversed ? 1.0f - regionEnd : regionStart));
        const auto x1 = displayX (juce::jlimit (0.0f, 1.0f, reversed ? 1.0f - regionStart : regionEnd));
        g.setColour (colour::bg0.withAlpha (0.7f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (inner.getX(), inner.getY(), x0, inner.getBottom()));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x1, inner.getY(), inner.getRight(), inner.getBottom()));
        g.setColour (colour::accent);
        g.fillRect (x0 - 0.5f, inner.getY(), 1.5f, inner.getHeight());
        g.fillRect (x1 - 1.0f, inner.getY(), 1.5f, inner.getHeight());
    }

    // round 190w: FL 2026 dims the region before the start offset and marks it "Start" (What's New 20921; [SHOT]
    // flgap190w w8, o1: the waveform shows through, darker; a line with a small tab and its label at the top)
    if (startOffset > 0.0f)
    {
        const auto xs = regionX (startOffset), xr = regionX (0.0f);
        // (FL's is clearly darker: the waveform at ~35 %, the background darker than the display's)
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (xr, xs), inner.getY(), juce::jmax (xr, xs), inner.getBottom()));
        g.setColour (colour::warning);
        g.fillRect (xs - 0.5f, inner.getY(), 1.5f, inner.getHeight());
        g.fillRect (xs - 0.5f, inner.getY(), 4.0f, 7.0f);
        g.setFont (font (type::caption));
        g.drawText (tr ("Start"), juce::Rectangle<float> (xs + 5.0f, inner.getY(), 60.0f, 11.0f), juce::Justification::centredLeft, false);
    }

    // round 190w: the playback locator (What's New 21138; [SHOT] flgap190w loc3: a line in the playhead colour, the
    // waveform lit just behind it, fading over ~20 px)
    if (locator >= 0.0f)
    {
        const auto x = regionX (locator);
        juce::ColourGradient trail (colour::playhead.withAlpha (0.0f), x - (float) locatorTrail, 0.0f, colour::playhead.withAlpha (0.28f), x, 0.0f, false);
        g.setGradientFill (trail);
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x - (float) locatorTrail, inner.getY(), x, inner.getBottom()));
        g.setColour (colour::playhead);
        g.fillRect (x - 0.75f, inner.getY(), 1.5f, inner.getHeight());
    }

    // round 190dh: the loop the sampler plays. Live check 190ew SMP-3 / SMP-4 (FL 2026 shots): a red shaded band with
    // red edges, and a red "Loop" label at the band's bottom left (START = END: no band, as in FL)
    if (loopStart >= 0.0f && loopEnd >= loopStart)
    {
        const auto xa = displayX (reversed ? 1.0 - (double) loopEnd : (double) loopStart);
        const auto xb = displayX (reversed ? 1.0 - (double) loopStart : (double) loopEnd);
        if (loopEnd > loopStart)
        {
            g.setColour (colour::accent.withAlpha (theme::alpha::wash));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xa, inner.getY(), juce::jmax (xa + 1.0f, xb), inner.getBottom()));
        }
        g.setColour (colour::accent);
        for (const auto x : { xa, xb })
            g.fillRect (x - 0.5f, inner.getY(), 1.5f, inner.getHeight());
        if (loopEnd > loopStart)
        {
            g.setFont (font (type::caption));
            g.drawText (tr ("Loop"), juce::Rectangle<float> (xa + 4.0f, inner.getBottom() - 13.0f, 40.0f, 12.0f), juce::Justification::centredLeft, false);
            g.setFont (font (type::small));
        }
    }

    // round 190ey (live check 190ew SMP-7b): FL's bit-depth box at the bottom right ("16", "32" once precomputed)
    if (cornerText.isNotEmpty())
    {
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption));
        g.drawText (cornerText, inner.reduced (6.0f, 3.0f).removeFromBottom (12.0f), juce::Justification::centredRight, false);
        g.setFont (font (type::small));
    }

    // caption: the file name and its length
    if (! captionShown)
        return;
    auto text = caption;
    if (text.isEmpty())
        text = juce::File (path).getFileName() + "  " + juce::String (frames / summary->sampleRate, 2) + " s"
               + (summary->channels > 1 ? "  " + tr ("stereo") : "  " + tr ("mono"));
    // (round 190w: below the "Start" marker's label row when there is one, so both read)
    const auto band = getLocalBounds().reduced (6, 3).removeFromTop (16).translated (0, startOffset > 0.0f ? 12 : 0);
    g.setColour (colour::bg0.withAlpha (0.6f));
    g.fillRect (band.withWidth (juce::jmin (band.getWidth(), juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text)) + 8)));
    g.setColour (colour::textSecondary);
    g.drawText (text, band.withTrimmedLeft (4), juce::Justification::centredLeft, true);
}
} // namespace lynx::ui
