# Инструкция для аудита кода — Freelancer Nintendo Switch Port (AArch64 LP64)

> **ВАЖНО — РЕЖИМ ТОЛЬКО ЧТЕНИЯ (READ-ONLY)**
>
> **НЕ ИСПРАВЛЯЙ** код, заголовки, `CMakeLists.txt`, конфиги или документацию других модулей.
> Твоя единственная задача — **находить, проверять по реальному коду и подсвечивать** потенциальные и реальные баги, записывая их в единый файл отчёта: **`docs/LP64_AUDIT.md`**.
>
> - Не вноси правки ни в какие исходные файлы проекта.
> - Не запускай сборки, тесты или `git commit`/`git push`.
> - Не выдумывай строки и имена символов: **каждую находку подтверждай чтением реального файла и точной строкой**.

---

## 1. Контекст проекта и целевой платформы

Нативный C++17 порт **FreelancerDecomp** (Freelancer 1.1, 2003, исходно 32-битный x86 Win32) под **Nintendo Switch** (`.nro`).

- **Архитектура:** AArch64 **LP64**:
  - `sizeof(void*) == 8`
  - `sizeof(long) == 8`, `sizeof(unsigned long) == 8`
  - `sizeof(int) == 4`, `sizeof(unsigned int) == 4`
  - `sizeof(wchar_t) == 4` (UTF-32), тогда как PE-ресурсы и RDL в памяти — UTF-16LE (2 байта)
- **Флаги сборки порта:** `-DFL_PORT -D__SWITCH__ -D_LIBNX`
- **Графика:** `SDL2` + `OpenGL ES 2.0` (`src/RPSDL/`)
- **Звук:** `IDirectSound` поверх `SDL2` (`src/compat/dsound_sdl.cpp`) + `src/SoundManager/`
- **Текущие открытые визуальные баги** (на них можно обращать особое внимание):
  1. Белая прямоугольная вспышка на пол-экрана / весь экран при стрельбе в космосе.
  2. Фиолетовый треугольник, перекрывающий карту брифинга (`NeuroNetNavMap`).

---

## 2. Область аудита

### Проверять (в порядке приоритета):
1. `src/Common/`
2. `src/freelancer/Client/` и `src/freelancer/main_port.cpp`
3. `src/Server/` и `src/Content/`
4. `src/EngBase/`, `src/RendComp/`, `src/Shading/`
5. `src/flmaterials/`, `src/alchemy/`, `src/Deformable2/`
6. `src/SoundManager/`, `src/SoundStreamer/`, `src/Thorn/`
7. `src/ReadFile/`, `src/system/`, `src/dacom/`, `src/DALib/`, `src/x86math/`
8. `src/RPSDL/`, `src/InputSDL/`, `src/compat/`, `src/include/`

### Игнорировать (не собираются для Switch SP или вне области аудита):
- `src/RP8/`, `src/RP9/`, `src/FLServer/`, `src/Remote*/`
- `src/movie/`, `src/zlib/`, `src/rpclocal/`
- `tests/`, `build_switch/`, `DATA/`, `EXE/`

---

## 3. Классы багов, которые нужно искать (с реальными примерами из проекта)

### 3.1. `LP64-offset` — захардкоженные 32-битные смещения и размеры структур
- **Что искать:**
  - Арифметика по указателю с магическими 32-битными смещениями (`+ 4`, `+ 8`, `- 8`, `+ 0x54`, `+ 0x34`, `+ 0x2c`, `reinterpret_cast<unsigned*>(ptr)[N]`).
  - `memset(&Desc, 0, 0x34)` / `0x2c` / `memcpy(..., 0x18)` вместо `sizeof(Desc)`.
  - Фабрики, проверяющие только retail-размер структуры (`0x34`/`0xC`) без `sizeof(Desc)`.
- **Реальные примеры (уже исправлены):**
  - `src/freelancer/Client/character_select_equip.cpp:594` — `InitCreateParmsScratchRetail` писал `Words[3/7/0xb/0xf]` в `CSimple::CreateParms`. На LP64 из-за 8-байтного `IObjDB*` сдвинулась матрица `Orient` → сплющились стыковочные врата и сломалась стрельба вверх.
  - `Watchable - 8` / `Watchable + 8` в `src/Common/` вместо `ObjRwFromWatchable(...)` / `sizeof(void*) * 2` → краши `PC=0x0` в бою M01A.
  - `unsigned Iter[3]` (12B) вместо `FObjDbIterState` (24B) в вызовах `IObjDB::GetNext` → NPC не видели цели.

### 3.2. `LP64-buffer-size` — inline-буферы и `Opaque`/`Storage` массивы под 32-битный `sizeof`
- **Что искать:**
  - Массивы байт/слов `unsigned char Foo[8]`, `unsigned Bar[N]`, `char Storage[0x...]`, куда делается placement-`new` или `reinterpret_cast` к типу, который вырос на 64-битной архитектуре (`BaseWatcher`, `Watchable`, `std::list`, `std::vector`, `std::map`, `std::string`, структуры с указателями или `long`).
  - Несовпадение `alignas(...)` для inline-хранилищ объектов с указателями.
- **Реальный пример (уже исправлен):**
  - `src/include/common_systemmanager.h` — `TargetWatcherBytes[8]` и `BestCandidateWatcherBytes[8]` при `sizeof(BaseWatcher) == 16` на LP64 → порча соседних полей и краш в `BaseWatcher::set`.

### 3.3. `LP64-ulong-4b` — 8-байтный `unsigned long`/`long` в 4-байтных слотах
- **Что искать:**
  - Запись `unsigned long` / `long` (8B на LP64) в 4-байтные поля вершин (позиция, цвет `Diffuse`/`RGBA`, UV, индексы), бинарные форматы файлов или пакеты.
  - `std::memcpy(&ulongVar, &floatVar, sizeof(ulongVar))` или `std::memcpy(&ulongVar, &uint32Var, sizeof(unsigned long))` — чтение 8 байт из 4-байтного источника (`-Wstringop-overread`).
- **Реальные примеры (уже исправлены):**
  - `src/flmaterials/MaterialImpl.cpp` (`NomadWriteVert`) и `FLAppearance.cpp` (`ShadowWriterRaw`) — 8-байтная запись `unsigned long` в 4-байтный слот вершины (затиране соседних координат/UV).
  - `src/alchemy/alchemy_appearances.cpp` — `std::memcpy(&TimeB, &Phase, sizeof(TimeB))` читал 8 байт из 4-байтного `float`.

### 3.4. `LP64-ptr-trunc` — усечение указателей/хэндлов и sentinel `0xFFFFFFFFu`
- **Что искать:**
  - Приведение `void*`, `FEngineInstance*`, `long`, `intptr_t` к `int` / `unsigned int` / `uint32_t` и обратно.
  - Передача хэндла движка/текстуры/анимации через параметр типа `int` (должен быть `long`/`intptr_t`/`void*`).
  - Сравнение 64-битных `unsigned long` / `intptr_t` / `uintptr_t` с `0xFFFFFFFFu` вместо `static_cast<unsigned long>(-1)` или `-1`.
- **Реальные примеры (уже исправлены):**
  - `src/Common/common_cegun.cpp:940` — `JointWindowContains(int EngineIndex, ...)` отрезал старшие 32 бита `FEngineInstance*`.
  - `src/freelancer/Client/client_equip_fx.cpp` — `int const Id = GetId()` вместо `long`.
  - `src/Common/common_csolar.cpp`, `src/EngBase/EngBase.cpp` — проверки `-1` vs `0xFFFFFFFFu` в 64-битных хэндлах.

### 3.5. `LP64-mi-cast` — ошибки множественного наследования при сравнении/приведении
- **Что искать:**
  - `static_cast<void*>(DerivedPtr) == BasePtr` или `reinterpret_cast<void*>` при сравнении указателей, когда класс использует множественное наследование (например, `FClientShipGameobj` / `FClientEquippedObj` / `IObjRW` / `IObjAffect` / `CObject`).
  - Непрямые C-style приведения через `void*` между разными базовыми классами.
- **Реальный пример (уже исправлен):**
  - `src/freelancer/Client/cli_projectile_fx.cpp:698` — `static_cast<void*>(Launcher->Host) == GetPlayerObjRW()` вместо `static_cast<void*>(static_cast<IObjRW*>(Launcher->Host)) == GetPlayerObjRW()`.

### 3.6. `static-init` / `uninit-default` — порядок статической инициализации и неинициализированные данные
- **Что искать:**
  - File-scope `std::mutex`, `std::map`, `std::unordered_map`, `std::unordered_set`, `std::string`, к которым возможен доступ из других static-конструкторов (должны быть обёрнуты в `static T& Instance()`).
  - Неинициализированные `Out`-структуры на стеке или возвращаемые по указателю (особенно AABB, матрицы, `FTransform`, `Desc`).
  - Нулевые дефолты/слоты массивов настроек, которые используются как делитель или множитель дальности/масштаба (и приводят к `0` / `NaN` / `FLT_MAX`).
- **Реальные примеры (уже исправлены):**
  - `src/freelancer/Client/perf_options.cpp:47` + `src/freelancer/Client/menu_sound_arch.cpp:937` — нулевой `G_Slots[2]` обнулял `MaxRange` всех 3D-звуков (не было звука стрельбы игрока).
  - `src/freelancer/Client/client_mesh_load.cpp` — неинициализированный `OutAabb` в `ClientMeshQueryAabb`.

### 3.7. `utf16-wchar` — несоответствие `wchar_t` (4B UTF-32) и UTF-16LE (2B)
- **Что искать:**
  - Прямые `wcscpy`, `wcslen`, `wcsncpy`, `swprintf`, `reinterpret_cast<wchar_t const*>` по сырым байтам из PE `.rsrc` (`RT_STRING`, `0x17`) или RDL/бинарных файлов.
  - Чтение/запись строк UTF-16 с шагом `sizeof(wchar_t)` вместо `2`.

### 3.8. `rpsdl-state` — состояния рендера GLESv2 (`RPSDL`), FVF и геометрия/шейдеры
- **Что искать:**
  - Отрисовка оверлеев/UI/эффектов без явного сброса или восстановления D3D8-состояний (`D3DRS_CULLMODE`, `D3DRS_ZENABLE`, `D3DRS_ZWRITEENABLE`, `D3DRS_ALPHATESTENABLE`, `D3DRS_FOGENABLE`, `D3DRS_ALPHABLENDENABLE`, `D3DRS_SRCBLEND`, `D3DRS_DESTBLEND`, `D3DTSS_TEXTURETRANSFORMFLAGS`, `D3DTSS_COLOROP`/`ALPHAOP`).
  - Несоответствие порядка каналов цвета (BGRA vs RGBA) в `FVF_DIFFUSE`, `CopyVertexDescToBuffer`, шейдерах `RPSDL.cpp`.
  - Неверный `stride` / `offset` / `BaseVertexIndex` / `StartIndex` при `DrawIndexedPrimitive*`, а также потенциальные `NaN` / вырожденные / огромные вершины.

---

## 4. Что НЕ считать багами (ложные срабатывания)

- Retail-комментарии с адресами и смещениями (`.text:0x...`, `+0x...`, `// DAT_...`).
- `static_assert(...)` внутри `#ifndef FL_PORT`.
- Код внутри `#if defined(_M_IX86)` / `#ifndef FL_PORT` / `#if defined(__i386__)` (не компилируется на Switch).
- Использование `int`/`unsigned` для обычных счётчиков, флагов, булевых значений и ID архивов, если в них не хранятся указатели/хэндлы.
- Обычный `reinterpret_cast` между полностью совместимыми типами одного размера.

---

## 5. Строгий формат отчёта `docs/LP64_AUDIT.md`

Создай файл `docs/LP64_AUDIT.md` (только этот файл!) по следующей структуре:

```markdown
# LP64 & Switch Audit Report — Freelancer Port

> Режим: READ-ONLY аудит (правки в код не вносились).
> Охваченные папки: ...

## Сводка

| Приоритет | Количество | Описание |
|---|---|---|
| P0 | N | Краши, переполнение буфера, порча памяти/указателей |
| P1 | N | Сломанная логика, графика, звук, ввод |
| P2 | N | Потенциальные баги, предупреждения, хрупкий код |

---

## [P0] Краши и порча памяти

### AUD-001 — `src/Common/example.cpp:142` (`ClassName::MethodName`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  unsigned Iter[3];
  Db->GetNext(Iter);
  ```
- **Проблема:** `IObjDB::GetNext` записывает `FObjDbIterState` (24 байта на LP64), а локальный буфер имеет размер 12 байт — переполнение стека.
- **Рекомендуемый фикс:** заменить на `FObjDbIterState Iter{};`.

---

## [P1] Сломанная логика, графика и звук

### AUD-002 — `src/freelancer/Client/example.cpp:88` (`SomeFunc`)
...

---

## [P2] Потенциальные баги и предупреждения

### AUD-003 — `src/alchemy/example.cpp:512` (`OtherFunc`)
...
```

### Обязательные требования к каждой записи:
1. Уникальный ID (`AUD-001`, `AUD-002`, ...).
2. Точный **относительный путь от корня репозитория** и **номер строки** (`src/.../file.cpp:123`), плюс имя функции/метода.
3. Один из тегов класса бага: `LP64-offset`, `LP64-buffer-size`, `LP64-ulong-4b`, `LP64-ptr-trunc`, `LP64-mi-cast`, `static-init`, `uninit-default`, `utf16-wchar`, `rpsdl-state`.
4. Реальная цитата **1–3 строк кода** из файла.
5. Короткое, конкретное объяснение **почему** это баг на AArch64 LP64 / Switch (без воды).
6. Короткая рекомендация, **как** исправить (не правя сам файл!).
