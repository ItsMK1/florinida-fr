# Test 10c · Series X

This test build adds an original banana variant to KL-ALARM. Each new accepted assignment draws one uniform digit. Only zero selects the banana plan. Travel, interior streaming retries and first contact do not roll again. The other nine outcomes keep the three previous plans and their no-repeat behavior. Two consecutive banana calls are possible.

The prop comes from the local installation. The prop name prop_am_banana_01a hashes to 7e2afdb7. Program 9d877d9e references prop e26a849f, which uses the same model in nine matching layouts. The scene uses the existing shop actors, with its own timing, clerk and suspect answers. The clerk may be unavailable if a suitable interior position never loads. If prop creation fails, the dialogue and surrender still run.

## Live checks still needed

- On contact, confirm hand placement and a visible drop before surrender. Check clerk and suspect questions and cancel during the reveal. Confirm no orphan prop, forced reattachment or repeat surrender. Compare with an ordinary call.
- Cuff a standing subject. Test a second command while either actor is still performing the arrest. Confirm that transport and escort wait until the task finishes and the cuff state is confirmed. Check release, interrupted arrest and assistance for a downed subject.
- Verify the existing escort and downed attachment separately. A generic carry task still lacks a verified configuration for dragging a person. Do not treat the attachment as proof of native paired dragging.
- Pursuit settings are unchanged from Test 10b. Check traffic queues and tight corners, switch between a vehicle and on foot, then regain line of sight before 30 seconds.

## Offline checks

Run tests/check-patrol.ps1 against the isolated Series X profile. The harness covers all ten possible draws, assignment stability, normal and missing prop validation, timed surrender, no reattachment, dialogue reset, an early cuff flag, a transient arrest flag and the direct cuff fallback. These tests exercise game-call arguments and simulated state changes. They cannot measure animation quality or NPC driving in gameplay.
