# Freelancer — Nintendo Switch Port

Русская версия: [README.ru.md](README.ru.md)

Native C++17 port of [FreelancerDecomp](https://github.com/FreelancerDecomp/Freelancer-Decomp) (**Freelancer** 1.1, 2003) for **Nintendo Switch** (`.nro`, AArch64 LP64, `devkitA64` / `libnx`).

> **Note:** You must supply your own copy of *Freelancer*. Retail game data (`DATA/`), runtime configuration files (`DACOM.INI`, `freelancer.ini`, `flconfigdatabase.txt`, `NewPlayer.fl`, `MPNewCharacter.fl`), retail binaries/icons, and localized resource DLLs are **not** included in this repository or embedded in the `.nro` `RomFS`.

## Screenshots (Nintendo Switch, `v0.5.83`)

![Freelancer on Nintendo Switch — Star, station, and Trade Lane rings](docs/screenshots/switch_space_station_tradelane.png)
![Freelancer on Nintendo Switch — Planet, star, and nebula](docs/screenshots/switch_space_planet_nebula.png)
![Freelancer on Nintendo Switch — Close planet flyby](docs/screenshots/switch_space_planet_flyby.png)

## Current Status (`v0.5.133` — Single-Player Campaign, Space Combat, Trade Lanes & Docking)

- **Working:**
  - Full single-player campaign start & Mission 1 (`M01A`) progression: `FP7` intro cutscene (camera motion, letterbox, input lock), landing on **Planet Manhattan** with all 5 base rooms, skeletal NPC characters & animations (`Deformable2`), launch into New York (`Li01`) space with asteroids, nebulae, Trade Lane transit, comm dialogs, space combat (aiming, projectile FX, 3D gunfire sound), and docking with planetary docking rings & stations (12m+ stability verified on Switch)
  - Dedicated **«Полигон»** (`SW_TEST`) free-flight sandbox and **Continue** button in the main menu
  - Original generated NRO icon (`bin/icon.jpg`), original generated loading splash screen (`bin/switch_splash.tga` in `RomFS`), and Russian loading screen statuses
  - Streamlined **Options** screen (`NN_Preferences`) tailored for Switch:
    - **General:** wired stick/flight Sensitivity (`SwitchInput::SetSensitivity`), exposed **Difficulty** (`0..3`), Tooltips, Rollover, Skip Transition Scripts, Cockpit
    - **Controls:** Freelancer NeuroNet-style holographic Nintendo Switch Joy-Con diagram (`Win3DBegin`) with numbered callouts `1..15` and a two-column Russian legend
    - **Audio:** Dialogue, SFX, and Music volume sliders
  - 3D rendering via OpenGL ES 2.0 (`RPSDL`): fixed-function vertex lighting, stage-0 texture ops (`COLOROP`/`ALPHAOP`/`TEXTUREFACTOR`), full `D3DRS_ALPHAFUNC`, `D3DRS_BLENDOP`, `glScissor` in `ClearBuffers`, fog, `GL_EXT_texture_compression_s3tc` DXT support, CPU indexed vertex blending, 16:9 Hor+ widescreen, and 720p/1080p docking handling
  - 64-bit AArch64 LP64 hardening: all 36 audit findings from `docs/LP64_AUDIT.md` resolved, AArch64 `signed char` fixes (Trade Lane docking), `Watchable`/`BaseWatcher` ASLR heap safety, and `IVP` tree bounds
  - Audio playback, 48 kHz mixer, streaming MP3 music/dialogue, `.utf` voices (`FP7_setscene.utf`, `NNVoice.utf`), and 3D panning via `dsound_sdl` + `dr_mp3`
  - Input (`SwitchInput`): Joy-Con / Pro Controller / 1:1 Touchscreen with auto-hiding cursor, Variant A flight controls, and cutscene input lock
  - Physics (`IVP`), saves/autosaves, and direct in-process `Server` ↔ `Client` single-player integration (`Server`, `Content`, `flmaterials`, `alchemy`, `Deformable2`)
- **Known issues / Planned:**
  - In-flight HUD scaling and controller-friendly redesign (`T-021`)
  - Briefing map visual artifact (`BUG-OPEN-002`)
  - Further single-player campaign mission testing and polish (including docking ring/station gate animations)
  - Currently focused on Single-Player (multiplayer modules are excluded)

See [docs/ROADMAP.md](docs/ROADMAP.md), [docs/BUGS_LOG.md](docs/BUGS_LOG.md), and [docs/DECISIONS.md](docs/DECISIONS.md) for the full task list, bug catalog, and architectural notes.

## Architecture

- `src/compat/` — Win32/POSIX/Switch compatibility layer, case-insensitive VFS (`sdmc:` with `romfs:/` fallback), PE `.rsrc` parser, `IDirectSound` over SDL2 (`dsound_sdl.cpp` + `dr_mp3`)
- `src/RPSDL/` — `IRenderPipeline` implementation over `SDL2` + `OpenGL ES 2.0` (`RPSDL.cpp`, `TexDecode.cpp`)
- `src/InputSDL/` — Joy-Con / Pro Controller / Touchscreen input (`SwitchInput`) and `IDirectInput8A` wrapper
- `src/freelancer/main_port.cpp` — Switch entry point, static DACOM module registration (`Init_*()`), and `RomFS` / logging setup
- Direct in-process `Server` ↔ `Client` single-player integration (bypassing `rpclocal.dll`)

## Controls

- **Touchscreen:** 1:1 cursor control in menus (auto-hides pointer)
- **Menu:** Left Stick / D-Pad to navigate, `A` confirm, `B` back (`Esc`), `L` / `R` scroll
- **Flight (Variant A):**
  | Control | Action |
  |---|---|
  | Left Stick | Pitch / Yaw (or cursor when Free Cursor is active) |
  | Right Stick | Throttle (`W`/`S`) / Strafe (`A`/`D`) |
  | `ZR` | Primary fire (`RMB`) |
  | `ZL` | Secondary fire / missiles (`Q`) |
  | `A` | Afterburner (`Tab`) |
  | `B` | Brake / Reverse (`X`) |
  | `X` | Cruise (`Shift+W`) |
  | `Y` | Tap: Tractor (`Shift+B`) / Hold: Dock (`F3`) |
  | `L` / `R` | Shield Battery (`F`) / Nanobots (`G`) |
  | `L3` | Free cursor toggle (`Space`) |
  | `R3` | Target nearest enemy (`R`) |
  | `D-Pad` | Throttle (`↑`/`↓`) / Target cycle (`←`/`→`) |
  | `-` | NavMap (`F6`) |
  | `+` | Pause menu (`F1`) |

## Building for Nintendo Switch

### Prerequisites

- **devkitPro** (`devkitA64`, `libnx`, `switch-sdl2`, `switch-mesa`, `switch-glad` / `libdrm_nouveau` via `dkp-pacman`)
- **CMake** ≥ 3.16
- **Ninja**

### Build Commands

```bash
cmake -B build_switch -DCMAKE_TOOLCHAIN_FILE=switch.cmake -G Ninja
cmake --build build_switch -j
```

You can also use the included `Makefile`:

```bash
make build
```

The resulting homebrew binary is written to `build_switch/freelancer.nro`.

## Running on Nintendo Switch

1. Copy `build_switch/freelancer.nro` to `sdmc:/switch/freelancer/freelancer.nro`.
2. Copy the retail `DATA/` folder to `sdmc:/switch/freelancer/DATA/`.
3. Copy the retail runtime config files (`DACOM.INI`, `freelancer.ini`, `flconfigdatabase.txt`, `NewPlayer.fl`, `MPNewCharacter.fl`) from your copy of *Freelancer* to `sdmc:/switch/freelancer/EXE/`.
4. *(Optional)* Copy localized resource DLLs (`resources.dll`, `InfoCards.dll`, `MiscText.dll`, `NameResources.dll`, `EquipResources.dll`, `OfferBribeResources.dll`, `MiscTextInfo2.dll`) to `sdmc:/switch/freelancer/EXE/`.
5. Launch via **Title Override** (recommended for full RAM access).

- **Saves:** `sdmc:/switch/freelancer/saves/`
- **Logs:** `sdmc:/switch/freelancer/fl_switch.log`

## License & Credits

- Based on [FreelancerDecomp/Freelancer-Decomp](https://github.com/FreelancerDecomp/Freelancer-Decomp). [The Unlicense](LICENSE) applies **only** to the original Switch port code and original port assets (`src/RPSDL/`, `src/InputSDL/`, `src/compat/`, `switch.cmake`, `CMakeLists.txt`, `bin/sw_test.ini`, `bin/TestFlight.fl`, `bin/icon.jpg`, `bin/switch_splash.tga`).
- Third-party libraries (such as `Lua 3.2`, `dr_mp3`, `qhull`, and `zlib`) remain under their respective licenses.
- *Freelancer* is a trademark and intellectual property of **Microsoft Corporation**. Original game data and assets belong to Microsoft Corporation and are not distributed with this project.
- *Nintendo Switch* and *Joy-Con* are registered trademarks of **Nintendo Co., Ltd.** This project is an unofficial homebrew port and is not affiliated with or endorsed by Microsoft Corporation or Nintendo Co., Ltd.
