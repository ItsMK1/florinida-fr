param([string]$DestinationPath = (Join-Path $PSScriptRoot 'out\Florinida FR.zip'),
    # Opt-in only: out/VIbrantFR.asi at the ZIP root, and only if it matches the hash of the fresh build.
    [switch]$IncludeVibrant,[string]$VibrantSha256)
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
    'assets/audio/siren-wail.wav','assets/audio/siren-sweep.wav','assets/audio/siren-alt-sweep.wav','assets/audio/siren-warning.wav','assets/audio/siren-airhorn.wav',
    'assets/languages/fr.txt','assets/languages/es.txt','assets/languages/de.txt','assets/languages/pt.txt','assets/languages/ar.txt','language.hpp',
    'assets/languages/setup/fr.txt','assets/languages/setup/es.txt','assets/languages/setup/de.txt','assets/languages/setup/pt.txt','assets/languages/setup/ar.txt',
    'siren-box.hpp','siren-audio.hpp',
    'voices/LeonidaVoices.asi','voices/LeonidaVoices.ini','voices/anims.tsv','voices/scenarios.tsv','voices/districts.tsv','voices/SOURCE.txt',
    'voices/LICENSE','voices/THIRD-PARTY.md','voices/LICENSES.txt','voices/FFR-CHANGES.md','voices/LeonidaVoices-source.zip',
    'Florinida FR.ini','Florinida FR-station.ini','Florinida FR-streets.ini','Install-FlorinidaFR.ps1',
    'Install-patrol-runtime.ps1','New-FlorinidaFRPackage.ps1','build.ps1','radio.cpp','gps.cpp','patrol.cpp',
    'gps.hpp','patrol.hpp','patrol-audio.hpp','callouts.hpp','mdt.hpp','evidence.hpp','violations.hpp','body-cam.inc','ticket-form.inc','dialogue-menu.inc','hud-menu.inc','field-cards.inc',
    'mdt-menu.inc','radio-face.inc','radio-hotkeys.inc','radio-radial.inc','radial-direction.hpp','radial-input.inc','dispatch-settings.inc','patrol/NOTICE.md','patrol/ViceHook-LICENSE.txt',
    'renderer/LICENSE','renderer/README.md','renderer/build.cmd','renderer/api.h','renderer/bridge.cpp',
    'renderer/handset.rc','renderer/handset.png','renderer/key-lento-seal.png',
    'tests/check-patrol.ps1','tests/check-setup.ps1','tests/check-setup-window.ps1',
    'renderer/imgui/LICENSE.txt','renderer/minhook/LICENSE.txt','renderer/tests/warp_test.cpp')) {
    $sources[$name]=$name
}
# Only source extensions under the build's own source and vendor directories are eligible.
# Local probes, screenshots, runtime logs and image drafts live outside these locations.
foreach($file in Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'tests') -File | Sort-Object Name) {
    if($file.Name -like '*test-lab.inc'){throw "Private test source in tests. Build from a clean checkout."}
    if($file.Extension -in '.cpp','.inc'){$sources["tests/$($file.Name)"]="tests/$($file.Name)"}
}
foreach($dir in 'patrol','renderer/src','renderer/sdk','renderer/imgui','renderer/minhook') {
    foreach($file in Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot $dir) -Recurse -File | Sort-Object FullName) {
        if($file.Name -like '*test-lab.inc'){throw "Private test source in $dir. Build from a clean checkout."}
        if($file.Extension -notin '.c','.cpp','.h','.hpp','.inc'){continue}
        $relative=$file.FullName.Substring($PSScriptRoot.Length+1).Replace('\','/')
        $sources[$relative]=$relative
    }
}
# VIbrant FR companion sources (tests/lighting-menu.inc includes vibrant/preset_pack.hpp): top level only,
# source, headers, import .def files, its build script and the .txt license and upstream notices.
foreach($file in Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'vibrant') -File | Sort-Object Name) {
    if($file.Extension -in '.cpp','.hpp','.def','.txt' -or $file.Name -eq 'build.ps1'){$sources["vibrant/$($file.Name)"]="vibrant/$($file.Name)"}
}
if($IncludeVibrant){
    $asi=Join-Path $PSScriptRoot 'out\VIbrantFR.asi'
    if(!$VibrantSha256){throw 'IncludeVibrant needs -VibrantSha256 from the fresh build.'}
    if(![IO.File]::Exists($asi) -or (Get-FileHash -LiteralPath $asi -Algorithm SHA256).Hash -ne $VibrantSha256){throw 'out\VIbrantFR.asi is missing or not the freshly built file.'}
    $sources['VIbrantFR.asi']='out/VIbrantFR.asi'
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
