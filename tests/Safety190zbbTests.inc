// Round 190zb_b (0.1.35 audit: crash offers, update channel, load log, settings transfer, changed defaults, safe start,
// cache view): the pure parts.
#include "core/UpdateCheck.h"

namespace
{
lynx::update::Release release190zbb (const char* tag, bool prerelease, bool draft = false)
{
    lynx::update::Release r;
    r.tag = tag;
    r.prerelease = prerelease;
    r.draft = draft;
    r.version = lynx::update::parseVersion (tag);
    return r;
}
} // namespace

TEST (update190zbb_channel_default_follows_the_build_stage)
{
    using namespace lynx::update;
    // a "-beta" / "-alpha" build is a pre-release itself: Beta, as every LYNX SHARE before (all releases offered)
    CHECK (defaultChannel ("beta") == Channel::beta);
    CHECK (defaultChannel ("alpha") == Channel::beta);
    CHECK (defaultChannel ("rc.1") == Channel::beta);
    // a final release never gets pushed to a beta
    CHECK (defaultChannel ("") == Channel::stable);
    CHECK (defaultChannel ("  ") == Channel::stable);
    Settings s;
    CHECK (effectiveChannel (s, "beta") == Channel::beta);
    s.channel = "stable";
    CHECK (effectiveChannel (s, "beta") == Channel::stable);
    s.channel = "beta";
    CHECK (effectiveChannel (s, "") == Channel::beta);
    CHECK (channelFromId ("STABLE", Channel::beta) == Channel::stable);
    CHECK (channelFromId ("nightly", Channel::beta) == Channel::beta);
}

TEST (update190zbb_channel_saved_only_when_changed)
{
    using namespace lynx::update;
    Settings s;
    // the build's own channel picked again: nothing written
    CHECK (withChannel (s, Channel::beta, "beta").channel.empty());
    CHECK (formatSettings (withChannel (s, Channel::beta, "beta")).find ("channel=") == std::string::npos);
    // a different one: written, and read back
    const auto stable = withChannel (s, Channel::stable, "beta");
    CHECK (stable.channel == "stable");
    const auto text = formatSettings (stable);
    CHECK (text.find ("channel=stable\n") != std::string::npos);
    CHECK (parseSettings (text).channel == "stable");
    // back to beta: written (it differs from the choice in force)
    CHECK (withChannel (stable, Channel::beta, "beta").channel == "beta");
    // junk is ignored
    CHECK (parseSettings ("automatic=1\nchannel=nightly\n").channel.empty());
}

TEST (update190zbb_stable_channel_never_offers_a_prerelease)
{
    using namespace lynx::update;
    std::vector<Release> list { release190zbb ("v0.1.36-beta", true), release190zbb ("v0.1.35", false), release190zbb ("v0.1.37", false, true) };
    const auto running = parseVersion ("0.1.34");
    const auto stable = releasesOnChannel (list, Channel::stable);
    CHECK (stable.size() == 1);
    CHECK (stable[0].tag == "v0.1.35");
    const auto beta = releasesOnChannel (list, Channel::beta);
    CHECK (beta.size() == 2); // (the draft never)
    CHECK (beta[(std::size_t) newestIndex (beta, running)].tag == "v0.1.36-beta");
    CHECK (stable[(std::size_t) newestIndex (stable, running)].tag == "v0.1.35");
    // only pre-releases out (today's GitHub list): Stable offers nothing
    std::vector<Release> today { release190zbb ("v0.1.34-beta", true), release190zbb ("v0.1.33-alpha", true) };
    CHECK (newestIndex (releasesOnChannel (today, Channel::stable), parseVersion ("0.1.32")) < 0);
    CHECK (newestIndex (releasesOnChannel (today, Channel::beta), parseVersion ("0.1.32")) == 0);
}

#include "core/SandboxOffer.h"

TEST (sandbox190zbb_offer_after_a_crash_in_a_plugin)
{
    using namespace lynx::sandboxoffer;
    // a crash inside a plugin's code, the crash-prone extra on (the default): it runs apart anyway, so only the one-time
    // "every plugin" choice is offered
    Facts f;
    f.crashedPlugin = "Serum 2";
    auto o = decide (f);
    CHECK (o.plugin == "Serum 2");
    CHECK (! o.offerPlugin && o.separateAnyway && o.offerEvery && o.any());
    // the extra off: the plugin itself is offered too
    f.crashProneOn = false;
    o = decide (f);
    CHECK (o.offerPlugin && ! o.separateAnyway && o.offerEvery);
    // the "every plugin" offer is made once per profile
    f.everyOfferMade = true;
    o = decide (f);
    CHECK (o.offerPlugin && ! o.offerEvery);
    // on the user's list already: nothing about the plugin
    f.alwaysSeparate = true;
    o = decide (f);
    CHECK (! o.offerPlugin && ! o.any());
    // every plugin runs apart already: no offer at all
    Facts all;
    all.crashedPlugin = "Vital";
    all.sandboxOn = true;
    CHECK (! decide (all).any() && decide (all).plugin.empty());
    // no plugin to blame: nothing
    Facts none;
    CHECK (! decide (none).any());
    none.crashedPlugin = "?";
    CHECK (! decide (none).any());
}

TEST (sandbox190zbb_editor_crash_keeps_its_offer_and_vst2_gets_a_line)
{
    using namespace lynx::sandboxoffer;
    // an editor that was opening: offered as before (round 157a), the extra on or not; the editor wins over the module
    Facts f;
    f.editorPlugin = "Old Synth";
    f.crashedPlugin = "OldSynth";
    f.format = "VST";
    const auto o = decide (f);
    CHECK (o.plugin == "Old Synth");
    CHECK (o.offerPlugin && o.offerEvery && o.vst2);
    f.format = "VST3";
    CHECK (! decide (f).vst2);
    // the format from the session's plugin lines (name|vendor|format|version[|separate process])
    const std::vector<std::string> lines { "Serum 2|Xfer Records|VST3|2.0.1", "old synth|Someone|VST|1.2|separate process" };
    CHECK (formatOf (lines, "Old Synth") == "VST");
    CHECK (formatOf (lines, "Serum 2") == "VST3");
    CHECK (formatOf (lines, "Vital").empty());
    CHECK (formatOf ({ "broken" }, "broken").empty());
}

#include "core/StartupGuard.h"

TEST (safestart190zbb_a_crash_after_the_start_finished_is_told_apart)
{
    using namespace lynx::startupguard;
    const std::string header = "LYNX SHARE 0.1.35\nstartupSteps=1\n";
    // finished its start, then crashed while the user worked: a normal start that offers a plugin-free open
    CHECK (endedAfterStartFinished (header, { "window shown", std::string (finishedStep), "opening the editor of X" }));
    CHECK (decide (false, header, { std::string (finishedStep) }) == Why::none);
    // ended before its start finished: the safe start's case, not this one
    CHECK (! endedAfterStartFinished (header, { "window shown" }));
    // an older LYNX's session (no header line) cannot tell
    CHECK (! endedAfterStartFinished ("LYNX SHARE 0.1.33\n", { std::string (finishedStep) }));
    CHECK (! endedAfterStartFinished ("", {}));
}
