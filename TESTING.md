# Florinida FR 0.8.1 testing

**Status.** Test builds of the 0.8.1 changes were played on VODKA with keyboard and mouse. Both launcher probes resolve 329 of 329 identifiers and the input suite passes. The custody suite now runs to the end and reports 396 failures, all present in 0.8.0. Most come from traffic stops: the simulated world returns no ground, so every roadside spot is refused. Treat 396 as the baseline and look for anything new. Rerun every check below on the exact release files. The [open checks](RELEASE-NOTES.md#known-issues-and-open-checks) list what still needs live play.

0.8.0 uses CopHolster 0.7.8 transfer and recovery logic. [Run the combined shift](PLAYTEST.md#combined-shift) after offline checks. The simulations cannot confirm real pathfinding, layout streaming, controller feel or animation quality.

For controls, call descriptions and player workarounds, see the [field guide](PLAYTEST.md). For changes in the public package, see the [release notes](RELEASE-NOTES.md).

## Local dispatcher build

Try patrol, air support, EMS and fire with each callsign. Check the radio menu and a bound shortcut. Each accepted request should produce one spoken response naming the selected unit and requested service. A duplicate, unavailable service or failed deployment should never announce a new responder.

For visible cuffs, compare two prisoners at idle, during escort and after transport. Match each `Custody / cuff prop / ped` entry to the same prisoner. Watch for a centered chain after the pose settles, then release one prisoner and verify the other keeps their cuffs. A rigid pair cannot span every pose. A logged fit alone does not verify the visual result.

The source repository includes `assets/audio/Florinida FR.dispatch`. The build embeds it in the plugin by default. Use `-DispatchBank` to test a different local bank. The release ZIP contains the compiled audio inside the DLL. Use the GitHub source checkout for a full rebuild.

With a bank, check the startup log for `Dispatch / Pocket TTS voice bank loaded`. The test reads the compiled resource and writes WAV previews to `out/patrol-test`. In game, accept a call, run a manual plate check and an ID check, then request EMS. Compare each spoken result with the radio log. The automatic plate feed should remain quiet. Civilian conversations use local clips when available and can fall back to Windows speech. Set `PocketDispatch=0` in `[Audio]` to compare the original dispatcher after restarting.

## What the results cover

**0.7.0 Main with CopHolster 0.7.5.** The simulated controls and native calls passed checks for a single toggle per press, walking and standing filters, quick draw, normal draw timing and cancellation. Confirm hand placement, walking and weapon transfer in game on Cop Jason, Cop Lucia and a station police model.

**Earlier tackle baseline.** An earlier 0.7.0 development run used VODKA 0.7.0 on Series X and exited cleanly. 0.8.0 changes these timings. Four of six tackle attempts reached cuff confirmation. In those four, both clips showed matching progress at officer release, 1.958–1.990 seconds before prone V2 finished. The two incomplete attempts lost staging or failed the prone transition. This run did not exercise V1 or breakout. All three issued Lowlines were parked units. Fresh player spawns need separate verification.

**0.6.0.** The release omits the experimental roadblock, draw animation and holster refresh. Verify that the assistance list ends with Cancel recovery. Check the street table beside the plugin, callsign audio, dispatch settings, Arrow Gas and both locker outfits. Series X development tests used VODKA 0.7.0. Earlier field results below describe their respective builds.

**0.5.5.** On VODKA 0.7.0 Series X, one development session used a forced waiting driver for three store calls. Each surveyed bay produced a seated driver, boarding and pursuit. The later 130 m car placement and 50 m crew response were tested with simulated positions. The standard release uses a 90% driver roll. Check the actual driver seating distance separately from the first placement attempt.

The same session recorded seven verified corrections to Jason's profile. The game closed before an off-duty release was logged. Three cuff attempts skipped the paired animation and three hook dispatches ended without a load. That release used earlier cuffing and lighting code, plus later tow changes tested against simulated stalls, traffic and covered parking. A successful hook test requires the truck to leave with the marked vehicle attached.

**0.5.1.1 Frontier compatibility.** The [launcher](https://git.gtahub.st/cuddlyblanket/larp-frontier/src/commit/97bc033335206a698e74b3e8f0802a0168228841/package/bin/launch.ps1#L957) reads the installation's `env.ini` at startup. [Frontier defaults](https://git.gtahub.st/cuddlyblanket/larp-frontier/src/commit/97bc033335206a698e74b3e8f0802a0168228841/docs/environment-variables.md#L109) leave the optional controller page disabled. Setup tests use disposable launcher layouts. The menu harness checks duty and keyboard navigation with no page, delayed registration, an unsupported version and another menu already open. Verify Frontier startup and physical controls in game separately.

**December 15, 2026.** The 0.5.1 release combined dispatch changes with a single plugin and HUD for LARP and VODKA. Setup recognizes `series-x.cmd` or `series-s.cmd` for LARP and `vodka.exe` for VODKA. Without ViceMenu, fresh installs default to ViceHook 0.3.2 on LARP or 0.3.3 on VODKA. With official ViceMenu 0.9.0 or 0.9.1 in the selected mods folder, Setup downloads [ViceHook 0.9.1](https://github.com/0x000NULL/vicehook/releases/tag/v0.9.1) if the DLL is missing. If Setup recognizes a conflicting 0.3.2 or 0.3.3 DLL from Florinida FR, choose **Repair** to save the old DLL as `mods/ViceHook.dll.<id>.bak` and install 0.9.1. **Cancel** leaves the files alone.

At runtime, the [input adapter](patrol/menu-input.hpp) identifies the host executable. LARP and Frontier use keyboard and mouse when the optional trainer page is absent. VODKA uses a local menu and reads controller input through ViceHook. The [VODKA 0.7.3 executable name](https://github.com/skuza-oss/vodka/blob/v0.7.3/apps/larp/Cargo.toml#L10-L12) and [window caption format](https://github.com/skuza-oss/vodka/blob/v0.7.3/crates/larp-gpu/src/host.rs#L16035-L16045) match the names used by the checks. A player on VODKA 0.7.3 confirmed radio access, duty and an active Stabbing call after manually reinstalling ViceHook. The exact DLL version and console profile were not reported. In separate offline checks, ViceHook 0.9.1 loaded ViceMenu 0.9.0 and 0.9.1 alongside the unchanged Florinida FR plugin in both launcher harnesses. All 261 native IDs resolved. The reporter did not test the Repair button.

The gameplay code targets Scarlett **1.0.2.1**. The runtime version check in [patrol.cpp](patrol.cpp) expects `0x6af783d4`. The image checks in [gps.cpp](gps.cpp) also validate the loaded image. Earlier Series X and Series S fixtures shared this title image. Recognizing a launcher folder, resolving native IDs and completing an in-game shift are separate results. Other title builds and profile-specific performance remain unverified.

### Earlier field evidence and 0.5.1 retests

These observations come from a development build on **VODKA 0.7.0, Series X**, on December 14, 2026 (UTC). That build had its own input adapter. The public 0.5.0 build used LARP input.

| Feature | Observation | Next check |
| --- | --- | --- |
| VODKA radio | A player using the public 0.5.0 build on VODKA 0.7.3 saw the LARP trainer warning while trying to go on duty. An offline test reproduced the warning without a trainer page. | Check the selected host in the log. Open the radio, go on duty, close it and reopen it. Confirm that the game regains normal controls after closing. |
| Stolen car | The Futo at (-2655.993, -6355.917) logged an obstruction 13 times over roughly a minute. A Bison at (-2566.402, -6238.235) also hit a blocked spot. | After two blocked checks, watch for `alternate lane` and `vehicle and driver seat confirmed`. The first four lane searches stay within 40 m. Later searches allow 75 m. Verify the model, driver and marker. Full lanes can still delay placement. |
| Shots fired | One call requested eight suspects. The player reported some leaving the encounter. The original log did not capture the reason. | Match each `KL-SHOTS / actor` retry to a suspect. Only confirmed flight after leaving the encounter should trigger recovery. Retries are spaced about 3.5 seconds after the first and 10 seconds after later ones, with no fixed limit. Make sure surrendered, detained and released people stay out of it. |
| Stabbing | That build used a 40 m trigger. One placement was logged at about 9 m. The scene progressed to custody. | Approach from outside 100 m. Placement is now eligible at 100 m. Compare the first visible people, the logged placement distance and the separate 40 m arrival. Streaming and finding a valid surface can delay placement. |
| Earlier patrol tests | Marked backup, prisoner pickup, EMS recovery and flatbed loading worked in recent playtests. Cuff timing, right-wrist-only cuffs, lighting and hook recovery still had mixed results. | Repeat the observable steps below on the installed release. Treat the older results as a baseline. |

### Offline evidence

The 0.5.1 development checks resolved **261 of 261** native identifiers against the cached image. 0.8.0 uses more natives, so record the count from the release run. That establishes lookup availability. Each action still needs a gameplay check for correct arguments, timing and visible results.

- **Input.** The [menu harness](tests/menu-host.inc) runs under each host filename with simulated key presses. It exercises **T → Go on duty → Enter → Available**, closing and reopening the radio. It exercises LARP with and without the optional controller page. The VODKA path also simulates controller toggling and release of controller navigation. This leaves actual hardware, focus changes and other mods to the live pass.
- **Controller bindings (0.8.0).** [Controller binding checks](tests/controller-bindings.inc) drive the radio tick with a scripted pad: F3 or controller Y starts binding, capture waits for released buttons, a tap of Y cancels and a one-second hold clears only the controller binding. They cover `[Controller]` and `[RadioPad]` save and reload, routing with the radio open and closed, conflicts (nested chords, D-pad Left/Right, navigation, Y), a failed write, pad loss and no late press after capture.
- **Action wheel (0.8.0).** [Direction](tests/radial-direction.inc), [wheel layout](tests/radio-radial.inc) and [radio input](tests/radial-input.inc) checks cover the defaults (hold **Y**, or **LB + left-stick click**), a tap and a neutral release sending nothing, one send on release, Esc and B cancel, the MDT slot, menu, duty and other-menu blocks, fresh presses after an abort, a disconnected or stale pad, and no phone latch, quick action, Talk shortcut or D-pad action while open. Talk is also a wheel choice and opens the same conversation as the prompt. Rendering, hardware feel and the game's own use of Y and the D-pad need the live pass.
- **K9 Patrol (0.8.0).** [K9 radio checks](tests/k9-radio.inc) use a status and command seam. They cover entry from Police services and a traffic stop, all 16 commands in order with the displayed status (including Heal K9), a generic refusal note that never shows the dog's state as the reason, on-duty gating, lethal attack only from its named row, F3 and controller shortcuts with the radio closed, reload of K9 shortcuts and no E or F9 takeover. [K9 wheel checks](tests/k9-wheel.inc) cover the wheel's K9 page. The dog's behavior needs the live pass.
- **Dispatch and placement.** The [stolen car simulations](tests/stolen-spawn.inc) cover 16 models × 17 locations with brief obstructions and streaming delays. Persistent obstructions at 2 m and 72 m add 544 cases. These check missing roads, elevated lanes, blocked lanes, the expanded search boundary and marker position. Traffic density and actual road geometry still need field checks.
- **Variation.** Seeded runs made 160,000 selections per variable call type. Each type has its own location shuffle. Two consecutive cars can be identical because model selection is independent. See [call locations](callouts.hpp) and [vehicle choices](patrol/stolen-cars.hpp).
- **Actors and cleanup.** [Actor simulations](tests/incident-actors.inc) cover stale requests for 15 suspects clamped to five, reduced placement space, exterior robbery cleanup, confirmed flight, retry spacing, custody exemptions, the 101 m and 100 m placement boundary, civilian eligibility for EMS and cleanup. They cannot establish pathfinding, flight behavior or frame rate on a busy street.
- **Records.** The simulated ticket, evidence, booking and persistence paths cover the expanded [MDT catalog](mdt.hpp). Verify the same person and case after a live restart.
- **Map markers (0.8.0).** [Map marker checks](tests/map-markers.inc), the custody station checks, [Arrow Gas](tests/gas-service.inc) and [recovery](tests/recovery.inc) cover the native order (create, sprite, colour, scale) on creation and recreation. They also cover the department blip from beyond 110 m, service icons inside 90 m, the jail rules, relocated and blank sites, and optional natives that are missing or refused. Check icon colours, sizes and the popup name live. The colour and scale natives come from the VISE 1.0.2.1 profile; VISE itself is not required.

## Repeatable live checks

Use a separate save and identify the profile, launcher version, game version, mod startup line and any other active plugins. Run each pass with one profile at a time. Record the last successful step and what failed. A radio acknowledgement alone is insufficient for a unit arrival or completed action.

1. **First launch and input.** Verify `Input / LARP` or `Input / VODKA` in the latest startup log. Open the radio with T and choose Go on duty. Check for Available. Close and reopen with both stick clicks. Check arrow and D-pad navigation, back, mouse selection and rebinding. Confirm normal phone and vehicle controls return after closing. On an upgrade, verify that custom bindings survived. Bind one radio row with F3 and another with controller Y, then cancel, clear and restart to confirm both reload. Hold Y on foot, in a patrol car, at a traffic stop and in a pursuit: check the wheel draws, aims with the mouse and arrows, sends once on release and that walking continues. Repeat with LB + left-stick click, the right stick and D-pad, then B, a pad disconnect and alt-tab while open. Nothing may fire, and the phone, X (LARP shoot, VODKA shoulder swap) and normal pad controls must return afterwards.
2. **Station and vehicle.** Go on duty and set busy. Collect one Lowline and one Montagne in turn. Check markings, roof equipment and wheel choice after driving away. Request backup several times and compare both types to the motor pool. A 50/50 draw allows repeats.
3. **Emergency lighting.** Check the Lowline and Montagne separately. Compare the profile result in VIbrantFR.log with the mask in Florinida FR.log. Check F2 and direct radio selection in Code 2 and Code 3. Verify visible front and rear changes, N returning to Code 1 and stock lighting after exit. A preset request alone does not confirm lamp direction. Verify no second panel, custom wash or brightness shortcut appears.
4. **Traffic and records.** Stop a vehicle, check a driver's ID and run the plate. Compare driver and registered owner. Check the portrait at a window and on foot. Issue a ticket and reopen it. End the stop, confirm the driver moves and try another stop. Compare a fleeing driver with the Stolen car pursuit.
5. **Dispatch.** Set available and check the five entries on the dispatch board. Run the three variable calls using the field checks above. For Store alarm, record store hours, door access, indoor actors, alarm direction and cleanup. For Medical assist, check patient recovery at Arrow Gas. Clear one scene normally and stand down on another. Look for lingering markers, sounds or tasks.
6. **Custody and handoff.** Try two people, approaching from behind and at an angle. Record raised hands, alignment, paired playback, wrist props and custody state separately. Walk around a corner. Request transport for one and watch the guard load the prisoner and drive away. Book the other at intake with separate evidence for each charge.
7. **Services.** Check that EMS reaches each patient and that anyone reported recovered visibly gets up. Check a coroner collection, fire response and air support. Mark an empty car at the hood or side, then verify the trunk prompt stays clear. Try a hook truck with an obstructed front and a flatbed at an angle. Record arrival, actual attachment and departure separately.
8. **K9 (joint check with DutchxArms).** Disable the standalone K9 Patrol script first. On duty, spawn a dog on foot. Check for the police vest and the outfit confirmation in the log, then dismiss it and adopt a dressed Malinois. The adopted dog should retain its appearance. Check follow, stay, sit, lie down, recall to heel, both follow distances and auto ride. Injure the dog and use Heal K9; confirm its health is restored. Load the dog, exit it, and check that a prisoner and the dog never share a seat. Aim with the radio open, then track, contain and tackle one suspect through cuffing. Use the lethal attack row once on a target. Repeat with closed-radio shortcuts, controller Y bindings and the wheel's K9 page (K or A). Then go off duty and confirm the dog is gone. Record the first failed step, the dog's status line and any refusal reply.
9. **End of shift.** Go off duty, check the notebook and confirm normal Story Mode behavior returns. Restart with the same installation, reopen the MDT and check history and the docket after the configured hearing delay.

## Building and checking a candidate

Use Windows x64, Windows PowerShell 5.1, Visual Studio C++ x64 build tools with C++17 support, the Windows SDK including the resource compiler and the .NET Framework 4.x x64 C# compiler. Run from the source root. The build includes the handset and seal resources.

```powershell
.\build.ps1
```

The output directory contains `Florinida FR.dll`, `FlorinidaHud.renderer`, `Florinida FR.zip` and `FlorinidaFR-Setup-0.8.1.exe`. Build the ZIP and installer together so they carry the same gameplay files. To include the VIbrant companion used by Main, pass `-VibrantZig` with the path to zig.exe to the build script.

For a two-launcher check, prepare both test folders with the supported cached image at `cache\images\larp-image-b99f876b74d4a77f.dll` and the corresponding verified `mods\ViceHook.dll`. The setup tests use 0.3.2 for LARP and 0.3.3 for VODKA. The patrol script rebuilds the package. Run it **before** inspecting or approving final artifact hashes.

```powershell
$launcher = Read-Host 'Test LARP folder'
$vodka = Read-Host 'Test VODKA folder'
$mods = Join-Path $launcher 'mods'
.\tests\check-patrol.ps1 -LarpFolder $launcher -VodkaFolder $vodka
.\tests\check-setup.ps1 -ReferenceMods $mods -VodkaReferenceMods (Join-Path $vodka 'mods')
powershell.exe -NoProfile -STA -File .\tests\check-setup-window.ps1 -ReferenceMods $mods -VodkaReferenceMods (Join-Path $vodka 'mods')
```

| Check | What it establishes |
| --- | --- |
| `tests/check-patrol.ps1` | Cached-image registration and native lookup, simulated patrol and input, recovery, audio, GPS delivery and D3D12 WARP renderer tests. WARP is software rendering. |
| `tests/check-setup.ps1` | Installer behavior against disposable launcher folders. The reference runtime must match the hash accepted by the fixture. |
| `tests/check-setup-window.ps1` | WinForms actions in a single-threaded apartment. Also inspect the actual packaged window and exercise its controls manually. |

For the ViceMenu checks, extract the official releases into `0.9.0/bin` and `0.9.1/bin` under a common directory. Pass that parent path with `-ViceHookReleases` to both setup tests. Add `-TestRepairDownload` to the window test to exercise the verified download after testing Cancel. The optional CLI repair uses `--repair-vicehook --update <launcher-folder>`.

Check fresh install and update separately on each launcher. Confirm the displayed release number and launcher. Verify that both installations use identical plugin and HUD files. Check that updates preserve the existing runtime, records, custom controls and station settings. Check the missing lighting default. Confirm uninstall behavior using disposable data. Test the bug report draft without posting a public issue.

An independent reviewer should exercise the exact candidate and record the outcome plus both hashes. A rebuild requires another review. Compare the downloads after publication with those approved hashes.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath 'out\Florinida FR.zip','out\FlorinidaFR-Setup-0.8.1.exe'
```

## Diagnostics

Start with the installer’s **Create bug report** action. Add the profile, exact local time and steps to reproduce. Review the draft before posting. If the draft was shortened, **Save full diagnostics** allows a local review. Remove private information before sharing.

- `mods/Florinida FR.log` records the mod build, requests and observed gameplay state.
- `mods/Florinida FR-render.log` helps diagnose the overlay, portrait capture and light sampling.
- `mods/ViceHook.log` helps check registration and runtime faults.

For a crash, retain the final log entries and identify the last visible action. A nearby line in a log alone cannot establish the cause.

## 0.3 profile results

In the earlier 0.3 keyboard checks, both isolated LARP profiles completed six radio flows through offer, arrival, report and clearance, then declined a seventh offer. Both used the same packaged DLL and settings. Those historical checks predate the current call list, renderer and custody changes.

## Technical and map references

See [credits](CREDITS.md) and [patrol notices](patrol/NOTICE.md) for attribution and licenses. These references informed development. The checks above identify which behaviors were exercised.

- **Runtime and identifiers** · [ViceHook SDK](https://github.com/0x000NULL/vicehook) · [Native declarations](https://github.com/0x000NULL/vicehook/blob/main/sdk/inc/natives.h) · [Trace sampling](https://github.com/0x000NULL/vicehook/blob/v0.3.2/src/trace.cpp) · [Kerosene distribution](https://github.com/ACDevkit/Kerosene/releases/tag/v0.8.1-alpha) · [ScriptHook VI model and preset references](https://github.com/modpapi/scripthook-vi/tree/main/nativedb/db/1794606036/names) · [rage.tools catalog](https://raw.githubusercontent.com/ragetools/vi-natives/dist/natives.json)
- **Interaction prompts** · [VISE prompt helper](https://github.com/letilav0/VISE/blob/main/scripts/lib/prompt_helpers.luau) · [Vehicle example](https://github.com/letilav0/VISE/blob/main/scripts/examples/interaction_prompt.luau) · [AI NPCs](https://github.com/AvixWinner/ai-npcs/blob/main/scripts/ai_npcs.luau)
- **Title and waypoint integration** · [VIper layout](https://github.com/viper-community/viper/blob/main/crates/viper-layout/src/game.rs) · [VIper waypoint implementation](https://github.com/viper-community/viper/blob/main/crates/viper-rt/src/engine/gameui.rs) · [Mod SDK](https://github.com/KillianG/gta6-mod-sdk/blob/main/include/victory_mod_sdk.h) · [LARP module naming](https://github.com/gamingwithhomie/larp/blob/33974a0/crates/larp-loader/src/prepare.rs) · [Title window lifecycle](https://github.com/gamingwithhomie/larp/blob/33974a0/crates/larp-hle/src/modules/lifecycle.rs) · [Map integration](https://github.com/gamingwithhomie/larp/blob/33974a0/crates/larp-hle/src/mapmouse.rs)
- **LARP loading and input** · [Loader](https://github.com/gamingwithhomie/larp/blob/33974a0/apps/larp/src/mods.rs) · [Entry point](https://github.com/gamingwithhomie/larp/blob/33974a0/apps/larp/src/main.rs) · [Trainer examples](https://github.com/gamingwithhomie/larp/blob/33974a0/docs/controls-and-input.md) · [GameInput](https://github.com/gamingwithhomie/larp/blob/33974a0/crates/larp-hle/src/modules/gameinput.rs) · [Keyboard bindings](https://github.com/gamingwithhomie/larp/blob/33974a0/crates/larp-hle/src/modules/gameinput/mouse.rs)
- **Landmark references** · [Kerosene locations](https://github.com/ACDevkit/Kerosene/blob/main/data/locations.txt) · [Key Lento and Route 1 station](https://gta6walk.com/map/?m=p-mariana-county) · [24/7 market](https://gtatown.com/locations/24-7-supermarket) · [In-store ATM screenshot](https://allthings.how/gta-6-atm-locations/) · [House and marina](https://gtamap.io/?m=game-horde)
