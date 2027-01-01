# Freelancer — порт на Nintendo Switch

English version: [README.md](README.md)

Нативный C++17 порт [FreelancerDecomp](https://github.com/FreelancerDecomp/Freelancer-Decomp) (**Freelancer** 1.1, 2003) для **Nintendo Switch** (`.nro`, AArch64 LP64, `devkitA64` / `libnx`).

> **Важно:** для запуска нужна собственная копия *Freelancer*. Оригинальные игровые данные (`DATA/`), конфиги запуска (`DACOM.INI`, `freelancer.ini`, `flconfigdatabase.txt`, `NewPlayer.fl`, `MPNewCharacter.fl`), оригинальные бинарники/иконки и локализованные ресурсные DLL **не** входят в репозиторий и **не** вшиваются в `RomFS` файла `.nro`.

## Скриншоты (Nintendo Switch, `v0.5.83`)

![Freelancer на Nintendo Switch — звезда, станция и кольца торговых путей](docs/screenshots/switch_space_station_tradelane.png)
![Freelancer на Nintendo Switch — планета, звезда и туманность](docs/screenshots/switch_space_planet_nebula.png)
![Freelancer на Nintendo Switch — облёт планеты вблизи](docs/screenshots/switch_space_planet_flyby.png)

## Текущий статус (`v0.5.133` — кампания, космический бой, торговые пути и стыковка)

- **Работает:**
  - Полноценный старт одиночной кампании и прогресс миссии 1 (`M01A`): вступительная катсцена `FP7` (движение камеры, letterbox, блокировка ввода), посадка на **планету Манхэттен** со всеми 5 комнатами базы, скелетные персонажи и анимации (`Deformable2`), взлёт в космос Нью-Йорка (`Li01`) с астероидами, туманностями, полётом по торговым путям, диалогами, космическим боем (прицеливание, снаряды/эффекты, 3D-звук выстрелов) и стыковкой с кольцами планет и станциями (проверена стабильная работа 12+ минут на Switch)
  - Отдельная песочница свободного полёта **«Полигон»** (`SW_TEST`) и кнопка **«Продолжить»** в главном меню
  - Оригинальные сгенерированные иконка NRO (`bin/icon.jpg`) и заставка экрана загрузки (`bin/switch_splash.tga` в `RomFS`), а также русские статусы экрана загрузки
  - Переработанный экран **Настройки** (`NN_Preferences`) под Nintendo Switch:
    - **Общие:** чувствительность стика/полёта (`SwitchInput::SetSensitivity`), вынесенная **Сложность** (`0..3`), подсказки, всплывающие подсказки, скрипты переходов, кокпит
    - **Управление:** голографическая схема Joy-Con в стиле NeuroNet (`Win3DBegin`) с нумерацией `1..15` и двухколоночной русской легендой
    - **Аудио:** громкость диалогов, звуков и музыки
  - 3D-рендеринг через OpenGL ES 2.0 (`RPSDL`): fixed-function вершинное освещение, операции стадии текстуры 0 (`COLOROP`/`ALPHAOP`/`TEXTUREFACTOR`), полный `D3DRS_ALPHAFUNC`, `D3DRS_BLENDOP`, `glScissor` в `ClearBuffers`, туман, сжатие текстур `GL_EXT_texture_compression_s3tc` (DXT), CPU indexed vertex blending, 16:9 Hor+ и переключение 720p/1080p при докинге
  - Адаптация под 64-bit AArch64 LP64: закрыты все 36 находок из `docs/LP64_AUDIT.md`, исправлен знаковый `char` на AArch64 (стыковка с торговым маршрутом), безопасная обработка ASLR-кучи в `Watchable`/`BaseWatcher` и границы дерева `IVP`
  - Звук: микшер 48 кГц, потоковое декодирование MP3 (музыка/диалоги), голоса `.utf` (`FP7_setscene.utf`, `NNVoice.utf`) и 3D-панорамирование через `dsound_sdl` + `dr_mp3`
  - Ввод (`SwitchInput`): Joy-Con / Pro Controller / тачскрин 1:1 с автоскрытием курсора, схема полёта Вариант A и блокировка ввода в катсценах
  - Физика (`IVP`), сохранения/автосохранения и прямая внутрипроцессная интеграция `Server` ↔ `Client` для одиночной игры (`Server`, `Content`, `flmaterials`, `alchemy`, `Deformable2`)
- **Известные проблемы / в планах:**
  - Масштабирование и адаптация внутриигрового HUD под экран и управление Switch (`T-021`)
  - Визуальный артефакт (фиолетовый треугольник) на карте брифинга (`BUG-OPEN-002`)
  - Дальнейшее тестирование и полировка сюжетных миссий кампании (включая анимацию открытия врат стыковки/станций)
  - Текущий фокус — одиночная игра (мультиплеерные модули исключены)

Полный список задач, журнал багов и архитектурные решения описаны в [docs/ROADMAP.md](docs/ROADMAP.md), [docs/BUGS_LOG.md](docs/BUGS_LOG.md) и [docs/DECISIONS.md](docs/DECISIONS.md).

## Архитектура

- `src/compat/` — слой совместимости Win32/POSIX/Switch, регистронезависимая VFS (`sdmc:` с fallback на `romfs:/`), парсер PE `.rsrc`, `IDirectSound` поверх SDL2 (`dsound_sdl.cpp` + `dr_mp3`)
- `src/RPSDL/` — реализация `IRenderPipeline` поверх `SDL2` + `OpenGL ES 2.0` (`RPSDL.cpp`, `TexDecode.cpp`)
- `src/InputSDL/` — поддержка Joy-Con / Pro Controller / тачскрина (`SwitchInput`) и обёртка `IDirectInput8A`
- `src/freelancer/main_port.cpp` — точка входа Switch, статическая регистрация модулей DACOM (`Init_*()`), инициализация `RomFS` и логирования
- Прямая внутрипроцессная интеграция `Server` ↔ `Client` для одиночной игры (в обход `rpclocal.dll`)

## Управление

- **Тачскрин:** курсор 1:1 в меню (стрелка скрывается автоматически)
- **Меню:** левый стик / крестовина — навигация, `A` — выбор, `B` — назад (`Esc`), `L` / `R` — прокрутка
- **В полёте (Вариант A):**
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
3. Скопируйте конфиги запуска (`DACOM.INI`, `freelancer.ini`, `flconfigdatabase.txt`, `NewPlayer.fl`, `MPNewCharacter.fl`) из вашей копии *Freelancer* в `sdmc:/switch/freelancer/EXE/`.
4. *(Опционально)* Скопируйте локализованные ресурсные DLL (`resources.dll`, `InfoCards.dll`, `MiscText.dll`, `NameResources.dll`, `EquipResources.dll`, `OfferBribeResources.dll`, `MiscTextInfo2.dll`) в `sdmc:/switch/freelancer/EXE/`.
5. Запускайте через **Title Override** (рекомендуется для полного доступа к RAM).

- **Сохранения:** `sdmc:/switch/freelancer/saves/`
- **Логи:** `sdmc:/switch/freelancer/fl_switch.log`

## Лицензия и благодарности

- Основано на [FreelancerDecomp/Freelancer-Decomp](https://github.com/FreelancerDecomp/Freelancer-Decomp). Лицензия [The Unlicense](LICENSE) распространяется **только** на оригинальный код и оригинальные ассеты Switch-порта (`src/RPSDL/`, `src/InputSDL/`, `src/compat/`, `switch.cmake`, `CMakeLists.txt`, `bin/sw_test.ini`, `bin/TestFlight.fl`, `bin/icon.jpg`, `bin/switch_splash.tga`).
- Сторонние библиотеки (`Lua 3.2`, `dr_mp3`, `qhull`, `zlib` и др.) остаются под своими лицензиями.
- *Freelancer* является товарным знаком и интеллектуальной собственностью **Microsoft Corporation**. Оригинальные игровые данные и ресурсы принадлежат Microsoft Corporation и не распространяются с данным проектом.
- *Nintendo Switch* и *Joy-Con* являются зарегистрированными товарными знаками **Nintendo Co., Ltd.** Проект является неофициальным homebrew-портом и не аффилирован с Microsoft Corporation или Nintendo Co., Ltd.
