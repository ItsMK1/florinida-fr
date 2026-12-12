param()
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$out=Join-Path $root 'out'
$zip=Join-Path $out 'Florinida FR.zip'
$version=[regex]::Match((Get-Content -LiteralPath (Join-Path $root 'README.md') -TotalCount 1),'\d+\.\d+\.\d+$').Value
if(!$version){throw 'Missing README release version.'}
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
[IO.File]::WriteAllText($meta,'[assembly:System.Reflection.AssemblyVersion("'+$version+'.0")]')
$exe=Join-Path $out "FlorinidaFR-Setup-$version-test.1.exe"
& $csc /nologo /target:winexe /platform:x64 /optimize+ /warnaserror+ "/win32icon:$icon" "/out:$exe" "/resource:$zip,release.zip" /reference:System.Windows.Forms.dll /reference:System.Drawing.dll /reference:System.IO.Compression.dll /reference:System.IO.Compression.FileSystem.dll (Join-Path $PSScriptRoot 'Setup.cs') (Join-Path $PSScriptRoot 'SetupWindow.cs') $meta
if($LASTEXITCODE){throw 'Windows installer compilation failed.'}
Get-FileHash -LiteralPath $exe
