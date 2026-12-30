param([Parameter(Mandatory)][string]$ReferenceMods,[string]$VodkaReferenceMods,[string]$ViceHookReleases)
$ErrorActionPreference='Stop'
if($ViceHookReleases -and !$VodkaReferenceMods){throw 'Supply -VodkaReferenceMods with -ViceHookReleases to test the 0.3.3 upgrade.'}
$project=Split-Path $PSScriptRoot -Parent
$version=(Get-Content -LiteralPath (Join-Path $project 'README.md') -TotalCount 1) -replace '^# Florinida FR ',''
$exe=Join-Path $project "out/FlorinidaFR-Setup-$version.exe"
$runtime=(Resolve-Path -LiteralPath (Join-Path $ReferenceMods 'ViceHook.dll')).Path
if((Get-FileHash -LiteralPath $runtime).Hash -ne '895899F745180FC138B4AB8BCC58932351713369DE11974540F043591551E9B8'){throw 'Test requires the verified offline runtime.'}
$qa=(New-Item -Type Directory -Path (Join-Path $project ('out/setup-qa-'+[guid]::NewGuid().ToString('N')))).FullName
$target=(New-Item -Type Directory -Path (Join-Path $qa "Tester & O'Brien")).FullName
$mods=Join-Path $target 'mods'
$null=New-Item -Type File -Path (Join-Path $target 'series-x.cmd')
$second=(New-Item -Type Directory -Path (Join-Path $qa 'Second launcher')).FullName
$null=New-Item -Type File -Path (Join-Path $second 'series-s.cmd')
$vodkaRoot=(New-Item -Type Directory -Path (Join-Path $qa 'Native mods & spaces')).FullName
$null=New-Item -Type File -Path (Join-Path $vodkaRoot 'vodka.exe')
$vodkaMods=Join-Path $vodkaRoot 'mods'
$continued=(New-Item -Type Directory -Path (Join-Path $qa 'Continued')).FullName
$null=New-Item -Type File -Path (Join-Path $continued 'vodka-continued.exe')
$null=New-Item -Type File -Path (Join-Path $qa 'vodka-launcher.exe')
$hub=(New-Item -Type Directory -Path (Join-Path $qa 'Shortcut hub')).FullName
$null=New-Item -Type File -Path (Join-Path $hub 'launcher.cmd')
$frontier=(New-Item -Type Directory -Path (Join-Path $qa 'Frontier')).FullName
$null=New-Item -Type Directory -Path (Join-Path $frontier 'bin')
foreach($marker in 'launcher.cmd','bin/larp.exe','bin/launch.ps1','bin/launcher.ps1','bin/tracks.ps1'){
    [IO.File]::WriteAllText((Join-Path $frontier $marker),'')
}
# The other runners: the file that identifies each, and Suspect's data folder with its moved copy.
$runners=[ordered]@{'Better/larp_runtime.dll'='LARP';'Darner/darner.exe'='Darner';'Bogdy/native/victory-amd.exe'='VIctory Bogdy';'Nvidia/victory-nvidia.exe'='VIctory Bogdy'
    'Mandy/leonida.exe'='Mandy';'Clancy/bin/clancy.exe'='Clancy';'Tequila/tequila.exe'='Tequila';'Moved Suspect/readme.txt'='Suspect';'Local/Suspect/readme.txt'='Suspect'}
foreach($marker in $runners.Keys+'Darner/native/darner.exe'+'Loose/Suspect-Launcher.exe'){$null=New-Item -Type File -Force -Path (Join-Path $qa $marker)}
[IO.File]::WriteAllText((Join-Path $qa 'Local/Suspect/home.txt'),(Join-Path $qa 'Moved Suspect'))
function RunSetup([string[]]$Arguments,[bool]$ShouldPass=$true){
    $info=New-Object Diagnostics.ProcessStartInfo
    $info.EnvironmentVariables['APPDATA']=$qa
    $info.EnvironmentVariables['LOCALAPPDATA']=Join-Path $qa 'Local'
    $info.EnvironmentVariables.Remove('LARP_MODS_DIR') | Out-Null
    $info.FileName=$exe
    $info.Arguments=($Arguments | ForEach-Object {'"'+$_+'"'}) -join ' '
    $info.WorkingDirectory=$qa
    $info.UseShellExecute=$false
    $info.CreateNoWindow=$true
    $info.RedirectStandardOutput=$info.RedirectStandardError=$true
    $proc=[Diagnostics.Process]::Start($info)
    try {
        $outTask=$proc.StandardOutput.ReadToEndAsync()
        $errTask=$proc.StandardError.ReadToEndAsync()
        if(!$proc.WaitForExit(120000)){$proc.Kill();throw 'Setup test timed out.'}
        if(($proc.ExitCode -eq 0) -ne $ShouldPass){throw "Unexpected exit $($proc.ExitCode) for $($Arguments[0]): $($errTask.Result)"}
        return $outTask.Result
    }finally{$proc.Dispose()}
}
function Require([bool]$Pass,[string]$Reason){if(!$Pass){throw $Reason}}
function Hash([string]$Path){(Get-FileHash -LiteralPath $Path).Hash}
$assembly=[Reflection.Assembly]::Load([IO.File]::ReadAllBytes($exe))
Require ($assembly.GetName().Version.ToString($version.Split('.').Length) -ceq $version) 'Unexpected setup version.'
$payload=$assembly.GetManifestResourceStream('release.zip')
try{
    Require ((Get-FileHash -InputStream $payload -Algorithm SHA256).Hash -eq (Hash (Join-Path $project 'out/Florinida FR.zip'))) 'Installer contains a different ZIP.'
}finally{$payload.Dispose()}
Add-Type -AssemblyName System.IO.Compression
$archive=[IO.Compression.ZipArchive]::new($assembly.GetManifestResourceStream('release.zip'),[IO.Compression.ZipArchiveMode]::Read)
try {
    foreach($entry in $archive.Entries){
        Require ($entry.FullName -notmatch '(^/|\\|:|(^|/)\.\.(/|$)|(^|/)(out|logs|vodka)/|\.log$|\.sqlite3|(?<!^assets/audio/siren-(wail|sweep|alt-sweep|warning|airhorn))\.wav$)') "Unexpected file in release payload: $($entry.FullName)"
    }
    foreach($name in 'RELEASE-NOTES.md','Florinida FR-streets.ini','renderer/handset.rc','renderer/handset.png','renderer/key-lento-seal.png',
        'Install-FlorinidaFR.ps1','Install-patrol-runtime.ps1','setup/Setup.cs','setup/SetupWindow.cs',
        'assets/languages/setup/fr.txt','assets/languages/setup/es.txt','assets/languages/setup/de.txt','assets/languages/setup/pt.txt','assets/languages/setup/ar.txt',
        'patrol/menu-input.hpp','tests/menu-host.inc',
        'patrol/incident-actors.inc','patrol/stolen-cars.hpp','patrol/priority-scenes.inc','mdt.hpp','callouts.hpp','radio.cpp','radio-radial.inc','radial-direction.hpp','radial-input.inc'){
        $stream=$archive.GetEntry($name).Open()
        try{Require ((Get-FileHash -InputStream $stream -Algorithm SHA256).Hash -eq (Hash (Join-Path $project $name))) "Missing or stale source file: $name"}
        finally{$stream.Dispose()}
    }
    # Optional VIbrant FR companion (full package only): the freshly built out/VIbrantFR.asi.
    $companionHash=$null
    $companionEntry=$archive.GetEntry('VIbrantFR.asi')
    if($companionEntry){
        $stream=$companionEntry.Open()
        try{$companionHash=(Get-FileHash -InputStream $stream -Algorithm SHA256).Hash}finally{$stream.Dispose()}
        $built=Join-Path $project 'out/VIbrantFR.asi'
        Require ([IO.File]::Exists($built) -and (Hash $built) -eq $companionHash) 'Stale VIbrantFR.asi in the release payload.'
    }
}finally{$archive.Dispose()}
"Package: $(if($companionHash){'full, with the VIbrant FR companion'}else{'core only'})."
'PASS: setup version, embedded ZIP, release notes, source files and renderer resources.'
function VerifyPackage([string]$Folder=$mods) {
    foreach($name in 'Florinida FR.dll','FlorinidaHud.renderer'){
        Require ((Hash (Join-Path $Folder $name)) -eq (Hash (Join-Path "$project/out" $name))) "Installed $name differs."
    }
    # The street table ships beside the plugin, from the repository root.
    Require ((Hash (Join-Path $Folder 'Florinida FR-streets.ini')) -eq (Hash (Join-Path $project 'Florinida FR-streets.ini'))) 'Installed Florinida FR-streets.ini differs.'
    $installed=Join-Path $Folder 'VIbrantFR.asi'
    if($companionHash){Require ([IO.File]::Exists($installed) -and (Hash $installed) -eq $companionHash) 'Installed VIbrantFR.asi missing or different.'}
    else{Require (![IO.File]::Exists($installed)) 'Core-only setup installed VIbrantFR.asi.'}
}
$null=RunSetup @('--install',$qa,$runtime) $false
Require (!(Test-Path -LiteralPath (Join-Path $qa 'mods'))) 'Invalid target changed.'
$detected=RunSetup @('--discover',$qa)
Require (($detected -split '\r?\n') -contains $target) 'Fixture folder was not detected.'
Require (($detected -split '\r?\n') -contains $second) 'Second launcher was not detected.'
Require (($detected -split '\r?\n') -contains $vodkaRoot) 'VODKA was not detected.'
Require (($detected -split '\r?\n') -contains $continued) 'VODKA Continued was not detected.'
Require ((& .\Install-patrol-runtime.ps1 -LauncherFolder $continued -IdentifyLauncher) -eq 'VODKA') 'The runtime installer does not know VODKA Continued.'
$realLocal=$env:LOCALAPPDATA
try{
    $env:LOCALAPPDATA=Join-Path $qa 'Local'
    foreach($marker in $runners.Keys){
        $folder=Join-Path $qa ($marker -replace '/(native/|bin/)?[^/]+$','').Replace('/','\')
        Require ((& .\Install-patrol-runtime.ps1 -LauncherFolder $folder -IdentifyLauncher) -eq $runners[$marker]) "The runtime installer does not know $folder."
        $runnerReport=Join-Path $qa ([guid]::NewGuid().ToString('N')+'.txt')
        $null=RunSetup @('--report',$folder,$runnerReport)
        Require ([IO.File]::ReadAllText($runnerReport).Contains('Launcher: '+$runners[$marker])) "Setup does not know $folder."
        $null=RunSetup @('--install',$folder,$runtime)
        VerifyPackage (Join-Path $folder 'mods')
        if($marker -notlike 'Local/*'){Require (($detected -split '\r?\n') -contains $folder) "$folder was not detected."}
    }
}finally{$env:LOCALAPPDATA=$realLocal}
"PASS: installed in $($runners.Count) folders of the other runners."
Require (($detected -split '\r?\n') -contains (Join-Path $qa 'Local\Suspect')) 'The Suspect data folder was not detected.'
$null=RunSetup @('--install',(Join-Path $qa 'Darner\native'),$runtime) $false
$null=RunSetup @('--install',(Join-Path $qa 'Loose'),$runtime) $false
Require (($detected -split '\r?\n') -notcontains $qa) 'Accepted vodka-launcher.exe without vodka.exe.'
Require (($detected -split '\r?\n') -contains $frontier) 'Frontier without Series scripts was not detected.'
Require (($detected -split '\r?\n') -notcontains $hub) 'Accepted launcher.cmd alone.'
$null=RunSetup @('--install',$hub,$runtime) $false
Require (!(Test-Path -LiteralPath (Join-Path $hub 'mods'))) 'Setup changed the shortcut hub.'
$frontierMods=Join-Path $frontier 'mods'
$frontierEnv=Join-Path $frontier 'env.ini'
$original="# LARP_TRAINER=0`nLARP_WEATHER = off # keep this"
[IO.File]::WriteAllText($frontierEnv,$original)
$before=Hash $frontierEnv
$null=RunSetup @('--install',$frontier,$exe) $false
Require ((Hash $frontierEnv) -eq $before) 'Failed runtime installation changed Frontier settings.'
foreach($name in 'Florinida FR.dll','FlorinidaHud.renderer','Florinida FR-streets.ini','VIbrantFR.asi'){
    Require (![IO.File]::Exists((Join-Path $frontierMods $name))) "Failed runtime installation left $name."
}
$null=RunSetup @('--install',$frontier,$runtime)
VerifyPackage $frontierMods
Require ((Hash (Join-Path $frontierMods 'ViceHook.dll')) -eq (Hash $runtime)) 'Incorrect Frontier runtime.'
$lines=[IO.File]::ReadAllText($frontierEnv)
Require ($lines.Contains($original) -and $lines -cmatch '(?m)^LARP_TRAINER\s*=\s*1\s*(?:#.*)?$') 'Missing Frontier default or damaged comments/settings.'
$configured=Hash $frontierEnv
# The full package also has Series scripts. Frontier must still take precedence.
[IO.File]::WriteAllText((Join-Path $frontier 'series-x.cmd'),'')
$frontierReport=Join-Path $qa 'frontier-report.txt'
$null=RunSetup @('--report',$frontier,$frontierReport)
Require ([IO.File]::ReadAllText($frontierReport).Contains('Launcher: LARP Frontier')) 'Wrong launcher in Frontier report.'
$null=RunSetup @('--update',$frontier)
Require ((Hash $frontierEnv) -eq $configured) 'Repeat update duplicated the Frontier default.'
foreach($value in '0','','custom'){
    [IO.File]::WriteAllText($frontierEnv,"$original`r`n  LARP_TRAINER = $value # user override`r`n")
    $before=Hash $frontierEnv
    $null=RunSetup @('--update',$frontier)
    Require ((Hash $frontierEnv) -eq $before) "Overwrote explicit Frontier value '$value'."
}
# Frontier may reset env.ini during a launcher upgrade.
[IO.File]::Delete($frontierEnv)
$null=RunSetup @('--update',$frontier)
Require ([IO.File]::ReadAllText($frontierEnv) -cmatch '(?m)^LARP_TRAINER\s*=\s*1\s*(?:#.*)?$') 'Frontier update missed the default.'
$configured=Hash $frontierEnv
$null=RunSetup @('--uninstall',$frontier)
Require ((Hash $frontierEnv) -eq $configured -and ![IO.File]::Exists((Join-Path $frontierMods 'Florinida FR.dll')) -and
    ![IO.File]::Exists((Join-Path $frontierMods 'VIbrantFR.asi'))) 'Frontier uninstall changed settings or left the plugin or companion.'
'PASS: Frontier detection, runtime rollback, default trainer input, user overrides, update and removal.'
$null=RunSetup @('--install',$vodkaRoot,$runtime) $false
Require (@(Get-ChildItem -LiteralPath $vodkaMods -Force).Count -eq 0) 'VODKA accepted the wrong offline runtime or did not roll back.'
$hookPath=Join-Path $vodkaMods 'ViceHook.dll'
if($VodkaReferenceMods){
    $vodkaRuntime=(Resolve-Path -LiteralPath (Join-Path $VodkaReferenceMods 'ViceHook.dll')).Path
    Require ((Hash $vodkaRuntime) -eq 'DA1BB82BD28F41F60917CDF51F425BAD1BBF75F88911474B2432B2610F53CB57') 'Expected VODKA reference runtime 0.3.3.'
    $null=RunSetup @('--install',$vodkaRoot,$vodkaRuntime)
    Require ((Hash $hookPath) -eq (Hash $vodkaRuntime)) 'Incorrect VODKA runtime.'
}else{
    Copy-Item -LiteralPath $runtime -Destination $hookPath
    $null=RunSetup @('--install',$vodkaRoot)
    'Pass -VodkaReferenceMods to also check fresh VODKA runtime installation.'
}
VerifyPackage $vodkaMods
$vodkaReport=Join-Path $qa 'vodka-report.txt'
$null=RunSetup @('--report',$vodkaRoot,$vodkaReport)
Require ([IO.File]::ReadAllText($vodkaReport).Contains('Launcher: VODKA')) 'VODKA report identifies the wrong launcher.'
$unchanged=@{}
foreach($name in 'Florinida FR.ini','Florinida FR-station.ini','Florinida FR-records.sqlite3','ViceHook.dll'){
    $file=Join-Path $vodkaMods $name
    [IO.File]::WriteAllText($file,'preserve '+$name)
    $unchanged[$name]=Hash $file
}
$null=RunSetup @('--update',$vodkaRoot,$runtime)
VerifyPackage $vodkaMods
Require (![IO.File]::Exists((Join-Path $vodkaRoot 'env.ini'))) 'Setup wrote Frontier settings to VODKA.'
$null=RunSetup @('--uninstall',$vodkaRoot)
foreach($name in $unchanged.Keys){Require ((Hash (Join-Path $vodkaMods $name)) -eq $unchanged[$name]) "VODKA changed $name."}
Require (@(Get-ChildItem -LiteralPath $vodkaMods -Force).Count -eq $unchanged.Count) 'VODKA uninstall left unexpected files.'
'PASS: VODKA discovery, runtime selection, identical plugin and HUD, report, update and uninstall.'
if($ViceHookReleases){
    $releases=(Resolve-Path -LiteralPath $ViceHookReleases).Path
    $newHook=Join-Path $releases '0.9.1/bin/ViceHook.dll'
    Require ((Hash $newHook) -eq 'C9AE4E5CED8BFEDEE8FC0D67368F4AFB9C897617D7A53EB7AA0C94E45FBCF7EA') 'Expected official ViceHook 0.9.1.'
    $menuHashes=@{
        '0.9.0'='79BCDDB8C42EDDFAB84B9CE0A6B821BDE4D10CD8086D9486314FC03469899492'
        '0.9.1'='426DD66B044658FD442BD3EDE30814C69459650349499201BBD20327BBDF79DE'
    }
    function New-MenuFixture([string]$Name,[string]$MenuVersion){
        $root=(New-Item -ItemType Directory -Path (Join-Path $qa $Name)).FullName
        $folder=(New-Item -ItemType Directory -Path (Join-Path $root 'mods')).FullName
        $null=New-Item -ItemType File -Path (Join-Path $root 'vodka.exe')
        $menu=Join-Path $releases "$MenuVersion/bin/ViceMenu.asi"
        Require ((Hash $menu) -eq $menuHashes[$MenuVersion]) "Expected official ViceMenu $MenuVersion."
        Copy-Item -LiteralPath $menu -Destination $folder
        foreach($file in 'ViceMenu.ini','ViceHook.ini','Florinida FR.ini','Florinida FR-station.ini','Florinida FR-records.sqlite3'){
            [IO.File]::WriteAllText((Join-Path $folder $file),"Keep $Name $file")
        }
        return $root
    }
    function Get-ModHashes([string]$Folder){
        $files=@{}
        foreach($file in Get-ChildItem -LiteralPath $Folder -Force -File){$files[$file.Name]=Hash $file.FullName}
        return $files
    }
    function Assert-ModHashes([string]$Folder,[hashtable]$Expected){
        $actual=Get-ModHashes $Folder
        foreach($file in $Expected.Keys){
            Require ($actual[$file] -eq $Expected[$file]) "Unexpected change to $Folder\$file."
        }
        Require ($actual.Count -eq $Expected.Count) "Unexpected files left in $Folder."
    }
    foreach($menuVersion in '0.9.0','0.9.1'){
        $root=New-MenuFixture "Fresh with ViceMenu $menuVersion" $menuVersion
        $folder=Join-Path $root 'mods'
        $expected=Get-ModHashes $folder
        # The old VODKA default must be refused when the installed menu imports getPatterns.
        $null=RunSetup @('--install',$root,$vodkaRuntime) $false
        Assert-ModHashes $folder $expected
        $null=RunSetup @('--install',$root,$newHook)
        $expected['ViceHook.dll']=Hash $newHook
        foreach($file in 'Florinida FR.dll','FlorinidaHud.renderer'){$expected[$file]=Hash (Join-Path "$project/out" $file)}
        $expected['Florinida FR-streets.ini']=Hash (Join-Path $project 'Florinida FR-streets.ini')
        Assert-ModHashes $folder $expected
    }
    'PASS: fresh VODKA installations with ViceMenu 0.9.0 and 0.9.1 require verified ViceHook 0.9.1.'
    foreach($case in 'Unknown hook','ZombieMode','Old hook'){
        $root=New-MenuFixture $case '0.9.0'
        $folder=Join-Path $root 'mods'
        foreach($file in 'Florinida FR.dll','FlorinidaHud.renderer'){
            [IO.File]::WriteAllText((Join-Path $folder $file),"Previous build $file")
        }
        if($case -eq 'Unknown hook'){
            [IO.File]::WriteAllText((Join-Path $folder 'ViceHook.dll'),'Unknown custom build')
        }else{Copy-Item -LiteralPath $vodkaRuntime -Destination $folder}
        if($case -eq 'ZombieMode'){[IO.File]::WriteAllText((Join-Path $folder 'ZombieMode.asi'),'Other plugin')}
        $expected=Get-ModHashes $folder
        $repair=@('--repair-vicehook','--update',$root,$newHook)
        if($case -ne 'Old hook'){
            $null=RunSetup $repair $false
            Assert-ModHashes $folder $expected
            continue
        }
        $null=RunSetup @('--update',$root,$newHook) $false
        Assert-ModHashes $folder $expected
        $null=RunSetup @('--repair-vicehook','--update',$root,$vodkaRuntime) $false
        Assert-ModHashes $folder $expected
        $null=RunSetup $repair
        $backups=@(Get-ChildItem -LiteralPath $folder -File -Force -Filter 'ViceHook.dll.*.bak')
        Require ($backups.Count -eq 1) 'Expected exactly one preserved ViceHook backup.'
        $backup=$backups[0].Name
        $id=[guid]::Empty
        Require ($backup -match '^ViceHook\.dll\.([^.]+)\.bak$' -and [guid]::TryParse($Matches[1],[ref]$id)) 'Expected a GUID in the ViceHook backup name.'
        $expected[$backup]=$expected['ViceHook.dll']
        $expected['ViceHook.dll']=Hash $newHook
        foreach($file in 'Florinida FR.dll','FlorinidaHud.renderer'){$expected[$file]=Hash (Join-Path "$project/out" $file)}
        $expected['Florinida FR-streets.ini']=Hash (Join-Path $project 'Florinida FR-streets.ini')
        Assert-ModHashes $folder $expected
        $null=RunSetup $repair
        Assert-ModHashes $folder $expected
    }
    'PASS: VODKA repair consent, checksum rollback, runtime backup, repeat update, unknown hook and ZombieMode guards.'
    $extra=Join-Path (New-MenuFixture 'Extra folder' '0.9.0') 'mods'
    Copy-Item -LiteralPath $newHook -Destination $extra
    $extraHashes=Get-ModHashes $extra
    $config=(New-Item -ItemType Directory -Path (Join-Path $qa 'app.skuza.vodka')).FullName
    [IO.File]::WriteAllText((Join-Path $config 'launcher-config.json'),(@{paths=@{modsDir=$extra}}|ConvertTo-Json))
    $shared=(New-Item -ItemType Directory -Path (Join-Path $qa 'Using extra mods')).FullName
    $null=New-Item -ItemType File -Path (Join-Path $shared 'vodka.exe')
    $null=RunSetup @('--install',$shared,$vodkaRuntime)
    VerifyPackage (Join-Path $shared 'mods')
    Require (![IO.File]::Exists((Join-Path $shared 'mods/ViceHook.dll'))) 'Setup added a duplicate ViceHook.'
    $dual=New-MenuFixture 'Duplicate loaders' '0.9.0'
    $dualMods=Join-Path $dual 'mods'
    Copy-Item -LiteralPath $vodkaRuntime -Destination $dualMods
    $dualHashes=Get-ModHashes $dualMods
    $null=RunSetup @('--repair-vicehook','--install',$dual,$newHook) $false
    Assert-ModHashes $dualMods $dualHashes
    Assert-ModHashes $extra $extraHashes
    'PASS: Recognized extra runtime reused and conflicting VODKA folders left intact.'
}
$null=RunSetup @('--install',$second,$runtime)
Require ((Hash (Join-Path $second 'mods/Florinida FR.dll')) -eq (Hash (Join-Path $project 'out/Florinida FR.dll'))) 'Series S installation failed.'
$secondMods=Join-Path $second 'mods'
$secondIni=Join-Path $secondMods 'Florinida FR.ini'
Require (![IO.File]::Exists((Join-Path $secondMods 'LeonidaVoices.asi'))) 'Voices were installed without being asked for.'
[IO.File]::AppendAllText($secondIni,"`r`n; my own note`r`n")
$null=RunSetup @('--update',$second,'--language=xx') $false
$null=RunSetup @('--update',$second,'--language=ar','--voices')
$text=[IO.File]::ReadAllText($secondIni)
Require ($text -match '(?m)^Language=ar\s*$' -and $text.Contains('; my own note')) 'The language was not saved, or other settings changed.'
$voiceNames='LeonidaVoices.asi','LeonidaVoices/anims.tsv','LeonidaVoices/scenarios.tsv','LeonidaVoices/districts.tsv','LeonidaVoices/SOURCE.txt','LeonidaVoices/LICENSE','LeonidaVoices/THIRD-PARTY.md','LeonidaVoices/LICENSES.txt','LeonidaVoices/FFR-CHANGES.md'
foreach($name in $voiceNames){Require ((Hash (Join-Path $secondMods $name)) -eq (Hash (Join-Path $project ('voices/'+[IO.Path]::GetFileName($name))))) "Voices: $name missing or different."}
# The player's key and memories are theirs. An update refreshes only the program.
$key=Join-Path $secondMods 'LeonidaVoices.ini'
[IO.File]::WriteAllText($key,'my key')
[IO.File]::WriteAllText((Join-Path $secondMods 'LeonidaVoices/memory.txt'),'mine')
[IO.File]::WriteAllText((Join-Path $secondMods 'LeonidaVoices.asi'),'older voices')
$null=RunSetup @('--update',$second)
Require ((Hash (Join-Path $secondMods 'LeonidaVoices.asi')) -eq (Hash (Join-Path $project 'voices/LeonidaVoices.asi'))) 'The update left old voices.'
Require ([IO.File]::ReadAllText($secondIni) -match '(?m)^Language=ar\s*$') 'The update changed the language.'
# Removal is part of the same all-or-nothing change: a file in use brings every one back.
$lock=[IO.File]::Open((Join-Path $secondMods 'LeonidaVoices/districts.tsv'),'Open','Read','None')
try{$null=RunSetup @('--update',$second,'--no-voices') $false}finally{$lock.Dispose()}
foreach($name in $voiceNames){Require ([IO.File]::Exists((Join-Path $secondMods $name))) "A failed removal lost $name."}
[IO.File]::SetAttributes($secondIni,'ReadOnly')
$null=RunSetup @('--update',$second,'--language=ar','--no-voices')
[IO.File]::SetAttributes($secondIni,'Normal')
foreach($name in $voiceNames){Require (![IO.File]::Exists((Join-Path $secondMods $name))) "Removing voices left $name."}
Require ([IO.File]::ReadAllText($key) -eq 'my key' -and [IO.File]::Exists((Join-Path $secondMods 'LeonidaVoices/memory.txt'))) 'Removing voices touched the player files.'
# A copy the player installed on their own stays.
[IO.File]::WriteAllText((Join-Path $secondMods 'LeonidaVoices.asi'),'their own copy')
$null=RunSetup @('--update',$second)
$null=RunSetup @('--update',$second,'--no-voices')
$null=RunSetup @('--uninstall',$second)
Require ([IO.File]::ReadAllText((Join-Path $secondMods 'LeonidaVoices.asi')) -eq 'their own copy') 'Setup changed a voice mod it did not install.'
$null=RunSetup @('--install',$second)
$null=RunSetup @('--update',$second,'--voices')
$kept=@(Get-ChildItem -LiteralPath $secondMods -Filter 'LeonidaVoices.asi.*.bak')
Require ($kept.Count -eq 1 -and [IO.File]::ReadAllText($kept[0].FullName) -eq 'their own copy') 'Adding our voices lost the player own copy.'
$null=RunSetup @('--update',$second,'--voices')
Require (@(Get-ChildItem -LiteralPath $secondMods -Recurse -Filter '*.bak').Count -eq 1) 'Updating our own voices left copies behind.'
$null=RunSetup @('--uninstall',$second)
Require (![IO.File]::Exists((Join-Path $secondMods 'LeonidaVoices.asi')) -and [IO.File]::Exists($key)) 'Uninstall left the voices or removed their settings.'
'PASS: language choice, optional voices, player key kept, separate copy untouched.'
Require (!(Test-Path -LiteralPath (Join-Path $second 'mods/Florinida FR.dll'))) 'Series S uninstall left the plugin behind.'
'PASS: Series S-only launcher install and removal.'
$null=RunSetup @('--install',$target,$exe) $false
Require (@(Get-ChildItem -LiteralPath $mods -Force).Count -eq 0) 'Failed install left files behind.'
$null=RunSetup @('--install',$target,$runtime)
VerifyPackage
Require ((Hash (Join-Path $mods 'ViceHook.dll')) -eq (Hash $runtime)) 'Missing fresh runtime.'
foreach($name in 'Florinida FR.ini','Florinida FR-station.ini'){
    Require ((Hash (Join-Path $mods $name)) -eq (Hash (Join-Path $project $name))) "Default $name mismatch."
}
$null=RunSetup @('--install',$target) $false
'PASS: autodetection, invalid folder, checksum failure rollback and clean installation.'
$preserved=@{}
foreach($name in 'Florinida FR.ini','Florinida FR-station.ini','Florinida FR-records.sqlite3','OtherMod.dll'){
    $file=Join-Path $mods $name
    [IO.File]::WriteAllText($file,'Unique tester data: '+$name)
    $preserved[$name]=Hash $file
}
$preserved['ViceHook.dll']=Hash (Join-Path $mods 'ViceHook.dll')
$plugin=Join-Path $mods 'Florinida FR.dll'
[IO.File]::WriteAllText($plugin,'previous build fixture')
$oldHash=Hash $plugin
# A previous street table is shipped data: rolled back on failure, replaced on update.
$streets=Join-Path $mods 'Florinida FR-streets.ini'
[IO.File]::WriteAllText($streets,'previous street table')
$oldStreets=Hash $streets
# The companion is shipped like the plugin: kept on a failed update, replaced on success.
$vibrant=Join-Path $mods 'VIbrantFR.asi'
if($companionHash){[IO.File]::WriteAllText($vibrant,'previous companion');$oldVibrant=Hash $vibrant}
$lock=[IO.File]::Open((Join-Path $mods 'FlorinidaHud.renderer'),'Open','Read','None')
try{$null=RunSetup @('--update',$target) $false}finally{$lock.Dispose()}
Require ((Hash $plugin) -eq $oldHash) 'Failed update did not roll back the plugin.'
Require ((Hash $streets) -eq $oldStreets) 'Failed update did not roll back the street table.'
if($companionHash){Require ((Hash $vibrant) -eq $oldVibrant) 'Failed update did not roll back VIbrantFR.asi.'}
$null=RunSetup @('--update',$target)
VerifyPackage
Require (![IO.File]::Exists((Join-Path $target 'env.ini'))) 'Setup wrote Frontier settings to standard LARP.'
foreach($name in $preserved.Keys){Require ((Hash (Join-Path $mods $name)) -eq $preserved[$name]) "Update changed $name."}
'PASS: existing install updated, locked update rolled back, private data and other mods preserved.'
$report=Join-Path $qa 'report.txt'
[IO.File]::WriteAllLines((Join-Path $mods 'Florinida FR.log'),@('Pursuit AI / 42 mph',"private path $target"))
$null=RunSetup @('--report',$target,$report)
$body=[IO.File]::ReadAllText($report)
Require ($body.Contains('Launcher: LARP') -and $body.Contains("$version verified") -and $body.Contains('Pursuit AI / 42 mph') -and
    !$body.Contains($target) -and !$body.Contains('Unique tester data') -and $body.Contains('(no log yet)')) 'Diagnostic report mismatch.'
$null=RunSetup @('--report',$target,$report) $false
$lock=[IO.File]::Open((Join-Path $mods 'FlorinidaHud.renderer'),'Open','Read','None')
try{$null=RunSetup @('--uninstall',$target) $false}finally{$lock.Dispose()}
VerifyPackage
$null=RunSetup @('--uninstall',$target)
foreach($name in 'Florinida FR.dll','FlorinidaHud.renderer','Florinida FR-streets.ini','VIbrantFR.asi'){Require (!(Test-Path -LiteralPath (Join-Path $mods $name))) "Uninstall left $name."}
foreach($name in $preserved.Keys){Require ((Hash (Join-Path $mods $name)) -eq $preserved[$name]) "Uninstall changed $name."}
Require (!(Get-ChildItem -LiteralPath $mods -Force | Where-Object {$_.Name -match '\.(bak|pending|lock)$'})) 'Staging files remain.'
$null=RunSetup @('--update',$target) $false
$null=RunSetup @('--uninstall',$target) $false
'PASS: local report, missing log, redaction, uninstall rollback, uninstall and repeat-operation guards.'
"Fixtures and reviewed report: $qa"
