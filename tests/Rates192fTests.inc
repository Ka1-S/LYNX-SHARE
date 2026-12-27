// Round 192f (discussion #577, #548): 352.8 and 384 kHz are for lossless files, in Convert audio files alone.
TEST (issue577_rates_above_192_khz_are_for_the_converters_lossless_files)
{
    using namespace lynx::exportopts;
    for (const double rate : { 352800.0, 384000.0 })
    {
        for (const auto f : { Format::wav, Format::flac, Format::aiff })
            CHECK (carriesRate (f, rate));
        for (const auto f : { Format::mp3, Format::ogg, Format::aac })
            CHECK (! carriesRate (f, rate) && carriesRate (f, rate * 0.5));

        // Convert audio files offers them, the Export window doesn't: a saved one becomes the highest it has
        CHECK (std::find (fileRates().begin(), fileRates().end(), rate) != fileRates().end());
        CHECK (std::find (sampleRates().begin(), sampleRates().end(), rate) == sampleRates().end());
        for (const auto f : { Format::wav, Format::flac, Format::mp3 })
        {
            Options o;
            o.format = f;
            o.sampleRate = rate;
            CHECK (fromText (toText (o)).sampleRate == 192000.0);
            // (clamped() keeps it, for the realtime export at the device's rate; an offline render gets 192 kHz, as in 0.1.35.1)
            CHECK (clamped (o).sampleRate == (f == Format::mp3 ? rate * 0.5 : rate));
            CHECK (clampedOffline (o).sampleRate == 192000.0);
        }
    }
    // up to 192 kHz nothing changes for any format
    for (int f = 0; f < formatCount; ++f)
        for (const auto rate : sampleRates())
            if (rate <= 192000.0)
            {
                Options o;
                o.format = (Format) f;
                o.sampleRate = rate;
                CHECK (rateFor (o, rate) == rate && fromText (toText (o)).sampleRate == rate);
            }
}
