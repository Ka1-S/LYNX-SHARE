# audit-play.ps1 (round 190wi): one "play and count cycles" run for audit-plugcpu-vs-fl.sh. Either starts -Exe (FL) or
# takes the PID of a LYNX started by coord-scripts\lynxgui-launch.ps1 (-ProcId), waits for its main window (title
# contains -Title, >= 900x500), posts Space to that window (PostMessage WM_KEYDOWN / WM_KEYUP: no global input, no
# focus change), waits -SettleS, then counts the process's exact CPU cycles over -Seconds with cyclemeter.exe (190wa:
# QueryProcessCycleTime, not tick-sampled %), stops its own process (by PID, with its child processes) and prints
#   {"app":..,"pid":..,"window_s":..,"cyclemeter":{...}}
#   powershell.exe -File audit-play.ps1 (-Exe <FL64.exe> -ArgLine "\"x.flp\"" | -ProcId <pid>) -Title <text>
#       [-SettleS 8] [-Seconds 20] [-TimeoutS 180] [-Cyclemeter E:\lynx-work\winpaint034_190wa\tools\cyclemeter.exe]
#   ... -SelfTest   compiles the window helpers and checks cyclemeter.exe exists; starts nothing
param([string]$Exe = "", [string]$ArgLine = "", [int]$ProcId = 0, [string]$Title = "", [double]$SettleS = 8,
      [double]$Seconds = 20, [double]$TimeoutS = 180, [string]$App = "",
      [string]$Cyclemeter = 'E:\lynx-work\winpaint034_190wa\tools\cyclemeter.exe', [switch]$SelfTest)
$ErrorActionPreference = "Stop"
Add-Type @"
using System; using System.Text; using System.Collections.Generic; using System.Runtime.InteropServices;
public class PlayWin {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  public static IntPtr FindMain(uint pid, string title) {
    IntPtr best = IntPtr.Zero; long area = 0;
    EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); if (p != pid || !IsWindowVisible(h)) return true;
      var s = new StringBuilder(512); GetWindowText(h, s, 512); if (title.Length > 0 && s.ToString().IndexOf(title) < 0) return true;
      RECT r; GetWindowRect(h, out r); long a = (long)(r.Right - r.Left) * (r.Bottom - r.Top);
      if (r.Right - r.Left >= 900 && r.Bottom - r.Top >= 500 && a > area) { area = a; best = h; } return true; }, IntPtr.Zero);
    return best;
  }
}
"@
if ($SelfTest) {
  $ok = [PlayWin]::FindMain([uint32]$PID, "no such title") -eq [IntPtr]::Zero
  $cm = Test-Path -LiteralPath $Cyclemeter
  "selftest audit-play: " + $(if ($ok -and $cm) { "PASS" } else { "FAIL" }) + " (window helper $ok, cyclemeter present $cm)"
  exit $(if ($ok -and $cm) { 0 } else { 1 })
}
if (-not (Test-Path -LiteralPath $Cyclemeter)) { '{"error":"no cyclemeter.exe"}'; exit 2 }
if ($Exe) { $p = Start-Process -FilePath $Exe -ArgumentList $ArgLine -PassThru } elseif ($ProcId -gt 0) { $p = Get-Process -Id $ProcId } else { '{"error":"-Exe or -ProcId"}'; exit 2 }
$t0 = Get-Date; $h = [IntPtr]::Zero
while (((Get-Date) - $t0).TotalSeconds -lt $TimeoutS -and $h -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 250; $h = [PlayWin]::FindMain([uint32]$p.Id, $Title) }
$win = ((Get-Date) - $t0).TotalSeconds
$res = $null
if ($h -ne [IntPtr]::Zero) {
  Start-Sleep -Seconds 3   # the project finishes loading behind the window
  [void][PlayWin]::PostMessage($h, 0x100, [IntPtr]0x20, [IntPtr]0x00390001); [void][PlayWin]::PostMessage($h, 0x101, [IntPtr]0x20, [IntPtr]0xC0390001)
  Start-Sleep -Seconds $SettleS
  $res = (& $Cyclemeter $p.Id $Seconds | Out-String).Trim()
}
foreach ($c in @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($p.Id)" -ErrorAction SilentlyContinue)) { Stop-Process -Id $c.ProcessId -Force -ErrorAction SilentlyContinue }
Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
if (-not $res) { '{{"app":"{0}","pid":{1},"error":"no main window with title {2} in {3} s"}}' -f $App, $p.Id, $Title, $TimeoutS; exit 1 }
# (round 190wu) invariant culture: under pt-BR '-f' wrote "window_s":1,27 and broke the JSON line
[string]::Format([Globalization.CultureInfo]::InvariantCulture, '{{"app":"{0}","pid":{1},"window_s":{2:F2},"cyclemeter":{3}}}', $App, $p.Id, $win, $res)
