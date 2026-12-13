#pragma once

// XML and JSON of LYNX's own settings files, read with a depth limit (round 190xd, audit W6-L-3 / L-fuzz).
//
// JUCE's XmlDocument (readNextElement) and JSON parser (parseAny / parseArray) recurse once per nesting level with no
// limit: a plugins.xml of 200,000 nested elements overflowed the stack at start (W6-L-3), and the same parsers read
// audio-device.xml, the plugin-scan child's answers, theme files, Sampler kits and the window registry. Nothing LYNX
// writes nests more than a few dozen levels; a file nested deeper than `maxDepth` is treated as damaged (nullptr /
// a void var), as a file that is not XML / JSON at all, and the caller falls back the way it already does then.
// The JSON count follows remote_json::withinNestingLimit (the Remote Control API's guard) without its UTF-8 check: a
// settings file is read through juce::String, and a lone surrogate there is text to keep, not a reason to refuse it.

#include <juce_core/juce_core.h>

#include "engine/SafeJson.h" // (rollup 190yj: round 190wx's guard; the lint allows JUCE's parser only there)

#include <cstring>
#include <memory>

namespace lynx::safeparse
{
constexpr int maxDepth = 256;

// The deepest element nesting of an XML text, counted without recursion: comments, CDATA, processing instructions and
// the declaration skipped, attribute values in quotes skipped, "<a/>" not counted. Stops counting past `stopAt`.
inline int xmlDepth (const juce::String& text, int stopAt = maxDepth + 1)
{
    const auto s = text.toRawUTF8();
    const auto n = std::strlen (s);
    auto startsWith = [&] (std::size_t at, const char* what) { return std::strncmp (s + at, what, std::strlen (what)) == 0; };
    auto skipPast = [&] (std::size_t at, const char* end) -> std::size_t {
        const auto* found = std::strstr (s + at, end);
        return found == nullptr ? n : (std::size_t) (found - s) + std::strlen (end);
    };
    int depth = 0, deepest = 0;
    for (std::size_t i = 0; i < n;)
    {
        if (s[i] != '<')
        {
            ++i;
            continue;
        }
        if (startsWith (i, "<!--"))
            i = skipPast (i + 4, "-->");
        else if (startsWith (i, "<![CDATA["))
            i = skipPast (i + 9, "]]>");
        else if (startsWith (i, "<?"))
            i = skipPast (i + 2, "?>");
        else if (startsWith (i, "<!"))
            i = skipPast (i + 2, ">");
        else if (startsWith (i, "</"))
        {
            depth = juce::jmax (0, depth - 1);
            i = skipPast (i + 2, ">");
        }
        else
        {
            // an opening tag: to its '>' outside quoted attribute values; "/>" closes it at once
            char quote = 0;
            std::size_t j = i + 1;
            for (; j < n; ++j)
            {
                if (quote != 0)
                {
                    if (s[j] == quote)
                        quote = 0;
                }
                else if (s[j] == '"' || s[j] == '\'')
                    quote = s[j];
                else if (s[j] == '>')
                    break;
            }
            const auto selfClosing = j < n && j > i + 1 && s[j - 1] == '/';
            if (! selfClosing && ++depth > deepest)
            {
                deepest = depth;
                if (deepest >= stopAt)
                    return deepest;
            }
            i = j + 1;
        }
    }
    return deepest;
}

// juce::XmlDocument::parse with the depth limit (nullptr for a text nested deeper than maxDepth)
inline std::unique_ptr<juce::XmlElement> parseXml (const juce::String& text)
{
    if (xmlDepth (text) > maxDepth)
        return nullptr;
    return juce::XmlDocument::parse (text);
}

inline std::unique_ptr<juce::XmlElement> parseXml (const juce::File& file)
{
    if (! file.existsAsFile())
        return nullptr;
    return parseXml (file.loadFileAsString());
}

// The deepest [ / { nesting of a JSON text (strings in either quote skipped, as JUCE's parser takes both). Stops
// counting past `stopAt`.
inline int jsonDepth (const juce::String& text, int stopAt = maxDepth + 1)
{
    int depth = 0, deepest = 0;
    char quote = 0;
    bool escaped = false;
    for (auto* c = text.toRawUTF8(); *c != 0; ++c)
    {
        if (quote != 0)
        {
            if (escaped)
                escaped = false;
            else if (*c == '\\')
                escaped = true;
            else if (*c == quote)
                quote = 0;
        }
        else if (*c == '"' || *c == '\'')
            quote = *c;
        else if (*c == '{' || *c == '[')
        {
            if (++depth > deepest && (deepest = depth) >= stopAt)
                return deepest;
        }
        else if ((*c == '}' || *c == ']') && depth > 0)
            --depth;
    }
    return deepest;
}

// JSON parsed with the depth limit (a void var for a text nested deeper than maxDepth)
inline juce::var parseJson (const juce::String& text)
{
    if (jsonDepth (text) > maxDepth)
        return {};
    return lynx::safejson::parse (text); // (rollup 190yj: through round 190wx's guard as well, the one parser in src/)
}

inline juce::Result parseJson (const juce::String& text, juce::var& result)
{
    if (jsonDepth (text) > maxDepth)
    {
        result = juce::var();
        return juce::Result::fail ("nested deeper than " + juce::String (maxDepth) + " levels");
    }
    return lynx::safejson::parse (text, result);
}
} // namespace lynx::safeparse
