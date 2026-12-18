# Florinida FR 0.7.0 field guide

**First shift in Key Lento** · [Controls](#controls) · [Calls](#the-five-calls) · [Known issues](#what-to-expect) · [Report a problem](#report-a-problem)

One installer covers **LARP, LARP Frontier and VODKA**. A player on VODKA 0.7.3 confirmed radio access, duty and an active Stabbing call after manually reinstalling ViceHook. Frontier still needs a live test. See [Testing](TESTING.md) for the December 15, 2026 test notes.

## Install or update

For the local Main profile, use **Start FFR Main.cmd**. For an installer build, close the game and launcher, confirm the version in Setup and check the selected folder before choosing **Install** or **Update**. Use **Browse** if Setup found a different copy. Choose the launcher folder itself, one level above `mods`.

| Launcher | Folder contains | Before starting |
| --- | --- | --- |
| LARP | `series-x.cmd` or `series-s.cmd` | Start your usual Series X or Series S profile. |
| LARP Frontier | `launcher.cmd` and `bin` | Use the active installation. Setup enables controller input if unset. |
| VODKA | `vodka.exe` | Enable native mods and check the optional extra mods folder for duplicate copies. Keep the original executable name. |

Setup normally keeps your existing runtime. With official ViceMenu 0.9.0 or 0.9.1 in the selected mods folder, Setup downloads [ViceHook 0.9.1](https://github.com/0x000NULL/vicehook/releases/tag/v0.9.1) if the DLL is missing. If Setup recognizes a conflicting 0.3.2 or 0.3.3 DLL from Florinida FR, choose **Repair** to save the old DLL as `mods/ViceHook.dll.<id>.bak` and install 0.9.1. **Cancel** leaves the files alone.

Updates preserve your controls, station settings and MDT records. Run the same installer once per folder. Each installation keeps its own records.

## New patrol checks

- Use **Police services → Dispatch settings** to adjust chatter, volume and call frequency. Replay a transmission and compare it with the radio history.
- Press **H** at a Talk prompt and try a welfare check. Hold **End** for 1.2 seconds to request emergency assistance.
- Stop as the driver at Arrow Gas and press **E** at the service prompt. Check both the damage and fuel gauge.
- Try **Num 1** twice to freeze and release, then **Num 2** to cuff and uncuff. A successful breakout cancels the freeze.

## Compare locker uniforms

In separate free roam sessions, go on duty as Lucia and Jason. Open **T → Police services → Station services → Locker**. Try the other character’s option first and check that nothing changes. Choose **Cop Lucia** as Lucia or **Cop Jason** as Jason. Check the face, hair, shirt, badge, belt, trousers and boots. Check the outfit again after a hat change. Try **Restore story character**, then repeat using **Go off duty**. Both should restore the original clothing and controls.

Compare cuffing as **Jason** and as a regular Key Lento officer on level ground. Try the same approach from behind, then slightly from the side. Note when the hands drift apart and whether both rings line up after the animation finishes. The paired animation samples in `Florinida FR.log` identify the locker choice alongside clip progress and wrist distances.

## Your first shift

1. Start Story Mode with a spare save. Press **T → Key Lento Police Dept → Go on duty**. Select **17B3**, **17D2** or **17S1**. Listen for your unit and ten-eight. Check for **Available** and reopen the radio to confirm your callsign. On a controller, try clicking both sticks together.
2. Choose **Set busy** while getting ready. Use **Teleport to Station** if you need a ride. At the station, open **Police services → Station services**. Visit the **Locker** for a uniform, the **Armory** for equipment and the **Vehicle motor pool** for a patrol car.
3. Try a marked Lowline or Montagne. Check its paint, markings and roof equipment outside. The **Vehicle workshop** offers liveries, paint, roof bar, scanner hardware and wheel options, including a choice to use the current wheels on new units.
4. Choose **Set available**. Open **Dispatch board** to pick a call or **Request dispatch** for an offer. Choose **Accept call**, close the radio and follow the marker. Use **Set call waypoint again** if you lose the route.
5. Read the on-scene objective. Check suspect or patient status from the radio. When the objective is complete, choose **File call outcome**, then **Clear scene**. If the scene is stuck, use **Request relief and stand down**.
6. Choose **Go off duty** for your shift summary. **Shift notebook** keeps up to eight recent call and pursuit reports, plus the end-of-shift summary, until you go on duty again. The **Locker** also offers **Restore story character**.

## Controls

These are fresh-install defaults. Updates preserve custom bindings. Turn on Num Lock for the keypad shortcuts. You can also reach the field actions through the radio.

| Action | Keyboard and mouse | Controller or menu |
| --- | --- | --- |
| Open or close the radio | **T** | Click both sticks together |
| Move, select, go back | **↑ / ↓**, **Enter**, **→** or left click, **←** to go back | D-pad up / down, right to select, left to go back |
| Act on the current subject or scene | **Num 0** | Follow the current prompt |
| Freeze or release, cuff or uncuff | **Num 1**, **Num 2** | **Police services** and **Custody and transport** |
| Toggle walking escort, seat a prisoner | **Num 3**, **Num 4** | **Custody and transport** |
| Open the mobile data terminal (MDT) | **Num 5** | **Police services → Mobile data terminal** |
| Start a traffic stop or open stop controls | **Num +** | **Traffic stop** |
| Toggle plate reader and speed display from the driver's seat | **Num 9** | Use **Hotkeys** to check bindings |
| Mark an empty vehicle near the hood or side | **F** | Right bumper + right stick click, or **Request assistance → Mark vehicle for tow** |
| Collect a vehicle at the motor pool | **E** at the prompt | **Station services → Vehicle motor pool** |
| Running tackle (on foot) | **N** | Rebind under **Hotkeys** |
| Holster ready | **Z** | Toggle with empty hands in a duty outfit. Walk with the hand on the holster, then use the regular draw control for a quick draw. |
| Horn and Code 2 → 3 → 1 lights and siren (in a vehicle) | **N** (the game's own; the mod never takes N in a vehicle, even with the radio open) | Stock controller binding |
| Cycle emergency patterns | **F2** with lights active and radio closed | **Police services → Emergency lighting** |
| Open coordinate tools | **.** on the main keyboard | Left bumper + right stick click |

- **On foot**, focus on a person with right mouse or the left trigger. Check the available D-pad left / right actions as custody changes. If the displayed prompt is ambiguous, use the named radio action.
- **In the radio**, hold **Alt**, type the row number and release **Alt**. Left-click selects the highlighted row regardless of cursor position. On eligible rows **F3** starts rebinding. **Esc** cancels and **Delete** clears the binding. The **Emergency lighting** page reserves **F2** for cycling patterns. Open **Hotkeys** to review controls.
- **Tools** can display or copy XYZ and XYZH, log a location and teleport to coordinates or a waypoint. These tools work off duty too. For a location-specific bug, copy XYZH so the next run can reproduce the approach.

## The five calls

**Stolen car**, **Shots fired** and **Stabbing** draw from 17 surveyed locations. Each call type shuffles its own locations, so different calls can send you to the same place. The radio can offer a call every 90 seconds while you are available with the radio closed. **Set busy** pauses offers.

| Call | What to look for | What to check in 0.7.0 |
| --- | --- | --- |
| **Stolen car** | Dispatch names one of 16 equally likely vehicles. Check streaming at 225 m and placement at 150 m. Follow the vehicle marker if the car appears on a nearby road. Approach within 80 m of the car to start the pursuit. | If the original spot stays blocked for two checks, dispatch searches for a clear lane within 40 m. After four unsuccessful searches the range expands to 75 m. If every lane is blocked, dispatch waits and retries. |
| **Shots fired** | Watch for loading at 300 m, placement at 200 m and contact at 150 m. The call requests 1–15 suspects. Tight locations can fit fewer. Check the individual markers and request EMS for injuries. | If the game reports a suspect fleeing after leaving the encounter, the mod can retry that person's task twice. Surrender, custody and release take priority. Report anyone who still disappears from the scene. |
| **Stabbing** | One suspect and up to two civilians. Track the suspect separately from the injured civilians and call EMS. | Placement can begin at **100 m**. The radio still registers arrival at **40 m**. Record how close you were when the first people appeared. |
| **Store alarm** | Approach the 24/7 from beyond 325 m. For a waiting driver (90%), compare the first placement attempt at 250 m with the actual seated distance. Check crew placement at 175 m and the run to the car at 110 m while you’re driving. Standoffs (10%) still use visual contact. | Check the clerk, one to three robbers and a single duffel. Check all three surveyed bays and confirm that the driver waits for the crew. Pink markers should disappear after 10 seconds. Check for blocked getaways and alarm cleanup. |
| **Medical assist** | Respond to Arrow Gas, request EMS and check patient status before clearing. | The Arrow Gas robbery was removed. Medical assist still uses the site. Verify that each patient recovers, especially when there are several. |

## Traffic stops and records

- Follow the intended vehicle in the same lane within 35 m. Press **Num +** or choose **Traffic stop → Pull over vehicle ahead**. Wait for the driver to stop, then approach the window. A driver can flee. Use the marker to follow the pursuit and request backup as needed.
- **Ask for ID** and **Talk to person** open the roadside interaction. Under **Occupants and searches**, order the driver and passengers out separately, search occupants or check the vehicle's cabin and trunk. Cabin and trunk contents are simulated. Use **End traffic stop** when finished and check that the driver leaves.
- **Num 9** shows the automatic plate reader and front, rear and patrol speeds in mph. Passive reads are quiet. Request a radio plate check for a spoken response. **Request assistance → Radio traffic** keeps the most recent 24 transmissions.
- In the **MDT**, use **Tab** to switch desks. Compare the presented ID with the person record. Some IDs are false. Check registration, insurance, alerts, warrants and history. The registered owner can be someone other than the driver. Use the top-row **5** when typing to avoid toggling the terminal.
- Choose from **15 tickets** and **12 jail charges**. For booking, select the appropriate charges, record evidence for each and confirm intake. Check the court docket and return after the hearing to review the verdict and history. Records are local to the installation.

## Custody and responding units

**Police services → Custody and transport** handles cuffing, searches, walking escort, seating, pickup, jail intake and release. Give a person time to raise both hands. Move close behind them, within about 2.5 m, and let the paired animation finish before starting an escort. You can detain multiple people. Confirm each subject separately.

For a handoff, select **Request prisoner pickup**. Watch for the corrections van and guard, seating of the prisoner and departure. For your own transport, use **Put in car** and **Book at jail intake** at the destination.

| Under **Request assistance** | What to check |
| --- | --- |
| **Patrol backup** | Each unit has a 50% chance of a Lowline or Montagne. Repeats are possible. Check the motor pool markings and equipment, then watch whether backup stays with a pursuit. |
| **Airship** | Check the police helicopter and spotlight while the subject moves. |
| **EMS**, **Fire department**, **Coroner** | Check arrival, service and departure separately. For EMS, check each patient's posture. For the coroner, check collection before the van leaves. |
| **Tow truck (hook)**, **Load onto flatbed** | Mark an empty vehicle from the front or side. If the hook cannot reach it, use **Cancel recovery** and request a flatbed. Keep the trunk clear of the tow prompt. |
| **Dismiss responding units** | Check that units disengage and their markers clear. Use **Cancel recovery** for a tow request. |

## Emergency lighting and preferences

While driving, press **N** or the controller's siren button to cycle through **Code 2** (lights only), **Code 3** (lights and siren) and **Code 1** (off). Hold **N** while leaving the vehicle and check that tackle waits for a fresh press on foot.

With the issued car's emergency lights on, press **F2** to cycle supported VIbrant FR patterns. Try a named preset under **Police services → Emergency lighting**. Confirm the bulbs change while the siren stays in its current stage. The last two menu rows control reflected light intensity and reach.

With the game closed, edit `Florinida FR.ini` in the mods folder to adjust these preferences.

| Section | Setting |
| --- | --- |
| `[Dispatch]` | `OfferIntervalSeconds=90` controls automatic offers. Use `0` for manual dispatch only. |
| `[Audio]` | `Volume` and `StoreAlarmVolume` accept 0–100. `DispatchChime`, `DispatchVoice` and `DialogueVoice` switch individual sounds on or off. The public release includes prerecorded synthetic speech with Windows speech as a fallback. The public build uses a generated alarm unless you supply a compatible recording via `BusinessAlarmWav`. |
| `[MDT]` | `HearingDelayMinutes=5` uses real minutes, including time between sessions. |
| `[Lighting]` | Retired in 0.7.0 Test #4. An old `EmergencySpill` value is ignored and left in place. |

## What to expect

**Earlier field runs** through Test 37 included marked motor pool and backup cars, release after traffic stops, pursuit driving, working radio and MDT interfaces, prisoner pickup, EMS recovery and flatbed loading from an awkward angle. Test 37 used VODKA 0.7.0 with Series X. Check these features again on your launcher.

**Still inconsistent** are hands-up poses, paired cuff timing and alignment, escort hand contact and visible cuffs. The prop may show only on the right wrist. Carrying and dropping a restrained person can break the restraint. Check custody status afterward. Crowded roads, multiple patients and vehicle-entry prompts can also interfere with service calls.

Rebind **Ready stance** in the radio hotkeys. If another action already uses Z, it keeps that key. Set `QuickReady=0` under `[Keyboard]` to disable the shortcut. The optional `ReadyContact=1` under `[Holster]` holds the draw animation at the belt while standing. This experimental option defaults to off.

**Holster check.** Try the ready stance on a station police model, Cop Jason and Cop Lucia. Walk, turn and stop. Check that the right hand stays at the belt and the legs keep their normal gait. Compare a draw from ready with an ordinary draw. Verify that only one pistol appears and that pressing Z with no sidearm never adds a weapon. Check that sprinting and entering a car both cancel the stance.

**Still under review** are store entry and indoor behavior, hook-truck positioning, cuff presentation and factory flash patterns.

## If the radio will not open

Put the game phone away. Check `mods/Florinida FR.log` for **0.7.0** and the latest **Input** line.

- On **VODKA**, expect `Input / VODKA`. If you see the LARP trainer warning, check for an older plugin in the extra mods folder and confirm you updated the folder containing the active `vodka.exe`. VODKA does not need `LARP_TRAINER`.
- On **LARP and Frontier**, expect `Input / LARP`. The keyboard works when the optional controller page is absent. Close any competing trainer menu first. Controller navigation requires `LARP_TRAINER=1`.

## Report a problem

Open the installer and choose **Create bug report**. Include the version, launcher, Series X or S profile, local time, call name, location, controls used and the last thing you saw. State what you expected and what happened. A short clip helps with lighting and animation issues.

**Submit to GitHub** opens a draft. Review it before choosing **Create** on GitHub. Use **Save report** for a local copy. If setup shortened the draft, **Save full diagnostics** lets you inspect the longer report. Remove personal information and private paths before sharing anything publicly.
