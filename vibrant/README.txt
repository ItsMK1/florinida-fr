VIbrant FR for Florinida FR 0.7.0
=========================================

This is a headless build of Proper's VIbrant 0.15.5, modified December 17, 2026.
https://github.com/properrrr/VIbrant/releases/tag/0.15.5
Release archive SHA-256 696922bbd0c75f500f6a2cdbcdec3c87f3ac54ee1b6ebd9ab523fd7bd7fbee9c
See LICENSE.txt and UPSTREAM.txt for the project and third-party notices.

Build from the Florinida FR project root with PowerShell 7.
  ./build.ps1 -VibrantZig C:\path\to\zig.exe
For the companion and offline layout checks alone, run
  ./vibrant/build.ps1 -Zig C:\path\to\zig.exe -Test

The 0.7.0 release includes VIbrantFR.asi in both Setup and the full ZIP.
Clean installs without ViceMenu use ViceHook 0.15.0. Updates preserve
the existing runtime. The field test used ViceHook 0.14.0.
A source build without -VibrantZig omits the companion.
Use a fresh launch, avoiding hot reload and other lighting plugins.

Florinida handles the radio and N's native siren stages. F2 cycles presets
on the issued unit. The companion runs VIbrant's guarded preset engine,
without its HUD, input handling, custom audio, AI lighting or added spill.
It releases the pattern on foot, off duty or if commands stop arriving.
The Montagne is a candidate for the 99f3e778 layout. Its stock data must
match at runtime before the first change. See VIbrantFR.log for selection,
guard failures and restoration, and Florinida FR.log for requests.
An allowed preset mask is a compatibility check. Compare the visible bulbs
from the hood and trunk to confirm placement and timing.
