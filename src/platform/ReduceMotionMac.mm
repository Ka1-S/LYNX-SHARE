// Issue #520 (round 190zp): macOS's System Settings › Accessibility › Display › "Reduce motion", read for ui/Motion.h's
// "Reduce motion: Follow system" (skin::osReducedMotion). Manual retain / release (-fno-objc-arc): nothing is kept.
#import <AppKit/AppKit.h>

extern "C" bool lynxMacReduceMotion()
{
    @autoreleasepool
    {
        NSWorkspace* workspace = [NSWorkspace sharedWorkspace];
        if ([workspace respondsToSelector:@selector (accessibilityDisplayShouldReduceMotion)])
            return [workspace accessibilityDisplayShouldReduceMotion] ? true : false;
        return false;
    }
}
