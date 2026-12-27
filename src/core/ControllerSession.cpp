#include "core/ControllerSession.h"
#include "core/FirePads.h"
#include "core/MidiSync.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace lynx::controller
{
namespace
{
float clamp01 (float v) noexcept { return std::isfinite (v) ? std::fmin (1.0f, std::fmax (0.0f, v)) : 0.0f; }

bool isRing (Encoding e) noexcept { return e != Encoding::plain; }

// a held state shown by an LED (not a position)
bool isLed (Feedback f) noexcept
{
    switch (f)
    {
        case Feedback::mixerVolume: case Feedback::mixerPan: case Feedback::masterVolume: case Feedback::channelVolume:
        case Feedback::channelPan: case Feedback::pluginParam:
            return false;
        default:
            return true;
    }
}
} // namespace

// --- Claims -------------------------------------------------------------------------------------------------------
Claims::Claims (const Profile& profile)
{
    for (const auto& b : profile.bindings)
        for (int e = 0; e < b.message.count; ++e)
        {
            const auto& m = b.message;
            const auto number = m.channelRange ? m.number : m.number + e;
            const auto first = m.channel < 0 ? 0 : (m.channelRange ? m.channel + e : m.channel);
            const auto last = m.channel < 0 ? 15 : first;
            for (int ch = first; ch <= last && ch < 16; ++ch)
                switch (m.kind)
                {
                    case MessageKind::note: if (number < 128) notes[(std::size_t) ch].set ((std::size_t) number); break;
                    case MessageKind::cc: if (number < 128) ccs[(std::size_t) ch].set ((std::size_t) number); break;
                    case MessageKind::bend: bend.set ((std::size_t) ch); break;
                }
        }
}

bool Claims::has (const std::uint8_t* bytes, std::size_t size) const noexcept
{
    if (bytes == nullptr || size < 2)
        return false;
    const auto ch = (std::size_t) (bytes[0] & 0x0F);
    const auto d1 = (std::size_t) (bytes[1] & 0x7F);
    switch (bytes[0] & 0xF0)
    {
        case 0x80: case 0x90: return notes[ch].test (d1);
        case 0xB0: return ccs[ch].test (d1);
        case 0xE0: return bend.test (ch);
        default: return false;
    }
}

bool Claims::takes (const std::uint8_t* bytes, std::size_t size, std::uint64_t linkedLow, std::uint64_t linkedHigh) const noexcept
{
    if (! has (bytes, size))
        return false;
    if ((bytes[0] & 0xF0) == 0xB0)
    {
        const auto cc = bytes[1] & 0x7F;
        if ((((cc & 64) != 0 ? linkedHigh : linkedLow) >> (cc & 63) & 1u) != 0)
            return false; // linked by hand: the link has it
    }
    return true;
}

// --- text -----------------------------------------------------------------------------------------------------------
std::string volumeText (float v) { return std::to_string ((int) std::lround (clamp01 (v) * 100.0f)) + "%"; }

std::string panText (float v)
{
    const auto p = (int) std::lround ((clamp01 (v) - 0.5f) * 200.0f);
    return p == 0 ? std::string ("C") : (p < 0 ? "L" + std::to_string (-p) : "R" + std::to_string (p));
}

std::string displayAscii (const std::string& utf8, int width)
{
    // U+00C0…U+00FF without their accents
    static const char latin[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    std::string out;
    for (std::size_t i = 0; i < utf8.size() && (int) out.size() < width;)
    {
        const auto c = (unsigned char) utf8[i];
        std::uint32_t cp = c;
        std::size_t len = 1;
        if (c >= 0xF0) { cp = c & 0x07u; len = 4; }
        else if (c >= 0xE0) { cp = c & 0x0Fu; len = 3; }
        else if (c >= 0xC0) { cp = c & 0x1Fu; len = 2; }
        else if (c >= 0x80) { ++i; continue; } // (a stray continuation byte)
        for (std::size_t k = 1; k < len && i + k < utf8.size(); ++k)
            cp = (cp << 6) | ((unsigned char) utf8[i + k] & 0x3Fu);
        i += len;
        if (cp >= 0x20 && cp < 0x7F)
            out.push_back ((char) cp);
        else if (cp >= 0xC0 && cp <= 0xFF)
            out.push_back (latin[cp - 0xC0]);
        else if (cp >= 0x20)
            out.push_back ('?');
    }
    out.resize ((std::size_t) std::max (0, width), ' ');
    return out;
}

// --- Session --------------------------------------------------------------------------------------------------------
Session::Session (std::shared_ptr<const Profile> profile, int unitOffset)
    : prof (std::move (profile)), offset (unitOffset)
{
    for (const auto& b : prof->bindings)
        pickups.emplace_back ((std::size_t) std::max (1, b.message.count));
    for (const auto& f : prof->feedback)
        sent.emplace_back ((std::size_t) std::max (1, f.message.count), -1);
    if (prof->padsBy == "akai-fire")
    {
        pads = std::make_unique<fire::FirePads>();
        keys = pads->keys();
    }
    else if (std::any_of (prof->bindings.begin(), prof->bindings.end(), [] (const Binding& b) { return b.action == Action::padNote; }))
        keys = std::make_shared<PadKeys>();
}

// Which of the device's notes plays what now: the first line that acts on it, as input() takes it.
void Session::publishKeys (const Shared& shared)
{
    const std::array<int, 3> now { shared.layer, shared.pads, shared.shift ? 1 : 0 };
    if (keys == nullptr || pads != nullptr || now == std::exchange (keysFor, now))
        return;
    for (int c = 0; c < 16; ++c)
        for (int n = 0; n < 128; ++n)
        {
            auto what = PadKeys::none;
            for (const auto& b : prof->bindings)
                if (const auto e = b.message.element (MessageKind::note, c, n);
                    e >= 0 && (b.layer < 0 || b.layer == shared.layer) && (b.pads < 0 || b.pads == shared.pads) && (! b.shift || shared.shift))
                {
                    if (b.action == Action::padNote && b.value < 0)
                        what = std::clamp (b.key + e, 0, 127);
                    break;
                }
            keys->set (c, n, what);
        }
}

Session::~Session() = default;

void Session::deviceBack (Surface& surface, Shared& shared)
{
    releaseHeld (surface, shared); // (the release of what was held when it was pulled out never comes)
    if (keys != nullptr)
        keys->open();
    sendAgain();
}

void Session::sendAgain() noexcept
{
    for (auto& line : sent)
        std::fill (line.begin(), line.end(), -1);
    shown.clear();
    if (pads != nullptr)
        pads->begin();
}

int Session::mixerTrack (int strip, const Surface& surface, const Shared& shared) const noexcept
{
    const auto t = strip == selectedStrip ? surface.selectedMixerTrack() : 1 + shared.mixerBank + offset + strip;
    return t >= 0 && t < surface.mixerTracks() ? t : -1;
}

int Session::channelIndex (int strip, const Surface& surface, const Shared& shared) const noexcept
{
    const auto c = strip == selectedStrip ? surface.selectedChannel() : shared.channelBank + offset + strip;
    return c >= 0 && c < surface.channels() ? c : -1;
}

int Session::paramIndex (int strip, const Surface& surface, const Shared& shared) const noexcept
{
    if (strip < 0)
        return -1;
    const auto i = shared.page * prof->strips + offset + strip;
    return i < surface.pluginParams() ? i : -1;
}

void Session::targetsMoved() noexcept
{
    for (auto& line : pickups)
        for (auto& s : line)
        {
            s.caught = false;
            s.lastSet = -1.0f;
        }
}

namespace
{
constexpr std::uint8_t deviceInquiry[] = { 0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7 }; // (MIDI 1.0: Universal Device Inquiry, all devices)
constexpr int askAgainTicks = 60, askAtMost = 3;
} // namespace

void Session::open (const Surface& surface, const Shared& shared, const Send& send)
{
    publishKeys (shared);
    if (! prof->identity.empty())
    {
        answer = Answer::waiting;
        asked = 1;
        ticks = 0;
        send (deviceInquiry, sizeof (deviceInquiry));
        if (prof->answerNeeded)
            return; // (nothing else before the answer; what it sends is understood meanwhile)
    }
    // Without `answer = needed` (APC Key 25 mk2, Launchkey MK3) the lights start by the port's name alone, and a wrong answer stops
    // them (identityReply): the makers' documents don't say which of a device's ports answers, so waiting could leave a real
    // one dark for good. The question itself goes only to a port whose name fits a profile, or whose profile the user chose.
    begin (surface, shared, send);
}

bool Session::identityReply (const std::uint8_t* bytes, std::size_t size, const Surface& surface, const Shared& shared, const Send& send)
{
    if (bytes == nullptr || size < 7 || bytes[0] != 0xF0 || bytes[1] != 0x7E || bytes[3] != 0x06 || bytes[4] != 0x02)
        return false;
    if (prof->identity.empty())
        return true;
    const auto& id = prof->identity;
    const auto fits = size >= 5 + id.size() + 1 && std::equal (id.begin(), id.end(), bytes + 5);
    answer = fits ? Answer::right : Answer::wrong;
    if (! fits)
        opened = false; // (another device behind the name: no light and no text any more)
    else if (! opened)
        begin (surface, shared, send);
    return true;
}

void Session::letGo (const Held& h, Surface& surface)
{
    if (h.key >= 0)
        surface.playNote (h.key, 0.0f, false);
    if (h.track >= 0)
        surface.launchClip (h.track, h.scene, false);
}

void Session::releaseHeld (Surface& surface, Shared& shared)
{
    for (const auto& [control, h] : held)
        letGo (h, surface);
    held.clear();
    if (pads != nullptr)
        pads->letGo (surface);
    else if (keys != nullptr)
        keys->close ([&surface] (int key) { surface.playNote (key, 0.0f, false); });
    shared.shift = false;
}

void Session::begin (const Surface& surface, const Shared& shared, const Send& send)
{
    for (const auto& m : prof->init)
        send (m.data(), m.size());
    sendAgain();
    touched.reset();
    masterTouched = false;
    opened = true;
    refresh (surface, shared, send);
}

void Session::close (const Send& send)
{
    answer = Answer::none;
    if (! opened)
        return;
    if (pads != nullptr)
        pads->close (send);
    for (std::size_t i = 0; i < prof->feedback.size(); ++i)
    {
        const auto& f = prof->feedback[i];
        if (f.message.kind == MessageKind::bend)
            continue; // (a motor fader stays where it is)
        const auto rest = isLed (f.what) ? f.off : 0;
        for (int e = 0; e < f.message.count; ++e)
            if (sent[i][(std::size_t) e] >= 0 && sent[i][(std::size_t) e] != rest)
                sendValue (f, e, rest, send);
    }
    // the display: blank what was written
    if (! prof->display.write.empty())
    {
        const auto& d = prof->display;
        for (const auto& [place, text] : shown)
        {
            const std::string blank (text.size(), ' ');
            if (text == blank)
                continue;
            std::vector<std::uint8_t> bytes;
            for (const auto token : d.write)
                switch (token)
                {
                    case Display::pos: bytes.push_back ((std::uint8_t) ((place.first * d.cells * d.width + place.second * d.width) & 0x7F)); break;
                    case Display::row: bytes.push_back ((std::uint8_t) (place.first & 0x7F)); break;
                    case Display::cell: bytes.push_back ((std::uint8_t) (place.second & 0x7F)); break;
                    case Display::text: bytes.insert (bytes.end(), blank.begin(), blank.end()); break;
                    default: bytes.push_back ((std::uint8_t) token); break;
                }
            send (bytes.data(), bytes.size());
        }
    }
    for (const auto& m : prof->exit)
        send (m.data(), m.size());
    for (auto& line : sent)
        std::fill (line.begin(), line.end(), -1);
    shown.clear();
    opened = false;
}

bool Session::input (const std::uint8_t* bytes, std::size_t size, Surface& surface, Shared& shared, bool played)
{
    if (bytes == nullptr || size < 2)
        return false;
    const auto ch = bytes[0] & 0x0F;
    auto kind = MessageKind::note;
    auto num = bytes[1] & 0x7F;
    auto value = size > 2 ? bytes[2] & 0x7F : 0;
    auto is14 = false;
    switch (bytes[0] & 0xF0)
    {
        case 0x80: value = 0; break;
        case 0x90: break;
        case 0xB0: kind = MessageKind::cc; break;
        case 0xE0:
            if (size < 3)
                return false;
            kind = MessageKind::bend;
            value = (bytes[1] & 0x7F) | ((bytes[2] & 0x7F) << 7);
            num = 0;
            is14 = true;
            break;
        default: return false;
    }
    if (kind == MessageKind::cc && surface.linkedByHand (num, ch))
        return false; // the user's own link comes first
    if (pads != nullptr && kind != MessageKind::bend)
    {
        if (std::none_of (prof->bindings.begin(), prof->bindings.end(), [&] (const Binding& b) { return b.message.element (kind, ch, num) >= 0; }))
            return false;
        pads->input (bytes, size, surface, played);
        return true;
    }

    // what a press began ends with its release, also when the bank or the pads' use changed meanwhile
    const auto control = ((int) kind << 16) | (ch << 8) | num;
    if (const auto it = held.find (control); it != held.end() && ! is14)
    {
        const auto was = it->second;
        held.erase (it);
        letGo (was, surface);
        if (value == 0)
            return true;
    }
    if (played)
        return true; // (it sounds already)

    auto known = false;
    for (std::size_t i = 0; i < prof->bindings.size(); ++i)
    {
        const auto& b = prof->bindings[i];
        const auto e = b.message.element (kind, ch, num);
        if (e < 0)
            continue;
        known = true;
        if ((b.layer >= 0 && b.layer != shared.layer) || (b.value >= 0 && b.value != value)
            || (b.pads >= 0 && b.pads != shared.pads) || (b.shift && ! shared.shift))
            continue;
        const auto before = shared;
        auto& state = pickups[i][(std::size_t) e];

        // continuous targets: the value now and how to set it
        auto current = -1.0f;
        std::function<void (float)> set;
        const auto strip = b.strip == selectedStrip ? selectedStrip : b.strip + e;
        switch (b.action)
        {
            case Action::mixerVolume: case Action::mixerPan:
                if (const auto t = mixerTrack (strip, surface, shared); t >= 0)
                {
                    const auto p = b.action == Action::mixerVolume ? Param::volume : Param::pan;
                    current = surface.mixerValue (t, p);
                    set = [&surface, t, p] (float v) { surface.setMixerValue (t, p, v); };
                }
                break;
            case Action::masterVolume:
                if (surface.mixerTracks() > 0)
                {
                    current = surface.mixerValue (0, Param::volume);
                    set = [&surface] (float v) { surface.setMixerValue (0, Param::volume, v); };
                }
                break;
            case Action::channelVolume: case Action::channelPan:
                if (const auto c = channelIndex (strip, surface, shared); c >= 0)
                {
                    const auto p = b.action == Action::channelVolume ? Param::volume : Param::pan;
                    current = surface.channelValue (c, p);
                    set = [&surface, c, p] (float v) { surface.setChannelValue (c, p, v); };
                }
                break;
            case Action::pluginParam:
                if (const auto p = paramIndex (strip, surface, shared); p >= 0)
                {
                    current = surface.pluginParam (p);
                    set = [&surface, p] (float v) { surface.setPluginParam (p, v); };
                }
                break;
            default: break;
        }

        auto delta = 0;
        switch (b.mode)
        {
            case ValueMode::absolute: break;
            case ValueMode::relativeSign: delta = (value & 0x40) != 0 ? -(value & 0x3F) : (value & 0x3F); break;
            case ValueMode::relativeTwos: delta = (value & 0x7F) < 64 ? (value & 0x7F) : (value & 0x7F) - 128; break;
            case ValueMode::relativeOffset: delta = (value & 0x7F) - 64; break;
        }
        const auto pressed = value > 0;

        if (set)
        {
            if (b.mode != ValueMode::absolute)
            {
                if (delta != 0)
                    set (clamp01 (current + (float) delta * b.step));
            }
            else
            {
                const auto v = is14 ? (float) value / 16383.0f : (float) value / 127.0f;
                if (! b.pickup || prefs::pickupUpdate (state, current, v))
                    set (v);
            }
            return true;
        }

        switch (b.action)
        {
            case Action::command:
                if (pressed)
                    surface.command ((Command) b.arg);
                break;
            case Action::jog:
                if (delta != 0)
                    surface.jog (delta);
                break;
            case Action::mixerMute: case Action::mixerSolo: case Action::mixerArm:
                if (const auto t = mixerTrack (strip, surface, shared); t >= 0 && pressed)
                {
                    const auto s = b.action == Action::mixerMute ? Switch::mute : b.action == Action::mixerSolo ? Switch::solo : Switch::arm;
                    surface.setMixerSwitch (t, s, ! surface.mixerSwitch (t, s));
                }
                break;
            case Action::mixerSelect:
                if (const auto t = mixerTrack (strip, surface, shared); t >= 0 && pressed)
                    surface.selectMixerTrack (t);
                break;
            case Action::mixerTouch:
                if (strip >= 0 && strip < (int) touched.size())
                {
                    touched.set ((std::size_t) strip, pressed);
                    if (! pressed)
                        invalidateMotor (Feedback::mixerVolume, strip); // the motor goes to LYNX's value on release
                }
                break;
            case Action::masterTouch:
                masterTouched = pressed;
                if (! pressed)
                    invalidateMotor (Feedback::masterVolume, 0);
                break;
            case Action::mixerBankLeft: case Action::mixerStripLeft:
                if (pressed)
                    shared.mixerBank = std::max (0, shared.mixerBank - (b.action == Action::mixerBankLeft ? shared.strips : 1));
                break;
            case Action::mixerBankRight: case Action::mixerStripRight:
                if (const auto next = shared.mixerBank + (b.action == Action::mixerBankRight ? shared.strips : 1);
                    pressed && next < surface.mixerTracks() - 1)
                    shared.mixerBank = next;
                break;
            case Action::channelMute:
                if (const auto c = channelIndex (strip, surface, shared); c >= 0 && pressed)
                    surface.setChannelMuted (c, ! surface.channelMuted (c));
                break;
            case Action::channelSelect:
                if (const auto c = channelIndex (strip, surface, shared); c >= 0 && pressed)
                    surface.selectChannel (c);
                break;
            case Action::channelBankLeft:
                if (pressed)
                    shared.channelBank = std::max (0, shared.channelBank - shared.strips);
                break;
            case Action::channelBankRight:
                if (pressed && shared.channelBank + shared.strips < surface.channels())
                    shared.channelBank += shared.strips;
                break;
            case Action::channelPrevious: case Action::channelNext:
                if (pressed && surface.channels() > 0)
                    surface.selectChannel (std::clamp (surface.selectedChannel() + (b.action == Action::channelNext ? 1 : -1), 0, surface.channels() - 1));
                break;
            case Action::pluginPageLeft:
                if (pressed)
                    shared.page = std::max (0, shared.page - 1);
                break;
            case Action::pluginPageRight:
                if (pressed && (shared.page + 1) * prof->strips < surface.pluginParams())
                    ++shared.page;
                break;
            case Action::padNote:
                // (only when the MIDI thread did not play it: the pads' use changed just before; its release ended above)
                if (pressed)
                {
                    surface.playNote (std::clamp (b.key + e, 0, 127), (float) value / 127.0f, true);
                    held[control] = { std::clamp (b.key + e, 0, 127) };
                }
                break;
            case Action::padStep:
                if (const auto index = b.strip + e; pressed && index >= 0 && index < surface.steps())
                    surface.setStep (index, ! surface.step (index));
                break;
            case Action::layer:
                if (pressed)
                    shared.layer = b.arg;
                break;
            case Action::clipLaunch:
                if (const auto t = shared.clipTrack + offset + strip, row = shared.clipScene + b.scene;
                    pressed && t < surface.clipTracks() && row < surface.clipScenes())
                {
                    surface.launchClip (t, row, true);
                    held[control] = { -1, t, row };
                }
                break;
            case Action::clipStop:
                if (const auto t = shared.clipTrack + offset + strip; pressed && t < surface.clipTracks())
                    surface.stopClipTrack (t);
                break;
            case Action::sceneLaunch:
                if (const auto row = shared.clipScene + strip; pressed && row < surface.clipScenes())
                    surface.launchScene (row);
                break;
            case Action::clipLeft: case Action::clipBankLeft:
                if (pressed)
                    shared.clipTrack = std::max (0, shared.clipTrack - (b.action == Action::clipLeft ? 1 : shared.strips));
                break;
            case Action::clipRight: case Action::clipBankRight:
                if (const auto next = shared.clipTrack + (b.action == Action::clipRight ? 1 : shared.strips); pressed && next < surface.clipTracks())
                    shared.clipTrack = next;
                break;
            case Action::clipUp: case Action::clipBankUp:
                if (pressed)
                    shared.clipScene = std::max (0, shared.clipScene - (b.action == Action::clipUp ? 1 : shared.sceneRows));
                break;
            case Action::clipDown: case Action::clipBankDown:
                if (const auto next = shared.clipScene + (b.action == Action::clipDown ? 1 : shared.sceneRows); pressed && next < surface.clipScenes())
                    shared.clipScene = next;
                break;
            case Action::pads:
                if (pressed)
                    shared.pads = b.arg;
                break;
            case Action::padsNext:
                if (pressed && ! prof->pads.empty())
                    shared.pads = (shared.pads + 1) % (int) prof->pads.size();
                break;
            case Action::shift:
                shared.shift = pressed;
                break;
            default: break;
        }
        if (! before.sameTargets (shared))
            targetsMoved();
        publishKeys (shared);
        return true;
    }
    return known; // (a line of another layer: taken, nothing to do)
}

void Session::invalidateMotor (Feedback what, int strip) noexcept
{
    for (std::size_t i = 0; i < prof->feedback.size(); ++i)
    {
        const auto& f = prof->feedback[i];
        if (f.what != what)
            continue;
        const auto e = what == Feedback::masterVolume ? 0 : strip - f.strip;
        if (e >= 0 && e < f.message.count)
            sent[i][(std::size_t) e] = -1;
    }
}

int Session::feedbackValue (const FeedbackLine& f, int element, const Surface& surface, const Shared& shared) const
{
    const auto strip = f.strip == selectedStrip ? selectedStrip : f.strip + element;
    auto led = [&f] (bool on) { return on ? f.on : f.off; };
    auto value = -1.0f; // a position 0…1 (−1: nothing there)
    switch (f.what)
    {
        case Feedback::command: return led (surface.lit ((Command) f.arg));
        case Feedback::layer: return led (shared.layer == f.arg);
        case Feedback::pads: return led (shared.pads == f.arg);
        case Feedback::clipState:
        {
            const auto t = shared.clipTrack + offset + strip, row = shared.clipScene + f.scene;
            const auto state = t < surface.clipTracks() && row < surface.clipScenes() ? surface.clipState (t, row) : ClipState::empty;
            const auto& c = f.colours[(int) state];
            return (c.value >= 0 ? c.value : led (state != ClipState::empty)) | (c.channel + 1) << 8; // (sendValue takes it apart)
        }
        case Feedback::clipStop:
        {
            const auto t = shared.clipTrack + offset + strip;
            return led (t < surface.clipTracks() && surface.clipTrackPlays (t));
        }
        case Feedback::sceneLaunch: // lit while a clip of the bank plays in that row
        {
            const auto row = shared.clipScene + strip;
            auto plays = false;
            if (row < surface.clipScenes())
                for (int t = shared.clipTrack; t < std::min (shared.clipTrack + shared.strips, surface.clipTracks()) && ! plays; ++t)
                    plays = surface.clipState (t, row) == ClipState::playing;
            return led (plays);
        }
        case Feedback::mixerMute: case Feedback::mixerSolo: case Feedback::mixerArm:
        {
            const auto t = mixerTrack (strip, surface, shared);
            const auto s = f.what == Feedback::mixerMute ? Switch::mute : f.what == Feedback::mixerSolo ? Switch::solo : Switch::arm;
            return led (t >= 0 && surface.mixerSwitch (t, s));
        }
        case Feedback::mixerSelect:
        {
            const auto t = mixerTrack (strip, surface, shared);
            return led (t >= 0 && t == surface.selectedMixerTrack());
        }
        case Feedback::channelMute:
        {
            const auto c = channelIndex (strip, surface, shared);
            return led (c >= 0 && surface.channelMuted (c));
        }
        case Feedback::channelSelect:
        {
            const auto c = channelIndex (strip, surface, shared);
            return led (c >= 0 && c == surface.selectedChannel());
        }
        case Feedback::padStep:
        {
            const auto index = f.strip + element;
            return led (index >= 0 && index < surface.steps() && surface.step (index));
        }
        case Feedback::mixerVolume: case Feedback::mixerPan:
            if (const auto t = mixerTrack (strip, surface, shared); t >= 0)
                value = surface.mixerValue (t, f.what == Feedback::mixerVolume ? Param::volume : Param::pan);
            break;
        case Feedback::masterVolume:
            if (surface.mixerTracks() > 0)
                value = surface.mixerValue (0, Param::volume);
            break;
        case Feedback::channelVolume: case Feedback::channelPan:
            if (const auto c = channelIndex (strip, surface, shared); c >= 0)
                value = surface.channelValue (c, f.what == Feedback::channelVolume ? Param::volume : Param::pan);
            break;
        case Feedback::pluginParam:
            if (const auto p = paramIndex (strip, surface, shared); p >= 0)
                value = surface.pluginParam (p);
            break;
    }

    if (isRing (f.encoding))
    {
        if (value < 0.0f)
            return 0; // ring off
        const auto v = clamp01 (value);
        switch (f.encoding)
        {
            case Encoding::ringDot: return 1 + (int) std::lround (v * 10.0f);
            case Encoding::ringPan: return 0x10 | (1 + (int) std::lround (v * 10.0f));
            case Encoding::ringWrap: return 0x20 | (1 + (int) std::lround (v * 10.0f));
            case Encoding::ringSpread: return 0x30 | (1 + (int) std::lround (v * 5.0f));
            case Encoding::plain: break;
        }
    }
    const auto v = clamp01 (std::max (0.0f, value));
    if (f.message.kind == MessageKind::bend)
        return (int) std::lround (v * 1023.0f) << 4; // 10 bits, as motor faders resolve
    return (int) std::lround (v * 127.0f);
}

void Session::sendValue (const FeedbackLine& f, int element, int value, const Send& send) const
{
    const auto& m = f.message;
    auto ch = (std::uint8_t) ((m.channelRange ? m.channel + element : m.channel) & 0x0F);
    const auto num = (std::uint8_t) ((m.channelRange ? m.number : m.number + element) & 0x7F);
    if (f.what == Feedback::clipState && m.kind != MessageKind::bend)
    {
        if (const auto own = value >> 8; own > 0)
            ch = (std::uint8_t) (own - 1);
        value &= 0x7F;
    }
    std::uint8_t bytes[3] {};
    switch (m.kind)
    {
        case MessageKind::note: bytes[0] = (std::uint8_t) (0x90 | ch); bytes[1] = num; bytes[2] = (std::uint8_t) (value & 0x7F); break;
        case MessageKind::cc: bytes[0] = (std::uint8_t) (0xB0 | ch); bytes[1] = num; bytes[2] = (std::uint8_t) (value & 0x7F); break;
        case MessageKind::bend:
            bytes[0] = (std::uint8_t) (0xE0 | ch);
            bytes[1] = (std::uint8_t) (value & 0x7F);
            bytes[2] = (std::uint8_t) ((value >> 7) & 0x7F);
            break;
    }
    send (bytes, 3);
}

std::string Session::displayText (const DisplayRow& row, int cell, const Surface& surface, const Shared& shared) const
{
    switch (row.what)
    {
        case DisplayText::mixerName: case DisplayText::mixerVolume: case DisplayText::mixerPan:
        {
            const auto t = mixerTrack (cell, surface, shared);
            if (t < 0)
                return {};
            return row.what == DisplayText::mixerName ? surface.mixerName (t)
                 : row.what == DisplayText::mixerVolume ? volumeText (surface.mixerValue (t, Param::volume)) : panText (surface.mixerValue (t, Param::pan));
        }
        case DisplayText::channelName: case DisplayText::channelVolume: case DisplayText::channelPan:
        {
            const auto c = channelIndex (cell, surface, shared);
            if (c < 0)
                return {};
            return row.what == DisplayText::channelName ? surface.channelName (c)
                 : row.what == DisplayText::channelVolume ? volumeText (surface.channelValue (c, Param::volume)) : panText (surface.channelValue (c, Param::pan));
        }
        case DisplayText::pluginParamName: case DisplayText::pluginParamValue:
        {
            const auto p = paramIndex (cell, surface, shared);
            if (p < 0)
                return {};
            return row.what == DisplayText::pluginParamName ? surface.pluginParamName (p) : volumeText (surface.pluginParam (p));
        }
        case DisplayText::selectedMixerName:
        {
            const auto t = surface.selectedMixerTrack();
            return t >= 0 && t < surface.mixerTracks() ? surface.mixerName (t) : std::string();
        }
        case DisplayText::selectedChannelName:
        {
            const auto c = surface.selectedChannel();
            return c >= 0 && c < surface.channels() ? surface.channelName (c) : std::string();
        }
        case DisplayText::pluginName: return surface.pluginName();
        case DisplayText::layerName: return shared.layer >= 0 && shared.layer < (int) prof->layers.size() ? prof->layers[(std::size_t) shared.layer] : std::string();
        case DisplayText::text: return row.text;
    }
    return {};
}

bool Session::shownByAnother (const FeedbackLine& f, int element, const Shared& shared) const noexcept
{
    const auto& m = f.message;
    const auto ch = m.channelRange ? m.channel + element : m.channel, num = m.channelRange ? m.number : m.number + element;
    return std::any_of (prof->feedback.begin(), prof->feedback.end(), [&] (const FeedbackLine& o) {
        return (o.layer < 0 || o.layer == shared.layer) && (o.pads < 0 || o.pads == shared.pads) && o.message.element (m.kind, ch, num) >= 0;
    });
}

void Session::refresh (const Surface& surface, const Shared& shared, const Send& send, bool busy)
{
    publishKeys (shared); // (another device of the group may have changed the layer)
    if (answer == Answer::waiting && asked < askAtMost && ++ticks >= askAgainTicks) // (a device that was still starting)
    {
        ticks = 0;
        ++asked;
        send (deviceInquiry, sizeof (deviceInquiry));
    }
    if (! opened)
        return;
    if (pads != nullptr)
        pads->refresh (surface, send, busy, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now().time_since_epoch()).count());
    for (std::size_t i = 0; i < prof->feedback.size(); ++i)
    {
        const auto& f = prof->feedback[i];
        if ((f.layer >= 0 && f.layer != shared.layer) || (f.pads >= 0 && f.pads != shared.pads))
        {
            // a light no line in use speaks for goes out; the rest is sent again when its layer comes back
            for (int e = 0; e < f.message.count; ++e)
                if (auto& was = sent[i][(std::size_t) e]; std::exchange (was, -1) >= 0 && isLed (f.what) && ! shownByAnother (f, e, shared))
                    sendValue (f, e, f.off, send);
            continue;
        }
        for (int e = 0; e < f.message.count; ++e)
        {
            if (f.what == Feedback::mixerVolume && f.strip + e >= 0 && f.strip + e < (int) touched.size() && touched.test ((std::size_t) (f.strip + e)))
                continue; // a held fader is the user's
            if (f.what == Feedback::masterVolume && masterTouched)
                continue;
            const auto v = feedbackValue (f, e, surface, shared);
            if (v == sent[i][(std::size_t) e])
                continue;
            sent[i][(std::size_t) e] = v;
            sendValue (f, e, v, send);
        }
    }

    const auto& d = prof->display;
    if (d.write.empty())
        return;
    for (const auto& row : d.rows)
    {
        if (row.layer >= 0 && row.layer != shared.layer)
            continue;
        const auto perCell = row.what <= DisplayText::pluginParamValue;
        const auto cells = perCell ? d.cells : 1;
        const auto width = perCell ? d.width : d.width * d.cells;
        for (int c = 0; c < cells; ++c)
        {
            // (cells side by side keep a gap between their texts)
            auto text = perCell && d.cells > 1 ? displayAscii (displayText (row, c, surface, shared), width - 1) + " "
                                               : displayAscii (displayText (row, c, surface, shared), width);
            auto& last = shown[{ row.row, perCell ? c : 0 }];
            if (! perCell) // a whole row over cells drawn before: forget them
                for (int k = 1; k < d.cells; ++k)
                    shown.erase ({ row.row, k });
            if (text == last)
                continue;
            last = text;
            std::vector<std::uint8_t> bytes;
            for (const auto token : d.write)
                switch (token)
                {
                    case Display::pos: bytes.push_back ((std::uint8_t) ((row.row * d.cells * d.width + c * d.width) & 0x7F)); break;
                    case Display::row: bytes.push_back ((std::uint8_t) (row.row & 0x7F)); break;
                    case Display::cell: bytes.push_back ((std::uint8_t) (c & 0x7F)); break;
                    case Display::text: bytes.insert (bytes.end(), text.begin(), text.end()); break;
                    default: bytes.push_back ((std::uint8_t) token); break;
                }
            send (bytes.data(), bytes.size());
        }
    }
}

// --- MIDI Machine Control ----------------------------------------------------------------------------------------------
// (MIDI 1.0 Recommended Practice RP-013: 01 stop, 02 play, 03 deferred play, 04 fast forward, 05 rewind, 06 record strobe,
// 07 record exit, 09 pause; 40h-77h carry a count and that many bytes, 44h 06 01 hr mn sc fr ff = locate to a time)
int mmcCommands (const std::uint8_t* bytes, std::size_t size, MmcCommand (&out)[maxMmcCommands]) noexcept
{
    if (bytes == nullptr || size < 6 || bytes[0] != 0xF0 || bytes[1] != 0x7F || bytes[3] != 0x06 || (bytes[2] != mmcAll && bytes[2] != mmcNumber))
        return 0;
    auto n = 0;
    for (std::size_t i = 4; i < size && bytes[i] != 0xF7 && n < maxMmcCommands; ++i)
    {
        const auto code = bytes[i];
        if ((code >= 0x01 && code <= 0x07) || code == 0x09)
            out[n++] = { code, 0.0 };
        else if (code >= 0x40 && code <= 0x77 && i + 1 < size)
        {
            const std::size_t count = bytes[i + 1];
            if (code == 0x44 && count >= 6 && i + 2 + count < size && bytes[i + 2] == 0x01)
            {
                const auto* t = bytes + i + 3;
                constexpr midisync::SyncType rates[] { midisync::SyncType::mtc24, midisync::SyncType::mtc25, midisync::SyncType::mtc2997Drop, midisync::SyncType::mtc30 };
                const auto rate = midisync::mtcRate (rates[(t[0] >> 5) & 3]);
                const auto frame = midisync::timecodeToFrame ({ t[0] & 0x1F, t[1] & 0x3F, t[2] & 0x3F, t[3] & 0x1F }, rate);
                const auto part = (t[3] & 0x20) != 0 ? 0 : t[4] & 0x7F; // (that bit: a status byte instead of hundredths of a frame)
                out[n++] = { code, ((double) std::max<std::int64_t> (0, frame) + (part < 100 ? part / 100.0 : 0.0)) / rate.fps };
            }
            i += 1 + count;
        }
    }
    return n;
}

bool PressGuard::acts (Command c, int source, double nowMs, bool wanted)
{
    if (c >= Command::count)
        return wanted;
    auto& l = last[(std::size_t) c];
    const auto recent = nowMs - l.at >= 0.0 && nowMs - l.at < window;
    if (recent && l.source != source)
        if (auto& again = l.again[source]; again < l.presses)
        {
            ++again;
            return false;
        }
    if (! wanted)
        return false;
    if (! recent || l.source != source)
    {
        l.presses = 0;
        l.again.clear();
    }
    l.at = nowMs;
    l.source = source;
    ++l.presses;
    return true;
}

void runMmc (const MmcCommand& command, Surface& surface, PressGuard& guard, int source, double nowMs)
{
    const auto press = [&] (Command c, bool wanted) {
        if (guard.acts (c, source, nowMs, wanted))
            surface.command (c);
    };
    const auto playing = surface.lit (Command::play), recording = surface.lit (Command::record);
    switch (command.code)
    {
        case 0x01: press (Command::stop, surface.busy()); break;
        case 0x02: case 0x03: press (Command::play, ! surface.busy()); break; // (counting in: it is about to play)
        case 0x04: press (Command::forward, true); break;
        case 0x05: press (Command::rewind, true); break;
        case 0x06: press (Command::record, ! recording); break;
        case 0x07: press (Command::record, recording); break;
        case 0x09: press (Command::play, playing); break;
        case 0x44: surface.locate (command.seconds); break;
        default: break;
    }
}

// --- Hub ------------------------------------------------------------------------------------------------------------
namespace
{
std::string groupKey (const Hub::Device& d) { return d.profile->group.empty() ? std::string ("\x01") + d.input : d.profile->group; }
} // namespace

void Hub::configure (const std::vector<Device>& devices, Surface& surface, const DeviceSend& send)
{
    // the wanted sessions: each unit's offset within its group
    struct Wanted
    {
        Device device;
        std::string group;
        int offset = 0;
    };
    std::vector<Wanted> wanted;
    std::map<std::string, int> totals;
    for (const auto& d : devices)
    {
        if (d.profile == nullptr || d.input.empty())
            continue;
        if (std::any_of (wanted.begin(), wanted.end(), [&] (const Wanted& w) { return w.device.input == d.input; }))
            continue;
        const auto key = groupKey (d);
        wanted.push_back ({ d, key, totals[key] });
        totals[key] += d.profile->strips;
    }

    auto sendTo = [&send] (const std::string& input) {
        return Send ([&send, input] (const std::uint8_t* bytes, std::size_t size) {
            if (send)
                send (input, bytes, size);
        });
    };

    std::vector<Entry> next;
    std::vector<std::size_t> fresh;
    for (auto& w : wanted)
    {
        const auto old = std::find_if (entries.begin(), entries.end(), [&] (const Entry& e) {
            return e.session != nullptr && e.input == w.device.input && e.group == w.group && &e.session->profile() == w.device.profile.get()
                   && e.session->unitOffset() == w.offset;
        });
        if (old != entries.end())
            next.push_back (std::move (*old));
        else
        {
            fresh.push_back (next.size());
            next.push_back ({ w.device.input, w.group, std::make_unique<Session> (w.device.profile, w.offset) });
        }
    }
    for (auto& e : entries) // the ones that go
        if (e.session != nullptr)
        {
            e.session->releaseHeld (surface, groups[e.group]);
            e.session->close (sendTo (e.input));
        }
    entries = std::move (next);

    for (auto it = groups.begin(); it != groups.end();)
        it = totals.count (it->first) != 0 ? std::next (it) : groups.erase (it);
    for (const auto& [key, strips] : totals)
    {
        auto& shared = groups[key];
        shared.strips = strips;
        shared.sceneRows = 1;
        for (const auto& w : wanted)
            if (w.group == key)
                shared.sceneRows = std::max (shared.sceneRows, w.device.profile->sceneRows);
    }
    for (const auto i : fresh)
        entries[i].session->open (surface, groups[entries[i].group], sendTo (entries[i].input));
}

void Hub::identityReply (const std::string& device, const std::uint8_t* bytes, std::size_t size, const Surface& surface, const DeviceSend& send)
{
    for (auto& e : entries)
        if (e.input == device)
            e.session->identityReply (bytes, size, surface, groups[e.group], [&] (const std::uint8_t* b, std::size_t n) {
                if (send)
                    send (e.input, b, n);
            });
}

void Hub::closeAll (const DeviceSend& send, Surface* surface)
{
    if (surface != nullptr)
        for (auto& e : entries)
            e.session->releaseHeld (*surface, groups[e.group]);
    for (auto& e : entries)
        e.session->close ([&] (const std::uint8_t* bytes, std::size_t size) {
            if (send)
                send (e.input, bytes, size);
        });
    entries.clear();
    groups.clear();
}

bool Hub::has (const std::string& input) const noexcept { return session (input) != nullptr; }

const Session* Hub::session (const std::string& input) const noexcept
{
    for (const auto& e : entries)
        if (e.input == input)
            return e.session.get();
    return nullptr;
}

const Shared* Hub::shared (const std::string& group) const noexcept
{
    const auto it = groups.find (group);
    return it != groups.end() ? &it->second : nullptr;
}

bool Hub::input (const std::string& device, const std::uint8_t* bytes, std::size_t size, Surface& surface, bool played)
{
    for (auto& e : entries)
        if (e.input == device)
        {
            auto& shared = groups[e.group];
            const auto before = shared;
            const auto handled = e.session->input (bytes, size, surface, shared, played);
            if (! before.sameTargets (shared))
                for (auto& other : entries)
                    if (other.group == e.group)
                        other.session->targetsMoved();
            return handled;
        }
    return false;
}

void Hub::deviceBack (const std::string& input, Surface& surface)
{
    for (auto& e : entries)
        if (e.input == input)
            e.session->deviceBack (surface, groups[e.group]);
}

void Hub::refresh (const Surface& surface, const DeviceSend& send, const DeviceBusy& busy)
{
    for (auto& e : entries)
        e.session->refresh (surface, groups[e.group], [&] (const std::uint8_t* bytes, std::size_t size) {
            if (send)
                send (e.input, bytes, size);
        }, busy && busy (e.input));
}
} // namespace lynx::controller
