# Florinida FR 0.1.1

This first public playtest follows the internal 0.22.2 build. Older version numbers below identify the builds on which those checks ran.

**Windows installer verification.** The packaged executable installed into an empty disposable launcher folder using the default download and pinned ViceHook checksum. Offline lifecycle checks also exercised invalid folders, multiple installations, failed runtime verification, locked files, rollback, upgrade with custom settings and MDT data, removal and repeat operations. The WinForms test exercised the branded window, install, update, diagnostic preview, cancel and confirmed uninstall. Gameplay still needs the live checks in [PLAYTEST.md](PLAYTEST.md).

Request a coroner for two outdoor casualties. Watch the van drive in, the worker step out, carry each body to the van, board and depart. Simulations exercise a delayed exit, delayed rendering, refusal to spawn in view, ground correction, two casualties and a delayed return to the driver seat. Also test pursuit cornering across a heading change at reduced speed.

# Florinida FR 0.22.1

On an empty car, check that F enters and Numpad 9 marks only the selected car. Switch targets and check the key displayed after rebinding. Test the Buffalo and a traffic-stop runner along an open road, around a corner and through a traffic queue. Check the Pursuit AI speed, model target and active mission in the mod log. The simulation covers continued visual contact more than two kilometres from the scene and renewal of an escape route before the car reaches its endpoint.

# Florinida FR 0.22.0

Check the license camera at both front windows and on foot, including at night. Check sustained flight at cruising speeds, driver and passenger exit orders, officer escort to the transport rear seat, recovery to standing with EMS and a visible coroner. File two charges with different evidence, verify an ID and compare the shift notebook totals with those actions after going off duty.

# Florinida FR 0.21.0

The native interaction tests cover driver and vehicle attachment, label assignment before activation, held input, changing targets, a lost interaction handle, and cleanup. The runtime check verifies the interaction label command and its lock pair in the inert Series X image. In free roam, check the keyboard and controller glyphs beside the driver's window and an empty car, the native Enter Vehicle prompt, the presented license and the subsequent tow request.

# Florinida FR 0.20.1

The siren simulation drives the stock light state through three presses, late and missing light readback, a vehicle with an active siren, civilian vehicles, the passenger seat and ending duty. The release still needs an audible and visual check in a running patrol car on both input devices.

### Native targeting feasibility

The installed ViceHook resolved all five title commands used by the VISE example to register, grant, poll, validate and remove an entity interaction in the cached Series X image. The custom label is a separate VISE feature. Its [prompt helper](https://github.com/letilav0/VISE/blob/main/scripts/lib/prompt_helpers.luau) accepts a vehicle or ped handle. [AI NPCs](https://github.com/AvixWinner/ai-npcs/blob/main/scripts/ai_npcs.luau) uses it for Talk, and the [vehicle example](https://github.com/letilav0/VISE/blob/main/scripts/examples/interaction_prompt.luau) attaches it above a moving car.

A first in-game check should attach one Ask for ID prompt to the selected driver and one Mark for tow prompt to an eligible empty vehicle in separate encounters. Check that the vanilla Enter Vehicle action remains usable, moving to the passenger switches the ID holder, and walking away or ending duty removes the prompt. Label rendering, button priority and controller input still require live verification.

# Florinida FR 0.20.0

Closed-game regressions exercise sustained vehicle flight, the five-second pursuit marker, separate driver and passenger exit orders, ground backup, air-unit sight, medical treatment and crew departure. Recovery tests include a second body at the scene, a responder below the ground surface and refusal of a tilted load. Repeat these scenarios in free roam to confirm real navigation, animation, light, sound and load placement.

## ID card

Open **T → Police services → Ask for ID** on foot or beside an occupied vehicle window. The card should name the selected holder, mark the photo **Unavailable**, and open the matching MDT verification result when you press Enter. The focused tests exercise both entry points and check that opening the card invokes zero camera rays and submits zero screen captures. LARP 1.2.4's known photo natives take the game camera view. The installed SDK and texture indexes supplied no verified route to a portrait of the selected pedestrian.

# Florinida FR 0.19.0

The ID tests cover pending camera rays, an obstructing NPC, a pedestrian model without a named head bone, a stalled first frame and switching between people. D3D12 WARP captured and retained the correct token on RGBA, BGRA, 10-bit and FP16 swap chains. To check a live face, use **T → Police services → Ask for ID** facing a pedestrian, then repeat beside a vehicle window. The FR log records when the face is framed and the render log records the captured token and crop dimensions. Visual recognition on real pedestrians and through vehicle windows still needs a Series X and Series S playtest.

The MDT tests reopen a local database, distinguish convictions from pending charges, acquittals and traffic citations, and exercise warrant issuance, duplicate requests, booking and court disposition. A warrant stays with its named local record across sessions. The same tests cover the person-record, case and warrant-history screens.

Traffic simulations exercise rolling and settled vehicles, missed shoulders, repeated exit orders and reacquisition of the correct occupant. Assistance tests cover queued and duplicate requests, loading and seating crews, prisoner handoff, and resolving the exact marked tow vehicle. Radio input tests cover numeric row selection, conflicting shortcuts, saving, reloading, cancelling and clearing bindings.

In a disposable Series X save, the 0.19.0 candidate accepted a backup request and reported arrival 94 seconds later. A uniformed officer stood beside the player. A request for the medical call patient's ID at two metres exposed a subject-selection bug. The final build adds that assigned patient and the active store clerk to the ID selection checks, and keeps pending portrait ray results for models without a named head bone. Both paths have regression coverage.

# Florinida FR 0.18.1

The closed-game Series X suite passed. The ALPR/lidar simulation checks a moving vehicle at 45 mph, a stationary vehicle at 0 mph, an unreadable plate, an unavailable speed, loss of sight, range, leaving the scanner car and going off duty. The runtime check resolved all 156 native identifiers. Live scanner acquisition and HUD placement in traffic still need a driving check.

# Florinida FR 0.18.0

The release suite builds the plugin with MSVC, exercises all seven assistance choices from the radio and resolves 156 native identifiers against the Series X 1.2.4 image. Scene tests cover medical assignment identity, interrupted treatment, loading, cancellation, safe cleanup, repeated interviews, store clerk streaming and the four dispatch calls. Graphics tests cover five D3D12 WARP cases. Audio checks validate the dispatch WAV and its volume and mute controls. Local Windows speech synthesis produced non-silent PCM with the default and alternate voices.

Fresh installation and upgrade were exercised in disposable Series X and Series S launcher trees. A locked renderer caused the installer to roll back the plugin upgrade. The existing save, cache, records and customized settings survived. The extracted package rebuilt without local artwork or game assets. Series S gameplay was not exercised.

In Series X free roam, patrol backup arrived and its officer left the vehicle. The pilot reported overhead and the helicopter was observed above the officer. At the workshop, the fire engine and its seated driver approached within 21 m. The crew reported suppression and an independent observer confirmed the world fire count reached zero before fixture cleanup. At Arrow Gas the waypoint teleport triggered the medical scene, the patient spawned 85 m before arrival and registered 113/150 health, and speaking at two metres showed a patient-specific reply and follow-up choices.

The medic parked at Arrow Gas and approached on foot. The same patient went from 113 to 150 health, and the radio accepted the outcome report. At the police workshop, a tow truck and a flatbed each winched a separate empty civilian vehicle, departed, and cleared the scene with the vehicle still attached. The coroner collected a deceased pedestrian at 6 m who was absent from the nearby pedestrian list. The crew loaded the body and left with it. The 24/7 dispatch confirmed both suspects inside while the officer was still 64 m from the store.

# Florinida FR 0.17.0

The closed-game suite exercises ID requests on foot and at either window, delayed or occluded portraits, the license card and MDT verdict, and persistent genuine and fake documents. WARP checks the pre-HUD photo capture on RGBA, BGRA, 10-bit and FP16 surfaces. A live playtest is still needed for face framing through car windows.

# Florinida FR 0.16.0

Run the closed-game check against the Series X 1.2.4 playtest. It checks handset and insignia pixels across a resize on a software graphics device, both MDT hotkey edges, plate persistence, traffic AI task transitions, store placement while road nodes are unavailable, and the surveyed PD waypoint fallback. In-game checks still needed include the shop alarm on your audio device, the scene visible through the store entrance, rim and paint appearance, story companion behavior and how a moving driver responds to the siren.

# Florinida FR 0.15.0

The Series X regressions exercise grounded waypoint travel, fleet keys and rims, supported paint and scanner changes, cuffing an injured subject, both traffic-stop outcomes and exit orders, MDT navigation, keypad controls and multi-charge booking. The real title image provides the native registry and vehicle plate reader layout. NPC behavior, visible paint, actual plate characters and shop geometry require a live game.

For a patrol test, use the keypad to stop a driver, approach the car, order occupants out and search. In the MDT, compare the vehicle-ahead lookup with the displayed plate. Cuff a subject, drive to intake, choose two charges and check both hearings. Run the 24/7 from outside the streaming radius and check both suspects are inside.

# Florinida FR 0.14.0

Run tests/check-patrol.ps1 against the Series X playtest folder to build the mod, check native registration, exercise the radio and simulate priority calls and custody. The GPS test uses a real Windows message loop with the stable launcher’s window title.

For the in-game check, try both teleport options, call dispatch for each of the three incidents and approach from beyond 175 metres. Check for a route on acceptance, suspects at about 100 metres, the location marker retiring at 40 metres, a fleeing driver on Route 1 and two suspects on the shop floor. Request a fresh marked car and listen for its siren. Escort an injured, living cuffed subject. For a traffic stop, follow a civilian vehicle, signal it through Police services, run the stopped driver’s ID and dismiss them back into traffic.

# Florinida FR 0.13.4

From the project folder, run `powershell -ExecutionPolicy Bypass -File .\tests\check-patrol.ps1 -LarpFolder "<playtest folder>"`. This builds the package, loads the title image without entering the game, checks ViceHook registration and runs the scripted regressions.

The 0.13.4 loader check passed on the patched 1.2.4 Series X playtest image and the existing Series S fixture. Both use the same Scarlett title image. Each resolved 101 of 101 native IDs and registered both mod callbacks. The custody, dispatch, radio, MDT and GPS simulations passed. Neither profile has a live 0.13.4 playtest yet.

### In-game checks still needed on LARP 1.2.4

- Start at least 175 m from Arrow Gas. Go on duty with **T**, choose **Dispatch board → Shots fired**, accept and drive in. Look for the marked suspect before arrival. The mod log records the distance at which placement was confirmed.
- Repeat with **Store alarm**. Drive past first, then approach the 24/7 entrance on foot. Verify that the robbers wait during the drive-by. Once you see one on foot, one should run and the accomplice should surrender or engage with a weapon. Repeat with the second robber behind a shelf. Check the runner’s duffel and cleanup after custody or clearance. If streaming is delayed, check the radio's reason and verify that **Mark arrival** keeps you en route until both actors exist.
- Take **Vehicle pursuit**. Check that the moving marker disappears five seconds after flight starts, including with a helicopter overhead. Follow for more than 600 m, toggle the cruiser siren, then test a disabled Buffalo or loss of contact. Check the disposition against what happened and clear the call.
- Cuff and escort a subject to the right rear door of a parked Montagne. Put them in, enter the driver's seat, drive, then book them at jail. Repeat with the left door and with an occupied rear seat to check that another passenger keeps their seat.

# Florinida FR 0.13.3

Radius tests cover scene streaming at 175 metres, no suspects at 101 metres, and placement at 100 metres. The store test delays the navigation floor while the officer remains outside and checks for two distinct actors and interior-pin cleanup. A live drive is needed to measure placement distance with the actual town streaming workload.

The custody simulation covers a previously driven patrol SUV absent from both on-foot vehicle queries. The priority-scene tests cover the surveyed Arrow Gas position with both navigation queries unavailable and two robbers on a loaded shop floor while the officer is outside. These cases still need a live driving and on-foot playtest.

The duty regression exercised clearing an existing pursuit's stars, reapplying protection on the next script tick, switching player characters, retaining mission-owned immunity and restoring a changed game cap. Subsequent off-duty ticks issued zero native calls from the wanted script. Both Series X and Series S cached images resolved all 91 native IDs and registered the independent duty and patrol scripts. Live free-roam police response is pending on both profiles.

For a free-roam check, acquire a wanted star off duty, use T to go on duty and verify it clears. Repeat the same activity while busy or on a call, then go off duty and verify the police respond to a fresh incident.

# Florinida FR 0.13.0

The radio test opened the MDT, entered a plate with the controller keyboard and physical keys, ran the owner by ID, issued a ticket, filed a charge and reopened each through history and the docket. A clock-controlled check covered pending hearings, conviction, acquittal and immutable results. Two database connections resolved one contact to the same ID. Reopening the on-disk test database preserved a case and its scheduled time.

Series X and Series S cached-image loader checks passed with the same package. Each resolved 88 of 88 native identifiers. The D3D12 WARP early-attachment check passed. Live MDT gameplay and physical controller operation on each profile still require a playtest.

# Florinida FR 0.12.0

The simulated officer targeted a cuffed subject, searched, escorted, crossed to the other side of a parked vehicle and retried a stale seat action. The stale action left the subject attached. Separate checks covered front seating in a two-seater, transport dispatch, pickup driver and passenger seat readback, custody handoff and booking. Callout tests exercised all three robbery plans, both pursuit bailout outcomes, tracking loss, reacquisition and escape. The input tests checked contextual action routing.

The packaged DLL registered with ViceHook against both the Series X and Series S cached title images. All 88 checked native identifiers resolved for each. The D3D12 WARP early-attachment test passed.

Live checks to run on each profile: scale and visibility of target prompts over the social UI, cuff and escort animation alignment, door detection on the Lowline and Montagne, AI pickup navigation from the 24/7 to jail, and the initial five-second blip timeout in traffic. The two cached-image loader checks are independent of these playtests.

# Florinida FR 0.11.0

The custody regression models an attached subject for whom the game returns false for “on foot.” It checks rear seat selection, a two-seat vehicle, booking coordinates and an active arrest task that must finish before fallback cuffs. The priority-call tests simulate spawning both store suspects after an interior becomes available, weapon and combat tasks for the gunman, a driver in the Buffalo, a lost pursuit and a mixed robbery disposition. The radio tests drive all twelve offers, prevent an unresolved priority incident from filing a successful disposition, and exercise requesting relief.

The 0.11.0 DLL registered with ViceHook and resolved all 80 checked native identifiers against each cached Series X and Series S title image. Both folders use Scarlett 1.0.2.1. These are loader checks.

Live visual checks for this release are outstanding. Test officer wrist contact with a weapon drawn and holstered, cuff transitions on both characters, seating at a rear door and booking the same passenger. For dispatch, check liveness of the armed encounter, driving and bailout, and both suspects' positions inside the 24/7 on entry.

# Armory playtest

The player confirmed all six armory items worked in the Series X playtest: Klose K17 service pistol, Shocker stun gun, baton, pump-action shotgun, flashlight and carbine rifle.

# Florinida FR 0.10.0

The radio simulation completed all nine dispatches through the production menu handlers. For each two-stop investigation, it exercised both dispositions, checked the interview and disposition labels sent to the HUD, and attempted to mark the second stop while standing at the first. It also checked the manual dispatch board, automatic offer timing, Busy and phone suppression, GPS retry and offline filing, notebook limits, shift reset and off-duty cleanup.

The patrol simulation checked contact range and map marker recovery. The roadside check skipped the officer's car, occupied vehicles and a moving car. It identified a parked vehicle and removed its marker without deleting the vehicle. Existing fleet, custody and pistol refill tests also passed.

The same release registered and resolved all 68 native identifiers against the cached title images from the Series X and Series S playtest folders. Both use Scarlett 1.0.2.1. A window-message test exercised five GPS operations with the title inactive, including preserving a different waypoint. D3D12 WARP checks passed for early and late attachment, FP16, stale frames and swap-chain recreation. These checks do not exercise live traffic or NPC placement.

Series X has the new binaries installed for the next launch. The ongoing 0.9.0 session was left running. Neither profile has a live end-to-end drive for 0.10.0. To playtest, go on duty, open Dispatch board, pick Hit-and-run at the marina, and accept. Interview the owner, follow the fuel-station lead, broadcast the description, clear the scene and open Shift notebook.

# Florinida FR 0.9.0

* Series X, LARP v1.1.8, 2560 x 1440 and FSR frame generation x2. The renderer attached to the game swap chain. F6 displayed the styled off-duty radio. Period switched to Tools and displayed Show XYZH and Copy current XYZH.
* The crash trace reported a read from 0x5875b5dc, the pistol hash, while ViceHook recorded a fault in 0x29A34B68232D56CB. The [rage.tools catalog](https://raw.githubusercontent.com/ragetools/vi-natives/dist/natives.json) names this SET_AMMO_IN_CLIP. Florinida FR now leaves the magazine to the game. The simulated armory check verifies reserve readback and rejects either magazine call.
* The packaged script registered against the Series X image and all 68 native IDs resolved. The custody, fleet, coordinate and menu-input regressions passed. D3D12 WARP rendered the expected pixels before and after resize, with early and late attachment and FP16 output. Stale frames disappeared.
* Series S has no live test for this release.

# TKFR 0.8.0 | Police station and targeted stops

Series X identified all seven locker entries as ped models. The game rejected the former pistol ID and accepted the Klose K17 and the revised stun gun, shotgun and rifle IDs. The Police Montagne uses configuration 2 of the title’s montagne_police catalog. Verify its rendering and drive it through the workshop. The custody regression tests target identity and cuff application after the arrest task. Series S has no live test for this version.

# TKFR 0.7.5 | Marked police motor pool

On Series X a separate Lowline spawned at the configured station pad. Its initial livery was b96b3fab and its roof slot was empty. After fitting the patrol equipment, the native slot reader returned livery 4e51be6b and roof b7ec0dd7, exactly matching the occupied Key Lento Police Lowline. The test left the original vehicle and its driver in place. In free roam, select the Lowline with E at the station, check the markings, then operate the emergency lights. Light operation, the Stanier and Buffalo presets, and the Series S profile still need a live check.

# TKFR 0.7.4 | On-duty wanted levels and fleet selection

On the isolated Series X image, all 67 patrol native IDs resolved. Regression checks cover clearing stars, enforcing a zero cap during a shift, restoring the prior cap (including zero), and selecting a different model with the arrow keys. In free roam, use F6 to go on duty and check that existing stars clear. At the station pickup, press E, browse the vehicle list, and confirm the highlighted model. Go off duty to test normal wanted behaviour.

The preceding Series X station check confirmed the named blip at the configured coordinates and the player in the Brigade driver seat. Insert ran that single-model diagnostic. The diagnostic has been retired from the playtest.

# TKFR 0.7.3 | Police motor pool

The Series X playtest image resolved 64 of 64 patrol native IDs. The radio regression exercises the station shortcut with and without duty, proximity, and phone access. The custody regression checks the vehicle sprite and pickup coordinates, a blocked pad, a model streaming timeout, release of the streaming request, spawn coordinates and driver-seat confirmation.

For the in-game check, open the pause map at Key Lento Police Dept and look for the car icon named Police Motor Pool. Go on duty, close the radio, walk to the station pickup and press E. Select a vehicle with Enter, confirm the driver seat on the pad, then check TKFR.log for the request and outcome.

# TKFR 0.7.2 | Tools navigation

The input regression verifies that a down/up tap between timer ticks repaints the highlight and that two rapid taps move two rows in order. The input and custody suites passed against the isolated LARP runtime. The permanent DLL requires a fresh game launch.

# TKFR 0.7 | Dispatch contacts

The isolated LARP image check resolved all 61 patrol native IDs and verified the installed ViceHook ped spawner export and script registration. Simulations covered one contact per accepted nearby call, contact cleanup, mission NPC exclusion, short F7/F8 taps with the radio open and closed, arrest confirmation and dispatch acceptance when GPS is unavailable. The GPS harness checked inactive and mismatched destinations, an active matching XY with map elevation zero, and delivery on the title window thread.

Series X and Series S both await a live 0.7 field check. On the ATM call, accept, approach the 24/7 entrance and look for the subject marker. Within 7 metres press F7, then close to within 2.5 metres on foot and press F8. Check for the arrest task and handcuff confirmation. Clear once with the subject free and once with the subject in custody.

# TKFR 0.6 | Custody and station services

The checksum-pinned ViceHook DLL from the Kerosene 0.8.1-alpha LARP distribution recognized LARP's cached Scarlett 1.0.2.1 image. Its scan found 6,820 native handlers, including all 54 IDs referenced by the patrol module. The standalone test loaded the TKFR DLL into this process and checked script registration. The eight inventory, outfit-streaming and map-label function signatures matched the cached image. The test leaves the title uninitialized.

The custody simulation exercises one freeze roll per stop, the arrest-to-cuffed transition, drag gating and detachment, occupied rear seats, front passenger selection in a two-seater, and jail intake with missing and configured coordinates. Radio input, Tools and isolated GPS tests passed. Repeat the patrol checks from the source folder with an isolated LARP folder containing the runtime and cached image.

```powershell
.\tests\check-patrol.ps1 -LarpFolder (Read-Host 'Isolated LARP folder')
```

| Profile | 0.6 verification |
| --- | --- |
| Series X | LARP bound the title with zero missing imports. Field actions await a free-roam playtest. |
| Series S | LARP bound the title with zero missing imports. Field actions await a free-roam playtest. |

The motor pool catalog includes four named base fragments in vehicles_police.rpf, eleven registered chassis with police signs or interior equipment, and three further base models referenced by named police presets. Two fragment names in the police archive were unresolved. Agency liveries and a complete enumeration of every police variant remain unverified. The local archive lists the police belt resources as MetaPed drawable dictionaries. Their name-derived outfit IDs are fitting candidates. Verify the rendered belt on each protagonist before treating either as supported.

For a playtest, go on duty, request and decline a call, then accept another. Check the pause map for the objective and the independent route. Approach an ambient civilian on foot, press F7, then F8 within arm's reach. Look for the arrest animation and the handcuff confirmation before dragging. Test a full back seat, a free rear seat and a two-seater. Once station positions are supplied, book the subject, check the nearby spawn pad, issue each armory item twice and verify ammo, and try a shirt, pants and belt on each protagonist. Close the shift and check removal of the incident and jail markers.

Script and catalog references include the [ViceHook SDK](https://github.com/0x000NULL/vicehook), [VIper layout](https://github.com/viper-community/viper/blob/main/crates/viper-layout/src/game.rs), [Kerosene catalog and LARP runtime distribution](https://github.com/ACDevkit/Kerosene/releases/tag/v0.8.1-alpha) and [ScriptHook VI model and preset references](https://github.com/modpapi/scripthook-vi/tree/main/nativedb/db/1794606036/names).

# TKFR 0.5 | Position and teleport tools

The input test exercised navigation from Off duty to Tools and coordinate entry, the live XYZ toggle, coordinate formatting and parsing, invalid input, and keyboard editing. The isolated GPS test matched the player position vtable slot, both position setters, vehicle lookup and seat component signatures against the cached retail image. Both teleport actions reached the receiving window thread and handled the absence of a live player or waypoint manager.

Series X and Series S live runs of 0.5 were deferred because a play session was already running. The automated checks did not move an instantiated character or vehicle. In free roam, open **F6 → Tools**, turn on **Show XYZ**, copy a position, walk away, then paste it into **TP to coords** and confirm the return. Check **TP to waypoint** on foot and from the driver's seat. Verify that the minimap destination and radio duty state survive travel.

# TKFR 0.4.1 | Scene height, waypoint removal and position capture

On Series X, the player confirmed that accepting the 0.4 fuel-theft call routed to Arrow Gas. A live sample put the player at (-2143.64, -5226.41, 3.51). After scene clearance the active waypoint was still at (-2151.50, -5219.00, 0.00). These are two different horizontal positions. The player sample is not a surveyed elevation for the waypoint.

The 0.4.1 build and input checks passed. The isolated GPS test matched the height map, collision query, waypoint removal and player getter signatures in the local cached image. It delivered place and clear requests to a test window and checked behavior with no initialized manager or player. Series X and Series S both await live 0.4.1 verification.

To check in free roam, capture a position on foot using **F6 → Log my XYZ**. Accept a dispatch and compare its logged waypoint XYZ with a sample taken at the marker. After marking arrival and sending the report, select **Clear scene** and verify the route and destination pin disappear. Repeat once with a replacement waypoint set manually during the call and once with the waypoint already removed.

# TKFR 0.4 | Native dispatch GPS

Accept posts a one-shot request to the owning thread of the local LARP title window. On that thread TKFR validates the retail mapped image, verifies both waypoint function signatures and calls the internal player-waypoint setter. It reads slot zero back and requires an active waypoint within one world unit on both axes before logging acceptance and switching to En route. A failed request keeps the offer open. No map UI, simulated keypresses or external loader is used.

Both profile launchers select the same game title. The current build was checked against the original 1.0.2.1 executable and LARP's cached retail image (matching timestamp, image size, manager getter and setter bytes). In the Series X playtest, a read-only check after the earlier selection of 247 - Key Lento found an active waypoint at (-2003.62, -5352.98, 0). Both store incidents use that location. Remaining landmark positions await road-approach verification.

| Check | Result |
| --- | --- |
| 0.4 build and ZIP | Passed |
| Uninitialized real retail image and thread dispatch | Passed. The Win32 test pumps the posted request on its own window thread and returns the missing-manager result. No title function is called by that test. |
| Confirm inputs | Enter, LMB, Right Arrow, release and hold tests passed. |
| Series X live GPS write and displayed route | Confirmed by the player for the Arrow Gas call |
| Series S live GPS write and displayed route | Awaiting player playtest |

To repeat the delivery check in a VS x64 Native Tools prompt, build tests/gps_delivery.cpp with /EHsc /std:c++17 /DUNICODE /D_UNICODE and user32.lib. Pass the full path to the local LARP cache file larp-image-b99f876b74d4a77f.dll. Test it in a separate process. The input check now links tests/confirm.cpp with gps.cpp, user32.lib and gdi32.lib.

References: [VIper layout](https://github.com/viper-community/viper/blob/main/crates/viper-layout/src/game.rs), [VIper set_waypoint](https://github.com/viper-community/viper/blob/main/crates/viper-rt/src/engine/gameui.rs), [LARP module naming](https://github.com/gamingwithhomie/larp/blob/33974a0/crates/larp-loader/src/prepare.rs), [LARP title window lifecycle](https://github.com/gamingwithhomie/larp/blob/33974a0/crates/larp-hle/src/modules/lifecycle.rs). Coordinate credits are in README.md.

# TKFR 0.3.2 | Radio confirmation

Enter and left-click confirm the current row. Right Arrow and D-pad Right retain their existing actions. The callback regression in tests/confirm.cpp exercised short taps, held-key repeats, and closed-menu pass-through for all three keyboard/mouse inputs. The rebuilt binary has not been playtested in either profile. Existing INIs pick up the extra bindings through defaults.

## Internal destination investigation

The acceptance requirement is to set a native GPS destination in gameplay, with no map navigation or simulated input. The earlier live map-index test set the 247 destination manually and did not verify that capability. No UI automation is included in TKFR.

The [LARP v1.1.8 map integration](https://github.com/gamingwithhomie/larp/blob/33974a0/crates/larp-hle/src/mapmouse.rs) handles an already-open map. The [mod SDK](https://github.com/KillianG/gta6-mod-sdk/blob/main/include/victory_mod_sdk.h) exposes a waypoint output parameter. The inspected [ViceHook natives](https://github.com/0x000NULL/vicehook/blob/main/sdk/inc/natives.h) include waypoint reads, waypoint removal, map blips and route queries. None of these was verified to set an active GPS destination. [Kerosene's locations](https://github.com/ACDevkit/Kerosene/blob/main/data/locations.txt) identify candidate landmarks L341, L1536, L326 and L266. Entrance coordinates and an internal setter on the supported build still need validation.
# TKFR 0.3.1 | Radio visibility

During a Series X playtest at 2560x1440 with FSR 2x, F6 opened the radio and its own window painted correctly, but the game was above it. Assigning the running game window as the radio's owner put the radio above the game. A desktop capture including layered windows showed the Off Duty panel and its highlighted Go on duty row. The fix was applied live without changing duty status or restarting the session.

The packaged source now sets this owner before showing a menu or phone notice. Build succeeded. The live check used the running 0.3 DLL with the owner assigned externally. A fresh game launch with the 0.3.1 binary and a Series S rendering check have not been performed. The earlier keyboard checks verified window state rather than screen composition.

# TKFR 0.3 | The Keys dispatch

The six records in callouts.hpp are the entire dispatch pool. Each has a destination in Key Lento, directions, a distinct on-scene report and a completion message. A shuffled round deals every incident before repeating one. Keeping the active record until clearance, decline or cancellation makes closing the radio safe mid-call. Incident IDs in TKFR.log connect each offer with its subsequent transitions.

The region is specified by landmark. The radio can assign the same town destinations from anywhere the player requests a call. World coordinates, travel distance, NPC generation, object placement and town-boundary detection are outside this build. The residential scene is a fictional report on the street by the starter house. The caller and exact doorstep are roleplay details.

Landmark references used for the scripts: [Key Lento and Route 1 station](https://gta6walk.com/map/?m=p-mariana-county), [24/7 market](https://gtatown.com/locations/24-7-supermarket), [in-store ATM screenshot](https://allthings.how/gta-6-atm-locations/), [house and marina](https://gtamap.io/?m=game-horde). These are map references, not player-space coordinate measurements.

Release DLL SHA-256: C7545E370A98209D54BA2AAB2D1FD0B31D9D45E8D8809A667C925B35C34F5F7D.

## 0.3 profile results

| Isolated profile | Actual result |
| --- | --- |
| Series X | Passed all six radio flows from offer through arrival, report and clearance. Declined the seventh offer. |
| Series S | Passed the same checks with the same packaged DLL and INI. |

Both log checks found six distinct incident IDs in the first six offers, consistent IDs across all phases, and no back-to-back repeat across rounds. Closing and reopening the radio preserved each accepted call. These were keyboard tests in the actual LARP game windows. Routes and physical destinations have not been driven in this test.

## Previous release (0.2)

Tested 2026-12-06 using LARP v1.1.8 Windows NVIDIA Stable, commit 33974a0. BUILD.txt and the test executable agreed on SHA-256 AB25A9757FC4477A574C9B1D29A83066D6D51CC885A3D79D8DE054E2EA41EA40. The final tested radio DLL hash is 97C4367C664D9DE5F5E6F6E2EA73BEE3FE51750480F6CAEC14B68147867D88C9.

| Isolated game profile | Keyboard and visible radio | Phone input |
| --- | --- | --- |
| Series X | Passed | Passed default Up and Backspace guard |
| Series S | Passed | Passed default Up and Backspace guard |

Both launchers used the same DLL and INI extracted from the ZIP. Each check ran with a focused window from the isolated LARP game process. The radio started hidden and off duty. F6 opened and closed it without changing status. Right selected actions, Down selected Busy and Decline, Up wrapped to Go off duty, and Left closed the menu. Busy and En route survived a close/reopen. Both runs completed request, decline, request, accept, arrival, clear and off duty. The separate install used copies of launcher settings, caches and story data.

The keyboard test queried GetAsyncKeyState while Up was down. It was clear during radio navigation and set when the radio was closed. After the latter press, F6 showed the phone warning until Backspace. This verifies input routing at the API used by LARP; the test did not visually inspect a phone in live story gameplay.

The pad test loaded the packaged DLL in a standalone Windows host, supplied a simulated v1 trainer menu page, and exercised both sticks, all D-pad directions and B. It checked menu captions, visibility and the ownership flag across open/close. Physical controller input, actual phone rendering, nested phone apps, scripted phone opens and driving the bridge route have not been playtested.

To repeat the pad check, use a disposable directory with pad.cpp from tests, TKFR.dll and TKFR.ini. In a VS x64 Native Tools prompt, compile with `cl /EHsc /W4 /WX pad.cpp user32.lib` and run `pad.exe` with its window in focus. The test writes TKFR.log beside its DLL.

## Verified integration points

The execute path calls load_all before running the title. The loader scans the root mods directory before the bin and local app data mod directories, deduplicates filenames and calls LoadLibraryW. The examples document WorldSmith and Z-ROX. No player-position or phone-visible callback was identified in that loader.

[Loader](https://github.com/gamingwithhomie/larp/blob/33974a0/apps/larp/src/mods.rs) · [Entry point](https://github.com/gamingwithhomie/larp/blob/33974a0/apps/larp/src/main.rs) · [Trainer examples](https://github.com/gamingwithhomie/larp/blob/33974a0/docs/controls-and-input.md)

GameInput polls host pads, publishes their combined buttons through menu_share::exchange and excludes the menu-button mask while menu_open and heartbeat are active. Keyboard state is read separately and merged later. TKFR checks the shared page mapping, signature, version and open flag, refreshes its heartbeat, consumes configured keyboard inputs while the radio is open and closes on focus loss. The page supports one trainer menu at a time. Phone lockout uses the configured input pair, so it cannot identify an already-visible phone independently of the player's buttons.

[GameInput and menu_share](https://github.com/gamingwithhomie/larp/blob/33974a0/crates/larp-hle/src/modules/gameinput.rs) · [Keyboard bindings](https://github.com/gamingwithhomie/larp/blob/33974a0/crates/larp-hle/src/modules/gameinput/mouse.rs)





