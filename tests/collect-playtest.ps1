# Local Series X test evidence. No uploads, no changes to the game profile.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ProfilePath,
    [Parameter(Mandatory)][string]$OutputRoot,
    [Parameter(Mandatory)][DateTime]$StartedUtc,
    [Parameter(Mandatory)][int]$Build,
    [Parameter(Mandatory)][string]$Hash,
    [int]$GameExit=0
)
$ErrorActionPreference='Stop'
$ProfilePath=(Resolve-Path -LiteralPath $ProfilePath).Path
$OutputRoot=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputRoot)
$start=$StartedUtc.ToUniversalTime()
$session=Join-Path $OutputRoot ('session-'+$start.ToString("yyyyMMdd-HHmmss'Z'")+'-'+[guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path $session | Out-Null
$fr=Join-Path $ProfilePath 'mods\Florinida FR.log'
$lines=[Collections.Generic.List[string]]::new()
$header="Florinida FR .+ / test $Build / "
if(Test-Path -LiteralPath $fr){
    $cutoff=$start.ToString("yyyy-MM-dd'T'HH:mm:ss'Z'")
    foreach($line in [IO.File]::ReadLines($fr)){
        if($line.Length -lt 20 -or $line.Substring(0,20) -lt $cutoff){continue}
        if($line -match $header){$lines.Clear()}
        if($lines.Count -or $line -match $header){$lines.Add($line)}
    }
}
[IO.File]::WriteAllLines((Join-Path $session "test$Build-only.log"),$lines)
$failure=$null
foreach($rel in 'logs\play.log','mods\ViceHook.log','mods\ViceConsole.log'){
    $file=Get-Item -LiteralPath (Join-Path $ProfilePath $rel) -ErrorAction SilentlyContinue
    if(!$file -or $file.LastWriteTimeUtc -lt $start){continue}
    if($file.Name -eq 'play.log'){
        # LARP recreates this log at launch. Preserve the tail even after a crash.
        $tail=@(Get-Content -LiteralPath $file.FullName -Tail 500)
        $tail | Set-Content -LiteralPath (Join-Path $session 'play-tail.log')
        $failure=$tail | Where-Object {$_ -match 'unhandled exception'} | Select-Object -Last 1
    }else{
        Get-Content -LiteralPath $file.FullName -Tail 150 | Set-Content -LiteralPath (Join-Path $session ($file.BaseName+'-tail.log'))
    }
}
$crashes=@(Get-ChildItem -LiteralPath (Join-Path $ProfilePath 'data\7952987A\temp') -Filter '*.crash.log' -File -ErrorAction SilentlyContinue |
    Where-Object {$_.LastWriteTimeUtc -ge $start})
foreach($crash in $crashes){Copy-Item -LiteralPath $crash.FullName -Destination $session}
$speeds=@(foreach($line in $lines){
    if($line -match 'Pursuit AI / (\d+) mph / target (\d+) mph / ([^/]+?) / (?:traffic (\d+) / )?vehicle mission (\d+) / fleeing (\d+)'){
        # Native escape leaves avoidance to the game, so traffic is unknown, never an inferred zero.
        $traffic=if($Matches.ContainsKey(4)){[int]$Matches[4]}else{$null}
        [pscustomobject]@{utc=$line.Substring(0,20);mph=[int]$Matches[1];requested=[int]$Matches[2];reason=$Matches[3];traffic=$traffic;mission=[int]$Matches[5];fleeing=[int]$Matches[6]}
    }
})
if($speeds.Count){$speeds | Export-Csv -LiteralPath (Join-Path $session 'pursuits.csv')}
[ordered]@{
    test=$Build;sha256=$Hash;startedUtc=$start.ToString('o');gameExit=$GameExit
    headerFound=($lines.Count -gt 0);crashLogs=$crashes.Count;exception=$failure
    buffaloAccepted=@($lines -match 'KL-PURSUIT / .+ / accepted').Count
    buffaloWaiting=@($lines -match 'Waiting for space on Route 1').Count
    buffaloSeatedEvents=@($lines -match 'Buffalo / vehicle and driver seat confirmed').Count
    backupKitEvents=@($lines -match 'Backup / requested kit')
    rejectedWhite=@($lines -match 'Backup / rejected white').Count
    pursuitSamples=$speeds.Count;peakMph=($speeds | Measure-Object mph -Maximum).Maximum
    emsHints=@($lines -match 'Field / EMS eligible').Count
    lastEvents=@($lines | Select-Object -Last 8)
} | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $session 'summary.json')
Write-Output $session
