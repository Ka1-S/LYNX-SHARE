#include "ui/TextFitProbe.h"

#include <map>
#include <set>
#include <unordered_map>

namespace lynx::textfit
{
namespace
{
std::map<juce::String, juce::String>& middleShown()
{
    static std::map<juce::String, juce::String> shown; // shown text -> full text
    return shown;
}

// glyph id -> character, per typeface (a whole Basic Multilingual Plane walk, once per typeface and probe run)
class GlyphText
{
public:
    juce::String textOf (const juce::Font& font, juce::Span<const uint16_t> glyphs)
    {
        auto typeface = font.getTypefacePtr();
        if (typeface == nullptr)
            return {};
        auto& map = mapOf (typeface);
        juce::String text;
        for (auto g : glyphs)
            if (const auto it = map.find (g); it != map.end())
                text << juce::String::charToString (it->second);
            else
                text << "?";
        return text;
    }

private:
    std::unordered_map<uint16_t, juce::juce_wchar>& mapOf (const juce::Typeface::Ptr& typeface)
    {
        if (const auto it = maps.find (typeface.get()); it != maps.end())
            return it->second.second;
        auto& entry = maps[typeface.get()];
        entry.first = typeface;
        // ASCII first, so a glyph shared by two code points reads as the plain one
        for (juce::juce_wchar c = 0xffff; c >= 0x20; --c)
        {
            if (c >= 0xd800 && c <= 0xdfff)
                continue;
            if (const auto g = typeface->getNominalGlyphForCodepoint (c); g.has_value() && *g != 0 && *g <= 0xffff)
                entry.second[(uint16_t) *g] = c;
        }
        return entry.second;
    }

    std::unordered_map<const juce::Typeface*, std::pair<juce::Typeface::Ptr, std::unordered_map<uint16_t, juce::juce_wchar>>> maps;
};

// Forwards every call to `inner` (so the picture is the same) and keeps the glyph runs each GlyphArrangement::draw makes
// (it draws between a saveState and its restoreState) with where they land.
class ProbeContext final : public juce::LowLevelGraphicsContext
{
public:
    explicit ProbeContext (juce::LowLevelGraphicsContext& c) : inner (c) { states.push_back ({}); }

    struct Line
    {
        juce::String text;
        juce::Rectangle<float> area; // device pixels
    };
    std::vector<Line> lines;

    void finish()
    {
        while (! states.empty())
        {
            flush (states.back());
            states.pop_back();
        }
    }

    bool isVectorDevice() const override { return inner.isVectorDevice(); }
    void setOrigin (juce::Point<int> o) override
    {
        states.back().transform = juce::AffineTransform::translation ((float) o.x, (float) o.y).followedBy (states.back().transform);
        inner.setOrigin (o);
    }
    void addTransform (const juce::AffineTransform& t) override
    {
        states.back().transform = t.followedBy (states.back().transform);
        inner.addTransform (t);
    }
    float getPhysicalPixelScaleFactor() const override { return inner.getPhysicalPixelScaleFactor(); }
    bool clipToRectangle (const juce::Rectangle<int>& r) override { return inner.clipToRectangle (r); }
    bool clipToRectangleList (const juce::RectangleList<int>& r) override { return inner.clipToRectangleList (r); }
    void excludeClipRectangle (const juce::Rectangle<int>& r) override { inner.excludeClipRectangle (r); }
    void clipToPath (const juce::Path& p, const juce::AffineTransform& t) override { inner.clipToPath (p, t); }
    void clipToImageAlpha (const juce::Image& i, const juce::AffineTransform& t) override { inner.clipToImageAlpha (i, t); }
    bool clipRegionIntersects (const juce::Rectangle<int>& r) override { return inner.clipRegionIntersects (r); }
    juce::Rectangle<int> getClipBounds() const override { return inner.getClipBounds(); }
    bool isClipEmpty() const override { return inner.isClipEmpty(); }
    void saveState() override
    {
        states.push_back ({ states.back().transform, {} });
        inner.saveState();
    }
    void restoreState() override
    {
        if (states.size() > 1)
        {
            flush (states.back());
            states.pop_back();
        }
        inner.restoreState();
    }
    void beginTransparencyLayer (float opacity) override
    {
        states.push_back ({ states.back().transform, {} });
        inner.beginTransparencyLayer (opacity);
    }
    void endTransparencyLayer() override
    {
        if (states.size() > 1)
        {
            flush (states.back());
            states.pop_back();
        }
        inner.endTransparencyLayer();
    }
    void setFill (const juce::FillType& f) override { inner.setFill (f); }
    void setOpacity (float o) override { inner.setOpacity (o); }
    void setInterpolationQuality (juce::Graphics::ResamplingQuality q) override { inner.setInterpolationQuality (q); }
    void fillAll() override { inner.fillAll(); }
    void fillRect (const juce::Rectangle<int>& r, bool replace) override { inner.fillRect (r, replace); }
    void fillRect (const juce::Rectangle<float>& r) override { inner.fillRect (r); }
    void fillRectList (const juce::RectangleList<float>& r) override { inner.fillRectList (r); }
    void fillPath (const juce::Path& p, const juce::AffineTransform& t) override { inner.fillPath (p, t); }
    void drawRect (const juce::Rectangle<float>& r, float thickness) override { inner.drawRect (r, thickness); }
    void strokePath (const juce::Path& p, const juce::PathStrokeType& s, const juce::AffineTransform& t) override { inner.strokePath (p, s, t); }
    void drawImage (const juce::Image& i, const juce::AffineTransform& t) override { inner.drawImage (i, t); }
    void drawLine (const juce::Line<float>& l) override { inner.drawLine (l); }
    void drawLineWithThickness (const juce::Line<float>& l, float thickness) override { inner.drawLineWithThickness (l, thickness); }
    void setFont (const juce::Font& f) override { inner.setFont (f); }
    const juce::Font& getFont() override { return inner.getFont(); }
    void drawGlyphs (juce::Span<const uint16_t> glyphs, juce::Span<const juce::Point<float>> positions, const juce::AffineTransform& t) override
    {
        inner.drawGlyphs (glyphs, positions, t);
        if (glyphs.empty() || positions.empty())
            return;
        const auto& font = inner.getFont();
        const auto full = t.followedBy (states.back().transform);
        const auto first = positions.front().transformedBy (full);
        const auto last = positions.back().transformedBy (full);
        const auto height = font.getHeight() * std::sqrt (std::abs (full.getDeterminant()));
        const auto right = juce::jmax (first.x, last.x) + height * 0.6f;
        const juce::Rectangle<float> area (juce::jmin (first.x, last.x), juce::jmin (first.y, last.y) - height * 0.8f,
                                           right - juce::jmin (first.x, last.x), height);
        auto& run = states.back().pending;
        run.text << glyphText.textOf (font, glyphs);
        run.area = run.area.isEmpty() ? area : run.area.getUnion (area);
    }
    void drawRoundedRectangle (const juce::Rectangle<float>& r, float c, float t) override { inner.drawRoundedRectangle (r, c, t); }
    void fillRoundedRectangle (const juce::Rectangle<float>& r, float c) override { inner.fillRoundedRectangle (r, c); }
    void drawEllipse (const juce::Rectangle<float>& r, float t) override { inner.drawEllipse (r, t); }
    void fillEllipse (const juce::Rectangle<float>& r) override { inner.fillEllipse (r); }
    uint64_t getFrameId() const override { return inner.getFrameId(); }

private:
    struct State
    {
        juce::AffineTransform transform;
        Line pending;
    };

    void flush (State& s)
    {
        if (s.pending.text.isNotEmpty())
            lines.push_back (s.pending);
        s.pending = {};
    }

    juce::LowLevelGraphicsContext& inner;
    std::vector<State> states;
    GlyphText& glyphText = sharedGlyphText(); // (kept between runs: a typeface's map is made once)
    static GlyphText& sharedGlyphText()
    {
        static GlyphText g;
        return g;
    }
};

juce::Component* deepestShowingAt (juce::Component& root, juce::Point<int> p)
{
    juce::Component* found = &root;
    auto local = p; // in `found`'s coordinates
    for (;;)
    {
        juce::Component* next = nullptr;
        for (int i = found->getNumChildComponents(); --i >= 0;)
        {
            auto* child = found->getChildComponent (i);
            // (a see-through overlay over the whole window, as the Dance stage, does not take the point: its hitTest
            // says so, and the text under it belongs to what it covers)
            if (child->isVisible() && child->getBounds().contains (local) && child->hitTest (local.x - child->getX(), local.y - child->getY()))
            {
                next = child;
                break;
            }
        }
        if (next == nullptr)
            return found;
        local -= next->getPosition();
        found = next;
    }
}
} // namespace

void noteMiddleCut (const juce::String& shown, const juce::String& full)
{
    if (probing() && juce::MessageManager::getInstanceWithoutCreating() != nullptr
        && juce::MessageManager::getInstanceWithoutCreating()->isThisTheMessageThread())
        middleShown()[shown] = full;
}

juce::String pathOf (const juce::Component& root, const juce::Component* c)
{
    juce::String path;
    for (auto* p = c; p != nullptr && p != &root; p = p->getParentComponent())
    {
        auto name = p->getName();
        if (name.isEmpty())
            name = p->getTitle();
        if (name.isNotEmpty())
            path = name + (path.isEmpty() ? "" : "/") + path;
    }
    if (path.isEmpty() && c != nullptr)
        path = juce::String (typeid (*c).name());
    return path;
}

std::vector<Cut> paintedCuts (juce::Component& root, float scale)
{
    std::vector<Cut> cuts;
    if (root.getWidth() <= 0 || root.getHeight() <= 0)
        return cuts;
    scale = juce::jlimit (0.5f, 4.0f, scale);
    middleShown().clear();
    probingFlag() = true;
    std::vector<ProbeContext::Line> lines;
    {
        juce::Image image (juce::Image::ARGB, juce::roundToInt ((float) root.getWidth() * scale), juce::roundToInt ((float) root.getHeight() * scale), true,
                           juce::SoftwareImageType());
        auto inner = image.createLowLevelContext();
        ProbeContext probe (*inner);
        {
            juce::Graphics g (probe);
            g.addTransform (juce::AffineTransform::scale (scale));
            root.paintEntireComponent (g, true);
        }
        probe.finish();
        lines = std::move (probe.lines);
    }
    probingFlag() = false;

    const auto ellipsis = juce::String::charToString ((juce::juce_wchar) 0x2026);
    std::set<std::pair<const juce::Component*, juce::String>> seen;
    for (const auto& line : lines)
    {
        Cut cut;
        if (const auto it = middleShown().find (line.text); it != middleShown().end())
            cut.kind = "middle", cut.full = it->second;
        else if (line.text.contains (ellipsis))
            cut.kind = "ellipsis";
        else
            continue;
        cut.text = line.text;
        cut.area = (line.area / scale).getSmallestIntegerContainer();
        cut.component = deepestShowingAt (root, cut.area.getCentre());
        if (seen.insert ({ cut.component, cut.text }).second)
            cuts.push_back (std::move (cut));
    }
    middleShown().clear();
    return cuts;
}
} // namespace lynx::textfit
