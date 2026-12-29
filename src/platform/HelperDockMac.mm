// Issue #385 (round 190ur): LYNX's helper processes stay out of macOS's Dock and App Switcher (platform/HelperDock.h,
// core/HelperDock.h). Manual retain / release (-fno-objc-arc, as the other .mm files): nothing here is kept.
#include <juce_events/juce_events.h>

#include "platform/HelperDock.h"
#include "core/HelperDock.h"
#include "engine/PluginSandbox.h"

#import <AppKit/AppKit.h>
#import <objc/runtime.h>

namespace lynx::platform
{
namespace
{
NSApplicationActivationPolicy toNs (helperdock::Policy p)
{
    return p == helperdock::Policy::prohibited ? NSApplicationActivationPolicyProhibited : NSApplicationActivationPolicyAccessory;
}
} // namespace

const char* applyHelperDockPolicy (const juce::String& commandLine)
{
    std::vector<std::string> args;
    for (const auto& a : juce::StringArray::fromTokens (commandLine, true))
        args.push_back (a.unquoted().toStdString());
    const auto policy = helperdock::forArgs (args, pluginSandboxId);
    if (policy == helperdock::Policy::regular)
        return helperdock::name (policy);
    const auto ns = toNs (policy);
    @autoreleasepool
    {
        // (JUCE made NSApp before initialise(); the bundle's Info.plist makes it a regular app until it is told otherwise)
        [[NSApplication sharedApplication] setActivationPolicy: ns];
    }
    // the event loop's first message runs after [NSApp run]'s finishLaunching: the policy once more, in case finishing the
    // launch put the bundle's own back
    juce::MessageManager::callAsync ([ns] {
        @autoreleasepool
        {
            if ([NSApp activationPolicy] != ns)
                [NSApp setActivationPolicy: ns];
        }
    });
    return helperdock::name (policy);
}

namespace
{
std::function<void()>& openedAgainThen()
{
    static std::function<void()> f;
    return f;
}
// (NSApplication's own question to its delegate, which JUCE's has no answer to: YES = what it does without one)
BOOL shouldHandleReopen (id, SEL, NSApplication*, BOOL)
{
    if (const auto then = openedAgainThen())
    {
        juce::MessageManager::callAsync (then);
        return NO;
    }
    return YES;
}
} // namespace

void shownInDock (bool shown, std::function<void()> openedAgain)
{
    JUCE_ASSERT_MESSAGE_THREAD
    openedAgainThen() = shown ? std::function<void()>() : std::move (openedAgain);
    @autoreleasepool
    {
        if (id delegate = [NSApp delegate]; delegate != nil && ! [delegate respondsToSelector: @selector (applicationShouldHandleReopen:hasVisibleWindows:)])
        {
            const auto types = std::string (@encode (BOOL)) + "@:@" + @encode (BOOL);
            class_addMethod ([delegate class], @selector (applicationShouldHandleReopen:hasVisibleWindows:), (IMP) shouldHandleReopen, types.c_str());
            [NSApp setDelegate: nil]; // (it asks a delegate once what it can answer: set again, it asks again)
            [NSApp setDelegate: delegate];
        }
        [NSApp setActivationPolicy: shown ? NSApplicationActivationPolicyRegular : NSApplicationActivationPolicyAccessory];
    }
}

int activationPolicyOf (int pid)
{
    @autoreleasepool
    {
        NSRunningApplication* app = [NSRunningApplication runningApplicationWithProcessIdentifier: (pid_t) pid];
        if (app == nil)
            return -1;
        switch ([app activationPolicy])
        {
            case NSApplicationActivationPolicyRegular: return 0;
            case NSApplicationActivationPolicyAccessory: return 1;
            case NSApplicationActivationPolicyProhibited: return 2;
        }
        return -1;
    }
}
} // namespace lynx::platform
