#include "core/Minisign.h"

#include <cstring>
#include <vector>

#include "monocypher.h"
#include "monocypher-ed25519.h"

namespace lynx::minisign
{
namespace
{
int base64Value (char c) noexcept
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

// the text's lines without their "\r\n" / "\n"
std::vector<std::string> lines (const std::string& text)
{
    std::vector<std::string> out;
    std::size_t start = 0;
    while (start <= text.size())
    {
        auto end = text.find ('\n', start);
        if (end == std::string::npos)
            end = text.size();
        auto line = text.substr (start, end - start);
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        out.push_back (std::move (line));
        if (end == text.size())
            break;
        start = end + 1;
    }
    while (! out.empty() && out.back().empty()) // (a final newline, or several)
        out.pop_back();
    return out;
}

bool startsWith (const std::string& s, const char* prefix) { return s.rfind (prefix, 0) == 0; }

std::string trimmed (const std::string& s)
{
    const auto first = s.find_first_not_of (" \t");
    if (first == std::string::npos)
        return {};
    return s.substr (first, s.find_last_not_of (" \t") - first + 1);
}
} // namespace

bool base64Decode (const std::string& text, std::string& out)
{
    out.clear();
    if (text.empty() || text.size() % 4 != 0)
        return false;
    for (std::size_t i = 0; i < text.size(); i += 4)
    {
        const bool last = i + 4 == text.size();
        int v[4];
        int pad = 0;
        for (int k = 0; k < 4; ++k)
        {
            const char c = text[i + (std::size_t) k];
            if (c == '=' && last && k >= 2)
            {
                v[k] = 0;
                ++pad;
                continue;
            }
            if (pad > 0) // (a character after '=')
                return false;
            v[k] = base64Value (c);
            if (v[k] < 0)
                return false;
        }
        const std::uint32_t n = ((std::uint32_t) v[0] << 18) | ((std::uint32_t) v[1] << 12) | ((std::uint32_t) v[2] << 6) | (std::uint32_t) v[3];
        out.push_back ((char) ((n >> 16) & 0xff));
        if (pad < 2)
            out.push_back ((char) ((n >> 8) & 0xff));
        if (pad < 1)
            out.push_back ((char) (n & 0xff));
        // canonical: the bits a padded group leaves over are zero
        if ((pad == 1 && (v[2] & 0x3) != 0) || (pad == 2 && (v[1] & 0xf) != 0))
            return false;
    }
    return true;
}

bool parsePublicKey (const std::string& text, PublicKey& out)
{
    std::string line;
    for (const auto& l : lines (text))
    {
        const auto t = trimmed (l);
        if (t.empty() || startsWith (t, "untrusted comment:"))
            continue;
        line = t;
        break;
    }
    std::string bin;
    if (! base64Decode (line, bin) || bin.size() != 2 + 8 + 32 || bin[0] != 'E' || bin[1] != 'd')
        return false;
    std::memcpy (out.keyId.data(), bin.data() + 2, 8);
    std::memcpy (out.key.data(), bin.data() + 10, 32);
    return true;
}

std::string keyIdText (const std::array<std::uint8_t, 8>& keyId)
{
    static const char* hex = "0123456789ABCDEF";
    std::string s;
    for (int i = 7; i >= 0; --i)
    {
        s.push_back (hex[keyId[(std::size_t) i] >> 4]);
        s.push_back (hex[keyId[(std::size_t) i] & 0xf]);
    }
    return s;
}

const char* statusId (Status s) noexcept
{
    switch (s)
    {
        case Status::ok: return "ok";
        case Status::malformed: return "malformed";
        case Status::unsupported: return "unsupported";
        case Status::wrongKey: return "wrong-key";
        case Status::badSignature: return "bad-signature";
        case Status::badComment: return "bad-comment";
    }
    return "malformed";
}

Status parseSignature (const std::string& text, Signature& out)
{
    const auto l = lines (text);
    if (l.size() != 4 || ! startsWith (l[0], "untrusted comment:") || ! startsWith (l[2], "trusted comment: "))
        return Status::malformed;
    std::string bin, global;
    if (! base64Decode (trimmed (l[1]), bin) || bin.size() < 2)
        return Status::malformed;
    if (bin[0] != 'E' || (bin[1] != 'd' && bin[1] != 'D'))
        return Status::unsupported;
    if (bin.size() != 2 + 8 + 64 || ! base64Decode (trimmed (l[3]), global) || global.size() != 64)
        return Status::malformed;
    out.prehashed = bin[1] == 'D';
    std::memcpy (out.keyId.data(), bin.data() + 2, 8);
    std::memcpy (out.signature.data(), bin.data() + 10, 64);
    std::memcpy (out.global.data(), global.data(), 64);
    out.trustedComment = l[2].substr (std::strlen ("trusted comment: "));
    return Status::ok;
}

Status verify (const PublicKey& key, const std::string& minisigText, const void* data, std::size_t size, std::string* trustedComment)
{
    Signature sig;
    if (const auto parsed = parseSignature (minisigText, sig); parsed != Status::ok)
        return parsed;
    if (sig.keyId != key.keyId)
        return Status::wrongKey;
    std::uint8_t hash[64];
    const auto* message = static_cast<const std::uint8_t*> (data);
    std::size_t messageSize = size;
    if (sig.prehashed)
    {
        crypto_blake2b (hash, sizeof (hash), message, size);
        message = hash;
        messageSize = sizeof (hash);
    }
    if (crypto_ed25519_check (sig.signature.data(), key.key.data(), message, messageSize) != 0)
        return Status::badSignature;
    std::vector<std::uint8_t> signed2 (sig.signature.begin(), sig.signature.end());
    signed2.insert (signed2.end(), sig.trustedComment.begin(), sig.trustedComment.end());
    if (crypto_ed25519_check (sig.global.data(), key.key.data(), signed2.data(), signed2.size()) != 0)
        return Status::badComment;
    if (trustedComment != nullptr)
        *trustedComment = sig.trustedComment;
    return Status::ok;
}
} // namespace lynx::minisign
