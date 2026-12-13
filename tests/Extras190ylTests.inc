// Round 190yl (audit K-lynxExtras b44a9d): the LYNX extras page's intro names the defaults that change the sound from
// extras::soundOn, and the gesture extras on by default say so on their lines from extras::gestureOn. These checks keep
// both lists true: every id is an extra and on by default, and the extras known to change the sound or a gesture are in.

#include "core/ExtrasDefaults.h"

TEST (extras190yl_page_lists_are_true)
{
    using namespace lynx::extras;
    const auto known = [] (std::string_view id) {
        for (const auto& item : items)
            if (item.id == id)
                return true;
        return false;
    };
    for (const auto id : gestureOn)
    {
        CHECK (known (id));
        CHECK (defaultOn (id));
    }
    for (const auto id : soundOn)
    {
        CHECK (known (id));
        CHECK (defaultOn (id));
        CHECK (! gestureDefault (id));
    }
    // the four on by default that change what is heard (EXTRAS-2.md § 7 named two; 190ug and 190te added the others)
    for (const auto id : { "general.stretchedClipsLoop", "simple.loopDetect", "audio.autoWarpDropClipLaunch", "plugins.latencyTransportOther" })
        CHECK (soundDefault (id));
    // FL's own two are not LYNX gestures
    CHECK (! gestureDefault ("general.escCloses"));
    CHECK (! gestureDefault ("general.startPage"));
    // nothing in FL-exact is on because of these lists
    for (const auto id : gestureOn)
        CHECK (! flExactOn (id));
}
