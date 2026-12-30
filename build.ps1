param([string]$DispatchBank,
    # Optional: build and test the VIbrant FR companion with this zig.exe, then package that fresh ASI.
    [string]$VibrantZig)
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Install Visual Studio C++ x64 build tools with a Windows SDK.' }
    $env:TKFR_VCVARS = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    New-Item -Type Directory -Force out | Out-Null
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && renderer\build.cmd'
    if ($LASTEXITCODE) { throw 'HUD build failed.' }
    $resources=@()
    foreach($item in @(@(555,'lock'),@(556,'release'))){
        $name='cuffs-'+$item[1]+'.pcm'
        Copy-Item -LiteralPath "assets/audio/$name" -Destination "out/$name" -Force
        $resources+=('{0} RCDATA "{1}"' -f $item[0],$name)
    }
    $id=560
    foreach($name in 'siren-wail.wav','siren-sweep.wav','siren-alt-sweep.wav','siren-warning.wav','siren-airhorn.wav'){ # sirenBox::Clip order
        Copy-Item -LiteralPath "assets/audio/$name" -Destination "out/$name" -Force
        $resources+=('{0} RCDATA "{1}"' -f $id++,$name)
    }
    $id=570
    foreach($code in 'fr','es','de','pt','ar'){ # language::list order
        Copy-Item -LiteralPath "assets/languages/$code.txt" -Destination "out/language-$code.txt" -Force
        $resources+=('{0} RCDATA "language-{1}.txt"' -f $id++,$code)
    }
    # The repository's public bank is embedded by default. -DispatchBank still overrides it.
    $defaultBank='assets/audio/Florinida FR.dispatch'
    if(!$DispatchBank -and [IO.File]::Exists((Join-Path $PSScriptRoot $defaultBank))){$DispatchBank=$defaultBank}
    if($DispatchBank){
        Write-Host "Embedding dispatcher bank $([IO.Path]::GetFileName($DispatchBank))"
        Copy-Item -LiteralPath $DispatchBank -Destination 'out/dispatch.bin' -Force
        $resources+='554 RCDATA "dispatch.bin"'
    }
    Set-Content -LiteralPath 'out/dispatch.rc' -Encoding ASCII -Value $resources
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cd out && rc /nologo dispatch.rc'
    if($LASTEXITCODE){throw 'Could not embed audio.'}
    $resource=' out\dispatch.res'
    cmd /d /c ('call "%TKFR_VCVARS%" >nul && cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT /DUNICODE /D_UNICODE /LD radio.cpp gps.cpp patrol.cpp /Foout\ /link /Brepro /OUT:"out\Florinida FR.dll" user32.lib gdi32.lib xinput9_1_0.lib'+$resource)
    if ($LASTEXITCODE) { throw 'C++ build failed.' }
    # Catch paths introduced by compiler diagnostics before creating a release.
    $byteText=[Text.Encoding]::GetEncoding(28591)
    foreach($binary in 'out\Florinida FR.dll','out\FlorinidaHud.renderer') {
        $image=$byteText.GetString([IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $binary)))
        foreach($root in $PSScriptRoot,[Environment]::GetFolderPath('UserProfile')) {
            if(!$root){continue}
            foreach($encoding in [Text.Encoding]::UTF8,[Text.Encoding]::Unicode) {
                $needle=$byteText.GetString($encoding.GetBytes($root))
                if($image.IndexOf($needle,[StringComparison]::OrdinalIgnoreCase) -ge 0){throw "Local build path embedded in $binary."}
            }
        }
    }
    $package=@{}
    if($VibrantZig){
        $pwsh=Get-Command pwsh -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
        if(!$pwsh){throw 'PowerShell 7 (pwsh) is needed to build the VIbrant FR companion.'}
        $asi=Join-Path $PSScriptRoot 'out\VIbrantFR.asi'
        $started=[DateTime]::UtcNow
        & $pwsh.Source -NoProfile -NonInteractive -File (Join-Path $PSScriptRoot 'vibrant\build.ps1') -Zig $VibrantZig -Test
        if($LASTEXITCODE){throw 'VIbrant FR build or tests failed.'}
        # Never package a stale ASI: it must have been written by this run.
        if(![IO.File]::Exists($asi) -or [IO.File]::GetLastWriteTimeUtc($asi) -lt $started.AddSeconds(-2)){throw 'out\VIbrantFR.asi was not freshly built.'}
        $package=@{IncludeVibrant=$true;VibrantSha256=(Get-FileHash -LiteralPath $asi -Algorithm SHA256).Hash}
    }
    & (Join-Path $PSScriptRoot 'New-FlorinidaFRPackage.ps1') @package
    & (Join-Path $PSScriptRoot 'setup/build.ps1')
} finally { Pop-Location }


