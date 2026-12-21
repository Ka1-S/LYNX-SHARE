#pragma once

// Round 190xr (audit I-offline, row 1468): every web link LYNX SHARE opens goes through here. In offline mode
// (Settings › General, LYNX_OFFLINE, --offline: core/Offline.h) the web browser is not started; the link is copied
// instead and a box says so, with the address to paste. Header only (no new .cpp for the Windows zig build).
#include <juce_gui_basics/juce_gui_basics.h>
#include "core/Offline.h"
#include "platform/FileTypes.h"
#include "ui/I18n.h"

namespace lynx
{
// The box's text in offline mode (the selftest reads it).
inline juce::String offlineLinkText (const juce::String& url)
{
    return tr ("Offline mode is on, so LYNX SHARE did not open your web browser. The link is copied, to paste where you like:") + "\n\n" + url;
}

// True when the browser was asked to open the link.
inline bool openWebLink (const juce::String& url)
{
    if (url.trim().isEmpty())
        return false;
    if (! offline::enabled())
        return openLinkWithSystem (url); // (round 191t: the shell asked from a worker thread on Windows, platform/FileTypes.h)
    juce::SystemClipboard::copyTextToClipboard (url);
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Offline mode"), offlineLinkText (url));
    return false;
}
} // namespace lynx
