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
| ALPR and lidar | Enable the scanner in the workshop. Follow a moving car, then park with passing traffic. Plate and mph track the selected car and clear when it leaves view. |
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
