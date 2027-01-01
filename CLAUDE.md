# Florinida FR | Claude Code

Use this file at the repository root beside `build.ps1`. Start with `git status --short --branch` and inspect the relevant diff. Preserve other contributors' work. When resuming a session, recheck the branch, build and last verified result before acting on the handoff.

## Project and scope

Florinida FR (FFR) is a Windows x64 GTA VI single-player police mod. The player goes on duty, responds to dispatch, conducts traffic stops, takes people into custody and manages cases in the mobile data terminal (MDT).

This guide describes **1.1.0**. Check the current branch's [README](README.md) for controls and supported builds, [release notes](RELEASE-NOTES.md) for known limits and [contributing guide](CONTRIBUTING.md) for PR expectations. Keep shared guidance in `AGENTS.md` and `CLAUDE.md` aligned when both exist. Either file works independently.

## Investigate before editing

1. State the expected result and the first observed failure. Identify the loaded build, launcher, hook, player model, duty state, input binding and relevant settings. Check prior attempts and timestamped logs. Rule out stale or duplicate plugins.
2. Trace one action from input through the queued request, script tick, native result and visible outcome. Compare with a working path on this build. Choose the smallest check that distinguishes competing explanations.
3. If evidence is missing, log the transition, target, reason and result once per change. Avoid per-frame spam. Change one cause at a time. Add a regression case that fails on the previous behavior. Repeat a live test only when new evidence or a changed condition justifies it.

## Reuse and stabilization

- Follow the [stabilization order](ROADMAP-0.8.0.md#stabilization-order). Defer new features until the core workflows pass in normal play and remaining issues are triaged.
- Before implementing a feature or fixing a regression, check the current FFR implementation and tests. Search the local Florinida Research Library for the matching game image, then look for a working community example using the same launcher, hook and actor type. Check upstream only when local evidence is missing or stale. Stop searching once a small test can settle the question.
- Keep a short evidence note in the development handoff. Record the symptom, version, reference path or URL and revision, call order, prerequisites, ownership, cleanup and the first difference in FFR. Distinguish an observed working path from a name or hash match. Reuse compatible code when permitted and preserve credits. Otherwise adapt the documented behavior. Explain any need for a new implementation.
- During stabilization, work through one failing flow at a time. Start from a reproducible baseline, capture the first divergence, make a focused correction and test the old and new behaviors. Cover interruption and cleanup. Use the existing scenario harness and Animation Reviewer before requesting live play. Group remaining live checks into one short shift. Report offline results and gameplay confirmation separately.
- Keep private test tools and their sources, patches, trace logs and binaries outside the release tree. Apply them only to a disposable copy of the matching candidate. When promoting, rebuild from the clean release source. Verify the packaged source list, ZIP, installer payload and binaries exclude private tools. Never publish a copy of the test profile.

## Where changes belong

| Area | Start here | Compatibility to preserve |
| --- | --- | --- |
| Input, radio and MDT | `radio.cpp`, `radio-hotkeys.inc`, `mdt.hpp`, `patrol.hpp` | Append action IDs. Preserve rebinds, menu focus and one action per press. Default N tackles on foot and controls sirens in a vehicle. |
| World and custody | `patrol.cpp`, `patrol/focus-actions.inc`, `patrol/world-interaction.inc`, `patrol/tackle.inc` | Keep the native Talk prompt on R and preserve the H shortcut. Normal cuffing follows Freeze or a stopped suspect. Tackle has its own entry. Keep all eight angle pairs synchronized and roll breakout once per attempt. |
| Traffic and fleet | `patrol/traffic-stop.inc`, `patrol/vehicle-pursuit.inc`, `patrol/roadblock.inc`, `patrol/fleet-service.inc` | Keep stop placement separate from pursuit routing. Use suspect position and heading for roadblocks. Verify department paint and livery after spawn. |
| Duty equipment | `patrol/duty-profile.inc`, `patrol/jason-locker.inc`, `patrol/locker-visual.inc`, `patrol/gear-visual.inc` | Check Jason, Lucia and police peds. Distinguish weapon inventory, equipped state and belt visual. Check walking, vehicle exit and off-duty restoration. |
| GPS, HUD and lights | `gps.cpp`, `renderer/api.h`, `renderer/bridge.cpp`, `vibrant/` | Preserve the renderer interface and optional lighting path. F2 cycles patterns. Missing lighting support must leave patrol usable. |

## Example of adding a control

Follow `QuickReady` end to end before adding a similar action.

1. Match the key, default and conflict handling in `radio.cpp` with the shipped `Florinida FR.ini`. Keep existing enum values stable and insert new key entries before `Count`.
2. Trace `readyAllowed()` and `patrol::send(patrol::Action::ReadyStance)` into `patrol.cpp`. The handler sets `lockerVisual.readyRequest`. The tick in `patrol/locker-visual.inc` owns playback and cleanup.
3. Cover the binding and the resulting state separately. See `tests/radio-hotkeys.inc` and `tests/locker-visual.inc`. Check held keys, rebinding, menus, off duty and loss of eligibility. Update the controls table.

Coordinate edits to shared enums, key tables and package lists with other developers. Before merging, recheck the combined diff for duplicate IDs, conflicting bindings and missing files.

## Calling the game safely

- The core DLL builds `radio.cpp`, `gps.cpp` and `patrol.cpp` as C++17 with `/W4 /WX`. Trace the owning `#include` before editing an `.inc` fragment. Keep its inclusion order and scope.
- Submit work through `patrol::send`, `sendField` or `sendTarget` as appropriate. Pass the displayed target through unchanged. Run gameplay natives on the registered ViceHook script fiber. Keep them out of UI, renderer, worker threads and `DllMain`. Never hold a lock across a yield.
- Use typed wrappers in `patrol/natives.hpp` and `vh::invoke` in `patrol/bridge.hpp`. Verify the native ID, argument order and return type against the matching SDK and a working example. Handle unavailable natives (`vh::Missing`). Keep game version and image checks intact.
- Follow `patrol/types.h`. Ped, vehicle and object references each occupy **two 64-bit cells**. A Vector3 packs x/y then z/padding. In a mock of `(Ped, dict, clip)`, the dictionary starts at `args[2]`. Use `invoke<bool>` for boolean results so stale upper bytes cannot turn false into true.
- A nonzero handle can be stale. After a tick or yield, recheck shift, entity existence, identity and relevant driver, seat or actor state. If focus moved from A to B, cancel A's stale request. Never redirect it to B. Issue a task once, verify progress and bound retries. Clean up only FFR-owned tasks, props and restrictions on interruption, despawn, model change or duty exit.

## Runtime and saved data

- 1.1.0 targets Scarlett **1.0.2.1**. Setup recognises LARP, LARP Frontier, VODKA, VODKA Continued, Suspect, Darner, VIctory Bogdy, Mandy, Clancy and Tequila. Only VODKA has been played with 1.1.0; the others still need live verification. Fresh installs without ViceMenu use ViceHook **0.15.0**. Upgrades preserve working hooks. Check VISE availability for VIbrant FR and VODKA's extra mods folder for duplicates.
- Keep standalone CopHolster, VIbrant and Lightbar out of the integrated test profile. Preserve DutchxArms' CopHolster and Proper's VIbrant attribution in [credits](CREDITS.md). Original contributions use GPL-3.0-only. Check permissions and retain notices for third-party material.
- Setup preserves user INIs, station settings and MDT records. Supply defaults in code for missing keys. Test fresh and existing configurations with custom bindings. Preserve existing database rows. For shipped files check `New-FlorinidaFRPackage.ps1`, both install scripts and `setup/` together.
- Normal FFR work needs no RPF edits. Before any archive write, independently copy the untouched on-disk archive to a new `Game-data-backups/RPF/<timestamp>/` retaining relative paths. For nested edits back up the containing archive. Record the original absolute path, size and SHA-256 in a manifest and verify the backup hash before writing. No hard links or overwritten backups. Stop if verification fails. Prefer a working copy.

## Build and verify

Use Windows PowerShell from the repo root with VS 2022 x64 C++ tools, Windows SDK and .NET Framework 4.x compiler. Run `.\build.ps1` for a core build in `out/`. Full lighting builds also need PowerShell 7 and Zig.

For cross-launcher checks, set `$larp` and `$vodka` to separate test roots containing the supported cached image and `mods\ViceHook.dll` as described in [TESTING.md](TESTING.md). One launcher argument suffices for a narrower patrol check. The patrol script rebuilds the core package, so **build the final full candidate afterward**. Set `$zig` to the path of `zig.exe`.

```powershell
.\tests\check-patrol.ps1 -LarpFolder $larp -VodkaFolder $vodka
.\build.ps1 -VibrantZig $zig
```

For installer work, set `$larpRef` and `$vodkaRef` to the reference **mods directories** containing the hash-pinned 0.3.2 and 0.3.3 ViceHook fixtures respectively. These versions are for setup tests only.

```powershell
.\tests\check-setup.ps1 -ReferenceMods $larpRef -VodkaReferenceMods $vodkaRef
powershell.exe -NoProfile -STA -File .\tests\check-setup-window.ps1 -ReferenceMods $larpRef -VodkaReferenceMods $vodkaRef
```

Extend `tests/custody.cpp` and its scenario includes for gameplay or `tests/confirm.cpp` and its includes for controls where applicable. Check that new native call sites are covered by the explicit file list in `tests/check-patrol.ps1`. Native lookup proves availability only. Simulations and software rendering cannot establish live animation, vehicle placement or visual quality.

Follow [PLAYTEST.md](PLAYTEST.md) for authorized live checks in a separate game and save profile. In a focused PR, link the issue, explain the cause and changed behavior, give reproduction steps, list commands and results, and separate simulated checks from live observations and remaining uncertainty. Exclude logs, private settings, databases, saves, game files and build output. Publish only when requested.

## Release QA

Before pushing a release to GitHub, including an installer-only update or a replacement asset on an existing tag, have a second agent independently QA the exact release candidate.

- Give the reviewer the final files, intended version, release notes and changes to verify. For a Windows installer, the reviewer must open the packaged executable, inspect the visible title and version, and exercise the affected user flow in a disposable installation.
- Have the reviewer record what they tested, the result, and the SHA-256 of each artifact approved for upload. Resolve any release-blocking finding and have the reviewer retest before pushing.
- Publish the approved bytes. If an artifact is rebuilt or modified after sign-off, send the replacement back for QA. After upload, verify the public download against the approved hash.
