# Freelancer — порт на Nintendo Switch

English version: [README.md](README.md)

Нативный C++17 порт [FreelancerDecomp](https://github.com/FreelancerDecomp/Freelancer-Decomp) (**Freelancer** 1.1, 2003) для **Nintendo Switch** (`.nro`, AArch64 LP64, `devkitA64` / `libnx`).

> **Важно:** для запуска нужна собственная копия *Freelancer*. Оригинальные игровые данные (`DATA/`) и локализованные ресурсные DLL в репозиторий **не** входят.

## Скриншоты (Nintendo Switch, `v0.5.83`)

![Freelancer на Nintendo Switch — звезда, станция и кольца торговых путей](docs/screenshots/switch_space_station_tradelane.png)
![Freelancer на Nintendo Switch — планета, звезда и туманность](docs/screenshots/switch_space_planet_nebula.png)
![Freelancer на Nintendo Switch — облёт планеты вблизи](docs/screenshots/switch_space_planet_flyby.png)

## Текущий статус (`v0.5.116` — кампания, катсцены, Манхэттен и живой 3D-космос)

- **Работает:**
  - Полноценный старт одиночной кампании: вступительная катсцена `FP7` (движение камеры, letterbox, блокировка ввода), посадка на **планету Манхэттен** со всеми 5 комнатами базы, скелетные персонажи и анимации (`Deformable2`), взлёт в космос Нью-Йорка (`Li01`) с астероидами, туманностями и торговыми путями
  - Отдельная песочница свободного полёта **«Полигон»** (`SW_TEST`) и кнопка **«Продолжить»** в главном меню
  - Собственная иконка NRO (`bin/icon.jpg`) и русские статусы экрана загрузки
  - Переработанный экран **Настройки** (`NN_Preferences`) под Nintendo Switch:
    - **Общие:** чувствительность стика/полёта (`SwitchInput::SetSensitivity`), вынесенная **Сложность** (`0..3`), подсказки, всплывающие подсказки, скрипты переходов, кокпит
    - **Управление:** голографическая схема Joy-Con в стиле NeuroNet (`Win3DBegin`) с нумерацией `1..15` и двухколоночной русской легендой
    - **Аудио:** громкость диалогов, звуков и музыки
  - 3D-рендеринг через OpenGL ES 2.0 (`RPSDL`): fixed-function вершинное освещение, alpha-test, туман, сжатие текстур `GL_EXT_texture_compression_s3tc` (DXT), CPU indexed vertex blending, 16:9 Hor+ и переключение 720p/1080p при докинге
  - Звук: микшер 48 кГц, потоковое декодирование MP3 (музыка/диалоги), голоса `.utf` (`FP7_setscene.utf`, `NNVoice.utf`) и 3D-панорамирование через `dsound_sdl` + `dr_mp3`
  - Ввод (`SwitchInput`): Joy-Con / Pro Controller / тачскрин 1:1 с автоскрытием курсора, схема полёта Вариант A и блокировка ввода в катсценах
  - Физика (`IVP`), сохранения/автосохранения и прямая внутрипроцессная интеграция `Server` ↔ `Client` для одиночной игры (`Server`, `Content`, `flmaterials`, `alchemy`, `Deformable2`)
- **Известные проблемы / в планах:**
  - Масштабирование и адаптация внутриигрового HUD под экран и управление Switch (`T-021`)
  - Дальнейшее тестирование и полировка сюжетных миссий кампании
  - Текущий фокус — одиночная игра (мультиплеерные модули исключены)

Полный список задач и архитектурные решения описаны в [docs/ROADMAP.md](docs/ROADMAP.md) и [docs/DECISIONS.md](docs/DECISIONS.md).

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
3. *(Опционально)* Скопируйте локализованные ресурсные DLL (`resources.dll`, `InfoCards.dll`, `MiscText.dll`, `NameResources.dll`, `EquipResources.dll`, `OfferBribeResources.dll`, `MiscTextInfo2.dll`) в `sdmc:/switch/freelancer/EXE/`.
4. Запускайте через **Title Override** (рекомендуется для полного доступа к RAM).

- **Сохранения:** `sdmc:/switch/freelancer/saves/`
- **Логи:** `sdmc:/switch/freelancer/fl_switch.log`

## Лицензия и благодарности

- Основано на [FreelancerDecomp/Freelancer-Decomp](https://github.com/FreelancerDecomp/Freelancer-Decomp) (лицензия [The Unlicense](LICENSE)).
- Сторонние библиотеки (`dr_mp3`, `qhull` и др.) остаются под своими лицензиями.
- Оригинальные игровые ресурсы *Freelancer* принадлежат их правообладателям.
