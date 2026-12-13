// Round 190xv (0.1.35 NOTES-SWEEP): the opt-in anonymous session counter's body, buckets and markers
// (core/SessionCounter.h). Included at the end of tests.cpp. The server (server/app/lynx_session.py) accepts exactly
// this body: server/tests/test_session.py checks the same strings from its side.

#include "core/SessionCounter.h"

TEST (sweep190xv_session_body_has_only_the_six_fields)
{
    using namespace lynx::sessioncounter;
    CHECK (buildBody ("0.1.35", "clean", 12.0, "windows", "x86_64")
           == "{\"schema\":1,\"version\":\"0.1.35\",\"os\":\"windows\",\"arch\":\"x86_64\",\"ended\":\"clean\",\"minutes\":\"5-30\"}");
    CHECK (buildBody ("0.1.35.1", "crash", 0.5, "linux", "arm64")
           == "{\"schema\":1,\"version\":\"0.1.35.1\",\"os\":\"linux\",\"arch\":\"arm64\",\"ended\":\"crash\",\"minutes\":\"0-5\"}");
    // the body never grows past the server's 256-byte limit, whatever comes in
    CHECK (buildBody (std::string (500, '9'), std::string (500, 'x'), 1e300).size() < 256);
}

TEST (sweep190xv_session_values_are_closed_lists)
{
    using namespace lynx::sessioncounter;
    CHECK (std::string (bucketMinutes (0.0)) == "0-5");
    CHECK (std::string (bucketMinutes (4.99)) == "0-5");
    CHECK (std::string (bucketMinutes (5.0)) == "5-30");
    CHECK (std::string (bucketMinutes (29.9)) == "5-30");
    CHECK (std::string (bucketMinutes (30.0)) == "30-120");
    CHECK (std::string (bucketMinutes (119.9)) == "30-120");
    CHECK (std::string (bucketMinutes (120.0)) == "120+");
    CHECK (std::string (bucketMinutes (1e9)) == "120+");
    CHECK (std::string (bucketMinutes (-3.0)) == "0-5");
    CHECK (std::string (bucketMinutes (std::nan (""))) == "0-5");
    CHECK (std::string (endedValue ("clean")) == "clean");
    CHECK (std::string (endedValue ("crash")) == "crash");
    CHECK (std::string (endedValue ("hang")) == "hang");
    CHECK (std::string (endedValue ("unclean")) == "unclean");
    CHECK (std::string (endedValue ("C:\\Users\\name")) == "unclean");
    CHECK (versionValue ("0.1.35") == "0.1.35");
    CHECK (versionValue ("0.1.35.2") == "0.1.35.2");
    CHECK (versionValue ("0.1.35-dev") == "other");   // (a branch / build name never leaves the computer)
    CHECK (versionValue ("0.1.35-wip/kauan") == "other");
    CHECK (versionValue ("35") == "other");
    CHECK (versionValue (".1.2") == "other");
    CHECK (versionValue ("1.2.3.4.5") == "other");
    CHECK (versionValue ("") == "other");
    const std::string os = osValue(), arch = archValue();
    CHECK (os == "windows" || os == "linux" || os == "macos");
    CHECK (arch == "x86_64" || arch == "arm64");
}

TEST (sweep190xv_session_quiet_environments_never_count)
{
    using namespace lynx::sessioncounter;
    CHECK (! quietEnvironment (false, false, false, "", "", ""));
    CHECK (quietEnvironment (true, false, false, "", "", ""));  // LYNX_TEST_MODE
    CHECK (quietEnvironment (false, true, false, "", "", ""));  // offline mode
    CHECK (quietEnvironment (false, false, true, "", "", ""));  // --demo
    CHECK (quietEnvironment (false, false, false, "true", "", ""));
    CHECK (quietEnvironment (false, false, false, "", "true", ""));
    CHECK (quietEnvironment (false, false, false, "", "", "1"));
}

TEST (sweep190xv_session_marker_round_trip_and_damage)
{
    using namespace lynx::sessioncounter;
    Marker m;
    m.pid = 4242;
    m.processStart = 133780000000000000ull;
    m.beganMs = 1765400000000;
    Marker back;
    CHECK (parseMarker (formatMarker (m), back));
    CHECK (back.pid == 4242 && back.processStart == m.processStart && back.beganMs == m.beganMs);
    CHECK (! parseMarker ("", back));
    CHECK (! parseMarker ("pid=0\nbegan=5\n", back));
    CHECK (! parseMarker ("pid=12\n", back));
    CHECK (! parseMarker ("pid=-1\nbegan=5\n", back));
    CHECK (! parseMarker ("pid=99999999999999999999999\nbegan=5\n", back));
    CHECK (! parseMarker ("pid=12\nbegan=abc\n", back));
    CHECK (parseMarker ("pid=12\r\nbegan=5\r\n", back) && back.pid == 12);
    CHECK (! parseMarker ("pid=\r\nbegan=5\n", back));
    CHECK (minutesBetween (0, 60000 * 45) == 45.0);
    CHECK (minutesBetween (1000, 500) == 0.0);
}
