# Florinida FR Test 0.1.2

![Florinida FR patrol cruiser on a coastal causeway](assets/branding/florinida-fr-banner.png)

**0.1.2 Test · build 24** is a source branch for testing the Key Lento 24/7 interior, EMS, tow services, motor pool and custody changes. Read the [test steps and known limitations](tests/test24.md) before testing. The latest changes have not been confirmed in live gameplay. See [build instructions](TESTING.md) and [isolated VODKA development notes](vodka/README.md).

The public 0.1.1 installer below installs the earlier LARP playtest. It does not include this branch.

**[Download Florinida FR Setup 0.1.1 for Windows](https://github.com/ItsMK1/florinida-fr/releases/download/v0.1.1/FlorinidaFR-Setup-0.1.1.exe)**

The updated 0.1.1 installer adds **Submit to GitHub** under **Create bug report**. Review your report in Setup, open the prefilled GitHub draft and click **Create** when ready to share it. You can use this feature with an existing installation without reinstalling the mod.

Close LARP, run the installer, select its launcher folder and click **Install**. Use the same program for **Update**, **Uninstall**, or **Create bug report**. Multiple detected installations appear in the folder list. Browse manually if yours is elsewhere. Uninstall removes the plugin and HUD and keeps MDT records, bindings, logs and the shared ViceHook runtime.

[Playtest checklist, milestones and known issues](PLAYTEST.md) · [Report a bug](https://github.com/ItsMK1/florinida-fr/issues/new?template=playtest.yml) · [Contribution guide](CONTRIBUTING.md) · [Credits and licenses](CREDITS.md)

Original Florinida FR code is licensed under [GNU GPL version 3 only](LICENSE) (`GPL-3.0-only`). Bundled components and attributed data retain the licenses listed in [Credits](CREDITS.md).

The coroner drives in from an off-screen road, collects eligible casualties near the first body and checks the load before driving away.

Going off duty adds an end-of-shift report to the shift notebook and game mod log. It totals time on duty, cleared calls, completed traffic pursuits, ID checks and confirmed jail intakes.

**T** opens the police radio at the middle-right of the screen. Use the arrows or D-pad to browse, Right or Enter to select, and Left to go back. The period-key coordinate tools open at the upper left.

Choose **T → Teleport to Station** to travel to the Police Motor Pool blip on foot or in your current vehicle. It works on or off duty and uses the `MotorPool` coordinates in `Florinida FR-station.ini`.

## Field controls

While driving an emergency vehicle on duty, tap the game's usual siren control once for lights only, again for lights and siren, and a third time for off. This works through the game's siren control on both keyboard and controller. Florinida FR handles the cycle itself. Use one siren controller at a time.

On duty with the radio closed, wait for the stopped vehicle to park, walk to the driver's window, and use the game's displayed interact button for **Request driver's license**. You can verify the card in the MDT or press Back to return to the street.

**Numpad 9** toggles ALPR and lidar while you’re on duty in the driver’s seat of a patrol vehicle with the radio closed. Scanning starts off. No workshop visit is required. You can rebind **ALPR and lidar (driver)** separately from tow under **Police services → Hotkeys**.

On foot, stand near the hood or trunk of an eligible empty vehicle for the game's **Mark for tow** interaction. The normal entry key stays available at an unlocked door, even when aiming at the car. **Numpad 9** (controller **RB + right-stick click**) marks the vehicle on foot. The status strip shows the bound key even if the game suppresses the prompt. Request **Tow truck (hook)** or **Load onto flatbed** on the radio. Vehicles locked by a stop and overturned vehicles also allow the native prompt beside a door. Binding **Mark empty car for tow** to **F** under **Police services → Hotkeys** opts into the native door interaction.

**Numpad 0** still takes the other field actions displayed by Florinida FR, including passenger or pedestrian ID, starting a traffic stop, vehicle search, dispatching a marked tow and requesting EMS or the coroner. **F7/F8** operate the custody controls.

In the radio, hold **Alt**, type the row number and release **Alt** to select it. Highlight a row and press **F2** to assign a keyboard shortcut. Field commands can be used with the radio closed. Dialogue replies, records and confirmation actions require their menu. **Police services → Hotkeys** changes the existing controls or removes custom bindings. **Esc** cancels an edit and **Delete** clears an optional shortcut.

## Request assistance

On duty, open **T → Request assistance** or use the same option in the traffic-stop menu. **Radio traffic** keeps the latest 24 transmissions for this shift.

| Request | What happens |
| --- | --- |
| Patrol backup | A marked unit drives toward the incident. The officer responds to the suspect’s movement and can engage a visible hostile. |
| Airship | A Police Maverick follows a suspect in sight and lights the suspect’s last observed position while it has visual contact. |
| EMS | Stand beside an injured civilian or aim at one from within 12 m. The medic treats the selected patient and attempts to revive a downed living patient. After confirmed treatment both paramedics board the ambulance and depart. |
| Fire department | A fire engine responds. Its crew checks the scene for active fires and reports the result. |
| Tow truck | Stand beside an empty, stationary civilian vehicle outdoors. The tow truck approaches by road and uses a simulated rear hitch. |
| Flatbed | A vehicle carrier loads the selected vehicle onto its deck. |
| Coroner | An operator collects the selected deceased person and checks the same scene for additional bodies before departing. |

You can request more patrol, air, EMS or fire units while others are responding. Each unit needs a clear approach. Recovery handles one job at a time.

Without starting a traffic stop, open **T → Police services** and choose **Search nearby vehicle** beside a stationary civilian car or **Mark vehicle for tow** beside the vehicle or while targeting it. Then request **Tow truck** or **Flatbed**. Dispatch retains the marked vehicle when you walk away and checks its occupancy and speed before recovery. Aim to distinguish nearby targets. **Dismiss responding units** releases patrol, air, EMS and fire units. **Cancel recovery** recalls tow, flatbed or coroner before the loaded vehicle departs.

## Medical assist and interviews

**Dispatch board → Medical assist** sends you to Arrow Gas. Approach the marked patient and call EMS. The ambulance parks in a clear space near the forecourt and the paramedic approaches on foot. When dispatch confirms the outcome, select **File call outcome**, then **Clear scene**.

Choose **Talk to person** in Police services or at a stopped vehicle’s window. Drivers, passengers, pedestrians, detained people, the store clerk and surrendering robbers have different questions and follow-ups. You can repeat an answer, change topics or end the conversation. Walking away or a suspect fleeing ends contact.

A dispatch chime and local Windows speech announce calls. NPC replies appear on screen and can be spoken. Under `[Audio]` in the mod INI, set `DispatchChime`, `DispatchVoice` or `DialogueVoice` to zero to switch one off. `Volume` and `StoreAlarmVolume` accept 0–100. The 24/7 alarm fades with distance and stops when the incident ends.

Select **Traffic stop → Radio plate check** for a phonetic readback and a report on the vehicle and registered owner. Highlight the row and press **F2** to bind a key that works with the radio closed. Explicit MDT plate checks also get a spoken reply. Passive ALPR reads stay silent. Successful EMS dispatches get a short acknowledgment. Dispatch uses a local Windows voice with a radio filter and falls back to plain speech if the filter is unavailable.

## Release verification

The automated patrol suite covers the current pursuit and recovery changes. See [Test 24](tests/test24.md) for current live checks. Earlier build-specific checks are in [TESTING.md](TESTING.md).

## Traffic stops

Go on duty, take the driver’s seat and follow a civilian in the same lane within 35 metres. Choose **T → Traffic stop → Pull over vehicle ahead**. Give the driver space to reach the right curb. Once the radio confirms the stop, walk within 6 metres of the driver and use **Mobile data terminal → Run stopped subject ID**. Choose **End traffic stop** to dismiss the driver. Each new stop has a 30% chance that the driver flees. If a compliant stop times out, retrying the same driver and vehicle within one minute preserves that decision. The fleeing driver has a pink marker for the first five seconds. Keep visual contact after it disappears. Drivers slow down as they approach the right shoulder. If they overshoot, they look for another space ahead. The radio confirms the stop once the car settles. If the driver stops short, approach the window on foot once the car is stationary. During a stop, T or Numpad + opens the stop controls.

Once a vehicle stops, approach on foot and use **Traffic stop → Occupants and searches** to order the driver or passengers out, search occupants for equipment, or search the cabin and trunk. Cabin and trunk findings are simulated. A stopped or cuffed person can also be searched directly.

### On-duty keypad shortcuts

With Num Lock on, use **1** to freeze, **2** to cuff, **3** to start or stop escorting, **4** to seat the subject, **5** to open or close the MDT and **+** to initiate a traffic stop. The existing F7/F8 context controls also work. Rebind these controls under **Police services → Hotkeys**. Use the top-row 5 to type that digit in a plate or name search. The keypad still enters coordinates in Florinida Coords.

The status panel above the vehicle and minimap area shows availability, busy status or your current call. When the call resolves, **File call outcome** records the result in the shift notebook. Arrival happens automatically.

## Asking for ID

On foot, face a civilian within 3.5 metres and choose **T → Police services → Ask for ID**. During a traffic stop, wait for the car to stop, walk up to the driver’s or passenger’s window, then choose **T → Ask for ID**. Aim at a person to distinguish them from someone standing nearby.

A person’s MDT record lists registered vehicles. Open a plate to see the registered owner, then select **View registered owner** to return to their record. The driver can be someone else.

Requesting identification briefly frames the selected person's head for the license photo, including seated drivers. Verify the card in the MDT for a spoken registry response. A matched record includes the active warrant count. The Transmissions page retains the reply.

Press **Enter / Right → Verify in MDT** to compare the presented document with the issuing record. **TRUE** means the details match and you can open the person record. **FALSE** means the presented ID fails verification. You can also choose **Verify last presented ID** on the MDT home screen during the same shift. Ten percent of newly issued roleplay cards are fake. The same encounter keeps its document and verdict on repeat requests.

## Mobile data terminal

Press **Numpad 5** on duty or select **T → Mobile data terminal**. During a call the radio link is under **Police services**. The terminal has desks for people, plates and court cases. Use **Tab** to switch desks from their main screens or the arrow keys to open a record.

- Stop or cuff a civilian, then choose **Run stopped subject ID**. Florinida FR assigns a fictional name and record number. The same subject keeps that ID during the session. Search by name or record number across shifts.
- Choose **Run a plate → Run plate of vehicle ahead** from the driver seat. You can also type a visible plate and select **Run entered plate**. First lookup generates a fictional owner, insurance status, registration status, tag status and BOLO result. These records persist between shifts. Scanning the car fills in its make, model and observed primary color where available. Open the owner record or identify the stopped driver to file against the correct person. Previously run plates can be selected with the D-pad.
- On a person record choose **Issue a ticket** or **File a criminal charge**, select the offense and evidence, then confirm. The court assigns a case number and hearing. Filings opened through a registration include its plate.
- **Person record** shows prior criminal convictions, pending charges, citations and warrant history from your local cases. Open a pending criminal case to request a warrant. Booking serves active warrants for the prisoner. A court disposition closes outstanding warrants on that case.
- **Court docket** lists pending and decided cases. Reopen the docket or refresh a case after its hearing to see the simulated verdict. Guilty citations show the assessed fine. Acquittals waive it. Hearings use local computer dates and default to five real minutes from filing, including time with the game closed. Set `HearingDelayMinutes` under `[MDT]` in the mod INI to change the delay for future filings.
- Records live beside the mod in `Florinida FR-records.sqlite3`. Preserve this file when updating. To discard the records, remove it with the game closed.

## Targeted custody

To cuff a living, downed subject, stand within 2.5 metres, target them with L2/LT or RMB and select Cuff. You can also choose **Police services → Custody and transport → Cuff subject** beside them. Wait for **Handcuffs confirmed** before starting the escort.

On duty with the radio closed, hold L2/LT or RMB to select a civilian. The lower-right Florinida FR prompts use your Freeze and Cuff bindings (default **F7 / D-pad Left** and **F8 / D-pad Right**). The available actions change with the subject.

| Situation | Left action | Right action |
| --- | --- | --- |
| Target on foot | Order to freeze | Cuff within arm's reach |
| Target your cuffed subject | Escort | Search for the six armory-listed equipment types |
| Escorting | Stop escort | Seat at the indicated free passenger door of a stationary car |
| At jail intake with the prisoner | Book at jail intake | Available door action while escorting |

A two-seater uses the front passenger door. You can release aim while walking the prisoner to the car. The police action rows use the in-game mod HUD. The native social menu continues to handle Greet, Defuse and Provoke.

Walk up to the rear door you want to use and select **Put in car**. Either rear door works on a four-seater. A two-seater uses the front passenger seat. Once the radio confirms seating, enter the driver’s seat and drive to jail intake. Florinida FR suppresses the seated prisoner's reactions to nearby events and checks their assigned seat during transport. If driver entry interrupts them, the mod briefly retries their seat. If another passenger takes it or the car becomes unavailable, the radio reports the interruption.

**Prisoner pickup.** At a curb with a cuffed subject, choose **T → Police services → Custody and transport → Request prisoner pickup**. Wait with the cuffed subject. The transport officer parks, walks over, escorts the subject to the rear seat and returns to the wheel. Wait for “Prisoner aboard” before leaving. You can then detain someone else while the unit drives to intake. If dispatch cannot find a clear approach or confirm a seat, it reports that the handoff failed.

**24/7 robbery.** Both robbers wait inside while you approach. Enter on foot to trigger the encounter. The accomplice surrenders or engages if armed. Check the radio for the number detained and outstanding. **Vehicle pursuit.** The suspect targets the car’s estimated top speed on open roads. The driving task handles cornering and traffic avoidance. The chase can continue anywhere on the road network while you have visual contact. The pink marker disappears five seconds after flight begins. A disabled vehicle or a driver bailing out can lead to surrender or a foot chase. Regain sight within 30 seconds to continue. Dispatch reports street changes and confirmed dispositions.

## Priority calls in Key Lento

Automatic dispatch and **Request dispatch** rotate through Shots fired, Stolen car, Store alarm and Medical assist. Open **T → Dispatch board** while available to replay any of them immediately.

After acceptance, the mod requests scene collision at 175 metres and starts placing suspects at 100 metres, including while you are driving. The store needs a loaded interior floor for both robbers. If placement takes longer, the radio shows the setup status and dispatch retries. The dispatch log records your distance when all suspects are confirmed. 

| Call | What to do |
| --- | --- |
| Shots fired | Respond to Arrow Gas. Follow the gunman's marker. If the game cannot equip the gunman, the suspect surrenders. |
| Stolen car | Find the occupied Buffalo near Arrow Gas. It waits for you to approach within 45 metres before fleeing. Keep the Buffalo in sight after the initial five-second marker disappears. If it gets away, search the last observed street. |
| Store alarm | Listen for the alarm at the 24/7 and follow the two suspect markers. Dispatch can place the robbers as soon as the store floor loads. If the radio says it is still loading, enter the store. Walk through the entrance on duty. The runner carries a duffel when the title confirms the model and its hand attachment. |

Arrival is automatic within 40 metres of the call location or, for a moving pursuit, the latest driver sighting once dispatch confirms the suspects. The original call icon retires and the radio releases its matching GPS route. Resolve each suspect, then use **File call outcome → Clear scene**. A pursuit that ends while you are en route can be filed from the radio. The radio counts cuffed, downed and escaped suspects. **Request relief and stand down** is available on approach and on scene. If you are transporting a cuffed subject, clearing the scene keeps them in your custody.

**Shift notebook** keeps the eight most recent cleared reports. You can read it off duty until you start a new shift. The mod log keeps the recorded outcomes across sessions.

While you are available, dispatch offers a case after 90 seconds. Set **Busy** to hold calls. **Request dispatch** still draws a case immediately. To change the interval, add or edit this section in the mod INI. Use zero for manual offers only.

```ini
[Dispatch]
OfferIntervalSeconds=90
```

## Install

Close LARP and extract the release ZIP into a separate folder. If upgrading from TKFR, first move `TKFR.dll` out of `mods`. From the extracted folder run the installer and enter the LARP folder containing your Series X or Series S launcher.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Install-FlorinidaFR.ps1
```

The installer places the police DLL and HUD renderer in `mods`, adds missing defaults, and preserves existing bindings, station coordinates and MDT records. For a TKFR upgrade it copies the old INI settings when Florinida FR has none yet. It keeps an existing ViceHook installation. On a fresh install it downloads the verified patrol runtime. For an offline installation with your own runtime, use `-SkipPatrolRuntime`. Start your usual launcher after installation.

## Patrol and transport

On duty, hold **L2/LT** or **RMB** and target a civilian on foot. Within 7 metres the prompt offers **F7 / D-pad Left** to freeze. Within 2.5 metres **F8 / D-pad Right** cuffs the highlighted person. Keep them targeted through the button press and stay beside them during the arrest. Freeze orders the subject to raise their hands and repeats the command if they keep moving. The radio reports when the game confirms cuffs. Keyboard labels follow the bindings in Florinida FR.ini.

Open **T → Police services → Custody and transport** for **Start / stop drag**, **Put in car**, **Book at jail intake**, and **Release subject**. Bring the subject alongside a car. Florinida FR checks rear passenger seats first and uses the front passenger seat in a two-seater. Occupied seats stay occupied. Drive to intake and choose **Book at jail intake**. Select the evidence for each charge separately. Observations from a pursuit or armed call appear for the involved subject. Review each charge and its basis before confirming. Confirming intake records the hearings in the MDT. Booking returns a busy officer to Available and closes an associated resolved call. If another suspect is outstanding, the call stays active. Ending your shift releases your subject. Freeze and cuff also have menu entries for controller use. Their keyboard and optional controller shortcuts use the Freeze and Cuff entries in Florinida FR.ini.

Each offered incident gets an objective icon named with its dispatch ID. The location icon retires on arrival, decline, clearance or shift end. Suspect markers continue tracking active suspects. Accepting still sets the game's GPS route.

Going on duty clears existing stars and protects the current player from gaining a wanted level on each game-script tick, including while busy or on a call. Ending the shift releases that protection and lets the game handle police responses again. Florinida FR preserves a wanted restriction already applied by a mission. If the game changes its wanted cap during the shift, Florinida FR restores the most recently observed game cap.

## Station locations

In **Florinida FR-station.ini**, enter `X, Y, Z` beside **Jail**, **MotorPool**, **Armory** and **Locker** under Locations. Use **period (.) → Copy current XYZ** at the chosen spot. Restart to apply changes. Each blank entry leaves that service unplaced. Police Locker and Police Armory appear on the map on or off duty at the configured station points. Go on duty and use T → Police services at the relevant blip to change clothes or draw equipment. Jail appears on the map while on duty. Book within 12 metres of the Key Lento intake at **-2785.168, -6253.023, 3.162**. Use the other services within 8 metres. The **Police Motor Pool** uses the game's car sprite at **-2767.338, -6233.175, 3.827** on or off duty. Go on duty, close the radio and press **E** within 8 metres of the pickup. Use the arrows and **Enter** to select a vehicle. The controller route is **Police radio → Police services → Station services → Vehicle motor pool**. Rebind **FleetPickup** in Florinida FR.ini. Florinida FR requests the selected model and waits for it to load before creating the vehicle. The vehicle spawns at **-2749.557, -6235.724, 3.661** facing your heading. Keep both ends of the parking space clear. The motor pool requests patrol white for marked cars and checks it again one and four seconds after pickup. A workshop respray ends those checks. Florinida FR places you in the driver seat and checks the occupant. A blocked pad or occupied driver seat produces a radio message. Edit **MotorPool** for the pickup and **MotorPoolSpawn** for the vehicle pad. Older configs with only MotorPool use that point for both.

* **Motor pool** lists the Key Lento Police Lowline and Police Montagne. Florinida FR requests the factory police kit, verifies the kit, livery and light bar, then unmutes siren audio before seating the driver. Other vehicles are stored in **[ReserveFleet]** in Florinida FR-station.ini. Move an entry to **[Fleet]** to re-enable it.
* **Police Vehicle Workshop** is at **-2755.483, -6266.500, 4.684**. On duty, drive a supported patrol vehicle to the blip and open **T → Police services → Station services → Vehicle workshop**. Choose a paint color, change the livery, or toggle the roof light bar or a compatible police scanner. Choose **Toggle scanner hardware** to fit or remove the visual part. This leaves the ALPR and lidar power setting unchanged. On duty, from the driver seat, the panel above STATUS shows independent **FRONT** and **REAR** returns within 43.75 m and your own **PATROL** speed. Plates and speeds refresh about twice per second, including when parked. All speeds use mph. Dashes mean no speed reading. Zero means a stopped vehicle. Traffic stops still require a vehicle ahead within 35 m. **Change patrol wheels** cycles a compatible set and saves it for future units of that model. **Use this car's wheels for new units** saves the wheel set already fitted.
* **Armory** offers a service pistol, Shocker stun gun, baton, pump-action shotgun, flashlight and carbine rifle. Choose an item to issue or refill it. Firearms request the game’s maximum reserve ammo and verify the resulting count. The game handles loading the magazine. Inventory capacity and item availability are enforced by the game.
* **Locker** offers seven complete police ped models, including male and female Key Lento officers, marine officers and armored SWAT. Stand at the blip on foot, open **T → Police services → Station services → Locker**, and select a model. Choose **Restore story character** at the locker or go off duty to return.

## Use the radio

| Action | Keyboard | Controller |
| --- | --- | --- |
| Open or close radio | T | Click both sticks together |
| Highlight previous / next | Up / Down | D-pad Up / Down |
| Choose highlighted action | Right, Enter or left-click | D-pad Right |
| Close and keep status | Left | D-pad Left |

Choose **Go on duty**, then **Request dispatch** or **Set busy**. Choose **Set available** when ready for calls. Left-click confirms the highlighted row regardless of pointer position. SelectAlt and SelectMouse in Florinida FR.ini configure the extra confirm inputs. Existing INIs default to Enter and left-click.
 
Each offer names a destination in **Key Lento, the starter town in The Keys**. Choose **Accept call**. Florinida FR sets the active GPS waypoint to the call location internally. When the radio shows **En route**, close it and follow the game route. Arrival is automatic when the suspects are confirmed and you enter range. Send the incident-specific report, then choose **Clear scene**. This removes the current player GPS waypoint, including a destination you manually changed during the call. Dispatch returns you to Available after it confirms the waypoint is gone. If GPS fails, use **Retry clearing waypoint**. **Close report (GPS unconfirmed)** files the case and leaves a reminder to check the map. **Go off duty** cancels the call and releases its confirmed GPS destination if it still matches. A personal waypoint set afterward stays active. Closing the menu preserves your selection, status and call. Losing game focus closes the menu.

The active call pool contains Shots fired, Stolen car, Store alarm and Medical assist.

Accepting assigns the incident immediately. If the GPS request fails, choose **Set call waypoint again**. The radio reports placement delays while the scene streams. Clearing the call removes its markers. An active custody subject stays with the officer. Duty changes and call transitions appear in mods/Florinida FR.log (UTC).

## Position and teleport tools

Press **period (.)** to open or close Tools at any duty status. Use **Up/Down** to highlight, **Enter** to select, and **Left** to go back or close. While typing coordinates, period enters a decimal point. T opens the police radio. On controller, hold LB and click the right stick to toggle Tools. To rebind Tools, edit `ToolsToggle=0xBE` under `[Keyboard]` in `mods/Florinida FR.ini` and restart LARP. For example, `0x79` selects F10. The matching controller entry accepts an XInput button mask.

| Option | How to use it |
| --- | --- |
| Show XYZ | Toggles a live coordinate readout. Close the radio to keep it visible while moving. |
| Show XYZH | Shows XYZ and entity heading in radians, including the seated heading when driving. |
| Copy current XYZ | Copies a fresh player position to the Windows clipboard as three comma-separated numbers. |
| Copy current XYZH | Copies four comma-separated numbers with heading in radians to six decimal places. |
| TP to waypoint | Set a map waypoint or accept a call, then select this option. Pins within 40 metres of the station land at the surveyed motor pool pad. Other destinations use ground queries with a 2.5-second deadline. |
| TP to coords | Type three numbers or use Ctrl+V or **Paste XYZ**. Select **Teleport** to move to that exact elevation. For controller entry, select **Type with D-pad**, choose each character with Up/Down and append with Right. Left returns to **Teleport**. |
| Log my XYZ | Records the player position in mods/Florinida FR.log, including the incident ID during a call. Stand on foot to survey a doorway or parking spot. |

Teleport uses the character on foot and the occupied vehicle when seated. The radio checks the resulting entity position before confirming the move. A missing waypoint, unavailable player, or unsupported movement interface shows a status message. Teleporting leaves dispatch status unchanged.

## GPS compatibility

Uses the internal waypoint manager in the retail Scarlett 1.0.2.1 title mapped by LARP v1.1.8. Both console profiles use the same capability check. For dispatch placement Florinida FR queries terrain height at the destination, refines it using a nearby collision surface when available, and verifies the active waypoint against the requested map X and Y. The game can normalize the map elevation. If neither source supplies a height, the assigned call remains active and the radio lets you retry the route. When testing, accept a call during free roam with the map closed. Check the vehicle minimap for the route and mods/Florinida FR.log for the incident ID and confirmed XY. A manager that is not ready can be retried from the same offer.

The 24/7 and ATM share the store entrance destination. The fuel and tow calls use the same station. The marina, house and gas station coordinates are approximate landmark positions from [GTA VI Landmarks Data](https://map.gtadb.org), by gtadb.org and contributors, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), selected from [Kerosene's reformatted catalog](https://github.com/ACDevkit/Kerosene/blob/main/data/locations.txt). The 24/7 destination was read from the running title after selecting the named store. The waypoint ABI was identified from [VIper's waypoint implementation](https://github.com/viper-community/viper/blob/main/crates/viper-rt/src/engine/gameui.rs) and checked against the installed game files.

## Phone and bindings

With the radio open, Florinida FR consumes its configured menu and phone keys while LARP's v1 trainer menu interface holds D-pad and other menu buttons back from the title. While the radio is closed, Florinida FR tracks the phone-open input (Up) and the back input (Backspace or controller B). An open request blocks the radio until a back input. LARP v1.1.8 has no verified phone-visibility query. A scripted phone opening, a back press inside a phone app, or a D-pad Up used in a different game menu can leave this guard out of sync. If the phone is already put away and the radio reports otherwise, tap your phone back binding.

Edit Florinida FR.ini with the game closed. Keyboard values are Windows virtual-key numbers, including mouse buttons (Mouse 4 is 0x05). Controller values are XInput-style button masks, including chords. Zero disables a binding. Match PhoneOpen and PhoneBack to your game's actual bindings if you change them. Keep Toggle distinct from the phone and navigation controls. The panel shows default navigation directions.

The menu requires the v1 trainer input page to reserve the D-pad. The supplied LARP v1.1.8 Windows launcher enables it with LARP_TRAINER=1. Allow game input to initialize before opening the radio. If the page is unavailable the radio displays a notice. Close any other trainer menu first and use one menu at a time. Florinida FR observes the pad buttons LARP publishes, including supported native pads. The menu draws into the D3D12 swap chain. Keep FlorinidaHud.renderer beside the mod DLL. The renderer records attachment or errors in Florinida FR-render.log.

## Uninstall and build

The graphical installer removes the two mod binaries from the selected installation. The manual alternative and build instructions follow.

Close LARP and remove Florinida FR.dll and FlorinidaHud.renderer from mods. To discard Florinida FR settings and history, remove Florinida FR.ini, Florinida FR-station.ini and Florinida FR.log. If Florinida FR was your only user of ViceHook, you can also remove ViceHook.dll from mods.

From the source folder, with Visual Studio 2022 C++ x64 tools and a Windows SDK installed, run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

The build produces the Windows setup executable and the manual/source ZIP in `out/`. The installer embeds the same ZIP. The patrol, renderer, data and design credits are in [CREDITS.md](CREDITS.md).

### Earlier changes in 0.9.0

The radio, Tools, station menus and target prompts now draw inside the game frame. The armory no longer calls the clip setter that faulted on the service pistol. The radio and coordinate tools use separate bindings.






