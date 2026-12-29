/* Round 192b, for titlebuttons192b.py (Windows): tools/testplugin's VST2 effect with an editor whose window takes the mouse itself and never
   captures it, so no window of LYNX sees a press inside it (its own STATIC control lets clicks through to LYNX's window).
   Build: zig cc -target x86_64-windows-gnu -shared -O2 tests/round/editorplug192b.c -luser32 -o "LYNX Test SC.dll" */
#include <windows.h>
static LRESULT CALLBACK plainProc (HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA (h, m, w, l); }
static HWND plainWindow (DWORD ex, const char* kind, const char* name, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, void* data)
{
    static ATOM made;
    (void) kind;
    if (made == 0)
    {
        WNDCLASSA c = { 0 };
        c.lpfnWndProc = plainProc;
        c.hInstance = GetModuleHandleA (0);
        c.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
        c.lpszClassName = "PlainView192b";
        made = RegisterClassA (&c);
    }
    return CreateWindowExA (ex, "PlainView192b", name, style & (WS_CHILD | WS_VISIBLE), x, y, w, h, parent, menu, inst, data);
}
#define CreateWindowExA plainWindow
#include "../../tools/testplugin/lynx_test_sc_vst2.c"
