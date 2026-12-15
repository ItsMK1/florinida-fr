# Florinida FR 0.5.1.1

## Changelog since 0.5.1

- **Radio fix.** Pressing T on LARP or LARP Frontier could leave the radio waiting for trainer input. Keyboard and mouse now work when the optional controller connection is absent. If it becomes available later, the radio picks it up between menus. An open trainer menu still takes priority.
- **One installer for LARP, LARP Frontier and VODKA.** Setup checks Frontier's registered installation, recognizes its launcher alongside the Series scripts and identifies it in bug reports. It also checks for running Frontier game variants before making changes.
- **Automatic Frontier configuration.** Install and Update add `LARP_TRAINER=1` to Frontier's `env.ini` when unset. Explicit values, including `0`, are preserved. Uninstall keeps the preference. Standard LARP and VODKA launcher settings stay untouched.

## Install or update

1. Close the game and launcher. Run **FlorinidaFR-Setup-0.5.1.1.exe**. The installer includes the mod and HUD. It needs internet access if it has to download ViceHook.
2. Select your active installation and check the launcher name. For Frontier, select the folder containing `launcher.cmd` and `bin`. Choose **Install** or **Update**. Existing controls, station settings and MDT records stay in place.
3. Start free roam, put the phone away and press **T**. Choose **Go on duty** and press **Enter**. Look for **Available** above the minimap.

**Verification.** Installer checks used disposable launcher folders. Radio checks used simulated input. Live Frontier gameplay and physical controller behavior still need confirmation.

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
