# Local VODKA 0.7.0 Series X launcher, Windows PowerShell 5.1 or PowerShell 7.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Main','Test','Test16','Test17','Test18','Test19','Test20','Test21','Test22','Test23','Test24')][string]$Channel,
    [switch]$CheckOnly
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$base=Join-Path $PSScriptRoot $Channel
$mods=Join-Path $base 'mods'
$data=Join-Path $base 'data'
$exe=Join-Path $root 'vodka.exe'
$hook=Join-Path $root 'mods\ViceHook.dll'
$cfg=Get-Content -LiteralPath (Join-Path $root 'launcher-config.json') -Raw -Encoding UTF8 | ConvertFrom-Json
$manifest=Get-Content -LiteralPath (Join-Path $base 'manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
if($manifest.channel -ne $Channel){throw "Incorrect manifest for $Channel."}
if((Split-Path $root -Leaf) -ne 'VODKA 0.7.0 - FFR'){throw 'This launcher requires the separate FFR copy.'}
function Resolve-FFRSetting([string]$Value,[string]$Default){
    if(!$Value){$Value=$Default}
    if([IO.Path]::IsPathRooted($Value)){return $Value}
    return Join-Path $root $Value
}
if(!$cfg.paths.gameDir){throw 'Missing gameDir in launcher-config.json.'}
$game=Join-Path (Resolve-FFRSetting $cfg.paths.gameDir '') 'game_scarlett_master.exe'
$settings=Join-Path $data '7952987A\settings.ini'
$envMap=@{
    LARP_MODS_DIR=$mods;LARP_DATA_DIR=$data
    LARP_CACHE_DIR=(Resolve-FFRSetting $cfg.paths.cacheDir 'cache')
    LARP_MNK_BINDINGS=(Resolve-FFRSetting $cfg.paths.bindings 'bindings.ini')
    LARP_SHADER_REPLACE=(Resolve-FFRSetting $cfg.paths.shaderReplace 'shader-replace')
    LARP_RESOLUTION=$cfg.launch.resolution;LARP_FRAME_RATE='60'
    LARP_DLSS_PATH=(Join-Path $root 'dlss')
    LARP_STREAMLINE_DIR=(Join-Path $root 'streamline')
    LARP_RT='hardware';LARP_ASYNC_COMPUTE='0';LARP_PERF_OVERLAY='1'
}
if($envMap.LARP_RESOLUTION -notmatch '^\d+x\d+$'){throw 'Invalid VODKA resolution.'}
foreach($path in $envMap.LARP_CACHE_DIR,$envMap.LARP_SHADER_REPLACE,$envMap.LARP_MNK_BINDINGS){
    if(![IO.Path]::GetFullPath($path).StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase)){
        throw "Refusing a cache, shader or bindings location outside this copy: $path"
    }
}
if($env:LARP_NO_MODS -eq '1'){throw 'LARP_NO_MODS would disable FR.'}
foreach($dir in $mods,(Join-Path $root 'mods')){
    $unexpected=Get-ChildItem -LiteralPath $dir -File | Where-Object {
        $_.Extension -in '.dll','.asi' -and ($_.BaseName -match 'xyz|florinida|^ff?r$') -and $_.FullName -ne (Join-Path $mods 'Florinida FR.dll')
    }
    if($unexpected){throw "Unexpected plugin in $dir, check for XYZ or duplicate FR."}
}
foreach($file in $exe,$hook,$game,$settings,$envMap.LARP_MNK_BINDINGS,(Join-Path $mods 'Florinida FR.ini'),(Join-Path $mods 'Florinida FR-station.ini')){
    if(!(Test-Path -LiteralPath $file -PathType Leaf)){throw "Required file missing: $file"}
}
foreach($dir in $envMap.LARP_CACHE_DIR,$envMap.LARP_STREAMLINE_DIR,$envMap.LARP_DLSS_PATH,$envMap.LARP_SHADER_REPLACE){
    if(!(Test-Path -LiteralPath $dir -PathType Container)){throw "Required folder missing: $dir"}
}
if(!$manifest.version){throw 'Missing channel version.'}
foreach($item in @{file='Florinida FR.dll';hash=$manifest.dll},@{file='FlorinidaHud.renderer';hash=$manifest.hud}){
    $path=Join-Path $mods $item.file
    if($item.hash -notmatch '^[0-9a-f]{64}$' -or (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $item.hash){
        throw "Manifest mismatch for $Channel $($item.file)."
    }
}
Write-Host "$Channel $($manifest.version) verified for Series X, $($envMap.LARP_RESOLUTION) at 60 FPS."
if($CheckOnly){return}
if(Get-Process -Name vodka -ErrorAction SilentlyContinue){throw 'Close VODKA before starting another session.'}
$utc=[DateTime]::UtcNow
$logs=Join-Path $base ('logs\'+$utc.ToString("yyyyMMdd-HHmmssfff'Z'"))
New-Item -ItemType Directory -Path $logs | Out-Null
$old=@{}
try{
    foreach($key in $envMap.Keys){
        $old[$key]=[Environment]::GetEnvironmentVariable($key,'Process')
        [Environment]::SetEnvironmentVariable($key,$envMap[$key],'Process')
    }
    $process=Start-Process -FilePath $exe -WorkingDirectory $root -ArgumentList @('run',('"'+$game+'"'),'--execute','--console','series-x') -WindowStyle Hidden -PassThru -RedirectStandardOutput (Join-Path $logs 'play.log') -RedirectStandardError (Join-Path $logs 'stderr.log')
}finally{
    foreach($key in $old.Keys){[Environment]::SetEnvironmentVariable($key,$old[$key],'Process')}
}
$process.WaitForExit()
$fr=Join-Path $mods 'Florinida FR.log'
$cutoff=$utc.ToString("yyyy-MM-dd'T'HH:mm:ss'Z'")
$events=@()
if(Test-Path -LiteralPath $fr){
    $events=@(Get-Content -LiteralPath $fr -Encoding UTF8 | Where-Object {$_.Length -ge 20 -and $_.Substring(0,20) -ge $cutoff -and $_ -match '^\d{4}-\d{2}-\d{2}T'})
    $events | Set-Content -LiteralPath (Join-Path $logs 'Florinida FR.log') -Encoding UTF8
}
$hookReady=$false
foreach($path in (Join-Path $root 'mods\ViceHook.log'),(Join-Path $mods 'ViceHook.log')){
    $file=Get-Item -LiteralPath $path -ErrorAction SilentlyContinue
    if($file -and $file.LastWriteTimeUtc -ge $utc){
        $hookLines=Get-Content -LiteralPath $path -Encoding UTF8
        $hookReady=[bool]($hookLines -match '\] ready:')
        $hookLines | Set-Content -LiteralPath (Join-Path $logs 'ViceHook.log') -Encoding UTF8
        break
    }
}
$startup=$events -match 'Florinida FR .+ / ' | Select-Object -First 1
function Get-FFRPursuitRows([string[]]$Lines){
    foreach($line in $Lines){
        if($line -match '^(\S+Z)\s+Pursuit AI / (\d+) mph / target (\d+) mph / .*?vehicle mission (-?\d+) / fleeing ([01]) / ([\d.]+) s since progress(?: / task227 ([01]) / (Buffalo|traffic stop))?'){
            [pscustomobject]@{
                utc=$Matches[1];source=$Matches[8];actualMph=[int]$Matches[2];requestedMph=[int]$Matches[3]
                mission=[int]$Matches[4];fleeing=$Matches[5];secondsSinceProgress=$Matches[6];task227=$Matches[7]
            }
        }
    }
}
$rows=@(Get-FFRPursuitRows $events)
if($rows.Count){$rows | Export-Csv -NoTypeInformation -Encoding UTF8 -LiteralPath (Join-Path $logs 'pursuits.csv')}
$mph=@(foreach($line in $events){if($line -match 'Pursuit AI / (\d+) mph'){[int]$Matches[1]}})
$result=[ordered]@{
    channel=$Channel;version=$manifest.version;dll=$manifest.dll;startedUtc=$utc.ToString('o');exitCode=$process.ExitCode
    viceHookReady=$hookReady;frStarted=[bool]$startup;frStartup=$startup
    escapeMissionSamples=@($rows | Where-Object mission -eq 8).Count
    escapeRestores=@($events -match 'task 227 lost escape mission').Count
    arrestRequests=@($events -match 'Custody / native paired arrest requested').Count
    cuffsAfterTask=@($events -match 'Custody / cuffs confirmed after arrest task').Count
    directCuffs=@($events -match 'Custody / cuffs confirmed via fallback').Count
    pickupRequests=@($events -match 'Escort / native injured pickup requested').Count
    confirmedAttachments=@($events -match 'Escort / injured passenger attached to officer').Count
    emsTreatmentAttempts=@($events -match 'EMS / native treatment /').Count
    storeInteriorAssignments=@($events -match '24/7 interior assigned').Count
    doorRequests=@($events -match 'Store door / unlock requested').Count
    doorUnlocks=@($events -match 'Store door / unlock confirmed').Count
    doorEntries=@($events -match 'Store door / officer inside KL sales room').Count
    doorReleases=@($events -match 'Store door / released').Count
    secondMedicAttempts=@($events -match 'EMS / native treatment / .*medic 2').Count
    storeExteriorAssignments=@($events -match '24/7 exterior assigned').Count
    emsProneResets=@($events -match 'EMS / still prone after step').Count
    emsUnconfirmed=@($events -match 'EMS could not confirm recovery after treatment').Count
    emsRevived=@($events -match 'EMS revived the patient').Count
    recoveryDispatches=@($events -match 'Police services / (Tow truck|Rear tow|Flatbed) dispatched\.').Count
    recoveryParkTimeouts=@($events -match 'Recovery / park timed out /').Count
    recoveryDepartures=@($events -match 'Police services / (Tow truck|Rear tow|Flatbed) cleared the scene with the load\.').Count
    raisedHandsObserved=@($events -match 'Custody / both hands observed raised').Count
    escortTimeouts=@($events -match 'Escort / catch-up timed out').Count
    pursuitSamples=$mph.Count;peakMph=($mph | Measure-Object -Maximum).Maximum
}
$result | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $logs 'summary.json') -Encoding UTF8
Write-Host "Session logs saved in $logs"
exit $process.ExitCode
