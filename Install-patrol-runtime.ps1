param([string]$LarpFolder,[string]$RuntimeFile)
$ErrorActionPreference='Stop'
if (!$LarpFolder -and ((Test-Path -LiteralPath (Join-Path $PSScriptRoot '..\series-x.cmd') -PathType Leaf) -or
                       (Test-Path -LiteralPath (Join-Path $PSScriptRoot '..\series-s.cmd') -PathType Leaf))) {
    $LarpFolder=Split-Path $PSScriptRoot -Parent
}
if (!$LarpFolder) {$LarpFolder=Read-Host 'LARP folder containing series-x.cmd or series-s.cmd'}
$root=(Resolve-Path -LiteralPath $LarpFolder).Path
if (!(Test-Path -LiteralPath (Join-Path $root 'series-x.cmd') -PathType Leaf) -and !(Test-Path -LiteralPath (Join-Path $root 'series-s.cmd') -PathType Leaf)) {throw 'Select the LARP launcher folder.'}
$mods=Join-Path $root 'mods'
$dll=Join-Path $mods 'ViceHook.dll'
$expected='895899F745180FC138B4AB8BCC58932351713369DE11974540F043591551E9B8'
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
    Invoke-WebRequest -UseBasicParsing -TimeoutSec 60 -Uri 'https://github.com/ACDevkit/Kerosene/releases/download/v0.8.1-alpha/Kerosene-0.8.1-alpha-larp.zip' -OutFile $zip
    if ((Get-FileHash -LiteralPath $zip).Hash -ne 'A476F1FB63385C77592C0D17C3838B9E50D9C19D7D3DAD8A2369A8097FA70477') {throw 'Release checksum mismatch.'}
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
    Write-Host 'Patrol runtime installed for the next LARP launch.'
} finally {
    [IO.File]::Delete($zip)
    [IO.File]::Delete($stage)
}
