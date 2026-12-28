// Round 197a (research row 15): the yabridge helper's rules (core/Yabridge.h). The window itself: tests/round/yabridge197a.sh
// with a stand-in yabridgectl on a real Xvfb screen.

#include "core/Yabridge.h"

TEST (yabridge197a_rules)
{
    using namespace lynx::yabridge;
    const auto c = candidates ("/usr/local/bin:/usr/bin/::relative/bin:/opt/y", "/home/u");
    CHECK (c.size() == 4);
    CHECK (c.size() == 4 && c[0] == "/usr/local/bin/yabridgectl" && c[1] == "/usr/bin/yabridgectl" && c[2] == "/opt/y/yabridgectl"
           && c[3] == "/home/u/.local/share/yabridge/yabridgectl");
    CHECK (candidates ("", "").empty());
    CHECK (candidates ("", "/h").size() == 1);

    CHECK (bridged ("/home/u/.vst3/yabridge/Serum.vst3"));
    CHECK (bridged ("/home/u/.clap/yabridge/Vital.clap"));
    CHECK (bridged ("/home/u/.vst/yabridge/Kontakt.so"));
    CHECK (bridged ("/usr/lib/libyabridge-vst2.so"));
    CHECK (! bridged ("/usr/lib/vst3/Surge XT.vst3"));
    CHECK (! bridged ("/home/u/yabridgefan/x.vst3"));

    CHECK (syncCommandText ("/home/u/.local/share/yabridge/yabridgectl") == "'/home/u/.local/share/yabridge/yabridgectl' sync");
    CHECK (syncCommandText ("/a b/it's/yabridgectl") == "'/a b/it'\\''s/yabridgectl' sync");
}
