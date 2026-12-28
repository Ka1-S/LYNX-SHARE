# frames193c.ps1 (round 193c, #404, throw-away branch): which picture does the video window show when a user moves through a
# film by hand? Real input only (SendInput): LYNX opens the project given as its argument (as a double-click on the file does),
# a double-click on the film in the Playlist opens the video window, Alt+Numpad* (Jump to the next song marker, in 0.1.35.1
# and now) moves the song position to each marker, and with -Steps, Right / Left and the window's own frame buttons step frame
# by frame. After each press the window is photographed and the frame read from the picture: every frame of the films of
# frames193c.py shows its own number as stripes. What was right comes from ffprobe's frame times (plan.json).
#
#   frames193c.ps1 -Exe LYNX.exe -Plan films\plan.json -Out <new folder> [-Steps]
# Prints "ok   ..." / "FAIL ..." lines and writes them to <Out>\report.txt. Exit 0: all ok, 1: a FAIL, 2: the check could not run.
param([string]$Exe, [string]$Plan, [string]$Out, [switch]$Steps)
$ErrorActionPreference = 'Stop'
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Collections.Generic; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class U {
  public struct R { public int l, t, r, b; }
  delegate bool P (IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumWindows (P p, IntPtr l);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId (IntPtr h, out uint p);
  [DllImport("user32.dll")] static extern bool IsWindowVisible (IntPtr h);
  [DllImport("user32.dll")] static extern bool GetClientRect (IntPtr h, out R r);
  [DllImport("user32.dll")] static extern bool GetWindowRect (IntPtr h, out R r);
  [DllImport("user32.dll")] static extern bool ClientToScreen (IntPtr h, ref Point p);
  [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext (IntPtr c);
  [DllImport("user32.dll")] static extern bool SetWindowPos (IntPtr h, IntPtr a, int x, int y, int w, int g, uint f);
  [DllImport("user32.dll")] static extern bool SetCursorPos (int x, int y);
  [DllImport("user32.dll")] static extern uint SendInput (uint n, INPUT[] i, int size);
  [StructLayout(LayoutKind.Sequential)] struct MOUSEINPUT { public int dx, dy; public uint data, flags, time; public IntPtr extra; }
  [StructLayout(LayoutKind.Sequential)] struct KEYBDINPUT { public ushort vk, scan; public uint flags, time; public IntPtr extra; }
  [StructLayout(LayoutKind.Explicit)] struct UNION { [FieldOffset(0)] public MOUSEINPUT m; [FieldOffset(0)] public KEYBDINPUT k; }
  [StructLayout(LayoutKind.Sequential)] struct INPUT { public uint type; public UNION u; }
  public static void Aware() { SetThreadDpiAwarenessContext ((IntPtr) (-4)); }
  public static Rectangle Rect (IntPtr h) { R r; GetWindowRect (h, out r); return Rectangle.FromLTRB (r.l, r.t, r.r, r.b); }
  public static Rectangle Client (IntPtr h) { R r; GetClientRect (h, out r); var p = new Point (0, 0); ClientToScreen (h, ref p); return new Rectangle (p.X, p.Y, r.r, r.b); }
  public static IntPtr[] Tops (uint pid) { var o = new List<IntPtr>(); EnumWindows ((h, l) => { uint p; GetWindowThreadProcessId (h, out p); var r = Rect (h); if (p == pid && IsWindowVisible (h) && r.Width >= 120 && r.Height >= 90) o.Add (h); return true; }, IntPtr.Zero);
    o.Sort ((a, b) => { var x = Rect (a); var y = Rect (b); return ((long) y.Width * y.Height).CompareTo ((long) x.Width * x.Height); }); return o.ToArray(); }
  [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
  public static IntPtr Foreground() { return GetForegroundWindow(); }
  public static void OnTop (IntPtr h) { SetWindowPos (h, new IntPtr (-1), 0, 0, 0, 0, 0x0013); } // HWND_TOPMOST, no move / size / activation
  static INPUT Mouse (uint flags) { var i = new INPUT(); i.type = 0; i.u.m.flags = flags; return i; }
  [DllImport("user32.dll")] static extern uint MapVirtualKey (uint code, uint type);
  // as a real keyboard sends it: the virtual key and its scan code, the extended bit for the arrows, Home/End/PgUp/PgDn and
  // Numpad / (the eighth try: without the scan code Windows' WM_CHAR names no key)
  static INPUT Key (ushort vk, bool up) { var i = new INPUT(); i.type = 1; i.u.k.vk = vk; i.u.k.scan = (ushort) MapVirtualKey (vk, 0); uint f = up ? 2u : 0u; if ((vk >= 0x21 && vk <= 0x28) || vk == 0x6F) f |= 1u; i.u.k.flags = f; return i; }
  // Where LYNX's frame step lands (core/VideoTrack.cpp stepFrames: the first tick inside the next project frame; 1920 ticks
  // a second at 120 BPM) and the film's frame shown there (the last one that starts at or before it)
  static long FrameOf (long tick, int num, int den) { return (long) Math.Floor (tick / 1920.0 * num / den + 1e-6); }
  public static long StepTick (long from, int by, int num, int den) {
    long target = FrameOf (Math.Max (0L, from), num, den) + by; double start = target * (double) den / num;
    if (start <= 0.0) return 0; long tick = Math.Max (0L, (long) Math.Floor (start * 1920.0) - 1);
    for (int i = 0; i < 8 && FrameOf (tick, num, den) < target; ++i) ++tick;
    return tick;
  }
  public static int FilmFrame (double[] starts, double seconds) { int k = 0; for (int i = 0; i < starts.Length; ++i) if (starts[i] <= seconds + 1e-9) k = i; return k; }
  public static void Click (int x, int y, int count) {
    SetCursorPos (x, y); System.Threading.Thread.Sleep (120);
    for (int c = 0; c < count; ++c) { SendInput (2, new[] { Mouse (0x2), Mouse (0x4) }, Marshal.SizeOf (typeof (INPUT))); System.Threading.Thread.Sleep (60); }
  }
  [DllImport("user32.dll")] static extern short GetKeyState (int vk);
  public static bool NumLockOn() { return (GetKeyState (0x90) & 1) != 0; }
  // (the modifier held as a hand holds it: JUCE reads modifiers with GetAsyncKeyState, so a modifier pressed and released in
  // the same SendInput batch is already up when the key's message is handled; the proof build's key log showed "mods 0")
  public static void PressWith (ushort mod, ushort vk) {
    var size = Marshal.SizeOf (typeof (INPUT));
    SendInput (1, new[] { Key (mod, false) }, size); System.Threading.Thread.Sleep (120);
    SendInput (2, new[] { Key (vk, false), Key (vk, true) }, size); System.Threading.Thread.Sleep (250);
    SendInput (1, new[] { Key (mod, true) }, size);
  }
  // how many pixels differ between two pictures of the same size (every 2nd pixel of every 2nd row)
  public static int Differ (Bitmap a, Bitmap b) {
    int n = 0; for (int y = 0; y < Math.Min (a.Height, b.Height); y += 2) for (int x = 0; x < Math.Min (a.Width, b.Width); x += 2) if (a.GetPixel (x, y).ToArgb() != b.GetPixel (x, y).ToArgb()) ++n;
    return n;
  }
  public static void Press (ushort vk, bool alt) {
    if (alt) { PressWith (0x12, vk); return; } // (Alt held as a hand holds it, see PressWith)
    SendInput (2, new[] { Key (vk, false), Key (vk, true) }, Marshal.SizeOf (typeof (INPUT)));
  }
  [DllImport("user32.dll")] static extern IntPtr WindowFromPoint (Point p);
  [DllImport("user32.dll")] static extern IntPtr GetAncestor (IntPtr h, uint flags);
  public static IntPtr TopAt (int x, int y) { return GetAncestor (WindowFromPoint (new Point (x, y)), 2); } // GA_ROOT
  public static Bitmap Grab (Rectangle r) { if (r.Width < 1 || r.Height < 1) r = new Rectangle (r.X, r.Y, 8, 8); var b = new Bitmap (r.Width, r.Height, PixelFormat.Format24bppRgb); using (var g = Graphics.FromImage (b)) g.CopyFromScreen (r.X, r.Y, 0, 0, b.Size); return b; }
  static int Lum (Bitmap b, int x, int y) { var c = b.GetPixel (x, y); return (c.R + c.G + c.B) / 3; }
  // The frame number in a picture of the video window: on rows across it, the stripes white | black | 6 bits | black | white
  public static int Frame (Bitmap b, out string how) {
    var votes = new Dictionary<int, int>(); int rows = 0;
    for (int k = 4; k <= 16; ++k) {
      int y = b.Height * k / 20; if (y >= b.Height) continue; ++rows;
      int L = -1, Rt = -1; for (int x = 0; x < b.Width; ++x) if (Lum (b, x, y) > 200) { if (L < 0) L = x; Rt = x; }
      if (L < 0 || Rt - L < 40) continue;
      double s = (Rt - L + 1) / 10.0; var st = new int[10]; bool sure = true;
      for (int i = 0; i < 10; ++i) { int v = Lum (b, (int) (L + (i + 0.5) * s), y); st[i] = v > 128 ? 1 : 0; if (v > 70 && v < 185) sure = false; }
      if (! sure || st[0] != 1 || st[1] != 0 || st[8] != 0 || st[9] != 1) continue;
      int n = 0; for (int i = 2; i < 8; ++i) n = n * 2 + st[i];
      votes[n] = votes.ContainsKey (n) ? votes[n] + 1 : 1;
    }
    int best = -1, most = 0; foreach (var v in votes) if (v.Value > most) { best = v.Key; most = v.Value; }
    how = most + " of " + rows + " rows" + (votes.Count > 1 ? ", " + votes.Count + " different readings" : "");
    return most >= 2 && votes.Count == 1 ? best : (most >= 3 ? best : -1);
  }
  // Where the film's thumbnails are in a picture of the main window: a row with a white run followed by a black run at least as
  // long, many rows in a column (the first and second stripe of a frame)
  public static Point Film (Bitmap b) {
    var hits = new List<Point>();
    for (int y = 0; y < b.Height; y += 2) {
      for (int x = 0; x + 8 < b.Width; ) {
        var c = b.GetPixel (x, y); if (c.R < 235 || c.G < 235 || c.B < 235) { ++x; continue; }
        int w0 = x; while (x < b.Width && Lum (b, x, y) > 225) ++x; int wl = x - w0;
        int b0 = x; while (x < b.Width && Lum (b, x, y) < 25) ++x; int bl = x - b0;
        if (wl >= 2 && wl <= 60 && bl >= wl && bl <= wl * 12) hits.Add (new Point (b0 + Math.Min (bl / 2, 6), y));
      }
    }
    if (hits.Count < 6) return Narrow (b);
    // the column with the most hits, and the middle of its rows
    var byX = new Dictionary<int, List<int>>(); foreach (var h in hits) { int k = h.X / 8; if (! byX.ContainsKey (k)) byX[k] = new List<int>(); byX[k].Add (h.Y); }
    int bestK = -1; foreach (var e in byX) if (bestK < 0 || e.Value.Count > byX[bestK].Count) bestK = e.Key;
    var ys = byX[bestK]; ys.Sort(); if (ys.Count < 15) return Narrow (b);
    int xs = 0, n = 0; foreach (var h in hits) if (h.X / 8 == bestK) { xs += h.X; ++n; }
    return new Point (xs / n, ys[ys.Count / 2]);
  }
  // Zoomed out, a short film is a narrow clip whose thumbnail shows only its first (white) stripe: a white run 4 to 60 px
  // wide at the same place on at least 25 rows (every 2nd row: 50 px), as no text or button is
  public static Point Narrow (Bitmap b) {
    var byX = new Dictionary<int, List<Point>>();
    for (int y = 0; y < b.Height; y += 2)
      for (int x = 0; x < b.Width; ) {
        if (Lum (b, x, y) <= 225) { ++x; continue; }
        int w0 = x; while (x < b.Width && Lum (b, x, y) > 225) ++x; int wl = x - w0;
        if (wl >= 4 && wl <= 60) { int k = w0 / 4; if (! byX.ContainsKey (k)) byX[k] = new List<Point>(); byX[k].Add (new Point (w0 + wl / 2, y)); }
      }
    int bestK = -1; foreach (var e in byX) if (bestK < 0 || e.Value.Count > byX[bestK].Count) bestK = e.Key;
    if (bestK < 0 || byX[bestK].Count < 25) return new Point (-1, -1);
    var pts = byX[bestK]; pts.Sort ((p, q) => p.Y.CompareTo (q.Y)); return pts[pts.Count / 2];
  }
}
'@
[U]::Aware()
if (-not $Exe -or -not $Plan -or -not $Out) { throw 'usage: frames193c.ps1 -Exe <LYNX.exe> -Plan <plan.json> -Out <new folder> [-Steps]' }
if (Test-Path $Out) { throw "$Out exists" }
[void](New-Item -ItemType Directory $Out); $Out = (Resolve-Path $Out).ProviderPath; $Exe = (Resolve-Path $Exe).ProviderPath
$films = Get-Content -Raw $Plan | ConvertFrom-Json
$report = "$Out\report.txt"; $fails = 0; $cannot = 0; $shot = 0
function Say($line) { Write-Host $line; Add-Content -Path $report -Value $line }
function Picture($win, $tag) {
  $script:shot++; $c = [U]::Client($win); $b = [U]::Grab($c); $how = ''
  try { $n = [U]::Frame($b, [ref]$how); $b.Save(("$Out\{0:000}-{1}.png" -f $script:shot, $tag), [Drawing.Imaging.ImageFormat]::Png) } finally { $b.Dispose() }
  return @($n, $how)
}
function Look($film, $win, $label, $want) {
  Start-Sleep -Milliseconds 1500
  $r = Picture $win $film.name; $got = $r[0]
  for ($t = 0; $t -lt 3 -and $got -ne $want; $t++) { Start-Sleep -Seconds 1; $r = Picture $win $film.name; $got = $r[0] } # (up to 3 s more)
  # (the main window too, for its position display and the Pattern/Song buttons, and which window has the keys)
  $mc = [U]::Client($main); $mb = [U]::Grab($mc); try { $mb.Save(("$Out\{0:000}-{1}-main.png" -f $script:shot, $film.name), [Drawing.Imaging.ImageFormat]::Png) } finally { $mb.Dispose() }
  $fg = [U]::Foreground(); Say ("note {0}: keys go to {1}" -f $film.name, $(if ($fg -eq $main) { 'the main window' } elseif ($fg -eq $win) { 'the video window' } else { "another window ($fg)" }))
  if ($got -eq $want) { Say ("ok   {0}: {1}  [frame {2}; {3}]" -f $film.name, $label, $got, $r[1]) }
  else { $script:fails++; Say ("FAIL {0}: {1}  [frame {2} shown, {3} is right; {4}]" -f $film.name, $label, $(if ($got -lt 0) { 'none' } else { $got }), $want, $r[1]) }
  return $got
}

# Round 193c, JUCE fix 723: the numeric keypad's * + - / by real SendInput with scan codes (as a keyboard sends them), on
# whichever build runs. Lines "pad ...": what changed on the screen; the Verdict step compares the builds.
function Area($r, $name) { $b = [U]::Grab($r); $b.Save("$Out\pad-$name.png", [Drawing.Imaging.ImageFormat]::Png); return $b }
function NumpadChecks($main, $video) {
  $vr = [U]::Rect($video); [U]::Click($vr.Right - 23, $vr.Y + 15, 1); Start-Sleep -Milliseconds 800 # (the video window's close button)
  $mc = [U]::Client($main)
  $focus = { [U]::Click($mc.X + 110, $mc.Bottom - 30, 1); Start-Sleep -Milliseconds 500 }
  $patternBox = New-Object Drawing.Rectangle ($mc.Right - 150), ($mc.Y + 38), 120, 32
  $searchBox = New-Object Drawing.Rectangle ($mc.X + 10), ($mc.Y + 144), 130, 24
  foreach ($lock in @('on', 'off')) {
    if (([U]::NumLockOn() -and $lock -eq 'off') -or (-not [U]::NumLockOn() -and $lock -eq 'on')) { [U]::Press(0x90, $false); Start-Sleep -Milliseconds 400 }
    Say ("pad numlock {0}: asked {1}, Windows says {2}" -f $lock, $lock, $(if ([U]::NumLockOn()) { 'on' } else { 'off' }))
    & $focus
    $metroArea = New-Object Drawing.Rectangle ($mc.X + 5), ($mc.Y + 170), 200, 300
    $p0 = Area $patternBox "pattern0-$lock"; $n0 = Area $metroArea "padmetro0-$lock"; [U]::Press(0x6B, $false); Start-Sleep -Milliseconds 700
    $p1 = Area $patternBox "pattern1-$lock"; $n1 = Area $metroArea "padmetro1-$lock"; [U]::Press(0x6D, $false); Start-Sleep -Milliseconds 700
    # (the negative of the old-binding row: keys.json binds only Ctrl++ to the Browser toggle, so plain Numpad + stays the next pattern)
    Say ("pad negative numlock {0}: plain Numpad + with the old Ctrl++ binding saved changed {1} pixels of the Browser (want 0)" -f $lock, [U]::Differ($n0, $n1))
    $p2 = Area $patternBox "pattern2-$lock"
    Say ("pad numlock {0}: Numpad + (next pattern) changed {1} pixels of the pattern box, then Numpad - (previous) left {2} different from the start" -f $lock, [U]::Differ($p0, $p1), [U]::Differ($p0, $p2))
    # the Browser's search: typed with the numeric keypad's * and +, then emptied (Ctrl+A, Delete)
    [U]::Click($searchBox.X + 60, $searchBox.Y + 12, 1); Start-Sleep -Milliseconds 500
    $s0 = Area $searchBox "search0-$lock"; [U]::Press(0x6A, $false); Start-Sleep -Milliseconds 200; [U]::Press(0x6B, $false); Start-Sleep -Milliseconds 200; [U]::Press(0xBF, $false); Start-Sleep -Milliseconds 600 # (and the main / key, 192d)
    $s1 = Area $searchBox "search1-$lock"
    Say ("pad numlock {0}: Numpad *, Numpad + and the main / typed into the Browser's search changed {1} pixels of it (pad-search1-{0}.png)" -f $lock, [U]::Differ($s0, $s1))
    [U]::PressWith(0x11, 0x41); Start-Sleep -Milliseconds 200; [U]::Press(0x2E, $false); Start-Sleep -Milliseconds 400
  }
  if (-not [U]::NumLockOn()) { [U]::Press(0x90, $false); Start-Sleep -Milliseconds 300 }
  # an old key of the user's: Ctrl+Numpad+ recorded as "Ctrl++" on the Browser toggle (keys.json above) still works
  & $focus; $metroBox = New-Object Drawing.Rectangle ($mc.X + 5), ($mc.Y + 170), 200, 300
  $m0 = Area $metroBox "metro0"; [U]::PressWith(0x11, 0x6B); Start-Sleep -Milliseconds 700; $m1 = Area $metroBox "metro1"
  Say ("pad old binding: Ctrl+Numpad+ (saved as Ctrl++ on 'Show, focus or hide the Browser') changed {0} pixels of the Browser" -f [U]::Differ($m0, $m1))
  [U]::PressWith(0x11, 0x6B); Start-Sleep -Milliseconds 300
  # step edit: the Piano roll (F7), step edit on (Ctrl+E), then Numpad * (a step on): the window must change
  & $focus; [U]::Press(0x76, $false); Start-Sleep -Milliseconds 1200
  # Q91: in the Piano roll, Numpad + reaches the old "+" on Zoom in (keys.json above)
  $z0 = Area $mc "zoom0"; [U]::Press(0x6B, $false); Start-Sleep -Milliseconds 800; $z1 = Area $mc "zoom1"
  Say ("pad Q91 piano roll: Numpad + (the old '+' on the Piano roll's Zoom in) changed {0} pixels of the main window (pad-zoom0/1.png)" -f [U]::Differ($z0, $z1))
  [U]::PressWith(0x11, 0x45); Start-Sleep -Milliseconds 800
  $w0 = Area $mc "step0"; [U]::Press(0x6A, $false); Start-Sleep -Milliseconds 800; $w1 = Area $mc "step1"
  Say ("pad step edit: Numpad * changed {0} pixels of the main window (pad-step0/1.png)" -f [U]::Differ($w0, $w1))
  [U]::PressWith(0x11, 0x45); Start-Sleep -Milliseconds 300
}

foreach ($film in $films) {
  $prof = "$Out\prof-$($film.name)"; [void](New-Item -ItemType Directory "$prof\LYNX"); [IO.File]::WriteAllText("$prof\LYNX\language.txt", 'en')
  # (the user's own key as a Windows LYNX before 0.1.36 saved Ctrl+Numpad+: "Ctrl++", on the Browser's show/hide; it must still work; the metronome button is off the runner's narrow window)
  # (Q91: and a Piano roll key recorded the same way, Numpad + saved as "+" on Zoom in: it must keep working in the Piano roll
  # and must not take Numpad + (the next pattern) from the other panels)
  if ($film.name -eq 'even') { [IO.File]::WriteAllText("$prof\LYNX\keys.json", "{`n  `"panel.browser`": [`"Ctrl++`"],`n  `"pianoRoll.zoomIn`": [`"+`"]`n}`n") }
  $env:LYNX_PROFILE_DIR = $prof; $env:LYNX_TEST_MODE = '1'
  $p = Start-Process $Exe -ArgumentList ('"' + $film.project + '"') -PassThru
  try {
    $main = $null
    for ($k = 0; $k -lt 60 -and -not $main; $k++) { Start-Sleep -Milliseconds 500; $t = @([U]::Tops($p.Id)); if ($t.Count -gt 0) { $main = $t[0] } }
    if (-not $main) { $cannot++; Say "FAIL $($film.name): no LYNX window"; continue }
    # the film's thumbnails in the Playlist (they come a moment after the window), then a double-click on them
    $at = New-Object Drawing.Point -1, -1
    # (the Channel rack may cover the video lane: F6 "shows, focuses or hides" it, so up to three presses hide it; the
    # first click on the main window's title bar gives LYNX the keys)
    for ($k = 0; $k -lt 20 -and $at.X -lt 0; $k++) {
      if ($k -eq 3 -or $k -eq 6 -or $k -eq 9) {
        $mr = [U]::Rect($main); [U]::Click($mr.X + [int]($mr.Width * 0.62), $mr.Y + 8, 1); Start-Sleep -Milliseconds 400
        [U]::Press(0x75, $false); Say "note $($film.name): F6 pressed (the Channel rack may cover the film)"
      }
      $t = @([U]::Tops($p.Id)); if ($t.Count -gt 1) { $main = $t | Sort-Object { $r0 = [U]::Rect($_); - $r0.Width * $r0.Height } | Select-Object -First 1 }
      Start-Sleep -Seconds 1; $c = [U]::Client($main); $b = [U]::Grab($c)
      try { $f = [U]::Film($b); if ($f.X -ge 0) { $at = New-Object Drawing.Point ($f.X + $c.X), ($f.Y + $c.Y) } ; if ($k -eq 0 -or $k -ge 3 -or $f.X -ge 0) { $b.Save("$Out\$($film.name)-main.png", [Drawing.Imaging.ImageFormat]::Png) } } finally { $b.Dispose() }
    }
    if ($at.X -lt 0) { $cannot++; Say "FAIL $($film.name): the film's pictures are not in the Playlist (see $($film.name)-main.png)"; continue }
    [U]::Click($at.X, $at.Y, 2)
    $video = $null
    for ($k = 0; $k -lt 20 -and -not $video; $k++) { Start-Sleep -Milliseconds 500; $t = @([U]::Tops($p.Id)); if ($t.Count -ge 2) { $video = $t | ? { $_ -ne $main } | select -First 1 } }
    if (-not $video) { $cannot++; Say "FAIL $($film.name): a double-click on the film at $($at.X),$($at.Y) opened no video window"; continue }
    [U]::OnTop($video); $vr = [U]::Rect($video); Say "note $($film.name): video window $($vr.Width)x$($vr.Height) at $($vr.X),$($vr.Y); film found at $($at.X),$($at.Y)"
    [void](Look $film $video 'the song start' 0)
    # the main window gets the keys: a click on its title bar
    # (a click on the Browser's empty sample-preview strip, bottom left, left of the video window: the title bar click left
    # the keys with the video window in the fifth try)
    $mc = [U]::Client($main); [U]::Click($mc.X + 110, $mc.Bottom - 30, 1); Start-Sleep -Milliseconds 600
    $fg = [U]::Foreground(); Say ("note {0}: after the click on the main window the keys go to {1}" -f $film.name, $(if ($fg -eq $main) { 'the main window' } elseif ($fg -eq $video) { 'the video window' } else { "another window ($fg)" }))
    foreach ($m in $film.markers) { [U]::Press(0x6A, $true); [void](Look $film $video ("Alt+Numpad*, the next marker: " + $m.label) $m.frame) }
    if ($Steps) {
      # back to the third marker (inside the long frame of phone.mp4), then the keys and the buttons of the video window
      for ($k = 0; $k -lt 3; $k++) { [U]::Press(0x6F, $true); Start-Sleep -Milliseconds 300 }
      $m = $film.markers[2]; $e = Look $film $video ("Alt+Numpad/ three times, back to: " + $m.label) $m.frame
      $e = $m.frame; $vc = [U]::Client($video); $tick = [long] $m.tick
      $rate = "$($film.rate)".Split('/'); $num = [int] $rate[0]; $den = $(if ($rate.Count -gt 1) { [int] $rate[1] } else { 1 }); $starts = [double[]] $film.starts
      [U]::Click($vc.X + [int]($vc.Width / 2), $vc.Y + [int](($vc.Height - 36) / 2), 1); Start-Sleep -Milliseconds 700 # (the picture takes the keys)
      foreach ($s in @(@(0x27, 1, 'Right'), @(0x27, 1, 'Right again'), @(0x25, -1, 'Left'), @(0x25, -1, 'Left again'), @(0x25, -1, 'and Left once more'))) {
        [U]::Press([uint16]$s[0], $false); $tick = [U]::StepTick($tick, $s[1], $num, $den); $e = [U]::FilmFrame($starts, $tick / 1920.0)
        [void](Look $film $video ("{0} (to tick {1}, {2:0.0000} s)" -f $s[2], $tick, ($tick / 1920.0)) $e)
      }
      # the frame buttons under the picture: back at 8..40, forward at 80..112 px, in the middle of the strip of 36 px
      $vc = [U]::Client($video); $y = $vc.Bottom - 18
      foreach ($s in @(@(96, 1, 'the Next frame button'), @(96, 1, 'the Next frame button again'), @(24, -1, 'the Previous frame button'))) {
        $under = [U]::TopAt($vc.X + $s[0], $y); Say ("note {0}: under the click at {1},{2}: {3}" -f $film.name, ($vc.X + $s[0]), $y, $(if ($under -eq $video) { 'the video window (a top-level window of its own)' } elseif ($under -eq $main) { 'the main window' } else { "another window ($under)" }))
        [U]::Click($vc.X + $s[0], $y, 1); Start-Sleep -Milliseconds 400; $tick = [U]::StepTick($tick, $s[1], $num, $den); $e = [U]::FilmFrame($starts, $tick / 1920.0)
        [void](Look $film $video ("{0} (to tick {1}, {2:0.0000} s)" -f $s[2], $tick, ($tick / 1920.0)) $e)
      }
    }
    if ($film.name -eq 'even') { NumpadChecks $main $video }
  } finally {
    $q = Get-Process -Id $p.Id -ErrorAction SilentlyContinue
    if ($q -and $q.Path -eq $Exe) { Stop-Process -Id $p.Id -Force; $q.WaitForExit() }
    # (proof build: the keys the main window got, their chords, actions and the focus; LYNX's test-mode log)
    $keyLog = Join-Path $prof 'LYNX\test-mode.log'
    if (Test-Path $keyLog) { Get-Content $keyLog | Where-Object { $_ -match 'skipped: key ' } | ForEach-Object { Say ("keylog {0}: {1}" -f $film.name, ($_ -replace '^.*skipped: ', '')) } }
  }
}
Say ("== {0} FAIL line(s){1}" -f $fails, $(if ($cannot) { ", $cannot film(s) could not be checked" } else { '' }))
if ($cannot) { exit 2 }
exit $(if ($fails) { 1 } else { 0 })
