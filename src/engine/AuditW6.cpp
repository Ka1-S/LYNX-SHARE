// Round 190wy (audit 0.1.35 Wave 6): dispatch of the wave's headless routes (see AuditW6.h).
#include "engine/AuditW6.h"

namespace lynx::auditw6
{
int dispatch (const juce::StringArray& args)
{
    for (auto* run : { &runF, &runI, &runJ, &runL })
        if (const auto rc = run (args); rc >= 0)
            return rc;
    return -1;
}
} // namespace lynx::auditw6
