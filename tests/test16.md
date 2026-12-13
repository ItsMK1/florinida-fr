# Series X 0.1.2-dev Test 16 | Vodka 0.7.0

Built on Test 15. Pursuit speed requests are unchanged. All new behavior needs observation in the game. The separate Test 16 profile starts with a copy of Test 15 progress.

1. Freeze a pedestrian. Watch for raised hands through 12 seconds. Cuff a subject, then release another. The hands-up task should yield to cuffing and normal movement. If the game ignores both retries, aim at the same person and repeat Freeze.
2. Approach the 24/7 slowly. Check the clerk faces the robber with hands raised before contact, and can return to dialogue after the encounter. Check the other suspects still react.
3. Request EMS beside two injured bystanders without targeting either. Check the patient count in the log, both treatments and crew departure. Repeat with two occupants of a stopped vehicle. Check the coroner still finds downed bodies.
4. Check ambulance markings on arrival. Request patrol backup and check livery and light bar again after five seconds. The decal check does not verify body paint.

## Evidence

The new local Menu-notes and Menu-animations indexes distinguish scenario IDs from animation clips. No unidentified cower or dance scenario is used as surrender. The code uses the native hands-up task with a ten-second start, task retention and duration updates. The initial request and task retention follow ACDevkit and Kerosene contributors' [NPC actions](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/src/npc.cpp). The Series X Native-reference table identifies the duration native. The retry and release logic is specific to FR.

Kerosene's [nearby entity query](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/src/game.cpp) documents the distinction between an empty managed list and an unavailable list. EMS and coroner share the validated reader. The occupied decal replacement follows the slot checks in [vehicle customisation](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/src/vehcustom.cpp) by the Kerosene team and Marek-Codex. No game assets or new plugins are bundled.

## Offline compatibility

Series X 1.0.2.1, VODKA 0.7.0 and ViceHook 0.3.3. All 218 identifiers resolved against the inactive image. The rows below describe simulated outcomes. Runtime confirmation is pending.

| Native | Inputs and observed offline behavior |
|---|---|
| SET_PED_KEEP_TASK f043fd1068e2c789 | Ped and flag. Set before Hands Up, cleared for the arrest or release. Optional on other builds. |
| TASK_HANDS_UP 865806ef0d154ce6 | Subject, 10000 ms, target, -1, 0. Uses 60000 ms if the duration native is missing. Two failed attempts permit a new targeted order. |
| UPDATE_TASK_HANDS_UP_DURATION 876c37cb56703502 | Subject and duration in ms. Extended an active task without replaying its entry. Uses zero for cuff handoff. |
| GET_PED_NEARBY_PEDS 8173b594dc070a03 | Officer, managed output, -1. Found both untracked patients. Rejected a count over 512. Empty list suppressed extra closest-ped probes. Invalid lists retain fallback probes. |
| Equipment slot 5f92584040affa8b, item slot ac7e989ca0303b7a | Checked the current slot and the item's type before swapping occupied decals. |
| Remove baf45734dd937c4e and install f8d9720ab9633c40 | Vehicle, item and an additional zero for installation. Restored a removed decal when replacement failed and the slot was empty. |

These changes do not establish a cause for the Test 12 crash. They do not introduce new paired cuff or carry animations.
