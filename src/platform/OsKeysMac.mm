// Issue #378 (round 190uk): macOS's reserved keys reach the system (ui/OsKeysUi.h). A local key monitor sees each key
// before any LYNX window (JUCE's view, a text field, the typing keyboard); for the app menu's and the window keys it does
// the system's job and drops the key. Manual retain / release (-fno-objc-arc, as the other .mm files).
#include <juce_gui_basics/juce_gui_basics.h>

#include <cctype>
#include <cstring>

#include "ui/OsKeysUi.h"

#import <AppKit/AppKit.h>

namespace lynx::oskeysui
{
namespace
{
id monitor = nil;

// macOS's virtual key codes (Carbon's kVK_*) of the keys that have no character of their own
int keyOfCode (unsigned short code)
{
    switch (code)
    {
        case 0x30: return keys::tab;
        case 0x35: return keys::escape;
        case 0x31: return keys::space;
        case 0x24: return keys::enter;
        case 0x33: return keys::backspace;
        case 0x75: return keys::del;
        case 0x7e: return keys::up;
        case 0x7d: return keys::down;
        case 0x7b: return keys::left;
        case 0x7c: return keys::right;
        case 0x73: return keys::home;
        case 0x77: return keys::end;
        case 0x74: return keys::pageUp;
        case 0x79: return keys::pageDown;
        case 0x7a: return keys::f1;
        case 0x78: return keys::f2;
        case 0x63: return keys::f3;
        case 0x76: return keys::f4;
        case 0x60: return keys::f5;
        case 0x61: return keys::f6;
        case 0x62: return keys::f7;
        case 0x64: return keys::f8;
        case 0x65: return keys::f9;
        case 0x6d: return keys::f10;
        case 0x67: return keys::f11;
        case 0x6f: return keys::f12;
        default: return 0;
    }
}

oskeys::Raw rawFrom (NSString* chars, NSEventModifierFlags flags, unsigned short code)
{
    oskeys::Raw r;
    r.shift = (flags & NSEventModifierFlagShift) != 0;
    r.control = (flags & NSEventModifierFlagControl) != 0;
    r.alt = (flags & NSEventModifierFlagOption) != 0;
    r.command = (flags & NSEventModifierFlagCommand) != 0;
    r.fn = (flags & NSEventModifierFlagFunction) != 0;
    r.key = keyOfCode (code);
    if (r.key == 0 && chars != nil && [chars length] > 0)
    {
        const auto c = (int) [chars characterAtIndex: 0];
        if (c > ' ' && c < 0x7f)
        {
            r.key = std::toupper (c);
            // charactersIgnoringModifiers keeps Shift: ⇧⌘3 gives '#', ⇧⌘` gives '~' (the US layout's key again, as
            // chordFromKeyPress does)
            static constexpr const char* shifted = ")!@#$%^&*(?_+{}|:\"<>~";
            static constexpr const char* plain = "0123456789/-=[]\\;',.`";
            if (const auto* at = std::strchr (shifted, r.key); r.shift && at != nullptr)
                r.key = plain[at - shifted];
        }
    }
    if (! (r.key >= 'A' && r.key <= 'Z'))
        r.fn = false; // (macOS sets Fn with the arrows and the F-keys)
    return r;
}

NSArray* cyclableWindows()
{
    NSMutableArray* out = [NSMutableArray array];
    for (NSWindow* w in [NSApp orderedWindows])
        if ([w isVisible] && ! [w isMiniaturized] && [w canBecomeKeyWindow])
            [out addObject: w];
    return out;
}
} // namespace

oskeys::Raw macRawForCheck (const char* chars, unsigned long flags, unsigned short code)
{
    @autoreleasepool
    {
        return rawFrom ([NSString stringWithUTF8String: chars != nullptr ? chars : ""], (NSEventModifierFlags) flags, code);
    }
}

bool macInstallMonitor()
{
    if (monitor != nil)
        return true;
    monitor = [NSEvent addLocalMonitorForEventsMatchingMask: NSEventMaskKeyDown
                                                    handler: ^NSEvent* (NSEvent* event) {
                                                        const auto raw = rawFrom ([event charactersIgnoringModifiers], [event modifierFlags], [event keyCode]);
                                                        if (raw.key != 0 && takeMacKey (raw))
                                                            return nil; // (done: no window gets the key)
                                                        return event;
                                                    }];
    [monitor retain]; // (kept for the process's life: never removed)
    return monitor != nil;
}

void macDo (oskeys::Job job)
{
    using J = oskeys::Job;
    NSWindow* key = [NSApp keyWindow] != nil ? [NSApp keyWindow] : [NSApp mainWindow];
    switch (job)
    {
        case J::hide: [NSApp hide: nil]; break;
        case J::hideOthers: [NSApp hideOtherApplications: nil]; break;
        case J::minimise:
            if (key != nil)
                [key miniaturize: nil];
            break;
        case J::minimiseAll:
            for (NSWindow* w in cyclableWindows())
                [w miniaturize: nil];
            break;
        case J::fullScreen:
            if (key != nil)
            {
                [key setCollectionBehavior: ([key collectionBehavior] | NSWindowCollectionBehaviorFullScreenPrimary)
                                            & ~(NSWindowCollectionBehavior) NSWindowCollectionBehaviorFullScreenAuxiliary];
                [key toggleFullScreen: nil];
            }
            break;
        case J::cycleWindows:
        {
            // the backmost of the app's windows comes to the front: pressed again and again, each one in turn
            NSArray* windows = cyclableWindows();
            if ([windows count] > 1)
                [(NSWindow*) [windows lastObject] makeKeyAndOrderFront: nil];
            break;
        }
        default: break;
    }
}

// Round 192a (ui/WaitClick.cpp): the left clicks (mouse up) of the session so far, and those that wait in LYNX's queue thrown away
unsigned int macClicksSoFar() { return CGEventSourceCounterForEventType (kCGEventSourceStateCombinedSessionState, kCGEventLeftMouseUp); }
void macDropWaitingClicks() { [NSApp discardEventsMatchingMask: NSEventMaskLeftMouseDown | NSEventMaskLeftMouseUp beforeEvent: nil]; }
bool macEscapeIsDown() { return CGEventSourceKeyState (kCGEventSourceStateCombinedSessionState, 53 /* kVK_Escape */); }
void macDropWaitingKeys() { [NSApp discardEventsMatchingMask: NSEventMaskKeyDown | NSEventMaskKeyUp beforeEvent: nil]; }
} // namespace lynx::oskeysui
