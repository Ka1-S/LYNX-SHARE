#pragma once

// Small DEFLATE/zlib (RFC 1950/1951) decompressor, for FL plugin states saved with
// zlib (Sytrus, Harmor). Read-only; no dependencies.

#include <cstdint>
#include <optional>
#include <vector>

namespace lynx
{
// `data` starts at the zlib header (78 xx) or, with `raw`, directly at the DEFLATE stream. `maxSize` caps the
// output (protection against corrupted blobs). Nothing if the stream is invalid.
std::optional<std::vector<std::uint8_t>> inflateZlib (const std::uint8_t* data, std::size_t size, bool raw = false,
                                                      std::size_t maxSize = 64u << 20);
// Only the first `maxBytes` bytes of the output (fewer when the stream is shorter); the rest of the stream is not
// decoded (round 191d, B18: a format sniff of a big gzip). Nothing if the stream is broken before that point.
std::optional<std::vector<std::uint8_t>> inflatePrefix (const std::uint8_t* data, std::size_t size, bool raw, std::size_t maxBytes);

// The inverse for edited plugin states: a zlib stream (header, stored blocks, Adler-32) that inflateZlib and the
// plugins' own zlib readers accept.
std::vector<std::uint8_t> zlibStored (const std::vector<std::uint8_t>& data);
} // namespace lynx
