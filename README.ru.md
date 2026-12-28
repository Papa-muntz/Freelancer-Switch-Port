# Freelancer — порт на Nintendo Switch

English version: [README.md](README.md)

Нативный C++17 порт [FreelancerDecomp](https://github.com/FreelancerDecomp/Freelancer-Decomp) (**Freelancer** 1.1, 2003) для **Nintendo Switch** (`.nro`, AArch64 LP64, `devkitA64` / `libnx`).

> **Важно:** для запуска нужна собственная копия *Freelancer*. Оригинальные игровые данные (`DATA/`) и локализованные ресурсные DLL в репозиторий **не** входят.

## Скриншоты (Nintendo Switch, `v0.5.83`)

![Freelancer на Nintendo Switch — звезда, станция и кольца торговых путей](docs/screenshots/switch_space_station_tradelane.png)
![Freelancer на Nintendo Switch — планета, звезда и туманность](docs/screenshots/switch_space_planet_nebula.png)
![Freelancer на Nintendo Switch — облёт планеты вблизи](docs/screenshots/switch_space_planet_flyby.png)

## Текущий статус (WIP — запуск в живой 3D-космос выполнен! `v0.5.83`)

- **Работает:**
  - Нативный запуск на Nintendo Switch (`freelancer.nro`) в **живой 3D-космос** — как «Новая игра», так и отдельная песочница свободного полёта **«Полигон»** (`SW_TEST`) в главном меню
  - 3D-рендеринг через OpenGL ES 2.0 (`RPSDL`): звёзды с коронами/лучами, планеты, станции, кольца торговых путей, туманности и HUD
  - Локализованный текст интерфейса (включая кириллицу через встроенный парсер PE `.rsrc` + RDLX XML-парсер) и широкоформатный режим 16:9 Hor+
  - Звук, потоковое декодирование MP3 и голоса персонажей/бортового компьютера из `.utf` (`FP7_setscene.utf`, `NNVoice.utf`) через `dsound_sdl` + `dr_mp3`
  - Физика (`IVP`) и коллизии со станциями и кольцами торговых путей
  - Управление полётом и меню через тачскрин 1:1 и регулировка тяги
  - Прямая внутрипроцессная интеграция `Server` ↔ `Client` для одиночной игры (`Server`, `Content`, `flmaterials`, `alchemy`, `Deformable2`)
- **Известные проблемы / в работе:**
  - Доводка управления с геймпада (прыжок курсора по `L3`, привязки `+`/`-`/`R3`)
  - Вылет при стыковке (`DockBehavior::RecomputeApproach`)
  - Белые артефакты при стрельбе и невидимые заряды, артефакт карты `NavMap`, смещение турелей и искажение размера планеты на краю обзора
  - Настройка энергии/модели Starflier и ИИ-контроллера союзного корабля в `SW_TEST`
  - Оставшиеся фиксы коллизий/наблюдателей в кампании и очистка временных логов

Актуальный план работ, полный список задач и архитектурные решения описаны в [docs/POLYGON_PLAN.md](docs/POLYGON_PLAN.md), [docs/ROADMAP.md](docs/ROADMAP.md) и [docs/DECISIONS.md](docs/DECISIONS.md).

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
