# uia-probe.ps1 (round 190wq, audit 0.1.35 K-a11yScreenReader): what a Windows screen reader can see of a running LYNX.
# Walks the UI Automation tree of every top-level window of one process (no input of any kind: read-only queries) and
# writes one row per element: depth, control type, name, automation id, class, focusable, enabled, offscreen, patterns
# (Value / RangeValue / Toggle / Invoke / SelectionItem / ExpandCollapse), rectangle.
#   powershell.exe -NoProfile -ExecutionPolicy Bypass -File uia-probe.ps1 -ProcId <pid> -Out <file.tsv> [-MaxElements 20000]
param([int]$ProcId=0,[string]$Out="",[int]$MaxElements=20000,[int]$WaitS=60)
$ErrorActionPreference="Stop"
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
if ($ProcId -le 0 -or -not $Out) { "usage: -ProcId <pid> -Out <file.tsv>"; exit 2 }
$root=[System.Windows.Automation.AutomationElement]::RootElement
$cond=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::ProcessIdProperty,$ProcId)
$deadline=(Get-Date).AddSeconds($WaitS); $tops=$null
while ((Get-Date) -lt $deadline) {
  $tops=$root.FindAll([System.Windows.Automation.TreeScope]::Children,$cond)
  if ($tops.Count -gt 0) { break }
  Start-Sleep -Milliseconds 500
}
if (-not $tops -or $tops.Count -eq 0) { "no window of pid $ProcId"; exit 3 }
$walker=[System.Windows.Automation.TreeWalker]::RawViewWalker
$pats=@{ Value=[System.Windows.Automation.ValuePattern]::Pattern; Range=[System.Windows.Automation.RangeValuePattern]::Pattern;
         Toggle=[System.Windows.Automation.TogglePattern]::Pattern; Invoke=[System.Windows.Automation.InvokePattern]::Pattern;
         SelItem=[System.Windows.Automation.SelectionItemPattern]::Pattern; Expand=[System.Windows.Automation.ExpandCollapsePattern]::Pattern }
$rows=New-Object System.Collections.Generic.List[string]
$rows.Add("window`tdepth`ttype`tname`tautomation_id`tclass`tfocusable`tenabled`toffscreen`tpatterns`tvalue`tx`ty`tw`th")
$count=0
function Visit($el,$depth,$win) {
  if ($script:count -ge $MaxElements) { return }
  $script:count++
  try {
    $c=$el.Current
    $p=@(); $val=""
    foreach ($k in $pats.Keys) { $o=$null; if ($el.TryGetCurrentPattern($pats[$k],[ref]$o)) { $p+=$k; if ($k -eq "Value") { try { $val=$o.Current.Value } catch {} } elseif ($k -eq "Range" -and -not $val) { try { $val=[string]$o.Current.Value } catch {} } } }
    $r=$c.BoundingRectangle
    $name=($c.Name -replace "[`t`r`n]"," "); if ($name.Length -gt 120) { $name=$name.Substring(0,120) }
    $val=([string]$val -replace "[`t`r`n]"," "); if ($val.Length -gt 60) { $val=$val.Substring(0,60) }
    $script:rows.Add("$win`t$depth`t$($c.ControlType.ProgrammaticName -replace 'ControlType.','')`t$name`t$($c.AutomationId)`t$($c.ClassName)`t$($c.IsKeyboardFocusable)`t$($c.IsEnabled)`t$($c.IsOffscreen)`t$($p -join ',')`t$val`t$([int]$r.X)`t$([int]$r.Y)`t$([int]$r.Width)`t$([int]$r.Height)")
  } catch { }
  $ch=$walker.GetFirstChild($el)
  while ($ch -ne $null) { Visit $ch ($depth+1) $win; $ch=$walker.GetNextSibling($ch) }
}
$i=0
foreach ($t in $tops) { $i++; Visit $t 0 ("w${i}:" + ($t.Current.Name -replace "[`t`r`n]"," ")) }
[System.IO.File]::WriteAllLines($Out,$rows,[System.Text.UTF8Encoding]::new($false))
"elements=$count windows=$($tops.Count) -> $Out"
