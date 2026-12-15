# Florinida FR 0.5.5

## Changelog since 0.5.1.1

- **24/7 Store Alarm.** One to three robbers have a 90% chance of a waiting driver and a 10% chance of a standoff. The getaway car can use three surveyed parking spots. The driver waits for the crew to board before starting a pursuit. Suspect markers expire after ten seconds.
- **Earlier getaway.** Streaming starts at 175 m. The car and driver can spawn at 130 m independently of the shop floor. Robber placement starts at 100 m. At 50 m the crew heads for the car, even if you are still driving. Loading and blocked bays can delay the escape.
- **Hook towing.** The truck checks for room at the front, then the rear. It can search farther up a busy road, turn past the vehicle and reverse toward it. If it misses a turn, a stopped truck can reposition once in a verified clear bay. The driver checks alignment and the winch path before loading.
- **Cuffing.** Restored the Test #7 paired animation and positioning. The officer and suspect can shift or turn to find space. The cuff prop follows the restrained person. Direct cuffs remain a fallback if the animation cannot start.
- **Emergency lighting.** Restored the Test #7 lighting behavior. Scene lighting aims white forward and amber rearward. Brightness controls the reach of reflected light. Removing the roof bar stops its projected light. Use F2 to cycle patterns.
- **Cop Jason.** Choose Cop Jason at the locker to wear the Key Lento uniform. While on duty as Jason, the mod checks and restores his starting honor score and condition. Brief notifications can still appear.
- **Stolen Car.** Streaming starts at 225 m, placement at 150 m and pursuit at 80 m. Cars with an alarm use the game's own alarm cycle.
- **EMS and controls.** Ambulances can retry a blocked departure using another street. F3 binds a radio action. F7 and F8 are free for other mods. The native prompts and numpad controls remain available.

## Install or update

1. Close the game and launcher. Run **FlorinidaFR-Setup-0.5.5.exe**. The installer includes the mod and HUD. It needs internet access if it has to download ViceHook.
2. Select your active installation and check the launcher name. For Frontier, select the folder containing `launcher.cmd` and `bin`. Choose **Install** or **Update**. Existing controls, station settings and MDT records stay in place.
3. Start free roam, put the phone away and press **T**. Choose **Go on duty** and press **Enter**. Look for **Available** above the minimap.

**Verification.** Three calls in a VODKA 0.7.0 Series X playtest confirmed a seated driver, boarding and pursuit at all three parking spots with the driver option forced. The new 130 m and 50 m triggers and the latest towing changes have simulation coverage. Their timing and reliability still need live confirmation.

**Known issues.** A locked store door or blocked parking can interrupt an escape. Hook trucks may still fail to reach the vehicle. Try the flatbed if that happens. Cuff animations can skip or drift, and a cuff may appear on only one wrist. Light spill can flicker. A hat or wardrobe change may trigger an outfit reset.

## Retained features

The radio, MDT, marked backup cars, flatbed pickup from awkward angles and prisoner transport remain available. VISE is optional.

## Previous fixes in 0.5.1.1

The unified installer detects LARP, LARP Frontier and VODKA. For Frontier, it sets `LARP_TRAINER=1` only if the setting is absent. Keyboard and mouse input still work without the optional trainer connection.

## Previous fixes in 0.5.1

### ViceMenu startup error

With official ViceMenu 0.9.0 or 0.9.1 in the selected mods folder, Setup downloads [ViceHook 0.9.1](https://github.com/0x000NULL/vicehook/releases/tag/v0.9.1) if the DLL is missing. If Setup recognizes a conflicting 0.3.2 or 0.3.3 DLL from Florinida FR, choose **Repair** to save the old DLL as `mods/ViceHook.dll.<id>.bak` and install 0.9.1. **Cancel** leaves the files alone. Setup keeps the original `ViceMenu.asi` and leaves custom runtimes untouched.

### VODKA duty menu

The 0.5.0 build waited for LARP trainer input when opening the radio on VODKA. The new plugin selects VODKA input when running under vodka.exe. LARP still uses its own trainer controls. GPS recognizes the VODKA game window with and without the frame counter.

For VODKA, enable native mods and check the optional extra mods folder for older copies of Florinida FR.dll. A duplicate can load before the updated plugin. No LARP_TRAINER setting is needed on VODKA.

### Three dispatch changes

- Stolen car gives passing traffic two checks to clear the original spot. If it stays blocked, dispatch looks for an open lane within 40 m and then up to 75 m. The assigned model stays the same. Follow the vehicle marker. If all nearby lanes are occupied, dispatch waits.
- Shots fired checks whether a suspect has left the encounter and is fleeing. It can retry a dropped task twice per suspect. Surrender, custody and intentional releases take priority.
- Stabbing begins placement at 100 m. The radio still confirms arrival at 40 m. Streaming and available ground can affect the first visible spawn.

## Test coverage and known limits

This release targets Windows x64 and Scarlett 1.0.2.1. Offline checks use LARP and VODKA 0.7.0 runtime files. A player on VODKA 0.7.3 confirmed radio access, duty and an active Stabbing call after manually reinstalling ViceHook on 0.5.1. Full Series S gameplay remains unverified. The game, launcher and save files are not included.

Store doors can still stay locked. Use the flatbed if hook towing fails. Cuff animation timing, single-wrist cuffs and emergency light spill remain under review. See README.md for a first shift, controls, features and troubleshooting.
