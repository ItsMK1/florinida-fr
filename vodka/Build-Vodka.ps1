#requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Main','Test','Test16','Test17','Test18','Test19','Test20','Test21','Test22','Test23','Test24')][string]$Channel,
    [Parameter(Mandatory)][string]$BuildRoot,
    [Parameter(Mandatory)][string]$Vodka
)
$ErrorActionPreference='Stop'
$workspace=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$Vodka=(Resolve-Path -LiteralPath $Vodka).Path
& (Join-Path $PSScriptRoot 'check-session.ps1')
$src=if($Channel -eq 'Main'){'florinida-fr'}else{'Florinida FR Pursuit Test'}
$commit=(Import-PowerShellDataFile -LiteralPath (Join-Path $PSScriptRoot 'Builds.psd1'))[$Channel]
if($commit -notmatch '^[0-9a-f]{40}$'){throw "Missing revision for $Channel"}
$dest=Join-Path ([IO.Path]::GetFullPath($BuildRoot,$PWD.Path)) $Channel
New-Item -Type Directory -Path $dest | Out-Null
$archive="$dest.tar"
git -C (Join-Path $workspace $src) archive --format=tar -o $archive $commit
if($LASTEXITCODE){throw 'Source export failed.'}
tar -xf $archive -C $dest
if($LASTEXITCODE){throw 'Source extraction failed.'}
Copy-Item -LiteralPath "$PSScriptRoot\vodka-input.hpp","$PSScriptRoot\check-input.cpp" -Destination $dest
function Replace-Once([string]$Path,[string]$From,[string]$To,[string]$Until=''){
    $path=Join-Path $dest $Path
    $s=[IO.File]::ReadAllText($path)
    $start=$s.IndexOf($From,[StringComparison]::Ordinal)
    if($start -lt 0 -or $start -ne $s.LastIndexOf($From,[StringComparison]::Ordinal)){throw "Unexpected $Path marker $From"}
    $end=$start+$From.Length
    if($Until){$end=$s.IndexOf($Until,$end,[StringComparison]::Ordinal)}
    if($end -lt 0){throw "Missing $Until"}
    [IO.File]::WriteAllText($path,($s.Substring(0,$start)+$To+$s.Substring($end)))
}
$nl=[Environment]::NewLine
Replace-Once radio.cpp '#include <Xinput.h>' '#include "vodka-input.hpp"'
Replace-Once radio.cpp '// The v1 menu_share' "using MenuPage=frvodka::MenuPage;$nl" 'static MenuPage* page;'
Replace-Once radio.cpp 'static MenuPage* findPage() {' "static MenuPage* findPage() { return &frvodka::localPage; }$nl" 'static void releaseHold()'
Replace-Once radio.cpp 'D3D12 menu");' 'D3D12 menu / Vodka 0.7.0");'
Replace-Once patrol.cpp '#include "patrol.hpp"' ('#include "patrol.hpp"'+$nl+'#include "vodka-input.hpp"')
Replace-Once patrol.cpp 'wanted.update(duty);' "frvodka::tick();$nl            wanted.update(duty);"
Replace-Once gps.cpp 'return caption==L"Americas" ||' 'return caption==L"larp" || caption.find(L"larp | larp ")==0 || caption.find(L"Americas | larp ")==0 || caption==L"Americas" ||'
Replace-Once tests\gps_delivery.cpp 'Americas | LarpCity v1.2.4 40 fps' 'larp | larp 40 fps'
Replace-Once tests\patrol_runtime.cpp 'ViceHook 0.3.2' 'ViceHook 0.3.3'
# Keep the normal renderer, compiler, binary checks and offline QA. No public package/installer.
Replace-Once build.ps1 '    & (Join-Path $PSScriptRoot ''New-FlorinidaFRPackage.ps1'')' '' '} finally { Pop-Location }'
$env:FR_TEST_MUTED_AUDIO='1'
$env:FLORINIDA_TEST15_ALARM=Join-Path $workspace 'Florinida Research Library\Lab\bench\sound-links\alarm-compare\277dbd000_0f4ca07f.wav'
Push-Location $dest
try{
    & .\tests\check-patrol.ps1 -LarpFolder $Vodka
    cmd /d /c 'call "%TKFR_VCVARS%" >nul && cl /nologo /W4 /WX /std:c++17 /EHsc check-input.cpp /Foout\ /Feout\check-input.exe && out\check-input.exe'
    if($LASTEXITCODE){throw "Input QA failed ($LASTEXITCODE)"}
    $commit | Set-Content out\verified-commit.txt
    Get-FileHash 'out\Florinida FR.dll','out\FlorinidaHud.renderer'
}finally{Pop-Location}
