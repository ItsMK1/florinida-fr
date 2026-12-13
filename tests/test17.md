# 0.1.2-dev Test 17 • VODKA 0.7.0 • Custody

Use the separate Test 17 profile. All runtime results are pending. The automated cases use a simulated native interface.

## What to observe

1. Freeze a standing pedestrian. Once hands are raised, cuff from behind and again on another subject from the side. Check whether both actors animate, and whether either snaps to idle. Cuffs alone are a separate result.
2. Start walking immediately after the cuffs appear. Try escort during the arrest and again after it finishes. Walk, turn, pause and resume. A standing subject should follow on the officer's left. Check for walking in place or jerking. There is no scripted wrist reach.
3. With a living incapacitated prisoner on the ground, request movement. Watch the lift, walk a few steps, stop and wait for separation. Try canceling a pickup before contact and requesting a seat or transport during put-down. No second officer should take over while attached.
4. Repeat with a recovered subject. Check that the old pickup does not restart. Verify ordinary release and rear-seat handoff still work.

## Evidence and limits

- In the local Series X library, noncombat arrest and arrest_pt2 contain 11 and 23 matched role pairs. The two long left clips total about 8.1 seconds if chained. The guard protects an observed task across brief gaps. The actual selection and sequence are up to the game.
- Kerosene b1794606036 labels combat attribute 13 CanArrest. Test 17 temporarily enables it for the arresting officer when needed. The library does not establish that the player can always perform the officer role.
- Script 80b5a349 at 021b61–021bbe checks carriability before clearing tasks and preparing an injured subject. Its 01c49d–01c4fc path requests the same configuration with state zero. 220b60aa at 03863e uses two false flags for release. Native pickup gets 8.5 seconds. A close, idle, still-downed subject can use the old attachment fallback.
- Standing escort uses native offset follow. The arrest locomotion pairs examined were idle clips. There is no verified paired walking grip in this build.
- In the FR log, check "arrest observations" for target detention, officer activity, task 12 and grip. Each newly seen signal triggers a sample. "Cuffs confirmed via fallback" means direct restraint. "Native injured pickup requested" requires a subsequent attachment confirmation. Neither proves a visible animation.
