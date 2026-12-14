#pragma once

// Round 190yw (0.1.35 audit, ledger F-deviceSetup): the pure rules of engine/DeviceGuard (the audio device opens with a
// time limit), kept here without JUCE so the unit tests check them (tests/Io190ywTests.inc).
//
// Round 190rp put only ASIO behind the time limit. Every device type the platform lists is covered now, Windows Audio
// (WASAPI, all three modes) and DirectSound too: a WASAPI device is made by asking its driver about formats (cmake/
// LynxPatchJuce.cmake fixes 20 and 190), which took 85 s on one Realtek driver (issue #134), all on the message thread.
// Not covered:
//   - JACK: libjack's client open runs on the calling thread with its own signal handling (DeviceGuard keepSignalMask,
//     issue #359) and its own server time-out;
//   - PipeWire: LYNX's own client (engine/PipeWireDevice.cpp) already waits with time limits of its own;
//   - CoreAudio: its device registers HAL property listeners and timers when it is made; making it on a worker is not
//     tested on a Mac yet, and no macOS hang at device open was reported (0.1.31 - 0.1.34).
// The three field hangs the audit listed under "device open" (0.1.32 LYNX.exe+0x3a5662 and +0x2262f98, 0.1.33
// +0x1734f9, Windows Audio) were not inside the open: each report's stack was taken later (GetWindowPlacement,
// PrintWindow, the idle message loop) and the audit tool cut the breadcrumbs at the first stall instead of the
// reported one (scripts/audit/audit-crashmap.py, fixed with them as self-test cases).

#include <string_view>

namespace lynx::deviceguard::rules
{
inline constexpr int defaultTimeoutMs = 10000; // LYNX_DEVICE_OPEN_TIMEOUT_MS when not set
inline constexpr int minTimeoutMs = 200;       // a smaller setting is ignored (the default is used)

// the time limit for a LYNX_DEVICE_OPEN_TIMEOUT_MS value (0 / unset / too small: the default)
constexpr int timeoutFrom (int setting) noexcept
{
    return setting >= minTimeoutMs ? setting : defaultTimeoutMs;
}

// is this device type (JUCE's type name) made and opened behind the time limit?
constexpr bool covers (std::string_view typeName) noexcept
{
    return ! typeName.empty() && typeName != "JACK" && typeName != "PipeWire" && typeName != "CoreAudio";
}

// Windows: the COM apartment the worker that makes and opens a device of this type joins first. WASAPI makes its
// device enumerator with CoCreateInstance (CO_E_NOTINITIALIZED on a thread without COM): the multithreaded apartment,
// where its objects (free-threaded) stay usable from the message and audio threads. ASIO: none, JUCE's ASIO code calls
// CoInitialize itself (a driver made from the multithreaded apartment would be put on the message thread's apartment
// and every call would wait for the blocked message thread).
enum class WorkerCom
{
    none,
    multithreaded
};
constexpr WorkerCom workerCom (std::string_view typeName) noexcept
{
    return typeName.substr (0, 13) == "Windows Audio" || typeName == "DirectSound" ? WorkerCom::multithreaded : WorkerCom::none;
}
} // namespace lynx::deviceguard::rules
