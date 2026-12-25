# window-scale-check.ps1 (round 191o): does a real LYNX window show its panels at their own size and place?
#
# 0.1.35 drew every docked panel 6-28 % too large on Windows (JUCE fix 68: a Direct2D buffer larger than the window, shown
# stretched). Pictures LYNX renders itself can't show that: only the screen can. This check starts LYNX.exe --demo twice with
# private profiles, drawing with the GPU (Direct2D) and with the CPU (GDI, always right), brings both through the same sizes,
# layouts and windows, copies the screen, and compares
#   panel  the whole main window (#1: also the parts it draws itself, as the toolbar), every native child window and every
#          other top-level window, GPU against CPU: the pixels have to match, at scale 1.00
#   mark   the Record button's red disc against the rectangle LYNX's own ui.find gives (Clip-launch draws it grey: skipped)
# No keyboard or mouse input. It works with any LYNX.exe that has --demo (0.1.31 or newer).
#
#   window-scale-check.ps1 -Exe LYNX.exe -Out <new folder> [-Sizes "1000x700,900x640"] [-Launcher <script that starts it, given exe and profile, and prints the pid>] [-UiScale 150]
#       [-PluginFolder <folder with a .clap or .vst3> -PluginName <instrument>]   also a hosted plugin's window inside LYNX
#   window-scale-check.ps1 -Pair a.png,b.png      compares two pictures only (tests of the check itself)
# Exit 0: right, 1: wrong, 2: the check could not run (no desktop, no window, black capture).
param([string]$Exe, [string]$Out, [string]$Sizes = '1000x700,900x640,1000x700', [string]$Launcher = '', [string]$Pair = '', [int]$Wait = 9, [int]$UiScale = 100, [string]$PluginFolder = '', [string]$PluginName = 'FM10')
$ErrorActionPreference = 'Stop'
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Collections.Generic; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class Win {
  public struct R { public int l, t, r, b; }
  delegate bool P (IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumWindows (P p, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumChildWindows (IntPtr h, P p, IntPtr l);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId (IntPtr h, out uint p);
  [DllImport("user32.dll")] static extern bool IsWindowVisible (IntPtr h);
  [DllImport("user32.dll")] static extern bool GetClientRect (IntPtr h, out R r);
  [DllImport("user32.dll")] static extern bool GetWindowRect (IntPtr h, out R r);
  [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext (IntPtr c);
  [DllImport("user32.dll")] static extern bool SetWindowPos (IntPtr h, IntPtr a, int x, int y, int w, int g, uint f);
  [DllImport("user32.dll")] public static extern uint GetDpiForWindow (IntPtr h);
  [DllImport("user32.dll")] static extern bool ShowWindow (IntPtr h, int c);
  [DllImport("user32.dll")] static extern bool ClientToScreen (IntPtr h, ref Point p);
  public static void Aware() { SetThreadDpiAwarenessContext ((IntPtr) (-4)); }
  public static Rectangle Rect (IntPtr h) { R r; GetWindowRect (h, out r); return Rectangle.FromLTRB (r.l, r.t, r.r, r.b); }
  public static Rectangle Client (IntPtr h) { R r; GetClientRect (h, out r); var p = new Point (0, 0); ClientToScreen (h, ref p); return new Rectangle (p.X, p.Y, r.r, r.b); }
  public static IntPtr[] Tops (uint pid) { var o = new List<IntPtr>(); EnumWindows ((h, l) => { uint p; GetWindowThreadProcessId (h, out p); var r = Rect (h); if (p == pid && IsWindowVisible (h) && r.Width >= 200 && r.Height >= 120) o.Add (h); return true; }, IntPtr.Zero);
    o.Sort ((a, b) => { var x = Rect (a); var y = Rect (b); return ((long) y.Width * y.Height).CompareTo ((long) x.Width * x.Height); }); return o.ToArray(); }
  public static Rectangle[] Children (IntPtr h) { var o = new List<Rectangle>(); EnumChildWindows (h, (c, l) => { var r = Rect (c); if (IsWindowVisible (c) && r.Width >= 150 && r.Height >= 60) o.Add (r); return true; }, IntPtr.Zero); return o.ToArray(); }
  public static void Size (IntPtr h, int w, int g) { ShowWindow (h, 9); var c = Client (h); var o = Rect (h); SetWindowPos (h, IntPtr.Zero, 0, 0, w + o.Width - c.Width, g + o.Height - c.Height, 0x14); }
  public static void Max (IntPtr h) { ShowWindow (h, 3); }
  public static void Shot (Rectangle r, string f) { using (var b = new Bitmap (r.Width, r.Height, PixelFormat.Format24bppRgb)) { using (var g = Graphics.FromImage (b)) g.CopyFromScreen (r.X, r.Y, 0, 0, b.Size); b.Save (f, ImageFormat.Png); } }

  public class Img { public int w, h; public byte[] p; public int s; public float[] g; }
  public static Img Load (string f) { using (var b0 = new Bitmap (f)) using (var b = b0.Clone (new Rectangle (0, 0, b0.Width, b0.Height), PixelFormat.Format24bppRgb)) {
    var d = b.LockBits (new Rectangle (0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format24bppRgb); var o = new Img { w = b.Width, h = b.Height, s = d.Stride, p = new byte[d.Stride * b.Height], g = new float[b.Width * b.Height] };
    Marshal.Copy (d.Scan0, o.p, 0, o.p.Length); b.UnlockBits (d);
    var raw = new float[o.g.Length]; for (int y = 0; y < o.h; ++y) for (int x = 0; x < o.w; ++x) { int i = y * o.s + x * 3; raw[y * o.w + x] = o.p[i] * 0.11f + o.p[i + 1] * 0.59f + o.p[i + 2] * 0.3f; }
    for (int y = 1; y < o.h - 1; ++y) for (int x = 1; x < o.w - 1; ++x) { float t = 0; for (int j = -1; j < 2; ++j) for (int k = -1; k < 2; ++k) t += raw[(y + j) * o.w + x + k]; o.g[y * o.w + x] = t / 9; }
    return o; } }
  // the correlation of a's area r with b's same area drawn sx, sy times as large (from its top left corner)
  static double Corr (Img a, Img b, Rectangle r, double sx, double sy) { double n = 0, A = 0, B = 0, AA = 0, BB = 0, AB = 0;
    for (int y = r.Top + 2; y < r.Bottom - 2; y += 2) for (int x = r.Left + 2; x < r.Right - 2; x += 2) { int u = r.Left + (int) Math.Round ((x - r.Left) / sx), v = r.Top + (int) Math.Round ((y - r.Top) / sy);
      double p = a.g[y * a.w + x], q = b.g[v * b.w + u]; n++; A += p; B += q; AA += p * p; BB += q * q; AB += p * q; }
    double va = AA - A * A / n, vb = BB - B * B / n; return va < 1 || vb < 1 ? -2 : (AB - A * B / n) / Math.Sqrt (va * vb); }
  // { correlation as it is, best correlation, the scales it is at }; corr -2: an even area, nothing to compare
  public static double[] Compare (Img a, Img b, Rectangle r) { r.Intersect (new Rectangle (0, 0, Math.Min (a.w, b.w), Math.Min (a.h, b.h))); double one = Corr (a, b, r, 1, 1), best = one, bx = 1, by = 1;
    for (int i = 0; i <= 45; ++i) for (int k = 0; k < 2; ++k) { double s = 1 + i * 0.01; double c = Corr (a, b, r, s, k == 0 ? s : 1); if (c > best + 0.002) { best = c; bx = s; by = k == 0 ? s : 1; } }
    return new double[] { one, best, bx, by }; }
  // the centre of the strong red pixels in an area, and how many there are
  public static double[] Red (Img a, Rectangle r) { r.Intersect (new Rectangle (0, 0, a.w, a.h)); double n = 0, x0 = 0, y0 = 0; for (int y = r.Top; y < r.Bottom; ++y) for (int x = r.Left; x < r.Right; ++x) { int i = y * a.s + x * 3; if (a.p[i + 2] > 170 && a.p[i + 1] < 110 && a.p[i] < 110) { n++; x0 += x; y0 += y; } }
    return new double[] { n, n > 0 ? x0 / n : -1, n > 0 ? y0 / n : -1 }; }
}
'@
[Win]::Aware()
$inv = [Globalization.CultureInfo]::InvariantCulture
$bad = 0; $seen = 0
function Judge($name, $res) {
  if ($res[0] -lt -1) { "panel $name even area, not compared"; return }
  $script:seen++; $ok = ($res[2] -eq 1 -and $res[3] -eq 1 -and $res[0] -ge 0.9); if (-not $ok) { $script:bad++ }
  "panel $name " + $(if ($ok) { 'right' } else { 'WRONG' }) + [string]::Format($inv, ' match={0:0.000} best={1:0.000} at scale {2:0.00}x{3:0.00}', $res[0], $res[1], $res[2], $res[3])
}
if ($Pair) {
  $f = $Pair -split ','; $a = [Win]::Load($f[0]); $b = [Win]::Load($f[1])
  Judge 'whole picture' ([Win]::Compare($a, $b, (New-Object Drawing.Rectangle 0, 0, $a.w, $a.h)))
  exit $bad
}
if (-not $Exe -or -not $Out) { throw 'usage: window-scale-check.ps1 -Exe <LYNX.exe> -Out <new folder>' }
if (Test-Path $Out) { throw "$Out exists" }
[void](New-Item -ItemType Directory $Out); $Out = (Resolve-Path $Out).ProviderPath; $Exe = (Resolve-Path $Exe).ProviderPath

function Hex([byte[]]$b) { -join ($b | % { $_.ToString('x2') }) }
function Op($run, $name, $argsJson) { # docs/REMOTE_CONTROL.md
  $c = Get-Content -Raw "$($run.prof)\LYNX\control\connection.json" | ConvertFrom-Json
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
function Snap($run, $state) { # the screen and what is on it
  $top = @([Win]::Tops($run.id)); if ($top.Count -eq 0) { throw 'no LYNX window' }
  $c = [Win]::Client($top[0]); $f = "$Out\$($run.name)-$state.png"; [Win]::Shot($c, $f)
  $areas = @($c) + @([Win]::Children($top[0])) + @($top | select -Skip 1 | % { [Win]::Client($_) })
  $rec = $null; try { $rec = (Op $run 'ui.find' '{"target":"toolbar.record"}') } catch {}
  $run.states[$state] = @{ file = $f; client = $c; areas = $areas; record = $rec; dpi = [Win]::GetDpiForWindow($top[0]) }
}
$steps = @(); $i = 0
foreach ($s in $Sizes -split ',') { $i++; $steps += , @("size$i-$s", { param($run) $q = $s -split 'x'; [Win]::Size(@([Win]::Tops($run.id))[0], [int]$q[0], [int]$q[1]) }.GetNewClosure()) }
$steps += , @('maximised', { param($run) [Win]::Max(@([Win]::Tops($run.id))[0]) })
$steps += , @('clipLaunch', { param($run) [void](Op $run 'ui.layout' '{"style":"clipLaunch"}') })
$steps += , @('simple', { param($run) [void](Op $run 'ui.layout' '{"style":"simple"}') })
$steps += , @('editor', { param($run) [void](Op $run 'ui.layout' '{"style":"pattern"}'); [void](Op $run 'ui.editor' '{"channel":4}') })

if ($PluginFolder) {
  $steps += , @('hosted', { param($run)
    [void](Op $run 'plugin.scan' (@{ folders = @($PluginFolder) } | ConvertTo-Json -Compress))
    for ($k = 0; $k -lt 60; $k++) { Start-Sleep -Milliseconds 500; $q = (Op $run 'plugin.scan' '{"status":true}') | ConvertFrom-Json; if (-not $q.result.running) { break } }
    $found = ((Op $run 'instrument.catalog' (@{ query = $PluginName } | ConvertTo-Json -Compress)) | ConvertFrom-Json).result.instruments | ? { $_.type -eq 'hosted' } | select -First 1
    if (-not $found) { throw "no hosted instrument $PluginName in $PluginFolder" }
    $st = ((Op $run 'status' '{}') | ConvertFrom-Json).result
    $a = Op $run 'instrument.replace' (@{ instrumentId = $found.instrumentId; channelIndex = 3; expectedProjectId = $st.projectId; expectedEpoch = $st.controlEpoch; expectedRevision = $st.revision } | ConvertTo-Json -Compress)
    if ($a -notmatch '"ok"\s*:\s*true') { throw "instrument.replace: $a" }
    [void](Op $run 'ui.editor' '{"channel":3}'); Start-Sleep -Seconds 2 })
  $steps += , @('hosted-1300x760', { param($run) [Win]::Size(@([Win]::Tops($run.id))[0], 1300, 760) })
  $steps += , @('hosted-maximised', { param($run) [Win]::Max(@([Win]::Tops($run.id))[0]) })
}

$runs = @()
foreach ($name in 'cpu', 'gpu') {
  $prof = "$Out\prof-$name"; [void](New-Item -ItemType Directory "$prof\LYNX"); [IO.File]::WriteAllText("$prof\LYNX\language.txt", 'en')
  [IO.File]::WriteAllText("$prof\LYNX\gpu-rendering.txt", $(if ($name -eq 'cpu') { '0' } else { '1' }))
  if ($UiScale -ne 100) { [IO.File]::WriteAllText("$prof\LYNX\ui-options.txt", "uiScale=$UiScale`n") }
  if ($Launcher) { $id = [int](& $Launcher $Exe $prof | select -Last 1) }
  else { $env:LYNX_PROFILE_DIR = $prof; $env:LYNX_TEST_MODE = '1'; $id = (Start-Process $Exe -ArgumentList '--demo' -PassThru).Id }
  $run = @{ name = $name; id = $id; prof = $prof; states = @{} }
  try {
    for ($k = 0; $k -lt 90 -and -not (Test-Path "$prof\LYNX\control\connection.json"); $k++) { Start-Sleep -Milliseconds 500 }
    Start-Sleep -Seconds $Wait; Snap $run 'start'
    foreach ($st in $steps) { & $st[1] $run; Start-Sleep -Milliseconds 2500; Snap $run $st[0] }
    $runs += $run
  } catch { "could not run ($name): $_"; exit 2 }
  finally { $p = Get-Process -Id $id -ErrorAction SilentlyContinue; if ($p -and $p.Path -eq $Exe) { Stop-Process -Id $id -Force; $p.WaitForExit() } }
}
foreach ($state in @('start') + @($steps | % { $_[0] })) {
  $c = $runs[0].states[$state]; $g = $runs[1].states[$state]; "state $state client $($g.client.Width)x$($g.client.Height) dpi $($g.dpi)"; $a = [Win]::Load($g.file); $b = [Win]::Load($c.file); $n = 0
  if ($a.w -ne $b.w -or $a.h -ne $b.h) { "$state sizes differ ($($a.w)x$($a.h), $($b.w)x$($b.h))"; $bad++; continue }
  foreach ($r in $g.areas) { $n++; $q = $r; $q.Offset(-$g.client.X, -$g.client.Y); Judge "$state #$n $($q.X),$($q.Y) $($q.Width)x$($q.Height)" ([Win]::Compare($a, $b, $q)) }
  if ($g.record -match '"screen"\s*:\s*\{[^}]*\}') {
    $m = ($Matches[0] -replace '^"screen"\s*:\s*', '') | ConvertFrom-Json; $k = $UiScale / 100.0 * $g.dpi / 96.0 # (ui.find's units are LYNX's own, before the interface size and Windows' scaling)
    $q = New-Object Drawing.Rectangle ([int]($m.x * $k) - $g.client.X), ([int]($m.y * $k) - $g.client.Y), ([int]($m.width * $k)), ([int]($m.height * $k))
    if (([Win]::Red($b, $q))[0] -lt 20) { "mark  $state Record is not red in this layout (CPU drawing), not compared"; continue }
    $z = [Win]::Red($a, $q); $dx = $z[1] - ($q.X + $q.Width / 2.0); $seen++; $ok = ($z[0] -ge 20 -and [Math]::Abs($dx) -le 2.5); if (-not $ok) { $bad++ }
    "mark  $state Record " + $(if ($ok) { 'right' } else { 'WRONG' }) + [string]::Format($inv, ': LYNX says {0},{1} {2}x{3}; {4} red pixels there, {5:0.0} px beside its centre', $q.X, $q.Y, $q.Width, $q.Height, $z[0], $dx)
  }
}
if ($seen -eq 0) { 'nothing could be compared (a black or empty capture)'; exit 2 }
"window_scale=" + $(if ($bad) { "WRONG ($bad of $seen)" } else { "OK ($seen compared)" })
exit [int]($bad -gt 0)
