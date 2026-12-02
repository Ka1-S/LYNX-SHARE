#pragma once

// Two LYNX extras for saving and exporting (round 190qo), off by default (FL asks where to export every time and saves
// a project where it is):
//  - Issue #251: "Always collect and save" — every save first copies the files the project uses from outside its folder
//    into <project folder>/Samples/Imported and switches the project to the copies (File › Collect all and save, Live's
//    command, run on every save), so a project folder always opens complete on another computer.
//  - Issue #215: "Export to the File name's folder without asking" — the Export window's Export... writes straight to the
//    name its File name field gives (wildcards and folders resolved) inside the export folder, without the file dialog
//    (a file that exists is still confirmed).
// App settings (ui-options.txt "alwaysCollect", "exportNoDialog").

#include <atomic>

namespace lynx::saveextras
{
inline std::atomic<bool>& alwaysCollectFlag() noexcept
{
    static std::atomic<bool> on { false };
    return on;
}
inline bool alwaysCollect() noexcept { return alwaysCollectFlag().load (std::memory_order_relaxed); }
inline void setAlwaysCollect (bool on) noexcept { alwaysCollectFlag().store (on, std::memory_order_relaxed); }

inline std::atomic<bool>& exportNoDialogFlag() noexcept
{
    static std::atomic<bool> on { false };
    return on;
}
inline bool exportNoDialog() noexcept { return exportNoDialogFlag().load (std::memory_order_relaxed); }
inline void setExportNoDialog (bool on) noexcept { exportNoDialogFlag().store (on, std::memory_order_relaxed); }

// PR #373 (DERALKERAL; round 190ue): "Save as and Save to new project folder use the Save as window (LYNX)", off by
// default. FL 2026 opens its own Save as window (TNewProjForm) only for the first save of a project never saved; a saved
// project's Save as... is the regular file dialog and Save to new project folder... a folder dialog (checked live in
// round 190ue). On: those two open LYNX's Save as window too (the name, the location, a project folder, the samples
// copied). App setting (ui-options.txt "saveWindowAlways").
inline std::atomic<bool>& saveWindowAlwaysFlag() noexcept
{
    static std::atomic<bool> on { false };
    return on;
}
inline bool saveWindowAlways() noexcept { return saveWindowAlwaysFlag().load (std::memory_order_relaxed); }
inline void setSaveWindowAlways (bool on) noexcept { saveWindowAlwaysFlag().store (on, std::memory_order_relaxed); }
} // namespace lynx::saveextras
