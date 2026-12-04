// Issue #392 (yannikthegenius): the render file name's sample rate in kHz, "$sampleratekhz" beside "$samplerate" (Hz).

#include "core/ExportNaming.h"

TEST (renderkhz392_the_sample_rate_in_khz)
{
    using namespace lynx::exportnaming;
    // as people write it: no trailing ".0", a decimal point only when needed
    CHECK (khzText (44100) == "44.1");
    CHECK (khzText (48000) == "48");
    CHECK (khzText (88200) == "88.2");
    CHECK (khzText (96000) == "96");
    CHECK (khzText (176400) == "176.4");
    CHECK (khzText (192000) == "192");
    CHECK (khzText (22050) == "22.05");
    CHECK (khzText (8000) == "8");
    CHECK (khzText (11025) == "11.025");
    Context c;
    c.project = "Song";
    c.sampleRate = 44100;
    CHECK (resolve ("$project_$sampleratekhz", c) == "Song_44.1");
    CHECK (resolve ("$project_$samplerateKHZ-kHz", c) == "Song_44.1-kHz"); // (any case, as every wildcard)
    CHECK (resolve ("$project_$samplerateHz", c) == "Song_44100Hz");      // (the Hz one and a letter after it, as before)
    c.sampleRate = 48000;
    CHECK (resolve ("$sampleratekhz", c) == "48");
    // listed in the window, right after the Hz one
    int hz = -1, khz = -1, i = 0;
    for (const auto& w : wildcards)
    {
        if (w.token == "$samplerate")
            hz = i;
        if (w.token == "$sampleratekhz")
            khz = i;
        ++i;
    }
    CHECK (hz >= 0 && khz == hz + 1);
}
