# Florinida FR 0.5.0 field guide

**First shift in Key Lento** · [Controls](#controls) · [Calls](#the-five-calls) · [Known issues](#what-to-expect) · [Report a problem](#report-a-problem)

This guide covers the public 0.5.0 feature set from Test 37. The latest field run used VODKA 0.7.0 with the Series X profile. The public installer targets LARP. A full 0.5.0 patrol on each LARP profile is still pending. See [Testing](TESTING.md) for the evidence and limits.

## Your first shift

1. Start Story Mode with a spare save. Once you can move freely, press **T** and choose **Go on duty**. Check the status display for **Available**.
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
| Freeze, cuff | **Num 1**, **Num 2** | **Police services** and **Custody and transport** |
| Toggle walking escort, seat a prisoner | **Num 3**, **Num 4** | **Custody and transport** |
| Open the mobile data terminal (MDT) | **Num 5** | **Police services → Mobile data terminal** |
| Start a traffic stop or open stop controls | **Num +** | **Traffic stop** |
| Toggle plate reader and speed display from the driver's seat | **Num 9** | Use **Hotkeys** to check bindings |
| Mark an empty vehicle near the hood or side | **F** | Right bumper + right stick click, or **Request assistance → Mark vehicle for tow** |
| Collect a vehicle at the motor pool | **E** at the prompt | **Station services → Vehicle motor pool** |
| Cycle emergency patterns | **F2** with lights active and radio closed | **Police services → Emergency lighting** |
| Open coordinate tools | **.** on the main keyboard | Left bumper + right stick click |

- **On foot**, focus on a person with right mouse or the left trigger. Check the available **F7 / F8** or D-pad left / right actions as custody changes. If the displayed prompt is ambiguous, use the named radio action.
- **In the radio**, hold **Alt**, type the row number and release **Alt**. Left-click selects the highlighted row regardless of cursor position. On eligible rows **F2** starts rebinding. **Esc** cancels and **Delete** clears the binding. The **Emergency lighting** page reserves **F2** for cycling patterns. Open **Hotkeys** to review controls.
- **Tools** can display or copy XYZ and XYZH, log a location and teleport to coordinates or a waypoint. These tools work off duty too. For a location-specific bug, copy XYZH so the next run can reproduce the approach.

## The five calls

**Stolen car**, **Shots fired** and **Stabbing** draw from 17 surveyed locations. Each call type shuffles its own locations, so different calls can send you to the same place. The radio can offer a call every 90 seconds while you are available with the radio closed. **Set busy** pauses offers.

| Call | What to look for | Known limits in 0.5.0 |
| --- | --- | --- |
| **Stolen car** | Dispatch names one of 16 equally likely vehicles, including the Buffalo. Approach within 45 m and watch for the driver to take off. | A parked vehicle or your patrol car can block the chosen spot. Stop short of the marker. Back away if you see the obstruction message. A persistent obstruction can require standing down. |
| **Shots fired** | The call requests 1–15 suspects. Follow individual markers and account for each suspect. Request EMS for injuries. | Tight locations can fit fewer people. Some suspects run away during the encounter. Check the remaining markers before filing. |
| **Stabbing** | One suspect and one or two civilians. Track the suspect separately from the injured civilians and call EMS. | The scene starts spawning within **40 m** of the marker. Expect a short approach window. |
| **Store alarm** | Approach the 24/7 on foot. Look for the clerk and two suspects inside, listen for the alarm at the store and check that it stops after cleanup. A banana variant has a 10% chance. | The store can remain **Currently Closed**. Access, staging and alarm playback still need work. Stand down if the entrance remains locked. |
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

Use your vehicle's siren control to cycle off, lights only, and lights with siren. In an issued patrol car with lights active, **F2** cycles **Scene → Cruise → Parked → Pursuit**. The menu also offers **Pattern / Default**. Changing the pattern should leave siren audio alone.

**Police services → Emergency lighting** has separate **Off**, **Low**, **Medium** and **High** levels. **Off** disables emergency lighting. **Low** is the default for a missing setting. At night, compare the roof, road ahead and a nearby wall from the same camera position. In Scene mode, watch the front white and rear amber lighting for flicker.

With the game closed, edit `Florinida FR.ini` in the mods folder to adjust these preferences.

| Section | Setting |
| --- | --- |
| `[Dispatch]` | `OfferIntervalSeconds=90` controls automatic offers. Use `0` for manual dispatch only. |
| `[Audio]` | `Volume` and `StoreAlarmVolume` accept 0–100. `DispatchChime`, `DispatchVoice` and `DialogueVoice` switch individual sounds on or off. Speech uses local Windows voices. The public build uses a generated alarm unless you supply a compatible recording via `BusinessAlarmWav`. |
| `[MDT]` | `HearingDelayMinutes=5` uses real minutes, including time between sessions. |
| `[Lighting]` | `EmergencySpill` stores Off through High as 0–3. |

## What to expect

**Good results in recent field runs** include marked motor pool and backup cars, release after traffic stops, pursuit driving, the radio and MDT interfaces, prisoner pickup, EMS recovery and flatbed loading from an awkward angle. These observations span several test builds. A successful run on one profile gives no guarantee for another.

**Still inconsistent** are hands-up poses, paired cuff timing and alignment, escort hand contact and visible cuffs. The prop may show only on the right wrist. Carrying and dropping a restrained person can break the restraint. Check custody status afterward. Crowded roads, multiple patients and vehicle-entry prompts can also interfere with service calls.

**Next work** includes suspects leaving Shots fired, alternate locations for obstructed Stolen car spawns and increasing the Stabbing spawn range to 100 m. The remaining backlog includes store entry and indoor behavior, hook-truck positioning, cuff presentation and emergency brightness, reach and flash synchronization. These changes are outside 0.5.0.

## Report a problem

Open the installer and choose **Create bug report**. Include the version, launcher, Series X or S profile, local time, call name, location, controls used and the last thing you saw. State what you expected and what happened. A short clip helps with lighting and animation issues.

**Submit to GitHub** opens a draft. Review it before choosing **Create** on GitHub. Use **Save report** for a local copy. If setup shortened the draft, **Save full diagnostics** lets you inspect the longer report. Remove personal information and private paths before sharing anything publicly.
