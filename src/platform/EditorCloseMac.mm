// Issue #495 (round 190xm): see platform/EditorClose.h. Manual retain / release (-fno-objc-arc, as the other .mm files).
#include "platform/EditorClose.h"

#import <AppKit/AppKit.h>

namespace lynx::platform
{
void releasePluginViewFocus (void* hostView) noexcept
{
    @autoreleasepool
    {
        @try
        {
            auto* host = (NSView*) hostView;
            NSWindow* window = host != nil ? [host window] : nil;
            if (window == nil)
                return;
            NSResponder* responder = [window firstResponder];
            if (responder == nil || responder == host || responder == window)
                return;
            // a view of another window can't be this window's first responder; a non-view responder (a plugin's view
            // controller) is handed over too
            if ([responder isKindOfClass: [NSView class]] && ! [(NSView*) responder isDescendantOf: host])
                return;
            if (! [window makeFirstResponder: host])
                [window makeFirstResponder: nil];
        }
        @catch (NSException*)
        {
        }
    }
}
} // namespace lynx::platform
