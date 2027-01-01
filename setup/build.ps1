param()
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$out=Join-Path $root 'out'
$zip=Join-Path $out 'Florinida FR.zip'
$version=[regex]::Match((Get-Content -LiteralPath (Join-Path $root 'README.md') -TotalCount 1),'^# Florinida FR (\d+\.\d+\.\d+(?:\.\d+)?)$').Groups[1].Value
if(!$version){throw 'Missing README release version.'}
# The setup project can also be built on its own. Never put a new version
# on an old payload left by a previous build.
Add-Type -AssemblyName System.IO.Compression.FileSystem
$payload=[IO.Compression.ZipFile]::OpenRead($zip)
try {
    foreach($name in 'README.md','RELEASE-NOTES.md','Florinida FR.dll','FlorinidaHud.renderer',
        'Florinida FR.ini','Florinida FR-station.ini','Florinida FR-streets.ini','Install-FlorinidaFR.ps1','Install-patrol-runtime.ps1',
        'setup/Setup.cs','setup/SetupWindow.cs','setup/build.ps1','assets/languages/setup/fr.txt','assets/languages/setup/es.txt','assets/languages/setup/de.txt','assets/languages/setup/pt.txt','assets/languages/setup/ar.txt','patrol/menu-input.hpp','renderer/handset.rc','renderer/handset.png','renderer/key-lento-seal.png'){
        $entry=$payload.GetEntry($name)
        if(!$entry){throw "Missing $name in the installer payload. Run the full build.ps1."}
        $source=if($name -in 'Florinida FR.dll','FlorinidaHud.renderer'){Join-Path $out $name}else{Join-Path $root $name}
        $stream=$entry.Open()
        try{$actual=(Get-FileHash -Algorithm SHA256 -InputStream $stream).Hash}finally{$stream.Dispose()}
        if($actual -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $source).Hash){
            throw "Stale $name in the installer payload. Run the full build.ps1."
        }
    }
    # Optional VIbrant FR companion (full package only): must match the freshly built out\VIbrantFR.asi.
    $companion=$payload.GetEntry('VIbrantFR.asi')
    if($companion){
        $built=Join-Path $out 'VIbrantFR.asi'
        $stream=$companion.Open()
        try{$actual=(Get-FileHash -Algorithm SHA256 -InputStream $stream).Hash}finally{$stream.Dispose()}
        if(![IO.File]::Exists($built) -or $actual -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $built).Hash){
            throw 'Stale VIbrantFR.asi in the installer payload. Run the full build.ps1 with -VibrantZig.'
        }
    }
} finally {$payload.Dispose()}
$csc=Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
if(!(Test-Path -LiteralPath $csc)){throw 'Windows .NET Framework 4.x x64 compiler is required.'}
$icon=Join-Path $out 'Florinida-FR.ico'
Add-Type -AssemblyName System.Drawing
$source=[Drawing.Image]::FromFile((Join-Path $root 'assets/branding/florinida-fr-logo.png'))
try {
    $sizes=@(16,32,48,64,128,256)
    $images=@(foreach($size in $sizes){
        $scaled=New-Object Drawing.Bitmap $size,$size
        $graphics=[Drawing.Graphics]::FromImage($scaled)
        $memory=New-Object IO.MemoryStream
        try {
            $graphics.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $graphics.DrawImage($source,0,0,$size,$size)
            $scaled.Save($memory,[Drawing.Imaging.ImageFormat]::Png)
            ,$memory.ToArray()
        } finally {$memory.Dispose();$graphics.Dispose();$scaled.Dispose()}
    })
    $writer=New-Object IO.BinaryWriter ([IO.File]::Create($icon))
    try{
        $writer.Write([uint16]0);$writer.Write([uint16]1);$writer.Write([uint16]$sizes.Count)
        $offset=6+16*$sizes.Count
        for($i=0;$i -lt $sizes.Count;$i++){
            $dim=[byte]($sizes[$i]%256)
            $writer.Write($dim);$writer.Write($dim);$writer.Write([uint16]0);$writer.Write([uint16]1);$writer.Write([uint16]32)
            $writer.Write([int]$images[$i].Length);$writer.Write([int]$offset);$offset+=$images[$i].Length
        }
        foreach($bytes in $images){$writer.Write([byte[]]$bytes)}
    }finally{$writer.Dispose()}
} finally {$source.Dispose()}
$meta=Join-Path $out 'SetupVersion.cs'
[IO.File]::WriteAllText($meta,'[assembly:System.Reflection.AssemblyVersion("'+$version+'")]')
$texts=foreach($code in 'fr','es','de','pt','ar'){"/resource:$(Join-Path $root "assets/languages/setup/$code.txt"),$code.txt"}
$exe=Join-Path $out "FlorinidaFR-Setup-$version.exe"
& $csc /nologo /target:winexe /platform:x64 /optimize+ /warnaserror+ "/win32icon:$icon" "/out:$exe" "/resource:$zip,release.zip" $texts /reference:System.Windows.Forms.dll /reference:System.Drawing.dll /reference:System.IO.Compression.dll /reference:System.IO.Compression.FileSystem.dll (Join-Path $PSScriptRoot 'Setup.cs') (Join-Path $PSScriptRoot 'SetupWindow.cs') $meta
if($LASTEXITCODE){throw 'Windows installer compilation failed.'}
Get-FileHash -LiteralPath $exe
