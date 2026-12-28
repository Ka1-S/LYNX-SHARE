# Round 192e (issue #493), throw-away: virtual sound cards on a GitHub Windows runner for devchange.py.
#   install-audio.ps1 -Work <folder> -Devices <devices.json>
# 1. VB-CABLE (the device LYNX plays on): the official setup (VBCABLE_Setup_x64.exe -i -h); when its device is not OK,
#    devcon with the win10 driver, then the win7 driver with VB-Audio's certificate trusted (LABSN/sound-ci-helpers' way).
# 2. A second device to switch off and on while LYNX plays: Scream 4.0 (devcon), its publisher prompt answered by
#    clicker.ps1; else the first card's "CABLE In 16ch" endpoint. (A second VB-CABLE instance ends in Error.)
# devices.json names the instance ids devchange.py disables and enables (pnputil).
param([string]$Work, [string]$Devices)
$ErrorActionPreference = 'Continue'
New-Item -ItemType Directory -Force $Work | Out-Null
New-Item -ItemType Directory -Force (Split-Path $Devices) | Out-Null
Set-Location $Work
$shots = Join-Path (Split-Path $Devices) 'install-shots'
New-Item -ItemType Directory -Force $shots | Out-Null

function Shot($name) {
    try {
        Add-Type -AssemblyName System.Windows.Forms, System.Drawing
        $b = [System.Windows.Forms.SystemInformation]::VirtualScreen
        $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $g.CopyFromScreen($b.Left, $b.Top, 0, 0, $bmp.Size)
        $bmp.Save((Join-Path $shots "$name.png"))
        $g.Dispose(); $bmp.Dispose()
    } catch { Write-Host "no shot ${name}: $_" }
}
function Show-Audio($what) {
    Write-Host "---- $what"
    Get-PnpDevice -Class MEDIA -ErrorAction SilentlyContinue | Format-Table -AutoSize Status, FriendlyName, InstanceId, HardwareID | Out-String -Width 400 | Write-Host
    Get-PnpDevice -Class AudioEndpoint -ErrorAction SilentlyContinue | Format-Table -AutoSize Status, FriendlyName, InstanceId | Out-String -Width 400 | Write-Host
}
# a program with a time limit (a driver prompt nobody answers would hang the job): exit code, or 'timeout'
function Run-Timed($exe, [string[]]$arguments, $seconds, $name) {
    Write-Host "> $exe $($arguments -join ' ')"
    $p = Start-Process -FilePath $exe -ArgumentList $arguments -PassThru -NoNewWindow -RedirectStandardOutput "$Work\$name.out" -RedirectStandardError "$Work\$name.err"
    if (-not $p.WaitForExit($seconds * 1000)) {
        Shot "$name-timeout"
        Write-Host "timeout after $seconds s: killed"
        try { $p.Kill() } catch {}
        $code = 'timeout'
    } else { $code = $p.ExitCode }
    Get-Content "$Work\$name.out", "$Work\$name.err" -ErrorAction SilentlyContinue | Write-Host
    Write-Host "exit: $code"
    return $code
}
function Trust($file) { # the signer of a driver catalog into TrustedPublisher (and Root when it signed itself)
    $sig = Get-AuthenticodeSignature $file
    Write-Host "signature of ${file}: $($sig.Status) $($sig.SignerCertificate.Subject) (issuer $($sig.SignerCertificate.Issuer))"
    if ($sig.SignerCertificate) {
        $cer = "$Work\" + [IO.Path]::GetFileNameWithoutExtension($file) + '-signer.cer'
        [IO.File]::WriteAllBytes($cer, $sig.SignerCertificate.Export('Cert'))
        certutil -addstore -f TrustedPublisher $cer | Out-Host
        if ($sig.SignerCertificate.Subject -eq $sig.SignerCertificate.Issuer) { certutil -addstore -f Root $cer | Out-Host }
    }
}
function Media($hwid) { @(Get-PnpDevice -Class MEDIA -ErrorAction SilentlyContinue | Where-Object { $_.HardwareID -contains $hwid }) }
function AllOk($list) { ($list.Count -gt 0) -and -not ($list | Where-Object { $_.Status -ne 'OK' }) }
function Download($url, $file) {
    for ($i = 0; $i -lt 4; $i++) {
        try { Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $file; return } catch { Write-Host "download failed: $_"; Start-Sleep 5 }
    }
    throw "could not download $url"
}

Get-CimInstance Win32_OperatingSystem | Format-List Caption, Version, BuildNumber | Out-String | Write-Host
foreach ($s in 'AudioEndpointBuilder', 'Audiosrv') {
    Set-Service -Name $s -StartupType Automatic -ErrorAction Continue
    Start-Service -Name $s -ErrorAction Continue
}
Get-Service AudioEndpointBuilder, Audiosrv | Format-Table -AutoSize Name, Status, StartType | Out-String | Write-Host
Show-Audio 'before'

Download 'https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack46.zip' "$Work\vbcable.zip"
Expand-Archive -LiteralPath "$Work\vbcable.zip" -DestinationPath "$Work\vbcable" -Force
Download 'https://github.com/duncanthrax/scream/releases/download/4.0/Scream4.0.zip' "$Work\scream.zip"
Expand-Archive -LiteralPath "$Work\scream.zip" -DestinationPath "$Work\scream" -Force
Get-ChildItem "$Work\vbcable", "$Work\scream" -Recurse -File | Format-Table -AutoSize Length, FullName | Out-String -Width 300 | Write-Host
$devcon = (Get-ChildItem "$Work\scream" -Recurse -Filter 'devcon-x64.exe' | Select-Object -First 1).FullName
Write-Host "devcon: $devcon"
foreach ($cat in Get-ChildItem "$Work\vbcable" -Filter '*.cat') { Trust $cat.FullName }

# --- 1. VB-CABLE
$how = ''
$setup = (Get-ChildItem "$Work\vbcable" -Filter 'VBCABLE_Setup_x64.exe' | Select-Object -First 1).FullName
Run-Timed $setup @('-i', '-h') 240 'vbcable-setup' | Out-Null
Start-Sleep 5
Show-Audio 'after VBCABLE_Setup_x64.exe -i -h'
if (AllOk (Media 'VBAudioVACWDM')) { $how = 'VBCABLE_Setup_x64.exe -i -h' }
foreach ($inf in 'vbMmeCable64_win10.inf', 'vbMmeCable64_win7.inf') {
    if ($how) { break }
    Run-Timed $devcon @('remove', 'VBAudioVACWDM') 120 'vb-remove' | Out-Null
    Run-Timed $devcon @('install', "$Work\vbcable\$inf", 'VBAudioVACWDM') 240 "vb-install-$inf" | Out-Null
    Start-Sleep 5
    Show-Audio "after devcon install $inf"
    if (AllOk (Media 'VBAudioVACWDM')) { $how = "devcon install $inf" ; $vbInf = $inf }
}
if (-not $how) { Write-Host '::error::VB-CABLE did not install'; exit 1 }
if (-not $vbInf) { $vbInf = 'vbMmeCable64_win10.inf' }
Write-Host "VB-CABLE: $how"
$vbCard = (Media 'VBAudioVACWDM' | Select-Object -First 1).InstanceId

# --- 2. the second device: Scream 4.0, its "can't verify the publisher" prompt answered by clicker.ps1 (run 1: devcon waited
# on that prompt; run 2: a second VB-CABLE instance ends in Error, the driver takes one instance only)
$second = ''
$clicker = Join-Path $PSScriptRoot 'clicker.ps1'
$screamInf = (Get-ChildItem "$Work\scream" -Recurse -Filter 'Scream.inf' | Where-Object { $_.FullName -match '\\x64\\' } | Select-Object -First 1).FullName
$scream = @()
if ($env:DEVCHANGE_NO_SCREAM -eq '1') {   # (round 192e: Scream is a network sound card; the repair's runs lost their runner)
    Write-Host 'Scream left out (DEVCHANGE_NO_SCREAM=1)'
} else {
$click = Start-Process powershell.exe -ArgumentList @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $clicker, '200', "$Work\clicker.log") -PassThru -WindowStyle Hidden
Run-Timed $devcon @('install', $screamInf, '*Scream') 200 'scream-install' | Out-Null
try { $click.Kill() } catch {}
Get-Content "$Work\clicker.log" -ErrorAction SilentlyContinue | Write-Host
Start-Sleep 5
Show-Audio 'after devcon install Scream.inf'
$scream = @(Media '*Scream')
}
if ((AllOk $scream) -and $scream[0].FriendlyName) {   # (run 1: a node with no driver said OK too, with no name)
    $second = 'Scream 4.0 (devcon install Scream.inf *Scream, prompt answered by UI Automation)'; $otherCard = $scream[0].InstanceId
}

foreach ($svc in 'AudioEndpointBuilder', 'Audiosrv') {
    try { Restart-Service -Name $svc -Force -ErrorAction Stop } catch { Write-Warning "Could not restart ${svc}: $_" }
}
# (GitHub's Windows images deny the microphone, and so every input, to the user: CABLE Output would record silence)
foreach ($k in 'HKCU', 'HKLM') {
    reg add "$k\SOFTWARE\Microsoft\Windows\CurrentVersion\CapabilityAccessManager\ConsentStore\microphone" /v Value /t REG_SZ /d Allow /f | Out-Host
    reg add "$k\SOFTWARE\Microsoft\Windows\CurrentVersion\CapabilityAccessManager\ConsentStore\microphone\NonPackaged" /v Value /t REG_SZ /d Allow /f | Out-Host
}
Start-Sleep 8
Show-Audio 'final'

$eps = @(Get-PnpDevice -Class AudioEndpoint -ErrorAction SilentlyContinue)
$out = $eps | Where-Object { $_.FriendlyName -like 'CABLE Input*' } | Select-Object -First 1
$rec = $eps | Where-Object { $_.FriendlyName -like 'CABLE Output*' } | Select-Object -First 1
if (-not $second) {
    $otherCard = ($eps | Where-Object { $_.FriendlyName -like '*16ch*' -or $_.FriendlyName -like '*16 Ch*' } | Select-Object -First 1).InstanceId
    $second = 'no second card (Scream did not come up): the first card''s "CABLE In 16ch" endpoint'
    Write-Host $second
}
$otherEps = @($eps | Where-Object { $_.FriendlyName -like '*Scream*' } | ForEach-Object { $_.FriendlyName })
# (round 192e: Scream's output endpoint, for a switch of Windows' default output while LYNX plays on CABLE Input)
$otherOut = ($eps | Where-Object { $_.FriendlyName -like '*Scream*' -and $_.InstanceId -like '*{0.0.0.*' } | Select-Object -First 1).InstanceId
$info = [ordered]@{
    vbcable_how = $how; second_how = $second
    lynx_card = $vbCard; lynx_endpoint = $out.InstanceId; lynx_output = $out.FriendlyName
    record_endpoint = $rec.InstanceId; record_input = $rec.FriendlyName
    other_card = $otherCard; other_endpoints = $otherEps; other_output = $otherOut
    devcon = $devcon; other_inf = $screamInf; other_hwid = '*Scream'; clicker = $clicker; lynx_inf = "$Work\vbcable\$vbInf"; lynx_hwid = 'VBAudioVACWDM'
}
$info | ConvertTo-Json | Set-Content -Encoding utf8 $Devices
Get-Content $Devices | Write-Host
Shot 'after-install'
if (-not $out) { Write-Host '::error::no CABLE Input endpoint'; exit 1 }
