// Round 192f (discussion #577): 352.8 and 384 kHz exports, for the lossless formats only.
TEST (issue577_export_rates_above_192_khz_are_for_lossless_files)
{
    using namespace lynx::exportopts;
    for (const double rate : { 352800.0, 384000.0 })
    {
        for (const auto f : { Format::wav, Format::flac, Format::aiff })
            CHECK (carriesRate (f, rate));
        for (const auto f : { Format::mp3, Format::ogg, Format::aac })
            CHECK (! carriesRate (f, rate) && carriesRate (f, rate * 0.5));

        Options o;
        o.format = Format::wav;
        o.sampleRate = rate;
        CHECK (fromText (toText (o)).sampleRate == rate);
        o.moreFormats = 1u << (int) Format::flac;
        CHECK (carriesRate (o, rate) && fromText (toText (o)).sampleRate == rate);
        o.moreFormats |= 1u << (int) Format::mp3; // one lossy file among them: half the rate for all, the same family
        CHECK (! carriesRate (o, rate) && rateFor (o, rate) == rate * 0.5 && fromText (toText (o)).sampleRate == rate * 0.5);
        o.moreFormats = 0;
        o.format = Format::ogg;
        CHECK (fromText (toText (o)).sampleRate == rate * 0.5);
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
