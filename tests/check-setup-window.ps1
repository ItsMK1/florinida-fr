# Run with Windows PowerShell 5.1 -STA to exercise the shipped WinForms button handlers.
param([Parameter(Mandatory)][string]$ReferenceMods)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Windows.Forms,System.Drawing
$root=Split-Path $PSScriptRoot -Parent
$version=[regex]::Match((Get-Content -LiteralPath (Join-Path $root 'README.md') -TotalCount 1),'\d+\.\d+\.\d+$').Value
$exe=(Resolve-Path -LiteralPath (Join-Path $root "out/FlorinidaFR-Setup-$version.exe")).Path
$qa=(New-Item -ItemType Directory -Path (Join-Path $root ('out/setup-ui-'+[guid]::NewGuid().ToString('N')))).FullName
$mods=(New-Item -ItemType Directory -Path (Join-Path $qa 'mods')).FullName
[IO.File]::WriteAllText((Join-Path $qa 'series-s.cmd'),'')
Copy-Item -LiteralPath (Join-Path $ReferenceMods 'ViceHook.dll') -Destination $mods
$pref=Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Florinida FR/larp-folder.txt'
$before=if([IO.File]::Exists($pref)){[IO.File]::ReadAllText($pref)}
$assembly=[Reflection.Assembly]::LoadFrom($exe)
[Windows.Forms.Application]::EnableVisualStyles()
$win=[Activator]::CreateInstance($assembly.GetType('SetupWindow'),$true)
function Button($name){$win.Controls | Where-Object {$_ -is [Windows.Forms.Button] -and $_.Text -like $name}}
function PumpUntil([scriptblock]$check) {
    $until=[datetime]::UtcNow.AddSeconds(25)
    do{[Windows.Forms.Application]::DoEvents();if(&$check){return};Start-Sleep -Milliseconds 30}while([datetime]::UtcNow -lt $until)
    throw "Window did not reach expected state. $($status.Text)"
}
$timer=New-Object Windows.Forms.Timer
try {
    $win.ShowInTaskbar=$false;$win.Opacity=0;$win.Show()
    $folders=$win.Controls | Where-Object {$_ -is [Windows.Forms.ComboBox]}
    $status=$win.Controls | Where-Object {$_.AccessibleRole -eq 'StatusBar'}
    $folders.Text=$qa
    if(!(Button 'Install').Enabled -or (Button 'Update').Enabled){throw 'Wrong fresh-install actions.'}
    $banner=$win.Controls | Where-Object {$_ -is [Windows.Forms.PictureBox]}
    if(!$banner.Image -or $banner.Image.Width -ne 2172){throw 'Banner missing.'}
    $bitmap=New-Object Drawing.Bitmap $win.Width,$win.Height
    try{$win.DrawToBitmap($bitmap,(New-Object Drawing.Rectangle 0,0,$bitmap.Width,$bitmap.Height));$bitmap.Save((Join-Path $qa 'setup-window.png'))}finally{$bitmap.Dispose()}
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
    $script:sawReport=$false
    $timer.Interval=100
    $onReport={
        foreach($dialog in @([Windows.Forms.Application]::OpenForms)){
            if($dialog.Text -eq 'Review bug report'){
                $details=$dialog.Controls | Where-Object {$_ -is [Windows.Forms.TextBox]}
                $script:sawReport=$details.Text.Contains("$version verified")
                $dialog.Close();break
            }
        }
    }
    $timer.add_Tick($onReport);$timer.Start()
    (Button 'Create bug report*').PerformClick()
    $timer.Stop();$timer.remove_Tick($onReport)
    if(!$script:sawReport){throw 'Report preview missing the installed build.'}
    'GUI diagnostic preview passed.'
    (Button 'Uninstall').PerformClick();(Button 'Cancel').PerformClick()
    if(!(Test-Path -LiteralPath $plugin)){throw 'Cancelled uninstall removed plugin.'}
    (Button 'Uninstall').PerformClick();(Button 'Confirm').PerformClick()
    PumpUntil {$status.Text.StartsWith('Uninstalled.')}
    if([IO.File]::Exists($plugin) -or !(Button 'Install').Enabled){throw 'GUI uninstall failed.'}
    "PASS: branded window, install, update, editable diagnostic preview and confirmed uninstall. Screenshot: $qa"
}finally{
    $timer.Dispose();$win.Close();$win.Dispose()
    if([IO.File]::Exists($pref) -and [IO.File]::ReadAllText($pref) -eq $qa){
        if($null -eq $before){[IO.File]::Delete($pref)}else{[IO.File]::WriteAllText($pref,$before)}
    }
}
