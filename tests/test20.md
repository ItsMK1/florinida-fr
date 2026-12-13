# Test 20 — Leonard County coroner van

Run **Start FFR Test 20.cmd** in the separate VODKA 0.7.0 - FFR copy after closing story mode. The existing test profiles stay available.

## Live checks

1. Request Coroner beside a deceased civilian. Expect a Declasse ’98 Burrito with the county seal and CORONER lettering on both sides. Check again when the van stops. Note the paint, plate and tint for comparison.
2. Check that the worker reaches the body, loads it inside the cargo area, boards and departs. Repeat with two bodies. Watch for feet protruding or the load clipping through the van.
3. Request EMS separately for an injured civilian. The ambulance should still respond. Tow and Flatbed should still use the Yankee.
4. If the markings are missing, save a side view and the session log. Search for `Coroner / Burrito`. The expected decal is `995A7B57`. If it fails, the vehicle still responds and the radio reports unconfirmed markings after bounded retries.

## Evidence and scope

[Player report](https://www.reddit.com/r/GTAVI/comments/1yfdvdd/another_registrable_law_enforcement_vehicle_found/) identified the vehicle family. Kerosene lists `burrito` under Vans & Buses. ViceMenu and the Series X 1.0.2.1 library match it to `6D2E53BDC0867BE1` and vehicle `AFBB2CA4`.

The local SixNG vehicle metadata contains four guaranteed choices in Burrito part group 14 (zero-based). Group 14 is separate from factory preset numbering. Livery records for brand `E7C43D72` connect the decal to the original CORONER lettering, Leonard County seal and both side graphics. No texture files ship with FR.

| Slot | Part |
| --- | --- |
| 805D8F10 | 995A7B57 |
| F225A922 | 8F0467FE |
| 232D2B5F | 5ECA4156 |
| 84FC20A8 | 0DA1FCC2 |

When available, `557B85F9` is a plain light base for the four parts. The exact plate, tint and paint of the free-roam van remain unverified. The setup preserves the existing coroner crew and the pickup logic. Offline simulations check part selection, late reset, rejection, model mismatch, two-body collection and departure.
