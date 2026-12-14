# Florinida FR 0.5.1

## One installer for LARP and VODKA

Use FlorinidaFR-Setup-0.5.1.exe with either launcher. Choose the folder containing vodka.exe for VODKA or series-x.cmd or series-s.cmd for LARP. Setup shows the detected launcher and installs the same gameplay plugin and HUD in both. Run it once per installation. Existing settings, station locations, MDT records and ViceHook are preserved.

## Fixed the VODKA duty menu

The 0.5.0 build waited for LARP trainer input when opening the radio on VODKA. The new plugin selects VODKA input when running under vodka.exe. LARP still uses its own trainer controls. GPS recognizes the VODKA game window with and without the frame counter.

For VODKA, enable native mods and check the optional extra mods folder for older copies of Florinida FR.dll. A duplicate can load before the updated plugin. No LARP_TRAINER setting is needed on VODKA.

## First check after updating

1. Start free roam, put the phone away and press T or your custom radio key.
2. Choose Go on duty and press Enter. Look for Available above the minimap.
3. Close and reopen the radio. Accept a call and check the route.
4. If the old message appears, check the newest startup lines in mods/Florinida FR.log for 0.5.1 and Input / VODKA. If you report a problem, include both launcher and ViceHook versions and the first step that failed.

## Three dispatch changes

- Stolen car gives passing traffic two checks to clear the original spot. If it stays blocked, dispatch looks for an open lane within 40 m and then up to 75 m. The assigned model stays the same. Follow the vehicle marker. If all nearby lanes are occupied, dispatch waits.
- Shots fired checks whether a suspect has left the encounter and is fleeing. It can retry a dropped task twice per suspect. Surrender, custody and intentional releases take priority.
- Stabbing begins placement at 100 m. The radio still confirms arrival at 40 m. Streaming and available ground can affect the first visible spawn.

## Test coverage and known limits

This candidate targets Windows x64 and Scarlett 1.0.2.1. Offline checks use LARP and VODKA 0.7.0 runtime files. Live gameplay on VODKA 0.7.3 and full Series S playthroughs remain unverified. The game, launcher and save files are not included.

Store doors can still stay locked. Use the flatbed if hook towing fails. Cuff animation timing, single-wrist cuffs and emergency light spill remain under review. See README.md for a first shift, controls, features and troubleshooting.
