# Round 193d: the installed version's update beside 0.1.35.1's, on a real installed 0.1.35.1 (one window, two windows, a process of
# the folder that stays, unsaved work). Run by .github/workflows/updater-windows.yml ("installed").
#   -Head / -Base  LYNX.exe of this commit / of the v0.1.35.1-beta sources, both CI test builds (LYNX_UPDATER_TEST_KEY=1): the
#                  published LYNX.exe refuses this run's key, so only that file is replaced in the installed folder
#   -Setup, -OldSetup  the installers of v0.1.35.1-beta and v0.1.34-beta (SHA-256 checked by the job), -MiniSign minisign.exe
param ([string] $Head, [string] $Base, [string] $Setup, [string] $OldSetup, [string] $MiniSign)
$ErrorActionPreference = 'Stop'
$t = "$env:RUNNER_TEMP\installed"; New-Item -ItemType Directory -Force $t | Out-Null
$steps = "$t\steps.txt"; Set-Content $steps ''
$script:bad = 0
function Note ($s) { Write-Host $s; Add-Content $steps $s }
function Check ($what, $ok, $detail = '') { if ($ok) { Note "  ok   $what" } else { $script:bad++; Note "  FAIL $what $detail" } }
function Hash ($f) { (Get-FileHash -Algorithm SHA256 -LiteralPath $f).Hash.ToLower() }
function Stop-All { Get-Process LYNX, LYNX-updater, LYNX-*setup* -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue; Start-Sleep 2 }
Add-Type -AssemblyName System.Windows.Forms, System.Drawing, Microsoft.VisualBasic
function Picture ($name) {
  $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds; $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
  $g = [System.Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen(0, 0, 0, 0, $bmp.Size); $bmp.Save("$t\$name.png"); $g.Dispose(); $bmp.Dispose() }
function Keys ($id, $keys) { try { [Microsoft.VisualBasic.Interaction]::AppActivate([int] $id) } catch { Note "       (window of $id not to the front: $_)" }; Start-Sleep 1; [System.Windows.Forms.SendKeys]::SendWait($keys) }

Add-Type -Namespace Win -Name Input -MemberDefinition '[DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y); [DllImport("user32.dll")] public static extern void mouse_event(uint flags, int dx, int dy, uint data, System.IntPtr extra); [DllImport("user32.dll")] public static extern System.IntPtr GetForegroundWindow(); [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(System.IntPtr w, out uint pid);'
function Click ($x, $y) { $null = [Win.Input]::SetCursorPos($x, $y); Start-Sleep -Milliseconds 400; [Win.Input]::mouse_event(2, 0, 0, 0, [IntPtr]::Zero); Start-Sleep -Milliseconds 80; [Win.Input]::mouse_event(4, 0, 0, 0, [IntPtr]::Zero); Start-Sleep -Milliseconds 400; $null = [Win.Input]::SetCursorPos(500, 740) }
function Front { $id = [uint32] 0; $null = [Win.Input]::GetWindowThreadProcessId([Win.Input]::GetForegroundWindow(), [ref] $id); return $id }

# --- the installed 0.1.35.1, kept aside so every case starts from it ------------------------------------------------------
$inst = "$t\LYNX SHARE"
Start-Process $Setup -ArgumentList '/S', "/D=$inst" -Wait
if (-not (Test-Path "$inst\Uninstall.exe")) { throw "0.1.35.1's installer did not install" }
$h1351 = Hash "$inst\LYNX.exe"
Copy-Item $inst "$t\as installed" -Recurse
function Installed ($exe) {
  Stop-All
  & robocopy "$t\as installed" $inst /MIR /NFL /NDL /NJH /NJS /R:5 /W:2 | Out-Null
  Copy-Item $exe "$inst\LYNX.exe" -Force
  Set-Content "$inst\My song.lynx" "the user's" }

# --- signed fixture releases (a key of this run) -------------------------------------------------------------------------
$key = "$t\key"; New-Item -ItemType Directory -Force $key | Out-Null
& $MiniSign -G -E -W -p "$key\ci.pub" -s "$key\ci.key" | Out-Null
$fx = "$t\fixture"; $port = 8767
function Fixture ($name, $tag, $file) {
  $d = "$fx\$name"; New-Item -ItemType Directory -Force $d | Out-Null
  $as = "LYNX-$($tag.Substring(1))-setup-x64.exe"; Copy-Item $file "$d\$as"
  $sums = "$d\SHA256SUMS.txt"; [IO.File]::WriteAllText($sums, "$(Hash "$d\$as")  $as`n")
  & $MiniSign -S -s "$key\ci.key" -m $sums -x "$sums.minisig" -t "timestamp:$([DateTimeOffset]::UtcNow.ToUnixTimeSeconds())`tfile:SHA256SUMS.txt`ttag:$tag" | Out-Null
  if ($LASTEXITCODE -ne 0) { throw "minisign -S failed" }
  $u = "http://127.0.0.1:$port/$name"
  $assets = @($as, 'SHA256SUMS.txt', 'SHA256SUMS.txt.minisig') | ForEach-Object { @{ name = $_; browser_download_url = "$u/$_"; size = (Get-Item "$d\$_").Length } }
  $list = @(@{ tag_name = $tag; name = "LYNX SHARE $tag"; body = 'fixture'; html_url = 'https://example.invalid/'; draft = $false; prerelease = $false; assets = $assets })
  [IO.File]::WriteAllText("$d\releases.json", (ConvertTo-Json -InputObject $list -Depth 6)) }
Fixture back v0.1.34 $OldSetup
Fixture slow v0.1.34 $OldSetup
Fixture next v9.9.9 $Setup
$pub = (Get-Content "$key\ci.pub")[1].Trim()
Remove-Item "$key\ci.key"
$server = Start-Process python -ArgumentList "`"$PSScriptRoot\ci-slow-server.py`"", "$port", "`"$fx`"" -PassThru -WindowStyle Hidden
Start-Sleep 3

$script:n = 0
function Start-Lynx ($fixture, $profile, $windows = '', $go = 'back', $arguments = @()) {
  $env:LYNX_TEST_MODE = '1'; $env:LYNX_OFFLINE = ''; $env:LYNX_PROFILE_DIR = $profile; $env:LYNX_WINDOWS = $windows
  $env:LYNX_UPDATE_URL = $(if ($fixture) { "http://127.0.0.1:$port/$fixture/releases.json" } else { '' })
  $env:LYNX_UPDATE_GO_BACK = $(if ($fixture -and $go -eq 'back') { '1' } else { '' }); $env:LYNX_UPDATE_NOW = $(if ($fixture -and $go -eq 'now') { '1' } else { '' })
  $env:LYNX_UPDATER_TEST_PUBKEY = $pub; $env:LYNX_UPDATE_VERSION = ''
  $p = Start-Process "$inst\LYNX.exe" -ArgumentList ($arguments + @('--new-window')) -PassThru -NoNewWindow; $null = $p.Handle; return $p }
function Log ($profile) { return @(Get-Content "$profile\Temp\LYNX-update\update.log" -ErrorAction SilentlyContinue) }
function Wait-Log ($profile, $pattern, $seconds = 240) {
  for ($i = 0; $i -lt $seconds; $i++) { if ((Log $profile) -match $pattern) { return $true }; Start-Sleep 1 }; return $false }
function Show ($profile) { Log $profile | ForEach-Object { Note "       log: $($_ -replace '^\S+\s+', '')" } }
function Installer { return @(Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -like 'LYNX-*setup*' }) }
$h034 = ''

try {
  foreach ($side in 'base', 'head') {
    $exe = $(if ($side -eq 'head') { $Head } else { $Base }); $h = Hash $exe
    $label = $(if ($side -eq 'head') { 'this commit' } else { "0.1.35.1's way" })

    Note "1. one window ($label)"
    Installed $exe; $prof = "$t\profile-$side-1"
    $p = Start-Lynx 'back' $prof
    $null = Wait-Log $prof 'after start: update result|failed:'; Start-Sleep 6; Show $prof
    if (-not $h034) { $h034 = Hash "$inst\LYNX.exe"; Check "it is not 0.1.35.1 any more" ($h034 -ne $h1351 -and $h034 -ne $h) }
    Check 'installed and started again' ([bool] ((Log $prof) -match 'after start: update result ok') -and (Hash "$inst\LYNX.exe") -eq $h034 -and @(Get-CimInstance Win32_Process -Filter "Name='LYNX.exe'" | Where-Object { $_.CommandLine -notmatch '--browser-indexer' }).Count -eq 1)
    Check "the user's file is still there" ((Get-Content "$inst\My song.lynx") -eq "the user's")

    foreach ($case in 'two windows', 'a process of the folder that stays') {
      Note "2. $case ($label)"
      Installed $exe; $prof = "$t\profile-$side-$($case.Split(' ')[0])"; $two = $case -eq 'two windows'
      $other = Start-Lynx '' $(if ($two) { $prof } else { "$prof-other" }) $(if ($two) { '1' } else { '' }); Start-Sleep 12
      $p = Start-Lynx 'back' $prof $(if ($two) { '1' } else { '' })
      if ($side -eq 'head' -and $two) {
        Check 'it asks to close the other window' (Wait-Log $prof 'the restart waits: another window')
        Start-Sleep 5; Picture "$side-two-windows"; Show $prof
        Check 'both windows are still open and nothing is installed' (-not $p.HasExited -and -not $other.HasExited -and (Hash "$inst\LYNX.exe") -eq $h -and (Installer).Count -eq 0)
        continue }
      $null = Wait-Log $prof 'helper: waiting|failed:'
      for ($i = 0; $i -lt 60 -and (Installer).Count -eq 0; $i++) { Start-Sleep 1 }
      Start-Sleep 8; Picture "$side-$($case.Split(' ')[0])"; Show $prof
      Check 'the installer is waiting for it, and nothing is installed' ((Installer).Count -ge 1 -and (Hash "$inst\LYNX.exe") -eq $h)
      Check 'the other LYNX SHARE was left alone' (-not $other.HasExited)
      $other | Stop-Process -Force; Start-Sleep 3
      Keys (Installer)[0].Id '{ENTER}'   # (Retry)
      $null = Wait-Log $prof 'after start: update result' 120; Start-Sleep 5
      Check 'after Retry it is installed' ([bool] ((Log $prof) -match 'after start: update result ok') -and (Hash "$inst\LYNX.exe") -eq $h034)
    }

    Note "3. unsaved work ($label)"
    Installed $exe; $prof = "$t\profile-$side-unsaved"
    Remove-Item "$fx\go" -ErrorAction SilentlyContinue
    $song = "$t\song-$side.lynx"; Copy-Item "$t\as installed\Demo.lynx" $song -Force; $before = Hash $song
    $p = Start-Lynx 'slow' $prof '' 'back' @("`"$song`"")
    Check 'the download runs' (Wait-Log $prof 'downloading .*setup' 60)
    Start-Sleep 4; Click 806 234   # (Kick's second step, on the runner's 1024 x 768 screen: the project has unsaved work)
    Start-Sleep 2; Picture "$side-unsaved-work"; New-Item "$fx\go" -Force | Out-Null
    $null = Wait-Log $prof 'signature ok|test key checked' 60; Start-Sleep 12; Picture "$side-unsaved-question"
    Check 'it asks first: still open, nothing started, the song as it was' (-not $p.HasExited -and -not ((Log $prof) -match 'starting ') -and (Hash $song) -eq $before)
    Keys $p.Id '{ENTER}'   # (Save)
    $null = Wait-Log $prof 'after start: update result' 180; Start-Sleep 6; Show $prof; Picture "$side-unsaved-after"
    Check 'the work was saved' ((Hash $song) -ne $before)
    Check 'then it was installed and the song opened again' ([bool] ((Log $prof) -match 'after start: update result ok') -and [bool] ((Log $prof) -match "starting .*song-$side.lynx") -and (Hash "$inst\LYNX.exe") -eq $h034)
  }

  Note "4. the installer's question about a LYNX SHARE that stays is in front (5 times each)"
  $front = @{ base = 0; head = 0 }
  foreach ($i in 1..5) { foreach ($side in 'base', 'head') {
    Installed $(if ($side -eq 'head') { $Head } else { $Base }); $prof = "$t\profile-$side-front$i"
    $other = Start-Lynx '' "$prof-other"; Start-Sleep 12
    $p = Start-Lynx 'back' $prof
    $null = Wait-Log $prof 'helper: waiting|failed:'
    for ($n = 0; $n -lt 60 -and (Installer).Count -eq 0; $n++) { Start-Sleep 1 }
    Start-Sleep 8; $who = Front; if ((Installer).Id -contains $who) { $front[$side]++ } else { Picture "$side-front$i"; Note "       $side ${i}: in front is $((Get-Process -Id $who -ErrorAction SilentlyContinue).ProcessName)" }
  } }
  Note "       in front: 0.1.35.1's way $($front.base) of 5, this commit $($front.head) of 5"
  Check 'no less often than with 0.1.35.1' ($front.head -ge $front.base)

  Note "5. an update to a newer version (this commit)"
  Installed $Head; $prof = "$t\profile-next"
  $p = Start-Lynx 'next' $prof '' 'now'
  $null = Wait-Log $prof 'after start: update result|failed:'; Start-Sleep 6; Show $prof
  Check 'installed and started again' ([bool] ((Log $prof) -match 'after start: update result ok') -and (Hash "$inst\LYNX.exe") -eq $h1351)
} finally {
  Stop-All
  Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue
  "### Installed update (Windows)`n``````n$(Get-Content $steps -Raw)``````" | Add-Content $env:GITHUB_STEP_SUMMARY
}
Note "$(if ($script:bad) { "$($script:bad) FAILED" } else { 'all ok' })"
exit $(if ($script:bad) { 1 } else { 0 })
