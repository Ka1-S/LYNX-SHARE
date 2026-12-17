// Round 190zt (audit J-updater 7bb084, I-updateCheck a271b0): signed update metadata. The updater trusts a release's
// SHA256SUMS.txt only once SHA256SUMS.txt.minisig checks out with LYNX SHARE's public key (core/Minisign.h,
// core/UpdateCheck.h signedChecksumFor).
// - known vectors: minisign-verify's own (jedisct1/rust-minisign-verify src/lib.rs tests, the file "test"), legacy "Ed"
//   and hashed "ED";
// - signatures made by minisign 2.0.1 with a THROWAWAY Ed25519 key created for this test (never the owner's key; its
//   secret half was not kept): hashed, legacy and without a tag;
// - tampered file, tampered signature, tampered trusted comment, wrong key, a key id copied onto another key's
//   signature, other algorithms, broken files, the release tag binding.
#include "core/Minisign.h"
#include "core/UpdateCheck.h"

namespace zt190
{
// minisign-verify's vectors (public key E7620F1842B4E81F; the signed file is the 4 bytes "test")
const char* vectorKey = "RWQf6LRCGA9i53mlYecO4IzT51TGPpvWucNSCh1CBM0QTaLn73Y7GFO3";
const char* vectorKeyFile = "untrusted comment: minisign public key E7620F1842B4E81F\nRWQf6LRCGA9i53mlYecO4IzT51TGPpvWucNSCh1CBM0QTaLn73Y7GFO3\n";
const char* vectorLegacy = "untrusted comment: signature from minisign secret key\n"
                           "RWQf6LRCGA9i59SLOFxz6NxvASXDJeRtuZykwQepbDEGt87ig1BNpWaVWuNrm73YiIiJbq71Wi+dP9eKL8OC351vwIasSSbXxwA=\n"
                           "trusted comment: timestamp:1555779966\tfile:test\n"
                           "QtKMXWyYcwdpZAlPF7tE2ENJkRd1ujvKjlj1m9RtHTBnZPa5WKU5uWRs5GoP5M/VqE81QFuMKI5k/SfNQUaOAA==\n";
const char* vectorHashed = "untrusted comment: signature from minisign secret key\n"
                           "RUQf6LRCGA9i559r3g7V1qNyJDApGip8MfqcadIgT9CuhV3EMhHoN1mGTkUidF/z7SrlQgXdy8ofjb7bNJJylDOocrCo8KLzZwo=\n"
                           "trusted comment: timestamp:1556193335\tfile:test\n"
                           "y/rUw2y8/hOUYjZU71eHp/Wo1KZ40fGy2VJEDl34XMJM+TX48Ss/17u3IvIfbVR1FkZZSNCisQbuQY+bHwhEBg==\n";

// the throwaway key (id 129427D33D66857D) and what it signed
const char* testKey = "RWR9hWY90yeUEhp/QXWyiIMRz2OvTC3nXEBvf3T/V6RS5Oe6qXkkhNgQ";
const char* sums = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef  LYNX-0.1.35-beta-setup-x64.exe\n"
                   "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210  LYNX-0.1.35-beta-x86_64.AppImage\n";
// minisign -S (hashed, minisign's default) -t "timestamp:1765900000<TAB>file:SHA256SUMS.txt<TAB>tag:v0.1.35-beta"
const char* sumsHashed = "untrusted comment: signature from minisign secret key\n"
                         "RUR9hWY90yeUEh64QN+mXI7UCSqVgg2LRDLR1jr/6/8VQs5zt0EXD9GX8F0qoaGmiZMZUoQxFFuy2CoHgVcBtzf6hHzGYlQ/xQs=\n"
                         "trusted comment: timestamp:1765900000\tfile:SHA256SUMS.txt\ttag:v0.1.35-beta\n"
                         "QSSYliYqvQi8uIA3mY+qXQMQ5PdHGiYEOkUegC5QA/sDUlsn7Q4Z/7VOuXWtrmWOf9fjBmg4AI5qCJpGcUpqAA==\n";
// minisign -S -l (legacy), same trusted comment
const char* sumsLegacy = "untrusted comment: signature from minisign secret key\n"
                         "RWR9hWY90yeUEl5Qz+M5CK6YQAZX1wdslnHeqGawhhUvCSKTYKBU+vx318o/KokUM0MO63ueSw74oJu/iikv/zmXH2EXbwz+6go=\n"
                         "trusted comment: timestamp:1765900000\tfile:SHA256SUMS.txt\ttag:v0.1.35-beta\n"
                         "+0uBfkgL/bCJKyOiWh3OYQZoktJKjLexqXfxpo7cr7pvJHp7Sg8BSYCS1H+4dSks3TAqGJFzqtDp7BDdJbOMBQ==\n";
// minisign -S without -t (minisign's own trusted comment: no tag)
const char* sumsNoTag = "untrusted comment: signature from minisign secret key\n"
                        "RUR9hWY90yeUEoxl2WCzNjbp3B0kKm5HPvTUvNeWyIAgtkcQl7U8N4Z9zL8jpLvk4iU+SVKFCOJyB54IuCYDUUrkb76/G1fx+gE=\n"
                        "trusted comment: timestamp:1797470047\tfile:SHA256SUMS.txt\thashed\n"
                        "0hGqhrYUbY3sVa9yu4e0sCoNjTBquXYlagw+UIJTDdTdpc/tB44HwQKK+rHO3f4oseW1IQsJGjBfbRb5w177AA==\n";

lynx::minisign::Status check (const char* key, const std::string& sig, const std::string& data, std::string* comment = nullptr)
{
    lynx::minisign::PublicKey k;
    if (! lynx::minisign::parsePublicKey (key, k))
        return lynx::minisign::Status::malformed;
    return lynx::minisign::verify (k, sig, data.data(), data.size(), comment);
}

// `text` with the character at `line`/`column` replaced by `c`
std::string changed (const std::string& text, int line, std::size_t column, char c)
{
    std::size_t start = 0;
    for (int i = 0; i < line; ++i)
        start = text.find ('\n', start) + 1;
    auto out = text;
    out[start + column] = c;
    return out;
}
} // namespace zt190

TEST (update190zt_minisign_known_vectors_legacy_and_hashed)
{
    using namespace lynx::minisign;
    std::string comment;
    CHECK (zt190::check (zt190::vectorKey, zt190::vectorLegacy, "test", &comment) == Status::ok);
    CHECK (comment == "timestamp:1555779966\tfile:test");
    CHECK (zt190::check (zt190::vectorKey, zt190::vectorHashed, "test", &comment) == Status::ok);
    CHECK (comment == "timestamp:1556193335\tfile:test");
    // another file ("Test"): both fail, as in minisign-verify's test
    CHECK (zt190::check (zt190::vectorKey, zt190::vectorLegacy, "Test") == Status::badSignature);
    CHECK (zt190::check (zt190::vectorKey, zt190::vectorHashed, "Test") == Status::badSignature);
    // the key as a .pub file (its untrusted comment line skipped) reads the same; minisign prints its id E7620F1842B4E81F
    PublicKey a, b;
    CHECK (parsePublicKey (zt190::vectorKey, a) && parsePublicKey (zt190::vectorKeyFile, b));
    CHECK (a.key == b.key && a.keyId == b.keyId && keyIdText (a.keyId) == "E7620F1842B4E81F");
    // the signature's fields
    Signature s;
    CHECK (parseSignature (zt190::vectorHashed, s) == Status::ok && s.prehashed && s.keyId == a.keyId);
    CHECK (parseSignature (zt190::vectorLegacy, s) == Status::ok && ! s.prehashed);
}

TEST (update190zt_minisign_own_signatures_and_tampering)
{
    using namespace lynx::minisign;
    const std::string sums = zt190::sums;
    std::string comment;
    CHECK (zt190::check (zt190::testKey, zt190::sumsHashed, sums, &comment) == Status::ok);
    CHECK (comment == "timestamp:1765900000\tfile:SHA256SUMS.txt\ttag:v0.1.35-beta");
    CHECK (zt190::check (zt190::testKey, zt190::sumsLegacy, sums) == Status::ok);
    CHECK (zt190::check (zt190::testKey, zt190::sumsNoTag, sums) == Status::ok);
    // Windows line ends in the .minisig read the same
    std::string crlf;
    for (char c : std::string (zt190::sumsHashed))
        crlf += c == '\n' ? std::string ("\r\n") : std::string (1, c);
    CHECK (zt190::check (zt190::testKey, crlf, sums) == Status::ok);

    // tampered file: one hex digit, one name, a line added, a byte gone
    for (const char* sig : { zt190::sumsHashed, zt190::sumsLegacy })
    {
        auto t = sums;
        t[0] = '1';
        CHECK (zt190::check (zt190::testKey, sig, t) == Status::badSignature);
        t = sums;
        t.replace (t.find ("setup"), 5, "SETUP");
        CHECK (zt190::check (zt190::testKey, sig, t) == Status::badSignature);
        CHECK (zt190::check (zt190::testKey, sig, sums + "00  evil.exe\n") == Status::badSignature);
        CHECK (zt190::check (zt190::testKey, sig, sums.substr (0, sums.size() - 1)) == Status::badSignature);
        CHECK (zt190::check (zt190::testKey, sig, "") == Status::badSignature);
    }
    // tampered signature: a byte of the Ed25519 signature (line 2, past the algorithm + key id = 10 bytes = 14 chars)
    {
        const std::string sig = zt190::sumsHashed;
        const auto at = std::string ("untrusted comment: signature from minisign secret key\n").size() + 40;
        auto t = sig;
        t[at] = t[at] == 'A' ? 'B' : 'A';
        CHECK (zt190::check (zt190::testKey, t, sums) == Status::badSignature);
        // its global signature
        CHECK (zt190::check (zt190::testKey, zt190::changed (sig, 3, 5, sig[sig.rfind ('\n', sig.size() - 2) + 6] == 'A' ? 'B' : 'A'), sums) == Status::badComment);
        // the trusted comment: another tag (the global signature fails)
        auto c = sig;
        c.replace (c.find ("tag:v0.1.35-beta"), 16, "tag:v0.1.99-beta");
        CHECK (zt190::check (zt190::testKey, c, sums) == Status::badComment);
        // "ED" -> "Ed" (the signature then covers the file, not its hash): fails
        const auto l2 = sig.find ('\n') + 1;
        auto alg = sig;
        alg.replace (l2, 3, "RWR"); // base64 "RUR" = "ED"+..., "RWR" = "Ed"+...
        CHECK (zt190::check (zt190::testKey, alg, sums) == Status::badSignature);
    }
    // wrong key: LYNX SHARE's release key does not take the throwaway key's signatures, nor the vectors' key
    CHECK (zt190::check (lynx::update::releasePublicKey, zt190::sumsHashed, sums) == Status::wrongKey);
    CHECK (zt190::check (zt190::vectorKey, zt190::sumsLegacy, sums) == Status::wrongKey);
    // the release key's id copied onto the throwaway signature: the key id matches, the signature does not
    {
        PublicKey release;
        CHECK (parsePublicKey (lynx::update::releasePublicKey, release));
        Signature s;
        CHECK (parseSignature (zt190::sumsHashed, s) == Status::ok);
        std::string bin;
        const std::string sig = zt190::sumsHashed;
        const auto l2 = sig.find ('\n') + 1;
        const auto l2end = sig.find ('\n', l2);
        CHECK (base64Decode (sig.substr (l2, l2end - l2), bin) && bin.size() == 74);
        std::memcpy (&bin[2], release.keyId.data(), 8);
        static const char* b64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string enc;
        for (std::size_t i = 0; i < bin.size(); i += 3)
        {
            const std::uint32_t n = ((std::uint32_t) (std::uint8_t) bin[i] << 16) | ((i + 1 < bin.size() ? (std::uint32_t) (std::uint8_t) bin[i + 1] : 0) << 8)
                                    | (i + 2 < bin.size() ? (std::uint32_t) (std::uint8_t) bin[i + 2] : 0);
            enc += b64[(n >> 18) & 63];
            enc += b64[(n >> 12) & 63];
            enc += i + 1 < bin.size() ? b64[(n >> 6) & 63] : '=';
            enc += i + 2 < bin.size() ? b64[n & 63] : '=';
        }
        auto spoof = sig;
        spoof.replace (l2, l2end - l2, enc);
        CHECK (zt190::check (lynx::update::releasePublicKey, spoof, sums) == Status::badSignature);
    }
}

TEST (update190zt_minisign_refuses_what_it_does_not_read)
{
    using namespace lynx::minisign;
    const std::string sums = zt190::sums;
    const std::string sig = zt190::sumsHashed;
    CHECK (zt190::check (zt190::testKey, "", sums) == Status::malformed);
    CHECK (zt190::check (zt190::testKey, sig.substr (0, sig.rfind ('\n', sig.size() - 2) + 1), sums) == Status::malformed); // no global signature
    CHECK (zt190::check (zt190::testKey, sig + "extra line\n", sums) == Status::malformed);
    CHECK (zt190::check (zt190::testKey, zt190::changed (sig, 0, 0, 'U'), sums) == Status::malformed);       // "untrusted comment" line
    CHECK (zt190::check (zt190::testKey, zt190::changed (sig, 2, 0, 'T'), sums) == Status::malformed);       // "trusted comment" line
    CHECK (zt190::check (zt190::testKey, zt190::changed (sig, 1, 10, '*'), sums) == Status::malformed);      // not base64
    // another algorithm (minisign 2's SLH-DSA, or anything not "Ed" / "ED")
    {
        auto t = sig;
        const auto l2 = t.find ('\n') + 1;
        t.replace (l2, 2, "U0"); // "SL..."
        CHECK (zt190::check (zt190::testKey, t, sums) == Status::unsupported);
    }
    // public keys: not Ed25519, short, empty
    PublicKey k;
    CHECK (! parsePublicKey ("", k) && ! parsePublicKey ("RWQf6LRCGA9i53mlYecO4IzT51TGPpvWucNSCh1CBM0Q", k));
    CHECK (! parsePublicKey ("U0wBI0VniavN7yAhIiMkJSYnKCkqKywtLi+ZDOYph5KxKIRqjko6aJVM", k)); // minisign 2's SLH-DSA key
    // strict base64
    std::string out;
    CHECK (base64Decode ("dGVzdA==", out) && out == "test");
    CHECK (base64Decode ("dGVzdDE=", out) && out == "test1");
    CHECK (! base64Decode ("dGVzdA=", out) && ! base64Decode ("dGVzdA=A", out) && ! base64Decode ("dGV zdA==", out));
    CHECK (! base64Decode ("dGVzdB==", out)); // non-zero leftover bits
    CHECK (! base64Decode ("", out));
}

TEST (update190zt_release_key_is_the_owners)
{
    using namespace lynx::minisign;
    PublicKey k;
    CHECK (parsePublicKey (lynx::update::releasePublicKey, k));
    CHECK (keyIdText (k.keyId) == "92E9922CF8EDE47D");
}

TEST (update190zt_signed_checksum_for_a_release_file)
{
    using namespace lynx::update;
    const std::string sums = zt190::sums;
    const std::string hashed = zt190::sumsHashed, legacy = zt190::sumsLegacy, noTag = zt190::sumsNoTag;
    const auto ok = signedChecksumFor (sums, &hashed, "LYNX-0.1.35-beta-setup-x64.exe", "v0.1.35-beta", zt190::testKey);
    CHECK (ok.status == SumsCheck::ok && ok.expected == "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    CHECK (signedChecksumFor (sums, &legacy, "LYNX-0.1.35-beta-x86_64.AppImage", "v0.1.35-beta", zt190::testKey).expected
           == "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210");
    // no signature, no line, another release's (or no) tag
    CHECK (signedChecksumFor (sums, nullptr, "LYNX-0.1.35-beta-setup-x64.exe", "v0.1.35-beta", zt190::testKey).status == SumsCheck::noSignature);
    CHECK (signedChecksumFor (sums, &hashed, "LYNX-0.1.35-beta-windows-x64.zip", "v0.1.35-beta", zt190::testKey).status == SumsCheck::noLine);
    CHECK (signedChecksumFor (sums, &hashed, "LYNX-0.1.35-beta-setup-x64.exe", "v0.1.36-beta", zt190::testKey).status == SumsCheck::otherRelease);
    CHECK (signedChecksumFor (sums, &hashed, "LYNX-0.1.35-beta-setup-x64.exe", "", zt190::testKey).status == SumsCheck::otherRelease);
    CHECK (signedChecksumFor (sums, &noTag, "LYNX-0.1.35-beta-setup-x64.exe", "v0.1.35-beta", zt190::testKey).status == SumsCheck::otherRelease);
    // tampered SHA256SUMS.txt (the attacker's own hash for the file): refused, the expected hash stays empty
    auto evil = sums;
    evil.replace (0, 4, "dead");
    const auto bad = signedChecksumFor (evil, &hashed, "LYNX-0.1.35-beta-setup-x64.exe", "v0.1.35-beta", zt190::testKey);
    CHECK (bad.status == SumsCheck::badSignature && bad.expected.empty());
    // the default key is LYNX SHARE's: the throwaway signature is another key's
    CHECK (signedChecksumFor (sums, &hashed, "LYNX-0.1.35-beta-setup-x64.exe", "v0.1.35-beta").status == SumsCheck::wrongKey);
    const std::string junk = "not a signature";
    CHECK (signedChecksumFor (sums, &junk, "LYNX-0.1.35-beta-setup-x64.exe", "v0.1.35-beta").status == SumsCheck::badSignatureFile);
    // the tag among the trusted comment's fields
    CHECK (signedTag ("timestamp:1\tfile:SHA256SUMS.txt\ttag:v0.1.35-beta") == "v0.1.35-beta");
    CHECK (signedTag ("tag:v1") == "v1" && signedTag ("timestamp:1\tfile:x\thashed").empty() && signedTag ("xtag:v1").empty());
    CHECK (std::string (sumsCheckId (SumsCheck::otherRelease)) == "other-release");
}

TEST (update190zt_the_signature_asset)
{
    using namespace lynx::update;
    std::vector<Asset> assets (3);
    assets[0].name = "SHA256SUMS.txt";
    assets[1].name = "LYNX-Plugins-0.1.35-beta-SHA256SUMS.txt.minisig"; // (the plugin pack's: not the app's)
    assets[2].name = "SHA256SUMS.minisig";
    CHECK (signatureAsset (assets) == 2);
    assets.push_back ({});
    assets[3].name = "SHA256SUMS.txt.minisig"; // minisign's own name wins
    CHECK (signatureAsset (assets) == 3);
    CHECK (signatureAsset ({}) == -1);
}
