// Round 190uy: a copy before 0.1.33 still joins an Online session (the same protocol) but plays an insert whose effects are
// switched off with its effects on, shows no pinned tracks or notes, and as the host puts a newer guest's back. The 0.1.33
// side says who should update: the host names an older guest (round 190rj's notice, extended), a guest names an older host
// (read from the "savedBy" stamp of the snapshot's song).

// which versions get the notice
TEST (guestnote190uy_version_gate)
{
    using namespace lynx;
    CHECK (std::string (live::insertItemsSince) == "0.1.33");
    // a 0.1.33 copy meets an older one
    CHECK (live::missesInsertItems ("0.1.32", "0.1.33"));
    CHECK (live::missesInsertItems ("0.1.32.1", "0.1.33"));
    CHECK (live::missesInsertItems ("0.1.31.2", "0.1.33"));
    CHECK (live::missesInsertItems ("0.1.30", "0.1.33.1"));
    CHECK (live::missesInsertItems ("0.1.32", "0.1.34"));
    // silent: the same version, a newer or equal other side, no version, an own copy before 0.1.33
    CHECK (! live::missesInsertItems ("0.1.33", "0.1.33"));
    CHECK (! live::missesInsertItems ("0.1.33.1", "0.1.33"));
    CHECK (! live::missesInsertItems ("0.1.34", "0.1.33"));
    CHECK (! live::missesInsertItems ("0.2.0", "0.1.33"));
    CHECK (! live::missesInsertItems ("", "0.1.33"));
    CHECK (! live::missesInsertItems ("0.1.32", "0.1.32"));
    CHECK (! live::missesInsertItems ("0.1.31", "0.1.32"));
    // a 0.1.31.x guest misses both (the combined notice), a 0.1.32 guest only the insert items
    CHECK (live::keepsOwnSettings ("0.1.31.2", "0.1.33") && live::missesInsertItems ("0.1.31.2", "0.1.33"));
    CHECK (! live::keepsOwnSettings ("0.1.32", "0.1.33") && live::missesInsertItems ("0.1.32", "0.1.33"));
}

// the host's version from the head of a snapshot's song
TEST (guestnote190uy_saved_by_of_the_snapshot_song)
{
    using namespace lynx;
    // (the real song JSON of this build: --round190uytest, which has ProjectFile)
    CHECK (live::savedByOf ("{\n  \"format\": \"lynx-project\",\n  \"version\": 9,\n  \"savedBy\": \"0.1.32\",\n  \"bpm\": 140") == "0.1.32");
    CHECK (live::savedByOf ("{\"format\":\"lynx-project\",\"savedBy\":\"0.1.31.2\"}") == "0.1.31.2");
    CHECK (live::savedByOf ("{\"format\":\"lynx-project\",\"bpm\":140}").empty());
    CHECK (live::savedByOf ("{\"savedBy\": 3}").empty());
    CHECK (live::savedByOf ("{\"savedBy\": \"\"}").empty());
    CHECK (live::savedByOf ("{\"savedBy\": \"0.1.32").empty());
    CHECK (live::savedByOf ("{\"savedBy\": \"0.1.32 <b>\"}").empty());
    CHECK (live::savedByOf ("{\"savedBy\": \"0123456789012345678901234567890123\"}").empty());
    CHECK (live::savedByOf ("").empty());
}

// the host's accept and the guest's first snapshot use the gate, in place of their "joined" hints
TEST (guestnote190uy_notices_wired_on_both_sides)
{
    const auto src = i18ntest::readFile ("src/engine/LiveSessions.cpp");
    const auto accept = src.find ("void LiveSessionManager::accept (int from)");
    const auto acceptEnd = src.find ("\n}\n", accept);
    const auto host = src.find ("live::missesInsertItems (utf8 (peer.version), JUCE_APPLICATION_VERSION_STRING)", accept);
    CHECK (accept != std::string::npos && host != std::string::npos && host < acceptEnd);
    CHECK (src.find ("update it so the Mixer's effects switches, pinned tracks and notes stay in sync", accept) < acceptEnd);
    CHECK (src.find ("update it so the tempo, project settings, the Mixer's effects switches, pinned tracks and notes stay in sync", accept) < acceptEnd);
    const auto snap = src.find ("void LiveSessionManager::onSnapshot (const juce::var& m)");
    const auto snapEnd = src.find ("\n}\n", snap);
    const auto guest = src.find ("live::missesInsertItems (hostVersion, JUCE_APPLICATION_VERSION_STRING)", snap);
    CHECK (snap != std::string::npos && guest != std::string::npos && guest < snapEnd);
    CHECK (src.find ("live::savedByOf (utf8 (m[\"song\"].toString().substring (0, 1024)))", snap) < guest);
    // the protocol is unchanged: both sides still join each other
    CHECK (lynx::live::protocolVersion == 4);
}
