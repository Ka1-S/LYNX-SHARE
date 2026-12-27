// Round 193a (issues #497, #380, #447): the clip grid, two uses of the pads, Shift and the device's own answer in the MIDI
// controller profiles. No hardware: the bytes a maker's document gives, on the FakeSurface of Controller190awTests.inc.

#include "core/ControllerOutbox.h"

namespace c193a
{
using namespace c190aw;

inline const char* clipProfile = R"(
[device]
name = Clip box
maker = Test
source = written for the tests
strips = 4
pads = Notes, Clips
[input]
note 90 ch 1 = shift
note 91 ch 1 = pads.next shift=on
note 91 ch 1 = transport.play
note 0-3 ch 1 = clip.launch 1 scene=1 pads=Clips
note 4-7 ch 1 = clip.launch 1 scene=2 pads=Clips
note 0-7 ch 1 = pad.note key=60
note 10-11 ch 1 = scene.launch 1
note 12-15 ch 1 = clip.stop 1
note 16 ch 1 = clip.stop.all
note 17 ch 1 = session.record
note 20 ch 1 = clip.left
note 21 ch 1 = clip.right
note 22 ch 1 = clip.up
note 23 ch 1 = clip.down
note 24 ch 1 = clip.bank.left
note 25 ch 1 = clip.bank.right
note 26 ch 1 = clip.bank.up
note 27 ch 1 = clip.bank.down
[feedback]
clip.state 1 = note 0-3 ch 1 scene=1 pads=Clips filled=1 waiting=2@3 playing=3 recording=4
clip.state 1 = note 4-7 ch 1 scene=2 pads=Clips
channel.select 1 = note 0-1 ch 1 pads=Notes on=9 off=0
scene.launch 1 = note 10-11 ch 1
clip.stop 1 = note 12-15 ch 1
session.record = note 17 ch 1
pads Clips = note 91 ch 1
)";

inline std::shared_ptr<const Profile> profileOf (const char* text)
{
    auto parsed = parseProfile (text, "test");
    for (const auto& e : parsed.errors)
        std::printf ("  %s\n", e.c_str());
    CHECK (parsed.ok());
    return std::make_shared<const Profile> (std::move (parsed.profile));
}
} // namespace c193a

TEST (controller193a_clip_grid_launches_stops_and_lights)
{
    using namespace c193a;
    const auto profile = profileOf (clipProfile);
    CHECK (profile->sceneRows == 2);
    Hub hub;
    FakeSurface lynx;
    Wire wire;
    const auto toWire = wire.send();
    const Hub::DeviceSend send = [&toWire] (const std::string&, const std::uint8_t* b, std::size_t n) { toWire (b, n); };
    const auto feedHub = [&] (std::initializer_list<int> bytes) {
        std::vector<std::uint8_t> b;
        for (const auto v : bytes)
            b.push_back ((std::uint8_t) v);
        return hub.input ("Box", b.data(), b.size(), lynx);
    };
    hub.configure ({ { "Box", profile } }, lynx, send);
    const auto& shared = *hub.shared (std::string ("\x01") + "Box");

    // Notes first: pad 1 is the first channel's light; Shift + button 91 changes over, without Shift it plays
    CHECK (wire.has ("90 00 09") && wire.has ("90 5B 00"));
    CHECK (feedHub ({ 0x90, 91, 127 }) && lynx.playing && shared.pads == 0);
    CHECK (feedHub ({ 0x90, 90, 127 }) && feedHub ({ 0x90, 91, 127 }) && shared.pads == 1 && feedHub ({ 0x80, 90, 0 }) && ! shared.shift);

    // the lights: empty dark, filled, playing, recording; waiting on its own channel; without colours lit where a clip is
    lynx.clips = { { { 0, 0 }, ClipState::filled }, { { 1, 0 }, ClipState::playing }, { { 2, 0 }, ClipState::waiting }, { { 3, 0 }, ClipState::recording },
                   { { 0, 1 }, ClipState::filled }, { { 5, 3 }, ClipState::filled } };
    wire.clear();
    hub.refresh (lynx, send);
    CHECK (wire.has ("90 00 01") && wire.has ("90 01 03") && wire.has ("92 02 02") && wire.has ("90 03 04") && wire.has ("90 04 7F") && wire.has ("90 05 00"));
    CHECK (wire.has ("90 0A 7F") && ! wire.has ("90 0B 7F") && wire.has ("90 0D 7F") && ! wire.has ("90 0C 7F") && wire.has ("90 5B 7F"));
    wire.clear();
    hub.refresh (lynx, send);
    CHECK (wire.messages.empty());
    lynx.clips[{ 2, 0 }] = ClipState::playing; // (the waiting one starts)
    hub.refresh (lynx, send);
    CHECK (wire.messages == std::vector<std::string> ({ "90 02 03", "90 0E 7F" }));

    // a press and its release, the scenes, the stop buttons, Session Record
    lynx.log.clear();
    CHECK (feedHub ({ 0x90, 5, 127 }) && lynx.did ("clip 1 1") && feedHub ({ 0x80, 5, 0 }) && lynx.did ("clip up 1 1"));
    CHECK (feedHub ({ 0x90, 11, 127 }) && lynx.did ("scene 1") && feedHub ({ 0x90, 15, 127 }) && lynx.did ("stop clips 3"));
    CHECK (feedHub ({ 0x90, 16, 127 }) && lynx.did ("command " + std::to_string ((int) Command::stopAllClips)));
    CHECK (feedHub ({ 0x90, 17, 127 }) && lynx.did ("command " + std::to_string ((int) Command::sessionRecord)));
    const auto calls = lynx.log.size();
    CHECK (feedHub ({ 0x80, 11, 0 }) && feedHub ({ 0x80, 15, 0 }) && feedHub ({ 0x80, 16, 0 }) && lynx.log.size() == calls); // (their releases do nothing)

    // the bank: by one, by the bank, never out of the grid (20 tracks, 10 scenes)
    CHECK (feedHub ({ 0x90, 20, 127 }) && shared.clipTrack == 0 && feedHub ({ 0x90, 21, 127 }) && shared.clipTrack == 1);
    CHECK (feedHub ({ 0x90, 25, 127 }) && shared.clipTrack == 5 && feedHub ({ 0x90, 27, 127 }) && shared.clipScene == 2 && feedHub ({ 0x90, 23, 127 }) && shared.clipScene == 3);
    wire.clear();
    hub.refresh (lynx, send);
    CHECK (wire.has ("90 00 01") == false && wire.has ("90 01 00") && wire.has ("90 04 00")); // (pad 1 shows track 6, scene 4: filled as before)
    lynx.log.clear();
    CHECK (feedHub ({ 0x90, 0, 127 }) && lynx.did ("clip 5 3"));
    // the release goes to the clip that was pressed, though the bank and the pads' use changed under the finger
    CHECK (feedHub ({ 0x90, 24, 127 }) && shared.clipTrack == 1 && feedHub ({ 0x90, 90, 127 }) && feedHub ({ 0x90, 91, 127 }) && shared.pads == 0);
    CHECK (feedHub ({ 0x80, 0, 0 }) && lynx.did ("clip up 5 3") && ! lynx.did ("note off 60 0.000"));
    CHECK (feedHub ({ 0x80, 90, 0 }));
    for (int i = 0; i < 30; ++i)
        feedHub ({ 0x90, 25, 127 }), feedHub ({ 0x90, 27, 127 });
    CHECK (shared.clipTrack < 20 && shared.clipScene < 10);
    lynx.log.clear();
    CHECK (feedHub ({ 0x90, 11, 127 }) && (shared.clipScene + 1 < 10 || lynx.log.empty()) && feedHub ({ 0x90, 15, 127 }));
    CHECK (lynx.log.empty() || ! lynx.did ("stop clips " + std::to_string (shared.clipTrack + 3)) || shared.clipTrack + 3 < 20);

    // back to Notes: the pads no line speaks for any more go dark, the others get their own light
    feedHub ({ 0x90, 26, 127 });
    for (int i = 0; i < 30; ++i)
        feedHub ({ 0x90, 24, 127 }), feedHub ({ 0x90, 26, 127 });
    CHECK (shared.clipTrack == 0 && shared.clipScene == 0);
    feedHub ({ 0x90, 90, 127 }), feedHub ({ 0x90, 91, 127 });
    hub.refresh (lynx, send);
    wire.clear();
    feedHub ({ 0x90, 91, 127 }), feedHub ({ 0x80, 90, 0 });
    hub.refresh (lynx, send);
    CHECK (wire.has ("90 00 09") && wire.has ("90 02 00") && wire.has ("90 03 00") && wire.has ("90 04 00") && wire.has ("90 5B 00") && ! wire.has ("90 02 03"));
    hub.closeAll (send, &lynx);
}

TEST (controller193a_what_a_pulled_out_device_holds_is_let_go)
{
    using namespace c193a;
    const auto profile = profileOf (clipProfile);
    Hub hub;
    FakeSurface lynx;
    const Hub::DeviceSend send;
    const std::uint8_t down[] = { 0x90, 2, 100 }, shift[] = { 0x90, 90, 127 };
    hub.configure ({ { "Box", profile } }, lynx, send);
    CHECK (hub.input ("Box", down, 3, lynx) && lynx.did ("note on 62 0.787"));
    hub.configure ({}, lynx, send); // (gone from the list while the pad is held)
    CHECK (lynx.did ("note off 62 0.000"));
    hub.configure ({ { "Box", profile } }, lynx, send);
    CHECK (hub.input ("Box", shift, 3, lynx) && hub.shared (std::string ("\x01") + "Box")->shift);
    lynx.log.clear();
    CHECK (hub.input ("Box", down, 3, lynx));
    hub.closeAll (send, &lynx);
    CHECK (lynx.did ("note off 62 0.000"));
}

TEST (controller193a_no_light_without_the_devices_answer)
{
    using namespace c193a;
    const std::string body = "strips = 2\n[init]\nsend = 9F 0C 7F\n[exit]\nsend = 9F 0C 00\n[input]\nnote 1 ch 1 = transport.play\n[feedback]\ntransport.play = note 1 ch 1\n";
    const std::string head = "[device]\nname = Box\nmaker = Test\nidentity = 47 43\n";
    const auto answer = [] (Session& s, FakeSurface& lynx, Shared& shared, Wire& wire, std::vector<std::uint8_t> b) {
        return s.identityReply (b.data(), b.size(), lynx, shared, wire.send());
    };
    FakeSurface lynx;
    Shared shared;
    {
        // the answer is needed: only the question goes out (three times at most), what the device sends works meanwhile
        Session s (profileOf ((head + "answer = needed\n" + body).c_str()), 0);
        Wire wire;
        s.open (lynx, shared, wire.send());
        CHECK (wire.messages == std::vector<std::string> { "F0 7E 7F 06 01 F7" });
        CHECK (feed (s, lynx, shared, { 0x90, 1, 127 }) && lynx.playing);
        for (int i = 0; i < 1000; ++i)
            s.refresh (lynx, shared, wire.send());
        CHECK (wire.messages.size() == 3 && wire.count ("F0 7E 7F 06 01 F7") == 3);
        // another device: nothing, also when LYNX closes; a message that is no answer changes nothing
        CHECK (! answer (s, lynx, shared, wire, { 0xF0, 0x7E, 0x00, 0x06, 0x01, 0xF7 }) && ! answer (s, lynx, shared, wire, { 0xF0, 0x7E }));
        CHECK (answer (s, lynx, shared, wire, { 0xF0, 0x7E, 0x00, 0x06, 0x02, 0x47, 0x24, 0x00, 0xF7 }));
        s.refresh (lynx, shared, wire.send());
        CHECK (wire.messages.size() == 3);
        // the right one: the opening messages, then the lights
        CHECK (answer (s, lynx, shared, wire, { 0xF0, 0x7E, 0x00, 0x06, 0x02, 0x47, 0x43, 0x00, 0x19, 0xF7 }));
        CHECK (wire.messages.size() == 5 && wire.messages[3] == "9F 0C 7F" && wire.messages[4] == "90 01 7F");
        CHECK (answer (s, lynx, shared, wire, { 0xF0, 0x7E, 0x00, 0x06, 0x02, 0x47, 0x43, 0x00, 0x19, 0xF7 }) && wire.messages.size() == 5); // (said twice: once)
        s.close (wire.send());
        CHECK (wire.messages.back() == "9F 0C 00");
    }
    {
        // never answered: closing says nothing either
        Session s (profileOf ((head + "answer = needed\n" + body).c_str()), 0);
        Wire wire;
        s.open (lynx, shared, wire.send());
        s.close (wire.send());
        CHECK (wire.messages.size() == 1);
    }
    {
        // without "answer = needed" the name is enough, until another device answers: no more lights then
        Session s (profileOf ((head + body).c_str()), 0);
        Wire wire;
        s.open (lynx, shared, wire.send());
        CHECK (wire.messages.size() == 3 && wire.messages[1] == "9F 0C 7F");
        CHECK (answer (s, lynx, shared, wire, { 0xF0, 0x7E, 0x00, 0x06, 0x02, 0x00, 0x20, 0x29, 0xF7 }));
        lynx.playing = ! lynx.playing;
        s.refresh (lynx, shared, wire.send());
        s.close (wire.send());
        CHECK (wire.messages.size() == 3);
    }
    const auto bad = parseProfile ("[device]\nname = X\nanswer = needed\npads = A\n[input]\nnote 1 = pads B\nnote 2 = clip.launch selected scene=1\nnote 3 = clip.launch 1 scene=0\n"
                                   "note 4 = mixer.mute scene=2\n[feedback]\nclip.state = note 1 ch 1 filled=5@17\nmixer.mute = note 1 ch 1 filled=5\n", "x");
    CHECK (bad.errors.size() == 7);
}

TEST (controller193a_apc_and_launchkey_play_clips)
{
    using namespace c193a;
    const auto lib = Library::builtIn();
    {
        FakeSurface lynx;
        Shared shared;
        shared.sceneRows = lib.find ("akai-apc-key-25-mk2")->sceneRows;
        CHECK (shared.sceneRows == 5);
        Session s (lib.find ("akai-apc-key-25-mk2"), 0);
        Wire wire;
        s.open (lynx, shared, wire.send());
        lynx.clips = { { { 0, 0 }, ClipState::filled }, { { 7, 4 }, ClipState::playing }, { { 1, 0 }, ClipState::waiting } };
        CHECK (feed (s, lynx, shared, { 0x90, 98, 127 }) && feed (s, lynx, shared, { 0x90, 91, 127 }) && shared.pads == 1 && ! lynx.playing
               && feed (s, lynx, shared, { 0x80, 98, 0 }));
        wire.clear();
        s.refresh (lynx, shared, wire.send());
        CHECK (wire.has ("96 20 0D") && wire.has ("96 07 15") && wire.has ("9E 21 15") && wire.has ("90 47 01") && wire.has ("90 56 01") && wire.has ("90 52 00"));
        lynx.log.clear();
        CHECK (feed (s, lynx, shared, { 0x90, 32, 127 }) && lynx.did ("clip 0 0") && feed (s, lynx, shared, { 0x90, 7, 127 }) && lynx.did ("clip 7 4"));
        CHECK (feed (s, lynx, shared, { 0x90, 86, 127 }) && lynx.did ("scene 4") && feed (s, lynx, shared, { 0x90, 71, 127 }) && lynx.did ("stop clips 7"));
        CHECK (feed (s, lynx, shared, { 0x90, 81, 127 }) && lynx.did ("command " + std::to_string ((int) Command::stopAllClips)));
        // Shift: the bank with Track buttons 1-4, the knobs' layers with Scene Launch
        CHECK (feed (s, lynx, shared, { 0x90, 98, 127 }) && feed (s, lynx, shared, { 0x90, 65, 127 }) && shared.clipScene == 1
               && feed (s, lynx, shared, { 0x90, 67, 127 }) && shared.clipTrack == 1 && feed (s, lynx, shared, { 0x90, 83, 127 }) && shared.layer == 1);
        CHECK (! lynx.did ("scene 2") && ! lynx.did ("stop clips 1"));
    }
    {
        FakeSurface lynx;
        Shared shared;
        Session s (lib.find ("novation-launchkey-mk3"), 0);
        Wire wire;
        s.open (lynx, shared, wire.send());
        lynx.clips = { { { 0, 0 }, ClipState::filled }, { { 7, 1 }, ClipState::playing }, { { 1, 0 }, ClipState::waiting } };
        CHECK (feed (s, lynx, shared, { 0xBF, 52, 127 }) && feed (s, lynx, shared, { 0xBF, 52, 0 }) && shared.pads == 1);
        s.refresh (lynx, shared, wire.send());
        CHECK (wire.has ("90 60 2D") && wire.has ("92 77 13") && wire.has ("91 61 13") && wire.has ("BF 34 7F"));
        lynx.log.clear();
        CHECK (feed (s, lynx, shared, { 0x90, 112, 90 }) && lynx.did ("clip 0 1") && feed (s, lynx, shared, { 0x90, 112, 0 }) && lynx.did ("clip up 0 1"));
        CHECK (feed (s, lynx, shared, { 0xB0, 104, 127 }) && lynx.did ("scene 0") && feed (s, lynx, shared, { 0xBF, 107, 127 }) && shared.clipScene == 1);
    }
    // the MiniLab 3: its Mackie Control port, the other ports stay as they are; no light before Arturia's answer
    const auto minilab = lib.find ("arturia-minilab-3");
    CHECK (minilab != nullptr && lib.detect ("MiniLab 3 MCU") == minilab && lib.detect ("Minilab3 MCU") == minilab && lib.detect ("MiniLab 3 MIDI") == nullptr
           && lib.detect ("MiniLab 3 DIN Thru") == nullptr);
    CHECK (minilab->answerNeeded && (minilab->identity == std::vector<std::uint8_t> { 0x00, 0x20, 0x6B }) && minilab->bindings.size() == lib.find ("mackie-control")->bindings.size());
    CHECK (lib.find ("mackie-control")->identity.empty());
}

TEST (controller193a_machine_control_runs_the_transport)
{
    using namespace c193a;
    std::uint8_t out[maxMmcCommands] {};
    const auto read = [&out] (std::initializer_list<std::uint8_t> b) { return mmcCommands (b.begin(), b.size(), out); };
    CHECK (read ({ 0xF0, 0x7F, 0x7F, 0x06, 0x02, 0xF7 }) == 1 && out[0] == 2 && read ({ 0xF0, 0x7F, 0x10, 0x06, 0x06, 0x02, 0xF7 }) == 2 && out[0] == 6 && out[1] == 2);
    // a locate (44 06 01 hh mm ss ff sf) is stepped over, not read as commands; cut or foreign messages are nothing
    CHECK (read ({ 0xF0, 0x7F, 0x7F, 0x06, 0x44, 0x06, 0x01, 0x01, 0x02, 0x03, 0x04, 0x05, 0x02, 0xF7 }) == 1 && out[0] == 2);
    CHECK (read ({ 0xF0, 0x7F, 0x7F, 0x06, 0x44, 0x7F, 0xF7 }) == 0 && read ({ 0xF0, 0x7F, 0x7F, 0x06, 0xF7 }) == 0 && read ({ 0xF0, 0x7F, 0x7F, 0x01, 0x01, 0x02, 0xF7 }) == 0
           && read ({ 0xF0, 0x7E, 0x7F, 0x06, 0x02, 0x47, 0xF7 }) == 0 && read ({ 0x90, 0x02, 0x7F }) == 0);
    CHECK (read ({ 0xF0, 0x7F, 0x7F, 0x06, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0xF7 }) == maxMmcCommands);

    FakeSurface lynx;
    const auto asked = [&] (Command c) { return lynx.did ("command " + std::to_string ((int) c)); };
    runMmc (2, lynx);
    CHECK (lynx.playing);
    lynx.log.clear();
    runMmc (2, lynx);
    CHECK (lynx.playing && lynx.log.empty()); // (play while playing: no pause)
    runMmc (6, lynx);
    CHECK (lynx.recording);
    lynx.log.clear();
    runMmc (6, lynx);
    CHECK (lynx.recording && lynx.log.empty());
    runMmc (7, lynx);
    CHECK (! lynx.recording);
    runMmc (4, lynx), runMmc (5, lynx);
    CHECK (asked (Command::forward) && asked (Command::rewind));
    runMmc (9, lynx);
    CHECK (! lynx.playing);
    lynx.log.clear();
    runMmc (9, lynx), runMmc (0x0D, lynx);
    CHECK (lynx.log.empty());
    runMmc (1, lynx);
    CHECK (asked (Command::stop));
}

TEST (controller193a_a_device_that_takes_nothing_holds_nothing_up)
{
    using namespace c193a;
    using Clock = std::chrono::steady_clock;
    // in order, and closing sends what waits
    {
        std::vector<int> got;
        Outbox box ([&got] (const std::uint8_t* b, std::size_t n) { got.push_back (n == 1 ? b[0] : -1); });
        for (std::uint8_t i = 0; i < 100; ++i)
            box.post (&i, 1);
        box.close();
        CHECK (box.done (std::chrono::seconds (20)));
        const std::uint8_t late = 1;
        box.post (&late, 1);
        auto inOrder = got.size() == 100;
        for (int i = 0; inOrder && i < 100; ++i)
            inOrder = got[(std::size_t) i] == i;
        CHECK (inOrder);
    }
    // a system call that does not come back
    struct Gate { std::mutex m; std::condition_variable cv; bool open = false; };
    const auto gate = std::make_shared<Gate>();
    Outbox box ([gate] (const std::uint8_t*, std::size_t) { std::unique_lock lock (gate->m); gate->cv.wait (lock, [&] { return gate->open; }); });
    const auto from = Clock::now();
    const std::uint8_t text[] = { 0xF0, 0x00, 0xF7 };
    for (int i = 0; i < 20000; ++i)
        box.post (text, sizeof (text));
    box.close();
    CHECK (! box.done() && Clock::now() - from < std::chrono::seconds (5));
    {
        const std::lock_guard lock (gate->m);
        gate->open = true;
    }
    gate->cv.notify_all();
    CHECK (box.done (std::chrono::seconds (20)));
}
