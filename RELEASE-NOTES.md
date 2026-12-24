# Florinida FR 0.8.0

See [installation and downloads](README.md#install-or-update). Several workflows still need in-game confirmation, listed under [known issues](#known-issues-and-open-checks).

## Changelog since 0.7.0

- **Action wheel.** Hold **Y** or **LB + left-stick click**, aim and release. The choices follow your situation: on foot, patrol, pursuit, traffic stop, custody or K9. Pull Over, Find a new spot and the K9 Tackle, Lie Down, Stay and Sit commands have their own icons in a new two-tone set. If the target changes before you release, nothing is sent and a message says why.
- **Controller bindings.** Bind radio rows to controller buttons with **F3** or controller **Y**. Conflicts are named, and a saved control keeps its button.
- **K9 Patrol.** Spawn or adopt a police Malinois, then use follow, stay, track, contain, tackle and vehicle commands. The lethal attack is a separate radio command and is never on the wheel. Based on DutchxArms' K9 Patrol.
- **Talk.** Focus on a person and press **R** at the Talk prompt. **H** and the wheel open the same conversation. Choices appear beside the person and replies appear as subtitles. Request ID and Talk are offered up to 7 m away.
- **Traffic stops.** Drivers look further for clear space off the lane, signal and wait for passing traffic. With emergency lights on, a stop starts with two short siren bursts. Use **Find a new spot** or **Use GPS pin for stop** to move a stopped car.
- **Arrests and tackles.** Ground cuffing is about two seconds shorter. You can move about two seconds before the cuffs are applied. Freeze always comes before Cuff in a standing arrest. A prisoner's escort pace now follows yours.
- **Custody and booking.** Each prisoner keeps their own seat. At intake, focus selects who is booked, and the wheel opens the charge form. If a charge cannot be saved, none are kept and the prisoner stays in custody.
- **Roadblocks and backup.** Roadblocks stay on the suspect's side of a median and use two staggered cars on a two-lane road. Backup keeps its assigned suspect, continues on foot from a blocked car and matches your station car's finish.
- **Calls and EMS.** Shots Fired requests one to five suspects. Store alarms rotate between the 24/7 and outdoor getaways at Arrow Gas and Flip Flop House. A patient who was down counts as recovered only once seen upright.
- **Dispatch.** Press **Y** to accept or **N** to decline a visible offer, even while sprinting or holding the wheel open.
- **Equipment.** Sidearm handling is updated to CopHolster 0.7.8. Belt pistols are checked again after car trips, and uniform changes that fail are undone.
- **Map.** One department marker shows from afar, with coloured service icons up close.

## Known issues and open checks

There is no clean gameplay sign-off for 0.8.0. In a partial session on a pre-release build, a player used Talk with R, made three stops with hazard lights showing, gave K9 commands, tackled suspects, took one officer tackle through to cuffs and saw a suspect hit a roadblock.

- **Tackles.** One tackle in that session was refused because the ground position did not fit. Obstacles and slopes can also prevent cuffs. Check that the suspect is restrained before you walk away.
- **Store alarms.** One robbery call in that session was cancelled with "No clear landing outside the shop". Request another call if this happens.
- **Not yet confirmed in game.** Escort pace, seating a prisoner, booking from the car, two prisoners at intake, a dog and prisoner in one car, EMS recovery, backup opening fire on arrival, and full shifts on controller and on keyboard.
- **Offline tests.** The custody simulation stops during traffic-stop selection. The input simulation still expects a tow action without a marked vehicle. These checks remain open.
- **Uniforms and visuals.** Cop Jason and Cop Lucia remain experimental. Neck seams, cuff alignment and belt items can look wrong.
- **Launchers.** LARP Frontier and Series S still need in-game verification.

Follow the [field guide](PLAYTEST.md) to help check these.

Thanks to [DutchxArms](https://github.com/dutchxarms/GTA6-Copholster) and [Proper](https://github.com/properrrr/VIbrant). See [credits](CREDITS.md) for the contributions and licenses.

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
