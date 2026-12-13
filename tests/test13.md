# Series X 0.1.2-dev Test 13

Local candidate. Start with PowerShell 7 using `out/test13/Start-Test13.ps1`. The launcher checks the DLL and alarm hashes, keeps a backup of Test 12 and enables the existing ViceHook trace configuration. No XYZ. No new loader.

## Live checks in order

1. Request the station Lowline and then two backup units. Compare both cars with the station car, including the doors and roof after 10 seconds. Each unit should be white with the correct decal and light bar. Log the actual color even if the game cannot read back paint.
2. Accept the Buffalo call twice on separate visits. Look for a real car at the scene and check that it starts fleeing. If blocked, record the message. The new log distinguishes a selected spawn point from a vehicle that failed to load.
3. Trigger a traffic-stop escape. Follow through open road, traffic, a turn and another straight. Compare the driver's actual acceleration with the requested speed before and after the Exit 8 entry in the log. Check for braking, collisions, excessive aggression and failed turns.
4. Approach an unrelated downed NPC without targeting them. Walk away and back several times. Automatic scanning of unknown pedestrians is disabled for this test. Then deliberately target the person or use the radio to request EMS. Test two casualties, treatment and departure. Record which step precedes any crash.

## What the offline checks establish

- Both occupied and empty return values are tested with nonzero unused bytes. The old 32-bit occupancy check could read a false positive. Test 13 reads the boolean byte and checks more road nodes, up to 75 m from the anchor. The evacuation and collision checks still apply. No live capture identified which condition blocked the two calls.
- The backup path checks the issued station Lowline's kit and white item. If the kit is ambiguous, variant 5 (f8c7de61) is tried before variant 2 (25a217e7). Both are listed with decal 4e51be6b and bar b7ec0dd7 in the local vehicle catalog. Each responder can try different white items after rejected readbacks. Appearance remains a live check.
- The offline replay holds a simulated driver at 22 mph against a requested 133 mph. After two seconds of insufficient acceleration on a clear straight, the mod tries the style, racing modifier and aggression combination observed in program e27526d0, routine 21c43. Mission 8 remains active. The test verifies that the mode changes once, cancels on a queue or turn and does not restart the mission. It does not simulate engine physics.
- The passive field poll no longer sweeps for the closest pedestrian. Tracked people, direct targets and manual requests remain available. This isolates one possible contributor to the repeated +0x62569d crash. The cause remains open.

Full offline suite passed with 222/222 native identifiers resolved. Staging was exercised twice on a disposable copy with a verified backup. Gameplay has not been run on this candidate.
