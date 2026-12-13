# Series X 0.1.2-dev Test 16 | Vodka 0.7.0

Built on Test 15. Pursuit speed requests are unchanged. All new behavior needs observation in the game. The separate Test 16 profile starts with a copy of Test 15 progress.

1. Freeze a pedestrian. Watch for raised hands through 12 seconds. Cuff a subject, then release another. The hands-up task should yield to cuffing and normal movement. If the game ignores both retries, aim at the same person and repeat Freeze.
2. Approach the 24/7 slowly. Check the clerk faces the robber with hands raised before contact, and can return to dialogue after the encounter. Check the other suspects still react.
3. Request EMS beside two injured bystanders without targeting either. Check the patient count in the log, both treatments and crew departure. Repeat with two occupants of a stopped vehicle. Check the coroner still finds downed bodies.
4. Check ambulance markings on arrival. Request patrol backup and check livery and light bar again after five seconds. The decal check does not verify body paint.

## Evidence

The new local Menu-notes and Menu-animations indexes distinguish scenario IDs from animation clips. No unidentified cower or dance scenario is used as surrender. The code uses the native hands-up task with a ten-second start, task retention and duration updates. The initial request and task retention follow ACDevkit and Kerosene contributors' [NPC actions](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/src/npc.cpp). The Series X Native-reference table identifies the duration native. The retry and release logic is specific to FR.

Kerosene's [nearby entity query](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/src/game.cpp) documents the distinction between an empty managed list and an unavailable list. EMS and coroner share the validated reader. The occupied decal replacement follows the slot checks in [vehicle customisation](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/src/vehcustom.cpp) by the Kerosene team and Marek-Codex. No game assets or new plugins are bundled.

These changes do not establish a cause for the Test 12 crash. They do not introduce new paired cuff or carry animations.
