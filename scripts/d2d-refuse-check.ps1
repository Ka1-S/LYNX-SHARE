# d2d-refuse-check.ps1 (round 193b, JUCE fix 732): does a real LYNX window live through a graphics device that makes no picture
# pages, and show the Playlist all the while and after?
#
# 0.1.36's Windows self-test died at a zoom step of the Playlist where Direct2D could not make a page of its cached picture
# (JUCE 8.0.4 kept the page, null, and wrote into it). A device does that with no memory left or after it went away; a
# runner's device does it only by chance. LYNX's test switch (ui/GpuProbe.h: LYNX_TEST_MODE + LYNX_TEST_D2D_REFUSE=<file>)
# makes Direct2D refuse every new page while the file exists. This check starts LYNX.exe --demo with a private profile,
# drawing with the GPU, shows the Playlist, and with the operating system's own input (the pointer, Ctrl+wheel) and the
# window manager (minimise, restore):
#   start     the Playlist as it is
#   refused   pages refused: Ctrl+wheel in and out over the grid, minimised and restored, Ctrl+wheel again, more than 3 s
#             in all; LYNX has to be alive and the Playlist on the screen (not one even colour)
#   back      pages allowed again: Ctrl+wheel once more; the Playlist on the screen, as at the start
# The switch has to have refused pages (<file>.count), or the run proves nothing.
#
#   d2d-refuse-check.ps1 -Exe LYNX.exe -Out <new folder>
# Exit 0: right, 1: wrong (LYNX died, or the Playlist was not shown), 2: the check could not run (no window, no desktop,
# no page refused).
param([string]$Exe, [string]$Out, [int]$Wait = 9)
$ErrorActionPreference = 'Stop'
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Collections.Generic; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class Win {
  public struct R { public int l, t, r, b; }
  delegate bool P (IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumWindows (P p, IntPtr l);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId (IntPtr h, out uint p);
  [DllImport("user32.dll")] static extern bool IsWindowVisible (IntPtr h);
  [DllImport("user32.dll")] static extern bool GetClientRect (IntPtr h, out R r);
  [DllImport("user32.dll")] static extern bool GetWindowRect (IntPtr h, out R r);
  [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext (IntPtr c);
  [DllImport("user32.dll")] public static extern uint GetDpiForWindow (IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow (IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow (IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetCursorPos (int x, int y);
  [DllImport("user32.dll")] static extern bool ClientToScreen (IntPtr h, ref Point p);
  [DllImport("user32.dll")] static extern void keybd_event (byte k, byte s, uint f, UIntPtr e);
  [DllImport("user32.dll")] static extern void mouse_event (uint f, int x, int y, int d, UIntPtr e);
  public static void Aware() { SetThreadDpiAwarenessContext ((IntPtr) (-4)); }
  public static Rectangle Rect (IntPtr h) { R r; GetWindowRect (h, out r); return Rectangle.FromLTRB (r.l, r.t, r.r, r.b); }
  public static Rectangle Client (IntPtr h) { R r; GetClientRect (h, out r); var p = new Point (0, 0); ClientToScreen (h, ref p); return new Rectangle (p.X, p.Y, r.r, r.b); }
  public static IntPtr[] Tops (uint pid) { var o = new List<IntPtr>(); EnumWindows ((h, l) => { uint p; GetWindowThreadProcessId (h, out p); var r = Rect (h); if (p == pid && IsWindowVisible (h) && r.Width >= 200 && r.Height >= 120) o.Add (h); return true; }, IntPtr.Zero);
    o.Sort ((a, b) => { var x = Rect (a); var y = Rect (b); return ((long) y.Width * y.Height).CompareTo ((long) x.Width * x.Height); }); return o.ToArray(); }
  // Ctrl held, the wheel turned n notches (n < 0: towards the user), as a mouse and a keyboard send them (SendInput)
  public static void CtrlWheel (int n) { keybd_event (0x11, 0, 0, UIntPtr.Zero); System.Threading.Thread.Sleep (60);
    for (int i = 0; i < Math.Abs (n); ++i) { mouse_event (0x0800, 0, 0, n > 0 ? 120 : -120, UIntPtr.Zero); System.Threading.Thread.Sleep (90); }
    keybd_event (0x11, 0, 2, UIntPtr.Zero); }
  public static void Shot (Rectangle r, string f) { using (var b = new Bitmap (r.Width, r.Height, PixelFormat.Format24bppRgb)) { using (var g = Graphics.FromImage (b)) g.CopyFromScreen (r.X, r.Y, 0, 0, b.Size); b.Save (f, ImageFormat.Png); } }
  static float[] Grey (string f, out int w, out int h) { using (var b0 = new Bitmap (f)) using (var b = b0.Clone (new Rectangle (0, 0, b0.Width, b0.Height), PixelFormat.Format24bppRgb)) {
    var d = b.LockBits (new Rectangle (0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format24bppRgb); var p = new byte[d.Stride * b.Height]; Marshal.Copy (d.Scan0, p, 0, p.Length); b.UnlockBits (d);
    w = b.Width; h = b.Height; var g = new float[w * h]; for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { int i = y * d.Stride + x * 3; g[y * w + x] = p[i] * 0.11f + p[i + 1] * 0.59f + p[i + 2] * 0.3f; } return g; } }
  // { standard deviation of a's area, correlation of a's area with b's (b may be null: -2) }
  public static double[] Look (string fa, string fb, Rectangle r) { int w, h; var a = Grey (fa, out w, out h); float[] b = null; int w2 = 0, h2 = 0; if (!String.IsNullOrEmpty (fb)) b = Grey (fb, out w2, out h2); // (PowerShell passes $null as "")
    r.Intersect (new Rectangle (0, 0, w, h)); if (b != null) r.Intersect (new Rectangle (0, 0, w2, h2));
    double n = 0, A = 0, B = 0, AA = 0, BB = 0, AB = 0; for (int y = r.Top; y < r.Bottom; y += 2) for (int x = r.Left; x < r.Right; x += 2) { double p = a[y * w + x], q = b != null ? b[y * w2 + x] : 0; n++; A += p; AA += p * p; B += q; BB += q * q; AB += p * q; }
    if (n < 1) return new double[] { 0, -2 }; double va = AA - A * A / n, vb = BB - B * B / n;
    return new double[] { Math.Sqrt (Math.Max (0, va / n)), b == null || va < 1 || vb < 1 ? -2 : (AB - A * B / n) / Math.Sqrt (va * vb) }; }
}
'@
[Win]::Aware()
$inv = [Globalization.CultureInfo]::InvariantCulture
if (-not $Exe -or -not $Out) { throw 'usage: d2d-refuse-check.ps1 -Exe <LYNX.exe> -Out <new folder>' }
if (Test-Path $Out) { throw "$Out exists" }
[void](New-Item -ItemType Directory $Out); $Out = (Resolve-Path $Out).ProviderPath; $Exe = (Resolve-Path $Exe).ProviderPath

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

$prof = "$Out\prof"; [void](New-Item -ItemType Directory "$prof\LYNX"); [IO.File]::WriteAllText("$prof\LYNX\language.txt", 'en')
[IO.File]::WriteAllText("$prof\LYNX\gpu-rendering.txt", '1')
$flag = "$Out\refuse.flag"; $count = "$flag.count"
$env:LYNX_PROFILE_DIR = $prof; $env:LYNX_TEST_MODE = '1'; $env:LYNX_TEST_D2D_REFUSE = $flag
$p = Start-Process $Exe -ArgumentList '--demo' -PassThru
$env:LYNX_TEST_D2D_REFUSE = $null
$bad = 0
function Alive($when) { if ($p.HasExited) { "LYNX DIED $when (exit code 0x{0:X8})" -f $p.ExitCode; "d2d_refuse=WRONG (LYNX died $when)"; exit 1 } }
function Snap($state) {
  $top = @([Win]::Tops($p.Id)); if ($top.Count -eq 0) { throw "no LYNX window ($state)" }
  $c = [Win]::Client($top[0]); $f = "$Out\$state.png"; [Win]::Shot($c, $f); return @{ file = $f; client = $c; dpi = [Win]::GetDpiForWindow($top[0]) }
}
function Judge($state, $snap, $ref) {
  $r = [Win]::Look($snap.file, $(if ($ref) { $ref.file } else { $null }), $script:area)
  $shown = $r[0] -ge 6; $same = (-not $ref) -or $r[1] -ge 0.6
  if (-not ($shown -and $same)) { $script:bad++ }
  "$state Playlist " + $(if ($shown -and $same) { 'shown' } elseif (-not $shown) { 'NOT SHOWN (one even colour)' } else { 'NOT AS AT THE START' }) +
    [string]::Format($inv, ': spread {0:0.0}', $r[0]) + $(if ($ref) { [string]::Format($inv, ', match with the start {0:0.000}', $r[1]) } else { '' })
}
try {
  for ($k = 0; $k -lt 90 -and -not (Test-Path "$prof\LYNX\control\connection.json"); $k++) { Start-Sleep -Milliseconds 500 }
  if (-not (Test-Path "$prof\LYNX\control\connection.json")) { "could not run: LYNX opened no control connection"; Alive 'at the start'; exit 2 }
  Start-Sleep -Seconds $Wait; Alive 'at the start'
  $top = @([Win]::Tops($p.Id))[0]; [Win]::ShowWindow($top, 3) | Out-Null; Start-Sleep -Seconds 2
  [void](Op $prof 'ui.layout' '{"style":"pattern"}'); [void](Op $prof 'ui.show' '{"panel":"playlist"}'); Start-Sleep -Seconds 2
  $found = Op $prof 'ui.find' '{"target":"playlist"}'
  if ($found -notmatch '"screen"\s*:\s*\{[^}]*\}') { "could not run: ui.find gave no Playlist ($found)"; exit 2 }
  $m = ($Matches[0] -replace '^"screen"\s*:\s*', '') | ConvertFrom-Json
  $start = Snap 'start'; $k = $start.dpi / 96.0
  $script:area = New-Object Drawing.Rectangle ([int]($m.x * $k) - $start.client.X + 4), ([int]($m.y * $k) - $start.client.Y + 4), ([int]($m.width * $k) - 8), ([int]($m.height * $k) - 8)
  "Playlist at $($script:area.X),$($script:area.Y) $($script:area.Width)x$($script:area.Height) in the window's $($start.client.Width)x$($start.client.Height), dpi $($start.dpi)"
  if ($script:area.Width -lt 200 -or $script:area.Height -lt 100) { "could not run: the Playlist is too small"; exit 2 }
  if (([Win]::Look($start.file, $null, $script:area))[0] -lt 6) { "could not run: the Playlist is one even colour at the start (a black capture?)"; exit 2 }
  Judge 'start' $start $null
  # (over the grid's lower left: an empty song has its welcome card in the middle)
  $cx = $start.client.X + $script:area.X + [int]($script:area.Width * 0.25); $cy = $start.client.Y + $script:area.Y + [int]($script:area.Height * 0.85)
  $wheel = { param($n) [Win]::SetForegroundWindow($top) | Out-Null; [Win]::SetCursorPos($cx, $cy) | Out-Null; Start-Sleep -Milliseconds 150; [Win]::CtrlWheel($n); Start-Sleep -Milliseconds 400 }

  # refused: zoom in and out, minimise and restore, zoom again
  [IO.File]::WriteAllText($flag, 'refuse'); $t0 = Get-Date; Start-Sleep -Milliseconds 300
  & $wheel 3; Alive 'at a zoom step in, with pages refused'; & $wheel -3; Alive 'at a zoom step out, with pages refused'
  [Win]::ShowWindow($top, 6) | Out-Null; Start-Sleep -Seconds 1; Alive 'minimised, with pages refused'
  [Win]::ShowWindow($top, 9) | Out-Null; [Win]::ShowWindow($top, 3) | Out-Null; Start-Sleep -Seconds 1; Alive 'restored, with pages refused'
  & $wheel 2; & $wheel -2; Alive 'at a zoom step after the restore, with pages refused'
  while (((Get-Date) - $t0).TotalSeconds -lt 3.5) { Start-Sleep -Milliseconds 250 }
  Alive 'with pages refused'; $refusedSnap = Snap 'refused'
  $n = 0; if (Test-Path $count) { $n = [int]((Get-Content $count -Raw) -replace '[^0-9]', '') }
  "pages refused by the test switch: $n"
  if ($n -eq 0) { "could not run: the switch refused no page (a LYNX without it, or no GPU drawing): this run proves nothing"; exit 2 }
  Judge 'refused' $refusedSnap $null

  # back: pages allowed again
  Remove-Item $flag; Start-Sleep -Milliseconds 300
  & $wheel 1; & $wheel -1; Start-Sleep -Seconds 2.5; Alive 'after pages were allowed again'
  Judge 'back' (Snap 'back') $start
  $n2 = [int]((Get-Content $count -Raw) -replace '[^0-9]', ''); "pages refused after the switch was turned off: $($n2 - $n)"
  if ($n2 -ne $n) { "the switch still refused pages after its file was gone"; $bad++ }
} catch { "could not run: $_"; Alive 'during the check'; exit 2 }
finally { if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; $p.WaitForExit() } }
"d2d_refuse=" + $(if ($bad) { "WRONG ($bad)" } else { 'OK (LYNX lived through refused pages and showed the Playlist)' })
exit [int]($bad -gt 0)
