#pragma once

// Issue #366 (round 190tp): the files on the system clipboard (a file manager's Copy), for Ctrl+V (core/OsPaste.h has the
// rules). JUCE's SystemClipboard gives text only, so each system is read here:
//   Windows  CF_HDROP (Explorer's Copy); the change token is GetClipboardSequenceNumber
//   macOS    NSPasteboard's file URLs (Finder's Copy); the token is the pasteboard's changeCount
//            (platform/OsClipboardFilesMac.mm)
//   Linux    X11's CLIPBOARD as text/uri-list, then x-special/gnome-copied-files (Files, Dolphin, Thunar, Nemo...;
//            a Wayland session runs LYNX through XWayland); the token is the owner and the list itself
//   all      the clipboard's text when it is only file:// URIs or absolute paths (the fallback)
// Only files that exist are returned. Message thread only.

#include <functional>

#include <juce_core/juce_core.h>

namespace lynx::osclip
{
// The files on the system clipboard, absolute paths, in the order they were copied; empty when there are none. In a test
// run (LYNX_TEST_MODE: the clipboard belongs to the person at the computer) nothing is read unless
// LYNX_SYSTEM_CLIPBOARD=1, a check allows it (allowInTestRun) or a provider is set (setProviderForChecks).
juce::StringArray files();

// A value that changes whenever the system clipboard changes.
juce::String changeToken();

// After LYNX's own copy (windowclip::publish): a later paste takes the system's files only if the clipboard changed since.
void noteOwnCopy();

// The files a Ctrl+V takes instead of LYNX's own clipboard (ospaste::choose), or empty: LYNX's clipboard pastes.
// `accepts` keeps only the files the view can place (a drop's isInterestedInFileDrag).
juce::StringArray filesToPaste (bool lynxHasContent, const std::function<bool (const juce::String&)>& accepts);

// The platform readers on their own, for the checks (the same code files() runs).
juce::StringArray readSystemFiles();    // CF_HDROP / NSPasteboard / X11 targets, no fallback
juce::StringArray filesOfText (const juce::String& text); // the text fallback's parse (existing files only)

// Checks: read the real clipboard in a test run (the round's own X server), or replace the reader.
void allowInTestRun (bool allow);
void setProviderForChecks (std::function<juce::StringArray()> provider, std::function<juce::String()> token = {});

// Checks (X11): another X connection owns CLIPBOARD and offers `content` as `target` ("text/uri-list"...), as a file
// manager does. "" when it runs; otherwise why it was skipped (a desktop's display such as WSLg's, which hands the
// clipboard to Windows, or an owner already there: somebody's copy is never replaced).
juce::String startFakeOwnerForChecks (const juce::String& target, const juce::String& content);
int fakeOwnerAnswersForChecks();
void stopFakeOwnerForChecks();
// Checks (Windows): a CF_HDROP block built in memory (wide and ANSI names) decoded as the clipboard's is; "" = right
juce::String hdropSelfTestForChecks();

#if JUCE_WINDOWS
// The files of a CF_HDROP handle (a DROPFILES block): what the clipboard reader decodes. For the checks, which build one
// without touching the clipboard.
juce::StringArray filesOfHdrop (void* hdrop);
#endif
} // namespace lynx::osclip
