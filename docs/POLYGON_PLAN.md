# План доработки Switch-порта (по итогам теста «Полигона» `v0.5.83`)

Дата: 2026-12-28.
Базовая рабочая сборка: **`v0.5.83`** (`build_switch/freelancer.nro`) — локация **«Полигон» (`SW_TEST`)** стабильно работает 2 мин 12 с+ без катсцены и без крашей в свободном полёте, голоса (`FP7_setscene.utf`, `NNVoice.utf`) загружаются, цветные квадраты на солнце устранены (`fmt=7 hasAlpha=1`), коллизии у станции и торгового пути работают, управление полётом через сенсор работает адекватно.

---

## Этап P1 — Управление на Switch (наивысший приоритет)

- **Файлы:** `src/InputSDL/SwitchInput.cpp`, `src/freelancer/Client/input_manager.cpp`, `src/freelancer/Client/menu_keymap.cpp`, `src/freelancer/Client/player_behavior.cpp`.
- **Задачи:**
  1. **Починить левый стик и нажатие `L3`:**
     - Сейчас нажатие `L3` уводит курсор в правый верхний угол и ломает управление.
     - Перевести стик на ту же прямую модель координат, что и сенсор (без двойной дельты), проверить `winW_`/`winH_` (`1280×720` в Handheld vs `1920×1080` в Docked).
     - Убедиться, что `L3` корректно переключает `Flight` ↔ `Free Cursor` с центрированием курсора в `(winW_ / 2, winH_ / 2)`.
  2. **Починить неработающие кнопки `+`, `-`, `R3`:**
     - Проверить маппинг кнопок SDL GameController на Switch (`START` = `+` → `Esc`, `BACK` = `-` → `F6`/NavMap, `RIGHTSTICK` = `R3` → `R`/ближайший враг).
     - Проверить прохождение `WM_KEYDOWN`/`WM_KEYUP` через `menu_keymap.cpp` и `HudDispatchCommand`.
  3. Проверить газ, тормоз, круиз, форсаж, огонь и стрельбу по цели на «Полигоне».

---

## Этап P2 — Стабильность стыковки и «Полигона»

- **Файлы:** `src/Common/common_dockbehavior.cpp`, `src/Server/IServerImpl.cpp`, `bin/TestFlight.fl`.
- **Задачи:**
  1. **Исправить краш при стыковке / входе в торговый путь:**
     - `PC +0x44f538` (`DockBehavior::RecomputeApproach()`, `src/Common/common_dockbehavior.cpp:447`, `X0=0xfffffffd` = `-3`).
  2. **Починить корабль Starflier в `bin/TestFlight.fl`:**
     - Проверить реальные имена реактора, двигателя и оборудования `ge_fighter` в `DATA/EQUIPMENT/misc_equip.ini` и `DATA/SHIPS/shiparch.ini`.
     - Вернуть полную энергию и целую модель корабля (крылья/корпус) при старте в «Полигоне».
  3. **Починить спавн союзного `li_fighter` в `SW_TEST`:**
     - Сейчас `pub::SpaceObj::Create` возвращает `res=-4` (`AllyInfo.ControllerId = 0`).
     - Создать валидный ИИ-контроллер перед вызовом `pub::SpaceObj::Create`, чтобы союзный корабль действительно появлялся рядом с игроком.

---

## Этап P3 — Графика космоса, эффектов и карты

- **Файлы:** `src/RPSDL/RPSDL.cpp`, `src/freelancer/Client/beam_effect.cpp`, `src/alchemy/`, `src/EngBase/`, `src/freelancer/Client/nn_navmap*`, `src/freelancer/Client/client_equip_fx.cpp`.
- **Задачи:**
  1. **Стрельба: убрать белые артефакты на весь экран и вернуть видимость зарядов (скрин 4):**
     - Проверить `beam_effect.cpp`, вершинный FVF/stride и матрицы эффектов в `RPSDL` / `alchemy`.
  2. **Карта `NavMap`: убрать диагональный артефакт / сломанный атлас (скрин 5):**
     - Проверить порядок отрисовки и текстурные координаты/UV в `nn_navmap*` и `RPSDL`.
  3. **Турели на станциях и кольцах торговых путей:**
     - Сейчас турели висят на расстоянии от корпуса.
     - Проверить `Hardpoint` / `EngBase` / `client_equip_fx.cpp` (порядок умножения матриц или родительский инстанс).
  4. **Искажение размера планеты при повороте камеры:**
     - Проверить `FRPSDL::SetPerspective` (FOV и aspect ratio под 16:9).

---

## Этап P4 — Стабильность кампании и финальная зачистка Блока А

- **Задачи:**
  1. Исправить краш на 1м08с в кампании: `IVP_Sweep_Estimator_Context::EstimateLedgeVertexVsLedgeFaceContact` (`src/IVP/ivp_collision/ivp_ledge_sweep_solver.cpp`, индекс слота `FrameAtSlot` / `FAR=0x42300008`).
  2. Найти источник 32-битного усечения `BaseWatcher::Next` (сейчас перехватывается защитой в `src/Common/common_basewatcher.cpp`).
  3. Удалить временные диагностические логи (24 файла, перечисленные в `docs/SWITCH_DEV_HANDOFF.md`), обновить `docs/ROADMAP.md` и закоммитить Блок А.

---

## Ожидаемый порядок выполнения

1. **P1** (управление + `L3` + `+`/`-`/`R3`) → сборка и короткий тест в «Полигоне».
2. **P2** (`DockBehavior` + модель/энергия Starflier + союзный `li_fighter`) → сборка и тест стыковки/торгового пути.
3. **P3** (выстрелы, `NavMap`, турели, FOV планеты) → сборка и визуальная проверка по скриншотам.
4. **P4** (кампания, зачистка логов, `ROADMAP.md`, коммит Блока А).
