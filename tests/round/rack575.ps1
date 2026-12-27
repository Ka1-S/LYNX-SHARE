# Issue #575 (round 192f): the Channel rack's playhead column while a pattern plays, in LYNX's own window on a Windows machine.
#   rack575.ps1 -Exe <LYNX.exe> -Out <folder> [-Seconds 6]
# A pattern of 16 steps at 130 BPM in Pattern mode; LYNX plays through the stand-in device in real time at 48 kHz / 256 samples
# (LYNX_STANDIN_AUDIO: a CI machine has no sound card). Space is a real key press (SendInput's keybd_event) into LYNX's window.
# The screen is recorded at 60 frames a second (ffmpeg gdigrab), and LYNX logs each paint of the rack and each step it shows
# (LYNX_RACK_PLAYHEAD_LOG). analyze575.py reads both. Exit 2: nothing could be measured.
param([Parameter(Mandatory=$true)][string]$Exe, [Parameter(Mandatory=$true)][string]$Out, [int]$Seconds = 6, [string]$Ffmpeg = "ffmpeg")
$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path $Out, "$Out\prof" | Out-Null
$json = @'
{"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": 130.0, "beatsPerBar": 4, "currentPattern": 0, "channels": [{"name": "Kick", "instrument": "synth", "volume": 0.6, "pan": 0.0, "muted": false, "mixer": 0}, {"name": "Hat", "instrument": "synth", "volume": 0.6, "pan": 0.0, "muted": false, "mixer": 0}, {"name": "Clap", "instrument": "synth", "volume": 0.6, "pan": 0.0, "muted": false, "mixer": 0}, {"name": "Snare", "instrument": "synth", "volume": 0.6, "pan": 0.0, "muted": false, "mixer": 0}], "patterns": [{"name": "Pattern 1", "notes": [[0, 120, 0, 60, 0.8], [960, 120, 0, 60, 0.8], [1920, 120, 0, 60, 0.8], [2880, 120, 0, 60, 0.8], [0, 120, 1, 64, 0.6], [480, 120, 1, 64, 0.6], [960, 120, 1, 64, 0.6], [1440, 120, 1, 64, 0.6], [1920, 120, 1, 64, 0.6], [2400, 120, 1, 64, 0.6], [2880, 120, 1, 64, 0.6], [3360, 120, 1, 64, 0.6], [960, 120, 2, 67, 0.7], [2880, 120, 2, 67, 0.7]]}], "automations": [], "playlist": [], "currentArrangement": 0, "mode": "pattern", "arrangements": [{"name": "Arrangement 1"}]}
'@
$project = "$Out\p575.lynx"; [System.IO.File]::WriteAllText($project, $json)
$env:LYNX_PROFILE_DIR = "$Out\prof"; $env:LYNX_TEST_MODE = "1"; $env:LYNX_STANDIN_AUDIO = "48000:256"
$env:LYNX_RACK_PLAYHEAD_LOG = "$Out\paint.log"; $env:LYNX_TICKER_LOG = "$Out\ticker.txt"
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type -Namespace R -Name W -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern bool SetForegroundWindow(System.IntPtr h);
[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern System.IntPtr GetForegroundWindow();
[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, System.UIntPtr extra);
[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
'@
[void][R.W]::SetProcessDPIAware()
function Shot($name) { $b = [System.Windows.Forms.SystemInformation]::VirtualScreen; $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
    $g = [System.Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($b.Left, $b.Top, 0, 0, $bmp.Size); $bmp.Save("$Out\$name.png", [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose() }
function Space { [R.W]::keybd_event(0x20, 0x39, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 50; [R.W]::keybd_event(0x20, 0x39, 2, [UIntPtr]::Zero) }
"screen: $([System.Windows.Forms.SystemInformation]::VirtualScreen)"
$p = Start-Process -FilePath $Exe -ArgumentList "`"$project`"" -PassThru -RedirectStandardError "$Out\app-err.txt" -RedirectStandardOutput "$Out\app-out.txt"
for ($i = 0; $i -lt 60 -and $p.MainWindowHandle -eq 0; $i++) { Start-Sleep 1; $p.Refresh() }
if ($p.MainWindowHandle -eq 0) { "no LYNX window"; exit 2 }
Start-Sleep 12
[void][R.W]::SetForegroundWindow($p.MainWindowHandle); Start-Sleep 1
Shot "1-before"
"foreground is LYNX: $([R.W]::GetForegroundWindow() -eq $p.MainWindowHandle)"
$rec = Start-Process -FilePath $Ffmpeg -ArgumentList "-loglevel error -y -f gdigrab -framerate 60 -t $($Seconds + 2) -i desktop -c:v libx264rgb -crf 0 -preset ultrafast `"$Out\screen.mkv`"" -PassThru -NoNewWindow
Start-Sleep -Milliseconds 1500
$t0 = [DateTime]::UtcNow; Space; "space at $($t0.ToString('HH:mm:ss.fff'))"
Start-Sleep $Seconds
Shot "2-playing"
$rec.WaitForExit(30000) | Out-Null
Space; Start-Sleep 1
Shot "3-stopped"
Stop-Process -Id $p.Id -ErrorAction SilentlyContinue
Get-Content "$Out\app-err.txt" -ErrorAction SilentlyContinue | Select-String "stand-in"
exit 0
