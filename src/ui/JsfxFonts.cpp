#include "ui/JsfxFonts.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <vector>

#include <ysfx.h>

#include "engine/SafeText.h"

namespace lynx::jsfx
{
namespace
{
// The fonts scripts ask for and what stands in for them where they are not installed: scripts are written on Windows, and
// a font as wide as theirs keeps the text inside its box. The first installed one of a row's list wins.
struct Family
{
    std::vector<const char*> asked, instead; // (not initializer_lists: those dangle once the table is made)
};
const std::vector<Family>& families()
{
    static const std::vector<Family> list {
        { { "arial", "helvetica", "helvetica neue", "calibri", "sans-serif", "ms sans serif", "ms shell dlg", "microsoft sans serif" },
          { "Arial", "Liberation Sans", "Arimo", "Helvetica", "Nimbus Sans", "FreeSans" } },
        { { "verdana", "tahoma", "geneva", "lucida grande", "lucida sans unicode", "trebuchet ms" },
          { "Verdana", "Tahoma", "DejaVu Sans", "Bitstream Vera Sans" } },
        { { "segoe ui", "open sans", "roboto", "franklin gothic medium" }, { "Segoe UI", "Open Sans", "Noto Sans", "Helvetica Neue" } },
        { { "courier new", "courier", "consolas", "lucida console", "monaco", "menlo", "monospace", "cascadia mono", "sf mono", "fixedsys", "terminal" },
          { "Consolas", "Menlo", "Courier New", "Liberation Mono", "Cousine", "DejaVu Sans Mono", "Noto Sans Mono" } },
        { { "times new roman", "times", "georgia", "cambria", "serif", "garamond" },
          { "Times New Roman", "Liberation Serif", "Tinos", "Times", "Georgia", "DejaVu Serif" } },
        { { "impact", "arial black", "haettenschweiler" }, { "Impact", "Arial Black", "Anton" } },
        { { "arial narrow" }, { "Arial Narrow", "Liberation Sans Narrow", "Open Sans Condensed" } },
    };
    return list;
}

juce::String installedFace (const juce::String& asked)
{
    static const auto installed = juce::Font::findAllTypefaceNames();
    if (asked.isEmpty())
        return {};
    const auto find = [] (const juce::String& name) -> juce::String {
        const auto i = installed.indexOf (name, true);
        return i >= 0 ? installed[i] : juce::String();
    };
    if (const auto same = find (asked); same.isNotEmpty())
        return same;
    const auto key = asked.toLowerCase();
    for (const auto& f : families())
        if (std::any_of (f.asked.begin(), f.asked.end(), [&] (const char* a) { return key == a; }))
            for (const auto* name : f.instead)
                if (const auto other = find (name); other.isNotEmpty())
                    return other;
    return {};
}

// One gfx_setfont font. Its typeface stays alive as long as LYNX runs (keep()): @gfx runs on a thread of its own, and the
// last owner of a typeface must not let it go there while the message thread makes one.
struct HostFont
{
    juce::Font font;
    int lineHeight = 0;
    bool underline = false;
};

void keep (const juce::Typeface::Ptr& face)
{
    static std::mutex lock;
    static std::vector<juce::Typeface::Ptr> faces;
    const std::scoped_lock hold (lock);
    if (std::find (faces.begin(), faces.end(), face) == faces.end())
        faces.push_back (face);
}

void* createFont (const char* face, int height, bool bold, bool italic, bool underline, char* actual, int actualSize, int* lineHeight)
{
    const auto size = juce::jlimit (1, 1024, std::abs (height));
    const auto asked = face != nullptr ? lynx::utf8text::toJuce (face).trim() : juce::String();
    auto name = installedFace (asked);
    if (name.isEmpty())
        name = juce::Font::getDefaultSansSerifFontName();
    auto options = juce::FontOptions (name, (float) size, (bold ? juce::Font::bold : 0) | (italic ? juce::Font::italic : 0));
    juce::Font font (options);
    if (height < 0) // (GDI: a negative height is the letters' size, without the room above and below them)
        font = font.withPointHeight ((float) size);
    const auto made = font.getTypefacePtr();
    if (made == nullptr)
        return nullptr;
    keep (made);
    auto host = std::make_unique<HostFont> (HostFont { font, juce::jmax (1, (int) std::ceil (font.getHeight() - 0.01f)), underline });
    if (actual != nullptr && actualSize > 0)
        made->getName().copyToUTF8 (actual, (size_t) actualSize);
    if (lineHeight != nullptr)
        *lineHeight = host->lineHeight;
    return host.release();
}

void destroyFont (void* font) { delete static_cast<HostFont*> (font); }

// A path's coverage into the mask
struct MaskWriter
{
    unsigned char* mask;
    int width, height;
    unsigned char* row = nullptr;

    void add (int x, int alpha) const
    {
        if (row != nullptr && x >= 0 && x < width)
            row[x] = (unsigned char) juce::jmin (255, (int) row[x] + alpha);
    }
    void setEdgeTableYPos (int y) { row = y >= 0 && y < height ? mask + (size_t) y * (size_t) width : nullptr; }
    void handleEdgeTablePixel (int x, int alpha) const { add (x, alpha); }
    void handleEdgeTablePixelFull (int x) const { add (x, 255); }
    void handleEdgeTableLine (int x, int w, int alpha) const
    {
        for (int i = juce::jmax (0, x); i < juce::jmin (width, x + w); ++i)
            add (i, alpha);
    }
    void handleEdgeTableLineFull (int x, int w) const { handleEdgeTableLine (x, w, 255); }
};

int drawGlyph (void* hostFont, unsigned int code, int left, unsigned char* mask, int width, int height)
{
    const auto& host = *static_cast<const HostFont*> (hostFont);
    if (code < 32 || width <= 0 || height <= 0)
        return 0;
    const auto text = juce::String::charToString ((juce::juce_wchar) code);
    juce::GlyphArrangement glyphs; // (a character this font does not have comes from another one)
    const auto baseline = std::round (host.font.getAscent());
    glyphs.addLineOfText (host.font, text, (float) left, baseline);
    const auto advance = juce::jmax (1, juce::roundToInt (juce::GlyphArrangement::getStringWidth (host.font, text)));
    juce::Path path;
    glyphs.createPath (path);
    if (host.underline)
        path.addRectangle ((float) left, juce::jmin (baseline + 1.0f, (float) (height - 1)), (float) advance, juce::jmax (1.0f, std::round (host.font.getHeight() / 16.0f)));
    const juce::Rectangle<int> area (0, 0, width, height);
    if (! path.isEmpty() && path.getBounds().intersects (area.toFloat()))
    {
        const juce::EdgeTable table (area, path, {});
        MaskWriter writer { mask, width, height };
        table.iterate (writer);
    }
    return advance;
}
} // namespace

const ysfx_lynx_font_host_s* fontHost()
{
    static const ysfx_lynx_font_host_t host { &createFont, &destroyFont, &drawGlyph };
    return &host;
}
} // namespace lynx::jsfx
