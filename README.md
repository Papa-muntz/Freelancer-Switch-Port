<div align="center">

# Freelancer — Nintendo Switch Port

Native C++17 port of **Freelancer** (1.1, 2003) for **Nintendo Switch** (`.nro`), based on [FreelancerDecomp](https://github.com/FreelancerDecomp/Freelancer-Decomp).

![Platform](https://img.shields.io/badge/Platform-Nintendo%20Switch-E60012?style=flat-square&logo=nintendoswitch&logoColor=white)
![Version](https://img.shields.io/badge/Version-v0.5.133-007EC6?style=flat-square)
![Standard](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus&logoColor=white)
[![License](https://img.shields.io/badge/License-Unlicense-555?style=flat-square)](LICENSE)

**English** | [Русский](README.ru.md)

</div>

> [!IMPORTANT]
> **You must supply your own copy of *Freelancer*.** Retail game data (`DATA/`), runtime configuration files (`DACOM.INI`, `freelancer.ini`, `flconfigdatabase.txt`, `NewPlayer.fl`, `MPNewCharacter.fl`), retail binaries/icons, and localized resource DLLs are **not** included in this repository or embedded in the `.nro` (`RomFS`).

## Screenshots

<table>
  <tr>
    <td><img src="docs/screenshots/switch_space_station_tradelane.png" width="100%" alt="Star, station, and Trade Lane rings on Nintendo Switch"></td>
    <td><img src="docs/screenshots/switch_space_planet_nebula.png" width="100%" alt="Planet, star, and nebula on Nintendo Switch"></td>
    <td><img src="docs/screenshots/switch_space_planet_flyby.png" width="100%" alt="Close planet flyby on Nintendo Switch"></td>
  </tr>
</table>

## Status & Features

| Area | Status | Details |
|---|---|---|
| Single-Player Campaign | 🚧 In progress | Intro cutscene, Planet Manhattan & all 5 base rooms, New York space, comm dialogs, space combat, Trade Lanes, and docking |
| Sandbox ("Polygon") | ✅ Working | Dedicated free-flight sandbox in the main menu with combat and Trade Lanes, no cutscenes |
| Graphics & Display | ✅ Working | OpenGL ES 2.0 renderer, 16:9 widescreen, 720p handheld / 1080p docked, lighting, fog, and effects |
| Audio & Voices | ✅ Working | Music, spoken dialogue, voice clips, and 3D positional gunfire/SFX |
| Controls & UI | ✅ Working | Joy-Con, Pro Controller, 1:1 touchscreen in menus, Switch-tailored Options menu with an interactive Joy-Con diagram |
| Saves | ✅ Working | Manual saves, autosaves, and a Continue button in the main menu |
| Multiplayer | ➖ Not planned | Currently focused exclusively on Single-Player |

**Known Limitations**
- In-flight HUD scaling for Switch screens is still being refined.
- Minor visual glitch on the briefing map.
- Ongoing single-player campaign mission testing and polish.

## Installation & Running on Nintendo Switch

1. Copy `freelancer.nro` (or your built `build_switch/freelancer.nro`) to `sdmc:/switch/freelancer/`.
2. Copy the retail `DATA/` folder from your copy of *Freelancer* to `sdmc:/switch/freelancer/DATA/`.
3. Copy the retail runtime config files (`DACOM.INI`, `freelancer.ini`, `flconfigdatabase.txt`, `NewPlayer.fl`, `MPNewCharacter.fl`) to `sdmc:/switch/freelancer/EXE/`.
4. *(Optional)* Copy localized resource DLLs (`resources.dll`, `InfoCards.dll`, `MiscText.dll`, `NameResources.dll`, `EquipResources.dll`, `OfferBribeResources.dll`, `MiscTextInfo2.dll`) to `sdmc:/switch/freelancer/EXE/`.
5. Launch via **Title Override** (hold **R** while starting any installed game, rather than opening the Album applet) for full RAM access.

```text
sdmc:/
└── switch/
    └── freelancer/
        ├── freelancer.nro
        ├── DATA/                     # Retail game data
        ├── EXE/                      # Retail configs & optional localized DLLs
        │   ├── DACOM.INI
        │   ├── freelancer.ini
        │   ├── flconfigdatabase.txt
        │   ├── NewPlayer.fl
        │   ├── MPNewCharacter.fl
        │   └── *.dll                 # Optional localized resource DLLs
        ├── saves/                    # Created automatically
        └── fl_switch.log             # Runtime log
```

## Controls

- **Touchscreen:** 1:1 cursor control in menus (pointer hides automatically).
- **Menus:** Left Stick / D-Pad to navigate, `A` confirm, `B` back (`Esc`), `L` / `R` scroll.
- A full visual Joy-Con diagram is available in-game under **Options → Controls**.

**Flight (Variant A)**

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

## For Developers

Known issues and technical tracking are documented in [docs/BUGS_LOG.md](docs/BUGS_LOG.md).

### Architecture

- `src/compat/` — Win32/POSIX/Switch compatibility layer, case-insensitive VFS (`sdmc:` with `romfs:/` fallback), PE `.rsrc` parser, and `IDirectSound` over SDL2 + `dr_mp3`
- `src/RPSDL/` — OpenGL ES 2.0 + SDL2 render pipeline
- `src/InputSDL/` — Joy-Con, Pro Controller, and touchscreen input wrapper
- `src/freelancer/main_port.cpp` — Switch entry point, static module registration, `RomFS`, and logging setup
- Direct in-process `Server` ↔ `Client` integration for single-player

### Building from Source

**Prerequisites**
- **devkitPro** (`devkitA64`, `libnx`, `switch-sdl2`, `switch-mesa`, `switch-glad` / `libdrm_nouveau` via `dkp-pacman`)
- **CMake** ≥ 3.16
- **Ninja**

```bash
cmake -B build_switch -DCMAKE_TOOLCHAIN_FILE=switch.cmake -G Ninja
cmake --build build_switch -j
```

You can also use the included `Makefile`:

```bash
make build
```

The output binary is written to `build_switch/freelancer.nro`.

## License & Legal

- Based on [FreelancerDecomp/Freelancer-Decomp](https://github.com/FreelancerDecomp/Freelancer-Decomp). [The Unlicense](LICENSE) applies **only** to the original Switch port code and original port assets (`src/RPSDL/`, `src/InputSDL/`, `src/compat/`, `switch.cmake`, `CMakeLists.txt`, `bin/sw_test.ini`, `bin/TestFlight.fl`, `bin/icon.jpg`, `bin/switch_splash.tga`).
- Third-party libraries (such as `Lua 3.2`, `dr_mp3`, `qhull`, and `zlib`) remain under their respective licenses.
- *Freelancer* is a trademark and intellectual property of **Microsoft Corporation**. Original game data and assets belong to Microsoft Corporation and are not distributed with this project.
- *Nintendo Switch* and *Joy-Con* are registered trademarks of **Nintendo Co., Ltd.** This project is an unofficial homebrew port and is not affiliated with or endorsed by Microsoft Corporation or Nintendo Co., Ltd.
