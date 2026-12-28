# Round 193c (fix 723, WindowOwner's key hook): the numeric keypad over a plug-in's own window. LYNX's hook hands a key that runs
# one of its shortcuts to the main window before the plug-in sees it; 0.1.36 makes Numpad * and / LYNX keys on Windows, so it
# must not take them away from a plug-in that is typed into (step edit off: they do nothing in LYNX then). By hand: LYNX's test
# CLAP (its editor a plain Win32 child that takes the focus on a click and logs the keys it gets, LYNX_TEST_KEYLOG) as the
# Master's first effect; its slot double-clicked in the Mixer (the control API only says where the slot is), a click into the
# editor, then Numpad *, Numpad /, Numpad 5, Numpad +, Numpad -, the main 7 and the main /, each as a hand presses it.
# Printed: which of them the plug-in got. Compared by the workflow between 0.1.35.1 and the repaired build: the repair must
# give the plug-in every key 0.1.35.1 gave it.
param([string]$Exe, [string]$Plug, [string]$Out)
# (an absolute folder: a relative LYNX_PROFILE_DIR is not taken, and LYNX then used the runner's own profile)
New-Item -ItemType Directory -Force $Out | Out-Null; $Out = (Resolve-Path $Out).Path; $Exe = (Resolve-Path $Exe).Path
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $Out | Out-Null
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing @"
using System; using System.Drawing; using System.Text; using System.Runtime.InteropServices; using System.Collections.Generic;
public static class K {
  [StructLayout(LayoutKind.Sequential)] public struct KEYBDINPUT { public ushort vk; public ushort scan; public uint flags; public uint time; public IntPtr extra; }
  [StructLayout(LayoutKind.Sequential)] public struct MOUSEINPUT { public int dx; public int dy; public uint data; public uint flags; public uint time; public IntPtr extra; }
  [StructLayout(LayoutKind.Explicit)] public struct U { [FieldOffset(0)] public MOUSEINPUT m; [FieldOffset(0)] public KEYBDINPUT k; }
  [StructLayout(LayoutKind.Sequential)] public struct INPUT { public uint type; public U u; }
  [DllImport("user32.dll")] static extern uint SendInput (uint n, INPUT[] i, int size);
  [DllImport("user32.dll")] static extern uint MapVirtualKey (uint code, uint type);
  [DllImport("user32.dll")] static extern bool SetCursorPos (int x, int y);
  [DllImport("user32.dll")] static extern void mouse_event (uint f, uint x, uint y, uint d, UIntPtr e);
  public delegate bool EnumProc (IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumWindows (EnumProc p, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumChildWindows (IntPtr parent, EnumProc p, IntPtr l);
  [DllImport("user32.dll")] static extern int GetWindowText (IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] static extern int GetClassName (IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] static extern bool IsWindowVisible (IntPtr h);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] static extern bool GetWindowRect (IntPtr h, out RECT r);
  static INPUT Key (ushort vk, bool up) { var i = new INPUT(); i.type = 1; i.u.k.vk = vk; i.u.k.scan = (ushort) MapVirtualKey (vk, 0); uint f = up ? 2u : 0u; if ((vk >= 0x21 && vk <= 0x28) || vk == 0x6F) f |= 1u; i.u.k.flags = f; return i; }
  public static void Press (ushort vk) { SendInput (2, new[] { Key (vk, false), Key (vk, true) }, Marshal.SizeOf (typeof (INPUT))); }
  public static void Click (int x, int y, int n) { SetCursorPos (x, y); System.Threading.Thread.Sleep (80); for (int i = 0; i < n; i++) { mouse_event (2, 0, 0, 0, UIntPtr.Zero); mouse_event (4, 0, 0, 0, UIntPtr.Zero); System.Threading.Thread.Sleep (60); } }
  // the plug-in's editor: the child window of its own class, anywhere (its host window's title is LYNX's)
  public static string Editor () {
    string found = null;
    EnumWindows ((top, l) => {
      if (! IsWindowVisible (top)) return true;
      EnumChildWindows (top, (c, l2) => { var s = new StringBuilder (128); GetClassName (c, s, 128); if (s.ToString () == "LynxTestCrashEditor" && IsWindowVisible (c)) { RECT r; GetWindowRect (c, out r); found = r.L + " " + r.T + " " + r.R + " " + r.B; return false; } return true; }, IntPtr.Zero);
      return found == null; }, IntPtr.Zero);
    return found;
  }
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId (IntPtr h, out uint pid);
  // LYNX's main window: the largest visible top window of the process
  public static string MainWindowOf (int pid) {
    string found = null; long best = 0;
    EnumWindows ((top, l) => {
      uint p; GetWindowThreadProcessId (top, out p);
      if (p == (uint) pid && IsWindowVisible (top)) { RECT r; GetWindowRect (top, out r); long a = (long) (r.R - r.L) * (r.B - r.T); if (a > best) { best = a; found = r.L + " " + r.T + " " + r.R + " " + r.B; } }
      return true; }, IntPtr.Zero);
    return found;
  }
}
"@
function Say($t) { $t; Add-Content "$Out\report.txt" $t }
# JUCE's String::hashCode (31 * h + each character, 32-bit) and toHexString of an int: the plug-in id LYNX keeps
function JuceHash([string]$s) { $h = [int64]0; foreach ($ch in $s.ToCharArray()) { $h = (31 * $h + [int64][int][char]$ch) % 4294967296 }; return ('{0:x}' -f $h) }

$prof = "$Out\prof"; New-Item -ItemType Directory -Force "$prof\LYNX" | Out-Null
[IO.File]::WriteAllText("$prof\LYNX\language.txt", 'en'); [IO.File]::WriteAllText("$prof\LYNX\setup-done.txt", 'x')
[IO.File]::WriteAllText("$prof\LYNX\ui-options.txt", "startPage=0`n"); [IO.File]::WriteAllText("$prof\LYNX\onboarding.txt", "choice=keep`ntipsOff=1`n")
[IO.File]::WriteAllText("$prof\LYNX\plugin-folders.txt", "$Plug`n")
$env:LYNX_PROFILE_DIR = $prof; Remove-Item Env:LYNX_TEST_MODE -ErrorAction SilentlyContinue # (test mode skips the background scan at start)
# 1. a start that scans the folder
function Shot($name) { $b = New-Object Drawing.Bitmap 1024, 768; $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen(0, 0, 0, 0, $b.Size); $b.Save("$Out\$name.png"); $g.Dispose(); $b.Dispose() }
$p = Start-Process $Exe -PassThru
# (the list is saved as the scan goes: waited for until it names the plug-in, at most 150 s)
for ($t = 0; $t -lt 150; $t += 5) { Start-Sleep -Seconds 5; $x = Get-ChildItem $prof -Recurse -Filter plugins.xml -ErrorAction SilentlyContinue | Select-Object -First 1; if ($x -and (Get-Content $x.FullName -Raw) -match 'LYNX Test Crash') { break } }
Say "plug-in keys: waited $t s for the scan"; Shot 'scan-45s'
Say ("plug-in keys: LYNX for the scan is {0}" -f $(if ($p.HasExited) { "gone (exit $($p.ExitCode))" } else { 'running' }))
# (closed as a user closes it, so LYNX writes what it scanned; killed only if it hangs)
[void]$p.CloseMainWindow(); Start-Sleep -Seconds 3; Shot 'scan-closing'
if (-not $p.WaitForExit(30000)) { Say "plug-in keys: LYNX did not end on its close; killed"; Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue }; Start-Sleep -Seconds 2
Get-ChildItem $prof -Recurse -File | ForEach-Object { "  profile file: $($_.FullName.Substring($prof.Length)) $($_.Length)" } | Select-Object -First 40 | ForEach-Object { Say $_ }
$xmlFile = Get-ChildItem $prof -Recurse -Filter plugins.xml | Select-Object -First 1
if (-not $xmlFile) { Say "plug-in keys: no plugins.xml after the scan"; exit 2 }
[xml]$known = Get-Content $xmlFile.FullName
$d = $known.SelectNodes('//PLUGIN') | Where-Object { $_.name -eq 'LYNX Test Crash' } | Select-Object -First 1
if (-not $d) { Say "plug-in keys: the scan did not find LYNX Test Crash ($($xmlFile.FullName))"; exit 2 }
$id = "{0}-{1}-{2}-{3}" -f $d.format, $d.name, (JuceHash $d.file), $d.uniqueId
Say ("plug-in keys: the scan's entry: format {0}, uid {1}; id {2}" -f $d.format, $d.uniqueId, $id)
# 2. the project: the plug-in as the Master's first effect
$project = "$Out\plug.lynx"
$json = @{ format = 'lynx-project'; version = 1; bpm = 120.0; mode = 'pattern'; currentPattern = 0
           patterns = @(@{ name = 'Pattern 1'; notes = @() }, @{ name = 'Pattern 2'; notes = @() })
           mixer = @(@{ name = 'Master'; effects = @(@{ kind = 'plugin'; on = $true; params = @(); plugin = @{ id = $id; name = 'LYNX Test Crash'; state = '' } }) }) }
[IO.File]::WriteAllText($project, ($json | ConvertTo-Json -Depth 8))
$keyLog = "$Out\plugin-keys.txt"; Remove-Item $keyLog -ErrorAction SilentlyContinue; $env:LYNX_TEST_KEYLOG = $keyLog
$p = Start-Process $Exe -ArgumentList '--demo' -PassThru
try {
  $conn = $null; for ($i = 0; $i -lt 120 -and -not $conn; $i++) { Start-Sleep -Milliseconds 500; $conn = Get-ChildItem $prof -Recurse -Filter connection.json -ErrorAction SilentlyContinue | Select-Object -First 1 }
  if (-not $conn) { Say "plug-in keys: no control API"; exit 2 }
  Start-Sleep -Seconds 12
  # (a project after --demo on the command line is not opened: opened through the control API, as File > Open would)
  $openArg = (@{ file = $project } | ConvertTo-Json -Compress) -replace '"', '\"'
  $opened = python tests\round\ctl193c.py $conn.FullName ui.open $openArg; Say "plug-in keys: opened the project: $opened"; Start-Sleep -Seconds 6
  python tests\round\ctl193c.py $conn.FullName ui.show '{\"panel\":\"mixer\"}' | Out-Null; Start-Sleep -Seconds 2
  $cell = python tests\round\ctl193c.py $conn.FullName ui.find '{\"target\":\"mixer.slots\",\"cell\":{\"row\":0,\"column\":0}}' | ConvertFrom-Json
  $r = $cell.result.cell; if (-not $r) { $r = $cell.result.control.screen }
  if (-not $r) { Say "plug-in keys: the Mixer's first slot was not found ($($cell | ConvertTo-Json -Compress -Depth 6))"; exit 2 }
  [K]::Click($r.x + [int]($r.width / 2), $r.y + [int]($r.height / 2), 2); Start-Sleep -Seconds 4
  $ed = [K]::Editor()
  if (-not $ed) { Say "plug-in keys: its editor did not open"; exit 2 }
  $e = $ed -split ' '
  # (the negative: Numpad 9 with LYNX's own window clicked, so the keys are LYNX's: the plug-in must not get it; this row
  # shows the key log can say no)
  $mainTop = [K]::MainWindowOf($p.Id); if ($mainTop) { $m = $mainTop -split ' '; [K]::Click([int]$m[0] + 300, [int]$m[1] + 12, 1); Start-Sleep -Milliseconds 600; [K]::Press([uint16]0x69); Start-Sleep -Milliseconds 600 }
  $before = if (Test-Path $keyLog) { Get-Content $keyLog } else { @() }
  Say ("plug-in key control: Numpad 9 with LYNX's main window clicked: the plug-in got it {0} (want no; main window {1})" -f $(if ($before -contains "down 0x69") { 'yes' } else { 'no' }), $(if ($mainTop) { 'found' } else { 'NOT found' }))
  [K]::Click([int](([int]$e[0] + [int]$e[2]) / 2), [int](([int]$e[1] + [int]$e[3]) / 2), 1); Start-Sleep -Milliseconds 600
  $keys = [ordered]@{ 'Numpad *' = 0x6A; 'Numpad /' = 0x6F; 'Numpad 5' = 0x65; 'Numpad +' = 0x6B; 'Numpad -' = 0x6D; 'main 7' = 0x37; 'main /' = 0xBF }
  foreach ($k in $keys.Keys) { [K]::Press([uint16]$keys[$k]); Start-Sleep -Milliseconds 400 }
  Start-Sleep -Seconds 1
  $got = if (Test-Path $keyLog) { Get-Content $keyLog } else { @() }
  foreach ($k in $keys.Keys) {
    $vk = '0x{0:X2}' -f $keys[$k]
    Say ("plug-in key {0}: the plug-in got it {1}" -f $k, $(if ($got -contains "down $vk") { 'yes' } else { 'no' }))
  }
} finally {
  Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
}
exit 0
