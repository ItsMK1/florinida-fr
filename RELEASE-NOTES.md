# Florinida FR 0.5.0

Start with the Windows installer and the **Your first shift** tutorial in the README. Existing players can run Update to keep their settings, station customizations and MDT records.

## What's in this release

- **Dispatch** — Choose a call on the board or take timed radio offers. Stolen car replaces Stolen Buffalo with 16 equally likely vehicles. Shots fired varies from 1 to 15 suspects. Stabbing adds a suspect and up to two civilians. Each of those three calls rotates through 17 sites. Store alarm takes place inside the 24/7. Medical assist remains at Arrow Gas. The Arrow Gas robbery has been removed.
- **Patrol** — Go on duty, set availability, use the station locker, armory, motor pool and workshop. Follow radio directions, read the transmission history, file outcomes and review your shift notebook.
- **Traffic** — Use radar, pull drivers over, check IDs and plates, interview occupants, search people and vehicles, issue tickets or pursue fleeing drivers. The pursuit marker expires so you have to keep track of the car.
- **Custody and courts** — Freeze and cuff multiple suspects, escort them, seat them, book them at intake or call for a prisoner van. The tablet MDT tracks owners, insurance, warrants, evidence, hearings and verdicts. Choose from 12 criminal charges and 15 traffic tickets.
- **Assistance** — Request patrol backup, a helicopter with spotlight, EMS, fire, a coroner, hook recovery or a flatbed. The Corrections van comes with a guard. Each ground backup request draws a Lowline or Montagne with equal probability.
- **Equipment and controls** — The handheld radio and tablet have new frames. Set shortcuts, adjust dispatch audio, save vehicle options, display coordinates and travel to a waypoint. With the radio closed and emergency lights active, F2 cycles Scene, Cruise, Parked and Pursuit. Brightness is a separate setting.
- **Setup** — Install, update, remove, read release notes and prepare a bug report from the same executable. The source package includes the artwork needed to rebuild the radio and MDT.

## What worked in playtests

Players confirmed the marked backup cars, traffic stop dismissal, stolen car chases once the vehicle appears, simultaneous surrender, prisoner transport, EMS, coroner vehicle, helicopter spotlight and flatbed loading. The radio and MDT were usable in the latest tests. These are field observations. Traffic, model and location can still affect a particular call.

## What works with limitations

- Cuffing works on male and female characters. The paired animation can start late, drift or end early. The prop can appear on one wrist only. Walking escort uses follow behavior. Picking up and putting down a prisoner can clear their cuffs.
- Emergency patterns work, but the light cast on nearby surfaces can flicker or disagree with steady amber and white lamps. Brightness and reach still need tuning.
- Hook trucks can fail when the front is blocked or reversing space is tight. Use the flatbed to recover the car. The F prompt can compete with vehicle entry.
- A 24/7 can stay locked during Store alarm. Use Request relief and stand down if you cannot get inside.

## Known dispatch issues and next fixes

1. Some Shots fired suspects leave an active encounter. Check when their game task ends and preserve valid surrender and arrest transitions.
2. A parked vehicle can block the Stolen car spawn indefinitely. Find a nearby clear alternative and move the marker with the car. Until then, clear the marker or stand down.
3. Stabbing currently places the scene within 40 metres. The next test will move placement to 100 metres while keeping the arrival check separate.

These three changes are planned after 0.5.0. Further work covers store access and staging, hook truck alignment, light synchronization and cuff animation timing.

## Compatibility

Public Setup targets Windows x64 and LARP with Scarlett 1.0.2.1. It accepts either a Series X or a Series S launcher folder. Live playtesting used Series X with a separate development loader. Series S gameplay still needs field verification. Setup does not install VODKA, the game or the launcher.

The release includes a generated business alarm. An optional local recording can be selected in the INI. No game archives are included or replaced.
