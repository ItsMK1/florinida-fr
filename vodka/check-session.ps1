# Extract just the offline parser. Never invoke or dot-source the launcher.
$ErrorActionPreference='Stop'
$ast=[System.Management.Automation.Language.Parser]::ParseFile((Join-Path $PSScriptRoot 'Start-FR.ps1'),[ref]$null,[ref]$null)
$parser=$ast.Find({param($node) $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Get-FFRPursuitRows'},$false)
if(!$parser){throw 'Missing pursuit parser.'}
. ([scriptblock]::Create($parser.Extent.Text))
$lines=@(
    '2026-12-13T14:36:05Z  Pursuit AI / 22 mph / target 133 mph / native escape / vehicle mission 8 / fleeing 0 / 1.6 s since progress / task227 1 / Buffalo'
    '2026-12-13T14:36:06Z  EMS / native treatment / health 10 -> 150 of 150 / seated 0'
    '2026-12-13T14:36:07Z  Pursuit AI / 31 mph / target 112 mph / native escape / vehicle mission 1 / fleeing 0 / 0.1 s since progress / task227 1 / traffic stop'
    '2026-12-13T15:09:56Z  Pursuit AI / 42 mph / target 133 mph / clear / traffic 0 / vehicle mission 8 / fleeing 0 / 0.4 s since progress / handling 133 mph'
)
$rows=@(Get-FFRPursuitRows $lines)
if($rows.Count -ne 3 -or $rows[0].source -ne 'Buffalo' -or $rows[0].actualMph -ne 22 -or $rows[0].requestedMph -ne 133 -or
   $rows[1].source -ne 'traffic stop' -or $rows[1].task227 -ne '1' -or $rows[1].mission -ne 1 -or
   $rows[2].source -or $rows[2].task227 -or $rows[2].actualMph -ne 42 -or @(Get-FFRPursuitRows @()).Count){
    throw 'Pursuit parsing failed.'
}
Write-Host 'Pursuit telemetry passed for both chase types, older logs, empty logs and unrelated events.'
