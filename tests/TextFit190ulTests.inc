// Round 190ul: issue #379 — text that doesn't fit is cut with "…", never squeezed. JUCE's drawFittedText, Label and
// GlyphArrangement::addFittedText take a minimum horizontal scale: below 1 they narrow the glyphs before they cut the text
// (the snap box's "Line (follows zoom)" read squashed on macOS). lynx_tests has no UI (lynx_core only), so this test reads
// the sources (skipped when they are not next to the tests): no call in src/ asks for a scale below 1, and no font is
// narrowed to make a text fit. --round190ultest checks the painted widgets.

#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>

namespace textfit190ul
{
inline std::filesystem::path sourceRoot()
{
    const auto here = std::filesystem::path (__FILE__).parent_path().parent_path() / "src";
    for (const auto& c : { here, std::filesystem::current_path() / "src", std::filesystem::current_path().parent_path() / "src" })
        if (std::filesystem::is_regular_file (c / "ui" / "Theme.cpp"))
            return c;
    return {};
}

// The arguments of the call whose "(" is at `open` (top-level commas; strings, chars and // comments skipped).
inline std::vector<std::string> callArguments (const std::string& s, std::size_t open)
{
    std::vector<std::string> args;
    std::string cur;
    int depth = 0;
    for (auto i = open; i < s.size(); ++i)
    {
        const auto c = s[i];
        if (c == '"' || c == '\'')
        {
            const auto q = c;
            cur += c;
            for (++i; i < s.size() && s[i] != q; ++i)
            {
                if (s[i] == '\\')
                    cur += s[i++];
                cur += s[i];
            }
            cur += q;
            continue;
        }
        if (c == '/' && i + 1 < s.size() && s[i + 1] == '/')
        {
            i = s.find ('\n', i);
            if (i == std::string::npos)
                break;
            continue;
        }
        if (c == '(' || c == '[' || c == '{')
        {
            if (depth++ == 0)
                continue;
        }
        else if (c == ')' || c == ']' || c == '}')
        {
            if (--depth == 0)
            {
                args.push_back (cur);
                return args;
            }
        }
        else if (c == ',' && depth == 1)
        {
            args.push_back (cur);
            cur.clear();
            continue;
        }
        cur += c;
    }
    return {};
}

inline std::string trimmed (std::string s)
{
    const auto a = s.find_first_not_of (" \t\r\n");
    const auto b = s.find_last_not_of (" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr (a, b - a + 1);
}

// A float literal below 1 ("0.85f", ".7", "0.6"); anything else (1.0f, a name, an expression) is not one.
inline bool literalBelowOne (const std::string& arg)
{
    static const std::regex literal (R"(^([0-9]*\.?[0-9]+)f?$)");
    std::smatch m;
    const auto t = trimmed (arg);
    return std::regex_match (t, m, literal) && std::stod (m[1].str()) < 1.0;
}

struct Finding
{
    std::string where, what;
};

// Every drawFittedText / addFittedText / setMinimumHorizontalScale in `text` that asks for a scale literal below 1, and
// every withHorizontalScale / setHorizontalScale whose scale is worked out from a width (a font narrowed to fit).
inline std::vector<Finding> squeezes (const std::string& text, const std::string& file)
{
    std::vector<Finding> found;
    static const std::regex call (R"(\b(drawFittedText|addFittedText|setMinimumHorizontalScale|withHorizontalScale|setHorizontalScale)\s*\()");
    for (auto it = std::sregex_iterator (text.begin(), text.end(), call); it != std::sregex_iterator(); ++it)
    {
        const auto name = (*it)[1].str();
        const auto at = (std::size_t) it->position();
        const auto open = at + (std::size_t) it->length() - 1;
        const auto lineStart = text.rfind ('\n', at) + 1;
        const auto head = text.substr (lineStart, at - lineStart);
        if (head.find ("void ") != std::string::npos || head.find ("inline ") != std::string::npos || head.find ("//") != std::string::npos)
            continue; // (a declaration, or a comment)
        const auto args = callArguments (text, open);
        const auto before = at >= 2 ? text.substr (at - 2, 2) : std::string();
        const bool member = before == "->" || (! before.empty() && before.back() == '.');
        int scaleArg = -1;
        const auto n = (int) args.size();
        if (name == "setMinimumHorizontalScale")
            scaleArg = 0;
        else if (name == "addFittedText")
            scaleArg = n == 9 ? 8 : -1;
        else if (name == "drawFittedText")
            scaleArg = member ? (n == 5 ? 4 : n == 8 ? 7 : -1) : (n == 6 ? 5 : n == 9 ? 8 : -1); // (Graphics' own, or textcache's with g first)
        const auto line = std::to_string (1 + std::count (text.begin(), text.begin() + (std::ptrdiff_t) at, '\n'));
        if (scaleArg >= 0 && literalBelowOne (args[(std::size_t) scaleArg]))
            found.push_back ({ file + ":" + line, name + " (... " + trimmed (args[(std::size_t) scaleArg]) + ")" });
        if ((name == "withHorizontalScale" || name == "setHorizontalScale") && n == 1 && ! literalBelowOne (args[0]) && trimmed (args[0]) != "1.0f"
            && (args[0].find ("Width") != std::string::npos || args[0].find ("width") != std::string::npos))
            found.push_back ({ file + ":" + line, name + " (" + trimmed (args[0]) + ") narrows a font to fit" });
    }
    return found;
}
} // namespace textfit190ul

TEST (textfit190ul_the_finder_sees_a_squeeze)
{
    using namespace textfit190ul;
    // (the test's own finder, on samples: else it could pass by seeing nothing)
    CHECK (squeezes ("    g.drawFittedText (t, r, j, 1, 0.8f);\n", "a").size() == 1);
    CHECK (squeezes ("    g.drawFittedText (t, x, y, w, h, j, 2, .7);\n", "a").size() == 1);
    CHECK (squeezes ("    textcache::drawFittedText (g, t, r, j, 1, 0.85f);\n", "a").size() == 1);
    CHECK (squeezes ("    textcache::drawFittedText (g, t, x, y, w, h, j, 1,\n        0.6f);\n", "a").size() == 1);
    CHECK (squeezes ("    ga.addFittedText (f, t, 0.0f, 0.0f, w, h, j, 1, 0.9f);\n", "a").size() == 1);
    CHECK (squeezes ("    label.setMinimumHorizontalScale (0.7f);\n", "a").size() == 1);
    CHECK (squeezes ("    auto f = font.withHorizontalScale (juce::jmax (0.8f, box.getWidth() / natural));\n", "a").size() == 1);
    CHECK (squeezes ("    g.drawFittedText (t, r, j, 1, 1.0f);\n    g.drawFittedText (t, r, j, 2);\n", "a").empty());
    CHECK (squeezes ("    textcache::drawFittedText (g, t, r, j, 1);\n    label.setMinimumHorizontalScale (1.0f);\n", "a").empty());
    CHECK (squeezes ("    g.drawFittedText (tr (\"a, b\"), r, j, 1, 1.0f); // drawFittedText (x, 0.5f)\n", "a").empty());
}

TEST (textfit190ul_no_text_is_squeezed_to_fit)
{
    using namespace textfit190ul;
    const auto root = sourceRoot();
    if (root.empty())
    {
        std::printf ("  (skipped: the sources are not next to the tests)\n");
        return;
    }
    std::vector<Finding> found;
    int files = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator (root))
    {
        const auto ext = entry.path().extension().string();
        if (! entry.is_regular_file() || (ext != ".cpp" && ext != ".h" && ext != ".inc" && ext != ".mm"))
            continue;
        if (entry.path().filename() == "Round190ulCheck.inc") // (its control case draws a squeeze on purpose)
            continue;
        std::ifstream in (entry.path());
        std::stringstream text;
        text << in.rdbuf();
        ++files;
        for (auto& f : squeezes (text.str(), std::filesystem::relative (entry.path(), root).string()))
            found.push_back (std::move (f));
    }
    for (const auto& f : found)
        std::printf ("  squeezed text: %s %s\n", f.where.c_str(), f.what.c_str());
    CHECK (files > 300);
    CHECK (found.empty());
}
