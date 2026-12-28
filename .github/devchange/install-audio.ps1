# Round 192e (issue #493), throw-away: virtual sound cards on a GitHub Windows runner for devchange.py.
#   install-audio.ps1 -Work <folder> -Devices <devices.json>
# 1. VB-CABLE (the device LYNX plays on): the official setup (VBCABLE_Setup_x64.exe -i -h); when its device is not OK,
#    devcon with the win10 driver, then the win7 driver with VB-Audio's certificate trusted (LABSN/sound-ci-helpers' way).
# 2. A second device to switch off and on while LYNX plays: a second instance of the VB-CABLE driver (devcon); Scream
#    4.0 was tried in run 1 and stopped at an unverified-publisher prompt. Scream's zip still brings devcon-x64.exe.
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

# LYNX's endpoints, by id (names change when the audio service restarts: "Speakers (VB-Audio Virtual Cable)" becomes
# "CABLE Input (...)"; a second card's endpoints get "2- " names)
$eps0 = @(Get-PnpDevice -Class AudioEndpoint -ErrorAction SilentlyContinue)
$outId = ($eps0 | Where-Object { $_.InstanceId -like 'SWD\MMDEVAPI\{0.0.0.*' -and $_.FriendlyName -notlike '*16*' } | Select-Object -First 1).InstanceId
$recId = ($eps0 | Where-Object { $_.FriendlyName -like 'CABLE Output*' } | Select-Object -First 1).InstanceId
$ch16Id = ($eps0 | Where-Object { $_.FriendlyName -like '*16*' } | Select-Object -First 1).InstanceId

# --- 2. the second device: a second instance of the VB-CABLE driver (run 1: Scream 4.0's devcon install waited on
# "Windows can't verify the publisher of this driver software": its signer's chain is not trusted on Server 2025)
$second = ''
Run-Timed $devcon @('install', "$Work\vbcable\$vbInf", 'VBAudioVACWDM') 180 'vb-install-second' | Out-Null
Start-Sleep 5
Show-Audio 'after the second VB-CABLE instance'
$other = Media 'VBAudioVACWDM' | Where-Object { $_.InstanceId -ne $vbCard -and $_.Status -eq 'OK' } | Select-Object -First 1
if ($other) { $second = "second VB-CABLE instance (devcon install $vbInf VBAudioVACWDM)"; $otherCard = $other.InstanceId }
else { Write-Host 'no second card: the other device is the first card''s "CABLE In 16ch" endpoint'; $second = 'CABLE In 16ch endpoint of the same card'; $otherCard = $ch16Id }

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
$out = $eps | Where-Object { $_.InstanceId -eq $outId } | Select-Object -First 1
$rec = $eps | Where-Object { $_.InstanceId -eq $recId } | Select-Object -First 1
$otherEps = @($eps | Where-Object { $_.FriendlyName -like '*2- VB*' } | ForEach-Object { $_.FriendlyName })
$info = [ordered]@{
    vbcable_how = $how; second_how = $second
    lynx_card = $vbCard; lynx_endpoint = $out.InstanceId; lynx_output = $out.FriendlyName
    record_endpoint = $rec.InstanceId; record_input = $rec.FriendlyName
    other_card = $otherCard; other_endpoints = $otherEps
    devcon = $devcon; vb_inf = "$Work\vbcable\$vbInf"
}
$info | ConvertTo-Json | Set-Content -Encoding utf8 $Devices
Get-Content $Devices | Write-Host
Shot 'after-install'
if (-not $out) { Write-Host '::error::no CABLE Input endpoint'; exit 1 }
