# Contributing to Florinida FR

Original project contributions use [GPL-3.0-only](LICENSE). Include attribution and the applicable upstream notice when contributing third-party material.

For a gameplay report use the [playtest guide](PLAYTEST.md). For a code change, open a focused pull request with the observed failure, changed behavior, test steps, build/profile and remaining live checks. Link its issue. Include a regression case when existing tests miss the fault.

Build on 64-bit Windows with Visual Studio 2022 C++ x64 tools, Windows SDK, Windows PowerShell and the .NET Framework 4.x compiler. From the source root run `.\build.ps1`. It creates the mod, manual ZIP and branded setup EXE in `out`. To rebuild packaging against existing binaries, run `.\New-FlorinidaFRPackage.ps1` followed by `.\setup\build.ps1`.

The [test guide](TESTING.md#building-and-checking-a-candidate) covers both launcher paths. Supply `-LarpFolder` and `-VodkaFolder` together to run the same plugin against both runtimes. The installer tests use `-ReferenceMods` and `-VodkaReferenceMods` to read the corresponding ViceHook files for disposable installs. Use separate game and save folders for live checks.

Keep game files, saves, databases, personal configs, logs and local build output outside pull requests. Preserve the notices for reused work and identify the source and license of any new dependency. See [credits](CREDITS.md).

To exercise the Windows form itself, run `powershell.exe -STA -NoProfile -File .\tests\check-setup-window.ps1 -ReferenceMods 'path to mods'` after building. It clicks the real setup buttons in a disposable Series S launcher fixture. This verifies installer behavior and does not test Series S gameplay.
