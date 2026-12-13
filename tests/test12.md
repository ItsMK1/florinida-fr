# Series X 0.1.2-dev Test 12

Local test only. See [Test 12 live results](test12-live.md) and [development references](test12-tools.md). The baseline and planned checks below came from Test 11.

## Crash investigation

The Test 11 DLL matched the local object relink byte for byte (SHA-256 B06F58DC22C037B9A79DF076AD273AB45A8F33CF6C2B1D29D2938CDD65575717). ViceHook caught a read at 0x650 at 17:40:28 Riyadh. The call chain included the automatic tow scan in RecoveryUnit::markCandidate and GET_CLOSEST_VEHICLE. Test 12 removes that lookup from the patrol module. The subsequent unhandled access violation wrote through a null pointer at game+0x29e0880. The fatal stack did not establish the cause. Keep this open.

Retest the end of the session first. Request EMS beside two downed people, stay close to empty traffic, check the tow interaction, wait through crew departure and keep playing. Save the crash, play, ViceHook and FR logs before another launch if it exits. Check whether any caught access violations precede the exit.

## Player observations and next checks

| Test 11 | Test 12 change or check |
| --- | --- |
| Buffalo braked randomly on open roads and failed to accelerate hard. | Removed the forward road-end probe and the clear-road speed ramp when handling data is available. Compare actual, requested and handling speed on a long straight, after a turn and after clearing slower traffic. Verify both the stolen car and traffic stop escape. |
| Backup units arrived independently and chased the suspect but their Lowlines had the wrong finish. | Check two units with a gap between requests. Both should retain white after the factory preset settles, and keep following the suspect if the officer slows. |
| Station white paint and equipment worked, and the pad was available. The other factory configuration still had the previous Lowline problem. | Check the parked station unit separately from a freshly spawned Lowline and Montagne. Initial missing paint no longer counts as white. Check at 0, 5 and 15 seconds. Recheck parked selection and empty-car targeting after removal of the closest-vehicle fallback. |
| Emergency lighting and equipment worked. Ambulance markings were absent. Two injured NPCs received no visible help. | Check the ambulance sticker and lights. Check two patients on foot within 10 m of each other, then two occupants of one stopped vehicle. Observe each person getting up and the crew leaving. The Test 11 health change from 10 to 150 alone did not establish recovery. |
| Selected store alarm cut short. Spatial volume and shutoff worked. | Play at least four complete 2.25-second cycles near the store. Move around it, then resolve the call. The local launcher supplies the verified 0f4ca07f WAV. |
| The clerk, approach and lookout scene was missing. The suspects fled and the bag dropped awkwardly. | Approach from 50 m in a vehicle, then walk to the entrance. Check the counter scene before contact, lookout orientation, fleeing and the bag dropping once. The bag's physical drop remains a visual check. |
| Hands up and paired arrest did not play. | Freeze, wait through the initial pose and cuff. Check the officer and subject together. Compare the log for a raised pose, active paired arrest and confirmed cuffs. Direct cuffs alone do not pass the animation test. |
| Escort repeatedly reached and snapped back. Injured pickup did not play. | Test walking, turning and releasing, then a separate downed pickup. Standing escort uses walking follow without a sustained grip. An idle failed pickup can fall back to a close-range drag after 8.5 seconds. Record that separately from native pickup. |

## Reading the pursuit log

Test 11 recorded 14 road-end samples. At 17:20:47 the driver was doing 51 mph with a 48 mph target. At 17:20:53 it was 15 mph with a 16 mph target. Both reported zero traffic. These are samples from a single session, not 14 distinct incidents.

Test 12 requests the vehicle's estimated top speed on clear stretches. A temporary estimate is used until vehicle handling loads. Traffic, obstacle and corner limits can still reduce that target. A short hold bridges gaps between hazard samples. The native driving task controls acceleration. If speed stays low with a clear reason and a high target, investigate the game's mission behavior before adjusting the speed planner again.
