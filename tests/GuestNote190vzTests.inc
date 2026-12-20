// Round 190vz (0.1.34 RC): a 0.1.33 copy in a 0.1.34 Online session dropped the host's Diptych without a word (the version
// gate still said "0.1.33"). The gate is a list (live::itemBoundaries) that must follow the "Save a copy for an older LYNX"
// steps, so a release that adds a step cannot forget its live-session gate.

TEST (guestnote190vz_gate)
{
    using namespace lynx;
    CHECK (std::string (live::diptychSince) == "0.1.34");
    // a 0.1.33 copy meets 0.1.34: the Diptych notice, not the older items' one
    CHECK (live::missesDiptych ("0.1.33", "0.1.34") && ! live::missesInsertItems ("0.1.33", "0.1.34"));
    CHECK (live::missesDiptych ("0.1.33.1", "0.1.34") && live::missesLiveItems ("0.1.33", "0.1.34"));
    // a 0.1.32 copy misses both
    CHECK (live::missesDiptych ("0.1.32", "0.1.34") && live::missesInsertItems ("0.1.32", "0.1.34"));
    CHECK (live::missesDiptych ("0.1.31.2", "0.1.34") && live::missesInsertItems ("0.1.31.2", "0.1.34"));
    // never between equal versions, never for the newer side, never with no version
    CHECK (! live::missesLiveItems ("0.1.34", "0.1.34") && ! live::missesLiveItems ("0.1.34", "0.1.33") && ! live::missesLiveItems ("", "0.1.34"));
    CHECK (! live::missesLiveItems ("0.1.35", "0.1.34") && ! live::missesLiveItems ("0.1.33", "0.1.33"));
    // a 0.1.33 build still tells a 0.1.32 copy about the older items only
    CHECK (live::missesInsertItems ("0.1.32", "0.1.33") && ! live::missesDiptych ("0.1.32", "0.1.33"));
}

// every release step of ProjectDowngrade.cpp (newest first, "0.1.33" turns the 0.1.34 file into 0.1.33's) from the first
// release with live-session items on (0.1.32's step) needs an entry of live::itemBoundaries after it and no later than the
// next release's version (the next step's, or this build's)
TEST (guestnote190vz_gate_matches_downgrade_steps)
{
    using namespace lynx;
    const auto src = i18ntest::readFile ("src/engine/ProjectDowngrade.cpp");
    const auto at = src.find ("constexpr Step steps[] = {");
    CHECK (at != std::string::npos);
    const auto end = src.find ("};", at);
    std::vector<std::string> targets; // newest first
    for (auto p = src.find ("{ \"0.", at); p != std::string::npos && p < end; p = src.find ("{ \"0.", p + 1))
        targets.push_back (src.substr (p + 3, src.find ('"', p + 3) - p - 3));
    CHECK (targets.size() >= 6 && targets.front() == "0.1.34"); // (round 191k-C: the 0.1.34 step)
    const auto cmake = i18ntest::readFile ("CMakeLists.txt");
    const auto pv = cmake.find ("project(LYNX VERSION ");
    CHECK (pv != std::string::npos);
    const auto self = cmake.substr (pv + 21, cmake.find (' ', pv + 21) - pv - 21);
    // (round 191k-C: before the version bump the build still carries the newest step's number; that step's entry is then the
    // next release, whatever it is)
    std::string next = safety::compareVersions (self, targets.front()) > 0 ? self : std::string();
    for (const auto& step : targets)
    {
        if (safety::compareVersions (step, live::insertItemsSince) < 0 && step != "0.1.32")
            break; // (0.1.31 and older: round 190rj's settings notice, not this list)
        bool covered = false;
        for (const char* b : live::itemBoundaries)
            covered = covered || (safety::compareVersions (b, step) > 0 && (next.empty() || safety::compareVersions (b, next) <= 0));
        CHECK (covered); // a new release step without its entry in live::itemBoundaries (core/LiveSession.h)
        next = step;
    }
    // and the list is oldest first, each entry a release that can be met
    for (std::size_t i = 1; i < std::size (live::itemBoundaries); ++i)
        CHECK (safety::compareVersions (live::itemBoundaries[i - 1], live::itemBoundaries[i]) < 0);
}
