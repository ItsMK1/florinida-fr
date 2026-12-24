# Florinida FR 0.8.0 | Development plan

**Goal** — Keep suspects, responders and the K9 working together from dispatch through booking. Make the same actions usable from a keyboard or controller.

**Current phase** — Release preparation. New features and locations stay deferred until the existing patrol workflows are reliable. One partial play session on a pre-release build confirmed some actions, but there is no clean gameplay sign-off. The current custody and radio simulations both need triage and a clean pass. See the [open checks](RELEASE-NOTES.md#known-issues-and-open-checks) and the [single-shift run](PLAYTEST.md#combined-shift). Exterior robberies use two surveyed outdoor points. The 24/7 is the only staged interior.

## Stabilization order

1. **Custody through booking.** Check a tackle or interrupted arrest, Freeze and Cuff, seat retention, K9 seat conflicts and two prisoners at intake. Check the selected target and cancellation before booking either person. Each submission must affect only the intended person and file each charge once.
2. **Equipment and controls.** Check the normal radio while walking, belt and outfit continuity through a car trip, native prompts, dispatch Y/N and controller reconnects. Keep the neck seam and timing stalls open until there is live evidence.
3. **Responders and driving.** Verify actual patient recovery, backup arrival, usable pullouts, cyclist clearance and visible roadblocks. Preserve pursuit routing.

For each failure, capture the first unexpected transition and compare it with a working reference. Fix one demonstrated cause and run the regression and interruption checks offline. Record the build, result and remaining uncertainty. Group checks that require the game into one short shift. Repeat only an affected step when a change or new evidence warrants it.

Resume feature work when the core flows above have passed in normal play and any remaining issues have been explicitly triaged. Keep private diagnostics outside the release source and verify the clean package before promotion.

| Owner | Work |
| --- | --- |
| FFR maintainer | FFR gameplay, controls, integration, regression tests and release checks |
| DutchxArms | K9 Patrol feature work, bug fixes and standalone testing |
| Joint check | Input conflicts, prisoner transport, arrest handoff, cleanup and the final integrated K9 playtest |

## 1. Fix custody and callouts first

| Item | Work and acceptance criteria |
| --- | --- |
| Prisoner repeatedly leaves the car | Keep the new three-second confirmation window and 500 ms retry spacing. Only the first actual reseating command in a recovery uses one of three attempts. Check driver entry, exit, a second prisoner and a genuinely occupied seat. Log whether the passenger returned independently. If actual exits continue, trace what interrupts the passenger hold. |
| Jail intake from the car | Reproduce separately at intake. Select a cuffed passenger and confirm booking without manually unloading them. Check the correct passenger is removed, one booking is recorded, other prisoners stay seated and a cancelled or failed submission preserves custody. Test a real carrier or grip still blocks booking. |
| Shots Fired | Limit the call to **1–5 suspects** at both dispatch and placement. Clamp stale requests above five without reducing unrelated call capacity. Count actual spawns. Recheck unwanted flight only for active armed participants. Preserve cover movement, surrender, injury and custody. Test a tight site and a five-person scene through cleanup. |

Start with [custody](patrol.cpp), [seat tests](tests/seated-prisoner.inc), [dispatch](callouts.hpp), [placement](patrol/priority-scenes.inc) and [encounter checks](patrol/incident-actors.inc). 0.8.0 clamps both paths to five. Update the [actor tests](tests/incident-actors.inc), radio expectations and player guides together.

## 2. Improve AI and scene reliability

Use [task confirmation](patrol/task-confirmation.hpp) where a bounded retry fits. Each system must define what success looks like. Recheck the target, vehicle, duty session and task owner after waits. Log commands, progress, interruption and outcome only when state changes. Add a simulation for the first observed failure before changing behavior.

| Area | What to demonstrate |
| --- | --- |
| [Backup](patrol/responders.inc) | Units reach the correct scene, leave the vehicle when needed and assist the intended person. Recover a blocked approach without repeatedly cancelling healthy movement. Dismissal and target loss clear assignments. |
| [EMS](patrol/medical-scene.inc) | Reach a casualty, confirm treatment and finish or report why blocked. Two medics must not claim the same patient. Check multiple casualties, a moved patient, custody and cancellation. |
| [Pull-overs](patrol/traffic-stop.inc) | Compare clear shoulders, paved pullouts and usable bike lanes. Check the vehicle footprint and path around parked cars, cyclists and obstacles. Verify the final stop is parallel and clear of moving traffic where space permits. Separate bad site selection from a driver failing to reach a good site. Leave pursuit routing unchanged. |
| [Roadblocks](patrol/roadblock.inc) | Plan sites 150–200 m ahead of the suspect. A chosen site may start placing down to 120 m and finish down to 90 m. Validate road width, unit count, department livery, vehicle visibility, spike coverage and prop collision. A blocked location must replan or report failure. Never announce an empty deployment. |
| [Arrest animations](patrol/tackle.inc) | Test all eight directions, standing and fleeing targets, normal cuffs and breakouts. Record attempts, both actors starting, alignment failures, completed cuffs, intended escapes and time to regain control. Compare like-for-like totals. Check interruption releases both actors and cancels pending cuffs. |
| Uniform and diagnostics | Observe individual clothing slots separately from inventory and attached weapon visuals. Restore only confirmed changes to FFR-owned slots. Include subsystem, stage, native ID when missing and outcome in diagnostics. Keep the game playable if an optional call is absent. |

## 3. Adapt CopHolster 0.7.8

DutchxArms' supplied update changes the draw and put-away animation filter from `0xA2D3A818` to `0x72BC0F25`. FFR already uses the latter for walking Ready Mode. The supplied 0.7.5 and 0.7.8 model lists match.

- Update the transfer animation separately from the existing standing and walking Ready poses. Preserve Z rebinding, Quick Draw and the player's normal movement.
- Compare cached holster recovery against [FFR's current vehicle logic](patrol/locker-visual.inc). Keep the last verified sidearm through temporary slot loss, clear stale identity on a weapon or player change, and validate ownership on exit. Never grant a missing pistol or interrupt a new weapon selection.
- Extend [locker tests](tests/locker-visual.inc). Check Jason, Lucia and police peds while standing, walking, sprinting, entering during a draw, exiting repeatedly and going off duty. Confirm a single transfer and no duplicate belt weapon.
- Keep one C++ holster implementation. Preserve FFR's duty rules and DutchxArms' credit. Leave the standalone Luau script out of the active FFR profile.

## 4. Add controls, radial menu and robbery locations

**Controls** — Extend the existing controller navigation to configurable action bindings. Route the radio, shortcuts and radial menu through the same [patrol actions](patrol.hpp). Preserve custom settings and action IDs. Test press, hold, release, cancel, disconnect and conflicting bindings with the phone, radio and MDT open.

**Action wheel (in 0.8.0)** — Hold to open, stick or mouse to highlight, release to confirm and Back to cancel. It includes Talk, Find a new spot and a K9 page, with separate icons for Pull Over, Find a new spot and the K9 Tackle, Lie Down, Stay and Sit commands. Keep the trigger rebindable. Show only eligible actions. Recheck the displayed target on release. One gesture may issue one command. Preserve N for on-foot tackle and in-car sirens, F2 for lighting patterns and Z for Ready Mode.

**Store robberies** — Move site-specific positions out of the existing 24/7 setup. Validate the entrance, clerk, interior, suspect placement, escape route, getaway car, dialogue and cleanup for each new site. Keep the current store playable. Add only locations verified in game. See [market crew](patrol/market-crew.inc) and [shop doors](patrol/shop-doors.inc).

## 5. Integrate K9 Patrol in parallel

DutchxArms' **K9 Patrol 0.8.20** is a VISE Luau test build. VISE is unavailable on LARP and VODKA, so FFR ports the K9 logic to native C++ with FFR as the only owner of the dog and its tasks. Ordinary patrol stays available without a dog.

**Status (integrated, partly tried in game).** A player used K9 commands on a pre-release build. The joint tests below are still open. The radio side is in place: a K9 Patrol page under Police services and traffic stops lists 16 stable commands in contract order. Each one goes through `patrol::sendK9` with the displayed `patrol::k9Status()`, which the backend rechecks for shift, dog, serial and target. The page shows the dog's state from `K9Status.text`. A refusal shows a generic note, and the backend's reason arrives through `patrol::result()` as the usual tick reply. Heal K9 restores a living dog's health; Recall brings it to heel. Commands work on duty only and can be bound with F3 or controller Y, including with the radio closed. Lethal attack is a separately named command. The wheel switches to a K9 page with K or controller A. The standalone F9 and E listeners, double-tap attack and tuning options are not carried over. The native backend (`patrol/k9.inc`), wheel and renderer are part of 0.8.0. Offline radio checks are in `tests/k9-radio.inc`.

| Joint test | Pass condition |
| --- | --- |
| Commands and focus | Spawn or adopt one dog, follow, stay, sit, lie down, recall to heel, heal an injured dog and dismiss. No duplicate dog after a model change or reload. A missing harness does not block patrol. |
| Keyboard and controller | Done offline: no E or F9 listener, separate rebindable rows (F3 or controller Y) and lethal attack only as its own command. Live: confirm a repeated tackle or menu press never escalates and the standalone script is disabled. |
| Vehicle transport | An attached dog can occupy a seat visually while the game marks it free. Coordinate seat ownership before loading a prisoner. Test front seat taken, two-seater, full car, prisoner first, dog first, exit and dismissal. If no seat can be verified, keep the dog outside. |
| Arrest and release | Track, contain or tackle only the selected suspect. Yield to FFR when the officer starts an arrest. FFR can retain a cuffed prisoner even when the native cuff flag drops. Test cuff, breakout, target loss, recall and off-duty cleanup without competing orders. |

## Release checklist

- [ ] Run the [offline suite](TESTING.md) on LARP and VODKA. Record launcher, hook and build. Keep live Frontier results separate.
- [ ] Reproduce the original intake and passenger cases in game. Record the first failed transition for anything still open.
- [ ] Run the joint K9 checks with and without the companion. Confirm upgrade preserves bindings, stations and MDT records.
- [ ] Run a normal shift from dispatch to booking on keyboard and controller. Check the full build with VIbrant FR and the updated holster.
- [ ] Update [credits](CREDITS.md), installation notes, controls and known issues for what actually ships. Have a second reviewer verify the exact release files before publication.
