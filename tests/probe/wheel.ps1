param([string]$Part, [int]$Times = 10)
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
New-Item -ItemType Directory -Force out | Out-Null
$red = 0
for ($i = 1; $i -le $Times; $i++) {
    $prof = "$PWD\prof\$Part-$i"; New-Item -ItemType Directory -Force $prof | Out-Null; $env:LYNX_PROFILE_DIR = $prof
    $report = "$PWD\out\$Part-$i.txt"; $started = Get-Date
    $p = Start-Process bin\LYNX.exe -ArgumentList '--selftest', $report, "$PWD\out\demo-$Part-$i.lynx", '--selftest-group', '0/8', '--selftest-plan', "tests\probe\plan-$Part.txt" -PassThru
    $n = 0
    while (-not $p.HasExited -and ((Get-Date) - $started).TotalSeconds -lt 420) {
        if ($i -le 3) {
            $n++; $b = New-Object System.Drawing.Bitmap 1024, 768; $g = [System.Drawing.Graphics]::FromImage($b)
            try { $g.CopyFromScreen(0, 0, 0, 0, $b.Size); $b.Save(("$PWD\out\$Part-$i-{0:d4}.jpg" -f $n), [System.Drawing.Imaging.ImageFormat]::Jpeg) } catch {}
            $g.Dispose(); $b.Dispose()
        }
        Start-Sleep -Milliseconds 400
    }
    if (-not $p.HasExited) { $p.Kill(); "$Part $i : not finished" }
    $line = (Select-String -Path $report -Pattern '^round191m=' | Select-Object -First 1).Line
    $mine = (Select-String -Path $report -Pattern '^round193b=' | Select-Object -First 1).Line
    $ran = (Select-String -Path $report -Pattern '^selftest_group=' | Select-Object -First 1).Line
    if ($line -notmatch '^round191m=OK') { $red++ }
    "{0} {1}: {2} s | {3} | {4} | {5}" -f $Part, $i, [int]((Get-Date) - $started).TotalSeconds, $line.Substring(0, [Math]::Min(110, $line.Length)), "$mine".Substring(0, [Math]::Min(60, "$mine".Length)), "$ran".Substring(0, [Math]::Min(40, "$ran".Length))
}
"$Part : round191m red in $red of $Times" | Tee-Object -FilePath $env:GITHUB_STEP_SUMMARY -Append
exit 0
