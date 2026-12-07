<h1 align="center">
  <img src="extras/livearea/bg0.png" alt="DESTINIA PS Vita Banner" width="700"><br>
  DESTINIA · PS Vita Port
</h1>

<p align="center">
  <b>Native port of the classic action-RPG DESTINIA (데스티니아) by Gamevil / Morisoft for PlayStation Vita and PlayStation TV.</b>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Platform-PS%20Vita%20%7C%20PS%20TV-003791.svg?style=flat-square&logo=playstation" alt="Platform" />
  <img src="https://img.shields.io/badge/Origin-Android-3DDC84.svg?style=flat-square&logo=android" alt="Origin" />
  <img src="https://img.shields.io/badge/Title%20ID-DESTINIA1-ff69b4.svg?style=flat-square" alt="Title ID" />
  <img src="https://img.shields.io/badge/Engine-Gamevil%20WIPI%20C--Engine-brightgreen.svg?style=flat-square" alt="Engine" />
  <img src="https://img.shields.io/badge/Renderer-vitaGL%20%28RGB565%20Quad%29-orange.svg?style=flat-square" alt="Renderer" />
  <img src="https://img.shields.io/badge/Status-In--game-yellow.svg?style=flat-square" alt="Status: In-game" />
</p>

<p align="center">
  <a href="#-description">Description</a> •
  <a href="#-features">Features</a> •
  <a href="#-controls">Controls</a> •
  <a href="#-installation">Installation</a> •
  <a href="#-known-issues">Known Issues</a> •
  <a href="#-building-from-source">Build</a> •
  <a href="#-credits">Credits</a>
</p>

---

## 📖 Description

**DESTINIA** is an acclaimed 2D action-RPG originally released by Gamevil and Morisoft for mobile devices. This port targets
the Android release `destinia-1-0-6-en-kr-android.apk` (version 1.0.6, package `game.destiniaeng`). It runs the compiled C
shared library (`libdestinia_jni.so`, armeabi) natively on the PlayStation Vita's ARM Cortex-A9 processor, using a dynamic
loader (*soloader*) and Android environment emulation (*FalsoJNI*).

The game engine is Gamevil's classic C engine (WIPI lineage), wrapped for Android through JNI. It draws in software into a
linear **400x240 RGB565** buffer (192,000 bytes) on each tick. The port uploads that buffer as a texture and draws it scaled to
the Vita's 960x544 screen.

### ✨ Port Features

- **Native ARMv7 CPU execution**: the game code runs on the Vita's CPU without heavy emulation layers.
- **vitaGL graphics pipeline**: renders the native 400x240 RGB565 framebuffer through a hardware-accelerated texture scaled to 960x544.
- **Hardware visual enhancements and filters**:
  - **Sharp Pixel-Art 2x (default)**: crisp, pixel-perfect rendering without distortion or shimmering.
  - **Smooth Bilinear 2x**: smooth sub-pixel blending for players who prefer filtered visuals.
  - **Vibrant OLED / LCD mode**: brightness, contrast and saturation boost (+15%) for both the PS Vita 1000 (OLED) and 2000 (LCD) screens.
  - **Aspect ratio selector**: native 5:3 Fit (`906x544`), Integer 2x Center (`800x480`), and Fullscreen 16:9 (`960x544`).
  - **On-the-fly hotkeys**: cycle filters (`L1 + R1 + △`) and aspect ratios (`L1 + R1 + □`) during gameplay, with automatic config saving.
- **Unified extras menu (`START + SELECT`, `menu-extras-vita`)**: 4-tab overlay (Controls, Graphics, Performance, System) with front touch & stick/D-Pad navigation, button remapping, hideable bottom virtual buttons (`L + R` / menu toggle at `0%` opacity via `MMain_drawTouchButton` + `GameUI_drawQuickSlot` hooks), graphics/shader options, FPS limit/counter, audio volume, and `EN / ES / PT` live text translation.
- **High-fidelity audio**: multi-channel Vorbis (`Tremor` / `libvorbisidec`) mixer on a dedicated `SceAudioOut` thread, with looping background music (BGM) and simultaneous sound effects (SFX).
- **Save management on ux0**: I/O calls to the game's save path are redirected to `ux0:data/destinia/saves/`.
- **`ad0` LiveArea & 3-language manual**: updated `ad0` LiveArea (`bg0.png`, `icon0.png`, `startup.png`, `template.xml` — without `pic0.png`) under Title ID `DESTINIA1`, plus a lightweight 3-language PS Vita manual (`en`/`es`/`pt` in `extras/manual/`).
- **Anti-DMCA**: the data extraction scripts build the game files from your own legally acquired APK. No game assets are included.

---

## 🎮 Status & Playability

**Status: In-game (v1.1.0)**

Combat was reached on console, as shown by the crash triage history below. The unified `menu-extras-vita` overlay, `L + R` virtual button toggle, live language switch, and Spanish and Portuguese text pack are implemented and ready for console verification (Phase 8 in `PORTING_PLAN.md`).

- [x] **Loader and symbol map**: `source/dynlib.c` covers the required imports; `libdestinia_jni.so` loads in `source/main.c`.
- [x] **JNI lifecycle**: `initGame`, `jniRun`, `jniTouch` and `destroyGame` are called as in the Android build.
- [x] **Rendering**: 400x240 RGB565 buffer, texture upload and scaled quad with 5:3 / 16:9 aspect, filters, MSAA, and CRT/LCD/Sharpen shaders.
- [x] **Input**: physical buttons and front touchscreen mapped to game actions; `L + R` / menu toggle hides bottom virtual buttons (`0%` opacity).
- [x] **Audio**: native mixer with dedicated thread, BGM loop and SFX channels.
- [x] **`ad0` LiveArea, 3-language manual & VPK**: `ad0` LiveArea (without `pic0.png`), lightweight `en`/`es`/`pt` Vita manual, and automated VPK build.
- [ ] **Unified `menu-extras-vita`, combos and live language switch (`EN / ES / PT`)**: console test pending.
- [ ] **Accented text on screen**: console test pending. Known risk: the engine's line wrap only considers A-Z letters, so an accented word can split at a line edge.

### 📋 Changelog

#### v1.1.0

- **Unified `menu-extras-vita` (`START + SELECT`)**: 4-tab overlay (Controls, Graphics, Performance, System) with front touchscreen and stick/D-Pad navigation, button remapping, stick-to-D-Pad & deadzone, Aspect/Filter/MSAA/Shaders, FPS limit & counter, power profile, audio volume, and crash guard / GitHub update check.
- **Hideable virtual buttons (`L + R` / menu)**: hides all bottom virtual buttons (`0%` opacity via `MMain_drawTouchButton` and `GameUI_drawQuickSlot` hooks).
- **`EN / ES / PT` live text translation**: live language switching between English, Spanish, and Portuguese.
- **`ad0` LiveArea & 3-language Vita manual**: updated to an `ad0` LiveArea layout (without `pic0.png`) and added a lightweight 3-language manual (`en`/`es`/`pt`) in `extras/manual/`.

#### v1.0.0

- **FalsoJNI heap architecture refactoring**: fixed pointer invalidation on internal dynamic array reallocations (`JavaDynArray**`), preventing Data Abort crashes during asset loading and combat events.
- **Memory optimization**: added automatic buffer recycling for resource loaders (`Java_getAssetRes`), eliminating memory leaks during map transitions.
- **Crash-proof hardware pipeline**: switched from unstable runtime shader translation to a dedicated hardware-accelerated rendering pipeline in `vitaGL`.
- **Automatic cache maintenance**: added early purging for corrupted `.gxp` cache files.

### 🛠️ Crash triage history

| ID | Symptom | Root cause | Fix |
| :--- | :--- | :--- | :--- |
| **#01** | `Data Abort (0x30004)` in `jniRun` during combat | `jda_extend()` reallocated `javaDynArrays` with `realloc`, invalidating the `j_buffer` pointer (192 KB). `GetByteArrayElements` returned `NULL`, and the engine wrote pixels to address 0. | `javaDynArrays` became a table of stable pointers, `JavaDynArray**`. Each array keeps a fixed address in memory. |
| **#02** | `Data Abort` in `serialize_shader` (`0xe0003066`) | vitaGL tried to save the GXP cache to `ux0:data/shader_cache/DESTINIA1/`, but the folder did not exist. `sceIoOpen` returned `ENOENT`. | Cache directories are created automatically, and the pipeline moved to a hardware-accelerated path that does not depend on the dynamic GLSL translator. |
| **#03** | `Data Abort` in `unserialize_shader` (`0xe000307a`) | vitaGL tried to read a corrupted 0-byte `.gxp` left by the previous crash. | A cleanup routine in `init.c` deletes corrupted `.gxp` files at startup. |

---

## ✨ Features

| Feature | Status | Notes |
| :--- | :---: | :--- |
| Boots to gameplay | ✅ | Combat was reached on console (crash triage #01 to #03 in `PORTING_PLAN.md`). |
| Graphics / renderer | ✅ | vitaGL textured quad from the 400x240 RGB565 buffer. Filters and aspect ratios implemented. |
| Audio & music | 🧪 | BGM (`bg100`–`bg107`) and SFX via Tremor on `SceAudioOut`. Not separately verified. |
| Video / cutscenes | 🧪 | Not documented in the port notes. <!-- TODO: confirm. --> |
| Physical buttons | 🧪 | Full mapping implemented. Remap menu and combos pending the console test list. |
| Analog sticks / camera | 🧪 | Left stick and D-Pad drive the virtual pad. Not separately verified. |
| Touch screen | 🧪 | Front touch mapped proportionally to 400x240; `L + R` hides bottom virtual buttons (`0%` opacity). Not separately verified. |
| Button remapping / port menu | 🧪 | Unified `menu-extras-vita` (`START + SELECT` 4-tab menu with touch & stick navigation). Console test pending (Phase 8). |
| Save data | 🧪 | Saves redirected to `ux0:data/destinia/saves/`. |
| Native trophies | ❌ | Not implemented. |
| Languages | 🧪 | `EN / ES / PT` live text translation pack. Live switching pending console test. |
| Performance | 🧪 | The release notes state a 60 FPS target. Not measured in the port notes. |
| Online / IAP / ads | ➖ | Stubbed by design: banners (`bannerShow` returns 0), URL opening, analytics logging and the network / comm calls. |
| PS TV | 🧪 | Not tested yet. |

Legend: `✅ Working (verified on console) · 🧪 Implemented, not yet verified on console · 🟡 Partial · ❌ Not working · ➖ Not applicable · ❔ Not documented yet`

---

## 🎯 Controls

| PS Vita Button | Action in Destinia |
| :--- | :--- |
| **D-Pad / Left Analog Stick** | Character movement / menu navigation |
| **Cross (✕) / Circle (○)** | Primary attack / interact / confirm |
| **Square (□)** | Active skill 1 |
| **Triangle (△)** | Active skill 2 |
| **R Trigger (R1)** | Active skill 3 |
| **L Trigger (L1)** | Quick item slot / potion |
| **START** (on release) | In-game pause / main menu |
| **SELECT** (on release) | Minimap / area map |
| **START + SELECT** | Unified `menu-extras-vita` 4-tab menu (game paused; touch & stick navigation) |
| **L + R** | Show / hide bottom virtual buttons (`0%` opacity via `MMain_drawTouchButton` + `GameUI_drawQuickSlot` hooks; also in menu) |
| **SELECT + R** | Frame rate: ORIGINAL / 30 FPS |
| **L + R + Triangle** / **L + R + Square** | Cycle graphics filter / aspect ratio |
| **Front touchscreen** | Direct touch controls (menus, combat, inventory) |

---

## 📋 Prerequisites

To run the game on your PS Vita or PS TV, you will need:

1. A PS Vita / PS TV console running Custom Firmware (**HENkaku** or **Enso**) on firmware 3.60 or 3.65+.
2. [**kubridge.skprx**](https://github.com/TheOfficialFloW/kubridge/releases) installed in `ur0:tai/config.txt`.
   <!-- TODO: confirm the minimum kubridge version. The README says v0.8.1 or higher; RELEASE_NOTES.md says v0.2 or newer. -->
3. [**libshacccg.suprx**](https://samilops2.gitbook.io/vita-troubleshooting-guide/shader-compiler/extract-libshacccg.suprx) installed in `ur0:data/`
   (can be extracted using the *ShaRKBR33D* app, see [ShaRKBR33D](https://github.com/SKGleba/ShaRKBR33D)).
4. A legitimate APK file of **DESTINIA v1.0.6** (Android EN/KR version, package `game.destiniaeng`).
   You provide this file yourself; it is not included in the repository.

---

## 📦 Installation

### Automated Method (Recommended)

1. Install `destinia.vpk` on your console using **VitaShell**. The release notes also mention `destinia_enhanced.vpk`
   <!-- TODO: confirm which VPK to install; the build produces both `build/destinia.vpk` and `build/destinia_enhanced.vpk` -->.
2. On your PC, place the APK file (`destinia-1-0-6-en-kr-android.apk`) in the project root directory or extract it into `destinia_extract/`.
3. Run the asset preparation script. With the APK path as argument:
   ```bash
   ./porting_tools/prepare_data_files.sh /path/to/destinia-1-0-6.apk
   ```
4. Transfer the generated `ux0_data/destinia/` folder to `ux0:data/destinia/` on your PS Vita console via FTP or USB cable using
   VitaShell (or using `python3 porting_tools/manage_vita.py`).

### Manual placement

Place the game files directly into:
- `ux0:data/destinia/libdestinia_jni.so`
- `ux0:data/destinia/assets/`
- `ux0:data/destinia/sound/`

### Final File Structure in `ux0:data/destinia/`

```text
ux0:data/destinia/
├── libdestinia_jni.so      <- Native library extracted from lib/armeabi/
├── assets/                 <- Game data files (.wmb, .agd, .wpn, .tdt, etc.)
│   ├── es/  pt/            <- Optional translation pack (Spanish / Portuguese)
├── sound/                  <- Music and sound effects in OGG format
├── saves/                  <- Saved games (created automatically)
├── controls.txt            <- Button mapping, frame rate, text language
├── graphics_config.ini     <- Filter and aspect ratio (saved automatically)
└── logs/                   <- Debug logs
```

### ⚙️ Options

#### Extras menu (`START + SELECT`, `menu-extras-vita`)

Pressing **START + SELECT** pauses the game and opens the unified 4-tab **`menu-extras-vita`** overlay, navigable with either the **front touchscreen** or **D-Pad / Left Stick**:

- **Controls**: remap Attack, Skill 1–3, and Quick slot 1–2, configure left stick -> D-Pad & deadzone, and toggle bottom virtual buttons (`L + R` shortcut; `0%` opacity via `MMain_drawTouchButton` + `GameUI_drawQuickSlot` hooks).
- **Graphics**: **Aspect Ratio**, **Filter**, **MSAA**, and **CRT / LCD / Sharpen** post-process shaders.
- **Performance**: **FPS limit**, FPS counter, and Vita power profile.
- **System**: **Text language** (`EN / ES / PT`), master audio volume, and GitHub update/issue tools.

#### Text language

Besides English, the text can be shown in **Spanish** or **Portuguese** (`ESPANOL` / `PORTUGUES` in the options menu). Install the
translation pack (`destinia_vita_traduccion_ES_PT.zip`, extract to the root of `ux0:`), which adds `ux0:data/destinia/assets/es/`
and `assets/pt/`. The original English files are never modified, and anything missing falls back to English.

- Translated: menus, system messages and popups, help, items, equipment, skills and attributes, pets, titles, quests,
  monster/character/map names, story dialogue and cutscene text.
- Stays English: text baked into images (menu headers, main menu, game-over screen), and equipment names keep the English word
  order (`Tigre Espada Larga`) because the engine joins prefix and name with one shared format string.
- Accents are shown: the pack ships a copy of the game font (`assets/es|pt/dotum08.fnt`) with accented letters (á é í ó ú ñ ç ã ê,
  ¡ ¿ and the rarer ones) built from the game's own glyphs. The nine most common use the normal letter width; the rest use a wider
  cell. The extra glyphs sit on codes English never displays, so the font is used in every language. Any other accented character
  is shown without its accent.
- Switching is live for dialogue, quests, items and messages. Equipment and skill names and titles change after loading a save
  (or restarting).
- Rebuild the pack from the templates in `destinia_translation/<lang>/` with `python3 scripts/destinia_lang.py build es|pt`
  (`export`, `test` and `zip` are also available).

---

## 🐛 Known Issues

- **Console test pending**: the options menu, Start/Select combos, live language switch and long texts in UI boxes need a console run.
- **Accented words**: the engine's line wrap only considers A-Z letters, so an accented word can split at a line edge.
- **Online features disabled**: banners, URL opening, analytics logging (Flurry) and network calls are stubbed by design.
- **Frame rate**: the release notes state a 60 FPS target. A frame-rate option (ORIGINAL or 30 FPS) is in the options menu (`SELECT + R` as a shortcut). No frame-rate measurement is recorded in the port notes.
- **Logs and crash dumps**: the debug logs are in `ux0:data/destinia/logs/`. Crash dumps (`.psp2dmp`) are written by the system to `ux0:data/`.

---

## 🔨 Building from Source

The project uses the official **VitaSDK** toolchain (`softfp` mode) and CMake.

### Build Prerequisites

- **VitaSDK** configured in your environment (`$VITASDK` in `PATH`).
- VitaSDK libraries: `vitaGL`, `vitashark`, `mathneon`, `vorbisidec`, `pthread`.
- CMake (>= 3.14) and Make / Ninja.

### Build Steps

```bash
# 1. Create and enter the build directory
mkdir -p build && cd build

# 2. Configure the project with the PS Vita toolchain
cmake ..

# 3. Compile the ELF executable and package the VPK
make -j$(nproc)
```

This generates `build/destinia.vpk`, ready to transfer and install on your console. The build also produces `build/destinia.elf`
and `build/destinia_enhanced.vpk`.

## 📁 Project Structure

- `source/`: native C/C++ loader (lifecycle, GL rendering, I/O, audio, input, `menu-extras-vita` integration in `options.c`, JNI bindings).
- `lib/`: auxiliary libraries (`falso_jni`, `so_util`, `libc_bridge`, `fios`, `sha1`, `kubridge`).
- `extras/`: `ad0` LiveArea assets (`icon0.png`, `bg0.png`, `startup.png`, `template.xml` — without `pic0.png`), lightweight 3-language Vita manual (`extras/manual/en|es|pt/`), `cpuinfo`, `meminfo`.
- `scripts/destinia_lang.py` and `destinia_translation/`: Spanish / Portuguese text pack tool and templates.
- `porting_tools/`: automation tools, asset preparation (`prepare_data_files.sh`) and deployment scripts (`manage_vita.py`).
- `PORTING_PLAN.md`: architecture, JNI symbol catalog, phases and crash triage.
- `RELEASE_NOTES.md`: release notes for v1.0.0.

---

## 📜 Disclaimer

**DESTINIA** is a trademark of its owners, Gamevil and Morisoft. The work presented in this repository is unofficial and is not
produced, endorsed, or sanctioned by Gamevil, Morisoft or any affiliated entities.

This repository contains **only** the open-source loader code and adaptation tools. **It does not contain any copyrighted game
assets, data files, music, or proprietary DESTINIA binaries.** A legally acquired copy of the original Android game is required to play.

---

## ☕ Support My Work

This project is **free** and will stay free. If you enjoy it, a tip from **$1** helps me keep porting games to the PS Vita:

<p align="center">
  <a href="https://ko-fi.com/metalsyntax"><img src="https://ko-fi.com/img/githubbutton_sm.svg" alt="Support me on Ko-fi"></a>
</p>

- **Ko-fi:** [ko-fi.com/metalsyntax](https://ko-fi.com/metalsyntax)
- **PayPal:** [paypal.me/MetalSyntax](https://paypal.me/MetalSyntax)
- **Bitcoin (BTC):** `133HdCsaWxdjTfmwpgGVykByhNBV338uRc`

**Ko-fi supporters get:**
- **Early access** to new ports before their public release (test builds of upcoming projects).
- **Data preparation scripts and step-by-step guides** to set up your own game files for each new port.
- A say in which games I port next.

> Game files are never distributed. You always need your own legally obtained copy of the game.

---

## 👥 Credits

- **Gamevil** & **Morisoft**: original developers of DESTINIA.
- **MetalSyntax**: this port.
- **TheFloW**: for `so_util`, `kubridge`, and foundational techniques for loading Android executables on PS Vita.
- **Rinnegatamante**: for [`vitaGL`](https://github.com/Rinnegatamante/vitaGL) and continued support to the PS Vita porting scene.
- **v-atamanenko** and **Andy Nguyen**: for [`FalsoJNI`](https://github.com/v-atamanenko/falsojni) and the `soloader-boilerplate` base template.
- **Vita Community**: to all developers and enthusiasts in the PS Vita homebrew community.

---

## 📄 License

This software is distributed under the terms of the MIT License. See the [LICENSE](LICENSE) file for the full text and copyright notices.
