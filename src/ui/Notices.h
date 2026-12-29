#pragma once

// Round 190qx (the owner's "make the options easy"): LYNX's notices — one consistent, non-blocking way to say that something
// happened ("Saved a copy for LYNX SHARE 0.1.31", "Couldn't open Serum: it isn't installed or hasn't been scanned"). A
// notice is a small card at the main window's lower right (never over the middle of the work, never modal, nothing to
// click away) and the same words in the hint bar; it goes by itself after a few seconds (a problem stays longer, the mouse
// over it keeps it), can carry one button (Show in folder, Plugin manager...), and × closes it at once. At most three show,
// newest at the bottom; one with the same `id` as a shown one replaces it. Nothing runs while none shows.
//
// Wording (OPTIONS.md, Notices): sentence case, what happened first, then what to do; no "Error" titles, no exclamation
// marks; names in the user's words (the plugin's name, the file's name).

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::ui
{
struct Notice
{
    enum class Kind { info, done, problem };
    Kind kind = Kind::info;
    juce::String text;       // one line: what happened
    juce::String detail;     // a second line: a file name, what to do (optional)
    juce::String actionText; // the button's caption (optional)
    std::function<void()> action;
    int holdMs = 0;          // 0: 6 s, a problem 10 s; < 0 (round 192e): until it is answered or closed
    juce::String id;         // the same id replaces the notice shown (e.g. "plugin.missing")
    // Round 190zg-c (audit K-errors 992535): the wiki page that explains it ("audio-setup"), shown as a "Help" link on the
    // card; empty: the page helpPageFor (id) names, if any
    juce::String help;
    // round 191u (c4, f1): a second, quieter button after the action ("Don't suggest again", "No more tips"); optional (last,
    // so the notices written as { kind, text, detail, ... } keep their fields)
    juce::String secondText;
    std::function<void()> second;
    // round 192e: closed with its x (not by a button, not replaced)
    std::function<void()> dismissed;
};

// Round 190zg-c: the wiki page (website/_src/wiki/<page>.md) for a notice id ("audio.deviceLost" -> "audio-setup"), or
// empty when there is none; and its address (https://lynx-share.com/wiki/<page>/, the site shows the user's language)
juce::String helpPageFor (const juce::String& noticeId);
juce::String wikiUrl (const juce::String& page);
// Round 190zg-c: the wiki page for a message box by its title (the English text or its translation): the export,
// render, freeze, save and copy failures; empty for any other box
juce::String helpPageForBox (const juce::String& title);
juce::String helpPageTableForChecks();
// Round 190zg-c (K-scaling 599de9): the one-time Interface size hint (MainComponent::offerInterfaceSize): `percent`
// offered, `use` applies it
Notice interfaceSizeNotice (int percent, std::function<void()> use);
// round 197a: `desktopPercent` > 0 = the Linux desktop is set to that scale and `percent` is the step nearest to it
Notice interfaceSizeNotice (int percent, int desktopPercent, std::function<void()> use); // (checks) every page the table names, space-separated

// Shows the notice in the window set by setNoticeHost (the main window), and its text in the hint bar. Message thread.
void notify (Notice notice);
// Closes the notice shown with this id, if any (round 190zo: the "Loading <plugin>..." note once the plugin is made)
void dismiss (const juce::String& id);
// Round 191p: the notices on the screen now, for a message thread about to wait. With docking on each card is a native child
// window of its own: painting the main window's pending parts (as the "Loading ..." note did) did not show it
void paintNoticesNow();
// Round 192a: whether the user has clicked the action of the notice with this id, for a message thread that waits and
// dispatches nothing (ui/WaitClick.h). The notice stays, its action is not run. And where that button is, on the screen.
bool noticeActionClicked (const juce::String& id);
juce::Rectangle<int> noticeActionArea (const juce::String& id);
// The window notices show in (the main window sets itself, and nullptr when it goes); several windows: the one in front.
void addNoticeHost (juce::Component* window);
void removeNoticeHost (juce::Component* window);
// The usual notices, worded once (OPTIONS.md, Notices)
// A plugin window can't open: the plugin isn't installed here or wasn't scanned (button: Plugin manager...)
void pluginNotLoaded (const juce::String& pluginName);
// A file was written ("Saved a copy for LYNX SHARE 0.1.31", the file; button: Show in folder)
void savedFile (const juce::String& what, const juce::File& file);
// The main window opens its Plugin manager with this (set by it)
inline std::function<void()> openPluginManager;

// (tests / shots) the cards shown, and closing them all
int shownNoticeCount();
// (round 192e) the lines a card's small text takes
int noticeDetailLines (const juce::String& text);
juce::Component* shownNotice (int index);
void clearNotices();
// (shots) a card alone, as notify() would show it
std::unique_ptr<juce::Component> makeNoticeCard (const Notice& notice);
} // namespace lynx::ui
