param([Alias('LarpFolder')][string]$LauncherFolder, [switch]$SkipPatrolRuntime,
    [ValidateSet('Auto','Install','Update','Uninstall')][string]$Operation='Auto',
    [string]$RuntimeFile,[switch]$RepairViceHook)
$ErrorActionPreference='Stop'
if(!$LauncherFolder){$LauncherFolder=Read-Host 'Launcher folder containing vodka.exe, series-x.cmd or series-s.cmd'}
$root=(Resolve-Path -LiteralPath $LauncherFolder).Path
$vodka=[IO.File]::Exists((Join-Path $root 'vodka.exe'))
if(!$vodka -and ![IO.File]::Exists((Join-Path $root 'series-x.cmd')) -and ![IO.File]::Exists((Join-Path $root 'series-s.cmd'))){
    throw 'Choose the folder containing vodka.exe, series-x.cmd or series-s.cmd.'
}
$mods=Join-Path $root 'mods'
$runners=@('bin/larp.exe','larp.exe','vodka.exe') | ForEach-Object { Join-Path $root $_ }
foreach($process in Get-Process -Name larp,vodka -ErrorAction SilentlyContinue){
    if($process.Path -in $runners){throw 'Close the game in the selected installation and try again.'}
}
if((Test-Path -LiteralPath $mods) -and ((Get-Item -LiteralPath $mods).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Select a launcher folder with a regular mods directory.'}
if($Operation -ne 'Uninstall' -and [IO.File]::Exists((Join-Path $mods 'TKFR.dll'))){throw 'Move the old TKFR.dll out of mods, then run the installer again.'}
$binaries=@('Florinida FR.dll','FlorinidaHud.renderer')
$configs=@('Florinida FR.ini','Florinida FR-station.ini')
foreach($name in $binaries+$configs){
    if(![IO.File]::Exists((Join-Path $PSScriptRoot $name))){throw "Extract the complete release ZIP first. Missing $name."}
}
[IO.Directory]::CreateDirectory($mods) | Out-Null
$lockPath=Join-Path $mods 'Florinida FR.install.lock'
$lock=[IO.FileStream]::new($lockPath,[IO.FileMode]::CreateNew,[IO.FileAccess]::ReadWrite,
    [IO.FileShare]::None,4096,[IO.FileOptions]::DeleteOnClose)
$token=[Guid]::NewGuid().ToString('N')
$plans=@()
$committed=@()
try {
    $present=@($binaries | Where-Object {[IO.File]::Exists((Join-Path $mods $_))})
    if($Operation -eq 'Install' -and $present.Count){throw 'Florinida FR is already installed. Choose Update.'}
    if($Operation -in 'Update','Uninstall' -and !$present.Count){throw 'Florinida FR is not installed in this folder.'}
    if($Operation -eq 'Uninstall'){
        $removed=@()
        try {
            foreach($name in $present){
                $target=Join-Path $mods $name
                [IO.File]::Move($target,"$target.$token.bak")
                $removed+=$target
            }
        } catch {
            foreach($target in $removed){[IO.File]::Move("$target.$token.bak",$target)}
            throw
        }
        foreach($target in $removed){[IO.File]::Delete("$target.$token.bak")}
        Write-Host 'Florinida FR removed. Settings, MDT records and the shared runtime were preserved.'
        return
    }
    $runtimeInstaller=Join-Path $PSScriptRoot 'Install-patrol-runtime.ps1'
    $runtimeArgs=@{LauncherFolder=$root;RuntimeFile=$RuntimeFile;RepairViceHook=$RepairViceHook}
    # Ask before touching the plugin or configs. Recheck before committing a shared runtime.
    if(!$SkipPatrolRuntime){& $runtimeInstaller @runtimeArgs -CheckOnly}
    foreach($name in $binaries+$configs){
        $target=Join-Path $mods $name
        $source=Join-Path $PSScriptRoot $name
        if($name -in $configs) {
            if([IO.File]::Exists($target)){continue}
            $legacy=Join-Path $mods ($name.Replace('Florinida FR','TKFR'))
            if([IO.File]::Exists($legacy)){$source=$legacy}
        }
        if([IO.Directory]::Exists($target)){throw "A directory occupies the expected file path for $name."}
        if($source -eq $target){continue}
        $item=[PSCustomObject]@{Target=$target;Temp="$target.$token.pending";Backup="$target.$token.bak";Replaced=$false;Config=$name -in $configs}
        $plans+=$item
        [IO.File]::Copy($source,$item.Temp)
    }
    foreach($item in $plans){
        if([IO.File]::Exists($item.Target)){
            if($item.Config){continue}
            [IO.File]::Replace($item.Temp,$item.Target,$item.Backup)
            $item.Replaced=$true
        } else {[IO.File]::Move($item.Temp,$item.Target)}
        $committed+=$item
    }
    if(!$SkipPatrolRuntime){& $runtimeInstaller @runtimeArgs}
} catch {
    [Array]::Reverse($committed)
    foreach($item in $committed){
        if($item.Replaced){[IO.File]::Replace($item.Backup,$item.Target,[System.Management.Automation.Language.NullString]::Value)}
        else {[IO.File]::Delete($item.Target)}
    }
    throw
} finally {
    foreach($item in $plans){[IO.File]::Delete($item.Temp)}
    $lock.Dispose()
}
foreach($item in $committed){if($item.Replaced){[IO.File]::Delete($item.Backup)}}
Write-Host "Florinida FR installed in $mods."
if($vodka){Write-Host 'Enable native mods in VODKA and launch the game.'}
else{Write-Host 'Start your usual LARP launcher.'}
