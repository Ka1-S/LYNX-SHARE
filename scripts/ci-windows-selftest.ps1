# ci-windows-selftest.ps1 (rounds 192f, 193r): LYNX.exe --selftest on a Windows runner, watched. Before, a LYNX that ended on the
# way left only "Cannot find path selftest.txt" in the log (run 52089871174). Now the log has every step as it finishes, the exit
# code, the last finished step and the highest memory use, and after a bad end what Windows noted and where LYNX's crash dump is.
#   pwsh -File scripts/ci-windows-selftest.ps1 [-Exe bin\LYNX.exe] [-Out selftest-watch]
# Writes selftest.txt here; <Out>\times.tsv (steps), memory.tsv, verdict.txt, windows-log.txt, own-files.txt and dumps\ for an upload.
param([string] $Exe = 'bin\LYNX.exe', [string] $Out = 'selftest-watch', [int] $Every = 2000)
$ErrorActionPreference = 'Stop'
function Quiet([scriptblock] $what) { try { & $what } catch { $null } } # (a number that can't be read must not end the check)
$report = Join-Path $PWD 'selftest.txt'
$watch = Join-Path $PWD $Out
$times = Join-Path $watch 'times.tsv'; $dumps = Join-Path $watch 'dumps'
Remove-Item $report -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $dumps | Out-Null
Remove-Item $times -ErrorAction SilentlyContinue
try { # a dump of a LYNX that dies, its helper processes too
  $key = 'HKLM:\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\LYNX.exe'
  New-Item -Path $key -Force | Out-Null
  New-ItemProperty $key DumpFolder -Value $dumps -PropertyType ExpandString -Force | Out-Null
  New-ItemProperty $key DumpType -Value 1 -PropertyType DWord -Force | Out-Null
  New-ItemProperty $key DumpCount -Value 60 -PropertyType DWord -Force | Out-Null
} catch { "no crash dumps here: $_" }

$env:LYNX_SELFTEST_TIMES = $times # (src/SelfTestPlan191h.inc: one line per finished block or check)
$began = Get-Date
$p = Start-Process $Exe -ArgumentList '--selftest', $report, (Join-Path $PWD 'selftest-demo.lynx') -PassThru
$null = $p.Handle # (without it the exit code is lost)
$name = [IO.Path]::GetFileNameWithoutExtension($Exe)
$env:LYNX_SELFTEST_TIMES = $null
$script:shown = 0
function ShowSteps {
  $all = @(Get-Content $times -ErrorAction SilentlyContinue)
  if ($all.Count -gt $script:shown) {
    $now = Get-Date -Format 'HH:mm:ss'
    $all[$script:shown..($all.Count - 1)] | ForEach-Object { "$now $_" }
    $script:shown = $all.Count
  }
}
$most = 0; $mostAll = 0; $mostAt = 0; $leastFree = -1; $tick = 0
"seconds`tthis_MB`tall_LYNX_MB`tfree_commit_MB`tlines" | Out-File (Join-Path $watch 'memory.tsv')
while (-not $p.WaitForExit($Every)) {
  $mine = [double] (Quiet { $p.Refresh(); $p.PrivateMemorySize64 / 1MB })
  $all = [double] (Quiet { (Get-Process -Name $name -ErrorAction SilentlyContinue | Measure-Object PrivateMemorySize64 -Sum).Sum / 1MB })
  if ($mine -gt $most) { $most = $mine; $mostAt = $script:shown }
  $mostAll = [math]::Max($mostAll, $all)
  if (++$tick % 5 -eq 0) {
    ShowSteps
    $free = [double] (Quiet { (Get-CimInstance Win32_OperatingSystem).FreeVirtualMemory / 1KB })
    if ($free -gt 0 -and ($leastFree -lt 0 -or $free -lt $leastFree)) { $leastFree = $free }
    "{0:F0}`t{1:F0}`t{2:F0}`t{3:F0}`t{4}" -f ((Get-Date) - $began).TotalSeconds, $mine, $all, $free, $script:shown | Out-File (Join-Path $watch 'memory.tsv') -Append
  }
}
$p.WaitForExit()
$code = $p.ExitCode; $took = ((Get-Date) - $began).TotalSeconds
# (Start-Process -Wait waited for LYNX's helper processes too: the next step must not start beside them)
$left = @(); for ($i = 0; $i -lt 60; $i++) { $left = @(Get-Process -Name $name -ErrorAction SilentlyContinue); if (-not $left.Count) { break }; Start-Sleep 1 }
ShowSteps
$last = Get-Content $times -ErrorAction SilentlyContinue | Select-Object -Skip 1 | Where-Object { $_ } | Select-Object -Last 1
$result = 'NO REPORT'
if (Test-Path $report) {
  "--- report"; Get-Content $report
  $result = "$((Select-String -Path $report -Pattern '^result=' | Select-Object -Last 1).Line)"; if (-not $result) { $result = 'a report without a result' }
}
$good = $code -eq 0 -and $result -eq 'result=OK'
$verdict = @(
  ("self-test: exit code {0} (0x{0:X8}) after {1:F0} s, {2}" -f $code, $took, $result),
  "last finished step (number, Main.cpp line, ms, ms before it, name): $(if ($last) { $last -replace "`t", ' | ' } else { 'none' })",
  ("highest memory: this LYNX {0:F0} MB (at line {1} of the step list), all LYNX processes {2:F0} MB; lowest free commit {3:F0} MB" -f $most, $mostAt, $mostAll, $leastFree))
if ($left.Count) { $verdict += "still running a minute later: $($left.Count) LYNX process(es)" }
$verdict | Tee-Object (Join-Path $watch 'verdict.txt')
if ($env:GITHUB_STEP_SUMMARY) { $verdict | Out-File -Append -Encoding utf8 $env:GITHUB_STEP_SUMMARY }
if ($good) { exit 0 }

if ($result -ne 'result=ERROR') { Start-Sleep 20 } # (Windows writes the dump after the end)
$since = $began.AddSeconds(-5)
"--- dumps"; Get-ChildItem $dumps | ForEach-Object { "$($_.Name) $($_.Length)" }
"--- LYNX's own crash and session files"
$(foreach ($root in @($env:APPDATA, $env:LOCALAPPDATA, $env:TEMP) | Where-Object { $_ }) {
    Get-ChildItem $root -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -gt $since -and $_.Name -match '^(crash|session|hang|swallowed).*\.(txt|log)$' } | ForEach-Object {
      "== $($_.FullName) $($_.LastWriteTime.ToString('HH:mm:ss'))"; Get-Content $_.FullName -TotalCount 120 }
  }) | Tee-Object (Join-Path $watch 'own-files.txt')
"--- Windows' log"
$(try { Get-WinEvent -FilterHashtable @{ LogName = 'Application', 'System'; Level = 1, 2, 3; StartTime = $since } -ErrorAction SilentlyContinue |
      ForEach-Object { "$($_.TimeCreated.ToString('HH:mm:ss')) $($_.ProviderName) $($_.Id) $($_.Message)" } } catch { "not readable: $_" }) | Tee-Object (Join-Path $watch 'windows-log.txt')
Write-Host "::error::$($verdict[0]); $($verdict[1])"
exit 1
