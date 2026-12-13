# Series X Test 12 | Development references

Reviewed on December 13, 2026. This run uses LarpCity 1.2.4, GTA VI 1.0.2.1 and ViceHook 0.3.2. No extra mods were installed. These are follow-up experiments.

## First choice for animation testing

[VISE v0.5.0](https://github.com/letilav0/VISE/releases/tag/v0.5.0) includes a player for custom animation dictionaries and clips. Its [trainer code](https://github.com/letilav0/VISE/blob/v0.5.0/plugins/vise-menu/src/trainer.cpp) loads the dictionary asynchronously and calls PLAY_ENTITY_SCRIPTED_ANIM. Preview each candidate from the custody library on a disposable profile. Mark a clip as playable only after checking both the start and the end. Test a paired scene separately for actor alignment, interruptions and release. A successful preview alone cannot establish a working arrest.

The [tracer](https://github.com/letilav0/VISE/blob/v0.5.0/docs/native-tracer.md) distinguishes game and mod calls in JSONL. Check attribution with a known call first. For pursuits, compare TASK_VEHICLE_MISSION, SET_DRIVE_TASK_CRUISE_SPEED, SET_DRIVE_TASK_MAX_CRUISE_SPEED and SET_DRIVE_TASK_DRIVING_STYLE against FR's timestamps. Check for a later write by the game, and record task transitions and actual speed. Leave handling presets at stock. A target in FR's log is only a requested value.

VISE advertises ViceHook compatibility for plugin formats including ASI. FR uses a DLL plus a separate renderer in this profile. Validate loading, HUD, input, duty and clean shutdown in isolation before considering a switch.

## First choice for scenario research

[OpenVI](https://github.com/PhialsBasement/OpenVI#script-modding) documents a script viewer, assembler, compiler and a ViceHook plugin for script testing. Start with the viewer. Compare the existing library's chase and custody references with the surrounding game script branches, including what happens after the first task request. Check both actor roles, prerequisites and exit conditions. A script can request a behavior that the engine then handles internally.

## Secondary references

- [Karma Control 1.0.1](https://github.com/dexit141/karma-control/blob/1.0.1/README.md) documents debug logging of karma events. Use that as a reference for an optional conduct log, keeping story karma unchanged. Its default F7 overlaps FR custody. Rebind before any isolated compatibility test. Test 12 did not load Karma Control and cannot establish a bug in it.
- [Dispatch Life 4.3.0](https://github.com/HUKZSH/Dispatch-Life/releases/tag/v4.3.0) is a design reference for a future department progression system. Unlock optional vehicle variants with experience while retaining earlier vehicle choices. Prioritize reliable spawns and markings before adding unlocks.
