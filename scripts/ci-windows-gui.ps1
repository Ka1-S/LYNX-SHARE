# Windows GUI checks of a release (round 192d; windows-selftest.yml's "gui" job, which the Release checks ask for). No input
# is injected; the runner's own desktop is used.
#
#   pwsh scripts/ci-windows-gui.ps1 -Part windows -Exe bin\LYNX.exe -Base prev\LYNX.exe -Scale 100 -Out gui
#     every window (LYNX --windowgate190xq: each built-in effect and instrument window and each menu's "..." window, opened
#     twice, with its picture) of this build and of the previous release, two runs each in turn, at LYNX_UI_SCALE <Scale>,
#     compared by scripts/window_gate.py: a window that is missing or opens nothing fails; sizes and pictures that changed
#     are listed for a look by eye. Windows counts no instructions, so speed is not judged.
#   pwsh scripts/ci-windows-gui.ps1 -Part start -Exe bin\LYNX.exe -Out gui
#     LYNX started as a user starts it, with a fresh profile: its window comes up and answers for 20 s, a picture of the
#     screen is kept, it closes when asked to and leaves no crash or hang report.
# Last line: "windows gui <part>: passed".
param(
    [Parameter(Mandatory = $true)] [ValidateSet('windows', 'start')] [string] $Part,
    [Parameter(Mandatory = $true)] [string] $Exe,
    [string] $Base = '',
    [ValidateSet('100', '150')] [string] $Scale = '100',
    [Parameter(Mandatory = $true)] [string] $Out,
    [int] $TimeoutSeconds = 1800
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path $Exe).Path
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$env:LYNX_TEST_MODE = '1'
$env:LYNX_OFFLINE = '1'

function Fail([string] $why) { Write-Host "windows gui ${Part}: FAILED ($why)"; exit 1 }

if ($Part -eq 'windows') {
    $Base = (Resolve-Path $Base).Path
    $env:LYNX_UI_SCALE = $Scale
    # (the same profile path for every run: some windows show a path; each run's profile is moved away after it)
    $prof = Join-Path $Out 'profile'
    foreach ($k in 1, 2) {
        foreach ($side in 'head', 'base') {
            $app = if ($side -eq 'head') { $Exe } else { $Base }
            $report = Join-Path $Out "$side-$Scale-$k.tsv"
            New-Item -ItemType Directory $prof | Out-Null
            $env:LYNX_PROFILE_DIR = $prof
            $argList = @('--windowgate190xq', "`"$report`"")
            if ($k -eq 1) { $argList += "`"$(Join-Path $Out "shots-$side-$Scale")`"" }
            $t0 = Get-Date
            $p = Start-Process $app -ArgumentList $argList -PassThru
            $null = $p.Handle # (without the handle ExitCode stays empty once the process has ended)
            if (-not $p.WaitForExit($TimeoutSeconds * 1000)) { $p.Kill(); Fail "$side run $k did not end after $TimeoutSeconds s" }
            $rows = if (Test-Path $report) { @(Get-Content $report | Where-Object { $_ -notmatch '^#' }).Count - 1 } else { 0 }
            Write-Host "$side $Scale % run ${k}: exit $($p.ExitCode), $rows windows, $([math]::Round(((Get-Date) - $t0).TotalSeconds)) s"
            if ($p.ExitCode -ne 0 -or $rows -lt 1) { Fail "$side run $k wrote no whole report" }
            foreach ($try in 1..10) { # (a helper process that is still ending can hold a file)
                try { Move-Item $prof (Join-Path $Out "profile-$side-$k"); break } catch { if ($try -eq 10) { throw }; Start-Sleep 2 }
            }
        }
    }
    $of = { param($side) 1, 2 | ForEach-Object { Join-Path $Out "$side-$Scale-$_.tsv" } }
    & python (Join-Path $PSScriptRoot 'window_gate.py') (Join-Path $Out "window-gate-$Scale.md") --head (& $of 'head') --base (& $of 'base') --label "$Scale %" --no-instructions
    if ($LASTEXITCODE -ne 0) { Fail 'see the FAIL rows' }
    Write-Host "windows gui ${Part}: passed"
    exit 0
}

$prof = Join-Path $Out 'profile-start'
New-Item -ItemType Directory $prof | Out-Null
$env:LYNX_PROFILE_DIR = $prof
$p = Start-Process $Exe -PassThru
$null = $p.Handle
$handle = [IntPtr]::Zero
foreach ($i in 1..120) {
    Start-Sleep 1
    $p.Refresh()
    if ($p.HasExited) { Fail "LYNX ended by itself after $i s (exit $($p.ExitCode))" }
    if ($p.MainWindowHandle -ne [IntPtr]::Zero) { $handle = $p.MainWindowHandle; Write-Host "window after $i s: $($p.MainWindowTitle)"; break }
}
$silent = 0
if ($handle -ne [IntPtr]::Zero) {
    foreach ($i in 1..20) { Start-Sleep 1; $p.Refresh(); if ($p.HasExited) { Fail "LYNX ended by itself (exit $($p.ExitCode))" }; if (-not $p.Responding) { $silent++ } }
}
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
$bmp.Save((Join-Path $Out 'start.png'))
$g.Dispose()
$colours = @{}
for ($y = 0; $y -lt $b.Height; $y += 16) { for ($x = 0; $x -lt $b.Width; $x += 16) { $colours[$bmp.GetPixel($x, $y).ToArgb()] = 1 } }
$bmp.Dispose()
Write-Host "screen $($b.Width) x $($b.Height), $($colours.Count) colours in the picture, $silent of 20 checks without an answer"
$asked = $p.CloseMainWindow()
$ended = $p.WaitForExit(60000)
if (-not $ended) { $p.Kill() }
$reports = @(Get-ChildItem -Recurse -File $prof | Where-Object { $_.Name -match '^(crash|hang) .*\.txt$' })
$reports | ForEach-Object { Write-Host $_.FullName; Get-Content $_.FullName -TotalCount 60 }
if ($handle -eq [IntPtr]::Zero) { Fail 'no window after 120 s' }
if ($silent -gt 0) { Fail 'the window did not answer' }
if ($colours.Count -lt 20) { Fail 'the picture is empty' }
if (-not $asked -or -not $ended) { Fail 'it did not close within 60 s' }
if ($p.ExitCode -ne 0) { Fail "exit $($p.ExitCode) when closed" }
if ($reports.Count -gt 0) { Fail 'a crash or hang report was written' }
Write-Host "windows gui ${Part}: passed"
exit 0
