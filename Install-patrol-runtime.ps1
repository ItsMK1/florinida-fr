param([Alias('LarpFolder')][string]$LauncherFolder,[string]$RuntimeFile,
    [switch]$CheckOnly,[switch]$RepairViceHook,[switch]$IdentifyLauncher,[switch]$Companion)
$ErrorActionPreference='Stop'
# Same rules as Launcher() in setup/Setup.cs. The folder returned as valid is the one that holds mods.
function Get-FlorinidaLauncher([string]$Folder) {
    foreach($name in 'vodka.exe','vodka-continued.exe'){if([IO.File]::Exists((Join-Path $Folder $name))){return 'VODKA'}}
    if([IO.File]::Exists((Join-Path $Folder 'launcher.cmd'))){
        $missing=foreach($file in 'larp.exe','launch.ps1','launcher.ps1','tracks.ps1'){
            if(![IO.File]::Exists((Join-Path $Folder "bin/$file"))){$file}
        }
        if(!$missing){return 'LARP Frontier'}
    }
    if([IO.File]::Exists((Join-Path $Folder 'series-x.cmd')) -or [IO.File]::Exists((Join-Path $Folder 'series-s.cmd'))){return 'LARP'}
    # Suspect reads mods from its data folder, never from beside its launcher.
    if($env:LOCALAPPDATA){
        $data=@('Suspect','VIctorySuspect' | ForEach-Object {Join-Path $env:LOCALAPPDATA $_})
        $moved=Join-Path $data[0] 'home.txt'
        if([IO.File]::Exists($moved)){$data+=([string](Get-Content -LiteralPath $moved -TotalCount 1)).Trim()}
        if([IO.Path]::GetFullPath($Folder).TrimEnd('\','/') -in @($data | ForEach-Object {$_.TrimEnd('\','/')})){return 'Suspect'}
    }
    # The inner native folder holds a second copy of the program. Mods go beside the outer one.
    if((Split-Path $Folder -Leaf) -eq 'native'){return}
    foreach($entry in @('larp_runtime.dll','LARP'),@('darner.exe','Darner'),@('victory-amd.exe','VIctory Bogdy'),@('victory-nvidia.exe','VIctory Bogdy'),
        @('native/victory-amd.exe','VIctory Bogdy'),@('native/victory-nvidia.exe','VIctory Bogdy'),@('leonida.exe','Mandy'),@('bin/clancy.exe','Clancy'),@('tequila.exe','Tequila')){
        if([IO.File]::Exists((Join-Path $Folder $entry[0]))){return $entry[1]}
    }
}
if (!$LauncherFolder) {
    $parent=Split-Path $PSScriptRoot -Parent
    if(Get-FlorinidaLauncher $parent){$LauncherFolder=$parent}
}
if (!$LauncherFolder) {$LauncherFolder=Read-Host 'Folder of your runner (LARP, VODKA, Suspect, Darner or another supported one)'}
$root=(Resolve-Path -LiteralPath $LauncherFolder).Path
$launcher=Get-FlorinidaLauncher $root
if(!$launcher){throw 'Choose the folder of your runner: LARP, LARP Frontier, VODKA, Vodka Continued, Suspect, Darner, VIctory Bogdy, Mandy, Clancy or Tequila.'}
if($IdentifyLauncher){return $launcher}
$vodka=$launcher -eq 'VODKA'
if ($vodka) {
    # The 0.11.0-alpha LARP ZIP also contains the exact ViceHook 0.3.3 used with VODKA.
    $release='0.11.0-alpha'
    $zipHash='62445E2197A55662655D963144290CD380A122E01D7E3689A072107523CEB257'
    $expected='DA1BB82BD28F41F60917CDF51F425BAD1BBF75F88911474B2432B2610F53CB57'
} else {
    $release='0.8.1-alpha'
    $zipHash='A476F1FB63385C77592C0D17C3838B9E50D9C19D7D3DAD8A2369A8097FA70477'
    $expected='895899F745180FC138B4AB8BCC58932351713369DE11974540F043591551E9B8'
}
$mods=Join-Path $root 'mods'
if ((Test-Path -LiteralPath $mods) -and ((Get-Item -LiteralPath $mods).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Select a launcher folder with a regular mods directory.'}
$dll=Join-Path $mods 'ViceHook.dll'
$menu=Join-Path $mods 'ViceMenu.asi'
$hasHook=[IO.File]::Exists($dll)
$hasMenu=[IO.File]::Exists($menu)
$replaceHash=$null
$compatibleHooks=@(
    'C9AE4E5CED8BFEDEE8FC0D67368F4AFB9C897617D7A53EB7AA0C94E45FBCF7EA', # 0.9.1
    '09A195F4CA558CF93AC284F2EFB161A5BD6958C11A4FDE89C2E689F049151541') # 0.9.0
# ViceHook with VISE, needed by the VIbrant FR companion (verified offline on LARP and VODKA).
$viseHooks=@(
    'DB1DD0E7248A0FFA6CF22029A7B07BD73363CA6309F4D92B6AB5569EFECAF8BC', # 0.14.0
    '99C7584C4381BF463F88F0CE6383A20E886876A850101D4AE8F1B9108A49A8EF') # 0.15.0
$entry='mods/ViceHook.dll'
$url="https://github.com/ACDevkit/Kerosene/releases/download/v$release/Kerosene-$release-larp.zip"

# VODKA loads the extra mods directory first. Never repair a different installation.
if ($vodka) {
    $extra=$env:LARP_MODS_DIR
    if ($env:APPDATA) {
        $config=Join-Path $env:APPDATA 'app.skuza.vodka\launcher-config.json'
        if ([IO.File]::Exists($config)) {
            try {
                $configured=([IO.File]::ReadAllText($config) | ConvertFrom-Json).paths.modsDir
                if ($configured) {$extra=$configured}
            } catch {Write-Verbose 'Unable to read the optional VODKA extra mods path.'}
        }
    }
    if ($extra -is [string] -and $extra -match '^[A-Za-z]:[\\/]' -and
        [IO.Path]::GetFullPath($extra).TrimEnd('\','/') -ne $mods -and
        [IO.File]::Exists((Join-Path $extra 'ViceHook.dll'))) {
        if (!$hasMenu -and !$hasHook -and (Get-FileHash -LiteralPath (Join-Path $extra 'ViceHook.dll')).Hash -in ($compatibleHooks+$viseHooks)) {
            return # A usable runtime loads first. Do not install a second copy.
        }
        if ($hasMenu -or [IO.File]::Exists((Join-Path $extra 'ViceMenu.asi'))) {
            throw 'VODKA loads ViceHook from the extra mods folder first. Check both mods folders and keep one matching ViceHook and ViceMenu pair together.'
        }
    }
}
if (!$hasHook -and ([IO.File]::Exists("$dll.disabled") -or [IO.File]::Exists("$dll.off"))) {
    throw 'ViceHook is disabled. Enable it in the launcher before installing Florinida FR.'
}
if ($hasMenu) {
    # Only the two verified upstream menus and the two exact runtimes distributed
    # by Florinida FR qualify for replacement. Never load a third-party DLL in Setup.
    $knownMenu=(Get-FileHash -LiteralPath $menu).Hash -in @(
        '79BCDDB8C42EDDFAB84B9CE0A6B821BDE4D10CD8086D9486314FC03469899492',
        '426DD66B044658FD442BD3EDE30814C69459650349499201BBD20327BBDF79DE')
    if (!$knownMenu) {
        if ($hasHook -and !$RepairViceHook) {return}
        throw 'Unrecognized ViceMenu.asi. Install a matching ViceHook and ViceMenu pair or temporarily move ViceMenu.asi out of mods.'
    }
    $url='https://github.com/0x000NULL/vicehook/releases/download/v0.9.1/ViceHook-0.9.1-windows-x64.zip'
    $entry='bin/ViceHook.dll'
    $zipHash='0B6C9C6C129CA954ED0A4E02F0C4E2CB16FC832214A157D0A21DC8A090C149A6'
    $expected=$compatibleHooks[0]
    if ($hasHook) {
        $current=(Get-FileHash -LiteralPath $dll).Hash
        if ($current -in ($compatibleHooks+$viseHooks)) {return}
        if ($current -notin @('895899F745180FC138B4AB8BCC58932351713369DE11974540F043591551E9B8',
                             'DA1BB82BD28F41F60917CDF51F425BAD1BBF75F88911474B2432B2610F53CB57')) {
            if (!$RepairViceHook -and (Get-Item -LiteralPath $dll).Length -lt 16MB -and
                [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dll)).Contains('getPatterns')) {return}
            throw 'Setup cannot verify this ViceHook.dll with ViceMenu.asi. Reinstall a matching pair from ViceHook or temporarily move ViceMenu.asi out of mods.'
        }
        $replaceHash=$current
    }
    if ([IO.File]::Exists((Join-Path $mods 'ZombieMode.asi'))) {
        throw 'ZombieMode.asi needs its own ViceHook. Keep it in a separate installation from ViceMenu. Setup left the runtime unchanged.'
    }
    if ($replaceHash -and !$RepairViceHook) {
        throw 'ViceHook repair available. ViceMenu requires a newer ViceHook. Choose Repair to back up the old DLL in mods, install verified ViceHook 0.9.1 and continue. Other mods also share this DLL.'
    }
} elseif ($hasHook) {
    return
}
$offline=@($expected)
if ($Companion -and !$hasMenu) {
    # Fresh install of the full package (no ViceHook, no ViceMenu): ViceHook 0.15.0 with VISE for VIbrant FR.
    # An offline -RuntimeFile may still be the verified legacy runtime for this launcher.
    $url='https://github.com/0x000NULL/vicehook/releases/download/v0.15.0/ViceHook-0.15.0-windows-x64.zip'
    $entry='bin/ViceHook.dll'
    $zipHash='5F35DA6A9E4788BD4FC4A3ECE8A729143221390F12138390295E70A8FDA650CA'
    $offline=@($viseHooks[1],$expected)
    $expected=$viseHooks[1]
}
if ($CheckOnly) {return}
New-Item -ItemType Directory -Force -Path $mods | Out-Null
$zip=[IO.Path]::GetTempFileName()
$stage=Join-Path $mods ([Guid]::NewGuid().ToString()+'.pending')
try {
    if($RuntimeFile){
        [IO.File]::Copy((Resolve-Path -LiteralPath $RuntimeFile).Path,$stage)
        if((Get-FileHash -LiteralPath $stage).Hash -notin $offline){throw 'Offline ViceHook runtime checksum mismatch.'}
    } else {
        Invoke-WebRequest -UseBasicParsing -TimeoutSec 60 -Uri $url -OutFile $zip
        if ((Get-FileHash -LiteralPath $zip).Hash -ne $zipHash) {throw 'Release checksum mismatch.'}
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $archive=[IO.Compression.ZipFile]::OpenRead($zip)
        try {
            $matches=@($archive.Entries | Where-Object {$_.FullName.Replace('\','/') -ceq $entry})
            if($matches.Count -ne 1){throw "Expected exactly one $entry in the verified runtime archive."}
            [IO.Compression.ZipFileExtensions]::ExtractToFile($matches[0],$stage)
        }
        finally {$archive.Dispose()}
        if ((Get-FileHash -LiteralPath $stage).Hash -ne $expected) {throw 'Runtime checksum mismatch.'}
    }
    if ($replaceHash) {
        if (((Get-Item -LiteralPath $dll).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            (Get-FileHash -LiteralPath $dll).Hash -ne $replaceHash) {throw 'ViceHook changed during setup. Check the mods folder and try again.'}
        $backup="$dll.$([guid]::NewGuid().ToString('N')).bak"
        [IO.File]::Replace($stage,$dll,$backup)
        Write-Host "ViceHook repaired. Original saved as $backup"
    } else {
        [IO.File]::Move($stage,$dll)
        Write-Host 'Verified patrol runtime installed for the next launch.'
    }
} finally {
    [IO.File]::Delete($zip)
    [IO.File]::Delete($stage)
}
