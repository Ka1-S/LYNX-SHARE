# The Windows plugin hosting gate (round 190xq, audit 0.1.35 L-hostingGate; windows-selftest.yml's "hosting" job).
# The Linux App job's hosting steps (tests.yml), run on Windows with LYNX's own test plugins (scripts/ci-test-plugins.sh):
# every case is one LYNX.exe process with a fresh profile (no LYNX_TEST_MODE, as on Linux) and a time limit; it passes when its report says result=OK
# (and, where given, its own pass line). Writes <Out>\<case>.txt per case and <Out>\hosting-summary.md; exits 1 when a
# case failed.
#
#   pwsh scripts/ci-hosting-gate.ps1 -Exe bin\LYNX.exe -Fixtures bin\fixtures -Out hosting [-Only crashguard-clap-process,...]
param(
    [Parameter(Mandatory = $true)] [string] $Exe,
    [Parameter(Mandatory = $true)] [string] $Fixtures,
    [Parameter(Mandatory = $true)] [string] $Out,
    [string[]] $Only = @(),
    [int] $TimeoutSeconds = 600
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path $Exe).Path
$Fixtures = (Resolve-Path $Fixtures).Path
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path

$crashClap = Join-Path $Fixtures 'LYNX Test Crash.clap'
$crashVst3 = Join-Path $Fixtures 'LYNX Test Crash.vst3'
$synthVst3 = Join-Path $Fixtures 'LYNX Test Synth.vst3'

# name, arguments (the report path is {r}), extra environment, extra pass pattern
$cases = @(
    @{ Name = 'crashguard-clap-process'; Args = @('--crashguardtest', $crashClap, '{r}', 'process') }
    @{ Name = 'crashguard-clap-memcpy';  Args = @('--crashguardtest', $crashClap, '{r}', 'memcpy') }
    @{ Name = 'crashguard-vst3-process'; Args = @('--crashguardtest', $crashVst3, '{r}', 'process') }
    @{ Name = 'crashguard-vst3-memcpy';  Args = @('--crashguardtest', $crashVst3, '{r}', 'memcpy') }
    # round 190zo (audit 190zl finding 1, sonible smartReverb2): a C++ exception thrown while the plugin is made ready / made
    @{ Name = 'crashguard-vst3-create';  Args = @('--crashguardtest', $crashVst3, '{r}', 'create') }
    @{ Name = 'crashguard-vst3-init';    Args = @('--crashguardtest', $crashVst3, '{r}', 'init') }
    # issue #155: a VST3 that reads its inactive sidechain bus gets silence, not null pointers
    @{ Name = 'sidechain-vst3'; Args = @('--plugintest', (Join-Path $Fixtures 'LYNX Test Sidechain.vst3'), '{r}'); Also = '^plugin_crashes=0' }
    # issue #138: a synth that drops notes while it boots still plays a short note at tick 0 of an export
    @{ Name = 'short-export-booting-vst3'; Args = @('--shortexporttest', '{r}', '1', '--quick', '--plugin', $synthVst3); Env = @{ LYNX_TEST_SYNTH_BOOT_MS = '1500' } }
    # round 190jb: an export with the live instances equals playback
    @{ Name = 'export-live-vst3'; Args = @('--exportlivetest', '{r}', '--plugin', $synthVst3); Env = @{ LYNX_TEST_SYNTH_SEED = '1' } }
    # round 190jg: what LYNX makes of a CLAP plugin's extensions (every answer checked with LYNX's own test plugin)
    @{ Name = 'clap-extensions'; Args = @('--clapext', (Join-Path $Fixtures 'LYNX Test Ext.clap'), '{r}') }
    # sample-accurate automation reaches a plugin parameter at the right sample (CLAP: LYNX Test Ext; VST3: LYNX Test Param)
    @{ Name = 'automation-timing-clap'; Args = @('--automationtimingtest', (Join-Path $Fixtures 'LYNX Test Ext.clap'), '{r}') }
    # (round 190xu: the Windows "plugin not found" was the test's lookup, which missed a bundle described by its inner
    # module; fixed in engine/HostingTests.cpp firstType, so the case counts again)
    @{ Name = 'automation-timing-vst3'; Args = @('--automationtimingtest', (Join-Path $Fixtures 'LYNX Test Param.vst3'), '{r}') }
    # LYNX's own VST2 host, 64-bit and 32-bit (LYNX-bridge32.exe next to LYNX.exe)
    @{ Name = 'vst2-64'; Args = @('--vst2test', (Join-Path $Fixtures 'LYNX Test Synth.dll'), '{r}') }
    @{ Name = 'vst2-32-bridge'; Args = @('--vst2test', (Join-Path $Fixtures 'LYNX Test Synth 32.dll'), '{r}') }
    # round 191p: a plugin that is slow (its settings saved or loaded in 12 s, one block of 0.3 to 13 s, a load past 30 s) in
    # its own process and in a shared one: it is not given up on, no old settings are saved in silence, a hang and a crash are
    # still noticed; and the notes a tempo change must not cut (C runs with shorter limits, then once with the app's own).
    # Round 192a, H: a process LYNX is done with ends, whatever its plugin does; I: up to 20 plugins in one process; J: a plugin
    # set up again (an export's start and end, another sample rate) on its process's message thread; K: the values shown after a load; L: Cancel while a new plugin waits for its turn in its group's process;
    # M: a process of another version; N: a hosted plugin when another project opens over it, and with Revert
    @{ Name = 'slow-plugin'; Args = @('--slowhost191ptest', '{r}', (Join-Path $Fixtures 'LYNX Test Slow.clap'), 'A,C,D,G') }
    @{ Name = 'plugin-process'; Args = @('--slowhost191ptest', '{r}', (Join-Path $Fixtures 'LYNX Test Slow.clap'), 'H,I,J,K,L,M,N'); Env = @{ LYNX_TEST_SYNTH_VST3 = $synthVst3 } }
    @{ Name = 'held-notes'; Args = @('--slowhost191ptest', '{r}', (Join-Path $Fixtures 'LYNX Test Slow.clap'), 'B512') }
    # round 192a: no plugin may be lost on a busy PC (another program, LYNX's own threads, a project that needs too much), nor when
    # LYNX is stopped for 15 s; one log per process. Then a report: the blocks dropped with the old wait and with the deadline
    @{ Name = 'busy-pc'; Args = @('--busyhost192atest', '{r}', (Join-Path $Fixtures 'LYNX Test Slow.clap')); Env = @{ LYNX_SANDBOX_LOG = (Join-Path $Out 'busy-pc.log') } }
    @{ Name = 'live-waits'; Args = @('--busyhost192atest', '{r}', (Join-Path $Fixtures 'LYNX Test Slow.clap'), 'deadline') }
    # round 192a2 (issue #556): a plugin loads in its process while LYNX goes on: the window's thread is not held, saving, undo,
    # another project and closing LYNX meanwhile, the other channels sample for sample
    @{ Name = 'load-aside'; Args = @('--loadaside192atest', '{r}', (Join-Path $Fixtures 'LYNX Test Slow.clap')); Env = @{ LYNX_SANDBOX_LOG = (Join-Path $Out 'load-aside.log') } }
    # the connection to a plugin's process: LYNX or the process stopped for a while, a connection that breaks
    @{ Name = 'connection'; Args = @('--slowhost191ptest', '{r}', (Join-Path $Fixtures 'LYNX Test Slow.clap'), 'Q') }
    # round 191d (NOTES-SWEEP C12, QUALITY-SCORECARD gap: issue #450's class): a VST2 with 8 programs, each program set
    # between blocks while a note plays, then programs changed on the message thread while an audio thread plays. The report
    # is --hostlifecycle's JSON: every listed case must say "pass" (a skip = the fixture lost its programs = a failure)
    @{ Name = 'vst2-programs'; Args = @('--hostlifecycle', (Join-Path $Fixtures 'LYNX Test Synth1like.dll'), '{r}', '--cases', 'scan,load,programs,programs_race'); Json = @('scan', 'load', 'programs', 'programs_race') }
)

$rows = @('| Case | Result | Exit | Seconds | Detail |', '|---|---|---:|---:|---|')
$failed = 0
foreach ($c in $cases) {
    if ($Only.Count -gt 0 -and $Only -notcontains $c.Name) { continue }
    $report = Join-Path $Out "$($c.Name).txt"
    $prof = Join-Path $Out "profile-$($c.Name)"
    New-Item -ItemType Directory -Force $prof | Out-Null
    Remove-Item -Force -ErrorAction SilentlyContinue $report
    $argList = @($c.Args | ForEach-Object { if ($_ -eq '{r}') { $report } else { $_ } } | ForEach-Object { if ($_ -match '\s') { "`"$_`"" } else { $_ } })
    $saved = @{}
    # (no LYNX_TEST_MODE, as the Linux App job's hosting steps run)
    $envs = @{ LYNX_PROFILE_DIR = $prof }
    if ($c.Env) { foreach ($k in $c.Env.Keys) { $envs[$k] = $c.Env[$k] } }
    foreach ($k in $envs.Keys) { $saved[$k] = [Environment]::GetEnvironmentVariable($k); [Environment]::SetEnvironmentVariable($k, $envs[$k]) }
    $t0 = Get-Date
    $proc = Start-Process $Exe -ArgumentList $argList -PassThru
    $timedOut = -not $proc.WaitForExit($TimeoutSeconds * 1000)
    if ($timedOut) { try { $proc.Kill() } catch {} }
    $seconds = [math]::Round(((Get-Date) - $t0).TotalSeconds, 1)
    foreach ($k in $saved.Keys) { [Environment]::SetEnvironmentVariable($k, $saved[$k]) }
    $text = if (Test-Path $report) { Get-Content $report -Raw } else { '' }
    $ok = (-not $timedOut) -and ($text -match '(?m)^result=OK') -and ((-not $c.Also) -or ($text -match "(?m)$($c.Also)"))
    $jsonDetail = ''
    if ($c.Json) {
        # (round 191d) a JSON report (--hostlifecycle): no failed case, and every named case ran and passed
        $ok = $false
        if (-not $timedOut -and $text) {
            try {
                $j = $text | ConvertFrom-Json
                $states = @($c.Json | ForEach-Object { $s = $j.cases.$_.status; if ($s) { "$_=$s" } else { "$_=missing" } })
                $ok = ($j.fail -eq 0) -and (@($states | Where-Object { $_ -notmatch '=pass$' }).Count -eq 0)
                $jsonDetail = ($states -join ', ') + " (pass $($j.pass), fail $($j.fail))"
            } catch { $jsonDetail = 'report is not JSON' }
        }
    }
    $detail = if ($timedOut) { "no end after $TimeoutSeconds s" } elseif (-not $text) { 'no report' } elseif ($c.Json) { $jsonDetail } else {
        (($text -split "`n") | Where-Object { $_ -match 'FAIL|^result=' } | Select-Object -First 3) -join ' / ' }
    $exit = if ($timedOut) { '-' } else { $proc.ExitCode }
    Write-Host "--- $($c.Name): $(if ($ok) { 'OK' } else { 'FAILED' }) (exit $exit, $seconds s)"
    if ($text) { Write-Host $text }
    $result = if ($ok) { 'OK' } elseif ($c.Known) { "known: $($c.Known)" } else { '**FAILED**' }
    if (-not $ok -and -not $c.Known) { $failed++ }
    $rows += "| $($c.Name) | $result | $exit | $seconds | $($detail -replace '\|', '/') |"
}
$md = "### Windows plugin hosting gate`n`n" + ($rows -join "`n") + "`n"
$md | Out-File -Encoding utf8 (Join-Path $Out 'hosting-summary.md')
if ($env:GITHUB_STEP_SUMMARY) { $md | Out-File -Encoding utf8 -Append $env:GITHUB_STEP_SUMMARY }
Write-Host $md
if ($failed -gt 0) { Write-Error "$failed hosting case(s) failed"; exit 1 }
