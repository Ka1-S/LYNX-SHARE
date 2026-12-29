// box list            every window of LYNX, front to back: number, layer, on this screen now or not, place, name
// box click <x> <y>   a mouse click there
// box key <code> [cmd] a key press (43 = the comma), with the command key held
// box scroll <x> <y> <lines> [pixel]  the mouse moved there, then the wheel turned (lines < 0: towards the end; pixel: in pixels, as a trackpad or a smooth mouse sends it)
// box type <text>     the text typed, one key press per character
// box drag <x1> <y1> <x2> <y2>   a press there, the mouse moved in steps to the second place, a release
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
        CGEventSetFlags (m, 0); CGEventSetFlags (d, 0); CGEventSetFlags (u, 0);
        CGEventPost (kCGHIDEventTap, m); usleep (100000); CGEventPost (kCGHIDEventTap, d); usleep (80000); CGEventPost (kCGHIDEventTap, u); return 0;
    }
    if (argc > 4 && ! strcmp (argv[1], "scroll"))
    {
        CGPoint p = CGPointMake (atof (argv[2]), atof (argv[3]));
        CGEventRef m = CGEventCreateMouseEvent (NULL, kCGEventMouseMoved, p, 0), w = CGEventCreateScrollWheelEvent (NULL, argc > 5 && ! strcmp (argv[5], "pixel") ? kCGScrollEventUnitPixel : kCGScrollEventUnitLine, 1, atoi (argv[4]));
        CGEventSetFlags (m, 0); CGEventSetFlags (w, 0); CGEventPost (kCGHIDEventTap, m); usleep (100000); CGEventSetLocation (w, p); CGEventPost (kCGHIDEventTap, w); usleep (150000); return 0;
    }
    if (argc > 5 && ! strcmp (argv[1], "drag"))
    {
        const double x1 = atof (argv[2]), y1 = atof (argv[3]), x2 = atof (argv[4]), y2 = atof (argv[5]);
        CGEventRef m = CGEventCreateMouseEvent (NULL, kCGEventMouseMoved, CGPointMake (x1, y1), 0);
        CGEventSetFlags (m, 0); CGEventPost (kCGHIDEventTap, m); usleep (150000);
        CGEventRef d = CGEventCreateMouseEvent (NULL, kCGEventLeftMouseDown, CGPointMake (x1, y1), 0);
        CGEventSetFlags (d, 0); CGEventPost (kCGHIDEventTap, d); usleep (120000);
        for (int i = 1; i <= 12; ++i)
        {
            CGEventRef g = CGEventCreateMouseEvent (NULL, kCGEventLeftMouseDragged, CGPointMake (x1 + (x2 - x1) * i / 12.0, y1 + (y2 - y1) * i / 12.0), 0);
            CGEventSetFlags (g, 0); CGEventPost (kCGHIDEventTap, g); usleep (40000);
        }
        CGEventRef u = CGEventCreateMouseEvent (NULL, kCGEventLeftMouseUp, CGPointMake (x2, y2), 0);
        CGEventSetFlags (u, 0); CGEventPost (kCGHIDEventTap, u); return 0;
    }
    if (argc > 2 && ! strcmp (argv[1], "type"))
    {
        CFStringRef t = CFStringCreateWithCString (NULL, argv[2], kCFStringEncodingUTF8);
        for (CFIndex i = 0; t && i < CFStringGetLength (t); ++i)
        {
            UniChar c = CFStringGetCharacterAtIndex (t, i);
            CGEventRef d = CGEventCreateKeyboardEvent (NULL, 0, true), u = CGEventCreateKeyboardEvent (NULL, 0, false);
            CGEventKeyboardSetUnicodeString (d, 1, &c); CGEventKeyboardSetUnicodeString (u, 1, &c); CGEventSetFlags (d, 0); CGEventSetFlags (u, 0);
            CGEventPost (kCGHIDEventTap, d); usleep (40000); CGEventPost (kCGHIDEventTap, u); usleep (40000);
        }
        return 0;
    }
    if (argc > 2 && ! strcmp (argv[1], "key"))
    {
        // (the command key itself goes down first and up last, as a hand does it: a key posted with only the command flag left
        // the system taking command as held, so the letters typed later were command + letters (run 52219977631: Save as, Open))
        CGKeyCode k = (CGKeyCode) atoi (argv[2]); const int cmd = argc > 3 && ! strcmp (argv[3], "cmd"); CGEventFlags f = cmd ? kCGEventFlagMaskCommand : 0;
        CGEventRef cd = CGEventCreateKeyboardEvent (NULL, 55, true), cu = CGEventCreateKeyboardEvent (NULL, 55, false);
        CGEventRef d = CGEventCreateKeyboardEvent (NULL, k, true), u = CGEventCreateKeyboardEvent (NULL, k, false);
        CGEventSetFlags (cd, kCGEventFlagMaskCommand); CGEventSetFlags (d, f); CGEventSetFlags (u, f); CGEventSetFlags (cu, 0);
        if (cmd) { CGEventPost (kCGHIDEventTap, cd); usleep (50000); }
        CGEventPost (kCGHIDEventTap, d); usleep (80000); CGEventPost (kCGHIDEventTap, u);
        if (cmd) { usleep (50000); CGEventPost (kCGHIDEventTap, cu); }
        return 0;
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
