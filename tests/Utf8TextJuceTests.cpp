// Round 190wx (W6-I-2): the hostile relay's control frame through the JUCE text path, as a sanitizer regression test.
// juce::String::fromUTF8 (ptr) with no length sized its buffer from the decoded characters and copied the raw bytes, so
// 256 overlong 'A's (0xC1 0x81) wrote past the heap block (ASan: heap-buffer-overflow in CharPointer_UTF8::writeAll, on
// every client of a relay that sent one). LYNX converts outside bytes through lynx::utf8text::toJuce (engine/SafeText.h).
// Build with -DLYNX_SANITIZE=address,undefined (scripts/build-sanitize.sh) for the overflow to fail loudly; the plain
// build still checks the results. ctest -R lynx_utf8_text_tests

#include "engine/RemoteJsonLimits.h"
#include "engine/SafeText.h"

#include <cstdio>
#include <string>

namespace
{
int failures = 0;

void check (bool ok, const char* what)
{
    std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (! ok)
        ++failures;
}

std::string badWelcome (int n)
{
    std::string name;
    for (int i = 0; i < n; ++i)
        name += "\xC1\x81";
    return R"({"type":"welcome","peer":2,"peers":[1,2],"name":")" + name + R"("})";
}
} // namespace

int main()
{
    for (const int n : { 1, 7, 256, 2048 })
    {
        const auto frame = badWelcome (n);
        check (! lynx::remote_json::canonicalUtf8 (frame), "the bad frame is not canonical UTF-8 (the session drops it)");
        const auto text = lynx::utf8text::toJuce (frame);
        juce::var ctl;
        const auto parsed = juce::JSON::parse (text, ctl);
        const auto name = ctl["name"].toString();
        check (parsed.wasOk() && ctl["type"].toString() == "welcome", "converted, the frame is still JSON");
        check (name.length() == 2 * n && name.containsOnly (juce::String::charToString (0xFFFD)), "one U+FFFD per bad byte");
        check (text.toStdString() == lynx::utf8text::repaired (frame), "the JUCE text is the repaired bytes");
    }
    // the other broken shapes (truncated, surrogates, past U+10FFFF, 5-byte, stray continuation), alone and in text
    for (const std::string bad : { std::string ("\xC3"), std::string ("\xE0\x80\xAF"), std::string ("\xED\xA0\x80"), std::string ("\xF4\x90\x80\x80"),
                                   std::string ("\xF8\x88\x80\x80\x80"), std::string ("\x80\x80\x80"), std::string ("\xC0\xAF\xC0\xAF") })
    {
        const auto s = lynx::utf8text::toJuce ("x" + bad + "y");
        check (s.startsWith ("x") && s.endsWith ("y") && lynx::utf8text::valid (s.toStdString()), "a broken sequence becomes U+FFFD");
    }
    const std::string good ("Can\xC3\xA7\xC3\xA3o \xE4\xBE\x8B \xF0\x9F\x8E\xB5");
    check (lynx::utf8text::toJuce (good) == juce::String::fromUTF8 (good.data(), (int) good.size()), "valid text is unchanged");
    check (lynx::utf8text::toJuce (std::string ("ab\0cd", 5)) == "ab", "text stops at a NUL, as before");
    check (lynx::utf8text::toJuce ((const char*) nullptr).isEmpty(), "a null pointer is empty");
    std::printf ("%s (%d failures)\n", failures == 0 ? "OK" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
