#include "engine/ControllerIo.h"
#include "engine/SafeText.h"

#include <algorithm>

namespace lynx
{
namespace
{
constexpr std::uint8_t mmcEvent = 0xFF; // Event::device of a Machine Control command (bytes[0]; bytes[1]: the sending device)
}

ControllerIo::ControllerIo() : profiles (controller::Library::builtIn())
{
    listOutputs = [] {
        std::vector<std::pair<std::string, std::string>> out;
        for (const auto& d : juce::MidiOutput::getAvailableDevices())
            out.push_back ({ d.name.toStdString(), d.identifier.toStdString() });
        return out;
    };
    openOutput = [] (const std::string& id) -> Opened {
        const std::shared_ptr<juce::MidiOutput> device = juce::MidiOutput::openDevice (utf8text::toJuce (id));
        if (device == nullptr)
            return {};
        return { device, [out = device.get()] (const std::uint8_t* bytes, std::size_t size) { out->sendMessageNow (juce::MidiMessage (bytes, (int) size)); } };
    };
}

ControllerIo::~ControllerIo() { setSurface (nullptr); }

void ControllerIo::loadProfiles (const juce::File& userFolder)
{
    profiles = controller::Library::builtIn();
    if (userFolder.isDirectory())
    {
        auto files = userFolder.findChildFiles (juce::File::findFiles, false, "*.lynxctl");
        files.sort();
        for (const auto& f : files)
            if (f.getSize() < 1024 * 1024) // (a profile is a few kilobytes)
                profiles.add (f.loadFileAsString().toStdString(), f.getFileNameWithoutExtension().toStdString(), true);
    }
    // the sessions hold their profiles; the next configure() moves the devices to the new ones
    closeSessions();
}

void ControllerIo::closeSessions()
{
    hub.closeAll ([this] (const std::string& input, const std::uint8_t* bytes, std::size_t size) { send (input, bytes, size); }, surface);
    {
        const juce::SpinLock::ScopedLockType lock (claimLock);
        claimed.clear();
        ++generation;
    }
    anyClaimed.store (false);
    wanted.clear();
}

void ControllerIo::setSurface (controller::Surface* s)
{
    if (surface == s)
        return;
    if (s == nullptr)
    {
        closeSessions();
        for (auto& [input, port] : ports)
            leave (std::move (port));
        ports.clear();
        // LYNX quits: the lights go out first, but a device that does not take them holds nothing up. What is left then stays
        // with its thread (closing the device under it could hang here)
        for (auto& port : leaving)
            port.outbox->done (std::chrono::milliseconds (300));
        reapLeaving();
        for (auto& port : leaving)
            new std::shared_ptr<void> (port.device);
        leaving.clear();
        surface = nullptr;
        return;
    }
    surface = s;
    apply (true);
}

void ControllerIo::configure (const prefs::MidiPrefs& prefs, const std::vector<std::string>& inputNames, bool openOutputs)
{
    std::vector<controller::Hub::Device> devices;
    for (const auto& name : inputNames)
    {
        const auto settings = prefs.input (name);
        if (! settings.enabled)
            continue;
        if (auto profile = profiles.resolve (settings.controller, name))
            devices.push_back ({ name, std::move (profile) });
    }
    const auto sameOutputs = wantOutputs == openOutputs && (devices.empty() || ! openOutputs
                                                            || std::all_of (devices.begin(), devices.end(), [this] (const controller::Hub::Device& d) {
                                                                   const auto it = ports.find (d.input);
                                                                   return it != ports.end() && it->second.device != nullptr;
                                                               }));
    const auto sameDevices = devices == wanted;
    if (sameDevices && sameOutputs)
        return; // (called every two seconds with the device list: nothing changed)
    wanted = std::move (devices);
    wantOutputs = openOutputs;
    apply (! sameDevices);
}

void ControllerIo::apply (bool devicesChanged)
{
    if (surface == nullptr)
        return; // (the main window is not there yet: setSurface applies)

    // the output ports first, so a new session's opening messages reach its device
    if (wantOutputs && ! wanted.empty())
    {
        const auto available = listOutputs();
        std::vector<std::string> names;
        for (const auto& [name, id] : available)
            names.push_back (name);
        for (const auto& d : wanted)
        {
            auto& port = ports[d.input];
            const auto name = controller::pairedOutput (d.input, names);
            const auto listed = std::any_of (available.begin(), available.end(), [&port] (const auto& info) { return info.second == port.id; });
            if (port.device != nullptr && port.name == name && listed)
                continue;
            leave (std::exchange (port, {}));
            port.name = name;
            if (! name.empty())
                for (const auto& [listedName, id] : available)
                    if (listedName == name)
                    {
                        auto opened = openOutput (id); // (nothing when another program holds it)
                        port.device = std::move (opened.device);
                        port.id = id;
                        if (port.device != nullptr && opened.send)
                        {
                            port.outbox = std::make_unique<controller::Outbox> (std::move (opened.send));
                            hub.deviceBack (d.input, *surface); // (pulled out and put back: its lights are out; a new session has none yet)
                        }
                        break;
                    }
        }
    }

    hub.configure (wanted, *surface, [this] (const std::string& input, const std::uint8_t* bytes, std::size_t size) { send (input, bytes, size); });

    // the ports of devices that went or were turned off, after their sessions' last messages
    for (auto it = ports.begin(); it != ports.end();)
        if (std::any_of (wanted.begin(), wanted.end(), [&] (const controller::Hub::Device& d) { return d.input == it->first; }))
            ++it;
        else
        {
            leave (std::move (it->second));
            it = ports.erase (it);
        }

    if (! devicesChanged)
        return; // (only an output port was missing and was looked for again)
    std::vector<Claimed> next;
    for (const auto& d : wanted)
        if (const auto* session = hub.session (d.input))
            next.push_back ({ d.input, controller::Claims (session->profile()), ! session->profile().identity.empty(), session->padKeys() });
    {
        const juce::SpinLock::ScopedLockType lock (claimLock);
        claimed.swap (next);
        ++generation;
    }
    anyClaimed.store (! wanted.empty());
}

std::shared_ptr<const controller::Profile> ControllerIo::profileOf (const std::string& input) const
{
    for (const auto& d : wanted)
        if (d.input == input)
            return d.profile;
    return nullptr;
}

std::string ControllerIo::outputOf (const std::string& input) const
{
    const auto it = ports.find (input);
    return it != ports.end() && it->second.device != nullptr ? it->second.name : std::string();
}

void ControllerIo::send (const std::string& input, const std::uint8_t* bytes, std::size_t size)
{
    if (onSend)
    {
        onSend (input, bytes, size);
        return;
    }
    const auto it = ports.find (input);
    if (it != ports.end() && it->second.outbox != nullptr && size > 0)
        it->second.outbox->post (bytes, size);
}

void ControllerIo::leave (Port&& port)
{
    if (port.outbox == nullptr)
        return;
    port.outbox->close();
    leaving.push_back (std::move (port));
}

void ControllerIo::reapLeaving()
{
    std::erase_if (leaving, [] (Port& port) { return port.outbox->done(); });
}

bool ControllerIo::take (const std::string& device, const std::uint8_t* bytes, int size, const std::array<std::atomic<std::uint64_t>, 2>& linkedCcs,
                         controller::PadKeys::Now* pad) noexcept
{
    if (bytes == nullptr || size < 2)
        return false;
    if (bytes[0] == 0xF0)
    {
        controller::MmcCommand commands[controller::maxMmcCommands];
        if (const auto n = machineControl.load (std::memory_order_relaxed) ? controller::mmcCommands (bytes, (std::size_t) size, commands) : 0; n > 0)
        {
            std::uint8_t sender = 0; // (tells two devices apart, no more)
            for (const auto c : device)
                sender = (std::uint8_t) (sender * 31 + (std::uint8_t) c);
            const juce::SpinLock::ScopedLockType lock (claimLock); // (each device has a thread of its own: one writes at a time)
            for (int i = 0; i < n; ++i)
            {
                Event e;
                e.device = mmcEvent;
                e.size = 1;
                e.bytes[0] = commands[i].code;
                e.bytes[1] = sender;
                e.seconds = commands[i].seconds;
                queue.push (e);
            }
            return true;
        }
        Answer a;
        if (! anyClaimed.load (std::memory_order_relaxed) || size < 7 || size > (int) sizeof (a.bytes) || bytes[1] != 0x7E || bytes[3] != 0x06 || bytes[4] != 0x02)
            return false;
        const juce::SpinLock::ScopedLockType lock (claimLock);
        const auto it = std::find_if (claimed.begin(), claimed.end(), [&] (const Claimed& c) { return c.input == device && c.asked; });
        if (it == claimed.end())
            return false;
        a.generation = generation;
        a.device = (std::uint8_t) (it - claimed.begin());
        a.size = (std::uint8_t) size;
        std::copy (bytes, bytes + size, a.bytes);
        answers.push (a);
        return true;
    }
    if (! anyClaimed.load (std::memory_order_relaxed) || size > 3)
        return false;
    Event e;
    const juce::SpinLock::ScopedLockType lock (claimLock);
    auto index = -1;
    for (std::size_t i = 0; i < claimed.size(); ++i)
        if (claimed[i].input == device)
        {
            // (a controller linked by hand keeps its link and plays as before)
            if (claimed[i].claims.takes (bytes, (std::size_t) size, linkedCcs[0].load (std::memory_order_relaxed),
                                         linkedCcs[1].load (std::memory_order_relaxed)))
                index = (int) i;
            break;
        }
    if (index < 0)
        return false;
    e.generation = generation;
    e.device = (std::uint8_t) index;
    e.size = (std::uint8_t) size;
    for (int i = 0; i < size; ++i)
        e.bytes[i] = bytes[i];
    if (const auto kind = bytes[0] & 0xF0; pad != nullptr && claimed[(std::size_t) index].keys != nullptr && size == 3 && (kind == 0x80 || kind == 0x90))
    {
        *pad = claimed[(std::size_t) index].keys->message (bytes[0] & 0x0F, bytes[1] & 0x7F, kind == 0x90 ? bytes[2] & 0x7F : 0);
        e.played = pad->starts != controller::PadKeys::none;
    }
    queue.push (e);
    return true;
}

bool ControllerIo::firstPress (controller::Command c, bool wanted)
{
    if (pressSource != 0)
        return wanted; // (Machine Control asked already: runMmc)
    return presses.acts (c, 0, juce::Time::getMillisecondCounterHiRes(), wanted);
}

void ControllerIo::pump (bool learning)
{
    Event e;
    Answer a;
    if (surface == nullptr)
    {
        while (queue.pop (e)) {}
        while (answers.pop (a)) {}
        return;
    }
    if (! leaving.empty())
        reapLeaving();
    auto began = false;
    while (queue.pop (e))
    {
        if (e.device == mmcEvent)
        {
            pressSource = 1 + e.bytes[1];
            controller::runMmc ({ e.bytes[0], e.seconds }, *surface, presses, pressSource, juce::Time::getMillisecondCounterHiRes());
            pressSource = 0;
            continue;
        }
        if (e.generation != generation || e.device >= wanted.size())
            continue; // (queued for a device list that is gone)
        if (learning && (e.bytes[0] & 0xF0) == 0xB0)
            continue; // (this move made a link)
        if (! began)
        {
            surface->beginBatch();
            began = true;
        }
        hub.input (wanted[e.device].input, e.bytes, e.size, *surface, e.played);
    }
    if (began)
        surface->endBatch();
    while (answers.pop (a))
        if (a.generation == generation && a.device < wanted.size())
            hub.identityReply (wanted[a.device].input, a.bytes, a.size, *surface,
                               [this] (const std::string& input, const std::uint8_t* bytes, std::size_t size) { send (input, bytes, size); });
    if (! wanted.empty())
        hub.refresh (*surface, [this] (const std::string& input, const std::uint8_t* bytes, std::size_t size) { send (input, bytes, size); },
                     [this] (const std::string& input) {
                         const auto it = ports.find (input);
                         return ! onSend && it != ports.end() && it->second.outbox != nullptr && it->second.outbox->busy();
                     });
}
} // namespace lynx
