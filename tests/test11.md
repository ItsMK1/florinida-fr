# Florinida FR 0.1.2-dev · Series X Test 11

This is an offline-tested candidate. Start it with `out\test11\Start-Test11.ps1` from the isolated pursuit checkout. It accepts the known Test 10, 10c or 11 DLL, backs up the previous build on replacement and starts the existing Series X test profile with ViceHook tracing. The game stays closed during offline checks.

The launcher verifies the local 2.25-second alarm recording and passes its location to this process only. Launching directly without that environment variable or an explicit `[Audio]` setting for `BusinessAlarmWav` falls back to the original alarm. No recording ships with the DLL.

## Live test order

| Test | Expected result and evidence to collect |
| --- | --- |
| Freeze an ordinary pedestrian, then a shop suspect | Let the full hands-up entry play. Wait 12 seconds. Watch for resets, lowered arms or walking away. The guard uses task 97 and both hands relative to the head. It allows 5.6 seconds for entry and at most two retries. |
| Cuff from beside the subject | Watch both actors through the handoff. Task 12 and both arrest checks protect the animation. Escort stays unavailable until cuffs are confirmed. A direct cuff fallback can run after 6.5 seconds if the paired task is inactive. Note the custody log entry identifying which path ran. |
| Approach a 24/7 alarm | Walk around the shop, turn the camera, walk outside 90 m, return and close the call. Listen for a single loop, correct left and right, distance fade and silence after resolution. The source starts at the business and moves to a fixed interior point when available. |
| Watch the robbery before entering | Look for a runner approaching or facing the clerk, the clerk raising hands and the lookout facing the approach. Check flight, surrender and dropped loot after contact. The banana roll stays at 10% per assignment. Missing interior geometry or a failed clerk spawn can limit the setup. |
| Call two patrol cars during flight | Both should pursue the suspect driver, even after the five-second marker disappears. Drive away from the suspect and check whether units stay with them. After a bail-out, watch the approach on foot. If the road lookup fails, units must avoid parking at the old curb. |
| Escort and move an injured subject separately | Walk a standing prisoner to a door. For an injured living prisoner, wait for pickup before seating, cancel once and repeat. Check for misplaced actors or attachment after release. Record whether a lift, carry or drag is visible. |
| Run Stolen Buffalo and a traffic-stop pursuit | Try a clear stretch, a tight turn, a stationary queue and a car one lane over. Record duration and first collision. The driver uses native escape mode 8 with speed based on handling. The clear-road opening request can reach 40 m/s and can rise past it. A close queue can reduce the request to 2.5 m/s. Progressively restore speed after hazards. A disabled or boxed-in driver can leave the vehicle. |
| Check the Montagne and EMS | Check roof bar, markings and colour at spawn and after driving. Watch ambulance lights in motion, while stopped with audio muted and after departure. |

## What the library establishes

Series X 1.0.2.1 script guards support tasks 97, 12, 55, 203 and 227. Script 80b5a349 at 01c449 supplies the injured carry argument order for configuration e6e49fba. This is a carry candidate. A paired dragging animation remains unconfirmed. Walking escorts use native follow. The older attachment path remains available for transport crews or missing carry support.

The selected recording is 0f4ca07f. Playback uses a local stereo mixer with camera-relative pan and distance attenuation. Native event playback, room acoustics and separate bank or ATM callouts remain outside this build. The shop encounter coordinates native tasks within the FR callout.

Montagne preset 38332f67 includes the police livery and roof bar. If readback fails, the code tries b6213fb3 and checks individual equipment. Ambulance configuration 3 supplies the sticker and equipment reference. Script 73e0c081 supplies the lamp command order. Actual paint and light rendering require the game.

## Diagnostics

Keep the time, location, call name and what the actors did. Check `mods\Florinida FR.log`, `mods\ViceConsole.log` and `mods\ViceTrace.log` in the test profile. Run `tests\trace-native.ps1 -Profile 'out\Series X' -Mode Timeline` from this checkout for the last capture. ViceHook script traces and FR's own task logs cover different sources. A resolved identifier or simulated task cannot prove an animation played.
