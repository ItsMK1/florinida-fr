# Florinida FR 0.1.2-dev • Test 21

Use **Start FFR Test 21.cmd** in the isolated VODKA 0.7.0 FFR folder. The log should say **test 21 / field response**. Test 20 remains available for comparison. No XYZ. All visual outcomes below need in-game verification.

## First pass

1. End a normal traffic stop while the driver is still seated. Leave the lane clear. Watch the car pull away after the halt, handbrake and pause are released. Repeat a stop that ends before parking.
2. Compare a traffic-stop runner with Stolen Buffalo on similar roads. Look for early acceleration, cornering and continued tracking out of sight. Both use native escape with the vehicle estimate. Only the ambient driver gets a one-time cruise request once mission 8 starts. Check the log for retention and cruise confirmation. Buffalo's driving and spawn point are unchanged.
3. Call EMS for two downed NPCs in a parking lot. Check road access near the patients, staff reaching each one, whether they get up, and departure. Record patients still on the ground separately from health restoration. No new CPR animation.
4. Request a Montagne with a parked factory unit available near the desk. Check white paint, wheels, roof bar and police livery. Try again without one. The fresh spawn still uses the trainer preset. Record the two cases separately.
5. Walk along an empty car from trunk to door. Only the game should draw the marking prompt. At the door F should enter. Num 9 should mark on foot even without a prompt, and toggle radar in a patrol car. The status strip should keep showing duty status.
6. Dispatch Tow Truck, then Flatbed for a second car on clear pavement. Check the actual body, loading and departure. Both requests require a verified recovery bed on the same chassis. Save a screenshot if it is still a box. Record a refused dispatch separately. A flatbed should reposition after a failed deck check and explain a persistent failure.
7. Freeze a standing NPC, wait for both hands, then cuff. Look for a turn and paired animation separately from the cuff state. Escort through turns and a pause. Check catch-up and seating. Follow uses walking tasks, with no confirmed paired wrist grip.
8. Choose **Arrow Gas robbery** from the call board. Check the exterior pair, alarm position, approach, response and clearance. Repeat the original **Store alarm** when the 24/7 is open. The new dispatch leaves existing door rules intact.

## Test 20 comparison

The completed run returned exit code 0 and peaked at 106 mph. The log recorded one direct cuff fallback and zero arrests confirmed after the task. EMS tried treatment six times. Backup, spotlight, Buffalo flight and the county coroner van passed the player's visual check.

When reporting a failure, include the time, call, location and what the NPC or vehicle actually did. The profile saves its FR log, ViceHook log, pursuit samples and session summary locally under FFR/Test21/logs on exit.
