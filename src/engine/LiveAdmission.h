#pragma once

// Round 190xf (the rest of W6-I-1): what a live-session peer may send before it is let in — and what a peer with a
// forward-secret channel may still send outside it, and what the relay's own text frames may look like. Checked on the
// bytes, before any JSON is read (engine/LiveSessions.cpp handleFrame / handleEvent). Header-only (the unit tests use it).

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "engine/RemoteJsonLimits.h"

namespace lynx::liveadmission
{
constexpr std::size_t controlBytes = 4096; // a hello / seek / resume / bye / kx / host / back / deny is far below this
constexpr std::size_t controlNesting = 8;
constexpr std::size_t relayNesting = 4;    // welcome / join / leave / pong / peers are flat

// The opened plain text of a frame from a peer not let in may be read: one 'J' message, small, canonical UTF-8 and
// shallow (no gzip 'Z', no media 'M' / 'F', nothing else)
inline bool controlShape (const std::uint8_t* plain, std::size_t size) noexcept
{
    if (plain == nullptr || size < 3 || plain[0] != 'J' || size - 1 > controlBytes)
        return false;
    return remote_json::withinNestingLimit (std::string_view ((const char*) plain + 1, size - 1), controlNesting);
}

// The kinds of message such a peer may send: to the host, a knock (hello), a returning guest's seek / resume and a
// guest's goodbye after a restart (bye with its token); to a guest, the host's key exchange, its proof of identity
// (host), its "I am back" broadcast and a refusal (deny)
inline bool controlKind (bool toHost, std::string_view type) noexcept
{
    if (toHost)
        return type == "hello" || type == "seek" || type == "resume" || type == "bye";
    return type == "kx" || type == "host" || type == "back" || type == "deny";
}

// A text (control) frame from the relay: at most the relay's own 4 KiB, canonical UTF-8, flat
inline bool relayShape (std::string_view text) noexcept
{
    return text.size() <= controlBytes && remote_json::withinNestingLimit (text, relayNesting);
}
} // namespace lynx::liveadmission
