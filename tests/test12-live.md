# Test 12 live session | December 13, 2026

Series X 1.0.2.1, LarpCity 1.2.4, ViceHook 0.3.2, commit bcebdb9. Local times are Riyadh, three hours ahead of FR's UTC log. The installed DLL SHA-256 matched A145374932928763EC42169087C1B3FA4E23B4BB1E41BC1822A0F61766D2E197. Play log confirmed FR and ViceHook loaded. XYZ and Karma Control were absent. The FR log was active. No current ViceTrace records were available to confirm calls by the game.

## Crash at 18:12:58

Three EMS eligibility and clear cycles from 18:12:52 to 18:12:57. No logged dispatch, patient count, arrival or treatment. The crash file for process 35220 follows one second later. EMS response and two-patient recovery are untested. The hint alone does not establish that a request was made.

LARP reported 0xc0000005 reading 0x15 at game image +0x62569d, followed by +0x192c130. Those first two frames match December 12 at 15:19 and 18:42. The latter also showed EMS eligibility toggling. No ViceHook fault was logged this session. Test 11's +0x29e0880 write fault was different. Causality remains unconfirmed.

Next isolate nearby casualty detection and eligibility updates from dispatch. Compare the same scene with automatic field checks disabled and manual EMS still available. Record changes of target, eligibility reason, request, crew assignment and health confirmation separately. Do not infer treatment from a hint.

## Driving

Player follow-up confirmed both visits to the call location had no Buffalo. Traffic-stop escapes still felt unconvincing. Both responding Lowlines visibly arrived black, confirming the paint failure. The session ended in a crash. See [Test 13](test13.md) for the isolated changes and live checks.

Both KL-PURSUIT calls at 18:05:51 and 18:06:54 waited for road or forecourt space and were cleared. Neither produced speed samples. Two Montagne requests also returned pad blocked. A parked Lowline was issued successfully.

| Traffic stop | Time | Samples | Peak sampled speed | Highest requested | Outcome |
| --- | --- | ---: | ---: | ---: | --- |
| Sandking XL | 18:07:50–18:08:41 | 23 | 51 mph | 120 mph | Escaped |
| Landstalker XL | 18:08:56–18:09:59 | 29 | 42 mph | 133 mph | Driver down |

From 18:09:41 to 18:09:52, six Landstalker samples showed 22 mph, a requested 133 mph, zero detected traffic and mission 8. A clear sample describes what FR detected at that instant. It cannot exclude engine braking, traffic between samples or a later override. Test actual native task acceptance and throttle before raising any requested speed. Two backup units targeted the suspect. All eight white paint checks remained unconfirmed. A later compliant stop reached vehicle stopped and the MDT reported portrait acquisition.

## Offline reproduction and evidence

The catalog declares IS_POSITION_OCCUPIED as bool. The vehicle probe reads a Windows BOOL. A synthetic false result with nonzero high bytes reported blocked in Test 12 and clear with the byte reader. A synthetic true result stayed blocked in both. Capture actual results before attributing the blocked sites to this difference. Preserve occupied-space checks.

Local evidence resides under `out/test12/session-20261213-180252`, including test12-only.log, play.log, ViceHook.log, the crash report, verification metadata and probe.log. Keep raw logs private. No third-party plugin issue was established.
