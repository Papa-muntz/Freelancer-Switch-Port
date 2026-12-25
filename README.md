# Freelancer — Nintendo Switch Port

Русская версия: [README.ru.md](README.ru.md)

Native C++17 port of [FreelancerDecomp](https://github.com/FreelancerDecomp/Freelancer-Decomp) (**Freelancer** 1.1, 2003) for **Nintendo Switch** (`.nro`, AArch64 LP64, `devkitA64` / `libnx`).

> **Note:** You must supply your own copy of *Freelancer*. Retail game data (`DATA/`) and localized resource DLLs are **not** included in this repository.

## Current Status (WIP — Single-Player)

- **Working:**
  - Boots natively on Nintendo Switch (`freelancer.nro`)
  - 3D main menu rendered via OpenGL ES 2.0 (`RPSDL`)
  - Localized UI text via the built-in PE `.rsrc` reader
  - Joy-Con / Pro Controller / 1:1 touchscreen input (`SwitchInput` + Win32 message queue)
  - Audio playback and MP3 streaming (`dsound_sdl` + `dr_mp3`)
  - Static integration of `Server`, `Content`, `flmaterials`, `alchemy`, and `Deformable2`
- **In progress:**
  - New Game server handshake
  - Load Game menu labels
  - OpenGL ES 2.0 fixed-function features, DXT texture compression, and performance optimizations
  - VFS and threading hardening

See [docs/ROADMAP.md](docs/ROADMAP.md) and [docs/DECISIONS.md](docs/DECISIONS.md) for the full task list and architectural notes.

## Architecture

- `src/compat/` — Win32/POSIX/Switch compatibility layer, case-insensitive VFS (`sdmc:` with `romfs:/` fallback), PE `.rsrc` parser, `IDirectSound` over SDL2 (`dsound_sdl.cpp` + `dr_mp3`)
- `src/RPSDL/` — `IRenderPipeline` implementation over `SDL2` + `OpenGL ES 2.0` (`RPSDL.cpp`, `TexDecode.cpp`)
- `src/InputSDL/` — Joy-Con / Pro Controller / Touchscreen input (`SwitchInput`) and `IDirectInput8A` wrapper
- `src/freelancer/main_port.cpp` — Switch entry point, static DACOM module registration (`Init_*()`), and `RomFS` / logging setup
- Direct in-process `Server` ↔ `Client` single-player integration (bypassing `rpclocal.dll`)

## Controls

- **Touchscreen:** 1:1 cursor control in menus
- **Menu:** Left Stick / D-Pad to navigate, `B` / `+` for `Esc`, `L` / `R` to scroll
- **Flight:**
  | Control | Action |
  |---|---|
  | Left Stick | Pitch / Yaw |
  | Right Stick | Throttle (`W`/`S`) / Strafe (`A`/`D`) |
  | `ZR` | Fire (`RMB`) |
  | `ZL` | `Q` |
  | `A` | `Tab` |
  | `B` | `X` |
  | `X` | Cruise (`Shift+W`) |
  | `Y` | Tractor / Dock |
  | `L` / `R` | `F` / `G` |
  | `L3` | Free cursor toggle |
  | `R3` | `R` |
  | `D-Pad` | Target selection / throttle |
  | `-` | `F6` |
  | `+` | `Esc` |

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
3. *(Optional)* Copy localized resource DLLs (`resources.dll`, `InfoCards.dll`, `MiscText.dll`, `NameResources.dll`, `EquipResources.dll`, `OfferBribeResources.dll`, `MiscTextInfo2.dll`) to `sdmc:/switch/freelancer/EXE/`.
4. Launch via **Title Override** (recommended for full RAM access).

- **Saves:** `sdmc:/switch/freelancer/saves/`
- **Logs:** `sdmc:/switch/freelancer/fl_switch.log`

## License & Credits

- Based on [FreelancerDecomp/Freelancer-Decomp](https://github.com/FreelancerDecomp/Freelancer-Decomp), released under [The Unlicense](LICENSE).
- Third-party libraries (such as `dr_mp3` and `qhull`) remain under their respective licenses.
- Original *Freelancer* game data and assets belong to their copyright holders.
