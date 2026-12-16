param([string]$DestinationPath = (Join-Path $PSScriptRoot 'out\Florinida FR.zip'))
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$destination=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($DestinationPath)
$pending=$destination+'.'+[Guid]::NewGuid().ToString('N')+'.tmp'
$sources=[ordered]@{
    'Florinida FR.dll'='out/Florinida FR.dll'
    'FlorinidaHud.renderer'='out/FlorinidaHud.renderer'
}
foreach ($name in @('README.md','RELEASE-NOTES.md','LICENSE','CREDITS.md','PLAYTEST.md','TESTING.md','CONTRIBUTING.md','.gitignore','.github/ISSUE_TEMPLATE/playtest.yml',
    'assets/branding/florinida-fr-logo.png','assets/branding/florinida-fr-banner.png','setup/Setup.cs','setup/SetupWindow.cs','setup/build.ps1',
    'assets/audio/cuffs-lock.pcm','assets/audio/cuffs-release.pcm',
    'Florinida FR.ini','Florinida FR-station.ini','Florinida FR-streets.ini','Install-FlorinidaFR.ps1',
    'Install-patrol-runtime.ps1','New-FlorinidaFRPackage.ps1','build.ps1','radio.cpp','gps.cpp','patrol.cpp',
    'gps.hpp','patrol.hpp','patrol-audio.hpp','callouts.hpp','mdt.hpp','dialogue-menu.inc','hud-menu.inc',
    'mdt-menu.inc','radio-face.inc','radio-hotkeys.inc','dispatch-settings.inc','patrol/NOTICE.md','patrol/ViceHook-LICENSE.txt',
    'renderer/LICENSE','renderer/README.md','renderer/build.cmd','renderer/api.h','renderer/bridge.cpp',
    'renderer/handset.rc','renderer/handset.png','renderer/key-lento-seal.png',
    'tests/check-patrol.ps1','tests/check-setup.ps1','tests/check-setup-window.ps1',
    'renderer/imgui/LICENSE.txt','renderer/minhook/LICENSE.txt','renderer/tests/warp_test.cpp')) {
    $sources[$name]=$name
}
# Only source extensions under the build's own source and vendor directories are eligible.
# Local probes, screenshots, runtime logs and image drafts live outside these locations.
# 0.6.0: deferred features stay out of the package even when present locally.
$deferred=@('roadblock.inc','locker-visual.inc')
foreach($file in Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'tests') -File | Sort-Object Name) {
    if($file.Name -in $deferred){continue}
    if($file.Extension -in '.cpp','.inc'){$sources["tests/$($file.Name)"]="tests/$($file.Name)"}
}
foreach($dir in 'patrol','renderer/src','renderer/sdk','renderer/imgui','renderer/minhook') {
    foreach($file in Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot $dir) -Recurse -File | Sort-Object FullName) {
        if($file.Extension -notin '.c','.cpp','.h','.hpp','.inc'){continue}
        if($dir -eq 'patrol' -and $file.Name -in $deferred){continue}
        $relative=$file.FullName.Substring($PSScriptRoot.Length+1).Replace('\','/')
        $sources[$relative]=$relative
    }
}
try {
    $zip=[IO.Compression.ZipFile]::Open($pending,'Create')
    try {
        foreach($name in $sources.Keys) {
            $path=Join-Path $PSScriptRoot $sources[$name]
            $entry=$zip.CreateEntry($name,[IO.Compression.CompressionLevel]::Optimal)
            $entry.LastWriteTime=[DateTimeOffset]'2000-01-01T00:00:00+00:00'
            $source=[IO.File]::OpenRead($path)
            try {
                $stream=$entry.Open()
                try {$source.CopyTo($stream)} finally {$stream.Dispose()}
            } finally {$source.Dispose()}
        }
    } finally {$zip.Dispose()}
    if([IO.File]::Exists($destination)){[IO.File]::Replace($pending,$destination,[System.Management.Automation.Language.NullString]::Value)}
    else {[IO.File]::Move($pending,$destination)}
} finally {[IO.File]::Delete($pending)}
