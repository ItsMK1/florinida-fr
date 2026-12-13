# Series X 0.1.2-dev Test 15

One gameplay change from [Test 14](test14.md). Stolen Buffalo and traffic-stop escapes request the suspect vehicle's estimated maximum speed on each new native escape order. The estimate comes from the suspect car, including when the officer is on foot. A missing, nonfinite or nonpositive estimate falls back to the game script's 40 m/s. The task keeps that request until a new order is needed. FR does not set a cruise ceiling or make mid-chase speed, handling or style adjustments.

## Focused playtest

Use PowerShell 7 with `out/test15/Start-Test15.ps1`. The launcher verifies the package and preserves the prior build before switching. The Series X profile has no XYZ script.

1. Take Stolen Buffalo. Confirm a seated driver appears. On a clear straight, note whether the car builds speed or settles around 22 mph.
2. Follow a traffic-stop runner through a turn and out onto a straight. Check for unnecessary braking, acceleration after the turn and collisions.

The session folder in out/test15 includes pursuits.csv with measured and requested mph. The test log records vehicle estimate or script fallback on each order. A high request alone does not establish that the car accelerated.

Offline tests checked the native speed argument for both target variants, a slow car, invalid readings and a stable change of pursuer. A simulated launcher exit captured 22 mph actual and 133 mph requested as separate values. This is fixture data only. No Test 15 gameplay has been run.
