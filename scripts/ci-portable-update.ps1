# Issue #441 (round 193d): the Windows portable build updates in place, on a real folder. Run by
# .github/workflows/updater-windows.yml ("portable"). No key of the project is used: the fixture releases are signed with a
# minisign key made here for this run, which only a CI test build in test mode accepts.
#   -Bin      the folder with this commit's LYNX.exe (LYNX_UPDATER_TEST_KEY=1) and crash.exe (a program that ends with 3)
#   -BaseZip  the portable zip of a release (its SHA-256 checked by the job), -MiniSign minisign.exe
param ([string] $Bin, [string] $BaseZip, [string] $MiniSign)
$ErrorActionPreference = 'Stop'
$t = "$env:RUNNER_TEMP\portable"; New-Item -ItemType Directory -Force $t | Out-Null
$steps = "$t\steps.txt"; Set-Content $steps ''
$script:bad = 0
function Note ($s) { Write-Host $s; Add-Content $steps $s }
function Check ($what, $ok, $detail = '') { if ($ok) { Note "  ok   $what" } else { $script:bad++; Note "  FAIL $what $detail" } }
# one case: a fault in it is red and the next cases still run
function Step ($what, [scriptblock] $case) { Note $what; try { . $case } catch { $script:bad++; Note "  FAIL stopped at line $($_.InvocationInfo.ScriptLineNumber): $_" } }
function Hash ($f) { (Get-FileHash -Algorithm SHA256 -LiteralPath $f).Hash.ToLower() }
function Lynx-Stop { Get-Process LYNX, LYNX-updater -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue; Start-Sleep 2 }
# the LYNX processes of a folder without the Browser's own indexer (LYNX.exe --browser-indexer: every LYNX has one, and it ends with it)
function Open-Lynx ($folder = '') {
  return @(Get-CimInstance Win32_Process -Filter "Name='LYNX.exe'" | Where-Object { $_.CommandLine -notmatch '--browser-indexer' -and (-not $folder -or $_.ExecutablePath -eq "$folder\LYNX.exe") }).Count }
function Tree ($folder) {
  $r = @{}
  Get-ChildItem -LiteralPath $folder -Recurse -File -Force | ForEach-Object {
    $n = $_.FullName.Substring($folder.Length + 1); if (-not $n.StartsWith('.lynx-update')) { $r[$n] = Hash $_.FullName } }
  return $r
}
function Differs ($a, $b) { return @($a.Keys + $b.Keys | Sort-Object -Unique | Where-Object { $a[$_] -ne $b[$_] }) }

# --- the zips and the signed fixture releases ---------------------------------------------------------------------------
$py = (Get-Command python).Source
$make = "$PSScriptRoot\ci-portable-zip.py"
$key = "$t\key"; New-Item -ItemType Directory -Force $key | Out-Null
foreach ($k in 'ci', 'other') { & $MiniSign -G -E -W -p "$key\$k.pub" -s "$key\$k.key" | Out-Null }
$fx = "$t\fixture"; $port = 8766
function Fixture ($name, $tag, $zip, $signKey) {
  $d = "$fx\$name"; New-Item -ItemType Directory -Force $d | Out-Null
  $file = "LYNX-$($tag.Substring(1))-windows-x64.zip"
  Copy-Item $zip "$d\$file"
  $sums = "$d\SHA256SUMS.txt"; [IO.File]::WriteAllText($sums, "$(Hash "$d\$file")  $file`n")
  & $MiniSign -S -s "$key\$signKey.key" -m $sums -x "$sums.minisig" -t "timestamp:$([DateTimeOffset]::UtcNow.ToUnixTimeSeconds())`tfile:SHA256SUMS.txt`ttag:$tag" | Out-Null
  if ($LASTEXITCODE -ne 0) { throw "minisign -S failed" }
  $u = "http://127.0.0.1:$port/$name"
  $assets = @($file, 'SHA256SUMS.txt', 'SHA256SUMS.txt.minisig') | ForEach-Object { @{ name = $_; browser_download_url = "$u/$_"; size = (Get-Item "$d\$_").Length } }
  $list = @(@{ tag_name = $tag; name = "LYNX SHARE $tag"; body = 'fixture'; html_url = 'https://example.invalid/'; draft = $false; prerelease = $false; assets = $assets })
  [IO.File]::WriteAllText("$d\releases.json", (ConvertTo-Json -InputObject $list -Depth 6))
}
& $py $make $BaseZip "$Bin\LYNX.exe" "$t\new.zip"; & $py $make $BaseZip "$Bin\LYNX.exe" "$t\climb.zip" climb; & $py $make $BaseZip - "$t\crash.zip" "crash=$Bin\crash.exe"
if (-not ((Test-Path "$t\new.zip") -and (Test-Path "$t\climb.zip") -and (Test-Path "$t\crash.zip"))) { throw 'the zips were not made' }
Fixture good v9.9.9 "$t\new.zip" ci
Fixture climb v9.9.9 "$t\climb.zip" ci
Fixture crash v9.9.9 "$t\crash.zip" ci
Fixture wrongkey v9.9.9 "$t\new.zip" other
Fixture back v0.1.34 "$t\new.zip" ci
$pub = (Get-Content "$key\ci.pub")[1].Trim()
Remove-Item "$key\ci.key", "$key\other.key"   # (the secret halves go at once)
$server = Start-Process $py -ArgumentList '-m', 'http.server', "$port", '--bind', '127.0.0.1', '--directory', "`"$fx`"" -PassThru -WindowStyle Hidden
Start-Sleep 3

# --- the folders: the release as unpacked by a user, with files of their own ----------------------------------------------
Expand-Archive $BaseZip "$t\release"
$release = (Get-ChildItem "$t\release" -Directory | Select-Object -First 1).FullName
Expand-Archive "$t\new.zip" "$t\new"
$newFolder = (Get-ChildItem "$t\new" -Directory | Select-Object -First 1).FullName
$own = 'Demo.lynx', 'My song.lynx', 'settings\mine.txt', 'Plugins\Mine.vst3', 'licenses\my note.txt', 'notes.txt'
function Folder ($at, [bool] $testBuild) {
  Lynx-Stop   # (the one of the case before still runs from it)
  if (Test-Path $at) { Remove-Item -LiteralPath $at -Recurse -Force }
  Copy-Item $release $at -Recurse
  if ($testBuild) { Copy-Item "$Bin\LYNX.exe" "$at\LYNX.exe" -Force }
  foreach ($f in $own) { New-Item -ItemType Directory -Force (Split-Path "$at\$f") | Out-Null; Set-Content -LiteralPath "$at\$f" "the user's $f" }
}
$expected = Tree $newFolder   # (what the program's files must be afterwards)
$script:n = 0
# starts <folder>\LYNX.exe in test mode with a new profile (or the one given) and waits for a line of the update log
function Run-Lynx ($folder, $fixture, $until, $stop = '', $go = 'now', $profile = '', $keep = $false) {
  if (-not $keep) { Lynx-Stop }
  $script:n++
  if (-not $profile) { $profile = "$t\profile-$($script:n)" }
  $env:LYNX_TEST_MODE = '1'; $env:LYNX_OFFLINE = ''; $env:LYNX_PROFILE_DIR = $profile
  $env:LYNX_UPDATE_URL = $(if ($fixture) { "http://127.0.0.1:$port/$fixture/releases.json" } else { '' })
  $env:LYNX_UPDATE_NOW = $(if ($fixture) { '1' } else { '' }); $env:LYNX_UPDATE_GO_BACK = $(if ($go -eq 'back') { '1' } else { '' })
  $env:LYNX_UPDATER_TEST_PUBKEY = $pub; $env:LYNX_UPDATE_TEST_STOP = $stop; $env:LYNX_UPDATE_VERSION = ''
  $log = "$profile\Temp\LYNX-update\update.log"
  $from = $(if (Test-Path $log) { @(Get-Content $log).Count } else { 0 })
  $p = Start-Process "$folder\LYNX.exe" -PassThru -NoNewWindow   # (no shell in between: it may ask before a network path)
  $lines = @()
  for ($i = 0; $i -lt 240; $i++) {
    Start-Sleep 1
    $lines = @(if (Test-Path $log) { Get-Content $log | Select-Object -Skip $from })
    if ($until -and ($lines -match $until)) { break }
    if (-not $until -and $i -ge 20) { break }
  }
  Start-Sleep 6   # (it stays up: a version that ends by itself is found here)
  $alive = Open-Lynx $folder
  $lines = @(if (Test-Path $log) { Get-Content $log | Select-Object -Skip $from })
  $lines | ForEach-Object { Note "       log: $($_ -replace '^\S+\s+', '')" }
  $told = @(Get-ChildItem $profile -Recurse -Filter test-mode.log -ErrorAction SilentlyContinue | ForEach-Object { Get-Content $_.FullName } | Where-Object { $_ -match 'update: ' })
  $told | ForEach-Object { Note "       told: $($_ -replace '^\S+\s+\|\s+skipped: ', '')" }
  return [pscustomobject]@{ log = $lines; alive = $alive; told = $told; profile = $profile; process = $p }
}
# the copies of the version before go once the new one has stayed up for a while
function Gone ($folder) { for ($i = 0; $i -lt 90 -and (Test-Path "$folder\.lynx-update"); $i++) { Start-Sleep 1 }; return -not (Test-Path "$folder\.lynx-update") }
function Said ($r, $pattern) { return [bool] @($r.log -match $pattern).Count }
$old = "$t\LYNX portable"   # (a space in the path)
$result = 'after start: update result \w+'

try {
  Step "1. the real release, untouched: this run's key is refused and its folder stays as it was" {
  Folder $old $false; $before = Tree $old
  $r = Run-Lynx $old 'back' 'failed:' '' 'back'
  Check 'the signature is refused' ((Said $r 'signature wrong-key') -and (Said $r 'failed:'))
  Check 'the folder is unchanged' ((Differs $before (Tree $old)).Count -eq 0) (Differs $before (Tree $old))
  Check 'nothing was left in Downloads' (@(Get-ChildItem "$($r.profile)\Downloads" -Filter *.zip -ErrorAction SilentlyContinue).Count -eq 0)
  }

  Step "2. the update, in place" {
  Folder $old $true; $before = Tree $old
  $r = Run-Lynx $old 'good' $result
  $after = Tree $old
  Check 'the new version started and took the result' ((Said $r 'after start: update result ok') -and $r.alive -eq 1) "alive $($r.alive)"
  $wrong = @($expected.Keys | Where-Object { $_ -ne 'Demo.lynx' -and $after[$_] -ne $expected[$_] })
  Check "every file of the program is the new version's ($($expected.Count - 1))" ($wrong.Count -eq 0) $wrong
  $lost = @($before.Keys | Where-Object { ($own -contains $_) -and $after[$_] -ne $before[$_] })
  Check "the user's files are the same, byte for byte ($($own.Count))" ($lost.Count -eq 0 -and @($own | Where-Object { -not $after.ContainsKey($_) }).Count -eq 0) $lost
  Check 'the version before is still kept in the first seconds' (Test-Path "$old\.lynx-update\old\LYNX.exe")
  Check 'no other file came or went' (@(Differs $before $after | Where-Object { -not $expected.ContainsKey($_) }).Count -eq 0) (Differs $before $after)
  Check 'nothing of the update is left in the folder' (Gone $old)
  }

  Step "3. Help > Go back, in place" {
  Folder $old $true
  $r = Run-Lynx $old 'back' $result '' 'back'
  Check 'the other version is in' ((Said $r 'after start: update result ok') -and (Hash "$old\LYNX.exe") -eq $expected['LYNX.exe'])
  }

  # --- what goes wrong: the old version's folder byte for byte, it starts, and the user is told ---------------------------
  function Still-Old ($folder, $before, $r, $left = $false) {
    $d = Differs $before (Tree $folder)
    Check 'the folder is the old version, byte for byte' ($d.Count -eq 0) ($d -join ', ')
    Check 'the old version is running' ($r.alive -ge 1) "alive $($r.alive)"
    if (-not $left) { Check 'nothing of the update is left in the folder' (-not (Test-Path "$folder\.lynx-update\plan.txt")) }
  }
  Step "4. a folder that can't be written" {
  Folder $old $true; $before = Tree $old
  & icacls $old /deny "$($env:USERNAME):(OI)(CI)(WD,AD,DC,DE)" /q | Out-Null
  try {
    $denied = $false; try { Set-Content "$old\probe.txt" 'x' } catch { $denied = $true }
    Check 'the folder really refuses a new file' $denied
    $r = Run-Lynx $old 'good' 'updating from|failed:'
    Check 'the bar has the zip in Downloads and the reason' ((Said $r "can't write to") -and @(Get-ChildItem "$($r.profile)\Downloads" -Filter *.zip).Count -eq 1)
    Still-Old $old $before $r
  } finally { & icacls $old /remove:d $env:USERNAME /q | Out-Null }
  }

  Step "5. no room on the disk" {
  $vhd = "$t\small.vhdx"
  "create vdisk file=`"$vhd`" maximum=300 type=expandable`nselect vdisk file=`"$vhd`"`nattach vdisk`ncreate partition primary`nformat fs=ntfs quick label=small`nassign letter=Q" | Set-Content "$t\vhd.txt"
  & diskpart /s "$t\vhd.txt" | Out-Null
  if (-not (Test-Path 'Q:\')) { throw 'the small disk is missing' }
  $small = 'Q:\LYNX portable'
  Folder $small $true; $before = Tree $small
  Note "       free: $([int]((Get-PSDrive Q).Free / 1MB)) MB"
  $r = Run-Lynx $small 'good' 'failed:'
  Check 'the bar says how much room is needed' (Said $r "failed: there isn't enough free space")
  Still-Old $small $before $r
  Lynx-Stop
  Note "6. the disk fills up after the update was prepared"
  "select vdisk file=`"$vhd`"`ndetach vdisk`nexpand vdisk maximum=460`nattach vdisk`nselect partition 1`nextend" | Set-Content "$t\vhd2.txt"
  & diskpart /s "$t\vhd2.txt" | Out-Null
  Folder $small $true; $before = Tree $small
  $r = Run-Lynx $small 'good' 'step: kept' 'kept PRIVACY.md'
  $helper = "$($r.profile)\Temp\LYNX-update\LYNX-updater.exe"
  Lynx-Stop
  & fsutil file createnew Q:\fill.bin ((Get-PSDrive Q).Free - 200KB) | Out-Null
  $env:LYNX_UPDATE_TEST_STOP = ''; $env:LYNX_UPDATE_URL = ''; $env:LYNX_UPDATE_NOW = ''
  Start-Process $helper -ArgumentList '--apply-update', "`"$small\.lynx-update`"", "`"$small`"", '0' | Out-Null
  for ($i = 0; $i -lt 90 -and -not (Select-String -Path "$($r.profile)\Temp\LYNX-update\update.log" -Pattern $result -Quiet); $i++) { Start-Sleep 1 }
  Start-Sleep 5
  $all = Get-Content "$($r.profile)\Temp\LYNX-update\update.log"; $all | Select-Object -Last 6 | ForEach-Object { Note "       log: $($_ -replace '^\S+\s+', '')" }
  $r.log = $all; $r.alive = Open-Lynx $small
  Check 'the swap was refused before any file changed' ((Said $r "FAILED.*can't be kept aside") -and (Said $r 'after start: update result failed'))
  Still-Old $small $before $r
  Lynx-Stop
  "select vdisk file=`"$vhd`"`ndetach vdisk" | Set-Content "$t\vhd3.txt"; & diskpart /s "$t\vhd3.txt" | Out-Null
  }

  foreach ($share in 'Read', 'None') {
    Step "7. a file held open by another program (shared: $share)" {
    Folder $old $true; $before = Tree $old
    $held = [IO.File]::Open("$old\onnxruntime.dll", 'Open', 'Read', $share)
    try { $r = Run-Lynx $old 'good' $result } finally { $held.Dispose() }
    Check 'the user is told which file' ((Said $r 'after start: update result failed \(onnxruntime.dll') -and [bool] @($r.told -match 'could not be installed').Count)
    if ($share -eq 'Read') { Check 'it was in the middle of the swap' (Said $r 'step: replaced PRIVACY.md') }
    Still-Old $old $before $r
    }
  }

  foreach ($stop in 'kept PRIVACY.md', 'marked', 'replaced PRIVACY.md', 'replaced licenses/new-193d.txt', 'replaced onnxruntime.dll') {
    Step "8. the power goes after: $stop" {
    Folder $old $true; $before = Tree $old
    $r = Run-Lynx $old 'good' "step: $stop" $stop
    Check 'the helper is a copy of our own LYNX.exe' ((Hash "$($r.profile)\Temp\LYNX-update\LYNX-updater.exe") -eq $before['LYNX.exe'])
    Check 'the helper was ended there' ((Said $r "step: $stop") -and -not (Said $r 'helper: swapped') -and $r.alive -eq 0)
    if ($stop -like 'replaced*') { Check 'the folder was half old, half new' ((Differs $before (Tree $old)).Count -gt 0) }
    $r = Run-Lynx $old '' $(if ($stop -like 'kept*') { '' } else { $result }) '' 'now' $r.profile
    if ($stop -notlike 'kept*') { Check 'the user is told' ((Said $r 'the previous version was put back') -and [bool] @($r.told -match 'could not be installed').Count) }
    Still-Old $old $before $r
    }
  }
  Step "9. the power goes after the last file" {
  Folder $old $true
  $r = Run-Lynx $old 'good' 'step: replaced LYNX.exe' 'replaced LYNX.exe'
  $r = Run-Lynx $old '' $result '' 'now' $r.profile
  Check 'the next start is the new version and says so' ((Said $r 'after start: update result ok') -and (Hash "$old\LYNX.exe") -eq $expected['LYNX.exe'] -and $r.alive -eq 1)
  Check 'nothing of the update is left in the folder' (Gone $old)
  }

  Step "10. a new version that doesn't start" {
  Folder $old $true; $before = Tree $old
  $r = Run-Lynx $old 'crash' $result
  Check 'the user is told' ((Said $r 'after start: update result failed \(the new version did not start') -and [bool] @($r.told -match 'could not be installed').Count)
  Still-Old $old $before $r
  }

  Step "11. a zip with a name that leads outside the folder (signed with the right key)" {
  Folder $old $true; $before = Tree $old
  $r = Run-Lynx $old 'climb' 'failed:'
  Check 'it is refused' ((Said $r 'climbed-193d.txt is refused') -and (Said $r 'failed:'))
  Check 'no file is outside' (@(Get-ChildItem $env:RUNNER_TEMP -Recurse -Filter climbed-193d.txt -ErrorAction SilentlyContinue).Count -eq 0)
  Still-Old $old $before $r
  }

  Step "12. a release signed with another key" {
  Folder $old $true; $before = Tree $old
  $r = Run-Lynx $old 'wrongkey' 'failed:'
  Check 'it is refused before anything is unpacked' ((Said $r 'failed:') -and -not (Said $r 'unpacking'))
  Still-Old $old $before $r
  }

  function Another ($profile, $windows) {   # another LYNX SHARE from the same folder, left alone
    $env:LYNX_TEST_MODE = '1'; $env:LYNX_PROFILE_DIR = $profile; $env:LYNX_WINDOWS = $windows
    $env:LYNX_UPDATE_URL = ''; $env:LYNX_UPDATE_NOW = ''; $env:LYNX_UPDATE_GO_BACK = ''
    $p = Start-Process "$old\LYNX.exe" -PassThru -NoNewWindow; Start-Sleep 10; return $p }
  Step "13. a second window of the same LYNX SHARE is open" {
  Folder $old $true; $before = Tree $old; Lynx-Stop
  $other = Another "$t\profile-two" '1'
  $r = Run-Lynx $old 'good' 'the restart waits|update result' '' 'now' "$t\profile-two" $true
  $env:LYNX_WINDOWS = ''
  Check 'it asks to close the other window and does not quit' ((Said $r 'the restart waits: another window') -and [bool] @($r.told -match 'Another LYNX SHARE window').Count -and $r.alive -eq 2)
  Check 'the other window was left alone' (-not $other.HasExited)
  Check 'the update still waits, prepared' (Test-Path "$old\.lynx-update\plan.txt")
  Still-Old $old $before $r $true
  }

  Step "14. a process of this folder that the window list doesn't know (as a plug-in's own process) doesn't end" {
  Folder $old $true; $before = Tree $old; Lynx-Stop
  $other = Another "$t\profile-other" ''
  $r = Run-Lynx $old 'good' $result '' 'now' '' $true
  Check 'after 30 s it gives up and names it' ((Said $r 'after start: update result failed \(still running: LYNX.exe') -and [bool] @($r.told -match 'still running').Count)
  Check 'the process was left alone' (-not $other.HasExited)
  Still-Old $old $before $r
  }

  Step "15. the new version ends with an error a few seconds after its start" {
  Folder $old $true; $before = Tree $old
  $r = Run-Lynx $old 'good' $result
  Check 'the new version was up' ((Hash "$old\LYNX.exe") -eq $expected['LYNX.exe'] -and $r.alive -eq 1)
  Get-Process LYNX | Stop-Process -Force   # (it ends with an error code)
  $ulog = "$($r.profile)\Temp\LYNX-update\update.log"
  for ($i = 0; $i -lt 60 -and -not (Select-String -Path $ulog -Pattern 'after start: update result failed' -Quiet); $i++) { Start-Sleep 1 }
  Start-Sleep 5
  $r.log = @(Get-Content $ulog); $r.alive = Open-Lynx
  Check 'the version before was put back and the user is told' ((Said $r 'the previous version was put back') -and (Said $r 'after start: update result failed'))
  Still-Old $old $before $r
  }

  Step "16. a folder left behind by an earlier update, with a file in it that can't go" {
  Folder $old $true
  New-Item -ItemType Directory -Force "$old\.lynx-update\new", "$old\.lynx-update\old" | Out-Null
  Set-Content "$old\.lynx-update\new\LYNX.exe" 'junk'; Set-Content "$old\.lynx-update\plan.txt" 'junk'; Set-Content "$old\.lynx-update\swapping" '1'; Set-Content "$old\.lynx-update\old\held.txt" 'x'
  $held = [IO.File]::Open("$old\.lynx-update\old\held.txt", 'Open', 'Read', 'None')
  try { $r = Run-Lynx $old 'good' $result } finally { $held.Dispose() }
  Check 'the next update goes in' ((Said $r 'after start: update result ok') -and (Hash "$old\LYNX.exe") -eq $expected['LYNX.exe'] -and $r.alive -eq 1)
  }

  Step "17. a network path" {
  $unc = "\\localhost\$($old.Substring(0, 1))`$$($old.Substring(2))"
  Folder $old $true
  if (Test-Path "$unc\LYNX.exe") {
    $r = Run-Lynx $unc 'good' $result
    Check 'the update goes in, or the old version runs and says why' (((Said $r 'update result ok') -and (Hash "$old\LYNX.exe") -eq $expected['LYNX.exe']) -or ((Said $r 'update result failed|failed:') -and $r.alive -ge 1))
    Note "       it went in: $(Said $r 'update result ok')"
  } else { Note '       (no share here: not tested)' }
  }

  Step "18. a USB stick's file system (exFAT)" {
  "create vdisk file=`"$t\stick.vhdx`" maximum=700 type=expandable`nselect vdisk file=`"$t\stick.vhdx`"`nattach vdisk`ncreate partition primary`nformat fs=exfat quick label=stick`nassign letter=R" | Set-Content "$t\stick.txt"
  & diskpart /s "$t\stick.txt" | Out-Null
  if (-not (Test-Path 'R:\')) { throw 'the exFAT disk is missing' }
  $stick = 'R:\LYNX portable'
  Folder $stick $true
  $r = Run-Lynx $stick 'good' $result
  Check 'the update goes in' ((Said $r 'after start: update result ok') -and (Hash "$stick\LYNX.exe") -eq $expected['LYNX.exe'] -and $r.alive -eq 1)
  Check 'the copies go' (Gone $stick)
  }

  Step "19. a folder with letters outside ASCII, as in many user names (LYNX starts itself again by the short path there)" {
  $far = 'C:\LYNX 193d\Área de Trabalho\LYNX portátil 音楽'
  New-Item -ItemType Directory -Force (Split-Path $far) | Out-Null
  Folder $far $true; $before = Tree $far
  $r = Run-Lynx $far 'good' $result
  Check 'the update goes in' ((Said $r 'after start: update result ok') -and (Hash "$far\LYNX.exe") -eq $expected['LYNX.exe'] -and (Open-Lynx) -ge 1)
  $after = Tree $far
  Check "the user's files are the same" (@($own | Where-Object { $after[$_] -ne $before[$_] }).Count -eq 0)
  Check 'the copies go' (Gone $far)
  Folder $far $true; $before = Tree $far
  $r = Run-Lynx $far 'good' 'step: replaced PRIVACY.md' 'replaced PRIVACY.md'
  $r = Run-Lynx $far '' $result '' 'now' $r.profile
  Check 'after a power cut the version before is back and the user is told' ((Said $r 'the previous version was put back') -and (Differs $before (Tree $far)).Count -eq 0 -and (Open-Lynx) -ge 1)
  }
} finally {
  Lynx-Stop
  Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue
  "### Portable update (Windows)`n``````n$(Get-Content $steps -Raw)``````" | Add-Content $env:GITHUB_STEP_SUMMARY
}
Note "$(if ($script:bad) { "$($script:bad) FAILED" } else { 'all ok' })"
exit $(if ($script:bad) { 1 } else { 0 })
