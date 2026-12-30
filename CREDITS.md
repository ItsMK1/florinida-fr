# Florinida FR credits

<img src="assets/branding/florinida-fr-logo.png" width="110" alt="Florinida FR shield">

Jason's duty profile lock uses the temperament research by lixiangwuxian and Gamen0ut documented in [Kerosene's Criminal Profile implementation](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/src/criminal.cpp).

Florinida FR is a community patrol mod. Original Florinida FR code is licensed under [GPL-3.0-only](LICENSE). The shield and coastal patrol banner were created for this project with OpenAI image generation.

The project owner supplied the handset image and the Key Lento Police Department seal used in the radio and MDT. Both are embedded in the renderer. The public alarm uses generated audio unless the player selects a local recording.

## Holster and emergency lighting

- **DutchxArms** created [CopHolster](https://github.com/dutchxarms/GTA6-Copholster). With his permission, FFR adapts CopHolster 0.7.8 for its C++ patrol system. His work covers police sidearm handling, vehicle recovery, Jason and Lucia duty belts, the hand-on-holster stance, natural walking and quick draw. CopHolster © 2026 DutchxArms. The original Luau script is separate and retains its own license.
- **DutchxArms** also created **K9 Patrol 0.8.20**, which he supplied for FFR. FFR 0.8.0 adapts its K9 handling as native C++ inside the patrol system, with no VISE runtime dependency. Features include spawning a police Malinois or adopting a dressed Malinois, follow, stay, sit, lie down, heel, recall, tracking, containment, tackle, vehicle riding and dismissal. FFR gives every command its own radio row, and lethal attack is a separately named command. The police outfit loader adapts the [VISE 0.6.0 model outfit helper](https://github.com/letilav0/VISE/blob/v0.6.0/core/src/model_outfits.cpp) by letilav0. See the [MIT notice](patrol/NOTICE.md). The standalone tuning options, F9 and E listeners and double-tap attack are omitted. K9 Patrol © 2026 DutchxArms. The original Luau script is separate and retains its own license; disable it when FFR is installed.
- **Proper (properrrr)** created [VIbrant](https://github.com/properrrr/VIbrant). FFR adapts [VIbrant 0.15.5](https://github.com/properrrr/VIbrant/releases/tag/0.15.5) for emergency lighting patterns and vehicle layout checks. The [VIbrant FR companion](vibrant/README.txt) runs without the standalone panel. FFR supplies the radio controls, F2 pattern selection and siren controls. See the [GPL-3.0 license](vibrant/LICENSE.txt) and [upstream notices](vibrant/UPSTREAM.txt) for Keiran Ross's Lightbar, VISE and ViceNativeELS.

- **Infinitedynamo** created [Infinite Vehicle Control](https://github.com/Infinitedynamo/Inf_Vehcontrol). With permission, FFR adapts its siren box, keys and turn signal behavior (1.3.2) as native C++. FFR does not include its script.

- **ssyst3m** created [Leonida Voices](https://github.com/ssyst3mfr/leonida-voices) (GPL-3.0). With permission, Setup can add an FFR edition with Spanish, German and Arabic, and a guard that leaves people in FFR's hands alone. Its [changes](voices/FFR-CHANGES.md), [notices](voices/THIRD-PARTY.md) and source are in the `voices` folder.

## Radar design

The radar and body camera overlays imitate real equipment. Florinida FR is a fan project and is not affiliated with or endorsed by the makers of STALKER radar or Axon.

[Prowler Radar by opus49](https://www.lcpdfr.com/downloads/gta5mods/scripts/38133-prowler-radar/) inspired the instrument display. Florinida FR draws its own segmented numbers, front and rear plate windows and patrol speed. No Prowler assets or code are bundled.

## Code, interfaces and data

Cop Jason follows the outfit transfer approach in [Leonida Patrol’s uniform script](https://github.com/Zockernext/leonida-patrol/blob/v1.1.2/scripts/lib/leonida_patrol_uniform.luau) and [native helper](https://github.com/Zockernext/leonida-patrol/blob/v1.1.2/plugin-src/src/main.cpp). Our implementation uses the collection layout documented in [VISE 0.6.0](https://github.com/letilav0/VISE/blob/v0.6.0/core/include/vise/outfit_collections.hpp). The earlier wearable lookup used [Kerosene’s wardrobe research](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/src/wardrobe.cpp). [MIT notices](patrol/NOTICE.md)

- Ethan Aldrich (0x000NULL) and the ViceHook contributors provided the SDK declarations and mod runtime. The native identifiers and signatures derive from modpapi's ScriptHook VI NativeDB, build 1794606036, revision 505c54a. The project adapts a subset and its argument handling. [Attribution and source links](patrol/NOTICE.md) · [ViceHook MIT license](patrol/ViceHook-LICENSE.txt)
- modpapi and ScriptHook VI contributors provided the D3D12 renderer and draw-list foundation, distributed here with matching source and the GPL-3.0 license. Omar Cornut and the Dear ImGui contributors provided the UI library; Tsuda Kageyu and the MinHook contributors provided MinHook. Vyacheslav Patkov wrote the Hacker Disassembler Engine used within MinHook. [Renderer provenance](renderer/README.md) · [Renderer license](renderer/LICENSE) · [Dear ImGui license](renderer/imgui/LICENSE.txt) · [MinHook notices](renderer/minhook/LICENSE.txt)
- Dear ImGui includes Sean Barrett and the stb contributors' font, rectangle-packing and text-editing libraries. Their notices are preserved in the bundled headers. [Bundled ImGui and stb sources](renderer/imgui/)
- letilav0's VISE documented the native interaction definition and label convention used by the driver-window prompt. [VISE attribution and MIT notice](patrol/NOTICE.md)
- FFR also uses letilav0's [VISE animation player](https://github.com/letilav0/VISE/blob/main/plugins/vise-menu/src/anim_player.hpp) as a reference for the Series X scripted animation parameter layout.
- skicarver522 and the VI Emotes Contributors created [VI-Emotes](https://github.com/skicarver522/VI-Emotes). The paired timing and separate monitoring of each partner in its v2.0.1 `group_watch` informed how FFR checks both roles in its native arrest and tackle animations. FFR's version is an independent implementation. No VI-Emotes code or assets are included.
- ACDevkit and the Kerosene contributors provided the versioned ViceHook distribution used by the installer and reference examples for nearby vehicle queries. FFR uses their [vehicle catalogue](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/data/vehicles.txt) and [spawn timing](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/src/vehicles.cpp) as references for police and recovery vehicles. Marek-Codex’s Kerosene vehicle customization work and letilav0’s VISE research informed the paint catalog, RGB matching and mod slot checks. [Kerosene](https://github.com/ACDevkit/Kerosene)
- The secondary check for paint on factory vehicles uses the fitted-item layout documented by Gamen0ut and Kerosene contributors in [vehmods.cpp](https://github.com/ACDevkit/Kerosene/blob/e185d444912bb926d7f6a9d07d6467403c50535e/src/vehmods.cpp).
- gtadb.org and contributors provided landmark coordinates and area names under CC BY 4.0. Florinida FR uses selected positions from Kerosene's reformatted catalog. The VIper community's waypoint implementation informed the GPS integration. [Landmarks](https://map.gtadb.org) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) · [Catalog](https://github.com/ACDevkit/Kerosene/blob/main/data/locations.txt) · [VIper](https://github.com/viper-community/viper)
- The [VODKA launcher](https://github.com/skuza-oss/vodka/tree/v0.7.3) and [ACDevkit ViceHook controller API](https://github.com/ACDevkit/vicehook/blob/larp-support/sdk/inc/main.h#L46-L66) provide the host and input interfaces used by the VODKA path.
- The LARP runtime and launcher teams provided the Windows playtest environment and trainer input contract. Rockstar Games created the underlying game and world. [LARP trainer documentation](https://github.com/gamingwithhomie/larp/blob/33974a0/docs/controls-and-input.md)
- AvixWinner's AI NPCs supplied a field-interaction reference. KillianG's mod SDK and ragetools' native catalog were technical references. GTA6Walk, GTATown, All Things How and GTAMap supplied map and location references. The development notes identify the specific pages used. [AI NPCs](https://github.com/AvixWinner/ai-npcs) · [Technical and map references](TESTING.md)

## Design references

- Echooo’s [Improved Pursuit AI 1.2](https://www.lcpdfr.com/downloads/gta5mods/datafile/39547-improved-pursuit-ai/) inspired the trailing distance and driver ability settings for ground backup during a pursuit.

- The LSPDFR team and its callout community inspired the patrol loop, traffic-stop dialogue and requests for assistance. [LSPDFR](https://www.lcpdfr.com/lspdfr/)
- Zockernext's Leonida Patrol inspired the installer workflow, spoken ID checks, evidence by charge, pursuit work and shift reports. [Leonida Patrol 0.8.0](https://github.com/Zockernext/leonida-patrol/releases/tag/v0.8.0)
- [Leonida Patrol 1.0.0](https://github.com/Zockernext/leonida-patrol/tree/v1.0.0) by Zockernext provided a reference for queuing radio transmissions and comparing pull-over tasks. Florinida FR synthesizes its own dispatch audio locally and includes no Leonida Patrol voice clips.

## Audio

- The bundled VIbrant source includes the confirmation tone `ST300 On.ogg` from [Luxart Vehicle Control](https://github.com/TrevorBarns/luxart-vehicle-control) (GPL-3.0), with upstream credits to Lt. Caine, TrevorBarns and Faction. See the [audio notice](vibrant/AUDIO-NOTICE.txt).
- The siren box recordings (`assets/audio/siren-*.wav`) come unchanged from [VIbrant 0.15.10](https://github.com/properrrr/VIbrant), whose maintainer confirmed their redistribution. VIbrant names their sources as the Whelen Cencom Sapphire 2.0, Raw Tones and Whelen 295 Siren 3.0 packs and a supplied air horn recording. The recordists' names are not known. Brand names only describe the source.
- The lock and release cues are trimmed, converted excerpts of [handcuff.wav by Erdie](https://freesound.org/people/Erdie/sounds/22414/), used under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
- Dialogue and dispatcher clips are synthetic. The production tools included [Kyutai Pocket TTS](https://huggingface.co/kyutai/pocket-tts), [the ONNX conversion](https://huggingface.co/KevinAHM/pocket-tts-onnx), [sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx) and [Kokoro](https://huggingface.co/hexgrad/Kokoro-82M). The installer contains rendered audio. It does not install speech models.
- The dispatcher used the Expresso reference from [Kyutai’s voice collection](https://huggingface.co/kyutai/tts-voices), from [EXPRESSO by Meta AI](https://github.com/facebookresearch/textlesslib/tree/main/examples/expresso), [CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/). Please keep this voice bank for noncommercial use. The recordings were synthesized, edited and filtered for the radio. The two transmission effects were generated for this project.
