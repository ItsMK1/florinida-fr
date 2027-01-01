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
# Every text Setup shows has one line in each language, with the same {0} parts. Lines nobody uses are mistakes too.
$codes='en','fr','es','de','pt','ar'
$source=[IO.File]::ReadAllText((Join-Path $root 'setup/SetupWindow.cs'))
$code=[IO.File]::ReadAllText((Join-Path $root 'setup/Setup.cs'))
$notShown='ar','Segoe UI','Consolas','banner','language','voices','mods','ViceMenu.asi','ViceHook.dll','LARP Frontier','VODKA','0.3.3','0.3.2',
    '[Playtest] Florinida FR ','Florinida-FR-report-','yyyyMMdd-HHmmss','.txt',' (*.txt)|*.txt','ViceHook repaired.','ViceHook repair available.'
$shown=@([regex]::Matches(($source -replace '(?m)//.*$',''),'"((?:[^"\\\r\n]|\\.)*)"') | ForEach-Object {$_.Groups[1].Value} |
    Where-Object {$_ -match '[A-Za-z]{2}' -and $_ -notmatch '^\\u\w{4}\W*$' -and $_ -cnotin $notShown})
$shown+=@([regex]::Matches($code,'(?:ChooseLauncher = |new IOException\()"([^"]+)"') | ForEach-Object {$_.Groups[1].Value})
foreach($script in 'Install-FlorinidaFR.ps1','Install-patrol-runtime.ps1'){
    $shown+=@([regex]::Matches([IO.File]::ReadAllText((Join-Path $root $script)),"throw '([^']+)'") | ForEach-Object {$_.Groups[1].Value})
}
$shown=@($shown | Sort-Object -Unique -CaseSensitive)
if($shown.Count -lt 60){throw "Only $($shown.Count) Setup texts were found in the code."}
$texts=@{}
foreach($name in $codes[1..5]){
    $texts[$name]=New-Object 'Collections.Generic.Dictionary[string,string]'
    $reader=New-Object IO.StreamReader $assembly.GetManifestResourceStream("$name.txt"),([Text.Encoding]::UTF8)
    try{while($null -ne ($line=$reader.ReadLine())){$pair=$line.Split("`t");if($pair.Count -ne 2 -or !$pair[1].Trim()){throw "$name.txt: bad line: $line"};$texts[$name].Add($pair[0],$pair[1])}}finally{$reader.Dispose()}
    foreach($text in $shown){
        if(!$texts[$name].ContainsKey($text)){throw "$name.txt has no line for: $text"}
        $parts=foreach($side in $text,$texts[$name][$text]){([regex]::Matches($side,'\{\d\}') | ForEach-Object Value | Sort-Object) -join ''}
        if($parts[0] -cne $parts[1]){throw "$name.txt lost {0} in: $text"}
    }
    foreach($text in $texts[$name].Keys){if($text -cnotin $shown){throw "$name.txt has a line Setup never shows: $text"}}
}
if($texts['ar'].Values -match '[\uFB50-\uFDFF\uFE70-\uFEFF\u064B-\u0652]'){throw 'Arabic must be plain letters. Windows joins them itself.'}
"PASS: $($shown.Count) Setup texts in five languages."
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
# What the window or dialog shows now: translated, mirrored for Arabic, and not cut off.
function CheckTexts($form,[int]$index,[string]$picture){
    $name=$codes[$index];$arabic=$name -eq 'ar'
    if(($form.RightToLeft -eq 'Yes') -ne $arabic -or $form.RightToLeftLayout -ne $arabic){throw "$name $($picture): wrong reading direction."}
    $all=New-Object Collections.ArrayList
    $walk={param($parent) foreach($child in $parent.Controls){$null=$all.Add($child);& $walk $child}}
    & $walk $form
    foreach($control in @($form)+$all){
        if($index -and $texts[$name].ContainsKey($control.Text) -and $texts[$name][$control.Text] -cne $control.Text){throw "$name $($picture): still English: $($control.Text)"}
        if($control -is [Windows.Forms.Button] -or $control -is [Windows.Forms.CheckBox] -or $control -is [Windows.Forms.Label]){
            $need=if($control -is [Windows.Forms.Button]){$control.GetPreferredSize([Drawing.Size]::Empty)}else{$control.GetPreferredSize((New-Object Drawing.Size $control.Width,0))}
            if($control.Visible -and ($need.Width -gt $control.Width -or $need.Height -gt $control.Height)){throw "$name $($picture): cut off ($need in $($control.Size)): $($control.Text)"}
        }
    }
    $bitmap=New-Object Drawing.Bitmap $form.Width,$form.Height
    try{$form.DrawToBitmap($bitmap,(New-Object Drawing.Rectangle 0,0,$bitmap.Width,$bitmap.Height));$bitmap.Save((Join-Path $qa "$picture-$name.png"))}finally{$bitmap.Dispose()}
}
$timer=New-Object Windows.Forms.Timer
try {
    $languages=$win.Controls | Where-Object {$_.Name -eq 'language'}
    $languages.SelectedIndex=0 # this check reads English, on any Windows
    if($win.Text -cne "Florinida FR Setup $version"){throw "Unexpected public installer title: $($win.Text)"}
    $win.ShowInTaskbar=$false;$win.Opacity=0;$win.Show()
    $folders=$win.Controls | Where-Object {$_ -is [Windows.Forms.ComboBox] -and $_.Name -ne 'language'}
    $voices=$win.Controls | Where-Object {$_.Name -eq 'voices'}
    # Setup may have found a real folder on this PC. The box is ticked only if the voices are installed there.
    $spoken=[bool]$folders.Text -and (Test-Path -LiteralPath (Join-Path $folders.Text 'mods/LeonidaVoices/FFR-CHANGES.md'))
    if($languages.Items.Count -ne 6 -or $languages.SelectedIndex -lt 0 -or $voices.Checked -ne $spoken){throw 'Unexpected language or voice defaults.'}
    "Start folder found: $([bool]$folders.Text), voices there: $spoken"
    $voices.Checked=$false
    # From here on only this test's own folders: a real one left in the list was once updated by the clicks below.
    $folders.Items.Clear();$null=$folders.Items.Add($vodkaRoot);$folders.SelectedIndex=0
    $folders.Text='"C:\Games\LARP"' # Explorer's Copy as path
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
    $voices.Checked=$true
    $folders.Text=$vodkaRoot;$folders.Text=$frontier # the folder's own language comes back with it
    if($languages.SelectedIndex -ne 0){throw 'The installed language was not selected.'}
    $languages.SelectedIndex=5;$voices.Checked=$true
    [Windows.Forms.Application]::DoEvents()
    if($languages.SelectedIndex -ne 5 -or !$voices.Checked){throw 'Turning the window around lost the choices.'}
    if($folders.Text -cne $frontier){throw "Turning the window around changed the folder: $($folders.Text)"}
    (Button $texts['ar']['Update']).PerformClick()
    $done=$texts['ar']['Updated to {0}.'] -f $version
    PumpUntil {$status.Text.StartsWith($done)}
    if(!$status.Text.Contains($texts['ar']['Voices: press F1 in the game to add your Gemini key, then hold B to talk.'])){throw 'Missing Arabic voice guidance.'}
    CheckTexts $win 5 'updated'
    # The result follows the box too.
    $languages.SelectedIndex=0
    [Windows.Forms.Application]::DoEvents()
    if(!$status.Text.StartsWith("Updated to $version. Start LARP Frontier")){throw "The result did not change language: $($status.Text)"}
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
    # Every language: the window, its longest questions and both dialogs. A failed change is explained in the
    # player's language and reported in English.
    $old=Join-Path $mods 'TKFR.dll'
    $refused='Move the old TKFR.dll out of mods, then run the installer again.'
    foreach($log in 'Florinida FR.log','Florinida FR-render.log'){ # long enough for the widest report window
        [IO.File]::WriteAllLines((Join-Path $mods $log),[string[]](1..80 | ForEach-Object {"$log sample $_ " + ('x'*80)}))
    }
    $script:dialogFailure=$null
    $onDialog={
        foreach($dialog in @([Windows.Forms.Application]::OpenForms)){
            if($dialog.Owner -eq $win){
                $timer.Stop()
                try {
                    CheckTexts $dialog $languages.SelectedIndex $script:picture
                    $body=$dialog.Controls | Where-Object {$_ -is [Windows.Forms.TextBoxBase] -and $_.Multiline}
                    if($body.RightToLeft -ne 'No'){throw 'English notes and reports must read left to right.'}
                    if($script:picture -eq 'report' -and !$body.Text.Contains("Last setup result: Install failed. $refused")){throw 'The bug report is not in English.'}
                    $script:dialogFailure=$null
                } catch {$script:dialogFailure=$_.Exception.Message}
                finally {$dialog.Close()}
                break
            }
        }
    }
    $timer.Interval=100;$timer.add_Tick($onDialog)
    foreach($index in 0..5){
        $languages.SelectedIndex=$index
        [Windows.Forms.Application]::DoEvents()
        $say={param($text) if($index){$texts[$codes[$index]][$text]}else{$text}}
        CheckTexts $win $index 'window'
        [IO.File]::WriteAllText($old,'')
        (Button (& $say 'Install')).PerformClick()
        $want=(& $say 'Install failed. {0}') -f (& $say $refused)
        PumpUntil {$status.Text -ceq $want}
        CheckTexts $win $index 'failed'
        # The longest things the message area can say.
        $longest=@($shown | Where-Object {$_ -like 'ViceHook repair available. *' -or $_ -like 'Setup cannot verify*'} | ForEach-Object {(& $say 'Uninstall failed. {0}') -f (& $say $_)})
        $longest+=($shown | Where-Object {$_ -like 'Updated to*' -or $_ -like 'ViceHook 0.9.1 installed*' -or $_ -like 'Enable native mods*' -or $_ -like 'Voices: press*'} | ForEach-Object {(& $say $_) -f $version}) -join ' '
        $longest+=($shown | Where-Object {$_ -like '{0} detected*updating*' -or $_ -like 'Setup will download*unless*' -or $_ -like 'Setup enables trainer*'} | ForEach-Object {(& $say $_) -f 'LARP Frontier'}) -join "`r`n"
        if($longest.Count -ne 4){throw 'The longest messages were not found.'}
        foreach($text in $longest){$status.Text=$text;CheckTexts $win $index 'longest'}
        $status.Text=$want
        foreach($dialog in 'notes','report'){
            $script:picture=$dialog;$script:dialogFailure="$dialog did not open."
            $timer.Start()
            if($dialog -eq 'notes'){[Windows.Forms.IButtonControl].GetMethod('PerformClick').Invoke(($win.Controls | Where-Object {$_ -is [Windows.Forms.LinkLabel]}),@())}
            else{(Button ((& $say ('Create bug report'+[char]0x2026)))).PerformClick()}
            $timer.Stop()
            if($script:dialogFailure){throw $script:dialogFailure}
        }
        [IO.File]::Delete($old)
        [IO.File]::WriteAllText((Join-Path $mods 'Florinida FR.dll'),'')
        $folders.Text=$vodkaRoot;$folders.Text=$qa
        $languages.SelectedIndex=$index
        [Windows.Forms.Application]::DoEvents()
        (Button (& $say 'Uninstall')).PerformClick()
        CheckTexts $win $index 'remove'
        (Button (& $say 'Cancel')).PerformClick()
        [IO.File]::Delete((Join-Path $mods 'Florinida FR.dll'))
        $folders.Text=$vodkaRoot;$folders.Text=$qa
    }
    $timer.Stop();$timer.remove_Tick($onDialog)
    $languages.SelectedIndex=0
    [Windows.Forms.Application]::DoEvents()
    'PASS: window, questions, failures, notes and bug report in six languages.'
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
