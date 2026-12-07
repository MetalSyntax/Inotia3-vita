<h1 align="center">
  <img src="extras/livearea/pic0.png" alt="Inotia 3 PS Vita Banner" width="700"><br>
  Inotia 3: Children of Carnia · PS Vita Port
</h1>

<p align="center">
  <b>Native port of Inotia 3: Children of Carnia (Com2uS) for PlayStation Vita and PlayStation TV.</b>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Platform-PS%20Vita%20%7C%20PS%20TV-003791.svg?style=flat-square&logo=playstation" alt="Platform" />
  <img src="https://img.shields.io/badge/Origin-Android-3DDC84.svg?style=flat-square&logo=android" alt="Origin" />
  <img src="https://img.shields.io/badge/Title%20ID-INOTIA3PV-ff69b4.svg?style=flat-square" alt="Title ID" />
  <img src="https://img.shields.io/badge/Engine-Com2uS%20%28so--loader%20%2B%20FalsoJNI%29-brightgreen.svg?style=flat-square" alt="Engine" />
  <img src="https://img.shields.io/badge/Renderer-vitaGL%20%28GLES%201.1%29-orange.svg?style=flat-square" alt="Renderer" />
  <img src="https://img.shields.io/badge/Status-Playable-success.svg?style=flat-square" alt="Status" />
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

An unofficial, native **Android-to-PS Vita wrapper port** of *Inotia 3: Children of Carnia* (originally developed by **Com2uS**). This port utilizes **so-loader** technology, **FalsoJNI**, and **vitaGL** to load the official ARMv6 shared library (`libgame.so`) directly in native PS Vita RAM.

The game has been reverse-engineered and debugged across 77+ porting iterations on physical PS Vita hardware. The original Android version tested is `inotia3-1-3-2.apk`; the repository also contains `inotia3-1-4-5.apk`.

---

## 🎮 Status & Playability

**Status: Playable** (v1.0.3, offline campaign)

The offline campaign is playable on physical PS Vita hardware: story progression, party management, skills, combat and map transitions. Online hub, store and ad features are disabled by design.

- [x] **Full Campaign Playable**: Story progression, party management, skills, combat, and map transitions are 100% functional.
- [x] **Native 960x544 Visuals**: Fullscreen rendering via `vitaGL` (GLES 1.1 fixed-function pipeline with `GL_FIXED` to `GL_FLOAT` conversion and `GL_LINEAR` texture filtering).
- [x] **Touch & Physical Controls**: Complete dual-input support (D-Pad, Analog Stick, and Action Buttons mapped to on-screen controls, alongside full front touchscreen multi-touch support).
- [x] **Native Audio**: BGM and sound effects decoded via `Tremor` / `libogg` portlibs.
- [x] **Save System**: Saved games persist directly as loose `.dat` files (`ux0:data/inotia3/save<N>.dat`). Every save keeps the previous file as `save<N>.dat.bak`, and starting a New Game over an occupied slot moves the old save to `save<N>.dat.del` instead of deleting it.
- [x] **Offline Bypasses**: Anti-tamper/protection routines (`excuteDirectly`, `jIsCracked`) and online ad/hub loops (`Extend_CheckAdvDisplay`, `HubInitialize`) are safely bypassed.

### 📋 Changelog

#### Fixed in v1.0.3

This release builds on **v1.0.2**. It fixes input issues reported while playing on physical PS Vita hardware and adds a game speed option.

1. **Dialogues advance again**: Cutscene dialogues could stop responding to both touch and buttons, forcing a restart. A button press could leave a virtual finger "stuck" on the screen; every press is now always released.
2. **Dragging works again**: Quest descriptions scroll again, and items can be moved in the bag again, so equipping weapons and armour works.
3. **Buttons no longer press hidden menu items**: While a pop-up, NPC window or dialogue choice is open, the D-pad and Cross no longer trigger the menu behind it.
4. **Left stick works as a D-pad** everywhere, including in menus.
5. **Game speed option (Start + Select)**: Cycles between 15 FPS (original), 23, 25 and 30 FPS. A short notice at the top of the screen shows the new value without pausing the game. The game's logic runs per frame, so a higher FPS also makes the game run faster. The choice is saved.
6. **Skill quick-slots stay visible**: With the touch controls hidden, quick-slots that have a skill assigned (including its cooldown) are now shown, not only item slots.
7. **L + R shows or hides the touch controls**, with an on-screen notice. Start + Select no longer does this; it now changes the game speed.

---

## ✨ Features

| Feature | Status | Notes |
| :--- | :---: | :--- |
| Boots to gameplay | ✅ | Campaign plays on physical hardware |
| Graphics / renderer | ✅ | Native 960x544 fullscreen via vitaGL (GLES 1.1) |
| Audio & music | 🧪 | BGM and SFX decoded with Tremor / libogg; console confirmation not recorded in the plan |
| Video / cutscenes | 🧪 | Not documented |
| Physical buttons | ✅ | Button input fixes (v1.0.3) were reported from physical hardware |
| Analog sticks / camera | ✅ | Left stick works as a D-pad (v1.0.3) |
| Touch screen | ✅ | Dialogues and bag/quest dragging fixed on hardware (v1.0.3) |
| Button remapping / port menu | 🧪 | L + R + Select remap menu; a visibility bug on console was fixed, re-check pending |
| Save data | 🧪 | Loose `save<N>.dat` files with `.bak` and `.del` backups; persistence across sessions to be confirmed on the next console test |
| Native trophies | ➖ | No trophies in this port |
| Languages | 🧪 | Not documented |
| Performance | 🟡 | Game speed option 15 / 23 / 25 / 30 FPS (Start + Select). Higher FPS also speeds up game logic |
| Online / IAP / ads | ➖ | Com2uS Hub, in-app purchases, Tapjoy and news banners disabled by design |
| PS TV | 🧪 | Not tested on PS TV |

Legend: `✅ Working (verified on console) · 🧪 Implemented, not yet verified on console · 🟡 Partial · ❌ Not working · ➖ Not applicable · ❔ Not documented yet`

---

## 🎯 Controls

The port supports both hardware buttons (mapped directly to on-screen UI positions) and direct touchscreen interaction:

| Button | Action |
| :---: | :--- |
| **D-Pad / Left Analog** | Character Movement (Up / Down / Left / Right) and menu navigation |
| **Cross (`✕`)** | Attack / Confirm / Action |
| **Circle (`◯`)** | Back / Close menu / Cancel pop-up |
| **Square (`▢`)** | Skill / Quick Slot |
| **Triangle (`Δ`)** | Special Skill / Quick Slot |
| **L / R Triggers** | Quick Slots / Target Toggle |
| **Start** | Pause Menu / System |
| **Select** | Map / Character Info |
| **L + R** | Show / hide the on-screen touch controls (hidden by default) |
| **Start + Select** | Cycle game speed: 15 (original) / 23 / 25 / 30 FPS |
| **L + R + Select** | Button remap menu |
| **Front Touchscreen** | Full Touch UI Navigation & Direct Movement |

### ⚙️ Options

Game speed is changed with **Start + Select** (15 / 23 / 25 / 30 FPS) and the choice is saved in `ux0:data/inotia3/config.txt`. The on-screen touch controls are hidden by default and toggled with **L + R**.

---

## 📋 Prerequisites

Before installing, ensure your PS Vita has:

- Custom Firmware (**Enso 3.60 / 3.65** recommended).
- Plugins installed in `ur0:tai/config.txt` under `*KERNEL`:
  - `kubridge.skprx` (v0.3 or newer)
  - `fd_fix.skprx` (or rePatch)
- `libshacccg.suprx` installed in `ur0:data/` (can be extracted using [ShaRKBR33D](https://github.com/OsirizX/ShaRKBR33D)).
- A legally obtained copy of the **Inotia 3: Children of Carnia** Android APK (tested version: `inotia3-1-3-2.apk`).

```ini
*KERNEL
ur0:tai/kubridge.skprx
ur0:tai/fd_fix.skprx
```

---

## 📦 Installation

**Updating from v1.0.0 / v1.0.1 / v1.0.2:** just install the new `inotia3.vpk`. Your game files and saves in `ux0:data/inotia3/` are kept.

### Fresh install

1. Install `inotia3.vpk` on your PS Vita using VitaShell.
2. Open the `.apk` using any ZIP archive tool (e.g., 7-Zip).
3. Copy `lib/armeabi/libgame.so` to `ux0:data/inotia3/libgame.so`.
4. Copy the extracted `assets/` folder contents to `ux0:data/inotia3/assets/`.
   *(Alternatively, place extracted game resources under `ux0:data/inotia3/assets/common/game_res/`.)*
5. Launch the game from the LiveArea.

### Final File Structure in `ux0:data/inotia3/`

```text
ux0:data/inotia3/
├── libgame.so        <- lib/armeabi/libgame.so from the APK
├── assets/           <- assets/ from the APK (or assets/common/game_res/)
├── config.txt        <- settings (game speed, created by the port)
├── save<N>.dat       <- save slots (loose files)
├── save<N>.dat.bak   <- previous version of each save
├── save<N>.dat.del   <- old save moved here when a New Game overwrites a slot
└── logs/             <- runtime logs (log_NNN.txt)
```

---

## 🐛 Known Issues

- **Online Hub / Store Disabled**: Online networking functions (Com2uS Hub, In-App Purchases, and News Banners) are disabled by design for offline stability.
- **Touch HUD hidden by default**: The on-screen D-pad and action circles are drawn at 1% opacity (still touchable). Press **L + R** to show them.
- **Main menu online buttons removed**: Tapjoy, Hub Gem and the Terms of Use scroll no longer appear on the title menu.
- **Higher FPS also speeds the game up**: Game logic advances per frame, so 23/25/30 FPS (Start + Select) makes everything run faster than the original 15 FPS. The choice is saved in `ux0:data/inotia3/config.txt`.
- **Save File Placement**: Save files are written directly to `ux0:data/inotia3/save<N>.dat` rather than subdirectories to ensure reliable persistence across sessions.
- **Frameskip removed**: an experimental frameskip option was tried and removed on request; it is not part of v1.0.3.
- **Logs and crash dumps**: runtime logs are written to `ux0:data/inotia3/logs/`. Crash dumps (`.psp2dmp`) are written by the system to `ux0:data/`.

---

## 🔨 Building from Source

### Prerequisites

- [VitaSDK](https://vitasdk.org/) with `softfp` support configured in your system environment (`$VITASDK`).
- CMake 3.10+ and GCC 15 toolchain (or `vdpm` softfp environment).

### Compilation Commands

```bash
# Clone the repository
git clone https://github.com/MetalSyntax/Inotia3-vita.git
cd Inotia3-vita

# Create build directory
mkdir build && cd build

# Configure and compile
cmake .. -DCMAKE_BUILD_TYPE=Release
make
```

This produces `build/inotia3.vpk`.

> **vitaGL**: The build compiles the vendored copy in `vendor/vitaGL` (see `vendor/vitaGL/VENDORED.md`) instead of the SDK's global `libvitaGL.a`.
>
> **Path with spaces / CMake 4**: VitaSDK tools fail when the source path contains spaces, so build from a space-free copy (e.g. `rsync` to `/tmp/inotia3-src`). With CMake 4.x, add `-DCMAKE_POLICY_VERSION_MINIMUM=3.5`.

> **GCC 15 / VitaSDK Note**: `CMakeLists.txt` automatically includes flags (`-fpermissive`, `-Wl,--no-warn-mismatch`, `-Wl,--allow-multiple-definition`) required for ABI compatibility and softfp interop.

---

## 📁 Project Structure

- `source/`: loader, touch and button input (`wr_touch.c`), on-screen overlay and toast (`overlay.c`), remap menu (`remap_menu.c`), patches (`patch.c`) and settings (`utils/settings.c`).
- `vendor/vitaGL/`: vendored vitaGL built from source (see `VENDORED.md`).
- `extras/livearea/`: LiveArea assets (`icon0.png`, `pic0.png`, `bg0.png`, `startup.png`, `template.xml`).
- `PORTING_PLAN.md`: Living plan with the console-run log (each run and its fix).
- `RELEASE.md`: Release notes for v1.0.3.

---

## 📜 Disclaimer

**Inotia 3: Children of Carnia** is a registered trademark of **Com2uS**. The work presented in this repository is unofficial and is not produced, endorsed, or sanctioned by Com2uS or any affiliated entities.

This software does NOT contain original game source code, compiled binaries (`libgame.so`), copyrighted graphics, or game assets. The authors do not promote or condone piracy in any way. To launch and play the game on your PS Vita, you must provide your own legally obtained copy of the Android `.apk`.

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

- **Inotia 3: Children of Carnia** is intellectual property of **Com2uS**.
- **[MetalSyntax](https://github.com/MetalSyntax)**: This port.
- **Android SO Loader** framework by [TheOfficialFloW](https://github.com/TheOfficialFloW/so_loader).
- **vitaGL** graphics library by [Rinnegatamante](https://github.com/Rinnegatamante/vitaGL).
- **FalsoJNI** library by [Rinnegatamante](https://github.com/Rinnegatamante/FalsoJNI).
- **kubridge** plugin by [Bythos](https://github.com/bythos14/kubridge).
- **ShaRKBR33D** by [OsirizX](https://github.com/OsirizX/ShaRKBR33D).
- Special thanks to the PS Vita homebrew and porting community.

---

## 📄 License

The repository is licensed under the **MIT License**, Copyright (C) 2021 Andy Nguyen. See the [LICENSE](LICENSE) file for the full text.

The vendored vitaGL in `vendor/vitaGL` keeps its own license terms; see `vendor/vitaGL/VENDORED.md`. The game, its `libgame.so` and its assets are not part of this project and remain the property of their owners.
