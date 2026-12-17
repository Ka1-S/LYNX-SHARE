// Round 190zs-B (LYNX SHARE 0.1.35): issue #523 (FL's Piano roll Porta toggle) and the 190zo follow-ups 5b (FL preset
// folders cached per process) and 5c (start-up settings writes off the message thread).

// FL 2026 (FLEngine_x64.dll, TEventEditForm key handler 0xe52bb0): S toggles SlideBtn, O toggles PortaBtn (Piano roll)
TEST (pianoroll190zsB_porta_key_is_O)
{
    using namespace lynx::keys;
    KeyMap map;
    CHECK (map.conflicts().empty());
    CHECK (map.find ({ 'O' }, Context::pianoRoll, false) == "pianoRoll.porta");
    CHECK (map.find ({ 'S' }, Context::pianoRoll, false) == "pianoRoll.slide");
    CHECK (map.find ({ 'O' }, Context::pianoRoll, true).empty()); // typing piano on: the letter plays a note
    CHECK (map.find ({ 'P', ctrl }, Context::pianoRoll, false) == "pianoRoll.portamento"); // (the selection's porta stays)
}
