<#
.SYNOPSIS
    Builds the Florinida FR VIbrant 0.15.5 companion (out\VIbrantFR.asi) with Zig.
.DESCRIPTION
    The recipe follows the upstream Extras\Build-VIbrant.cmd from VIbrant 0.15.5: import libraries
    from the four .def files, standalone.cpp compiled for x86_64-windows-msvc, and an lld-link DLL
    with no default libraries and DllMain as the entry point. No MSVC is needed.
    The script downloads nothing, deletes nothing and writes only to florinida-fr\out. It never
    copies to the game or touches any game file. Intermediate files go in out\vibrant. The ASI is
    copied to out\VIbrantFR.asi only after the link succeeds.
    -Test builds vibrant\test-fr.cpp as a windows-gnu console program and runs it. The tests are
    hermetic: no game, natives or settings, and the ASI is only read as bytes.
.PARAMETER Zig
    Path to zig.exe, or a command name on PATH (default: zig).
.PARAMETER Test
    Run the hermetic tests after the build.
#>
[CmdletBinding()]
param(
    [string]$Zig = 'zig',
    [switch]$Test
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Invoke-Zig([string[]]$Arguments) {
    & $script:ZigExe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "zig $($Arguments[0]) failed with exit code $LASTEXITCODE" }
}

try {
    $source = $PSScriptRoot
    $root = Split-Path -Parent $source
    $outDir = Join-Path $root 'out'
    $work = Join-Path $outDir 'vibrant'
    $asi = Join-Path $outDir 'VIbrantFR.asi'
    $linked = Join-Path $work 'VIbrantFR.asi'
    $obj = Join-Path $work 'VIbrantFR.obj'
    $implib = Join-Path $work 'VIbrantFR.lib'
    $testExe = Join-Path $work 'test-fr.exe'
    $imports = 'kernel32', 'user32', 'gdi32', 'msvcrt'
    $importLibs = @($imports | ForEach-Object { Join-Path $work "$_.lib" })

    # Stay well inside MAX_PATH (260) for every file the tools write or read.
    $needed = @('standalone.cpp') + @($imports | ForEach-Object { "$_.def" })
    if ($Test) { $needed += 'test-fr.cpp' }
    foreach ($path in @($asi, $linked, $obj, $implib, $testExe) + $importLibs + @($needed | ForEach-Object { Join-Path $source $_ })) {
        if ($path.Length -ge 240) { throw "Path is $($path.Length) characters, too close to the 260 limit: $path" }
    }
    foreach ($file in $needed) {
        if (-not (Test-Path -LiteralPath (Join-Path $source $file) -PathType Leaf)) { throw "Missing source file: $file" }
    }

    $command = Get-Command -Name $Zig -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $command) { throw "Zig not found: '$Zig'. Pass -Zig <path to zig.exe>." }
    $script:ZigExe = $command.Source
    $version = & $script:ZigExe version
    if ($LASTEXITCODE -ne 0) { throw "'$script:ZigExe version' failed" }
    Write-Host "Zig $version ($script:ZigExe)"

    New-Item -ItemType Directory -Force -Path $work | Out-Null

    foreach ($lib in $imports) {
        Invoke-Zig @('lld-link', '/lib', "/def:$(Join-Path $source "$lib.def")", '/machine:x64', "/out:$(Join-Path $work "$lib.lib")")
    }
    Invoke-Zig @('c++', '-target', 'x86_64-windows-msvc', '-c', '-O2', '-fno-stack-protector', '-fno-rtti', '-fno-exceptions',
        '-fms-extensions', '-DWIN64', '-D_WINDOWS', '-std=c++17', '-fconstexpr-steps=4000000',
        (Join-Path $source 'standalone.cpp'), '-o', $obj)
    Invoke-Zig (@('lld-link', '/dll', '/nodefaultlib', '/subsystem:windows', '/entry:DllMain',
        "/out:$linked", "/implib:$implib", $obj) + $importLibs)
    Copy-Item -LiteralPath $linked -Destination $asi -Force
    $hash = (Get-FileHash -LiteralPath $asi -Algorithm SHA256).Hash
    Write-Host "Build successful: $asi"
    Write-Host "SHA-256: $hash"

    if ($Test) {
        Invoke-Zig @('c++', '-target', 'x86_64-windows-gnu', '-O2', '-std=c++17', '-fconstexpr-steps=4000000',
            (Join-Path $source 'test-fr.cpp'), '-o', $testExe)
        & $testExe $asi
        $code = $LASTEXITCODE
        if ($code -ne 0) {
            Write-Host "VIbrant FR tests: FAIL (exit $code)"
            exit 1
        }
        Write-Host 'VIbrant FR tests: PASS'
    }
    exit 0
}
catch {
    Write-Host "Build failed: $($_.Exception.Message)"
    Write-Host 'Do not install an older ASI by mistake. Send this output for debugging.'
    exit 1
}
