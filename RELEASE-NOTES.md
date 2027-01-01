# Florinida FR 1.1.0

More to do on patrol, 13 new calls, an AI partner, a siren box, six languages and support for more launchers. Setup keeps your settings and records. See [installation and downloads](README.md#install-or-update).

## Changelog since 1.0.0

**On patrol**

- **Traffic offenders.** On free patrol, a driver near your police car may speed, run a red light, weave, crawl, block a lane, drive without lights, with high beams, on a flat tire or in a wrecked car, make an illegal U-turn or drive on the wrong side of the road. You get a message and a red **!** over the car for five seconds. Pull them over, or let them go.
- **152 violations** to ticket, up from 39.
- **Street encounters.** A street robbery, carjacking, road rage, drug deal or fight can happen close to you without a dispatch call. Dispatch also tells you when the game starts one of its own street events near you.

**Calls**

- **13 new calls.** Officer down, a man with a machine gun, assist on a pursuit, on a traffic stop and on a felony stop, drug deal, domestic disturbance, welfare check, person in crisis, crash with a trapped driver, road rage, street robbery and carjacking. Press **E** for the next step when a prompt shows.
- **Distance.** Calls are chosen by how far you have to drive, up to 1.25 km by road where there are streets that close. The radio shows the driving distance too.
- A call you accept where you already stand moves to another street. A finished call closes when you drive about 150 m away, and stays open if a suspect escapes.

**Units**

- **AI partner.** Call one from **Request assistance** or the wheel. They follow you, ride in front, watch people you hold and shoot back.
- **Backup** shoots back, goes after a shooter who is hiding, drives harder in a chase, and watches suspects or takes a post at the scene. A unit that gets stuck out of your sight is moved to a clear road.
- **Air support** arrives behind the suspect, stays with them and recovers if it hangs.
- **Chases.** Losing sight of a driver for a moment no longer loses them. Their marker shows only while someone can see them.

**Cars, prisoners and controls**

- **Siren box.** Its own keys for lights, siren, extra tones, a manual siren, an air horn, turn signals, hazards and high beams. See [Controls](README.md#controls).
- **Headlights.** **H** switches them on and off in any road vehicle while you are on duty.
- **Prisoners.** **Numpad 4** also takes a prisoner out of the car. Every station has a jail.
- **My changed keys** in Police services lists the keys you changed.
- Police cars have their license plates again.
- **Traffic stops.** Drivers find a parking place more reliably, brake for people in the way and no longer park with the whole car on the pavement at a low kerb.
- Tickets from 0.8.1 count in your totals again.

**Languages and voices**

- **English, French, Spanish, German, Portuguese and Arabic.** Choose in Setup or on the radio under **Police services**. Dispatch speaks your language if Windows has a voice for it, and English if not. Map labels and place names stay English.
- **AI voices (optional).** Setup can add an FFR edition of Leonida Voices, so you can talk to people with your microphone. Off unless you tick it. It needs your own free Gemini key. What you say and details of the scene are sent to Google, and the conversation text is kept in a log on your PC. People have the same name, age and address as on their ID, and know what the call or stop is about.

**Launchers**

- Setup also recognises VODKA Continued, Suspect, Darner, VIctory Bogdy, Mandy, Clancy and Tequila.

**Crash near Hamlet police station**

- The game itself can crash there while it draws text placed in the world. FFR now skips the one step that fails.

Thanks to [j5bak928-a11y](https://github.com/j5bak928-a11y) for the fixes to calls, jails, stuck units and VODKA Continued.

## Known issues and open checks

Test builds of these changes were played on VODKA with keyboard and mouse. The exact release files have not been played yet.

- **Launchers.** Only VODKA has been played with this version. Setup is tested on the other folder layouts, but their players still need to confirm the mod in game.
- **Call distance.** The game can only measure some of the roads in time. Calls are chosen from the streets it measured. If it measures none, FFR uses the straight line.
- **Broken cars.** A flat tire, wreck or wrong lights are put on a car before you see it. None turned up in the last ten-minute test, so they may be rare.
- **Hamlet station.** Officers inside can still react to you, and some staff doors can still show the break-in option. If the game crashes near the station, please send `ViceHook-crash.txt`: no player's file has confirmed the cause yet.
- **Headlights.** Not yet confirmed in game.
- **Roadblocks.** One player reported a roadblock car that stayed where it was. Please send your log if you see this.
- **Traffic lights.** FFR cannot read a light's color. A light that turns green just after the car leaves still counts as red.
- **The game's own street events** are reported to you, not dispatched as calls. FFR cannot start them or see how they end.
- **Translations** have not been checked by native speakers.
- **From 1.0.0.** The open checks listed below for 1.0.0 still apply, apart from the offline test failures, which are fixed.

Follow the [field guide](PLAYTEST.md) to help check these. After a problem, open Setup, pick your game folder and choose **Create bug report**.

Thanks to [DutchxArms](https://github.com/dutchxarms/GTA6-Copholster), [Proper](https://github.com/properrrr/VIbrant), [Infinitedynamo](https://github.com/Infinitedynamo/Inf_Vehcontrol) and [ssyst3m](https://github.com/ssyst3mfr/leonida-voices). See [credits](CREDITS.md) for the contributions and licenses.

# Florinida FR 1.0.0

FFR now covers all of Leonida: 17 departments, calls anywhere on the map, printed tickets, evidence and a court that weighs it. Setup keeps your settings and records. See [installation and downloads](README.md#install-or-update).

## Changelog since 0.8.1

**Departments**

- **17 departments.** Ten more city police departments, the Kelly, Leonard, Mariana and Lummox County sheriffs, Leonida Highway Patrol and Leonida Park Rangers join Key Lento. Each has its own officers, uniforms, marked cars, MDC name and station.
- **Hamlet Police Department.** Duty, armory, locker, motor pool and workshop are at their own floating icons inside the station.
- **Motorcycles.** Vice City, Vice Beach, Vice-Dale, Capri, Leonard County, Lummox County and Highway Patrol have a police motorcycle, a rider's uniform and motorcycle backup. A prisoner cannot ride on one.
- **Uniform options.** Change the hat, change the shirt where there is a second one, and wear a POLICE or SHERIFF vest. The vest adds no protection. Highway Patrol has none.
- **Leonida State Prison.** Every department can book prisoners there. Prisoner transport uses the closest jail.

**On patrol**

- **Calls near you.** Calls appear 200 m to 1.25 km away, anywhere on the map. Store alarms can happen at 177 more businesses.
- **New calls.** Street fight, suspicious person, and hit and run.
- **Radar and plate reader.** New units. Lock a speed with its plate, or set a limit and let the radar lock the first car above it.
- **Backup.** In a pursuit, one car chases and the others follow in a line. A Dispatch setting, off by default, sends a unit to serious calls.
- **Escort.** Your officer holds the prisoner's arm, and they walk, run and stop with you.
- **Scene tools.** Cones and barriers, and a body camera overlay you can switch on and off.
- **Voices.** Prisoners talk on the ride, drivers can be calm, nervous or annoyed, and radio chatter works in every department.

**Traffic stops, evidence and court**

- **MDC in the car.** Records open on the patrol car's laptop. Motorcycles use a tablet. It no longer opens anywhere else.
- **Driver lookup.** Open the record of whoever drives the car ahead of you.
- **Tickets.** Choose from 39 violations, fill in the form, print it in the car and serve it. Drivers can refuse to sign. Minor violations can be a written warning.
- **Breath test.** For a stopped driver, with a tester in your officer's hand.
- **Searches.** Legal and illegal items on people, in cabins and in trunks. What is in a trunk is there before you search it.
- **Evidence and court.** Bag items, take photos and collect dropped weapons. The court weighs what you bring and sets the sentence.

**Changed and fixed**

- **No wanted level.** Police ignore you on and off duty. Story missions that need a wanted level may not progress while FFR is installed.
- **Notifications** are larger and sit above the minimap.
- **Alt-tab.** The radio, notices and voices carry on while another window is in front.
- **Smaller fixes.** A refused roadblock keeps the old one in place. The dog can hold someone without a time limit. Talking no longer drops dispatch messages. Drivers ordered out stay out and no longer lock the car.

## Known issues and open checks

Test builds of these changes were played on VODKA with keyboard and mouse. The exact release files have not been played yet.

- **Hamlet station.** Officers inside can still react to you, and some staff doors can still show the break-in option.
- **Not yet confirmed in game.** Each new department's full set of cars, uniforms and backup, the state prison, the department workshop, backup on serious calls, the new breath test pose, written warnings, drivers who refuse to sign, evidence bags and photos, court results, the three new calls, backup in a line, barriers, prisoners talking, radio chatter outside Key Lento, booking two prisoners one after the other, and the controller.
- **Laptops.** The picture was lined up in game for the Lowline and Stanier. Other cars use measurements from the game files and may be slightly off.
- **Workshop.** It cannot repaint a car in every department's own colour. Take out a new car if you changed its paint.
- **Trunks.** A gun the game put in a trunk stays visible after you bag it.
- **Hit and run** has no crash scene or injured person to visit.
- **Dispatch.** A street name with no recording is left out, and the area is named instead.
- **EMS.** Recovery can be reported as unconfirmed for a crash patient who walks away after being treated.
- **Store alarms.** A robbery call can be cancelled with "No clear landing outside the shop". Request another call if this happens.
- **Offline tests.** The custody simulation still reports 360 failures that were already in 0.8.1. Most are traffic stop checks, because the simulation has no ground for a driver to park on.
- **Uniforms and visuals.** Cop Jason and Cop Lucia remain experimental. Neck seams, cuff alignment and belt items can look wrong.
- **Launchers.** LARP Frontier and Series S still need in-game verification.

Follow the [field guide](PLAYTEST.md) to help check these.

Thanks to [DutchxArms](https://github.com/dutchxarms/GTA6-Copholster) and [Proper](https://github.com/properrrr/VIbrant). See [credits](CREDITS.md) for the contributions and licenses.

# Florinida FR 0.8.1

A stability update for 0.8.0 with no new features. Setup keeps your settings and records. See [installation and downloads](README.md#install-or-update).

## Changelog since 0.8.0

- **Prisoners.** A person you arrest on the street now stays in your car for the ride. A cuffed prisoner who falls is held again once they stand up.
- **Second arrest.** Freeze and Cuff work on the next person while another prisoner is seated in your car. If someone you froze never put their hands up, freezing them again repeats the order. The wheel offers Seat from either rear door when the other rear seat is free.
- **Cuffing.** Getting ready to cuff only holds your movement while the suspect is within reach.
- **Suspects.** They stop trying to fight once they are held, down or gone.
- **EMS.** Medics treat a patient for about six seconds, then check twice that they are up and unhurt. A store clerk can be treated. If an ambulance cannot get to you, the message now says so.
- **Prisoner transport.** The van keeps going while it is getting closer to the jail, and the prisoner stays in it.
- **Pausing.** Time spent paused no longer counts against backup, EMS or the transport van.
- **Outfits.** Your own clothes are kept until they can be put back. The locker refuses to restore your story character while someone is in custody.
- **Controls.** **Esc** in the radio goes back one step without opening the pause menu. Ready stance and Tackle work from a controller button. No action can take the emergency assistance key.
- **Towing.** Your marked car stays marked if a tow truck cannot be sent.
- **Recovery.** The siren and wanted level script restarts after a fault.

## Known issues and open checks

Test builds of these changes were played on VODKA with keyboard and mouse. Escort, seating, booking one prisoner, a dog and prisoner in one car, EMS, prisoner transport, towing and the uniforms worked in those sessions.

- **Not yet confirmed in game.** Seat on the wheel for a second prisoner, booking two prisoners one after the other, treating a store clerk, and the controller changes. The radio can also seat a second prisoner.
- **Ambulances.** One ambulance did not reach the scene in time during testing. The cause is unknown. Request EMS again if this happens.
- **Tackles.** Obstacles and slopes can prevent cuffs. Check that the suspect is restrained before you walk away.
- **Store alarms.** A robbery call can be cancelled with "No clear landing outside the shop". Request another call if this happens.
- **Traffic stops.** A driver can stop in the lane after giving up on a spot. Use **Find a new spot** to move them.
- **Offline tests.** The custody simulation still reports 396 failures that were already in 0.8.0. Most are traffic stop checks, because the simulation has no ground for a driver to park on. Parking is only checked in game.
- **Uniforms and visuals.** Cop Jason and Cop Lucia remain experimental. Neck seams, cuff alignment and belt items can look wrong.
- **Launchers.** LARP Frontier and Series S still need in-game verification.

Follow the [field guide](PLAYTEST.md) to help check these.

Thanks to [DutchxArms](https://github.com/dutchxarms/GTA6-Copholster) and [Proper](https://github.com/properrrr/VIbrant). See [credits](CREDITS.md) for the contributions and licenses.

# Florinida FR 0.8.0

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
