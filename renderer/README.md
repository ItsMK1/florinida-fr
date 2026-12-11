# Florinida FR renderer

The radio uses the D3D12 renderer and draw list from [ScriptHook VI](https://github.com/modpapi/scripthook-vi). The upstream files, the bridge and its build command are provided here under GPL-3.0. The bridge exposes the draw list to Florinida FR. It loads no scripts.

Dear ImGui revision c1aaac65e896a45f81f47a4d68f9959e0f86c859 is included under its MIT license. MinHook revision c3fcafdc10146beb5919319d0683e44e3c30d537 is included under its accompanying license. Their source and notices are in imgui and minhook.

The public build draws an original handheld housing and department insignia in the renderer. Their source is included.

From a Visual Studio x64 developer prompt, run renderer\build.cmd from the project root. Run out\hud-test.exe early to verify drawing and resizing with a D3D12 WARP device.

The V3 HUD ABI retains a screen-crop operation. Its WARP tests exercise capture and token changes on four surface formats. The Florinida FR ID card uses text and document artwork only. Opening a card submits zero screen-crop requests.
