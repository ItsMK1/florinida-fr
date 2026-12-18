# Florinida FR 0.7.0

## Changelog since 0.6.0

- **Holster ready and quick draw.** Press **Z** in a duty outfit to rest your hand on the holster. Walk normally, use your usual draw control for a faster draw, or press **Z** again to relax. Available to station police models, Cop Jason and Cop Lucia.
- **Arrests.** Press **N** on foot for a running tackle. Eight approach directions lead into paired cuffing with a chance of resistance. The officer can move up to two seconds earlier during a synchronized prone arrest.
- **Traffic stops and pursuits.** Drivers look for usable roadside space beyond the mapped lane edge. Roadblocks survey the road ahead of the suspect and deploy patrol vehicles, barriers and spike strips when space allows.
- **Emergency lighting.** Cycle compatible VIbrant FR patterns with **F2**. Adjust reflected light and reach through the radio. **N** cycles the response code in a vehicle.
- **On duty.** Updated radio and tablet handling, pistol draw and stow behavior, native interactions and dispatch notifications.

## Install and upgrade

Both downloads include VIbrant FR. Disable standalone CopHolster, VIbrant and Lightbar. Close the game, select your launcher folder and choose **Install** or **Update**. Press **T** in free roam to open the radio.

Fresh installs without ViceMenu use ViceHook 0.15.0. Setup preserves installed hooks, settings and MDT records. Older hooks may lack the VISE support needed for lighting. See [installation and compatibility](README.md#install-or-update).

## Known issues and testing

- Obstacles or interrupted movement can prevent a tackle from reaching cuffs. Verify the suspect is restrained before escorting them.
- Belt visibility and prisoner seating can be inconsistent after vehicle transitions. Roadblocks can stand down if the route changes or the site becomes unsafe.
- Offline checks passed on LARP and VODKA with Scarlett 1.0.2.1. The latest holster changes, Frontier and Series S still need in-game verification.

## Credits

Thanks to **DutchxArms** for permission to adapt [CopHolster 0.7.5](https://github.com/dutchxarms/GTA6-Copholster) and **Proper** for the [VIbrant 0.15.5](https://github.com/properrrr/VIbrant) lighting code. See [credits](CREDITS.md) and [testing](TESTING.md).

## Previous version · 0.6.0

Choose your callsign, hear dispatch check in during a pursuit and talk to people on patrol. This update expands the Key Lento shift from the first radio call to prisoner pickup.

### Changelog since 0.5.5

- **Departments and callsigns.** Select Key Lento Police Dept and choose 17B3, 17D2 or 17S1 each shift. Dispatch welcomes your unit and uses its callsign on calls, pursuits and accepted service requests, including prisoner transport.
- **Dispatch audio.** Hear prerecorded synthetic speech, background radio traffic, arrival reports and status checks. Replay the last transmission, adjust dispatch volume, choose chatter frequency and control which calls appear automatically.
- **Pursuits and backup.** Direction updates use known street names or a nearby landmark. The update includes 505 street entries. Ground backup looks for a road near a valid suspect and falls back to your position. Hold End for 1.2 seconds to request emergency assistance.
- **Patrol and conversations.** Watch for vehicle alerts on the plate reader. Use H when the Talk prompt appears. Ask a welfare question or follow up based on the person's situation. Some detained people will decline to answer.
- **Custody.** Numpad 1 toggles freeze and release. Numpad 2 toggles cuffs. Standing arrests have a 20% chance of resistance by default. Updated paired animations, wrist placement and sound effects give clearer feedback.
- **Callouts.** Shots Fired begins loading at 300 m, attempts placement at 200 m and activates at 150 m. Store Alarm tries to place the getaway car at 250 m and sends the crew to it at 110 m when an escape is available.
- **Uniforms and vehicles.** Try Cop Lucia or Cop Jason on the matching story character. Hook towing has revised approach checks. Stop at the Arrow Gas service marker and press E to repair and refuel.

### Install or update

1. Close the game and launcher. Download **FlorinidaFR-Setup-0.6.0.exe** from the release assets. The installer includes the mod, HUD, dispatch audio and street table. Setup needs internet access if it must download ViceHook.
2. Select the active launcher folder. Choose **Install** or **Update**. Setup preserves existing controls, station settings and MDT records.
3. Load free roam, put away the phone and press **T**. Select **Key Lento Police Dept → Go on duty**, then pick a callsign. **Teleport to Station** is an optional choice on the duty menu.
4. Open **Police services → Dispatch settings** to adjust radio traffic, volume and call offers.

The manual package is **Florinida-FR-0.6.0.zip**. Use one installation method. GitHub's automatic source archives are for development.

### Compatibility

- Windows x64, Scarlett 1.0.2.1. The installer supports LARP, LARP Frontier and VODKA. ViceHook is required.
- Development playtests used VODKA 0.7.0 on Series X. The release checks cover LARP and VODKA offline. Series S and Frontier still need in-game confirmation for this version.

### Known issues

- **Uniforms are experimental.** Changing a hat or another clothing item can remove Lucia's outfit or restore story clothes. Skin tone may differ. Jason's badge can appear black, shoulder patches can disappear and the belt may persist. Use **Restore story character** or go off duty. A standard officer outfit is available as a fallback.
- **Custody.** Hands and cuffs can drift or clip. The paired animation may skip. Check custody status before arranging pickup.
- **Service vehicles.** Traffic and tight spaces can interrupt tow alignment, backup arrival or departure. Try the flatbed if the hook truck cannot reach a vehicle.
- **Lighting and equipment.** Reflected light may flicker. A holstered item may disappear visually after a vehicle transition.
- **Calls and radio.** Blocked parking or closed shop doors can change a getaway. A vehicle alert does not guarantee a sighting. Unknown streets use area reports. Some speech can fall back to a Windows voice.

### Future plans

- Revisit staffed police roadblocks, the experimental draw animation and holster visuals. All three are excluded from 0.6.0.
- Improve uniform stability and arrest alignment. Key Lento is the only playable department. Other departments marked **SOON** are previews.
