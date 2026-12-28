#include <juce_audio_formats/juce_audio_formats.h>

#include "engine/Metronome.h"

#include "core/Song.h"
#include "core/ValueMath.h"

namespace lynx
{
std::array<metronome::Sample, metronome::soundCount> Metronome::loadSounds (const juce::File& flDataFolder)
{
    std::array<metronome::Sample, metronome::soundCount> result;
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    for (int i = 0; i < metronome::soundCount; ++i)
    {
        auto& s = result[(std::size_t) i];
        const auto file = flDataFolder == juce::File() ? juce::File()
                                                       : flDataFolder.getChildFile ("System").getChildFile (metronome::soundFileName (i));
        if (file.existsAsFile())
            if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file)); reader != nullptr)
            {
                const auto frames = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) reader->sampleRate * 4);
                if (frames > 0 && reader->sampleRate > 0.0)
                {
                    juce::AudioBuffer<float> buffer ((int) juce::jmin (2u, juce::jmax (1u, reader->numChannels)), frames);
                    if (reader->read (&buffer, 0, frames, 0, true, buffer.getNumChannels() > 1))
                    {
                        s.rate = reader->sampleRate;
                        s.left.assign (buffer.getReadPointer (0), buffer.getReadPointer (0) + frames);
                        const auto* r = buffer.getReadPointer (buffer.getNumChannels() > 1 ? 1 : 0); // mono: the same on both sides
                        s.right.assign (r, r + frames);
                        s.fromFl = true;
                        continue;
                    }
                }
            }
        s = metronome::fallbackSound (i);
    }
    return result;
}

Metronome::Metronome (const Transport& t, const juce::File& flDataFolder)
    : transport (t), sounds (loadSounds (flDataFolder))
{
}

void Metronome::prepare (double sampleRate, int maximumBlockSize)
{
    voice.setOutputRate (sampleRate);
    voice.stop();
    lastBeat = -1;
    hasLastBeat = false;
    const auto size = (std::size_t) juce::jmax (maximumBlockSize, 8192);
    left.assign (size, 0.0f);
    right.assign (size, 0.0f);
}

bool Metronome::render (float* outLeft, float* outRight, int numSamples) noexcept
{
    std::fill (outLeft, outLeft + numSamples, 0.0f);
    std::fill (outRight, outRight + numSamples, 0.0f);

    // round 190xd (audit W6 F-metronome): playing as the renderer sees it for this block. Inside the device callback that is
    // the callback's own copy (round 190hn): a Play that lands while a callback runs starts the music at the next block,
    // and the first click with it, not one block before the music (it was: 64 samples early at 48 kHz / 64)
    const auto playing = transport.inDeviceCallback.load (std::memory_order_relaxed) ? transport.callbackPlaying.load (std::memory_order_relaxed)
                                                                                      : transport.playing.load (std::memory_order_relaxed);
    const auto countIn = transport.countIn.load (std::memory_order_relaxed);
    const auto counting = countIn > 0.0 && ! playing;

    if (! counting && (! playing || ! transport.metronome.load (std::memory_order_relaxed)
                       || (transport.metronomeOnlyRecording.load (std::memory_order_relaxed) && ! transport.recording.load (std::memory_order_relaxed))))
    {
        lastBeat = -1;
        hasLastBeat = false;
        voice.stop();
        return false;
    }

    const auto beatsPerBar = juce::jmax (1, transport.beatsPerBar.load (std::memory_order_relaxed));
    const Meter meter (beatsPerBar, meterUnit (transport.beatUnit.load (std::memory_order_relaxed)));
    const auto songMode = transport.songMode.load (std::memory_order_relaxed);

    // in song mode, bars follow the Playlist time-signature changes, in Pattern mode the pattern's own (issue #504, round
    // 193d) (consistent copy of the table; if the UI is writing, the previous block's copy is kept)
    {
        const auto before = transport.signatureVersion.load (std::memory_order_acquire);

        if ((before & 1u) == 0 && before != signatureVersion)
        {
            const auto count = juce::jlimit (0, Transport::maxSignatures, transport.signatureCount.load (std::memory_order_relaxed));
            decltype (signatures) copy {};

            for (int s = 0; s < count; ++s)
                copy[(std::size_t) s] = { transport.signatureTick[(std::size_t) s].load (std::memory_order_relaxed),
                                          transport.signatureLength[(std::size_t) s].load (std::memory_order_relaxed),
                                          transport.signatureBeat[(std::size_t) s].load (std::memory_order_relaxed) };

            const auto ofPattern = transport.signaturesOfPattern.load (std::memory_order_relaxed);

            if (transport.signatureVersion.load (std::memory_order_acquire) == before)
            {
                signaturesOfPattern = ofPattern;
                signatures = copy;
                signatureCount = count;
                signatureVersion = before;
            }
        }
    }

    // the song's meter from 0; in song mode the Playlist's signatures (their own beats); a count-in's ticks are
    // negative and run on the grid of the first one
    metronome::Span base { 0, meter.bar(), meter.beat() };
    auto spans = songMode != signaturesOfPattern ? signatureCount : 0;
    // (a pattern with signatures starts them again with each pass; without any the clicks run on over the passes, as before)
    const auto pass = ! songMode && spans > 0 ? (double) transport.patternPassNow.load (std::memory_order_relaxed) : 0.0;
    // during the count-in the clicks run on a position before the start (whole bars, so the beats line up)
    const auto startTick = transport.positionTicks.load (std::memory_order_relaxed) - (counting ? countIn : 0.0);
    if (counting && spans > 0) // (a count-in is in the signature it leads into, not the one before it: FL)
    {
        const auto position = transport.positionTicks.load (std::memory_order_relaxed);
        const auto passStart = pass > 0.0 ? std::floor (position / pass) * pass : 0.0;
        base = signatures[0];
        for (int s = 1; s < spans; ++s)
            if ((double) signatures[(std::size_t) s].tick <= position - passStart)
                base = signatures[(std::size_t) s];
        base.tick += (std::int64_t) passStart;
        spans = 0;
    }
    const auto tps = transport.ticksPerSample();
    auto offsetSamples = transport.metronomeOffsetSamples.load (std::memory_order_relaxed);
    if (transport.metronomeOffsetBypassWhenRecording.load (std::memory_order_relaxed)
        && (transport.recording.load (std::memory_order_relaxed) || ! playing)) // (round 190zd: the block's own `playing`, 190xd's)
        offsetSamples = 0; // its track's compensation is skipped here, so the click should not wait for it
    const auto offsetTicks = (double) offsetSamples * tps;
    // round 190zb (LYNX extra "metronome.accents", off by default: FL's rule): accented beats and subdivisions
    const auto extras = metronome::extrasOn.load (std::memory_order_relaxed);
    const auto subdivisions = extras ? metronome::subdivisionSetting.load (std::memory_order_relaxed) : 1;
    const auto accents = extras ? metronome::accentSetting.load (std::memory_order_relaxed) : 0u;

    const auto clickAt = [&] (double tick) {
        if (pass <= 0.0 || spans == 0)
            return metronome::clickAt (tick, signatures.data(), spans, base, subdivisions, accents);
        const auto passStart = std::floor (tick / pass) * pass;
        auto click = metronome::clickAt (tick - passStart, signatures.data(), spans, base, subdivisions, accents);
        click.start += (std::int64_t) passStart; // (its own in every pass: a one-beat pattern clicks each time)
        return click;
    };

    // With a PDC shift the first sample belongs to the beat before the one the transport starts in; do not click there,
    // let the next beat crossing trigger. Without a shift (or when it stays in the same beat) the first click is immediate.
    // (integration 190zi: with 190zb's subdivisions, the click (beat or subdivision) the first sample falls in)
    const auto startBeat = clickAt (startTick);
    const auto firstBeat = clickAt (startTick - offsetTicks);
    // (round 190zd: a count-in too: its first sample would otherwise click the bar before the count-in, then its downbeat)
    const auto skipFirst = offsetTicks > 0.0 && firstBeat.start != startBeat.start;
    const auto level = controls::metronomeGain (transport.metronomeVolume.load (std::memory_order_relaxed));
    auto any = false;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto click = clickAt (startTick + i * tps - offsetTicks);

        if (! hasLastBeat || click.start != lastBeat)
        {
            const auto first = ! hasLastBeat;
            lastBeat = click.start;
            hasLastBeat = true;
            if (! (first && skipFirst))
                voice.trigger (&sound (transport.metronomeSound.load (std::memory_order_relaxed)), click.kind == metronome::ClickKind::accent,
                               click.kind == metronome::ClickKind::subdivision ? metronome::subdivisionScale : 1.0f);
        }

        if (voice.next (level, outLeft[i], outRight[i]))
            any = true;
    }
    return any;
}
} // namespace lynx
