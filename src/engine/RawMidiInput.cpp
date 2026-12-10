#include "engine/RawMidiInput.h"

// Issue #474 (round 190xm): see the header.

#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <thread>

#include <juce_core/juce_core.h>
#include "core/Utf8Path.h"

#if JUCE_LINUX && JUCE_ALSA
 #include <alsa/asoundlib.h>
 #include <poll.h>
 #define LYNX_RAW_MIDI 1
#else
 #define LYNX_RAW_MIDI 0
#endif

namespace lynx
{
struct RawMidiInputs::Reader
{
    std::string id, name;
    std::atomic<bool> stop { false }, alive { true };
    std::atomic<int> failure { 0 }; // the negative errno the reader stopped on
    std::thread thread;
#if LYNX_RAW_MIDI
    snd_rawmidi_t* handle = nullptr;
#endif

    ~Reader()
    {
        stop = true;
        if (thread.joinable())
            thread.join();
#if LYNX_RAW_MIDI
        if (handle != nullptr)
            snd_rawmidi_close (handle);
#endif
    }
};

RawMidiInputs::RawMidiInputs (Callback onMessage) : callback (std::move (onMessage)) {}

RawMidiInputs::~RawMidiInputs() { closeAll(); }

bool RawMidiInputs::supported() noexcept { return LYNX_RAW_MIDI != 0; }

RawMidiInputs::Stand& RawMidiInputs::stand()
{
    static Stand s;
    return s;
}

bool RawMidiInputs::sequencerPresent()
{
    if (stand().sequencer)
        return stand().sequencer();
    std::error_code ec;
    return std::filesystem::exists ("/dev/snd/seq", ec);
}

namespace
{
// the card's name as ALSA gives it ("USB Midi Keyboard"), kept once read
std::string cardName (int card)
{
#if LYNX_RAW_MIDI
    static std::mutex lock;
    static std::map<int, std::string> names;
    const std::lock_guard<std::mutex> guard (lock);
    if (const auto it = names.find (card); it != names.end())
        return it->second;
    std::string name;
    char* text = nullptr;
    if (snd_card_get_name (card, &text) >= 0 && text != nullptr)
        name = text;
    std::free (text);
    if (! name.empty())
        names[card] = name;
    return name;
#else
    juce::ignoreUnused (card);
    return {};
#endif
}

std::vector<std::pair<rawmidi::Address, std::string>> systemPorts()
{
    if (RawMidiInputs::stand().ports)
        return RawMidiInputs::stand().ports();
    std::vector<std::pair<rawmidi::Address, std::string>> out;
#if LYNX_RAW_MIDI
    std::vector<std::string> entries;
    std::error_code ec;
    for (std::filesystem::directory_iterator it ("/dev/snd", ec), end; ! ec && it != end; it.increment (ec))
        entries.push_back (upath::toUtf8 (it->path().filename()));
    for (const auto& a : rawmidi::portsIn (entries))
        out.push_back ({ a, cardName (a.card) });
#endif
    return out;
}
} // namespace

std::vector<rawmidi::Port> RawMidiInputs::list (const std::vector<std::string>& manual, bool always)
{
    if (! supported() && ! stand().ports)
        return {};
    const auto listFound = always || ! sequencerPresent();
    if (! listFound && manual.empty())
        return {};
    return rawmidi::listPorts (systemPorts(), listFound, manual);
}

bool RawMidiInputs::open (const rawmidi::Port& port)
{
    const auto id = idOf (port);
    std::unique_ptr<Reader> previous;
    {
        const std::lock_guard<std::mutex> guard (lock);
        if (const auto it = readers.find (id); it != readers.end())
        {
            if (it->second->alive)
                return true;
            previous = std::move (it->second); // (its reader stopped: closed below, outside the lock)
            readers.erase (it);
        }
    }
    previous = nullptr;
#if LYNX_RAW_MIDI
    snd_rawmidi_t* handle = nullptr;
    const auto result = snd_rawmidi_open (&handle, nullptr, rawmidi::alsaName (port.address).c_str(), SND_RAWMIDI_NONBLOCK);
    if (result < 0 || handle == nullptr)
    {
        const std::lock_guard<std::mutex> guard (lock);
        errors[port.name] = rawmidi::classify (result < 0 ? result : -ENODEV);
        return false;
    }
    auto reader = std::make_unique<Reader>();
    reader->id = id;
    reader->name = port.name;
    reader->handle = handle;
    auto* r = reader.get();
    r->thread = std::thread ([r, cb = callback] {
        juce::Thread::setCurrentThreadName ("LYNX raw MIDI");
        rawmidi::Parser parser;
        std::uint8_t buffer[256];
        const auto sink = [&] (const std::uint8_t* data, int size) {
            if (cb)
                cb (r->name, juce::MidiMessage (data, size, juce::Time::getMillisecondCounterHiRes() * 0.001));
        };
        while (! r->stop)
        {
            const auto count = snd_rawmidi_poll_descriptors_count (r->handle);
            if (count <= 0 || count > 8)
            {
                r->failure = -EIO;
                break;
            }
            pollfd fds[8];
            snd_rawmidi_poll_descriptors (r->handle, fds, (unsigned int) count);
            if (::poll (fds, (nfds_t) count, 100) <= 0) // (100 ms: the stop flag is seen soon)
                continue;
            unsigned short events = 0;
            snd_rawmidi_poll_descriptors_revents (r->handle, fds, (unsigned int) count, &events);
            if ((events & (POLLERR | POLLHUP | POLLNVAL)) != 0)
            {
                r->failure = -ENODEV; // (unplugged)
                break;
            }
            if ((events & POLLIN) == 0)
                continue;
            const auto got = snd_rawmidi_read (r->handle, buffer, sizeof (buffer));
            if (got == -EAGAIN || got == 0)
                continue;
            if (got < 0)
            {
                r->failure = (int) got;
                break;
            }
            parser.feed (buffer, (std::size_t) got, sink);
        }
        r->alive = false;
    });
    const std::lock_guard<std::mutex> guard (lock);
    errors.erase (port.name);
    readers[id] = std::move (reader);
    return true;
#else
    juce::ignoreUnused (id);
    const std::lock_guard<std::mutex> guard (lock);
    errors[port.name] = rawmidi::Error::other;
    return false;
#endif
}

void RawMidiInputs::close (const std::string& id)
{
    std::unique_ptr<Reader> reader;
    {
        const std::lock_guard<std::mutex> guard (lock);
        if (const auto it = readers.find (id); it != readers.end())
        {
            reader = std::move (it->second);
            readers.erase (it);
        }
    }
    // (joined and closed here, outside the lock)
}

void RawMidiInputs::closeAll()
{
    std::map<std::string, std::unique_ptr<Reader>> all;
    {
        const std::lock_guard<std::mutex> guard (lock);
        all.swap (readers);
    }
}

bool RawMidiInputs::isOpen (const std::string& id) const
{
    const std::lock_guard<std::mutex> guard (lock);
    const auto it = readers.find (id);
    return it != readers.end() && it->second->alive;
}

rawmidi::Error RawMidiInputs::error (const std::string& name) const
{
    const std::lock_guard<std::mutex> guard (lock);
    for (const auto& [id, r] : readers)
        if (r->name == name && ! r->alive)
            return rawmidi::classify (r->failure);
    const auto it = errors.find (name);
    return it != errors.end() ? it->second : rawmidi::Error::none;
}

std::vector<std::string> RawMidiInputs::openNames() const
{
    std::vector<std::string> out;
    const std::lock_guard<std::mutex> guard (lock);
    for (const auto& [id, r] : readers)
        if (r->alive)
            out.push_back (r->name);
    return out;
}
} // namespace lynx
