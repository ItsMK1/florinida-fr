# Florinida FR on VODKA 0.7.0

Use the command files inside **VODKA 0.7.0 - FFR**. Close the game before switching.

- **Start FFR Main.cmd** runs 0.1.1 with the Vodka input and GPS changes.
- **Start FFR Test 15.cmd** runs 0.1.2-dev Test 15. The native escape request uses the vehicle's estimated maximum speed. An invalid estimate falls back to 40 m/s.
- **Start FFR Test 16.cmd** runs [Test 16](../tests/test16.md) in its own directory. It inherits Test 15's pursuit settings.
- **Start FFR Test 17.cmd** runs [Test 17](../tests/test17.md) with arrest, escort and injured carry changes.
- **Start FFR Test 18.cmd** runs [Test 18](../tests/test18.md) with pursuit, tow and EMS changes. Its local session summary counts arrest tasks, direct cuffs, pickup confirmations and EMS attempts. When speed samples exist, `pursuits.csv` records measured and requested speeds alongside the type of chase and the native mission. Neither counters nor samples establish visible animations or treatment success.
- **Start FFR Test 19.cmd** runs [Test 19](../tests/test19.md) with trainer-based police vehicles and tow dispatch.
- **Start FFR Test 20.cmd** runs [Test 20](../tests/test20.md) with the Leonard County coroner van.
- **Start FFR Test 21.cmd** runs [Test 21](../tests/test21.md) with traffic stop, service response, custody and Arrow Gas changes.
- **Start FFR Test 23.cmd** runs [Test 23](../tests/test23.md) with 24/7 exterior placement, two-medic attendance, prone patient recovery checks and vehicle-sized tow prompts.
- **Start FFR Test 24.cmd** runs [Test 24](../tests/test24.md) with the indoor 24/7 encounter, on-duty door request, separate tow bodies and parallel medic treatment.
- **Start FFR Test 22.cmd** runs [Test 22](../tests/test22.md) with recovery alignment, custody handoff and Montagne changes. Session summaries count recovery dispatches, parking timeouts, loaded departures, observed hands-up poses and escort timeouts.
- Add `-CheckOnly` to any command from a terminal for a preflight without gameplay.
- The regular Vodka launcher does not select an FFR profile. Keep FR out of the shared mods folder.

The FFR copy has its own executable, ViceHook 0.3.3, Kerosene, bindings, shader cache and settings. All profiles read the same external game files. Main and Test 15 start with copies of their LARP saves, storage, controls, station settings and MDT records. Tests 16 through 24 start from the preceding isolated test profile. Progress stays under `FFR/Main`, `FFR/Test`, `FFR/Test16`, `FFR/Test17`, `FFR/Test18`, `FFR/Test19`, `FFR/Test20`, `FFR/Test21`, `FFR/Test22` `FFR/Test23` or `FFR/Test24`. Each test profile reads its local alarm WAV from the research library. No XYZ plugin is needed. Session logs and a summary go under the selected profile's logs directory on exit. They stay on this PC.

The shortcuts use PowerShell 7. If the original PowerShell path changes they look for the current Codex runtime or pwsh on PATH. The input adapter polls ViceHook's getPadState on its script thread and calls blockGameInput for controller menu navigation. The existing FR keyboard handler still handles T. GPS recognizes the local Vodka game window title.

## Local reproduction

These scripts target the pinned local source revisions and directory layout. Start with a separate portable runtime copy named `VODKA 0.7.0 - FFR`. Repoint its launcher paths for the executable, data, cache, bindings and shader replacements into that copy. Keep gameDir on the existing game files. Use a new build output directory each time. From the test repository in PowerShell 7 with Visual Studio C++ x64 tools installed, run

```powershell
$copy = '..\VODKA 0.7.0 - FFR'
foreach ($channel in 'Main','Test') {
    .\vodka\Build-Vodka.ps1 -Channel $channel -BuildRoot out\vodka-new -Vodka $copy
}
.\vodka\Install-Profiles.ps1 -BuildRoot out\vodka-new -Vodka $copy
```

To add Test 16 to the existing copy after Test 15 is closed, run

```powershell
.\vodka\Build-Vodka.ps1 -Channel Test16 -BuildRoot out\vodka-new -Vodka $copy
.\vodka\Install-Profiles.ps1 -BuildRoot out\vodka-new -Vodka $copy -Test16Only
```

To add Test 17 after Test 16 is closed, run

```powershell
.\vodka\Build-Vodka.ps1 -Channel Test17 -BuildRoot out\vodka-new -Vodka $copy
.\vodka\Install-Profiles.ps1 -BuildRoot out\vodka-new -Vodka $copy -Test17Only
```

For Test 18, close Test 17 and repeat the preceding two commands with `-Channel Test18` and `-Test18Only`. For Test 19, use `-Channel Test19` and `-Test19Only` after Test 18 exits. For Test 20, use `-Channel Test20` and `-Test20Only` after Test 19 exits. For Test 21, use `-Channel Test21` and `-Test21Only` after Test 20 exits. For Test 22, use `-Channel Test22` and `-Test22Only` after Test 21 exits. For Test 23, use `-Channel Test23` and `-Test23Only` after Test 22 exits. For Test 24, use `-Channel Test24` and `-Test24Only` after Test 23 exits. Both scripts read source revisions from `Builds.psd1`.

The installer refuses occupied destinations. The build exports pinned Git revisions into the output directory. Only those snapshots receive the adapter and the adjusted GPS test. Offline checks use the copied runtime image without entering gameplay, plus simulated patrol, radio, input and HUD checks. In-game loading, T, controller input, GPS, saving and the pursuit still need live confirmation. This is a local build only.
