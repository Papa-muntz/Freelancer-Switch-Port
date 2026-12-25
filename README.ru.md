# Freelancer — порт на Nintendo Switch

English version: [README.md](README.md)

Нативный C++17 порт [FreelancerDecomp](https://github.com/FreelancerDecomp/Freelancer-Decomp) (**Freelancer** 1.1, 2003) для **Nintendo Switch** (`.nro`, AArch64 LP64, `devkitA64` / `libnx`).

> **Важно:** для запуска нужна собственная копия *Freelancer*. Оригинальные игровые данные (`DATA/`) и локализованные ресурсные DLL в репозиторий **не** входят.

## Текущий статус (WIP — Single-Player)

- **Работает:**
  - Нативный запуск на Nintendo Switch (`freelancer.nro`)
  - 3D главное меню через OpenGL ES 2.0 (`RPSDL`)
  - Локализованный текст интерфейса через встроенный парсер PE `.rsrc`
  - Управление с Joy-Con / Pro Controller и тачскрина 1:1 (`SwitchInput` + очередь Win32-сообщений)
  - Звук и потоковое декодирование MP3 (`dsound_sdl` + `dr_mp3`)
  - Статическая интеграция `Server`, `Content`, `flmaterials`, `alchemy` и `Deformable2`
- **В работе:**
  - Рукопожатие клиента и сервера при запуске «Новой игры»
  - Отображение надписей в меню «Загрузить игру»
  - Доработка fixed-function эффектов GLES2, сжатия текстур DXT и производительности
  - Оптимизация VFS и потокобезопасности

Подробный список задач и архитектурные решения описаны в [docs/ROADMAP.md](docs/ROADMAP.md) и [docs/DECISIONS.md](docs/DECISIONS.md).

## Архитектура

- `src/compat/` — слой совместимости Win32/POSIX/Switch, регистронезависимая VFS (`sdmc:` с fallback на `romfs:/`), парсер PE `.rsrc`, `IDirectSound` поверх SDL2 (`dsound_sdl.cpp` + `dr_mp3`)
- `src/RPSDL/` — реализация `IRenderPipeline` поверх `SDL2` + `OpenGL ES 2.0` (`RPSDL.cpp`, `TexDecode.cpp`)
- `src/InputSDL/` — поддержка Joy-Con / Pro Controller / тачскрина (`SwitchInput`) и обёртка `IDirectInput8A`
- `src/freelancer/main_port.cpp` — точка входа Switch, статическая регистрация модулей DACOM (`Init_*()`), инициализация `RomFS` и логирования
- Прямая внутрипроцессная интеграция `Server` ↔ `Client` для одиночной игры (в обход `rpclocal.dll`)

## Управление

- **Тачскрин:** курсор 1:1 в меню
- **Меню:** левый стик / крестовина для навигации, `B` / `+` — `Esc`, `L` / `R` — прокрутка
- **В полёте:**
  | Кнопка / стик | Действие |
  |---|---|
  | Левый стик | Курс (Pitch / Yaw) |
  | Правый стик | Газ (`W`/`S`) / стрейф (`A`/`D`) |
  | `ZR` | Огонь (`RMB`) |
  | `ZL` | `Q` |
  | `A` | `Tab` |
  | `B` | `X` |
  | `X` | Круиз (`Shift+W`) |
  | `Y` | Захват / стыковка (Tractor / Dock) |
  | `L` / `R` | `F` / `G` |
  | `L3` | Переключение свободного курсора |
  | `R3` | `R` |
  | `D-Pad` | Выбор цели / тяга |
  | `-` | `F6` |
  | `+` | `Esc` |

## Сборка для Nintendo Switch

### Зависимости

- **devkitPro** (`devkitA64`, `libnx`, `switch-sdl2`, `switch-mesa`, `switch-glad` / `libdrm_nouveau` через `dkp-pacman`)
- **CMake** ≥ 3.16
- **Ninja**

### Команды сборки

```bash
cmake -B build_switch -DCMAKE_TOOLCHAIN_FILE=switch.cmake -G Ninja
cmake --build build_switch -j
```

Либо через `Makefile`:

```bash
make build
```

Готовый файл создаётся по пути `build_switch/freelancer.nro`.

## Запуск на Nintendo Switch

1. Скопируйте `build_switch/freelancer.nro` в `sdmc:/switch/freelancer/freelancer.nro`.
2. Скопируйте папку `DATA/` из вашей копии игры в `sdmc:/switch/freelancer/DATA/`.
3. *(Опционально)* Скопируйте локализованные ресурсные DLL (`resources.dll`, `InfoCards.dll`, `MiscText.dll`, `NameResources.dll`, `EquipResources.dll`, `OfferBribeResources.dll`, `MiscTextInfo2.dll`) в `sdmc:/switch/freelancer/EXE/`.
4. Запускайте через **Title Override** (рекомендуется для полного доступа к RAM).

- **Сохранения:** `sdmc:/switch/freelancer/saves/`
- **Логи:** `sdmc:/switch/freelancer/fl_switch.log`

## Лицензия и благодарности

- Основано на [FreelancerDecomp/Freelancer-Decomp](https://github.com/FreelancerDecomp/Freelancer-Decomp) (лицензия [The Unlicense](LICENSE)).
- Сторонние библиотеки (`dr_mp3`, `qhull` и др.) остаются под своими лицензиями.
- Оригинальные игровые ресурсы *Freelancer* принадлежат их правообладателям.
