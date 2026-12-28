# d2d-soak-check.ps1 (round 193b, JUCE fix 732): does a real LYNX window hold more and more memory while a user zooms and
# scrolls the Playlist for a few minutes, drawing with the GPU? The same for another build (the published 0.1.35.1).
#
# The 0.1.36 Windows self-test's private bytes grew from 347 MB to 1975 MB inside round193b2Check (a check that paints the
# Playlist's picture into a software image at every zoom frame) and stayed at 3.2-3.8 GB, and there Direct2D refused a page.
# This is the user's side of it: each build starts with a private profile (--demo, GPU drawing), opens a demo song, shows the
# Playlist, and for -Minutes the system's own pointer and wheel go over the grid: Ctrl+wheel in and out, the wheel down and
# up, Shift+wheel left and right. Every 10 s the process's private bytes, working set and handles (Get-Process, from outside:
# the same for any build). Report only: the table, and per build the growth from the first minute to the end.
#
#   d2d-soak-check.ps1 -Out <new folder> -Song <a .lynx> -Exe LYNX.exe [-Other <another LYNX.exe> -OtherName 0.1.35.1] [-Minutes 4]
param([string]$Exe, [string]$Out, [string]$Song, [string]$Other = '', [string]$OtherName = 'other', [double]$Minutes = 4)
$ErrorActionPreference = 'Stop'
Add-Type @'
using System; using System.Collections.Generic; using System.Runtime.InteropServices;
public static class Soak {
  public struct R { public int l, t, r, b; }
  delegate bool P (IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumWindows (P p, IntPtr l);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId (IntPtr h, out uint p);
  [DllImport("user32.dll")] static extern bool IsWindowVisible (IntPtr h);
  [DllImport("user32.dll")] static extern bool GetWindowRect (IntPtr h, out R r);
  [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext (IntPtr c);
  [DllImport("user32.dll")] public static extern bool ShowWindow (IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow (IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetCursorPos (int x, int y);
  [DllImport("user32.dll")] static extern void keybd_event (byte k, byte s, uint f, UIntPtr e);
  [DllImport("user32.dll")] static extern void mouse_event (uint f, int x, int y, int d, UIntPtr e);
  public static void Aware() { SetThreadDpiAwarenessContext ((IntPtr) (-4)); }
  public static IntPtr Top (uint pid) { IntPtr best = IntPtr.Zero; long most = 0; EnumWindows ((h, l) => { uint p; GetWindowThreadProcessId (h, out p); R r; GetWindowRect (h, out r);
    long a = (long) (r.r - r.l) * (r.b - r.t); if (p == pid && IsWindowVisible (h) && a > most) { most = a; best = h; } return true; }, IntPtr.Zero); return best; }
  // the wheel turned n notches with a key held (0: none, 0x11 Ctrl, 0x10 Shift); n < 0: towards the user
  public static void Wheel (byte key, int n) { if (key != 0) keybd_event (key, 0, 0, UIntPtr.Zero); System.Threading.Thread.Sleep (40);
    for (int i = 0; i < Math.Abs (n); ++i) { mouse_event (0x0800, 0, 0, n > 0 ? 120 : -120, UIntPtr.Zero); System.Threading.Thread.Sleep (70); }
    if (key != 0) keybd_event (key, 0, 2, UIntPtr.Zero); }
}
'@
[Soak]::Aware()
$inv = [Globalization.CultureInfo]::InvariantCulture
if (-not $Exe -or -not $Out -or -not $Song) { throw 'usage: d2d-soak-check.ps1 -Out <new folder> -Song <a .lynx> -Exe <LYNX.exe> [-Other <LYNX.exe>]' }
if (Test-Path $Out) { throw "$Out exists" }
[void](New-Item -ItemType Directory $Out); $Out = (Resolve-Path $Out).ProviderPath; $Song = (Resolve-Path $Song).ProviderPath

function Hex([byte[]]$b) { -join ($b | % { $_.ToString('x2') }) }
function Op($prof, $name, $argsJson) { # docs/REMOTE_CONTROL.md (as scripts/window-scale-check.ps1)
  $c = Get-Content -Raw "$prof\LYNX\control\connection.json" | ConvertFrom-Json
  $t = New-Object Net.Sockets.TcpClient; $t.Connect('127.0.0.1', [int]$c.port); $s = $t.GetStream(); $s.ReadTimeout = 20000
  try {
    $rd = New-Object IO.StreamReader($s, (New-Object Text.UTF8Encoding $false)); $send = { param($x) $b = [Text.Encoding]::UTF8.GetBytes($x + "`n"); $s.Write($b, 0, $b.Length) }
    $n = [byte[]]::new(16); [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($n); $cn = Hex $n
    $h = New-Object Security.Cryptography.HMACSHA256 (, [Text.Encoding]::ASCII.GetBytes($c.token))
    & $send ('{"type":"hello","protocol":"lynx-control/1","nonce":"' + $cn + '"}'); $ch = $rd.ReadLine() | ConvertFrom-Json
    & $send ('{"type":"auth","proof":"' + (Hex ($h.ComputeHash([Text.Encoding]::ASCII.GetBytes("lynx-control/1`nclient`n$cn`n" + $ch.nonce)))) + '"}'); [void]$rd.ReadLine()
    & $send ('{"op":"' + $name + '","args":' + $argsJson + '}'); $rd.ReadLine()
  } finally { $t.Close() }
}

function Soak($name, $exe) {
  $exe = (Resolve-Path $exe).ProviderPath
  $prof = "$Out\prof-$name"; [void](New-Item -ItemType Directory "$prof\LYNX"); [IO.File]::WriteAllText("$prof\LYNX\language.txt", 'en')
  [IO.File]::WriteAllText("$prof\LYNX\gpu-rendering.txt", '1')
  $env:LYNX_PROFILE_DIR = $prof; $env:LYNX_TEST_MODE = '1'
  $p = Start-Process $exe -ArgumentList '--demo' -PassThru
  $rows = @()
  try {
    for ($k = 0; $k -lt 90 -and -not (Test-Path "$prof\LYNX\control\connection.json"); $k++) { Start-Sleep -Milliseconds 500 }
    if (-not (Test-Path "$prof\LYNX\control\connection.json")) { "$name could not run: no control connection"; return }
    Start-Sleep -Seconds 8; $top = [Soak]::Top($p.Id); [Soak]::ShowWindow($top, 3) | Out-Null; Start-Sleep -Seconds 2
    $opened = Op $prof 'ui.open' (@{ file = $Song } | ConvertTo-Json -Compress); Start-Sleep -Seconds 4
    [void](Op $prof 'ui.layout' '{"style":"pattern"}'); [void](Op $prof 'ui.show' '{"panel":"playlist"}'); Start-Sleep -Seconds 2
    $found = Op $prof 'ui.find' '{"target":"playlist"}'
    if ($found -notmatch '"screen"\s*:\s*\{[^}]*\}') { "$name could not run: no Playlist ($found; opened: $opened)"; return }
    $m = ($Matches[0] -replace '^"screen"\s*:\s*', '') | ConvertFrom-Json
    $cx = [int]($m.x + $m.width * 0.55); $cy = [int]($m.y + $m.height * 0.5) # (ui.find's units: LYNX's own; this runner is at 100 %)
    "$name opened $opened; the pointer at $cx,$cy over the Playlist $($m.x),$($m.y) $($m.width)x$($m.height)"
    $t0 = Get-Date; $next = 0
    while (((Get-Date) - $t0).TotalMinutes -lt $Minutes -and -not $p.HasExited) {
      $s = ((Get-Date) - $t0).TotalSeconds
      if ($s -ge $next) { $p.Refresh(); $rows += [pscustomobject]@{ s = [int]$s; private_mb = [math]::Round($p.PrivateMemorySize64 / 1MB, 1); ws_mb = [math]::Round($p.WorkingSet64 / 1MB, 1); handles = $p.HandleCount }; $next += 10 }
      [Soak]::SetForegroundWindow($top) | Out-Null; [Soak]::SetCursorPos($cx, $cy) | Out-Null
      [Soak]::Wheel(0x11, 3); [Soak]::Wheel(0x11, -3); [Soak]::Wheel(0, -3); [Soak]::Wheel(0, 3); [Soak]::Wheel(0x10, -3); [Soak]::Wheel(0x10, 3)
    }
    if ($p.HasExited) { "$name DIED during the soak (exit code 0x{0:X8})" -f $p.ExitCode } else { $p.Refresh(); $rows += [pscustomobject]@{ s = [int]((Get-Date) - $t0).TotalSeconds; private_mb = [math]::Round($p.PrivateMemorySize64 / 1MB, 1); ws_mb = [math]::Round($p.WorkingSet64 / 1MB, 1); handles = $p.HandleCount } }
  } catch { "$name could not run: $_" }
  finally { $env:LYNX_PROFILE_DIR = $null; $env:LYNX_TEST_MODE = $null; if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; $p.WaitForExit() } }
  $rows | Format-Table -AutoSize | Out-String -Width 120
  $rows | Export-Csv -NoTypeInformation "$Out\$name.csv"
  $base = @($rows | ? { $_.s -ge 60 } | select -First 1); $last = @($rows | select -Last 1)
  if ($base.Count -and $last.Count) { [string]::Format($inv, '{0}: private {1:0.0} MB at {2} s, {3:0.0} MB at {4} s: {5:+0.0;-0.0} MB ({6:+0.0;-0.0} MB a minute); handles {7} -> {8}', $name, $base[0].private_mb, $base[0].s, $last[0].private_mb, $last[0].s, ($last[0].private_mb - $base[0].private_mb), ($last[0].private_mb - $base[0].private_mb) / [math]::Max(0.1, ($last[0].s - $base[0].s) / 60.0), $base[0].handles, $last[0].handles) }
}
Soak 'head' $Exe
if ($Other) { Soak $OtherName $Other }
exit 0
