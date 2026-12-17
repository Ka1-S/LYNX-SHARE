#pragma once

#include <functional>
#include <cstdint>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
// A small non-modal window that owns `content`, stays above the main window and deletes itself when
// closed (close button or Esc). Used by the note tool dialogs, the undo history and the quick-add palette.
// `key` identifies the window: opening another with the same key closes the previous one.
// `resizable` (round 190nw, the Tracker): the window can be resized, down to a third of the content's size.
juce::DocumentWindow* openToolWindow (std::unique_ptr<juce::Component> content, const juce::String& title, const juce::String& key = {},
                                      bool resizable = false, bool show = true);

// Issue #244 (round 190oq): `c` (a search box) takes the keyboard focus when its tool window opens, so typing goes
// straight into it. Marks the component; openToolWindow gives it the focus once the window shows (and once more right
// after, as the window's activation arrives on some systems only then).
void focusOnOpen (juce::Component& c);
// The component marked with focusOnOpen inside `root`, or nullptr (tests / shots).
juce::Component* focusOnOpenTarget (juce::Component& root);

// Closes the tool window that holds `content` (from inside it, e.g. an Accept button).
void closeToolWindowOf (juce::Component& content);

// Deletes every tool window now (the main window is closing).
void closeAllToolWindows();

// The open tool window with this key, or nullptr.
juce::DocumentWindow* findToolWindow (const juce::String& key);

// Round 190wt (audit W3 UX-audioEditor-C01): content with work that would be lost (the audio editor's unsent edits)
// answers before its tool window closes by the close button or Esc. Return false: close now; true: the content took
// over (it asks the user) and calls `close` itself if the window should go after all.
struct CloseGuard
{
    virtual ~CloseGuard() = default;
    virtual bool askBeforeClose (std::function<void()> close) = 0;
};
// The tool window that holds `content` asks its guard first (as its close button does); for tests and menus.
void requestCloseToolWindowOf (juce::Component& content);

// Round 190wt (audit W3 C-workspace / K-layoutPattern "tool windows don't reopen where they were"): a tool window opens
// where the last one of its kind was closed (the key's kind, before its first ':', e.g. "audioeditor"), at that size
// when it is resizable; kept in the settings folder (window-places.txt), so it holds across starts. Off screen: centred.
// The place of a kind (empty: none yet) and forgetting them all (tests).
juce::Rectangle<int> rememberedToolWindowPlace (const juce::String& key);
void forgetToolWindowPlace (const juce::String& key); // (that kind's only)
// Round 190xm (#438, #453): closes the open tool window with this key (false: none was open)
bool closeToolWindow (const juce::String& key);
// A number that changes whenever a tool window opens or closes (the pinned actions' lit states follow their windows)
std::uint64_t toolWindowsStamp() noexcept;

// Round 190zp-c (K-layoutPattern 3ef80d, FL: a project opens with its windows where they were): the tool windows' places
// and which were open are kept PER PROJECT and PER LAYOUT STYLE, per user (project-views.json, "toolWindows.<style>"; never
// in the .lynx). The main window calls toolWindowsProjectOpened when a project opens (its places come first, the windows
// it had open reopen, the reopenable ones it had closed close), toolWindowsRemember before a project goes away or is
// saved, and toolWindowsStyleChanged on a layout switch. `reopener` (the main window's): (kind, queryOnly) → whether that
// kind can be reopened; with queryOnly false it also opens it.
juce::var toolWindowsState();
void restoreToolWindowsState (const juce::var& state);
void setToolWindowReopener (std::function<bool (const juce::String& kind, bool queryOnly)> reopener);
std::function<bool (const juce::String& kind, bool queryOnly)> toolWindowReopener(); // (checks put it back)
void toolWindowsProjectOpened (const juce::File& project, int style);
void toolWindowsRemember (const juce::File& project, int style);
void toolWindowsStyleChanged (int from, int to);
} // namespace lynx
