#include "core/CloudCrypto.h"

#include "core/LiveCrypto.h"

#include <cctype>
#include <cstring>

extern "C" {
#include "monocypher.h"
}

namespace lynx::cloudcrypto
{
namespace
{
constexpr const char* alphabet = "abcdefghijklmnopqrstuvwxyz234567";
constexpr std::uint8_t magic[4] = { 'L', 'Y', 'C', '1' };

std::string idFrom (const std::uint8_t* bytes, std::size_t count) // one character per byte (its low 5 bits)
{
    std::string s;
    for (std::size_t i = 0; i < count; ++i)
        s += alphabet[bytes[i] & 31];
    return s;
}

void keyed (std::uint8_t* out, std::size_t outSize, const std::uint8_t* key, const std::string& domain, const std::string& extra = {})
{
    const auto message = domain + extra;
    crypto_blake2b_keyed (out, outSize, key, 32, (const std::uint8_t*) message.data(), message.size());
}

std::string adOf (const Account& a, const std::string& project, const std::string& copy, const std::string& part)
{
    return "LYNX SHARE cloud copy v1|" + a.id + "|" + project + "|" + copy + "|" + part;
}
} // namespace

bool isId (const std::string& s) noexcept
{
    if (s.size() != codeLength)
        return false;
    for (const char c : s)
        if (! ((c >= 'a' && c <= 'z') || (c >= '2' && c <= '7')))
            return false;
    return true;
}

std::string newCode()
{
    std::uint8_t bytes[codeLength];
    livecrypto::randomBytes (bytes, sizeof bytes);
    auto s = idFrom (bytes, sizeof bytes);
    crypto_wipe (bytes, sizeof bytes);
    return s;
}

std::string newId() { return newCode(); }

std::string formatCode (const std::string& code)
{
    if (! isId (code))
        return {};
    std::string up;
    for (const char c : code)
        up += (char) std::toupper ((unsigned char) c);
    return "LYNXC-" + up.substr (0, 5) + "-" + up.substr (5, 5) + "-" + up.substr (10, 5) + "-" + up.substr (15, 5) + "-" + up.substr (20);
}

std::optional<std::string> parseCode (const std::string& text)
{
    std::string s;
    for (const char c : text)
    {
        const auto l = (char) std::tolower ((unsigned char) c);
        if (l == '0')
            s += 'o';
        else if (l == '1')
            s += 'i';
        else if (l == '8')
            s += 'b';
        else if ((l >= 'a' && l <= 'z') || (l >= '2' && l <= '7'))
            s += l;
        else if (l == '-' || l == ' ' || l == '\t' || l == '\n' || l == '\r' || l == '_' || l == '.')
            continue;
        else
            return std::nullopt;
    }
    if (s.size() == codeLength + 5 && s.rfind ("lynxc", 0) == 0)
        s = s.substr (5);
    if (! isId (s))
        return std::nullopt;
    return s;
}

Account::~Account()
{
    crypto_wipe (dataKey.data(), dataKey.size());
    crypto_wipe (projectKey.data(), projectKey.size());
}

void derive (const std::string& code, Account& out)
{
    const std::string salt = "LYNX SHARE cloud copies salt v1";
    crypto_argon2_config config { CRYPTO_ARGON2_ID, 8192, 3, 1 }; // 8 MiB, 3 passes (the code holds 130 random bits)
    crypto_argon2_inputs inputs { (const std::uint8_t*) code.data(), (const std::uint8_t*) salt.data(), (std::uint32_t) code.size(),
                                  (std::uint32_t) salt.size() };
    std::vector<std::uint8_t> work ((std::size_t) config.nb_blocks * 1024);
    std::uint8_t master[32];
    crypto_argon2 (master, sizeof master, work.data(), config, inputs, crypto_argon2_no_extras);

    std::uint8_t id[codeLength], token[32];
    keyed (id, sizeof id, master, "cloud account id");
    keyed (token, sizeof token, master, "cloud account token");
    keyed (out.dataKey.data(), 32, master, "cloud data key");
    keyed (out.projectKey.data(), 32, master, "cloud project key");
    out.id = idFrom (id, sizeof id);
    out.token = livecrypto::toHex (token, sizeof token);
    crypto_wipe (master, sizeof master);
    crypto_wipe (token, sizeof token);
    crypto_wipe (work.data(), work.size());
}

std::string projectId (const Account& account, const std::string& path)
{
    std::uint8_t id[codeLength];
    keyed (id, sizeof id, account.projectKey.data(), "cloud project:", path);
    return idFrom (id, sizeof id);
}

std::string digest (const std::uint8_t* data, std::size_t size)
{
    std::uint8_t hash[32];
    crypto_blake2b (hash, sizeof hash, data, size);
    return livecrypto::toHex (hash, sizeof hash);
}

std::vector<std::uint8_t> seal (const Account& account, const std::string& project, const std::string& copy, const std::string& part,
                                const std::vector<std::uint8_t>& plain)
{
    std::vector<std::uint8_t> out (overhead + plain.size());
    std::memcpy (out.data(), magic, 4);
    livecrypto::randomBytes (out.data() + 4, 24);
    const auto ad = adOf (account, project, copy, part);
    crypto_aead_lock (out.data() + overhead, out.data() + 28, account.dataKey.data(), out.data() + 4, (const std::uint8_t*) ad.data(), ad.size(),
                      plain.data(), plain.size());
    return out;
}

std::optional<std::vector<std::uint8_t>> open (const Account& account, const std::string& project, const std::string& copy,
                                               const std::string& part, const std::vector<std::uint8_t>& sealed)
{
    if (sealed.size() < overhead || std::memcmp (sealed.data(), magic, 4) != 0)
        return std::nullopt;
    std::vector<std::uint8_t> plain (sealed.size() - overhead);
    const auto ad = adOf (account, project, copy, part);
    if (crypto_aead_unlock (plain.data(), sealed.data() + 28, account.dataKey.data(), sealed.data() + 4, (const std::uint8_t*) ad.data(), ad.size(),
                            sealed.data() + overhead, plain.size())
        != 0)
        return std::nullopt;
    return plain;
}
} // namespace lynx::cloudcrypto
