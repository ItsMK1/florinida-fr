# First install only. The common VODKA mods, settings and saves stay in place.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BuildRoot,
    [Parameter(Mandatory)][string]$Vodka,
    [switch]$Test16Only,
    [switch]$Test17Only,
    [switch]$Test18Only,
    [switch]$Test19Only,
    [switch]$Test20Only,
    [switch]$Test21Only,
    [switch]$Test22Only,
    [switch]$Test23Only,
    [switch]$Test24Only
)
$ErrorActionPreference='Stop'
$shell=(Get-Command pwsh.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$BuildRoot=(Resolve-Path -LiteralPath $BuildRoot).Path
$Vodka=(Resolve-Path -LiteralPath $Vodka).Path
$workspace=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if($Vodka -ne (Join-Path $workspace 'VODKA 0.7.0 - FFR') -or (Get-Item -LiteralPath $Vodka).LinkType){
    throw 'Install only into the separate VODKA 0.7.0 - FFR copy.'
}
$launcher=Join-Path $PSScriptRoot 'Start-FR.ps1'
$sound=Join-Path $workspace 'Florinida Research Library\Lab\bench\sound-links\alarm-compare\277dbd000_0f4ca07f.wav'
$settings=Join-Path $Vodka 'data\7952987A\settings.ini'
$profiles=@(
    @{Channel='Main';Version='0.1.1';Source='Florinida FR Playtest';Shortcut='Start FFR Main.cmd'}
    @{Channel='Test';Version='0.1.2-dev Test 15';Source='Florinida FR Pursuit Test\out\Series X';Shortcut='Start FFR Test 15.cmd'}
)
$installed=Join-Path $Vodka 'FFR'
$launcherFile='Start-FR.ps1'
$targets=@('FFR',$profiles[0].Shortcut,$profiles[1].Shortcut)
$builds=Import-PowerShellDataFile -LiteralPath (Join-Path $PSScriptRoot 'Builds.psd1')
$selected=@(if($Test16Only){16};if($Test17Only){17};if($Test18Only){18};if($Test19Only){19};if($Test20Only){20};if($Test21Only){21};if($Test22Only){22};if($Test23Only){23};if($Test24Only){24})
if($selected.Count -gt 1){throw 'Choose one test profile to add.'}
$single=$selected.Count -eq 1
if($single){
    $number=$selected[0]
    $prior=if($number -eq 16){'Test'}else{"Test$($number-1)"}
    $newChannel="Test$number"
    $launcherFile="Start-$newChannel.ps1"
    $profiles=@(@{Channel=$newChannel;Version="0.1.2-dev Test $number";Source="VODKA 0.7.0 - FFR\FFR\$prior";Shortcut="Start FFR Test $number.cmd"})
    $targets=@("FFR\$newChannel","FFR\$launcherFile",$profiles[0].Shortcut)
    if(!(Test-Path -LiteralPath $installed) -or (Get-Item -LiteralPath $installed).LinkType){throw 'Expected the isolated FFR directory.'}
    $settings=Join-Path $installed "$prior\data\7952987A\settings.ini"
}
foreach($name in $targets){
    $target=Join-Path $Vodka $name
    if(Test-Path -LiteralPath $target){throw "Already installed or destination occupied: $target"}
}
foreach($file in $launcher,$settings,$sound,(Join-Path $Vodka 'vodka.exe'),(Join-Path $Vodka 'mods\ViceHook.dll')){
    if(!(Test-Path -LiteralPath $file -PathType Leaf)){throw "Missing file: $file"}
}
foreach($profile in $profiles){
    $source=Join-Path $workspace $profile.Source
    $binaries=Join-Path $BuildRoot ($profile.Channel+'\out')
    $profile.Revision=(Get-Content -LiteralPath (Join-Path $binaries 'verified-commit.txt') -Raw).Trim()
    $expected=$builds[$profile.Channel]
    if($expected -notmatch '^[0-9a-f]{40}$'){throw "Missing revision for $($profile.Channel)"}
    if($profile.Revision -ne $expected){throw "Unexpected or unverified build in $binaries"}
    foreach($file in 'Florinida FR.dll','FlorinidaHud.renderer'){
        if(!(Test-Path -LiteralPath (Join-Path $binaries $file) -PathType Leaf)){throw "Missing $file in $binaries"}
    }
    foreach($item in 'mods\Florinida FR.ini','mods\Florinida FR-station.ini','mods\Florinida FR-records.sqlite3','data\7952987A\saves','data\7952987A\storage'){
        if(!(Test-Path -LiteralPath (Join-Path $source $item))){throw "Missing $item in $source"}
    }
    foreach($suffix in '-wal','-journal'){
        if(Test-Path -LiteralPath (Join-Path $source ('mods\Florinida FR-records.sqlite3'+$suffix))){
            throw "Unsettled SQLite journal in $source. Close that playtest before copying records."
        }
    }
}

# Build on the destination volume. Directory.Move and File.Move reject existing
# destinations even if another installer starts after the preflight checks.
$stage=Join-Path $Vodka ('.ffr-stage-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
Copy-Item -LiteralPath $launcher -Destination (Join-Path $stage $launcherFile)
foreach($profile in $profiles){
    $channel=$profile.Channel
    $source=Join-Path $workspace $profile.Source
    $binaries=Join-Path $BuildRoot "$channel\out"
    $base=Join-Path $stage $channel
    $mods=Join-Path $base 'mods'
    $title=Join-Path $base 'data\7952987A'
    New-Item -ItemType Directory -Path $mods,$title | Out-Null
    $manifest=[ordered]@{version=$profile.Version;channel=$channel;revision=$profile.Revision}
    foreach($binary in @{file='Florinida FR.dll';key='dll'},@{file='FlorinidaHud.renderer';key='hud'}){
        $src=Join-Path $binaries $binary.file
        $dst=Join-Path $mods $binary.file
        $hash=(Get-FileHash -LiteralPath $src -Algorithm SHA256).Hash
        [IO.File]::Copy($src,$dst)
        if((Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash -ne $hash){throw "Copy verification failed for $dst"}
        $manifest[$binary.key]=$hash
    }
    $manifest | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $base 'manifest.json') -Encoding ASCII
    Get-ChildItem -LiteralPath (Join-Path $source 'mods') -File -Filter 'Florinida FR*.ini' |
        Copy-Item -Destination $mods
    Copy-Item -LiteralPath (Join-Path $source 'mods\Florinida FR-records.sqlite3') -Destination $mods
    foreach($folder in 'saves','storage'){
        Copy-Item -LiteralPath (Join-Path $source "data\7952987A\$folder") -Destination $title -Recurse -Force
    }
    Copy-Item -LiteralPath $settings -Destination $title
    if($channel -eq 'Test'){
        # Preserve the copied INI's existing byte encoding and other sections.
        $ini=Join-Path $mods 'Florinida FR.ini'
        $encoding=[Text.Encoding]::GetEncoding(1252)
        $lines=[Collections.Generic.List[string]]::new()
        $audio=$false
        $inserted=$false
        foreach($line in [IO.File]::ReadAllLines($ini,$encoding)){
            if($line -match '^\s*\[([^\]]+)\]'){
                $audio=$Matches[1] -eq 'Audio'
                $lines.Add($line)
                if($audio -and !$inserted){$lines.Add("BusinessAlarmWav=$sound");$inserted=$true}
            }elseif(!$audio -or $line -notmatch '^\s*BusinessAlarmWav\s*='){
                $lines.Add($line)
            }
        }
        if(!$inserted){$lines.Add('[Audio]');$lines.Add("BusinessAlarmWav=$sound")}
        [IO.File]::WriteAllLines($ini,$lines,$encoding)
    }
    $command=@(
        '@echo off'
        'setlocal'
        'set "check="'
        'if /i "%~1"=="-CheckOnly" set "check=-CheckOnly"'
        ('set "shell='+$shell+'"')
        'if not exist "%shell%" for /f "delims=" %%P in (''powershell.exe -NoProfile -Command "(Get-AppxPackage -Name OpenAI.CodexPrimaryRuntime*).InstallLocation"'') do if exist "%%P\dependencies\native\powershell\pwsh.exe" set "shell=%%P\dependencies\native\powershell\pwsh.exe"'
        'if not exist "%shell%" set "shell=pwsh.exe"'
        ('"%shell%" -NoProfile -File "%~dp0FFR\'+$launcherFile+'" -Channel '+$channel+' %check%')
        'set "ffrExit=%errorlevel%"'
        'if not "%ffrExit%"=="0" pause'
        'exit /b %ffrExit%'
    )
    [IO.File]::WriteAllLines((Join-Path $stage $profile.Shortcut),$command,[Text.Encoding]::ASCII)
}
if($single){
    [IO.Directory]::Move((Join-Path $stage $newChannel),(Join-Path $installed $newChannel))
    [IO.File]::Move((Join-Path $stage $launcherFile),(Join-Path $installed $launcherFile))
    [IO.File]::Move((Join-Path $stage $profiles[0].Shortcut),(Join-Path $Vodka $profiles[0].Shortcut))
    [IO.Directory]::Delete($stage,$false)
    Write-Host "Added Test $number in $installed."
    return
}
[IO.Directory]::Move($stage,$installed)
foreach($profile in $profiles){
    [IO.File]::Move((Join-Path $installed $profile.Shortcut),(Join-Path $Vodka $profile.Shortcut))
}
Write-Host "Installed separate Main and Test 15 profiles in $installed."
