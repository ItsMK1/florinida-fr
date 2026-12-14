param([Parameter(Mandatory)][string]$LarpFolder)
$ErrorActionPreference='Stop'
$install=(Resolve-Path -LiteralPath $LarpFolder).Path
$root=Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    & .\build.ps1
    foreach($mode in 'early','photo','photo-bgra','photo-r10','photo-fp16','bar','bar-bgra','bar-r10','bar-fp16'){
        & .\out\hud-test.exe $mode
        if($LASTEXITCODE){throw "HUD $mode check failed ($LASTEXITCODE)."}
    }
    $out=New-Item 'out\patrol-test' -ItemType Directory -Force
    $image=Join-Path $install 'cache\images\larp-image-b99f876b74d4a77f.dll'
    if (!(Test-Path -LiteralPath $image)) {throw 'The supported LARP cached image is required.'}
    Copy-Item -LiteralPath (Join-Path $install 'mods\ViceHook.dll'),'.\out\Florinida FR.dll','.\out\FlorinidaHud.renderer','.\Florinida FR-station.ini' -Destination $out -Force
    $code=(Get-Content -Raw 'patrol\natives.hpp','patrol.cpp','patrol\priority-scenes.inc','patrol\incident-actors.inc','patrol\vehicle-pursuit.inc','patrol\shop-bag.inc','patrol\shop-doors.inc','patrol\medical-scene.inc','patrol\responders.inc','patrol\recovery.inc','patrol\casualty-query.hpp','patrol\dialogue.inc','patrol\pickup.inc','patrol\traffic-stop.inc','patrol\fleet-service.inc','patrol\field-actions.inc') -join ' '
    $code+=' '+(Get-Content -Raw 'patrol\staged-siren.inc','patrol\emergency-spill.inc')
    $code+=' '+(Get-Content -Raw 'patrol\world-interaction.inc','patrol\focus-actions.inc','patrol\native-custody.inc','patrol\frozen-subjects.inc')
    $code+=' '+((Get-Content -Raw 'patrol\transport-kit.inc') -replace 'static constexpr uint64_t (?:model|guard)=0x[0-9a-f]{16}ull;','')
    $code+=' '+(Get-Content -Raw 'patrol\cuff-prop.inc')
    $code=$code -replace 'static constexpr uint64_t cuffsModel=0x920224233e69e206ull;',''
    $code=$code -replace 'static constexpr uint64_t frontModel=0x6a4fe27d79dd3e99ull;',''
    $nativeCode=$code -replace '(?s)constexpr uint64_t models\[\]\{[^}]+\};',''
    $nativeCode=$nativeCode -replace '(?s)static constexpr Spec types\[\]\{.*?\n\s*\};',''
    $nativeCode=$nativeCode -replace 'static constexpr uint64_t model=0xcc8b2ec5037e818dull;',''
    $nativeCode=$nativeCode -replace 'static constexpr uint64_t bananaModel=0x97007209bc5b542bull;',''
    # Recovery assets are model keys, not native function IDs. Match only the model declarations.
    $nativeCode=$nativeCode -replace 'static constexpr uint64_t (?:wrecker|coronerVan|operatorModel)=0x[0-9a-f]{16}ull;',''
    if($nativeCode -match 'static constexpr uint64_t (?:wrecker|coronerVan|operatorModel)\s*='){throw 'Unexpected recovery model declaration.'}
    $ids=[regex]::Matches($nativeCode,'(?i)0x([0-9a-f]{16})') | ForEach-Object {$_.Groups[1].Value} | Sort-Object -Unique
    [IO.File]::WriteAllLines((Join-Path $out 'ids.txt'),[string[]]$ids)
    $env:TKFR_CHECK_IMAGE=$image
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cl /nologo /std:c++17 /EHsc /DUNICODE /D_UNICODE tests\patrol_runtime.cpp /Foout\patrol-test\ /Feout\patrol-test\runtime.exe && out\patrol-test\runtime.exe "%TKFR_CHECK_IMAGE%" "out\patrol-test\ViceHook.dll" "out\patrol-test\ids.txt" "out\patrol-test\Florinida FR.dll"'
    if($LASTEXITCODE){throw "Runtime integration check failed ($LASTEXITCODE)."}
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cl /nologo /W4 /WX /std:c++17 /EHsc /DUNICODE /D_UNICODE tests\custody.cpp gps.cpp /Foout\patrol-test\ /Feout\patrol-test\custody.exe user32.lib && out\patrol-test\custody.exe && cl /nologo /W4 /WX /std:c++17 /EHsc /DUNICODE /D_UNICODE tests\confirm.cpp gps.cpp patrol.cpp /Foout\patrol-test\ /Feout\patrol-test\confirm.exe user32.lib gdi32.lib && out\patrol-test\confirm.exe'
    if($LASTEXITCODE){throw "Patrol simulation or input check failed ($LASTEXITCODE)."}
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cl /nologo /W4 /WX /std:c++17 /EHsc /DUNICODE /D_UNICODE /Tptests\recovery.inc gps.cpp /Foout\patrol-test\ /Feout\patrol-test\recovery.exe user32.lib && out\patrol-test\recovery.exe && cl /nologo /W4 /WX /std:c++17 /EHsc /DUNICODE /D_UNICODE tests\radio-audio.cpp /Foout\patrol-test\ /Feout\patrol-test\audio.exe && out\patrol-test\audio.exe'
    if($LASTEXITCODE){throw "Recovery or audio check failed ($LASTEXITCODE)."}
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cl /nologo /std:c++17 /W4 /WX /EHsc /DUNICODE /D_UNICODE tests\gps_delivery.cpp /Foout\patrol-test\ /Feout\patrol-test\gps_delivery.exe user32.lib && out\patrol-test\gps_delivery.exe "%TKFR_CHECK_IMAGE%"'
    if($LASTEXITCODE){throw "GPS delivery check failed ($LASTEXITCODE)."}
} finally {Pop-Location}

