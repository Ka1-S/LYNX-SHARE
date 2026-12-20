#include "platform/DialogProbe.h"

#include <vector>

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace lynx::platform
{
#if defined(_WIN32)
namespace
{
    std::vector<HWND> foreignDialogs()
    {
        struct Search
        {
            DWORD process = GetCurrentProcessId(), thread = GetCurrentThreadId();
            std::vector<HWND> found;
        } search;

        EnumWindows ([] (HWND w, LPARAM p) -> BOOL {
            auto& s = *reinterpret_cast<Search*> (p);
            DWORD process = 0;
            const auto thread = GetWindowThreadProcessId (w, &process);
            wchar_t cls[16] = {};
            if (process == s.process && thread != s.thread && IsWindowVisible (w)
                && GetClassNameW (w, cls, 16) > 0 && std::wstring (cls) == L"#32770")
                s.found.push_back (w);
            return TRUE;
        }, reinterpret_cast<LPARAM> (&search));
        return search.found;
    }

    // the dialog's file-name box: the edit inside its combo box (the common file dialog's control 0x47c, cmb13), else
    // the first edit found
    HWND fileNameEdit (HWND dialog)
    {
        if (auto combo = GetDlgItem (dialog, 0x47c))
        {
            if (auto edit = FindWindowExW (combo, nullptr, L"Edit", nullptr))
                return edit;
            if (auto inner = FindWindowExW (combo, nullptr, L"ComboBox", nullptr))
                if (auto edit = FindWindowExW (inner, nullptr, L"Edit", nullptr))
                    return edit;
        }
        struct Find { HWND edit = nullptr; } find;
        EnumChildWindows (dialog, [] (HWND w, LPARAM p) -> BOOL {
            wchar_t cls[16] = {};
            if (GetClassNameW (w, cls, 16) > 0 && std::wstring (cls) == L"Edit" && IsWindowVisible (w))
            {
                reinterpret_cast<Find*> (p)->edit = w;
                return FALSE;
            }
            return TRUE;
        }, reinterpret_cast<LPARAM> (&find));
        return find.edit;
    }
}

int foreignDialogCount()
{
    return (int) foreignDialogs().size();
}

bool typeIntoForeignFileDialog (const std::wstring& name)
{
    const auto dialogs = foreignDialogs();
    if (dialogs.empty())
        return false;
    const auto edit = fileNameEdit (dialogs.front());
    if (edit == nullptr)
        return false;
    // (sent with a time-out: the dialog's thread answers them; a stuck one never blocks the caller)
    DWORD_PTR ignored = 0;
    SendMessageTimeoutW (edit, WM_SETTEXT, 0, reinterpret_cast<LPARAM> (name.c_str()), SMTO_ABORTIFHUNG, 2000, &ignored);
    PostMessageW (dialogs.front(), WM_COMMAND, MAKEWPARAM (IDOK, BN_CLICKED), 0);
    return true;
}
#else
int foreignDialogCount() { return 0; }
bool typeIntoForeignFileDialog (const std::wstring&) { return false; }
#endif
}
