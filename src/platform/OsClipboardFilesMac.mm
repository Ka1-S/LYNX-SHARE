// Issue #366 (round 190tp): Finder's copied files on the general pasteboard (platform/OsClipboardFiles.h). Manual retain /
// release (-fno-objc-arc, as the other .mm files): everything here is autoreleased inside the pool.
#include <juce_core/juce_core.h>

#import <AppKit/AppKit.h>

namespace lynx::osclip
{
juce::StringArray macPasteboardFiles()
{
    juce::StringArray out;
    @autoreleasepool
    {
        NSPasteboard* board = [NSPasteboard generalPasteboard];
        NSArray* classes = [NSArray arrayWithObject:[NSURL class]];
        NSDictionary* options = [NSDictionary dictionaryWithObject:[NSNumber numberWithBool:YES] forKey:NSPasteboardURLReadingFileURLsOnlyKey];
        NSArray* urls = [board readObjectsForClasses:classes options:options];
        for (NSURL* url in urls)
            if ([url isFileURL] && [url path] != nil)
                out.add (juce::String::fromUTF8 ([[url path] UTF8String]));
    }
    return out;
}

juce::String macPasteboardChangeCount()
{
    return juce::String ((juce::int64) [[NSPasteboard generalPasteboard] changeCount]);
}
} // namespace lynx::osclip
