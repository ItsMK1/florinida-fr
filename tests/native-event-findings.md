# Test 10b offline event findings

Series X, executable build 1.0.2.1, timestamp 1794606036. The main script and story000 script archives yielded 746 programs with no decode errors. The layout index has 2,275 layouts. Save slot titles describe progress. This audit used the installed event programs and English label references and did not change any save.

## Changes in the test candidate

* **Hands up.** In program `ca6d261c`, routine `262c0`, the task with the player as the target uses `TASK_HANDS_UP(subject, -1, player, -1, 1)`. Routine `20997` targets a named entity with a different final flag. The first pattern also appears with variable actors in `974213cc` routine `3523e`. The Freeze action now uses the player variant, preserves a raised pose, and retries a low pose at most twice. The existing release clears the task. Check a prolonged hold, repeated Freeze, arrest and release.
* **Vehicle escape.** Program `3dbf3026` uses mission 8 in five places. Routine `70fa` targets a vehicle three times. Routine `779c` targets a ped twice. All five calls supply speed 40, style `0x00100014`, then `-1.0, -1.0, true`. Test 10b uses the style and trailing parameters for both targets and retains dynamic speed for open roads, turns and traffic. Backup still uses its own previous style. These call sites do not establish what every ambient NPC does or the meaning of every flag.

## Other leads

* **Exit 8.** The English objective key `5e356e6c` resolves only to `e27526d0`. That program references 27 distinct keys from the 29-key race table. In routine `21c43` the style, racing modifier and aggression calls use the same named entity `c91319c6`. The routine checks a waypoint recording. Other routines query the nearest recorded waypoint. The program has no direct call to either of the two mission natives used above. The objective is a strong match for the challenge. The vehicle model and color remain unconfirmed. No race settings were applied to pursuits.
* **Arrest and escort.** In `b4d0c0e0` the player is the subject of an arrest in `3629`. Cuff and uncuff calls are in another routine, `18fb`. This does not establish a paired animation with the player as officer. Florinida already calls the arrest task for a standing subject and separately checks cuff state. `774bf99e` routine `8437` references carry configuration and a carry task. The carried object or person and the correct drag configuration remain unverified.
* **Robbery.** All 11 keys from English table `1b54010` point to `9d877d9e`. The alarm check identified there is for a vehicle. The separate Robber and Intervene pair from `1b67250` points to `7a8ee38d`, which references a scenario point and a carry task. Keys from `1b4c010` split across `7f2a03cf` and `f731eb9d`. These are leads. No specific clerk, bag, storefront alarm or second video has been verified from these references alone.

## How to recheck

Use sixng 0.38.1 locally on the same build. Index the two script archives, use `story-layouts` for placements and `script-code` for the native reference index. Use `text` to identify label keys, then `script-code --find` for their program references. Check individual routines for the actual target and literal arguments. A program-level match alone cannot establish task order. Keep local analysis outputs outside the distribution.

Native names and signatures were matched by handler address against [ViceHook v0.3.2](https://github.com/0x000NULL/vicehook/blob/v0.3.2/data/natives-1794606036.json), derived from [modpapi's ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The comparisons above are project analysis. No game scripts are included. Offline simulations can check arguments and transitions. They cannot establish animation playback or collision rates.
