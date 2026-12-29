#pragma once

// Round 190rp (0.1.32 Q4, FIX-LIST item 7, owner decision O-4 (a)): the audio device in use went away (unplugged, its
// driver or PipeWire node removed). JUCE closes it and opens what is left (the system default), or nothing; LYNX kept
// "recording" into a take that no longer grew, said nothing, and stayed on the other device when the first came back.
// This is the bookkeeping, without JUCE so it can be tested alone: AudioEngine feeds it the device open now and asks it
// what happened; the engine then stops a recording (the take is kept), posts the notice and reopens the device.

#include <functional>
#include <string>

namespace lynx::deviceloss
{
struct Device
{
    std::string type, name; // AudioIODevice::getTypeName / getName ("" = none open)
    bool empty() const noexcept { return name.empty(); }
    bool operator== (const Device& o) const noexcept { return type == o.type && name == o.name; }
    bool operator!= (const Device& o) const noexcept { return ! (*this == o); }
};

enum class Event
{
    none,
    lost,  // `lost()` went away; `fallback()` (maybe none) was opened in its place
    reopen, // `lost()` is listed again and nothing else was chosen meanwhile: open it again
    fallback // (round 192e) after a stop by itself, JUCE opened `fallback()` in its place: `lost()` is still the chosen one
};

class Watch
{
public:
    // `now`: the device open now; `listed`: is this device (type, name) among the devices the system lists now?
    Event update (const Device& now, const std::function<bool (const Device&)>& listed)
    {
        if (! gone.empty())
        {
            // (round 192e: after a stop by itself JUCE opens the system's default a moment later, when the device's endpoint
            // has left the list: that one plays in its place, it is not a choice of the user's. Before, it was taken for
            // one, the chosen device was forgotten and LYNX stayed on the default: Windows runs 52328130322, the default
            // a network sound card)
            if (awaitingFallback && ! now.empty() && now != gone)
            {
                awaitingFallback = false;
                fallbackDevice = running = now;
                return Event::fallback;
            }
            if (! now.empty() && now != fallbackDevice && now != gone)
            {
                gone = {}; // the user chose another device meanwhile (Settings › Audio): that choice stays
                running = now;
                return Event::none;
            }
            if (now == gone)
            {
                gone = {}; // (it came back by itself: JUCE or the driver reopened it)
                running = now;
                return Event::none;
            }
            return listed (gone) ? Event::reopen : Event::none;
        }
        if (running.empty() || now == running)
        {
            if (! now.empty())
                running = now;
            return Event::none;
        }
        if (listed (running))
        {
            running = now; // another device was chosen while this one is still there: a switch, not a loss
            return Event::none;
        }
        gone = running;
        fallbackDevice = now;
        running = now;
        return Event::lost;
    }
    // Round 192e (issue #493): the device in use stopped by itself and is still the one chosen (JUCE closed it: a Windows
    // Audio endpoint invalidated when the audio service restarted, AUDCLNT_E_DEVICE_INVALIDATED). It is still listed, so
    // update() alone took it for a switch to "no device" and never opened it again: LYNX stayed silent until restarted.
    // Here it counts as lost (no fallback); update() then reopens it while it is listed, as after an unplug.
    // `started`: the device that stopped is the very one that started playing in this session (a device chosen by hand that
    // stopped before update() saw it open is lost as well: the coordinator's decision (c); one still opening never started)
    Event closed (const Device& device, bool started = false)
    {
        if (! gone.empty() || device.empty() || (device != running && ! started))
            return Event::none;
        gone = device;
        fallbackDevice = {};
        running = {};
        awaitingFallback = true;
        return Event::lost;
    }
    // the reopen worked (`now` is the device again) or was given up
    void reopened (const Device& now)
    {
        awaitingFallback = false;
        gone = {};
        running = now;
    }
    const Device& lost() const noexcept { return gone; }
    const Device& fallback() const noexcept { return fallbackDevice; }
    const Device& current() const noexcept { return running; }

private:
    Device running, gone, fallbackDevice;
    bool awaitingFallback = false; // (round 192e: lost by a stop of its own; the next device JUCE opens is the fallback)
};

// Round 190xr (audit F-pipewire, row 633): a device that opened but never asks for audio. With PipeWire this is what
// happens when no session manager (WirePlumber) links LYNX's streams to the hardware: the streams exist, the process
// callback never runs, and the user hears nothing with no message at all. update() is fed twice a second with the
// device open now, whether it is started, and the time of the last audio block; it says true once per opening when
// `limitMs` passed without a block.
class SilenceWatch
{
public:
    bool update (const Device& now, bool started, double lastBlockMs, double nowMs, double limitMs = 1500.0)
    {
        if (! started || now.empty())
        {
            device = {};
            return false;
        }
        if (now != device)
        {
            device = now;
            sinceMs = nowMs;
            blockAtStart = lastBlockMs;
            done = false;
            return false;
        }
        if (done)
            return false;
        if (lastBlockMs != blockAtStart)
        {
            done = true; // it runs: nothing to say for this opening
            return false;
        }
        if (nowMs - sinceMs < limitMs)
            return false;
        done = true;
        return true;
    }

private:
    Device device;
    double sinceMs = 0.0, blockAtStart = 0.0;
    bool done = false;
};
} // namespace lynx::deviceloss
