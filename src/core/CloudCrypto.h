#pragma once

// Cloud copies (round 197c; owner approval 12-28): the end-to-end encryption of the opt-in temporary copies of .lynx
// files kept on LYNX SHARE's server (server/app/lynx_cloud.py). The app side is ui/CloudCopies.{h,cpp}.
//
// The recovery code (26 characters a-z 2-7 = 130 bits, made by LYNX SHARE from the OS random generator, shown as
// LYNXC-ABCDE-FGHIJ-KLMNO-PQRST-UVWXYZ) is the only secret. Argon2id (Monocypher, fixed salt, as core/LiveCrypto's invite
// code) turns it into a master value, and BLAKE2b with four different domains into:
//   - the account id (26 characters a-z 2-7, sent: it names the account's folder on the server);
//   - the account token (64 hex digits, sent: the server keeps only its SHA-256 and checks it);
//   - the data key (never sent): XChaCha20-Poly1305 for every part of every copy;
//   - the project key (never sent): a project's id is a keyed hash of its file's path, so the server never sees a name.
// The token and the account id cannot be turned back into the keys. Losing the code means no one can read the copies.
//
// A sealed part: "LYC1" + 24-byte random nonce + 16-byte MAC + cipher text. The associated data binds it to its account,
// project, copy and part ("meta" / "body"): the server cannot hand one copy out as another without the open failing.
// No JUCE here: the tests and the app share it.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace lynx::cloudcrypto
{
inline constexpr std::size_t codeLength = 26;
inline constexpr std::size_t overhead = 4 + 24 + 16; // magic, nonce, MAC

// A new recovery code (26 characters a-z 2-7)
std::string newCode();
// "LYNXC-ABCDE-FGHIJ-KLMNO-PQRST-UVWXYZ" ("" when `code` is not 26 valid characters)
std::string formatCode (const std::string& code);
// The code inside a typed or pasted text: spaces, dashes, case and the LYNXC- prefix are forgiven, as are 0 / 1 / 8
// typed for O / I / B. nullopt when it is not one.
std::optional<std::string> parseCode (const std::string& text);

struct Account
{
    std::string id;    // 26 characters a-z 2-7
    std::string token; // 64 hex digits
    std::array<std::uint8_t, 32> dataKey {}, projectKey {};
    ~Account();
};
// (~50 ms: Argon2id 8 MiB, 3 passes)
void derive (const std::string& code, Account& out);

// A random id for a new copy (26 characters a-z 2-7)
std::string newId();
// The id of the project saved at `path` (UTF-8): the same path gives the same id, nothing in it tells the path
std::string projectId (const Account& account, const std::string& path);

// `part`: "meta" or "body"
std::vector<std::uint8_t> seal (const Account& account, const std::string& project, const std::string& copy, const std::string& part,
                                const std::vector<std::uint8_t>& plain);
// nullopt: not sealed with this account's key for this place (another code, a changed byte, another copy's part)
std::optional<std::vector<std::uint8_t>> open (const Account& account, const std::string& project, const std::string& copy,
                                               const std::string& part, const std::vector<std::uint8_t>& sealed);

// BLAKE2b-256 of `data`, 64 hex digits: the plain file's fingerprint in a copy's description (checked after a restore)
std::string digest (const std::uint8_t* data, std::size_t size);

// A valid id (26 characters a-z 2-7): what the server accepts in a path
bool isId (const std::string& s) noexcept;
} // namespace lynx::cloudcrypto
