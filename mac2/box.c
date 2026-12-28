// box list            every window of LYNX, front to back: number, layer, on this screen now or not, place, name
// box click <x> <y>   a mouse click there
// box key <code> [cmd] a key press (43 = the comma), with the command key held
// box scroll <x> <y> <lines> [pixel]  the mouse moved there, then the wheel turned (lines < 0: towards the end; pixel: in pixels, as a trackpad or a smooth mouse sends it)
// box type <text>     the text typed, one key press per character
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static int num (CFDictionaryRef d, CFStringRef k) { int v = -1; CFTypeRef n = CFDictionaryGetValue (d, k); if (n) CFNumberGetValue (n, kCFNumberIntType, &v); return v; }
int main (int argc, char** argv)
{
    if (argc > 3 && ! strcmp (argv[1], "click"))
    {
        CGPoint p = CGPointMake (atof (argv[2]), atof (argv[3]));
        CGEventRef m = CGEventCreateMouseEvent (NULL, kCGEventMouseMoved, p, 0), d = CGEventCreateMouseEvent (NULL, kCGEventLeftMouseDown, p, 0), u = CGEventCreateMouseEvent (NULL, kCGEventLeftMouseUp, p, 0);
        CGEventPost (kCGHIDEventTap, m); usleep (100000); CGEventPost (kCGHIDEventTap, d); usleep (80000); CGEventPost (kCGHIDEventTap, u); return 0;
    }
    if (argc > 4 && ! strcmp (argv[1], "scroll"))
    {
        CGPoint p = CGPointMake (atof (argv[2]), atof (argv[3]));
        CGEventRef m = CGEventCreateMouseEvent (NULL, kCGEventMouseMoved, p, 0), w = CGEventCreateScrollWheelEvent (NULL, argc > 5 && ! strcmp (argv[5], "pixel") ? kCGScrollEventUnitPixel : kCGScrollEventUnitLine, 1, atoi (argv[4]));
        CGEventPost (kCGHIDEventTap, m); usleep (100000); CGEventSetLocation (w, p); CGEventPost (kCGHIDEventTap, w); usleep (150000); return 0;
    }
    if (argc > 2 && ! strcmp (argv[1], "type"))
    {
        CFStringRef t = CFStringCreateWithCString (NULL, argv[2], kCFStringEncodingUTF8);
        for (CFIndex i = 0; t && i < CFStringGetLength (t); ++i)
        {
            UniChar c = CFStringGetCharacterAtIndex (t, i);
            CGEventRef d = CGEventCreateKeyboardEvent (NULL, 0, true), u = CGEventCreateKeyboardEvent (NULL, 0, false);
            CGEventKeyboardSetUnicodeString (d, 1, &c); CGEventKeyboardSetUnicodeString (u, 1, &c);
            CGEventPost (kCGHIDEventTap, d); usleep (40000); CGEventPost (kCGHIDEventTap, u); usleep (40000);
        }
        return 0;
    }
    if (argc > 2 && ! strcmp (argv[1], "key"))
    {
        CGKeyCode k = (CGKeyCode) atoi (argv[2]); CGEventFlags f = argc > 3 && ! strcmp (argv[3], "cmd") ? kCGEventFlagMaskCommand : 0;
        CGEventRef d = CGEventCreateKeyboardEvent (NULL, k, true), u = CGEventCreateKeyboardEvent (NULL, k, false);
        CGEventSetFlags (d, f); CGEventSetFlags (u, f);
        CGEventPost (kCGHIDEventTap, d); usleep (80000); CGEventPost (kCGHIDEventTap, u); return 0;
    }
    CFArrayRef a = CGWindowListCopyWindowInfo (kCGWindowListOptionAll, 0);
    for (CFIndex i = 0; i < CFArrayGetCount (a); ++i)
    {
        CFDictionaryRef w = CFArrayGetValueAtIndex (a, i); char o[200] = "", n[200] = ""; CGRect r = CGRectZero;
        CFStringRef s = CFDictionaryGetValue (w, kCGWindowOwnerName), t = CFDictionaryGetValue (w, kCGWindowName);
        if (s) CFStringGetCString (s, o, sizeof o, kCFStringEncodingUTF8);
        if (! strstr (o, "LYNX")) continue;
        if (t) CFStringGetCString (t, n, sizeof n, kCFStringEncodingUTF8);
        CGRectMakeWithDictionaryRepresentation (CFDictionaryGetValue (w, kCGWindowBounds), &r);
        if (r.size.width < 60 || r.size.height < 60) continue;
        CFBooleanRef on = CFDictionaryGetValue (w, kCGWindowIsOnscreen);
        printf ("    window %d layer %d %s %.0f,%.0f %.0fx%.0f \"%s\"\n", num (w, kCGWindowNumber), num (w, kCGWindowLayer), on && CFBooleanGetValue (on) ? "on screen " : "NOT on screen", r.origin.x, r.origin.y, r.size.width, r.size.height, n);
    }
    return 0;
}
