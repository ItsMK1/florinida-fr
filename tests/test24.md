# Florinida FR 0.1.2 Test · build 24

This branch contains source. The public 0.1.1 installer stays on its existing release. Test 24 targets the Series X 1.0.2.1 game build. The isolated VODKA 0.7.0 profile uses ViceHook 0.3.3 and separate save data. The startup log should contain **test 24 / indoor response**. Do not share saves, game files or the local business alarm recording.

## Field checks

1. **Key Lento 24/7.** Try a closed store off duty, then approach the same entrance on foot while on duty. Check whether you can physically enter and exit even if the clock badge remains. Leave the area, return off duty and verify normal hours apply. A store that is already unlocked should stay untouched.
2. **Store alarm.** Accept KL-ALARM outside. Look for the clerk behind the counter, the robber across from the clerk and a lookout in the aisle. Looking through glass should not start the encounter. Walk inside. Confirm reactions, alarm location and cleanup. A blocked or unloaded interior should wait. KL-ARROW is a separate gas forecourt call.
3. **EMS.** Call once for three downed pedestrians. Check that each medic approaches a separate patient, someone attends the third and the unit can leave. Record actual mobility for each. Health restored while still prone counts as a failure. Check one injured vehicle occupant separately. No new CPR animation.
4. **Recovery.** Approach a stationary empty vehicle. Check the bound tow key on the status strip, normal F entry and Num 9 marking. Repeat near the bumper. Request a hook truck, then a flatbed for another vehicle. The services share a Yankee cab but must have distinct bodies. The hook service requires the game's tow-arm check. Record any refusal, distant or circling unit, incorrect marker, failed loading or abandoned vehicle. Rear attachment is scripted.
5. **Motor pool.** Leave parked police cars in place. Request a Montagne at Key Lento. Note original station unit versus a fresh spawn, color, roof bar, livery and any blocked bay. Fresh paint and the parked-car lookup still need visual verification.
6. **Custody.** Freeze a standing civilian, wait for raised hands, cuff and escort. Record whether both actors animate, whether the subject stays close and whether the game applied cuffs directly. Paired animations and a standing escort grip remain unconfirmed.

## Evidence for developers

The local Series X index links convenience_ky_28_sg10999 to the 24/7 storefront in ky_metadata (774151ae78cac147) and the sales room in ky28_gas_1. The model key comes from ky_28_generic. The script calls in 4f929213, d7fa93b8, 78bc8dd8 and 08d17348 informed the object lookup, temporary unlock request and release. No persistent business schedule or clock changes. Other businesses are out of scope.

Check **Store door** log lines separately for object detection, lock readback, entry and release. A successful request is not proof of entry. For EMS compare the two medic numbers, recovery attempts and timeouts. For custody compare paired task observations and direct cuffs. Include the scene, time, controls, expected result and what actually happened. Review logs for private details before sharing.
