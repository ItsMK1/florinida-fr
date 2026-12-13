# Test 18 • VODKA 0.7.0 • Pursuit and services

This local profile inherits the Test 17 custody changes. Offline tests simulate game responses. Visual behavior is still pending.

## What to look for

1. Accept Stolen Buffalo, then provoke a traffic-stop escape. Check the car and driver appear together. On a straight, note whether a car that settles into ordinary driving recovers. After an obstruction, look for recovery or an actual exit. A driver trapped after two failed exit retries can try the engine's escape mission again from rest in an upright, driveable vehicle.
2. Stand at an unlocked empty car door and target it. Check F still enters. The existing status strip should show the tow shortcut on foot. Try Num 9 by default, then move to the hood or trunk to check the native prompt. A granted interaction may still be visually suppressed by the game. Num 9 in the patrol driver's seat should still toggle radar.
3. Call a tow or flatbed when the rig has to turn around to load. Check that it parks rear toward the selected car and waits until aligned. A failed alignment should time out without loading through the truck.
4. Call EMS to two patients. Observe both, especially when one recovers or becomes unavailable while the crew is on scene. Check the crew boards and leaves. A self-recovery is separate from confirmed treatment.
5. Recheck the [Test 17 arrest and escort cases](test17.md).

## Evidence and limits

The local Series X library Findings.md task table shows that task 227 appears in multiple driving contexts. One sample of a different mission is insufficient to replace an active drive. Three consecutive readings while moving with task 227 and no native flight indication trigger one new escape order. An intact mission 8 stays under native control even if its speed is low. The earlier 22 mph log included mission 8. This build does not establish a fix for that case.

A temporary missing Buffalo driver-seat read no longer starts an uninitialized pursuit. If it persists for ten seconds at contact with no on-foot driver, dispatch retries placement. Tow alignment uses the same native parking command as traffic stops. The crew's heading is compared in radians. The standalone tow interaction and its F binding are unchanged away from unlocked doors.
