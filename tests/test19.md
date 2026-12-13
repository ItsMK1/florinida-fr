# Test 19 — Trainer fleet on VODKA 0.7.0

Run **Start FFR Test 19.cmd** in the FFR copy after closing story mode. Check the startup log for **test 19 / trainer fleet**. Test 18 remains available for comparison.

## What to check in game

1. Issue a fresh Police Montagne with no matching parked unit available. Compare its equipment with Kerosene → Police & Service → Police Montagne. Check the roof bar, Key Lento markings, wheels and white paint on delivery and again after driving away.
2. Before visiting the station, request two patrol units. Compare both to the motor pool Lowline after five seconds. Repeat after taking a marked station Lowline. Check the paint after the approach and after the units join a chase. Request prisoner transport and check that its Lowline also keeps the white paint after arrival.
3. Call air support. Compare the aircraft and decal with Kerosene → Emergency & Military → polmav. Confirm tracking and the spotlight still work.
4. Mark an empty civilian car on an open road, request Tow Truck and compare the truck with Kerosene → Industrial & Utility → towtruck. Look for the recovery driver, rear alignment, gradual attachment and departure.
5. Repeat with Flatbed. The trainer lists one towtruck and no separate flatbed. FR uses that truck for both requests. Four level contacts across the vehicle footprint, below roof height, permit deck loading. Three consecutive clear misses switch to rear towing. An obstructed or unverifiable surface must never authorize deck loading.

Record the service, location, visible model and any changes between spawn and arrival. If something is wrong, keep a screenshot and the session log.

## Offline evidence

The two local Kerosene vehicle catalogues matched SHA-256 `3F65FEFE131BFA3A9EF4C50F95290405A0072E57630742AFBD75688E07733D15`. The reference source is ACDevkit/Kerosene at `e185d444912bb926d7f6a9d07d6467403c50535e`. ViceMenu spawner rows in the local research library independently identify the aircraft, truck and operator.

| Trainer entry | Model | Setup |
| --- | --- | --- |
| Police Montagne | AB8A9425D879B1C4 | B6213FB3, followed by verified decal, bar and wheel fitment |
| Police Lowline | E72C86983FEF4C16 | 25A217E7 by default, F8C7DE61 as the alternate Key Lento kit. A recognized station kit takes priority. |
| polmav | 58FC7079F9A30ABA | Factory appearance |
| towtruck | 3F0D910B190DB6FC | Try 689467FE only on a compatible kit, otherwise keep the stock truck |
| s_m_x_aa_towtruckdriver_00 | 4A2710A23AF0756A | Tow and Flatbed |

The local library links the recovery livery 08FD33B2 to Yankee configuration 2. That configuration has truckbed E5AD64B7 in slot 1C9DD6FE. The log records whether the engine returned that part. Its physical fit still depends on the deck measurement.

The offline tests exercise model IDs, setup timing, paint retries, operator selection, loading and cancellation with simulated native calls. Visual appearance and actual collision geometry still require a live check.
