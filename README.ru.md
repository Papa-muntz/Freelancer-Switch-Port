<div align="center">

# Freelancer — порт на Nintendo Switch

Нативный C++17 порт **Freelancer** (1.1, 2003) для **Nintendo Switch** (`.nro`) на базе [FreelancerDecomp](https://github.com/FreelancerDecomp/Freelancer-Decomp).

![Platform](https://img.shields.io/badge/Platform-Nintendo%20Switch-E60012?style=flat-square&logo=nintendoswitch&logoColor=white)
![Version](https://img.shields.io/badge/Version-v0.5.133-007EC6?style=flat-square)
![Standard](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus&logoColor=white)
[![License](https://img.shields.io/badge/License-Unlicense-555?style=flat-square)](LICENSE)

[English](README.md) | **Русский**

</div>

> [!IMPORTANT]
> **Для запуска нужна собственная копия *Freelancer*.** Оригинальные игровые данные (`DATA/`), конфиги запуска (`DACOM.INI`, `freelancer.ini`, `flconfigdatabase.txt`, `NewPlayer.fl`, `MPNewCharacter.fl`), оригинальные бинарники/иконки и локализованные ресурсные DLL **не** входят в репозиторий и **не** вшиваются в `.nro` (`RomFS`).

## Скриншоты

<table>
  <tr>
    <td><img src="docs/screenshots/switch_space_station_tradelane.png" width="100%" alt="Звезда, станция и кольца торговых путей на Nintendo Switch"></td>
    <td><img src="docs/screenshots/switch_space_planet_nebula.png" width="100%" alt="Планета, звезда и туманность на Nintendo Switch"></td>
    <td><img src="docs/screenshots/switch_space_planet_flyby.png" width="100%" alt="Облёт планеты вблизи на Nintendo Switch"></td>
  </tr>
</table>

## Статус и возможности

| Раздел | Статус | Подробности |
|---|---|---|
| Сюжетная кампания | 🚧 В работе | Вступительная катсцена, планета Манхэттен и все 5 комнат базы, космос Нью-Йорка, диалоги, космический бой, торговые пути и стыковка |
| Песочница «Полигон» | ✅ Работает | Отдельный режим свободного полёта в главном меню с боем и торговыми путями, без катсцен |
| Графика и экран | ✅ Работает | Рендеринг через OpenGL ES 2.0, широкоэкранный режим 16:9, 720p в портативе / 1080p в доке, освещение, туман и эффекты |
| Звук и озвучка | ✅ Работает | Музыка, диалоги, голосовые реплики и 3D-позиционирование звуков/выстрелов |
| Управление и интерфейс | ✅ Работает | Joy-Con, Pro Controller, тачскрин 1:1 в меню, адаптированный экран настроек с интерактивной схемой Joy-Con |
| Сохранения | ✅ Работает | Ручные сохранения, автосохранения и кнопка «Продолжить» в главном меню |
| Мультиплеер | ➖ Не планируется | Текущий фокус — исключительно одиночная игра |

**Известные ограничения**
- Масштабирование внутриигрового HUD под экран Switch ещё дорабатывается.
- Небольшой визуальный артефакт на карте брифинга.
- Продолжается тестирование и полировка сюжетных миссий кампании.

## Установка и запуск на Nintendo Switch

1. Скопируйте `freelancer.nro` (или собранный `build_switch/freelancer.nro`) в `sdmc:/switch/freelancer/`.
2. Скопируйте папку `DATA/` из вашей копии *Freelancer* в `sdmc:/switch/freelancer/DATA/`.
3. Скопируйте конфиги запуска (`DACOM.INI`, `freelancer.ini`, `flconfigdatabase.txt`, `NewPlayer.fl`, `MPNewCharacter.fl`) в `sdmc:/switch/freelancer/EXE/`.
4. *(Опционально)* Скопируйте локализованные ресурсные DLL (`resources.dll`, `InfoCards.dll`, `MiscText.dll`, `NameResources.dll`, `EquipResources.dll`, `OfferBribeResources.dll`, `MiscTextInfo2.dll`) в `sdmc:/switch/freelancer/EXE/`.
5. Запускайте через **Title Override** (удерживайте **R** при запуске любой установленной игры, а не через Альбом) для полного доступа к RAM.

```text
sdmc:/
└── switch/
    └── freelancer/
        ├── freelancer.nro
        ├── DATA/                     # Оригинальные игровые данные
        ├── EXE/                      # Конфиги запуска и опциональные DLL локализации
        │   ├── DACOM.INI
        │   ├── freelancer.ini
        │   ├── flconfigdatabase.txt
        │   ├── NewPlayer.fl
        │   ├── MPNewCharacter.fl
        │   └── *.dll                 # Опциональные ресурсные DLL
        ├── saves/                    # Создаётся автоматически
        └── fl_switch.log             # Лог работы
```

## Управление

- **Тачскрин:** курсор 1:1 в меню (указатель скрывается автоматически).
- **Меню:** левый стик / крестовина — навигация, `A` — выбор, `B` — назад (`Esc`), `L` / `R` — прокрутка.
- Полная наглядная схема Joy-Con доступна прямо в игре: **Настройки → Управление**.

**Полёт (Вариант A)**

| Кнопка / стик | Действие |
|---|---|
| Левый стик | Курс (Pitch / Yaw) или курсор в свободном режиме |
| Правый стик | Газ (`W`/`S`) / стрейф (`A`/`D`) |
| `ZR` | Основной огонь (`RMB`) |
| `ZL` | Ракеты / вторичное оружие (`Q`) |
| `A` | Форсаж (`Tab`) |
| `B` | Тормоз / реверс (`X`) |
| `X` | Круиз (`Shift+W`) |
| `Y` | Коротко: захват (`Shift+B`) / удержание: стыковка (`F3`) |
| `L` / `R` | Батарея щита (`F`) / наноботы (`G`) |
| `L3` | Свободный курсор (`Space`) |
| `R3` | Ближайший враг (`R`) |
| `D-Pad` | Газ (`↑`/`↓`) / смена цели (`←`/`→`) |
| `-` | Карта сектора (`F6`) |
| `+` | Меню паузы (`F1`) |

## Для разработчиков

Известные проблемы и технический учёт багов ведутся в [docs/BUGS_LOG.md](docs/BUGS_LOG.md).

### Архитектура

- `src/compat/` — слой совместимости Win32/POSIX/Switch, регистронезависимая VFS (`sdmc:` с fallback на `romfs:/`), парсер PE `.rsrc` и `IDirectSound` поверх SDL2 + `dr_mp3`
- `src/RPSDL/` — рендер-пайплайн на OpenGL ES 2.0 + SDL2
- `src/InputSDL/` — обработка Joy-Con, Pro Controller и тачскрина
- `src/freelancer/main_port.cpp` — точка входа Switch, статическая регистрация модулей, `RomFS` и логирование
- Прямая внутрипроцессная интеграция `Server` ↔ `Client` для одиночной игры

### Сборка из исходников

**Зависимости**
- **devkitPro** (`devkitA64`, `libnx`, `switch-sdl2`, `switch-mesa`, `switch-glad` / `libdrm_nouveau` через `dkp-pacman`)
- **CMake** ≥ 3.16
- **Ninja**

```bash
cmake -B build_switch -DCMAKE_TOOLCHAIN_FILE=switch.cmake -G Ninja
cmake --build build_switch -j
```

Либо через `Makefile`:

```bash
make build
```

Готовый бинарник создаётся по пути `build_switch/freelancer.nro`.

## Лицензия и правовая информация

- Основано на [FreelancerDecomp/Freelancer-Decomp](https://github.com/FreelancerDecomp/Freelancer-Decomp). Лицензия [The Unlicense](LICENSE) распространяется **только** на оригинальный код и оригинальные ассеты Switch-порта (`src/RPSDL/`, `src/InputSDL/`, `src/compat/`, `switch.cmake`, `CMakeLists.txt`, `bin/sw_test.ini`, `bin/TestFlight.fl`, `bin/icon.jpg`, `bin/switch_splash.tga`).
- Сторонние библиотеки (`Lua 3.2`, `dr_mp3`, `qhull`, `zlib` и др.) остаются под своими лицензиями.
- *Freelancer* является товарным знаком и интеллектуальной собственностью **Microsoft Corporation**. Оригинальные игровые данные и ресурсы принадлежат Microsoft Corporation и не распространяются с данным проектом.
- *Nintendo Switch* и *Joy-Con* являются зарегистрированными товарными знаками **Nintendo Co., Ltd.** Проект является неофициальным homebrew-портом и не аффилирован с Microsoft Corporation или Nintendo Co., Ltd.
