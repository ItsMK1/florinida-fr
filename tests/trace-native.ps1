param(
    [ValidateSet('Custody','Shop','Flight','All','Stop','Summary','Timeline')]
    [string]$Mode='Summary',
    [string]$Profile=(Join-Path $PSScriptRoot '..\out\test10\trace-profile')
)
$ErrorActionPreference='Stop'
$mods=(Resolve-Path -LiteralPath (Join-Path $Profile 'mods')).Path
$trace=Join-Path $mods 'ViceTrace.log'
$run=Join-Path $mods 'ViceConsole.run'
$offsetFile=Join-Path $Profile 'Florinida-Trace.offset'
$groups=[ordered]@{
    Custody=@('TASK_HANDS_UP','UPDATE_TASK_HANDS_UP_DURATION','TASK_ARREST_PED','CUFF_PED',
        'UNCUFF_PED','SET_ENABLE_HANDCUFFS','TASK_FOLLOW_TO_OFFSET_OF_ENTITY',
        'TASK_CARRIABLE','_GET_OPTIMAL_CARRY_CONFIG','_REQUEST_CARRIABLE_CONFIG','DETACH_CARRIABLE_ENTITY')
    Shop=@('TASK_START_SCENARIO*','_TASK_START_SCENARIO*','TASK_USE_SCENARIO_POINT',
        'TASK_ENTER_ANIM_SCENE','REQUEST_ANIM_DICT','TASK_TURN_PED_TO_FACE_ENTITY',
        'TASK_USE_NEAREST_SCENARIO*','_GET_SCENARIO_POINT_TYPE','_GET_SCENARIO_POINT_TYPE_PED_IS_USING',
        'CREATE_NEW_SCRIPTED_CONVERSATION','ADD_PED_TO_CONVERSATION','STOP_SCRIPTED_CONVERSATION','TASK_REACT')
    Flight=@('TASK_FLEE*','TASK_VEHICLE_MISSION*','TASK_VEHICLE_CHASE','SET_DRIVER_ABILITY',
        'SET_DRIVER_AGGRESSIVENESS','SET_DRIVE_TASK_CRUISE_SPEED','SET_DRIVE_TASK_MAX_CRUISE_SPEED',
        'SET_DRIVE_TASK_DRIVING_STYLE','SET_TASK_VEHICLE_CHASE*','SET_PED_FLEE_ATTRIBUTES','ADD_FLEE_TARGET_PED',
        # Compare the driver's settings with any scripted destination or waypoint path.
        'SET_DRIVER_RACING_MODIFIER','SET_VEHICLE_IS_RACING','TASK_VEHICLE_DRIVE_TO*',
        '_TASK_VEHICLE_DRIVE_TO*','TASK_VEHICLE_FOLLOW','REQUEST_WAYPOINT_RECORDING',
        'TASK_FOLLOW_WAYPOINT_RECORDING_ADVANCED','VEHICLE_WAYPOINT_PLAYBACK_OVERRIDE_SPEED')
}
if($Mode -in 'Summary','Timeline'){
    if(!(Test-Path -LiteralPath $trace)){throw 'No ViceTrace.log in this profile.'}
    # ViceHook appends to the same file across sessions. Skip older calls.
    $offset=if(Test-Path -LiteralPath $offsetFile){[long](Get-Content -LiteralPath $offsetFile -First 1)}else{0L}
    $file=[IO.File]::Open($trace,'Open','Read','ReadWrite')
    try {
        if($offset -gt $file.Length){throw 'Trace was truncated. Arm a fresh capture.'}
        $file.Position=$offset
        $reader=[IO.StreamReader]::new($file)
        try {$lines=$reader.ReadToEnd() -split '\r?\n'} finally {$reader.Dispose()}
    } finally {$file.Dispose()}
    $calls=@(foreach($line in $lines){
        if($line -match '^\[\d\d:\d\d:\d\d\.\d{3}\] thread (-?\d+)\s+(\w+)\('){
            [pscustomobject]@{Native=$Matches[2];Thread=$Matches[1];Line=$line}
        }
    })
    if(!$calls.Count){Write-Warning 'No script calls captured. Trace setup lines are not evidence.';return}
    if($Mode -eq 'Timeline'){
        # Preserve the raw timestamps and argument order across script threads.
        $calls | ForEach-Object { $_.Line }
        return
    }
    $calls | Group-Object Native,Thread | ForEach-Object {
        [pscustomobject]@{Native=$_.Group[0].Native;Thread=$_.Group[0].Thread;Logged=$_.Count;Last=$_.Group[-1].Line}
    }
    return
}
if(!(Test-Path -LiteralPath (Join-Path $mods 'ViceHook.dll'))){throw 'Missing ViceHook.'}
$marker='# Florinida FR native QA'
if((Test-Path -LiteralPath $run) -and (Get-Content -LiteralPath $run -First 1) -ne $marker){
    throw 'An unrelated ViceConsole.run already exists. Left it unchanged.'
}
if($Mode -ne 'Stop'){
    $offset=if(Test-Path -LiteralPath $trace){(Get-Item -LiteralPath $trace).Length}else{0L}
    Set-Content -LiteralPath $offsetFile -Value $offset -Encoding ASCII
}
$commands=@($marker,'untrace')
foreach($group in $groups.Keys){
    if($Mode -eq 'All' -or $Mode -eq $group){
        foreach($pattern in $groups[$group]){$commands+="trace $pattern"}
    }
}
# The file watcher should only see a complete command set.
$temp=Join-Path $mods ([guid]::NewGuid().ToString('N')+'.pending')
[IO.File]::WriteAllLines($temp,[string[]]$commands,[Text.Encoding]::ASCII)
if(Test-Path -LiteralPath $run){[IO.File]::Replace($temp,$run,($temp+'.previous'));Remove-Item -LiteralPath ($temp+'.previous')}
else{[IO.File]::Move($temp,$run)}
Write-Host "Requested $Mode. Check ViceConsole.log for accepted filters and ViceTrace.log for game script calls."
