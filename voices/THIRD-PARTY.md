# Third-party material / Code et données de tiers

Leonida Voices, Copyright (c) 2026 ssyst3mfr and contributors, is distributed under GPL-3.0-only (see `LICENSE`).
The original code of versions up to v1.8.0 was also released under MIT; that text and notice stay in
`third_party/LICENSE-LeonidaVoices-MIT`. Source code: https://github.com/ssyst3mfr/leonida-voices

It ships, adapts or uses the following, each under its own licence. Original MIT notices remain in effect.

## In this repository

| What | Author / source | Licence | Used for |
|---|---|---|---|
| SixNG 0.49.0 | SixNG contributors | GPL-3.0-only | Animation decoder adapted from `crates/sixng-core/src/anim.rs` into C++ in `src/lipsync.inc` on 2026-12-15. |
| [VODKA](https://github.com/skuza-oss/vodka) | VODKA contributors | GPL | XApu command layout reference in `crates/larp-hle/src/modules/apu.rs`. |
| **ViceHook SDK** (`third_party/vicehook/sdk`) | Ethan Aldrich ([0x000NULL/vicehook](https://github.com/0x000NULL/vicehook)), `larp-support` branch by [ACDevkit/vicehook](https://github.com/ACDevkit/vicehook) | MIT — `third_party/vicehook/LICENSE`, `third_party/vicehook/NOTICE.md` | Headers to call the game's natives, draw the overlay menu and read keys. `ViceHook.def` lists its exports to make the import library. `ViceHook.dll` is shipped in the release. |
| **GTA VI NativeDB** (`third_party/vicehook/data/natives-1794606036.json`) | [ScriptHook VI](https://github.com/modpapi/scripthook-vi) | CC BY 4.0 — `third_party/vicehook/data/LICENSE-nativedb` | Native names and ids; `tools/gen_ids.py` turns the ones the mod uses into `src/ids.inc`. Included unchanged. |
| **Kerosene** | [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) | MIT — `third_party/LICENSE-Kerosene` | `src/wallet.h` (player cash, from `src/wallet.cpp`); weapon give / removal method and weapon table (`src/gameitems.h`, `src/weapons_table.inc`); `data/anims.tsv` (1,424 scenario labels from `src/animations_data.inc`, used to pick a working animation); GTA VI combat attribute ids (`fighterStyle` in `src/actions.inc`). |
| **ViceNET** | [trevaun23/ViceNET](https://github.com/trevaun23/ViceNET) (paired-anim catalog decoded by RageMC, ViceNET PR #3) | MIT — `third_party/LICENSE-ViceNET` | Methods reimplemented in `src/world.inc` and `src/living.inc`: lip sync by playing the NPC's own game lines at volume 0 (speech-params block), muting nearby ambient speech, paired animations and gestures (`PLAY_ENTITY_SCRIPTED_ANIM` argument block, after the Paired Anim Player mod, and the GTA VI 1.0.2.1 dict/clip hashes), the native crash guard, the weather table (Kerosene's, via ViceNET), the brawl half-health rule; and, in `src/more.inc`, its other actions rewritten for this mod (debts, romance states, own car, errands, nicknames, formation and pace, drunkness, combat style flags 7/8/43, outfit change by respawning the same model, seat switching). `src/mind.h` adapts its memory and relationship methods (`memory.go`, `relprogress.go`, `memfilter.go`: weight, age, place and similarity of a memory, feelings moved by events), and `src/phone.inc` follows the principle of its phone (texts, groups, meetings, unprompted texts). No code copied verbatim except those data tables and argument layouts. |
| **ai-npcs** | [AvixWinner/ai-npcs](https://github.com/AvixWinner/ai-npcs) (`helper/data`) | GPL-3.0-or-later — `third_party/LICENSE-GPL-3.0.txt` | `data/scenarios.tsv` (scenario names) and `data/districts.tsv` (Leonida district points). Data files only, kept under their licence; no code from that project is used. See `data/SOURCE.txt`. |
| **Menyoo DX12** | [joeplenty/menyoo-dx12](https://github.com/joeplenty/menyoo-dx12) | see its repository | `tools/gen_peds.py` reads the game model names from Menyoo's `names.json` at build time to make `src/peds.inc` (model key → kind of person). Only the game's model names are kept, not Menyoo's labels. No code copied. The protagonists' model keys also come from that list. |

## Downloaded on the player's PC by `service/install.ps1` (not redistributed)

| What | Author | Licence |
|---|---|---|
| [Whisper large-v3-turbo](https://huggingface.co/openai/whisper-large-v3-turbo) (speech to text) | OpenAI | MIT |
| [Qwen3-TTS 12Hz 0.6B Base](https://huggingface.co/Qwen/Qwen3-TTS-12Hz-0.6B-Base) (voices) · [Qwen3-TTS](https://github.com/Qwen/Qwen3-TTS) | Alibaba Qwen team | Apache-2.0 |
| [faster-qwen3-tts](https://github.com/andimarafioti/faster-qwen3-tts) (fast Qwen3-TTS with CUDA graphs) | Andrés Marafioti | MIT |
| [Pocket TTS](https://github.com/kyutai-labs/pocket-tts) 4.0.1 (voices of the AMD version; `service/pocket-*.yaml` are its settings, with other paths) | Kyutai | MIT |
| [Pocket TTS model and voices](https://huggingface.co/kyutai/pocket-tts-without-voice-cloning) (French, English, Portuguese), made from [these recordings](https://huggingface.co/kyutai/tts-voices) | Kyutai, VCTK, CML-TTS, voice donors and others | CC BY 4.0; each recording's licence is on that page |
| [Parakeet TDT 0.6B v3](https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3), [ONNX version](https://huggingface.co/csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8) (backup listening of the AMD version) | NVIDIA, Fangjun Kuang | CC BY 4.0 |
| [sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx) (runs Parakeet) | k2-fsa | Apache-2.0 |
| [Piper](https://github.com/OHF-voice/piper1-gpl) (backup voices on the CPU) | Open Home Foundation / Rhasspy | GPL-3.0-or-later |
| [Piper voices](https://huggingface.co/rhasspy/piper-voices) fr_FR tom / siwis, en_US ryan / amy, ru_RU dmitri / irina, pt_BR faber | Rhasspy and the voices' datasets | each voice's `MODEL_CARD` |
| [PyTorch](https://pytorch.org), [Transformers](https://github.com/huggingface/transformers), [Accelerate](https://github.com/huggingface/accelerate), [huggingface_hub](https://github.com/huggingface/huggingface_hub) | Meta / PyTorch Foundation, Hugging Face | BSD-3-Clause, Apache-2.0 |
| [FastAPI](https://github.com/fastapi/fastapi), [Uvicorn](https://uvicorn.dev/), [python-soundfile](https://github.com/bastibe/python-soundfile), [NumPy](https://numpy.org), [ONNX Runtime](https://onnxruntime.ai) | their authors | MIT, BSD-3-Clause |
| [uv](https://docs.astral.sh/uv/) (installs Python and the packages, if missing) | Astral | MIT / Apache-2.0 |

## Online services (your own keys)

- [Google Gemini API](https://ai.google.dev/) — NPC answers, and the voice design / Gemini voices.
- [Groq](https://console.groq.com/) — NPC answers (models such as `qwen/qwen3.8-27b`, `openai/gpt-oss-120b`).

Their terms apply to what you send them. Only text goes to Groq; Gemini receives the text, or your recorded line
when the local service is not used. Nothing is sent to anyone else.

## Runtime (not included)

- [VODKA](https://github.com/skuza-oss/vodka) by skuza, or another runtime that loads ViceHook.
- Microsoft Windows APIs: XAudio2, X3DAudio, WinHTTP, DPAPI (`CryptProtectData`, to keep your API keys encrypted), SAPI / OneCore voices.

## Ideas for the actions tied to a place

These mods showed that the game can do these things, and with which natives. The code of Leonida Voices is its own: none of
theirs was copied, whatever their licence.

| Family | Mods |
|---|---|
| Threats and fights | [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) (MIT), [peva3/enrage-vi](https://github.com/peva3/enrage-vi) (MIT), [viper-mods/mod-fight-club](https://github.com/viper-mods/mod-fight-club) (GPL-3.0), [viper-mods/mod-crime-syndicate](https://github.com/viper-mods/mod-crime-syndicate) (GPL-3.0), [viper-mods/mod-nemesis-system](https://github.com/viper-mods/mod-nemesis-system) (GPL-3.0), [viper-mods/mod-hostage-shield](https://github.com/viper-mods/mod-hostage-shield) (GPL-3.0), [viper-mods/mod-kidnap-ransom](https://github.com/viper-mods/mod-kidnap-ransom) (GPL-3.0), [trevaun23/PandaMart-ViceNet-bridge](https://github.com/trevaun23/PandaMart-ViceNet-bridge) (MIT) |
| Robberies and shady business | [SIEMIPIER/Bank-Heist-Mod](https://github.com/SIEMIPIER/Bank-Heist-Mod) (MIT), [viper-mods/mod-partner-loot](https://github.com/viper-mods/mod-partner-loot) (GPL-3.0), [viper-mods/mod-prison-life](https://github.com/viper-mods/mod-prison-life) (GPL-3.0), [CrumbleCode/vice-wars](https://github.com/CrumbleCode/vice-wars), [YeokiNoewChi/larp-bot](https://github.com/YeokiNoewChi/larp-bot) (MIT), [wqwda44/WorkshopVI-Trainer](https://github.com/wqwda44/WorkshopVI-Trainer) (GPL-3.0), [Sumo1433/vice-harbor-butcher](https://github.com/Sumo1433/vice-harbor-butcher) (all rights reserved) |
| Police and rescue | [viper-mods/mod-leonida-first-response](https://github.com/viper-mods/mod-leonida-first-response) (GPL-3.0), [Fritix8477/leonida-dispatch](https://github.com/Fritix8477/leonida-dispatch) (GPL-3.0), [keiranross/HelpMe](https://github.com/keiranross/HelpMe) (GPL-3.0), [keiranross/SorryOfficer](https://github.com/keiranross/SorryOfficer) (GPL-3.0), [PrometheusOW/FairWitness](https://github.com/PrometheusOW/FairWitness) |
| Vehicles | [ywsav/leonida-air](https://github.com/ywsav/leonida-air) (all rights reserved), [NoseeMods/nosee-flash-to-pass](https://github.com/NoseeMods/nosee-flash-to-pass), [nilszh/make-way](https://github.com/nilszh/make-way) (MIT), [viper-mods/leonida-trucking](https://github.com/viper-mods/leonida-trucking) (GPL-3.0), [keiranross/Ofhorse](https://github.com/keiranross/Ofhorse) (GPL-3.0), [sjackp/leonida-motels](https://github.com/sjackp/leonida-motels), [eeoonf/ViceCarSleep](https://github.com/eeoonf/ViceCarSleep) (MIT) |
| Work, social life, leisure | [trevaun23/ViceNET](https://github.com/trevaun23/ViceNET) (MIT), [benzobak83/Yandaxi](https://github.com/benzobak83/Yandaxi) (MIT), [pictoe/vice-living](https://github.com/pictoe/vice-living) (MIT), [viper-mods/mod-better-snapmatic](https://github.com/viper-mods/mod-better-snapmatic) (GPL-3.0), [Audacity6L/Leonida-News](https://github.com/Audacity6L/Leonida-News) (GPL-3.0), [ItsOutlawzs/That-RV-Life](https://github.com/ItsOutlawzs/That-RV-Life), [HailLucifer666/Vice-Restoration](https://github.com/HailLucifer666/Vice-Restoration) (GPL-3.0) |

The positions in `src/spots.inc` (basketball hoops, card tables, safes, pools...) were read from the game files with SixNG by
`tools/gen_spots.py`: coordinates only, no game file.

## Inspiration

- *Scam With Your Friends* — the idea of doing the voice locally and sending only text to the AI. No code or data
  from it is used.

## Game

Leonida Voices contains no game code, data or assets. GTA VI and its names are trademarks of Rockstar Games /
Take-Two Interactive. This project is not affiliated with, endorsed or sponsored by them.
