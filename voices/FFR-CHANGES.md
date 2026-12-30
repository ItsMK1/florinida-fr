# Leonida Voices, Florinida FR edition: what changed

Based on Leonida Voices by ssyst3m (https://github.com/ssyst3mfr/leonida-voices), modified in December 2026 with the author's permission.
Same licence as the original: GPL-3.0-only, see `LICENSE`. Third-party notices are unchanged: `THIRD-PARTY.md`.

**Settings.** Talk stays on B. The menu is on F1 (was F3). Typing, phone and gamepad shortcuts have no key until the player sets one.
Contacts writing first and spontaneous remarks are off. NPC compliance is Normal. The defaults in the code and the shipped `LeonidaVoices.ini` match.
The language comes from `[General] Language` in `Florinida FR.ini` until the player picks one in the menu.

**Claim guard** (`src/ffr_guard.inc`, called from `third_party/vicehook/sdk/inc/nativecaller.h`). Florinida FR says who it is holding, through
`FfrPersonClaimedV1`. Those people can talk and move their lips; every other order to them is dropped. While the player is on duty, the mod cannot
change the wanted level or police relationships, send police, arrest, cuff or uncuff. Without Florinida FR it behaves as the original.

**Names and cases** (`FfrPersonFactsV1`, FFR 1.1.0 test 7 and later). People have the name, age and address on their FFR ID. While the player is on duty, the AI
also gets the call or traffic stop from that person's side, what they did, what they hide and whether they are under arrest. Story characters and contacts keep their names.

**Voices.** No reminder to keep Leonida Voices Setup open. If Windows has no voice for the chosen language, subtitles only, never another language's voice.

**Languages.** Spanish, German and Arabic added (`src/es.inc`, `de.inc`, `ar.inc`), with Gemini voices. Arabic uses Segoe UI and reading-direction marks (`src/rtl.h`).

**Tests.** `tools\build-ffrtests.bat` (claim guard, Arabic layout, menu and settings, pad names) and `py tools\test_texts.py` (all language tables).

**Build and install.** Run `build.bat`. Copy to the `mods` folder:
`build\LeonidaVoices.asi`, `LeonidaVoices.ini` (never over an existing one: it holds the player's encrypted key), and `data\anims.tsv`,
`scenarios.tsv`, `districts.tsv`, `SOURCE.txt` into `mods\LeonidaVoices\`. `README.md` still describes the original keys.
