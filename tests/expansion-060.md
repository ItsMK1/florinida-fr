# 0.6.0 expansion checklist (local development)

Checked items have offline coverage. Test #15 is a private development build. In-game verification is pending.

## 1. Dispatch
- [x] On-scene acknowledgement, once per arrival (`radio.cpp` `enterScene`, key `scene`).
- [x] Traffic-stop acknowledgement once the stopped vehicle settles, not on refusals or flights
      (`traffic-stop.inc` `parked`, `UnitEvent::TrafficStop`, key `traffic`).
- [x] Rendered six new clips from the development bank for `17B3`, `17D2` and `17S1` with both `scene` and `traffic` keys.
- [x] Pursuit direction, location and vehicle updates; lost-visual call.
- [x] Officer welfare timer after prolonged inactivity on a call.
- [x] Hold End for 1.2 seconds to request emergency assistance. Keyboard EmergencyAssist and Dispatch EmergencyHoldMs can be changed in the INI.
- [x] Replay last transmission.
- [x] Varied ambient chatter and alternate response wording.
- [x] Priority call tones.

## 2. Patrol
- [x] Ground backup road search anchored at a validated live suspect (exists, alive, unrestrained,
      within 150 m and 10 m height of the officer), else at the officer (`responders.inc` `backupSubject`,
      `roadApproachAt`). Spawn must still be 20 m or more from the officer.
- [ ] Live check: separated suspect and officer, divided roads, suspect on another level.
- [x] Encounterable BOLO linked to ALPR.
- [x] Backup callsigns, arrival and unavailability messages.
- [x] Shift briefing on finding real traffic while driving a radar-equipped patrol vehicle.

## 3. Interactions
- [x] Civilian welfare check in Talk: one opener ("Are you doing okay?") for ambient pedestrians.
      State read once at the start: hurt (`needsCare`), shaken by a nearby traffic stop or arrest
      (30 m), otherwise fine. Follow-ups branch on that state. Asking about EMS requests nothing.
- [ ] Live check: hurt pedestrians still pass `willingToTalk`; wording on screen and in speech.
- [x] Cuff and uncuff sound.
- [x] Context conversations with one or two branching openers for the other roles.
- [x] Radio ID verification.
- [x] Standing-arrest resistance (20%, v2/v3/v4 reversed roles, separate VIC and ATT start marks). No inventory, weapon or unrelated
      animation changes.

## 4. QoL
- [x] Individual callout toggles: `[Callouts]` in `Florinida FR.ini` (ShotsFired, StolenCar,
      RobberyInProgress, MedicalAssist, Stabbing). Random and automatic offers only. Shuffle kept,
      board choices unfiltered, all off = manual only (`callouts.hpp`, `radio.cpp`).
- [x] Callout frequency: existing `OfferIntervalSeconds` (0 = manual only), unchanged.
- [x] Radio UI page for callout toggles and frequency under Police services > Dispatch settings.
- [x] Arrow Gas forecourt map blip and E repair + refuel. Verify the actual fuel gauge separately from vehicle damage.
- [x] Independent dispatch volume.
- [x] Chatter Off/Low/Medium/High.

Out of scope: remembered unit, quick wheel, new quick backup shortcut. The callsign is always chosen manually.

## Tests added in this pass
- `tests/confirm.cpp`: one on-scene line per arrival with the current callsign; callout preferences
  (rotation, mid-deck disable, board choice, all off, scheduling).
- `tests/custody.cpp`: one traffic-stop event when the car parks, none while it stays parked.
- `tests/radio-audio.cpp`: `scene` and `traffic` text, keys and bank coverage for all three callsigns.
- `tests/responders.inc`: suspect anchor validation (none, separated, too far, other level, cuffed,
  gone) and the anchor actually logged by the real request path.
- `tests/dialogue.inc`: fine, hurt and shaken welfare answers, branches, repeat consistency, no EMS queued.

## Test 15 offline coverage
- tests/dispatch-settings.inc covers saved preferences, chatter gating, alternate replies, idle and unanswered checks, and the End hold.
- tests/resistance.inc checks all 300 draw outcomes, six role hashes and mover frames, release, interruption and a fresh arrest.
- tests/patrol-intel.inc and tests/responders.inc exercise live traffic simulated from vehicle handles and test arrival announcements.
- tests/dialogue-id.inc and tests/gas-service.inc cover ID routing and a one-time repair and fill for the stopped driver.
- tests/radio-audio.cpp checks cuff effect samples and renders the additional bank cues with --bank.

Verify in game before release. Check standing to breakout blending, contact, handles after escape, arrival timing, traffic matching, radio replay, gas gauge and prompts. Breakout sets ordinary flight for ambient subjects and leaves mission AI in control. No separate armed response is forced.

## Test 18 field checks

1. Request a hook truck where the front bay fits but a parked van prevents a turn beyond it. With room behind the target, check the rear approach. If the truck stops short while aligned, check that it reverses. Capture the bay mask and inbound counts for refusals.

## Deferred from 0.6.0

These features are not in the 0.6.0 build. They are not compiled, tested or packaged, and are kept for later testing.

- **Spike roadblock:** deferred until it can be a real police scene. There is no menu row, dispatch reply or voice bank requirement. Check that **Request assistance** ends at **Cancel recovery** and that an old saved roadblock hotkey does nothing.
- **Armory draw and holster cosmetics:** the service pistol draw clip and the holster refresh after leaving a vehicle are deferred. Selecting an Armory item issues it as before, with no added animation.
