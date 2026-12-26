# Round 191o: a RELEASED LYNX updates itself to a candidate setup, as a user does it, on a GitHub runner: the released setup installed to
# its usual folder, the real program started against a release list on 127.0.0.1, its real "Update" button pressed, and the
# installed files, the version Windows shows and the real screen looked at afterwards.
#   updater-candidate-check.ps1 -FromTag v0.1.35-beta -Setup <LYNX-...-setup-x64.exe> -Tag v0.1.36-beta -Out <folder>
#       [-Sums <SHA256SUMS.txt> -Sig <SHA256SUMS.txt.minisig>]   the candidate release's own, signed files (the draft's)
#       [-Expect updated|refused|notoffered]
# Without -Sums an unsigned list is made: 0.1.34 updates from it, 0.1.35 and later must refuse it (Expect refused); then their own
# helper is run on the setup directly, so that the install itself is tested all the same.
param([string]$FromTag, [string]$Setup, [string]$Tag, [string]$Out, [string]$Sums = '', [string]$Sig = '', [string]$Expect = 'updated', [string]$Url = '')
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'only on a GitHub runner (it installs LYNX for the user and presses its buttons)' }
Add-Type -AssemblyName System.Drawing, System.Windows.Forms, UIAutomationClient, UIAutomationTypes
Add-Type 'using System; using System.Runtime.InteropServices; public static class In { [DllImport("user32.dll")] public static extern bool SetCursorPos (int x, int y); [DllImport("user32.dll")] public static extern void mouse_event (uint f, int x, int y, int d, IntPtr e); }'
New-Item -ItemType Directory -Force $Out | Out-Null; $Out = (Resolve-Path $Out).ProviderPath; $Setup = (Resolve-Path $Setup).ProviderPath
$script:bad = 0
function Say ($s) { Write-Host $s; Add-Content "$Out\steps.txt" $s }
function Check ($ok, $what) { if ($ok) { Say "ok    $what" } else { Say "WRONG $what"; $script:bad++ } }
function Hash ($f) { (Get-FileHash -Algorithm SHA256 $f).Hash.ToLower() }
function Shot ($name) { $b = [Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = New-Object Drawing.Bitmap $b.Width, $b.Height; $g = [Drawing.Graphics]::FromImage($i); $g.CopyFromScreen(0, 0, 0, 0, $i.Size); $i.Save("$Out\$name.png"); $g.Dispose(); $i.Dispose() }
function Stop-Lynx { Get-Process LYNX, LYNX-updater -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue; Start-Sleep 2 }
function Shown { (Get-ItemProperty HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\LYNX -ErrorAction SilentlyContinue).DisplayVersion }
# a button of the program, by its text (JUCE tells Windows' accessibility its buttons)
function Button ($id, $text, $seconds) {
  $A = [Windows.Automation.AutomationElement]
  $byPid = New-Object Windows.Automation.PropertyCondition $A::ProcessIdProperty, $id
  $want = New-Object Windows.Automation.AndCondition (New-Object Windows.Automation.PropertyCondition $A::NameProperty, $text), (New-Object Windows.Automation.PropertyCondition $A::ControlTypeProperty, ([Windows.Automation.ControlType]::Button))
  for ($k = 0; $k -lt $seconds; $k++) {
    foreach ($w in $A::RootElement.FindAll([Windows.Automation.TreeScope]::Children, $byPid)) { $b = $w.FindFirst([Windows.Automation.TreeScope]::Descendants, $want); if ($b -and -not $b.Current.BoundingRectangle.IsEmpty) { return $b } }
    Start-Sleep 1
  }
}

# 1. the released program, installed as a user installs it
$base = "$env:RUNNER_TEMP\from-$FromTag"; New-Item -ItemType Directory -Force $base | Out-Null
gh release download $FromTag -R $env:GITHUB_REPOSITORY -p 'LYNX-*-setup-x64.exe*' -p 'SHA256SUMS.txt' -D $base --clobber
$old = Get-ChildItem "$base\LYNX-*-setup-x64.exe*" | Select-Object -First 1
if ($old.Name -like '*.paused') { $old = Rename-Item $old.FullName ($old.Name -replace '\.paused$', '') -PassThru }
$line = (Select-String -Path "$base\SHA256SUMS.txt" -Pattern ([regex]::Escape($old.Name) + '$')).Line
Check ($line -and (Hash $old.FullName) -eq $line.Split(' ')[0].ToLower()) "$($old.Name) is the released file"
Start-Process $old.FullName -ArgumentList '/S' -Wait
$exe = "$env:LOCALAPPDATA\Programs\LYNX\LYNX.exe"; $oldHash = Hash $exe
Say "installed $FromTag, Windows shows $(Shown)"

# 2. what the candidate's setup holds
& "$env:ProgramFiles\7-Zip\7z.exe" e -y "-o$env:RUNNER_TEMP\cand" $Setup LYNX.exe | Out-Null
$newHash = Hash "$env:RUNNER_TEMP\cand\LYNX.exe"; $newName = Split-Path $Setup -Leaf; $newVersion = ($Tag -replace '^v', '') -replace '-.*$', ''

# 3. the release list
$fx = "$env:RUNNER_TEMP\fixture-$FromTag"; New-Item -ItemType Directory -Force "$fx\$Tag" | Out-Null; Copy-Item $Setup "$fx\$Tag\"
if ($Sums) { Copy-Item $Sums "$fx\$Tag\SHA256SUMS.txt"; Copy-Item $Sig "$fx\$Tag\SHA256SUMS.txt.minisig" }
else { [IO.File]::WriteAllText("$fx\$Tag\SHA256SUMS.txt", "$(Hash $Setup)  $newName`n") }
$port = 8765
$assets = @(Get-ChildItem "$fx\$Tag" -File | ForEach-Object { @{ name = $_.Name; browser_download_url = "http://127.0.0.1:$port/$Tag/$($_.Name)"; size = $_.Length } })
$list = @(@{ tag_name = $Tag; name = "LYNX SHARE $Tag"; body = 'candidate'; html_url = 'https://example.invalid/'; draft = $false; prerelease = $true; assets = $assets })
[IO.File]::WriteAllText("$fx\releases.json", (ConvertTo-Json -InputObject $list -Depth 6))
$server = Start-Process python -ArgumentList '-m', 'http.server', "$port", '--bind', '127.0.0.1', '--directory', "`"$fx`"" -PassThru -WindowStyle Hidden

# 4. the real program, its real button
$prof = "$env:RUNNER_TEMP\profile-$FromTag"; New-Item -ItemType Directory -Force "$prof\LYNX" | Out-Null
[IO.File]::WriteAllText("$prof\LYNX\language.txt", 'en'); [IO.File]::WriteAllText("$prof\LYNX\ui-options.txt", "layoutStyle=pattern`nuiScale=100`n"); [IO.File]::WriteAllText("$prof\LYNX\setup-done.txt", 'x')
$env:LYNX_TEST_MODE = '1'; $env:LYNX_PROFILE_DIR = $prof; $env:LYNX_UPDATE_URL = $(if ($Url) { $Url } else { "http://127.0.0.1:$port/releases.json" }); Say "release list: $env:LYNX_UPDATE_URL"
$ulog = "$prof\Temp\LYNX-update\update.log"
$app = Start-Process $exe -PassThru
$b = Button $app.Id 'Update' $(if ($Expect -eq 'notoffered') { 40 } else { 90 })
Shot '1-offer'
if ($Expect -eq 'notoffered') { Check (-not $b) "$FromTag is not offered $Tag"; Stop-Lynx }
else {
  Check ([bool]$b) "$FromTag offers $Tag with an Update button"
  if ($b) {
    $r = $b.Current.BoundingRectangle; Say "      the button is at $([int]$r.X),$([int]$r.Y) $([int]$r.Width)x$([int]$r.Height)"
    [void][In]::SetCursorPos([int]($r.X + $r.Width / 2), [int]($r.Y + $r.Height / 2)); Start-Sleep -Milliseconds 300
    [In]::mouse_event(2, 0, 0, 0, [IntPtr]::Zero); Start-Sleep -Milliseconds 80; [In]::mouse_event(4, 0, 0, 0, [IntPtr]::Zero); Start-Sleep 3; Shot '2-pressed'
    for ($i = 0; $i -lt 240; $i++) { if ((Test-Path $ulog) -and (Select-String -Path $ulog -Pattern 'after start: update result|helper: FAILED|failed:' -Quiet)) { break }; Start-Sleep 1 }
    Start-Sleep 6; Shot '3-after'
  }
}
Stop-Lynx; Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue
if (Test-Path $ulog) { Get-Content $ulog | ForEach-Object { Say "  log: $_" }; Copy-Item $ulog "$Out\update.log" }
if ($Expect -eq 'updated') {
  Check ((Test-Path $ulog) -and (Select-String -Path $ulog -Pattern 'after start: update result ok' -Quiet)) 'the update ended well and LYNX started again'
} else {
  Check ((Hash $exe) -eq $oldHash) "the installed program is still $FromTag's"
  if ($Expect -eq 'refused') { Check ((Test-Path $ulog) -and (Select-String -Path $ulog -Pattern 'not signed' -Quiet)) 'refused because the release is not signed' }
  # the install itself: refused -> the program's own helper; not offered -> the setup run by hand over it
  Remove-Item Env:\LYNX_UPDATE_URL
  if ($Expect -eq 'refused') {
    $u = "$env:RUNNER_TEMP\upd-$FromTag"; New-Item -ItemType Directory -Force $u | Out-Null; Copy-Item $Setup $u; Copy-Item $exe "$u\LYNX-updater.exe"
    "from=$($FromTag -replace '^v|-.*$', '')`r`nrollback=0`r`nversion=$newVersion`r`n" | Set-Content "$u\installing.txt" -NoNewline
    Start-Process "$u\LYNX-updater.exe" -ArgumentList '--apply-update', "`"$u\$newName`"", "`"$(Split-Path $exe)`"", '0' | Out-Null
    for ($i = 0; $i -lt 150 -and -not (Test-Path "$u\result.txt"); $i++) { Start-Sleep 2 }
    Start-Sleep 6; Stop-Lynx
    if (Test-Path "$u\result.txt") { Say "  helper: $((Get-Content "$u\result.txt" -Raw) -replace "`r?`n", ' ')" }
  } else { Start-Process $Setup -ArgumentList '/S' -Wait }
}
Check ((Hash $exe) -eq $newHash) 'the installed program is the candidate'
Check ((Shown) -eq $newVersion) "Windows shows version $(Shown)"

# 5. its window on the real screen
Remove-Item Env:\LYNX_UPDATE_URL, Env:\LYNX_PROFILE_DIR -ErrorAction SilentlyContinue
powershell -NoProfile -ExecutionPolicy Bypass -File "$PSScriptRoot\..\window-scale-check.ps1" -Exe $exe -Out "$Out\window" -Sizes '1000x700,900x640' | Tee-Object "$Out\window.txt" | Out-Null
Check ($LASTEXITCODE -eq 0) "the updated program's window: $(Get-Content "$Out\window.txt" -Tail 1)"
Say "updater_candidate=$(if ($script:bad) { "WRONG ($($script:bad))" } else { 'OK' }) ($FromTag -> $Tag, expected $Expect)"
exit $(if ($script:bad) { 1 } else { 0 })
