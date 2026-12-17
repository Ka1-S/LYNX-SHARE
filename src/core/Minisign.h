#pragma once

// minisign signature check (round 190zt, audit J-updater 7bb084 / I-updateCheck a271b0), no JUCE: the in-app updater
// verifies the release's SHA256SUMS.txt against SHA256SUMS.txt.minisig and LYNX SHARE's own public key before it
// trusts any checksum in it (core/UpdateCheck.h signedChecksumFor).
//
// Formats (minisign by Frank Denis; https://jedisct1.github.io/minisign/):
// - public key: base64 of "Ed" + key id (8 bytes) + Ed25519 public key (32 bytes); a .pub file has an
//   "untrusted comment:" line before it;
// - signature file: "untrusted comment: ..." / base64 of algorithm (2 bytes) + key id (8) + Ed25519 signature (64) /
//   "trusted comment: <text>" / base64 of the global signature (64);
//   algorithm "Ed" (legacy): the signature covers the file itself; "ED" (hashed, minisign's default): it covers the
//   BLAKE2b-512 hash of the file. The global signature covers the signature (64 bytes) followed by the trusted comment's
//   text, so the trusted comment can't be changed either. Other algorithms (minisign 2's SLH-DSA) are not accepted.
// Ed25519 and BLAKE2b come from Monocypher 4.0.2 (third_party/monocypher, BSD-2 / CC0).

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace lynx::minisign
{
struct PublicKey
{
    std::array<std::uint8_t, 8> keyId {};
    std::array<std::uint8_t, 32> key {};
};

// "RWQ..." (the base64 line alone) or a whole .pub file (its untrusted comment line skipped). False when it is not an
// Ed25519 minisign public key.
bool parsePublicKey (const std::string& text, PublicKey& out);

// The key id as minisign prints it ("92E9922CF8EDE47D": the 8 bytes read as a little-endian number, in hex)
std::string keyIdText (const std::array<std::uint8_t, 8>& keyId);

struct Signature
{
    bool prehashed = false; // "ED": the signature covers BLAKE2b-512 of the file; "Ed" (legacy): the file itself
    std::array<std::uint8_t, 8> keyId {};
    std::array<std::uint8_t, 64> signature {}, global {};
    std::string trustedComment; // the text after "trusted comment: "
};

enum class Status
{
    ok,
    malformed,      // not a minisign signature file (or not one LYNX reads)
    unsupported,    // a signature algorithm other than Ed25519 ("Ed" / "ED")
    wrongKey,       // made with another key (key ids differ)
    badSignature,   // the file was changed, or the signature was
    badComment      // the trusted comment (or the global signature) was changed
};
const char* statusId (Status) noexcept; // "ok", "malformed", "unsupported", "wrong-key", "bad-signature", "bad-comment"

Status parseSignature (const std::string& text, Signature& out);

// Checks `data` against the .minisig text with `key`. `trustedComment` (optional) gets the verified trusted comment,
// only when the result is ok.
Status verify (const PublicKey& key, const std::string& minisigText, const void* data, std::size_t size,
               std::string* trustedComment = nullptr);

// Strict standard base64 (RFC 4648, padding required, no line breaks inside); false on any other character.
bool base64Decode (const std::string& text, std::string& out);
} // namespace lynx::minisign
