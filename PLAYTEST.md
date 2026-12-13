# Florinida FR 0.1.2 Test • Series X

Start with [Test 24](tests/test24.md). Include the startup line, which identifies the exact build, in any report.

## Earlier playtest notes • Test 10

Local test build on `test/pursuit-driving`. The game stayed closed for staging. Earlier capture attempts ended during loading, before any gameplay calls were recorded. The Test 8 crash remains open.

## Test 10 in order

1. **Freeze** a standing civilian. Watch both hands for five seconds. Repeat on a shop accomplice. A request alone does not confirm the pose. Look for `both hands observed raised`, `hand pose unavailable` or a retry in the patrol log.
2. **Cuff** from beside the subject. Record whether the officer and subject animate together. Check for `paired arrest active` and the subsequent cuff result. Direct cuff fallback is a separate result.
3. **Escort / drag subject** around a corner, stop, resume, and request pickup. The officer should wait at the car if the prisoner falls behind. A standing subject uses native follow and wrist targeting. A downed subject still uses the attachment fallback. The final seat transfer still uses direct placement.
4. **24/7**. Approach slowly in a car. With the store interior loaded, look for the clerk and both suspects before entry. Approach on foot. Check the bag, runner at the door, and accomplice reaction. The scene combines individual tasks. The alarm still uses the existing generated sound.
5. **Stolen Buffalo and traffic-stop flight**. Note first collision time, whether the driver stays in motion and what happens after exiting the car. Compare the vehicle mission, fleeing flag and speed in the patrol log. A stationary runner can receive two retries when the native flee task is inactive.

## Capture and interpretation

The local launcher `out\test10\Start-Test10.ps1` checks the build hash. Use `-StageOnly` for offline staging. A normal launch arms all groups by default. Use `-TraceMode Stop` to run without tracing. The isolated profile has no XYZ script.

From the test checkout, use `./tests/trace-native.ps1 -Profile './out/Series X' -Mode Summary` to summarize calls logged since arming. During play, replace Summary with Custody, Shop, Flight or All to start a fresh sample, or Stop to end it. The script's default profile without -Profile is the separate ViceHook-only capture sandbox.

For a reference run, stay **off duty** from startup or use the ViceHook-only sandbox. Note the local time at the start of each encounter. Let an NPC interact with the clerk first. A player arrest can reveal a different sequence from an NPC arrest. During the green Elegy challenge, compare the approach, the race and the finish with a separate NPC police pursuit. Look for the same driver's settings alongside destination and waypoint calls. A route specific to one race cannot establish general pursuit behavior.

Use `-Mode Timeline` with the same profile to read logged calls in order with timestamps and arguments. These are distinct samples. ViceHook can omit repeats and cap the number of samples. Run Summary or Timeline before rearming if you want to keep the current window.

- `mods/ViceConsole.log` shows which trace commands were accepted.
- `mods/ViceTrace.log` records distinct calls from game scripts. ViceHook filters its own calls. A missing entry cannot rule out engine AI. See [ViceHook 0.3.2 tracer](https://github.com/0x000NULL/vicehook/blob/v0.3.2/src/trace.cpp).
- `mods/Florinida FR.log` records mod requests and observed results. A sampled scenario type identifies what was active at the sample time. Confirm timing, actor and action before reusing it.

## Test 8 feedback, 12 December

**Crash still open.** The 24/7 call ended in the same invalid read as the earlier Shots Fired crash. Both traces show LARP game image offset `+0x62569d`, reading `0x15`. Test 8 last recorded alternating EMS eligibility messages. No stack frame identifies the triggering action. Both submitted clips show the chase, including the overturned car. Neither shows the final application crash.

The Lowline was black and the kit rejected paint. Police equipment on the Montagne still needs confirmation. A pickup timed out after cuff confirmation. Flatbed dispatch rejected a parking lot. EMS did not visibly treat or depart, the light bar was dark, and the store encounter looked idle. Radar, vehicle search, ownership records and coroner collection passed the reported checks.

## Test 9 checks in the isolated profile

These need live verification. Retain the time and the last action for any crash.

1. **Station** — Leave the parked cars in place. Request both models. Distinguish a station vehicle from a fresh spawn by the radio message. Check body color, markings, light bar and roof after driving away. A factory-only finish can still be unverified. A genuinely blocked bay must stay clear.
2. **Pursuits** — Compare the stolen Buffalo and a fleeing traffic stop. Watch the first turn into a parking lot and the next stretch of open road. Record duration, cause of the first collision and whether the driver exits after a rollover.
3. **Custody** — Freeze a stationary subject and a running one. Check raised hands before cuffing. Request pickup from inside a parking lot. Confirm the unit parks, walks to the prisoner, seats them and delivers them.
4. **Recovery** — With the radio closed, approach the hood or trunk of an empty vehicle. Check the game interaction and Num 9 independently. Check normal F entry at an unlocked door. Repeat with an overturned empty Buffalo. Verify flatbed arrival, clear winch path, loading and departure. Num 9 in the patrol driver seat should still toggle radar.
5. **EMS** — Check visible lights and siren en route, then treatment and departure for a patient on foot and two living injured occupants. A blocked route should leave the patient unconfirmed and return the crew to their unit.
6. **Crash isolation** — On separate fresh runs try Shots Fired and the 24/7. Check that the runner moves when only one robber can be seen, and note bag visibility. Approach a downed incident actor without targeting first. Within six metres automatic field searches pause for this diagnostic build. Explicit targeting and the radio remain available. Repeat after a service call. The shop tone is still synthesized.

## Previous test notes

## Test 7 feedback, 12 December

The marked Lowline left the motor pool with dark bodywork behind blue police lettering. The log reported “Stock white paint unconfirmed.” It did not identify the rejected paint or the moment it changed. No other Test 7 outcomes have been reported.

## Test 8 retest order

1. At Key Lento, issue a Lowline. Check both doors in daylight immediately, after five seconds and after driving away. Look for a white body, legible blue markings, roof bar and matching wheels. Repeat with the Montagne.
2. Check clearance when a vehicle is parked just beyond the front or rear of the pad. A blocked position should produce a message before a second vehicle appears.
3. Paint a car navy in the workshop and check that it stays navy. Toggle scanner hardware, then check Num 9 with the radio closed. The hardware and ALPR power switches are independent.
4. During a Buffalo pursuit, note the time and road if the driver catches a slower vehicle or brakes for a car that already moved out of the lane.

For a paint failure, capture the car model, time, and whether the body was dark immediately or changed after pickup. The local log now records paint selection and delivery checks under **Fleet /**.

## Test 6 feedback, 12 December

- The tester confirmed front and rear plates, range, patrol speed, stale reading cleanup, spoken dispatch, prisoner transport and jail intake. Approaching the downed Shots Fired suspect did not crash on this run. The earlier crash remains unexplained.
- The driver prompt worked on the second try. EMS treated one patient on foot but trailed the patient and missed another. The coroner collected multiple bodies but failed to leave. Pursuits still ended in early collisions.
- Earlier live checks remain open. The offline simulations cannot verify engine animations, visual effects, models or driving.

## Earlier regression checklist

1. During a traffic-stop pursuit, request two patrol units in quick succession and a helicopter. Watch who they track when you hang back and when the driver bails. Check the light in open view, behind cover and after reacquisition. Dismiss all units.
2. Try three Buffalo pursuits. Record time to first collision, road shape and obstacle. On a separate compliant stop with a clear shoulder, check where the car settles. Request ID on the first press. Order driver and passenger out separately, wait 15 seconds, then Freeze and cuff. Watch for re-entry or warping.
3. Without a stop, stand by an empty civilian car. Use **Police services → Search nearby vehicle**. Compare the native mark prompt at the hood or trunk with **F** entry at an unlocked door. Try **Numpad 9** or **Mark vehicle for tow**. Request a tow, then try a different car with the flatbed. Check approach distance, model, loading and departure.
4. Call EMS for an incapacitated living person and again for two injured occupants. Check visible lights separately from sound, recovery, boarding and departure. If a patient stays down, look for a clear outcome after 30 seconds from assessment. Check that a coroner departs after two pickups even if another body is inaccessible.
5. At a store alarm, note whether the runner carries a bag, responds inside and makes progress toward an exit. The alarm sound is still synthetic. No mask is fitted.
6. With the radio closed, press **Numpad 9** in the patrol driver seat. Verify the display switches on and off even with no scanner part. Toggle **Vehicle workshop → Toggle scanner hardware** and confirm only the car changes. Verify **FRONT** on the left, **REAR** in the middle and **PATROL** on the right. Recheck simultaneous plates at 40 m. Open a plate in the MDT, select **View registered owner**, then open a listed vehicle. Expect the registered owner, who can differ from the driver.

Include the approximate time and call name with any failure so it can be matched to the field log.

The previous public checklist follows.

# Florinida FR public playtest

## Milestones

1. **Stabilize the current features.** Reproduce the reported failures below on the release build. Record the build, result and evidence for each retest before closing its issue.
2. **Add essential features.** Choose the next patrol tasks from tester reports. Give each addition a success condition and a regression check.
3. **Add Hamlet Department.** Verify its station, motor pool, units and call coverage from going on duty through shift end.
4. **Add Vice City Department.** Test the same department workflow in Vice City, including switching departments and keeping MDT history.

## Known issues and verification status

| Area | Last known behavior | What is known about 0.1.1 |
| --- | --- | --- |
| Stolen Buffalo and traffic-stop flight | Drivers cruised, yielded or stopped with hazards during pursuit. | Driving logic changed. Simulations cover route renewal and cornering. Live speed and behavior need confirmation. |
| Coroner | The 0.22.0 log shows collection cancelled seconds after dispatch. Earlier runs showed an invisible carrier or a second casualty left behind. | Dispatch, dismount, visibility, multiple-body pickup and departure changed. Simulation passes. Live carry and loading need confirmation. |
| Driver and passenger exit orders | Occupants repeatedly returned to the vehicle. | Retest both seats independently and together, including during searches. |
| Prisoner pickup | Transport officer stood beside a cuffed person. Intake could remain unconfirmed. | Physical escort, rear-seat loading and intake need a live retest. |
| License photo | Some photos were blank, obstructed or captured the vehicle interior. Players reported a hitch. | Retest face framing in both front seats, on foot and after dark. |
| EMS and fire | EMS sometimes left without treating the patient, or repeated captions. Earlier service vehicles appeared empty or unmarked. | Verify patient outcome, crew visibility, siren, livery and departure in free roam. |
| Patrol backup and airship | Ground units sometimes stalled or followed the officer without responding to the scene. Helicopter model and spotlight were questioned. | Verify a moving pursuit, a stationary scene and loss of visual contact. |
| Tow and flatbed | A prior build produced a box truck or an upright load. | Verify the carrier and load visually for both requests. The empty-car shortcut now defaults to Numpad 9. |
| Store alarm | Earlier playtests found one idle suspect. | Verify interior placement, two suspects and a runner or surrender response after entry. |
| Radio and compatibility | Phone-state tracking can get out of sync after a scripted opening. | Tap the phone back binding after closing the phone. Series S and Vodka have no confirmed public playtest here. |

## Things to test

Use a disposable story save. Record **pass**, **fail**, or **could not test**, plus the build and active profile. A successful test report is useful for rows that still need live confirmation.

| Test | What a pass looks like |
| --- | --- |
| Install, update, uninstall | Setup identifies the chosen LARP folder. T opens the radio after installation. After an upgrade, existing bindings, station locations and MDT history work. After removal the mod is gone, records remain and other mods still work. |
| Station and shifts | Teleport to the motor pool, go on duty, collect the uniform and a patrol car, then return off duty. Cancel a call midway and check for stale markers or crew. |
| Radio, controls and siren | Navigate with keyboard and controller, bind an action with F2, restart and use it. Check lights only → lights and siren → off. Open and close the game phone between radio actions. |
| ALPR and lidar | Press Numpad 9 at the wheel with the radio closed. Follow a moving car, then park with passing traffic. Plate and mph track the selected car and clear when it leaves view. |
| Traffic stop and pursuit | A compliant driver parks and stays put. A fleeing driver accelerates on an open straight, slows for corners and continues beyond the initial area. The pink marker clears after five seconds. Try both a traffic stop and the dispatched Buffalo. Include the Pursuit AI log lines. |
| Ambient yielding | Start a stop with lights on, then repeat with lights and siren and with both off. Note the road, initial speed and whether the driver was already moving right. Include the Pull-over log lines. A car waiting at a red light should not count as a roadside stop. |
| Dispatch | Bind Radio plate check with F2. Run it while driving with the radio closed. Verify each character, owner and vehicle status against the MDT. Check a flagged plate, a manual entry, a successful EMS request and a rejected one. Confirm passive ALPR scans stay silent and going off duty cancels speech. |
| ID and dialogue | Ask a pedestrian, driver and passenger for ID; observe portrait and frame hitch. Verify twice. The result stays consistent and the spoken response matches the MDT. Check follow-ups and end the conversation. |
| Vehicle exits and towing | Order both occupants out; wait through a vehicle search. Mark the empty car with Numpad 9. F still enters. Ask for tow, repeat with flatbed, and confirm the correct vehicle leaves level on the deck. |
| Custody and transport | Cuff, search, escort, seat and book one person yourself. Repeat via prisoner pickup. The officer reaches the prisoner, seats them in the rear, drives off and confirms intake. |
| MDT, evidence and shift report | Look up a person and a plate. File two charges with different evidence. Check each charge, its court result and warrant status after booking. End shift and compare counts with actual actions. |
| Backup and airship | Request each during a moving pursuit. Confirm a crewed marked car responds to the suspect. Watch the helicopter track a visible suspect with its spotlight and lose contact behind cover. |
| EMS, fire and coroner | Call EMS for an injured living person. Observe treatment and crew boarding. Call fire near a fire. Place two confirmed casualties near each other outdoors and call the coroner once. Watch both bodies reach the van, crew visible, before departure. |
| Dispatch and audio | Replay Shots fired, Store alarm, Medical assist and Stolen car. Check the dispatch tone, dialogue, store alarm fade, waypoints, suspect reactions, filing the outcome and clearing the scene. |

## Reporting

In the installer, select the affected LARP folder and click **Create bug report**. Give the issue a short title and describe the steps, expected result, observed result and frequency. **Submit to GitHub** opens the reviewed title and report in the repository’s issue form. Sign in if prompted, check the draft and click **Create** to post it. For long logs, **Save full diagnostics** gives you a text file you can attach. A short clip is especially helpful for driving, portraits and animations.

The full report includes the setup version, installed binary fingerprints, Windows version and up to 80 recent lines from each of the patrol and renderer logs. Missing files are identified. Common path and address lines are omitted. Review free text locally before opening the draft. Opening it sends the displayed title and text to GitHub. Clicking **Create** on GitHub makes the issue public.
