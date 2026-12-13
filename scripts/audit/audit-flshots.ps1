# audit-flshots.ps1 (round 190wi, audit 0.1.35 protocols A / B §6, C §6): FL Studio window and plugin-editor shots
# from .flp files saved with those windows open (FL restores them itself on load), captured with PrintWindow. No input
# is injected: FL is started with the project as its argument, the windows are read with PrintWindow, FL is closed with
# WM_CLOSE and its own "save changes?" box is answered "No" by a BM_CLICK message to that button (never a click or a
# key), and only if FL is still running 30 s later is its own PID stopped.
#
#   powershell.exe -NoProfile -ExecutionPolicy Bypass -File audit-flshots.ps1 -List <list.tsv> -OutDir <folder>
#       -GuiLockPid <WSL pid> -Round 190xx [-SettleS 12] [-TimeoutS 150] [-MaxHoldS 1500] [-FlExe <FL64.exe>]
#   ... -WhatIf      the plan only (rows, project found?, output names); starts nothing
#   ... -SelfTest    argument parsing + the PrintWindow capture of an own off-screen, never-activated window (no focus
#                    change, nothing drawn on a monitor); starts nothing
#
# List (TSV, '#' comments, Windows paths):  ID <TAB> view <TAB> project.flp <TAB> [window title regex]
#   e.g.  A-3xOsc<TAB>editor<TAB>E:\lynx-work\audit035\evidence\A\A-3xOsc\flshots\3xosc-open.flp<TAB>^3x Osc
#   The regex picks the plugin / editor window (a child of FL's main window, or a detached top-level window of FL's
#   process); without one the main window is captured. Output: <OutDir>\<ID>-<view>-fl.png (the scale suffix
#   "@150" is added when Windows runs FL at 150 %) and <OutDir>\flshots-index.tsv (ID, view, file, window, size, dpi).
#
# Locks and gates (COMMON-RULES): the WSL process -GuiLockPid must HOLD both ~/.cache/lynx-wingui.lock and
# ~/.cache/lynx-fl.lock (GUI first, then FL, as perf-vs-fl.sh); no foreign quiet lock; no FL64.exe running already;
# the owner idle >= 60 s (watch\useridle.ps1) before every FL start; the batch stops starting projects after -MaxHoldS
# (the GUI lock is held <= 30 min). The WSL side (audit-flshots.sh) takes the locks and calls this script.
# FL rules: audio settings are never touched (FL Studio ASIO 44.1 kHz stays), nothing is recorded, no Alt+Z / Alt+R,
# licence boxes are never answered here: an unknown dialog is captured as <ID>-dialog-N-fl.png, FL is closed and the
# batch stops with exit 9 so the operator can look (Quit-only rule).
# Exit: 0 ok, 2 bad argument, 4 quiet lock, 5 owner active, 6 locks not held, 7 checks unavailable, 8 FL already
# running, 9 stopped on an unknown dialog, 1 some captures failed.
param([string]$List = "", [string]$OutDir = "", [int]$GuiLockPid = 0, [string]$Round = "",
      [int]$SettleS = 12, [int]$TimeoutS = 150, [int]$MaxHoldS = 1500,
      [string]$FlExe = 'C:\Program Files\Image-Line\FL Studio 2026\FL64.exe', [switch]$WhatIf, [switch]$SelfTest)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Text; using System.Collections.Generic; using System.Runtime.InteropServices;
public class FlShotWin {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr parent, EnumProc p, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  public static string Text(IntPtr h) { var s = new StringBuilder(512); GetWindowText(h, s, 512); return s.ToString(); }
  public static string Cls(IntPtr h) { var s = new StringBuilder(256); GetClassName(h, s, 256); return s.ToString(); }
  public static List<IntPtr> TopOf(uint pid) {
    var r = new List<IntPtr>();
    EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); if (p == pid && IsWindowVisible(h)) r.Add(h); return true; }, IntPtr.Zero);
    return r;
  }
  public static List<IntPtr> ChildrenOf(IntPtr parent) {
    var r = new List<IntPtr>();
    EnumChildWindows(parent, (h, l) => { if (IsWindowVisible(h)) r.Add(h); return true; }, IntPtr.Zero);
    return r;
  }
}
"@
[void][FlShotWin]::SetProcessDPIAware()   # window rectangles in physical pixels, as PrintWindow draws

function Fail([int]$code, [string]$why) { "REFUSED ($code): $why"; exit $code }
function Slug([string]$s) { ($s -replace '[^A-Za-z0-9_.-]+', '-').Trim('-') }

function Read-List([string]$path) {
  $rows = @()
  foreach ($line in (Get-Content -LiteralPath $path -Encoding UTF8)) {
    if ($line -match '^\s*(#|$)') { continue }
    $p = $line -split "`t"
    if ($p.Count -lt 3) { throw "list line needs ID<TAB>view<TAB>project: $line" }
    $rows += [pscustomobject]@{ Id = $p[0].Trim(); View = (Slug $p[1].Trim()); Flp = $p[2].Trim(); Regex = $(if ($p.Count -ge 4) { $p[3] } else { "" }) }
  }
  return ,$rows
}

function All-Black($bmp) {   # 8 x 8 sample points
  for ($i = 0; $i -lt 8; $i++) { for ($j = 0; $j -lt 8; $j++) {
    $p = $bmp.GetPixel([int](($i + 0.5) * $bmp.Width / 8), [int](($j + 0.5) * $bmp.Height / 8))
    if ($p.R -ne 0 -or $p.G -ne 0 -or $p.B -ne 0) { return $false } } }
  return $true
}

# PrintWindow of a window into a bitmap: PW_RENDERFULLCONTENT (2) first (DirectComposition / GPU content of an
# on-screen window); a window DWM does not compose (off-screen) comes back black, then plain WM_PRINT (0) is used
function Capture([IntPtr]$h) {
  $c = Capture-Flags $h 2
  if ($c -and (All-Black $c.Bitmap)) { $c.Bitmap.Dispose(); $c = Capture-Flags $h 0 }
  return $c
}

function Capture-Flags([IntPtr]$h, [uint32]$flags) {
  $r = New-Object FlShotWin+RECT
  [void][FlShotWin]::GetWindowRect($h, [ref]$r)
  $w = $r.Right - $r.Left; $hh = $r.Bottom - $r.Top
  if ($w -le 0 -or $hh -le 0) { return $null }
  $bmp = New-Object System.Drawing.Bitmap $w, $hh
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $dc = $g.GetHdc()
  $ok = [FlShotWin]::PrintWindow($h, $dc, $flags)
  $g.ReleaseHdc($dc); $g.Dispose()
  if (-not $ok) { $bmp.Dispose(); return $null }
  return @{ Bitmap = $bmp; Rect = $r }
}

function Save-Png($bmp, [string]$file) { $bmp.Save($file, [System.Drawing.Imaging.ImageFormat]::Png) }

if ($SelfTest) {
  $fails = 0; $checks = 0
  function Check($cond, $what) { $script:checks++; if (-not $cond) { $script:fails++; "  FAIL $what" } }
  $tmp = Join-Path ([IO.Path]::GetTempPath()) ("flshots-selftest-" + [Guid]::NewGuid().ToString("N").Substring(0, 8))
  New-Item -ItemType Directory -Force -Path $tmp | Out-Null
  $lst = Join-Path $tmp "list.tsv"
  Set-Content -LiteralPath $lst -Encoding UTF8 -Value "# comment`nA-3xOsc`teditor view`tC:\nowhere\a.flp`t^3x Osc`nC-mixer`tmain`tC:\nowhere\b.flp"
  $rows = Read-List $lst
  Check ($rows.Count -eq 2) "two list rows"
  Check ($rows[0].View -eq "editor-view" -and $rows[0].Regex -eq "^3x Osc" -and $rows[1].Regex -eq "") "row fields and view slug"
  # an own borderless window, off-screen and never activated, captured with PrintWindow, then hidden and destroyed
  Add-Type -AssemblyName System.Windows.Forms
  $f = New-Object System.Windows.Forms.Form
  $f.ShowInTaskbar = $false; $f.StartPosition = 'Manual'; $f.Location = New-Object System.Drawing.Point(-32000, -32000)
  $f.Size = New-Object System.Drawing.Size(160, 90); $f.FormBorderStyle = 'None'; $f.BackColor = [System.Drawing.Color]::FromArgb(229, 56, 59)
  $h = $f.Handle   # creates the window without showing it
  # shown off-screen (-32000, -32000) without activation (SW_SHOWNOACTIVATE): no focus change, nothing on any monitor
  [void][FlShotWin]::ShowWindow($h, 4); [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 300
  [System.Windows.Forms.Application]::DoEvents()
  $cap = Capture $h
  [void][FlShotWin]::ShowWindow($h, 0)
  Check ($cap -ne $null) "PrintWindow of an own off-screen window"
  if ($cap) {
    $png = Join-Path $tmp "A-selftest-own-fl.png"
    Save-Png $cap.Bitmap $png
    Check ((Test-Path $png) -and ((Get-Item $png).Length -gt 0)) "PNG written"
    $px = $cap.Bitmap.GetPixel(80, 45)
    Check ($cap.Bitmap.Width -eq 160 -and $cap.Bitmap.Height -eq 90) "capture size 160x90 ($($cap.Bitmap.Width)x$($cap.Bitmap.Height))"
    Check ($px.R -eq 229 -and $px.G -eq 56 -and $px.B -eq 59) "captured pixel = the form's colour ($($px.R),$($px.G),$($px.B))"
    $cap.Bitmap.Dispose()
  }
  Check (-not [FlShotWin]::IsWindowVisible($h)) "the own window is hidden again"
  $f.Dispose()
  Remove-Item -LiteralPath $tmp -Recurse -Force
  "selftest audit-flshots: " + $(if ($fails -eq 0) { "PASS" } else { "FAIL" }) + " ($checks checks, $fails failures)"
  exit $(if ($fails -eq 0) { 0 } else { 1 })
}

if (-not $List -or -not (Test-Path -LiteralPath $List)) { Fail 2 "-List <tsv> is required" }
if (-not $OutDir) { Fail 2 "-OutDir is required" }
$rows = Read-List $List
if ($WhatIf) {
  foreach ($r in $rows) { "{0}`t{1}`t{2}`t{3}`t-> {4}" -f $r.Id, $r.View, $(if (Test-Path -LiteralPath $r.Flp) { "found" } else { "MISSING" }), $r.Flp, (Join-Path $OutDir "$($r.Id)-$($r.View)-fl.png") }
  "plan: $($rows.Count) projects, FL started once per project (settle $SettleS s), batch cap $MaxHoldS s"
  exit 0
}
if ($Round -notmatch '^[A-Za-z0-9_]+$') { Fail 2 "-Round <name> is required" }
if ($GuiLockPid -le 1) { Fail 2 "-GuiLockPid is required" }
if (-not (Test-Path -LiteralPath $FlExe)) { Fail 2 "no FL at $FlExe" }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$index = Join-Path $OutDir "flshots-index.tsv"
if (-not (Test-Path $index)) { Set-Content -LiteralPath $index -Encoding UTF8 -Value "id`tview`tfile`twindow`twidth`theight`tdpi`tdate" }

# the locks live in WSL: quiet lock = a file with an expiry; GUI and FL locks = flocks the holder's fds list
$check = @'
q=/home/kauan/.cache/lynx-quiet.lock; p=$1; r=$2; held=0
if [ -f "$q" ] && ! grep -q -- "$r" "$q"; then e=$(grep -o '([0-9]*)' "$q" | tr -d '()'); if [ -z "$e" ] || [ "$(date +%s)" -le "$e" ]; then echo QUIET; exit 0; fi; fi
for g in /home/kauan/.cache/lynx-wingui.lock /home/kauan/.cache/lynx-fl.lock; do
  for f in /proc/$p/fd/*; do [ "$(readlink "$f" 2>/dev/null)" = "$g" ] || continue; grep -q '^lock:.*FLOCK' "/proc/$p/fdinfo/${f##*/}" 2>/dev/null && { held=$((held+1)); break; }; done
done
[ $held = 2 ] && echo HELD || echo NOTHELD
'@
$b64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes(($check -replace "`r", "")))
function Gates {
  $state = ""; try { $state = ((& wsl.exe -e bash -c "echo $b64 | base64 -d | bash -s -- $GuiLockPid $Round") -replace "`0", "" | Out-String).Trim() } catch { }
  if ($state -eq "QUIET") { Fail 4 "a perf round holds the quiet lock" }
  if ($state -eq "NOTHELD") { Fail 6 "WSL pid $GuiLockPid does not hold both the GUI lock and the FL lock" }
  if ($state -ne "HELD") { Fail 7 "could not read the locks from WSL ('$state')" }
  if (@(Get-Process FL64 -ErrorAction SilentlyContinue).Count -gt 0) { Fail 8 "an FL64.exe is already running (one FL instance machine-wide)" }
  $idle = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'E:\lynx-work\watch\useridle.ps1' -Min 60
  if ($LASTEXITCODE -ne 0) { Fail 5 "the owner used the PC $idle s ago (60 s needed)" }
}

function Close-Fl($proc, $main) {
  if ($main -ne [IntPtr]::Zero) { [void][FlShotWin]::PostMessage($main, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }   # WM_CLOSE
  $deadline = (Get-Date).AddSeconds(30)
  while (-not $proc.HasExited -and (Get-Date) -lt $deadline) {
    Start-Sleep -Milliseconds 500
    foreach ($w in [FlShotWin]::TopOf([uint32]$proc.Id)) {
      if ([FlShotWin]::Cls($w) -ne "#32770" -and [FlShotWin]::Cls($w) -notmatch 'TMessageForm|TQuestion') { continue }
      foreach ($c in [FlShotWin]::ChildrenOf($w)) {   # FL's own "save changes?" box: the "No" button gets BM_CLICK
        if ([FlShotWin]::Text($c) -match '^&?(No|N[aã]o)$') { [void][FlShotWin]::SendMessage($c, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) }
      }
    }
    $proc.Refresh()
  }
  if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force; "  stopped own FL pid $($proc.Id) after 30 s" }
}

$start = Get-Date; $failed = 0
foreach ($r in $rows) {
  if (((Get-Date) - $start).TotalSeconds -gt $MaxHoldS) { "batch cap reached ($MaxHoldS s): the rest waits for the next lock hold"; break }
  if (-not (Test-Path -LiteralPath $r.Flp)) { "MISSING $($r.Flp)"; $failed++; continue }
  Gates
  $proc = Start-Process -FilePath $FlExe -ArgumentList ('"' + $r.Flp + '"') -PassThru
  "FL pid $($proc.Id): $($r.Id) $($r.View)"
  $main = [IntPtr]::Zero; $t0 = Get-Date
  while (((Get-Date) - $t0).TotalSeconds -lt $TimeoutS -and $main -eq [IntPtr]::Zero) {
    Start-Sleep -Milliseconds 500
    foreach ($w in [FlShotWin]::TopOf([uint32]$proc.Id)) { if ([FlShotWin]::Text($w) -match 'FL Studio') { $main = $w } }
  }
  if ($main -eq [IntPtr]::Zero) { "  no FL main window after $TimeoutS s"; Close-Fl $proc $main; $failed++; continue }
  Start-Sleep -Seconds $SettleS
  # dialogs of FL's process that are not its main window (licence boxes, warnings): captured, never answered
  $n = 0; $stop = $false
  foreach ($w in [FlShotWin]::TopOf([uint32]$proc.Id)) {
    if ($w -eq $main -or [FlShotWin]::Cls($w) -ne "#32770") { continue }
    $n++; $cap = Capture $w
    if ($cap) { Save-Png $cap.Bitmap (Join-Path $OutDir "$($r.Id)-dialog-$n-fl.png"); $cap.Bitmap.Dispose() }
    "  DIALOG '$([FlShotWin]::Text($w))': captured, not answered"; $stop = $true
  }
  $dpi = [FlShotWin]::GetDpiForWindow($main); $suffix = $(if ($dpi -ge 192) { "@200" } elseif ($dpi -ge 144) { "@150" } else { "" })
  $file = Join-Path $OutDir "$($r.Id)-$($r.View)-fl$suffix.png"
  $target = $main; $crop = $null
  if ($r.Regex) {
    $target = [IntPtr]::Zero
    foreach ($w in [FlShotWin]::TopOf([uint32]$proc.Id)) { if ($w -ne $main -and [FlShotWin]::Text($w) -match $r.Regex) { $target = $w } }
    if ($target -eq [IntPtr]::Zero) { foreach ($c in [FlShotWin]::ChildrenOf($main)) { if ([FlShotWin]::Text($c) -match $r.Regex) { $crop = $c; break } } }
  }
  if ($crop) {   # an editor inside FL's main window: cut its rectangle out of the main window's picture
    $cap = Capture $main; $cr = New-Object FlShotWin+RECT; [void][FlShotWin]::GetWindowRect($crop, [ref]$cr)
    if ($cap) {
      $rect = New-Object System.Drawing.Rectangle ($cr.Left - $cap.Rect.Left), ($cr.Top - $cap.Rect.Top), ($cr.Right - $cr.Left), ($cr.Bottom - $cr.Top)
      $rect.Intersect((New-Object System.Drawing.Rectangle 0, 0, $cap.Bitmap.Width, $cap.Bitmap.Height))
      $part = $cap.Bitmap.Clone($rect, $cap.Bitmap.PixelFormat); Save-Png $part $file
      Add-Content -LiteralPath $index -Encoding UTF8 -Value ("{0}`t{1}`t{2}`t{3}`t{4}`t{5}`t{6}`t{7}" -f $r.Id, $r.View, (Split-Path -Leaf $file), [FlShotWin]::Text($crop), $part.Width, $part.Height, $dpi, (Get-Date -Format s))
      $part.Dispose(); $cap.Bitmap.Dispose(); "  saved $file (child window)"
    } else { "  capture failed"; $failed++ }
  } elseif ($target -ne [IntPtr]::Zero) {
    $cap = Capture $target
    if ($cap) {
      Save-Png $cap.Bitmap $file
      Add-Content -LiteralPath $index -Encoding UTF8 -Value ("{0}`t{1}`t{2}`t{3}`t{4}`t{5}`t{6}`t{7}" -f $r.Id, $r.View, (Split-Path -Leaf $file), [FlShotWin]::Text($target), $cap.Bitmap.Width, $cap.Bitmap.Height, $dpi, (Get-Date -Format s))
      $cap.Bitmap.Dispose(); "  saved $file"
    } else { "  capture failed"; $failed++ }
  } else { "  no window matches '$($r.Regex)'"; $failed++ }
  Close-Fl $proc $main
  if ($stop) { "stopped: an unknown dialog needs the operator (licence boxes: Quit only, by hand)"; exit 9 }
}
exit $(if ($failed -eq 0) { 0 } else { 1 })
