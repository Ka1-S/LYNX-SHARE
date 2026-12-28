# Round 192e, throw-away (Windows PowerShell 5.1: UI Automation): while a driver installs, answers Windows Security's
# "Windows can't verify the publisher of this driver software" with "Install this driver software anyway" (Scream 4.0's
# signer chain is not trusted on the runner; the runner is in test-signing mode, so the driver loads once installed).
#   clicker.ps1 <seconds> <log file>
param([int]$Seconds = 150, [string]$Log = "$env:RUNNER_TEMP\clicker.log")
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
$A = [System.Windows.Automation.AutomationElement]
$deadline = (Get-Date).AddSeconds($Seconds)
$clicked = 0
while ((Get-Date) -lt $deadline) {
    try {
        foreach ($w in $A::RootElement.FindAll([System.Windows.Automation.TreeScope]::Children, [System.Windows.Automation.Condition]::TrueCondition)) {
            if ($w.Current.Name -notlike '*Security*') { continue }
            foreach ($e in $w.FindAll([System.Windows.Automation.TreeScope]::Descendants, [System.Windows.Automation.Condition]::TrueCondition)) {
                if ($e.Current.Name -like 'Install this driver software anyway*') {
                    try { $e.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke(); $how = 'invoke' }
                    catch { $e.SetFocus(); Add-Type -AssemblyName System.Windows.Forms; [System.Windows.Forms.SendKeys]::SendWait('{ENTER}'); $how = 'enter' }
                    $clicked++
                    Add-Content $Log "$(Get-Date -Format o) clicked ($how) in '$($w.Current.Name)'"
                    Start-Sleep 2
                    break
                }
            }
        }
    } catch { Add-Content $Log "$(Get-Date -Format o) $_" }
    Start-Sleep -Milliseconds 500
}
Add-Content $Log "$(Get-Date -Format o) done, $clicked clicks"
