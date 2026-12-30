param([Alias('LarpFolder')][string]$LauncherFolder, [switch]$SkipPatrolRuntime,
    [ValidateSet('Auto','Install','Update','Uninstall')][string]$Operation='Auto',
    [string]$RuntimeFile,[switch]$RepairViceHook,
    # Leonida Voices, FFR edition: optional. Keep updates it when this package put it there.
    [ValidateSet('Keep','Add','Remove')][string]$Voices='Keep')
$ErrorActionPreference='Stop'
if(!$LauncherFolder){$LauncherFolder=Read-Host 'Folder of your runner (LARP, VODKA, Suspect, Darner or another supported one)'}
$root=(Resolve-Path -LiteralPath $LauncherFolder).Path
$runtimeInstaller=Join-Path $PSScriptRoot 'Install-patrol-runtime.ps1'
$launcher=& $runtimeInstaller -LauncherFolder $root -IdentifyLauncher
$mods=Join-Path $root 'mods'
foreach($process in Get-Process -Name larp,larp-znver5,larp-bench,larp-diag,vodka,vodka-znver5,vodka-continued,suspect-classic,suspect-classic-znver5,suspect-native,victory-suspect,
    darner,victory-amd,victory-nvidia,leonida,clancy,tequila,tequila-native -ErrorAction SilentlyContinue){
    # Suspect runs outside its data folder, the one selected here.
    if(($launcher -eq 'Suspect' -and $process.Name -like '*suspect*') -or ($process.Path -and $process.Path.StartsWith($root.TrimEnd('\','/')+'\',[StringComparison]::OrdinalIgnoreCase))){throw 'Close the game in the selected installation and try again.'}
}
if((Test-Path -LiteralPath $mods) -and ((Get-Item -LiteralPath $mods).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Select a launcher folder with a regular mods directory.'}
if($Operation -ne 'Uninstall' -and [IO.File]::Exists((Join-Path $mods 'TKFR.dll'))){throw 'Move the old TKFR.dll out of mods, then run the installer again.'}
$binaries=@('Florinida FR.dll','FlorinidaHud.renderer')
$configs=@('Florinida FR.ini','Florinida FR-station.ini')
# Shipped street table read beside the plugin. Replaced on update like the plugin,
# never treated as a user setting.
$data=@('Florinida FR-streets.ini')
foreach($name in $binaries+$configs+$data){
    if(![IO.File]::Exists((Join-Path $PSScriptRoot $name))){throw "Extract the complete release ZIP first. Missing $name."}
}
# Optional FFR-owned VIbrant FR companion: only in the full release ZIP. Installed and updated with the
# plugin when shipped; removed on uninstall whenever present. A core-only package leaves an existing copy alone.
$companionName='VIbrantFR.asi'
$companion=@($companionName | Where-Object {[IO.File]::Exists((Join-Path $PSScriptRoot $_))})
# The note beside its data tells our edition from a copy the player installed on their own, which is never touched
# unless they ask for ours. Its settings hold the player's own key: written once, never replaced or removed.
$voiceData='LeonidaVoices'
$voiceNote=Join-Path $mods "$voiceData\FFR-CHANGES.md"
$voiceFiles=[ordered]@{'LeonidaVoices.asi'='LeonidaVoices.asi'}
foreach($name in 'anims.tsv','scenarios.tsv','districts.tsv','SOURCE.txt','LICENSE','THIRD-PARTY.md','LICENSES.txt','FFR-CHANGES.md'){$voiceFiles[$name]="$voiceData\$name"}
$voicesShipped=[IO.File]::Exists((Join-Path $PSScriptRoot 'voices\LeonidaVoices.asi'))
$voicesOurs=[IO.File]::Exists($voiceNote)
if($Voices -eq 'Add' -and !$voicesShipped){throw 'This package has no voices.'}
$addVoices=$voicesShipped -and ($Voices -eq 'Add' -or ($Voices -eq 'Keep' -and $voicesOurs))
[IO.Directory]::CreateDirectory($mods) | Out-Null
$lockPath=Join-Path $mods 'Florinida FR.install.lock'
$lock=[IO.FileStream]::new($lockPath,[IO.FileMode]::CreateNew,[IO.FileAccess]::ReadWrite,
    [IO.FileShare]::None,4096,[IO.FileOptions]::DeleteOnClose)
$token=[Guid]::NewGuid().ToString('N')
$plans=@()
$committed=@()
function New-FrontierInputPlan([string]$Folder,[string]$Id) {
    # Frontier clears inherited LARP_* variables. Use its per-install override,
    # preserving even an explicit zero or empty value and all unrelated bytes.
    $path=Join-Path $Folder 'env.ini'
    $existing=[IO.File]::Exists($path)
    if([IO.Directory]::Exists($path)){return}
    $encoding=[Text.UTF8Encoding]::new($false)
    $original=$null
    $prefix=''
    $newline=[Environment]::NewLine
    if($existing){
        if([IO.File]::GetAttributes($path) -band ([IO.FileAttributes]::ReparsePoint -bor [IO.FileAttributes]::ReadOnly)){return}
        $original=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
        $reader=[IO.StreamReader]::new($path,$encoding,$true)
        try{$text=$reader.ReadToEnd();$encoding=$reader.CurrentEncoding}finally{$reader.Dispose()}
        if($text -match '(?im)^[ \t]*LARP_TRAINER[ \t]*='){return}
        if($text -match '\r?\n'){$newline=$Matches[0]}
        if($text -and !$text.EndsWith("`n")){$prefix=$newline}
    }
    $temp="$path.$Id.pending"
    try {
        if($existing){[IO.File]::Copy($path,$temp)}
        [IO.File]::AppendAllText($temp,$prefix+'LARP_TRAINER=1'+$newline,$encoding)
        return [PSCustomObject]@{Target=$path;Temp=$temp;Backup="$path.$Id.bak";Replaced=$false;Config=!$existing;Original=$original}
    } catch {[IO.File]::Delete($temp);throw}
}
try {
    $present=@($binaries | Where-Object {[IO.File]::Exists((Join-Path $mods $_))})
    if($Operation -eq 'Install' -and $present.Count){throw 'Florinida FR is already installed. Choose Update.'}
    if($Operation -in 'Update','Uninstall' -and !$present.Count){throw 'Florinida FR is not installed in this folder.'}
    if($Operation -eq 'Uninstall'){
        $removed=@()
        try {
            foreach($name in $present+@($data+$companionName+@(if($voicesOurs){$voiceFiles.Values}) | Where-Object {[IO.File]::Exists((Join-Path $mods $_))})){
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
    $runtimeArgs=@{LauncherFolder=$root;RuntimeFile=$RuntimeFile;RepairViceHook=$RepairViceHook;Companion=[bool]$companion.Count}
    # Ask before touching the plugin or configs. Recheck before committing a shared runtime.
    if(!$SkipPatrolRuntime){& $runtimeInstaller @runtimeArgs -CheckOnly}
    foreach($name in $binaries+$companion+$configs+$data){
        $target=Join-Path $mods $name
        $source=Join-Path $PSScriptRoot $name
        if($name -in $configs) {
            if([IO.File]::Exists($target)){continue}
            $legacy=Join-Path $mods ($name.Replace('Florinida FR','TKFR'))
            if([IO.File]::Exists($legacy)){$source=$legacy}
        }
        if([IO.Directory]::Exists($target)){throw "A directory occupies the expected file path for $name."}
        if($source -eq $target){continue}
        $item=[PSCustomObject]@{Target=$target;Temp="$target.$token.pending";Backup="$target.$token.bak";Replaced=$false;Config=$name -in $configs;Original=$null}
        $plans+=$item
        [IO.File]::Copy($source,$item.Temp)
    }
    if($addVoices){
        [IO.Directory]::CreateDirectory((Join-Path $mods $voiceData)) | Out-Null
        foreach($name in @($voiceFiles.Keys)+'LeonidaVoices.ini'){
            $settings=$name -eq 'LeonidaVoices.ini'
            $target=Join-Path $mods $(if($settings){$name}else{$voiceFiles[$name]})
            if($settings -and [IO.File]::Exists($target)){continue}
            $item=[PSCustomObject]@{Target=$target;Temp="$target.$token.pending";Backup="$target.$token.bak";Replaced=$false;Config=$settings;Original=$null;Keep=!$voicesOurs}
            $plans+=$item
            [IO.File]::Copy((Join-Path $PSScriptRoot "voices\$name"),$item.Temp)
        }
    }
    if($launcher -eq 'LARP Frontier'){
        $inputPlan=New-FrontierInputPlan $root $token
        if($inputPlan){$plans+=$inputPlan}
    }
    foreach($item in $plans){
        # A running launcher may have saved new preferences since staging.
        if($item.Original -and (![IO.File]::Exists($item.Target) -or (Get-FileHash -LiteralPath $item.Target).Hash -ne $item.Original)){continue}
        if([IO.File]::Exists($item.Target)){
            if($item.Config){continue}
            [IO.File]::Replace($item.Temp,$item.Target,$item.Backup)
            $item.Replaced=$true
        } else {[IO.File]::Move($item.Temp,$item.Target)}
        $committed+=$item
    }
    if($Voices -eq 'Remove' -and $voicesOurs){
        foreach($name in $voiceFiles.Values){
            $target=Join-Path $mods $name
            if(![IO.File]::Exists($target)){continue}
            [IO.File]::Move($target,"$target.$token.bak")
            $committed+=[PSCustomObject]@{Target=$target;Backup="$target.$token.bak";Replaced=$false;Removed=$true}
        }
    }
    if(!$SkipPatrolRuntime){& $runtimeInstaller @runtimeArgs}
} catch {
    [Array]::Reverse($committed)
    foreach($item in $committed){
        if($item.Removed){[IO.File]::Move($item.Backup,$item.Target)}
        elseif($item.Replaced){[IO.File]::Replace($item.Backup,$item.Target,[System.Management.Automation.Language.NullString]::Value)}
        else {[IO.File]::Delete($item.Target)}
    }
    throw
} finally {
    foreach($item in $plans){[IO.File]::Delete($item.Temp)}
    $lock.Dispose()
}
# A Leonida Voices the player installed themself stays beside ours as .bak.
foreach($item in $committed){if(!$item.Keep -and ($item.Replaced -or $item.Removed)){[IO.File]::SetAttributes($item.Backup,'Normal');[IO.File]::Delete($item.Backup)}}
if($Voices -eq 'Remove' -and $voicesOurs){Write-Host 'Voices removed. Their settings were kept.'}
elseif($addVoices){Write-Host 'Voices installed.'}
if($committed | Where-Object {$_.Keep -and $_.Replaced}){Write-Host 'Your own Leonida Voices files were kept beside the new ones, ending in .bak.'}
Write-Host "Florinida FR installed in $mods."
if($launcher -eq 'VODKA'){Write-Host 'Enable native mods in VODKA and launch the game.'}
elseif($launcher -eq 'LARP Frontier'){Write-Host 'Start LARP Frontier and press T in free roam.'}
else{Write-Host 'Start the game the way you usually do.'}
