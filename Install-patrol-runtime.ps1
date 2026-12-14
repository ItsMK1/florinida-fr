param([Alias('LarpFolder')][string]$LauncherFolder,[string]$RuntimeFile)
$ErrorActionPreference='Stop'
if (!$LauncherFolder) {
    $parent=Split-Path $PSScriptRoot -Parent
    foreach($file in 'vodka.exe','series-x.cmd','series-s.cmd'){
        if([IO.File]::Exists((Join-Path $parent $file))){$LauncherFolder=$parent;break}
    }
}
if (!$LauncherFolder) {$LauncherFolder=Read-Host 'Launcher folder containing vodka.exe, series-x.cmd or series-s.cmd'}
$root=(Resolve-Path -LiteralPath $LauncherFolder).Path
if ([IO.File]::Exists((Join-Path $root 'vodka.exe'))) {
    # The 0.11.0-alpha LARP ZIP also contains the exact ViceHook 0.3.3 used with VODKA.
    $release='0.11.0-alpha'
    $zipHash='62445E2197A55662655D963144290CD380A122E01D7E3689A072107523CEB257'
    $expected='DA1BB82BD28F41F60917CDF51F425BAD1BBF75F88911474B2432B2610F53CB57'
} elseif ([IO.File]::Exists((Join-Path $root 'series-x.cmd')) -or [IO.File]::Exists((Join-Path $root 'series-s.cmd'))) {
    $release='0.8.1-alpha'
    $zipHash='A476F1FB63385C77592C0D17C3838B9E50D9C19D7D3DAD8A2369A8097FA70477'
    $expected='895899F745180FC138B4AB8BCC58932351713369DE11974540F043591551E9B8'
} else {throw 'Choose the folder containing vodka.exe, series-x.cmd or series-s.cmd.'}
$mods=Join-Path $root 'mods'
if ((Test-Path -LiteralPath $mods) -and ((Get-Item -LiteralPath $mods).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Select a launcher folder with a regular mods directory.'}
$dll=Join-Path $mods 'ViceHook.dll'
if (Test-Path -LiteralPath $dll) {
    if ((Get-FileHash -LiteralPath $dll).Hash -eq $expected) {Write-Host 'Verified patrol runtime already installed.';return}
    throw 'A different ViceHook.dll is already installed. Try it with Florinida FR first.'
}
New-Item -ItemType Directory -Force -Path $mods | Out-Null
$zip=[IO.Path]::GetTempFileName()
$stage=Join-Path $mods ([Guid]::NewGuid().ToString()+'.pending')
try {
    if($RuntimeFile){
        [IO.File]::Copy((Resolve-Path -LiteralPath $RuntimeFile).Path,$stage)
        if((Get-FileHash -LiteralPath $stage).Hash -ne $expected){throw 'Offline ViceHook runtime checksum mismatch.'}
        [IO.File]::Move($stage,$dll)
        Write-Host 'Verified offline patrol runtime installed.'
        return
    }
    Invoke-WebRequest -UseBasicParsing -TimeoutSec 60 -Uri "https://github.com/ACDevkit/Kerosene/releases/download/v$release/Kerosene-$release-larp.zip" -OutFile $zip
    if ((Get-FileHash -LiteralPath $zip).Hash -ne $zipHash) {throw 'Release checksum mismatch.'}
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive=[IO.Compression.ZipFile]::OpenRead($zip)
    try {
        $matches=@($archive.Entries | Where-Object {$_.FullName.Replace('\','/') -ceq 'mods/ViceHook.dll'})
        if($matches.Count -ne 1){throw 'Expected exactly one mods/ViceHook.dll in the verified runtime archive.'}
        [IO.Compression.ZipFileExtensions]::ExtractToFile($matches[0],$stage)
    }
    finally {$archive.Dispose()}
    if ((Get-FileHash -LiteralPath $stage).Hash -ne $expected) {throw 'Runtime checksum mismatch.'}
    [IO.File]::Move($stage,$dll)
    Write-Host 'Verified patrol runtime installed for the next launch.'
} finally {
    [IO.File]::Delete($zip)
    [IO.File]::Delete($stage)
}
