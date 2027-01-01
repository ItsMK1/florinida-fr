param([string]$LarpFolder,[string]$VodkaFolder,[string]$DispatchBank)
$ErrorActionPreference='Stop'
$targets=[ordered]@{}
if($LarpFolder){$targets['LARP']=(Resolve-Path -LiteralPath $LarpFolder).Path}
if($VodkaFolder){$targets['VODKA']=(Resolve-Path -LiteralPath $VodkaFolder).Path}
if(!$targets.Count){throw 'Supply -LarpFolder or -VodkaFolder, or both.'}
$root=Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    # Same default as build.ps1, so the embedded bank is checked whenever one is built in.
    if(!$DispatchBank -and [IO.File]::Exists((Join-Path $root 'assets\audio\Florinida FR.dispatch'))){
        $DispatchBank='assets\audio\Florinida FR.dispatch'
    }
    & .\build.ps1 -DispatchBank $DispatchBank
    # 0.8.0: 'radial' renders the action wheel through the real FlorinidaRadial export.
    foreach($mode in 'early','photo','photo-bgra','photo-r10','photo-fp16','bar','bar-bgra','bar-r10','bar-fp16','radial','screen','points','dash'){
        & .\out\hud-test.exe $mode
        if($LASTEXITCODE){throw "HUD $mode check failed ($LASTEXITCODE)."}
    }
    $out=New-Item 'out\patrol-test' -ItemType Directory -Force
    $code=(Get-Content -Raw 'patrol\natives.hpp','patrol.cpp','patrol\priority-scenes.inc','patrol\incident-actors.inc','patrol\vehicle-pursuit.inc','patrol\shop-bag.inc','patrol\shop-doors.inc','patrol\medical-scene.inc','patrol\responders.inc','patrol\recovery.inc','patrol\casualty-query.hpp','patrol\dialogue.inc','patrol\pickup.inc','patrol\traffic-stop.inc','patrol\traffic-spots.inc','patrol\driver-awareness.inc','patrol\fleet-service.inc','patrol\field-actions.inc','patrol\mdc-screen.inc','patrol\ticket.inc','patrol\evidence.inc') -join ' '
    # DriverAwareness passes these street-furniture models as arguments to the object lookup.
    $code=$code -replace '(?s)static constexpr uint64_t signals\[\]=\{[^}]*\};',''
    # 0.7.0 Test #4: emergency-spill.inc is retired (vanilla illumination); only the stock siren cycle is scanned.
    $code+=' '+(Get-Content -Raw 'patrol\staged-siren.inc')
    if((Test-Path 'patrol\emergency-spill.inc') -and (Get-Content -Raw 'patrol\emergency-spill.inc')){throw 'Retired emergency spill source is not empty.'}
    if((Get-Content -Raw 'patrol.cpp','radio.cpp') -match 'emergency-spill|EmergencySpill|FlorinidaLampMask|FlorinidaBar'){throw 'Retired emergency spill wiring remains.'}
    # 0.7.0 Test #6: FR never draws a Talk cue, native Cuff needs FrozenPrompt, and the startup marker names this candidate.
    if((Get-Content -Raw 'hud-menu.inc') -match 'L"Talk"|L"H"'){throw 'FR Talk overlay is drawn again.'}
    if((Get-Content -Raw 'patrol\focus-actions.inc') -notmatch '\(CuffPrompt\|FrozenPrompt\)\)==\(CuffPrompt\|FrozenPrompt\)\)add\(Action::Cuff\)'){throw 'Native Cuff row is not gated on a freeze.'}
    # The startup marker identifies the release.
    if((Get-Content -Raw 'radio.cpp') -notmatch 'record\("Florinida FR 1\.1\.0 test 9 / OFF DUTY / D3D12 menu"\)'){throw 'Stale startup marker.'}
    # 0.7.0 Test #7 native Talk trial: only XML-listed groups: 54E757F4 with 7C4E820A, then B45525E9 with F0D89AC9.
    if((Get-Content -Raw 'patrol\focus-actions.inc') -notmatch 'talkDefinitions\[\]=\{0x54E757F4u,0xB45525E9u\},talkKeys\[\]=\{0x7C4E820Au,0xF0D89AC9u\}'){throw 'Native Talk slot is not the verified 54E757F4/7C4E820A.'}
    # 0.7.0 Test #8: the Talk row (drawn on R in Test 7) is offered again for the person H would talk to.
    if((Get-Content -Raw 'patrol.cpp') -notmatch 'focusActions\.poll\(worldTarget,choices,generation,tick,promptLabel::set,talkRow\)'){throw 'Native Talk row is not offered.'}
    $code+=' '+(Get-Content -Raw 'patrol\world-interaction.inc','patrol\focus-actions.inc','patrol\native-custody.inc','patrol\frozen-subjects.inc')
    $code+=' '+((Get-Content -Raw 'patrol\transport-kit.inc') -replace 'static constexpr uint64_t (?:model|guard)=0x[0-9a-f]{16}ull;','')
    $code+=' '+(Get-Content -Raw 'patrol\cuff-prop.inc','patrol\station-icons.inc')
    $code+=' '+(Get-Content -Raw 'patrol\officer-calm.inc','patrol\station-doors.inc','patrol\siren-box.inc')
    # 1.1.0: street life, the partner and the longer calls.
    $code+=' '+(Get-Content -Raw 'patrol\bad-drivers.inc','patrol\road-survey.inc','patrol\game-events.inc','patrol\partner.inc','patrol\scene-stories.inc','patrol\scene-watch.inc','patrol\ride-talk.inc')
    # 0.7.0 Test #1: running tackle (IS_PED_RUNNING, IS_PED_SPRINTING are new here).
    $code+=' '+(Get-Content -Raw 'patrol\tackle.inc')
    $code+=' '+(Get-Content -Raw 'patrol\gas-service.inc','patrol\patrol-intel.inc')
    $code+=' '+(Get-Content -Raw 'patrol\jason-locker.inc')
    $code+=' '+(Get-Content -Raw 'patrol\duty-profile.inc')
    $code+=' '+(Get-Content -Raw 'patrol\market-crew.inc')
    # 0.7.0 Test #1: draw/holster and handheld radio/MDT visuals are compiled again.
    $code+=' '+(Get-Content -Raw 'patrol\locker-visual.inc','patrol\gear-visual.inc')
    # 0.7.0 Test #1: the pursuit roadblock is compiled again. Its two prop keys are models.
    $code+=' '+(Get-Content -Raw 'patrol\roadblock.inc')
    # 0.8.0 K9 (DutchxArms K9 Patrol port): every native is checked; the dog model key is not a native.
    # The k9-ops bikes[] array holds bike model keys (riding checks), not natives; only that array is dropped.
    $code+=' '+((Get-Content -Raw 'patrol\k9.inc','patrol\k9-ops.inc') -replace '(?i)0x9358e3a84add3c63ull','' -replace '(?s)constexpr uint64_t bikes\[\]\{[^}]*\};','')
    $code=$code -replace 'static constexpr uint64_t stripModel=0x4cbac5c3f119eda8ull;',''
    $code=$code -replace 'static constexpr uint64_t barrierModel=0xf10876d7d991343bull;',''
    if($code -match '(?i)0x(?:4cbac5c3f119eda8|f10876d7d991343b)'){throw 'Unexpected roadblock prop model declaration.'}
    $code=$code -replace 'static constexpr uint64_t cuffsModel=0x920224233e69e206ull;',''
    # Prop model keys (Asset-list-names.csv), not native function IDs.
    # 0.7.0 Test #4: the MDT uses the stock tablet scenario, which owns its prop; no tablet model.
    $code=$code -replace 'static constexpr uint64_t walkieModel=0x811a343152ca7cafull;',''
    # 0.7.0 Test #5: the scenario's own tablet models, matched to release that carried prop only.
    $code=$code -replace 'static constexpr uint64_t tablet01a=0x159136a21a7045fcull,tablet02a=0x9ddfed0f1218e5feull,tabletScreen=0xe4edbf3d6edf1ec4ull;',''
    if($code -match '(?i)0x(?:811a343152ca7caf|159136a21a7045fc|9ddfed0f1218e5fe|e4edbf3d6edf1ec4)'){throw 'Unexpected handheld prop model declaration.'}
    $code=$code -replace 'static constexpr uint64_t frontModel=0x6a4fe27d79dd3e99ull;',''
    # 0.8.2: the ticket pad, the phone, and the two cars whose laptop screens are measured.
    $code=$code -replace 'static constexpr uint64_t padModels\[\]\{[^}]+\};','' -replace 'static constexpr uint64_t phoneModel=0xfb17b352b1f20cb8ull;',''
    $code=$code -replace 'static constexpr uint64_t bagModel=0x2ae19e0e982fd945ull;','' -replace 'static constexpr uint64_t laptopModels\[\]\{[^}]+\};','' -replace 'static constexpr uint64_t (?:testerModel|printerModel)=0x[0-9a-f]{16}ull;',''
    $code=$code -replace '\{0x(?:e72c86983fef4c16|bf0a70c52349c98f|1226efafee3cce80|090032e09079f6fe|006fb8715d528cae|1e4c5b339626c217|0969e976d376e60b|ab8a9425d879b1c4)ull,\{0x','{{0x'
    $nativeCode=$code -replace '(?s)constexpr uint64_t models\[\]\{[^}]+\};',''
    $nativeCode=$nativeCode -replace '(?s)static constexpr Spec types\[\]\{.*?\n\s*\};',''
    $nativeCode=$nativeCode -replace 'static constexpr uint64_t model=0xcc8b2ec5037e818dull;',''
    $nativeCode=$nativeCode -replace 'static constexpr uint64_t bananaModel=0x97007209bc5b542bull;',''
    # Recovery assets are model keys, not native function IDs. Match only the model declarations.
    $nativeCode=$nativeCode -replace 'static constexpr uint64_t (?:wrecker|coronerVan|operatorModel)=0x[0-9a-f]{16}ull;',''
    if($nativeCode -match 'static constexpr uint64_t (?:wrecker|coronerVan|operatorModel)\s*='){throw 'Unexpected recovery model declaration.'}
    $ids=[regex]::Matches($nativeCode,'(?i)0x([0-9a-f]{16})') | ForEach-Object {$_.Groups[1].Value} | Sort-Object -Unique
    [IO.File]::WriteAllLines((Join-Path $out 'ids.txt'),[string[]]$ids)
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cl /nologo /std:c++17 /EHsc /DUNICODE /D_UNICODE tests\patrol_runtime.cpp /Foout\patrol-test\ /Feout\patrol-test\runtime.exe'
    if($LASTEXITCODE){throw 'Could not build runtime check.'}
    $payloadHash=(Get-FileHash -LiteralPath '.\out\Florinida FR.dll').Hash
    foreach($kind in $targets.Keys){
        $install=$targets[$kind]
        $image=Join-Path $install 'cache\images\larp-image-b99f876b74d4a77f.dll'
        if(!(Test-Path -LiteralPath $image)){throw "Missing supported cached image in $install"}
        $sandbox=Join-Path $out.FullName $kind
        New-Item -ItemType Directory -Force -Path $sandbox|Out-Null
        $plugin=Join-Path $sandbox 'Florinida FR.dll'
        Copy-Item -LiteralPath (Join-Path $install 'mods\ViceHook.dll'),'.\out\Florinida FR.dll','.\out\FlorinidaHud.renderer','.\Florinida FR-station.ini' -Destination $sandbox -Force
        if((Get-FileHash -LiteralPath $plugin).Hash -ne $payloadHash){throw 'Changed plugin under test'}
        # Only the harness has the launcher name. Never execute the launcher or enter the game.
        $probe=Join-Path $sandbox ($kind.ToLowerInvariant()+'.exe')
        Copy-Item -LiteralPath (Join-Path $out 'runtime.exe') -Destination $probe -Force
        & $probe $image (Join-Path $sandbox 'ViceHook.dll') (Join-Path $out 'ids.txt') $plugin ($kind.ToLowerInvariant())
        if($LASTEXITCODE){throw "$kind runtime integration check failed ($LASTEXITCODE)."}
        $mode=Get-Content -LiteralPath (Join-Path $sandbox 'Florinida FR.log') | Select-String 'Input / (LARP|VODKA) /' | Select-Object -Last 1
        if(!$mode -or $mode.Line -notlike "*Input / $kind /*"){throw "Plugin did not select $kind."}
        # Needs a sound device on this PC. The simulations use a stand-in, so only this shows that the real recordings load.
        $log=Get-Content -Raw -LiteralPath (Join-Path $sandbox 'Florinida FR.log') # earlier runs are in it too
        if($log.Substring([Math]::Max(0,$log.LastIndexOf('/ OFF DUTY / D3D12 menu'))).Contains('Siren box / extra tones unavailable')){throw "Siren recordings did not load on $kind."}
        Write-Host "$kind confirmed for $payloadHash"
    }
    $env:TKFR_CHECK_IMAGE=$image
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cl /nologo /W4 /WX /std:c++17 /EHsc /DUNICODE /D_UNICODE tests\custody.cpp gps.cpp /Foout\patrol-test\ /Feout\patrol-test\custody.exe user32.lib /link /stack:16777216 && cl /nologo /W4 /WX /std:c++17 /EHsc /DUNICODE /D_UNICODE tests\confirm.cpp gps.cpp patrol.cpp /Foout\patrol-test\ /Feout\patrol-test\confirm.exe user32.lib gdi32.lib && out\patrol-test\confirm.exe'
    if($LASTEXITCODE){throw "Patrol simulation or input check failed ($LASTEXITCODE)."}
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cl /nologo /W4 /WX /std:c++17 /EHsc /utf-8 tests\language.cpp /Foout\patrol-test\ /Feout\patrol-test\language.exe user32.lib && out\patrol-test\language.exe'
    if($LASTEXITCODE){throw "Language check failed ($LASTEXITCODE)."}
    foreach($name in 'larp','vodka','vodka-continued'){
        $kind=$name -replace '-continued$'
        $probe=Join-Path $out "$name.exe"
        Copy-Item -LiteralPath (Join-Path $out 'confirm.exe') -Destination $probe -Force
        & $probe $kind
        if($LASTEXITCODE){throw "Duty menu check failed for $name ($LASTEXITCODE)."}
    }
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cl /nologo /W4 /WX /std:c++17 /EHsc /DUNICODE /D_UNICODE /Tptests\recovery.inc gps.cpp /Foout\patrol-test\ /Feout\patrol-test\recovery.exe user32.lib && out\patrol-test\recovery.exe && cl /nologo /W4 /WX /std:c++17 /EHsc /DUNICODE /D_UNICODE tests\radio-audio.cpp /Foout\patrol-test\ /Feout\patrol-test\audio.exe && out\patrol-test\audio.exe'
    if($LASTEXITCODE){throw "Recovery or audio check failed ($LASTEXITCODE)."}
    if($DispatchBank){
        & .\out\patrol-test\audio.exe --bank
        if($LASTEXITCODE){throw "Embedded dispatcher check failed ($LASTEXITCODE)."}
    }
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cl /nologo /std:c++17 /W4 /WX /EHsc /DUNICODE /D_UNICODE tests\gps_delivery.cpp /Foout\patrol-test\ /Feout\patrol-test\gps_delivery.exe user32.lib && out\patrol-test\gps_delivery.exe "%TKFR_CHECK_IMAGE%"'
    if($LASTEXITCODE){throw "GPS delivery check failed ($LASTEXITCODE)."}
    foreach($caption in 'larp','larp | larp 40 fps 25.0 ms/frame 1234 draws/frame','Americas | larp 40 fps'){
        & '.\out\patrol-test\gps_delivery.exe' $image $caption
        if($LASTEXITCODE){throw "GPS delivery failed for $caption ($LASTEXITCODE)."}
    }
    # Last: its known failures must not keep the checks above from running.
    & .\out\patrol-test\custody.exe
    if($LASTEXITCODE){throw "Patrol simulation failed ($LASTEXITCODE)."}
} finally {Pop-Location}

