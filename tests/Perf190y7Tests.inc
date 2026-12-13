#include "core/CoveredBySibling.h"

// Round 190y7 (0.1.35 performance part 4): fewer repaints of things that did not change.
// - covered::behindOpaqueSibling (core/CoveredBySibling.h; ui::hiddenBehindOpaque, shared by the Playlist and now the
//   Channel rack): a view wholly under a later, visible, opaque sibling of itself or of a parent (a maximised panel's
//   frame) skips its live repaints. Checked on a small stand-in of juce::Component's tree.
// (The Playlist's and the Browser preview strip's waveform repaints and JUCE fix 89 are app / Windows code: checked by
// --uiperf's LYNX_UIPERF_DIRTY attribution and the Windows A C C A, round folder perf035d_190y7.)
namespace perf190y7
{
struct Box
{
    int x = 0, y = 0, w = 0, h = 0;
    bool contains (const Box& o) const { return o.x >= x && o.y >= y && o.x + o.w <= x + w && o.y + o.h <= y + h; }
};

struct Node
{
    Box bounds;
    bool visible = true, opaque = false;
    Node* parent = nullptr;
    std::vector<Node*> children;

    void add (Node& c, int at = -1)
    {
        c.parent = this;
        children.insert (at < 0 ? children.end() : children.begin() + at, &c);
    }
    void remove (Node& c)
    {
        children.erase (std::find (children.begin(), children.end(), &c));
        c.parent = nullptr;
    }
    const Node* getParentComponent() const { return parent; }
    int getIndexOfChildComponent (const Node* c) const { return (int) (std::find (children.begin(), children.end(), c) - children.begin()); }
    int getNumChildComponents() const { return (int) children.size(); }
    const Node* getChildComponent (int i) const { return children[(std::size_t) i]; }
    bool isVisible() const { return visible; }
    bool isOpaque() const { return opaque; }
    Box getBounds() const { return bounds; }
};
} // namespace perf190y7

TEST (perf190y7_behind_opaque_sibling)
{
    using perf190y7::Node;
    Node workspace, rackFrame, rack, cover, side;
    workspace.bounds = { 0, 0, 800, 600 };
    rackFrame.bounds = { 100, 100, 300, 200 };
    rack.bounds = { 0, 20, 300, 180 };
    workspace.add (rackFrame);
    rackFrame.add (rack);
    CHECK (! lynx::covered::behindOpaqueSibling (rack));

    // a maximised panel's frame: a later sibling, visible, opaque, over the whole rack frame
    cover.bounds = { 0, 0, 800, 600 };
    cover.opaque = true;
    workspace.add (cover);
    CHECK (lynx::covered::behindOpaqueSibling (rack));
    CHECK (lynx::covered::behindOpaqueSibling (rackFrame));
    CHECK (! lynx::covered::behindOpaqueSibling (cover));

    // not visible, not opaque, or not over all of it: the rack still shows
    cover.visible = false;
    CHECK (! lynx::covered::behindOpaqueSibling (rack));
    cover.visible = true;
    cover.opaque = false;
    CHECK (! lynx::covered::behindOpaqueSibling (rack));
    cover.opaque = true;
    cover.bounds = { 0, 0, 800, 250 }; // (the rack frame reaches y 300)
    CHECK (! lynx::covered::behindOpaqueSibling (rack));
    cover.bounds = { 0, 0, 800, 600 };
    CHECK (lynx::covered::behindOpaqueSibling (rack));

    // an earlier sibling (under the rack frame) never hides it
    workspace.remove (cover);
    workspace.add (cover, 0);
    CHECK (! lynx::covered::behindOpaqueSibling (rack));
    workspace.remove (cover);

    // an opaque sibling beside it (a floating window elsewhere) neither
    side.bounds = { 500, 100, 200, 200 };
    side.opaque = true;
    workspace.add (side);
    CHECK (! lynx::covered::behindOpaqueSibling (rack));
}
