# Run with Windows PowerShell 5.1 -STA to exercise the shipped WinForms button handlers.
param([Parameter(Mandatory)][string]$ReferenceMods,[string]$VodkaReferenceMods,
    [string]$ViceHookReleases,[switch]$TestRepairDownload)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Windows.Forms,System.Drawing,System.Web
$root=Split-Path $PSScriptRoot -Parent
$version=(Get-Content -LiteralPath (Join-Path $root 'README.md') -TotalCount 1) -replace '^# Florinida FR ',''
$exe=(Resolve-Path -LiteralPath (Join-Path $root "out/FlorinidaFR-Setup-$version.exe")).Path
$qa=(New-Item -ItemType Directory -Path (Join-Path $root ('out/setup-ui-'+[guid]::NewGuid().ToString('N')))).FullName
$mods=(New-Item -ItemType Directory -Path (Join-Path $qa 'mods')).FullName
[IO.File]::WriteAllText((Join-Path $qa 'series-s.cmd'),'')
Copy-Item -LiteralPath (Join-Path $ReferenceMods 'ViceHook.dll') -Destination $mods
$vodkaRoot=(New-Item -ItemType Directory -Path (Join-Path $qa 'Second launcher')).FullName
[IO.File]::WriteAllText((Join-Path $vodkaRoot 'vodka.exe'),'')
$vodkaMods=(New-Item -ItemType Directory -Path (Join-Path $vodkaRoot 'mods')).FullName
$frontier=(New-Item -ItemType Directory -Path (Join-Path $qa 'Frontier')).FullName
$null=New-Item -ItemType Directory -Path (Join-Path $frontier 'bin')
foreach($marker in 'launcher.cmd','series-x.cmd','bin/larp.exe','bin/launch.ps1','bin/launcher.ps1','bin/tracks.ps1'){
    [IO.File]::WriteAllText((Join-Path $frontier $marker),'')
}
if(!$VodkaReferenceMods){$VodkaReferenceMods=$ReferenceMods}
$pref=Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Florinida FR/larp-folder.txt'
$before=if([IO.File]::Exists($pref)){[IO.File]::ReadAllText($pref)}
$assembly=[Reflection.Assembly]::LoadFrom($exe)
# Full package: the optional VIbrant FR companion is embedded and a fresh install offers ViceHook 0.15.0.
# Core-only: no companion and the original 0.3.x guidance.
Add-Type -AssemblyName System.IO.Compression
$payloadZip=[IO.Compression.ZipArchive]::new($assembly.GetManifestResourceStream('release.zip'),[IO.Compression.ZipArchiveMode]::Read)
try{
    $companionEntry=$payloadZip.GetEntry('VIbrantFR.asi')
    $companionHash=$null
    if($companionEntry){
        $companionStream=$companionEntry.Open()
        try{$companionHash=(Get-FileHash -InputStream $companionStream -Algorithm SHA256).Hash}finally{$companionStream.Dispose()}
    }
}finally{$payloadZip.Dispose()}
$larpHookText=if($companionHash){'0.15.0'}else{'0.3.2'}
$vodkaHookText=if($companionHash){'0.15.0'}else{'0.3.3'}
function CheckCompanion([string]$Folder){
    $installed=Join-Path $Folder 'VIbrantFR.asi'
    if($companionHash){
        if(![IO.File]::Exists($installed) -or (Get-FileHash -LiteralPath $installed).Hash -ne $companionHash){throw 'VIbrant FR companion missing or different.'}
    }elseif([IO.File]::Exists($installed)){throw 'Core-only setup installed a VIbrant FR companion.'}
}
[Windows.Forms.Application]::EnableVisualStyles()
$openDraft=[Action[string]]{param($url) $script:openedDraft=$url}
$ctor=$assembly.GetType('SetupWindow').GetConstructor([Reflection.BindingFlags]'Instance,NonPublic',$null,[Type[]]@([Action[string]]),$null)
$win=$ctor.Invoke([object[]]@($openDraft))
function Button($name){$win.Controls | Where-Object {$_ -is [Windows.Forms.Button] -and $_.Text -like $name}}
function PumpUntil([scriptblock]$check) {
    $until=[datetime]::UtcNow.AddSeconds(25)
    do{[Windows.Forms.Application]::DoEvents();if(&$check){return};Start-Sleep -Milliseconds 30}while([datetime]::UtcNow -lt $until)
    throw "Window did not reach expected state. $($status.Text)"
}
$timer=New-Object Windows.Forms.Timer
try {
    if($win.Text -cne "Florinida FR Setup $version"){throw "Unexpected public installer title: $($win.Text)"}
    $win.ShowInTaskbar=$false;$win.Opacity=0;$win.Show()
    $folders=$win.Controls | Where-Object {$_ -is [Windows.Forms.ComboBox] -and $_.AccessibleName -ne 'Language'}
    $languages=$win.Controls | Where-Object {$_.AccessibleName -eq 'Language'}
    $voices=$win.Controls | Where-Object {$_.AccessibleName -eq 'AI voices'}
    $folders.Text='"C:\Games\LARP"' # Explorer's Copy as path
    if($languages.Items.Count -ne 6 -or $languages.SelectedIndex -lt 0 -or $voices.Checked){throw 'Unexpected language or voice defaults.'}
    $status=$win.Controls | Where-Object {$_.AccessibleRole -eq 'StatusBar'}
    $folders.Text=$frontier
    if(!(Button 'Install').Enabled -or !$status.Text.Contains('LARP Frontier detected') -or !$status.Text.Contains($larpHookText)){throw 'Missing Frontier setup guidance.'}
    if([IO.File]::Exists((Join-Path $frontier 'env.ini'))){throw 'Selecting a Frontier folder changed its settings.'}
    $frontierMods=Join-Path $frontier 'mods'
    $null=New-Item -ItemType Directory -Path $frontierMods
    Copy-Item -LiteralPath (Join-Path $ReferenceMods 'ViceHook.dll') -Destination $frontierMods
    (Button 'Install').PerformClick()
    PumpUntil {$status.Text.StartsWith('Installed ')}
    CheckCompanion $frontierMods
    if([IO.Directory]::Exists((Join-Path $frontierMods 'LeonidaVoices'))){throw 'Voices were installed without being asked for.'}
    $frontierEnv=Join-Path $frontier 'env.ini'
    if(!$status.Text.Contains('LARP Frontier') -or [IO.File]::ReadAllText($frontierEnv).Trim() -cne 'LARP_TRAINER=1'){throw 'Frontier GUI did not enable trainer input.'}
    $languages.SelectedIndex=5;$voices.Checked=$true
    (Button 'Update').PerformClick()
    PumpUntil {$status.Text.StartsWith('Updated ')}
    if([IO.File]::ReadAllText((Join-Path $frontierMods 'Florinida FR.ini')) -notmatch '(?m)^Language=ar\s*$' -or
        ![IO.File]::Exists((Join-Path $frontierMods 'LeonidaVoices.asi'))){throw 'The window did not save the language or add the voices.'}
    if([IO.File]::ReadAllText($frontierEnv).Trim() -cne 'LARP_TRAINER=1'){throw 'Frontier update duplicated trainer input.'}
    (Button 'Uninstall').PerformClick();(Button 'Confirm').PerformClick()
    PumpUntil {$status.Text.StartsWith('Uninstalled.')}
    if([IO.File]::Exists((Join-Path $frontierMods 'VIbrantFR.asi'))){throw 'Uninstall left the VIbrant FR companion.'}
    'GUI Frontier detection, install, automatic trainer input, update and removal passed.'
    $folders.Text=$vodkaRoot
    if(!(Button 'Install').Enabled -or !$status.Text.Contains('VODKA detected') -or !$status.Text.Contains($vodkaHookText)){throw 'Missing fresh VODKA setup guidance.'}
    Copy-Item -LiteralPath (Join-Path $VodkaReferenceMods 'ViceHook.dll') -Destination $vodkaMods
    $folders.Text=$qa
    if(!$status.Text.Contains('LARP detected')){throw 'Missing LARP setup guidance.'}
    $folders.Text=$vodkaRoot
    if(!$status.Text.Contains('keep your existing ViceHook')){throw 'Wrong VODKA runtime guidance.'}
    (Button 'Install').PerformClick()
    PumpUntil {$status.Text.StartsWith('Installed ')}
    if(!$status.Text.Contains('VODKA') -or !$status.Text.Contains('native mods')){throw 'Missing VODKA startup guidance.'}
    foreach($name in 'Florinida FR.dll','FlorinidaHud.renderer'){
        if((Get-FileHash -LiteralPath (Join-Path $vodkaMods $name)).Hash -ne (Get-FileHash -LiteralPath (Join-Path "$root/out" $name)).Hash){throw "Unexpected VODKA $name."}
    }
    CheckCompanion $vodkaMods
    (Button 'Update').PerformClick()
    PumpUntil {$status.Text.StartsWith('Updated ')}
    if(!$status.Text.Contains('VODKA')){throw 'Wrong post-update instructions for VODKA.'}
    if($ViceHookReleases){
        $hook=Join-Path $vodkaMods 'ViceHook.dll'
        $original=(Get-FileHash -LiteralPath $hook).Hash
        Copy-Item -LiteralPath (Join-Path $ViceHookReleases '0.9.0/bin/ViceMenu.asi') -Destination $vodkaMods
        (Button 'Update').PerformClick()
        PumpUntil {$status.Text.StartsWith('ViceHook repair available.')}
        if(!(Button 'Repair').Enabled -or !(Button 'Cancel').Visible){throw 'Missing Repair or Cancel action.'}
        (Button 'Cancel').PerformClick()
        if(!(Button 'Update').Enabled -or (Get-FileHash -LiteralPath $hook).Hash -ne $original){throw 'Cancelled repair changed the runtime.'}
        'GUI ViceMenu mismatch and repair cancellation passed.'
        if($TestRepairDownload){
            (Button 'Update').PerformClick()
            PumpUntil {$status.Text.StartsWith('ViceHook repair available.')}
            (Button 'Repair').PerformClick()
            PumpUntil {$status.Text.StartsWith('Updated ')}
            $backup=@(Get-ChildItem -LiteralPath $vodkaMods -Filter 'ViceHook.dll.*.bak' -File)
            if($backup.Count -ne 1 -or (Get-FileHash -LiteralPath $backup[0].FullName).Hash -ne $original -or
                !$status.Text.Contains('ViceHook 0.9.1 installed') -or
                (Get-FileHash -LiteralPath $hook).Hash -ne (Get-FileHash -LiteralPath (Join-Path $ViceHookReleases '0.9.1/bin/ViceHook.dll')).Hash){
                throw 'GUI repair did not download the verified runtime and back up the existing one.'
            }
            'GUI ViceHook repair, official download and backup passed.'
        }
    }
    (Button 'Uninstall').PerformClick();(Button 'Confirm').PerformClick()
    PumpUntil {$status.Text.StartsWith('Uninstalled.')}
    if([IO.File]::Exists((Join-Path $vodkaMods 'Florinida FR.dll'))){throw 'VODKA GUI uninstall failed.'}
    'GUI VODKA install, update and removal passed.'
    $folders.Text=$qa
    if(!(Button 'Install').Enabled -or (Button 'Update').Enabled){throw 'Wrong fresh-install actions.'}
    $banner=$win.Controls | Where-Object {$_ -is [Windows.Forms.PictureBox]}
    if(!$banner.Image -or $banner.Image.Width -ne 2172){throw 'Banner missing.'}
    $bitmap=New-Object Drawing.Bitmap $win.Width,$win.Height
    try{$win.DrawToBitmap($bitmap,(New-Object Drawing.Rectangle 0,0,$bitmap.Width,$bitmap.Height));$bitmap.Save((Join-Path $qa 'setup-window.png'))}finally{$bitmap.Dispose()}
    $link=$win.Controls | Where-Object {$_ -is [Windows.Forms.LinkLabel]}
    if(!$link -or $link.Text -cne "Release notes for $version"){throw 'Missing release notes link.'}
    $script:notesFailure='Release notes did not open.'
    $timer.Interval=100
    $onNotes={
        foreach($dialog in @([Windows.Forms.Application]::OpenForms)){
            if($dialog.Owner -eq $win){
                $timer.Stop()
                try {
                    $body=$dialog.Controls | Where-Object {$_.AccessibleName -eq 'Release notes'}
                    if(!$body.ReadOnly -or !$body.Text.Contains($version)){throw 'Missing release version in packaged notes.'}
                    $script:notesFailure=$null
                } catch {$script:notesFailure=$_.Exception.Message}
                finally {$dialog.Close()}
                break
            }
        }
    }
    $timer.add_Tick($onNotes);$timer.Start()
    [Windows.Forms.IButtonControl].GetMethod('PerformClick').Invoke($link,@())
    $timer.Stop();$timer.remove_Tick($onNotes)
    if($script:notesFailure){throw $script:notesFailure}
    'GUI release notes passed.'
    (Button 'Install').PerformClick()
    PumpUntil {$status.Text.StartsWith('Installed ')}
    'GUI install passed.'
    $plugin=Join-Path $mods 'Florinida FR.dll'
    [IO.File]::WriteAllText($plugin,'old GUI test fixture')
    (Button 'Update').PerformClick()
    PumpUntil {$status.Text.StartsWith('Updated ')}
    $sha=[Security.Cryptography.SHA256]::Create()
    try {
        $installed=[BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($plugin)))
        $expected=[BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes((Join-Path $root 'out/Florinida FR.dll'))))
        if($installed -ne $expected){throw 'UI update payload mismatch.'}
    } finally {$sha.Dispose()}
    'GUI update passed.'
    foreach($log in 'Florinida FR.log','Florinida FR-render.log'){
        [IO.File]::WriteAllLines((Join-Path $mods $log),[string[]](1..80 | ForEach-Object {"$log sample $_ " + ('x'*80)}))
    }
    $editedTitle="Test + & # $([char]0x00e9)"
    $editedReport="First line &labels=fake%23`r`nSecond line $([char]0x2605)"
    $script:previewFailure=$null
    $timer.Interval=100
    $onReport={
        foreach($dialog in @([Windows.Forms.Application]::OpenForms)){
            if($dialog.Text -eq 'Review bug report'){
                $timer.Stop()
                try {
                    $details=$dialog.Controls | Where-Object {$_.AccessibleName -eq 'Report'}
                    $subject=$dialog.Controls | Where-Object {$_.AccessibleName -eq 'GitHub issue title'}
                    $actions=($dialog.Controls | Where-Object {$_ -is [Windows.Forms.FlowLayoutPanel]}).Controls
                    $submit=$actions | Where-Object Text -eq 'Submit to GitHub'
                    if(!$submit.Enabled -or !$details.Text.Contains("$version verified") -or !$details.Text.Contains('FR-render.log sample 80') -or !$details.Text.Contains('FR.log sample 80')){throw 'Initial draft missing recent diagnostics or disabled.'}
                    $subject.Text=''
                    if($submit.Enabled){throw 'Blank title enabled submission.'}
                    $subject.Text=$editedTitle
                    $details.Text='x'*4100
                    if($submit.Enabled){throw 'Oversized edits were silently accepted.'}
                    $details.Text=$editedReport
                    $submit.PerformClick()
                } catch {$script:previewFailure=$_.Exception.Message}
                finally {$dialog.Close()}
                break
            }
        }
    }
    $timer.add_Tick($onReport);$timer.Start()
    (Button 'Create bug report*').PerformClick()
    $timer.Stop();$timer.remove_Tick($onReport)
    if($script:previewFailure){throw $script:previewFailure}
    $uri=[uri]$script:openedDraft
    $query=[System.Web.HttpUtility]::ParseQueryString($uri.Query)
    if($uri.GetLeftPart([UriPartial]::Path) -cne 'https://github.com/ItsMK1/florinida-fr/issues/new' -or
       $query.Count -ne 3 -or $query['template'] -cne 'playtest.yml' -or
       $query['title'] -cne $editedTitle -or $query['report'] -cne $editedReport){throw 'GitHub draft did not preserve reviewed fields.'}
    'GUI diagnostic preview and GitHub draft passed.'
    (Button 'Uninstall').PerformClick();(Button 'Cancel').PerformClick()
    if(!(Test-Path -LiteralPath $plugin)){throw 'Cancelled uninstall removed plugin.'}
    (Button 'Uninstall').PerformClick();(Button 'Confirm').PerformClick()
    PumpUntil {$status.Text.StartsWith('Uninstalled.')}
    if([IO.File]::Exists($plugin) -or !(Button 'Install').Enabled){throw 'GUI uninstall failed.'}
    "PASS: branded window, install, update, editable diagnostic preview and confirmed uninstall. Screenshot: $qa"
}finally{
    $timer.Dispose();$win.Close();$win.Dispose()
    if([IO.File]::Exists($pref) -and [IO.File]::ReadAllText($pref) -in @($qa,$vodkaRoot,$frontier)){
        if($null -eq $before){[IO.File]::Delete($pref)}else{[IO.File]::WriteAllText($pref,$before)}
    }
}
