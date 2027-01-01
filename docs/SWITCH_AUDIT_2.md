# LP64 & Switch Audit Report 2 — Freelancer Port

> Режим: READ-ONLY аудит (правки в код не вносились, сборка `freelancer.nro`, тесты и коммиты не запускались; `ROADMAP.md` и `BUGS_LOG.md` не изменялись).
> Ревизия аудита: `master` @ `8e90494` + незакоммиченное рабочее дерево (66 изменённых и неотслеживаемых путей, по `ROADMAP.md` — состояние `v0.5.130`).
> Нумерация продолжает `docs/LP64_AUDIT.md` (`AUD-001`–`AUD-036` исправлены в `v0.5.124` и здесь не повторяются). Записи `BUG-001`–`BUG-011` и `BUG-OPEN-001`–`BUG-OPEN-005` из `BUGS_LOG.md` учтены: в отчёт включены только места, которых там нет.
> Охваченные папки: всё, что входит в сборку Switch (624 единицы трансляции): `src/Common/`, `src/freelancer/`, `src/Server/`, `src/Content/`, `src/EngBase/`, `src/RendComp/`, `src/Shading/`, `src/flmaterials/`, `src/alchemy/`, `src/Deformable2/`, `src/SoundManager/`, `src/SoundStreamer/`, `src/Thorn/`, `src/IVP/`, `src/DALib/` (3 файла), `src/RPSDL/`, `src/InputSDL/`, `src/compat/`, `src/dacom/`, `src/ReadFile/`, `src/system/`, `src/x86math/`, `src/ximage/`, Lua. Исключены по `AUDIT_INSTRUCTIONS.md`: `src/RP8`, `src/RP9`, `src/FLServer`, `src/Remote*`, `movie`, `zlib`, `rpclocal`, `tests`, `build_switch`, `DATA`, `EXE`.
>
> Метод и глубина покрытия:
> - **Компиляторный анализ всей сборки.** Все 624 единицы трансляции прогнаны через devkitA64 GCC 16.1.0 в режиме только анализа (без генерации объектных файлов, каталог сборки не затронут) с `-O3 -Wall -Wextra`. Получено срабатываний: `-Wstrict-aliasing` 1533, `-Wfloat-conversion` 1028, `-Wmaybe-uninitialized` 56, `-Wuninitialized` 18, ошибок, пропущенных через `-fpermissive`, 18, `-Warray-bounds` 11, `-Wformat` 13, `-Wtype-limits` 4, `-Wreturn-type` 0. Классы `uninitialized`, `fpermissive`, `array-bounds`, `format`, `type-limits` разобраны чтением кода по каждому срабатыванию.
> - **Целевой поиск по всей области, каждое срабатывание проверено чтением кода:** `malloc`/`calloc`/`operator new` с константой-размером; приведение указателя к `unsigned`/`int` и обратно; `memcpy(..., sizeof(указатель))`; `swprintf`/`_swprintf`/`_snwprintf` с `%s`/`%S`; `printf`-семейство с неконстантной строкой формата; `pop_front`/`erase(begin())`/`front()` без проверки на пустоту; функции с `return;` при непустом типе результата.
> - **Прочитано целиком:** `src/compat/fl_win32_file.cpp`, `fl_win32_sync.cpp`, `fl_vfs.cpp`, `dsound_sdl.cpp`, `fl_pe_resources.cpp`, `src/RPSDL/TexDecode.cpp`, `src/freelancer/main_port.cpp` (часть под `__SWITCH__`), `src/IVP/ivp_utility/ivp_hash.cpp`, `src/DALib/md5hash.cpp`; выборочно — `fl_compat.cpp`, `windows.h`, `SoundManager.cpp`.
> - **Не покрыто или покрыто частично:** перечислено в разделе «Не проверено до конца».
> - Код в ветках `#ifndef FL_PORT` / `#else` от `#ifdef FL_PORT` / `_M_IX86` отфильтрован.
> - Ни одна находка не проверена на консоли: все выводы получены чтением кода и диагностикой компилятора. Там, где вывод зависит от предположения, это указано в тексте находки.

## Сводка

| Приоритет | Количество | Описание |
|-----------|------------|----------|
| P0        | 3          | Краши, переполнение буфера, порча памяти/указателей |
| P1        | 3          | Сломанная логика, текст, звук |
| P2        | 22         | Потенциальные баги, гонки, хрупкий код |

Главное:
- **Порча кучи сервера (AUD-037).** Каждый узел списка RDL выделяется размером 12 байт, пишется 24. Срабатывает на любом сообщении чата/новостей сервера, то есть и в одиночной игре.
- **Порча кучи и обрезанные указатели в физике IVP (AUD-038, AUD-039).** Таблица корзин хэша выделяется из расчёта 4 байта на указатель; хэш рёбер хранит указатели в `unsigned`. Путь достижим из построения фантомов и выпуклых оболочек (`common_phantom.cpp:269`, `common_physys.cpp:476`).
- **Обрезанный текст интерфейса (AUD-041).** `%s` в широких форматах newlib трактует как `char*`. В ресурсах игры 158 вхождений широкого `%s`; на экране вместо подстановки — первый символ или мусор.
- **Перепутанные каналы 3D-звука (AUD-042).** Правый вектор слушателя вычисляется с обратным знаком относительно retail-пути.

Связь с открытыми багами из `BUGS_LOG.md`: прямой причины ни для одного `BUG-OPEN` не найдено. AUD-037–AUD-039 портят кучу и потому могут проявляться произвольно, в том числе как «случайные» краши и артефакты; после их исправления открытые баги стоит перепроверить.

---

## [P0] Краши и порча памяти

### AUD-037 — `src/Server/server_classes.cpp:628` (`Server_RdlAppend`)
- **Класс бага:** `LP64-buffer-size`
- **Код:**
  ```cpp
  void** Entry = static_cast<void**>(malloc(0xC));
  Entry[0] = Sentinel;   // next
  Entry[1] = Tail;       // prev
  Entry[2] = Copy;
  ```
- **Проблема:** `0xC` — x86-размер узла из трёх указателей (`FRdlListNode`, `src/include/common_text.h:1136`). На LP64 узел занимает 24 байта, запись `Entry[1]` и `Entry[2]` выходит за блок на 12 байт и затирает служебные данные кучи и соседний блок. Функцию вызывают `server_classes.cpp:667–689` и `server_chat.cpp:424–703` — формирование заголовков, эха и перенаправлений сообщений чата, то есть обычный игровой путь. Ветки `#ifdef FL_PORT` у этой строки нет.
- **Рекомендуемый фикс:** `malloc(sizeof(FRdlListNode))` и запись через поля `Next`/`Prev`/`Node`.

---

### AUD-038 — `src/IVP/ivp_utility/ivp_hash.cpp:97` (`IVP_Hash::IVP_Hash`)
- **Класс бага:** `LP64-buffer-size`
- **Код:**
  ```cpp
  Buckets = (IVP_Hash_Elem**)calloc(4, (size_t)Size); // 06356a5a FUN_06343f80
  ```
- **Проблема:** выделяется `4 * Size` байт, а массив индексируется как `IVP_Hash_Elem*` по `Hash % BucketCount` (строки 132, 163–164), то есть требуется `8 * Size`. Любая корзина из верхней половины диапазона читается и пишется за пределами блока: `Find` разыменовывает мусор как узел, `Add` пишет указатель в чужую память. Затронуты все экземпляры: `ivp_compact_ledge_gen.cpp:137`, `ivp_surface_builder_pointsoup.cpp:215`, `ivp_object_polygon_tetra.cpp:1001`, `ivp_surface_builder_polygon_convex.cpp:154`. Комментарий над конструктором («allocated byte total 4*BucketCount either way») описывает retail и на LP64 неверен.
- **Рекомендуемый фикс:** `calloc((size_t)Size, sizeof(IVP_Hash_Elem*))`.

---

### AUD-039 — `src/IVP/ivp_compact_builder/ivp_object_polygon_tetra.cpp:976` (`IVP_Object_Polygon_Tetra::link_edge`)
- **Класс бага:** `LP64-ptr-trunc`
- **Код:**
  ```cpp
  uintptr_t Key[2];
  ...
  IVP_Tri_Edge* const Found = reinterpret_cast<IVP_Tri_Edge*>(static_cast<uintptr_t>(Hash->Find(Key)));
  if (Found == nullptr)
  {
      Hash->Add(Key, static_cast<unsigned>(reinterpret_cast<uintptr_t>(Edge)));
  ```
- **Проблема:** две ошибки в одном месте.
  1. Значение хэша имеет тип `unsigned` (`ivp_hash.h:42–46`). Указатель на ребро обрезается до 32 бит при записи и расширяется нулями при чтении; далее в `Found->opposite = Edge` разыменовывается адрес без старших 32 бит — доступ к неотображённой памяти.
  2. Хэш создаётся с длиной ключа 8 (`new IVP_Hash((Templ->n_points - 2) * 6, 8, 0)`, строка 1001), а ключ — два указателя, 16 байт. Сравнивается только первый указатель (меньший из пары), поэтому ребро (A, B) «находит» ребро (A, C) и связывается не с той противоположной гранью.
  Путь достижим: `make_triangles` ← `init_surface_manager_polygon` ← `convert_template_to_ledge` ← `convert_pointsoup_to_compact_ledge`, который вызывают `src/Common/common_phantom.cpp:269` и `src/Common/common_physys.cpp:476`.
- **Рекомендуемый фикс:** длину ключа задавать как `2 * sizeof(void*)`; значение хранить как `uintptr_t` (расширить тип `Value` в `IVP_Hash_Elem`, `Find`, `Add`, `DefaultValue`) либо хранить в хэше индекс ребра в отдельном векторе.

---

## [P1] Сломанная логика, графика и звук

### AUD-040 — `src/freelancer/Client/space_scene_obj_draw.cpp:2361` (`GameobjSubmitDrawRetail`)
- **Класс бага:** прочее (возврат без значения)
- **Код:**
  ```cpp
  #ifdef FL_PORT
          if (StarSysGetActiveSystemId() == Universe::get_system_id("FP7_system"))
              return;
  #endif
  ```
- **Проблема:** функция объявлена как `unsigned* GameobjSubmitDrawRetail(...)` (строка 2320). `return;` без значения — ошибка C++, которую пропускает `-fpermissive` (`CMakeLists.txt:34`). В системе `FP7_system` функция возвращает содержимое регистра `x0`, оставшееся от предыдущего вызова; результат передаётся наружу через `client_gameobj.cpp:478`. Формально это неопределённое поведение, и при `-O3` компилятор вправе выбросить ветку целиком.
- **Рекомендуемый фикс:** `return OutLod;` (как на остальных выходах функции).

---

### AUD-041 — `src/compat/windows.h:1169`, `:974`, `:1375` (`_swprintf`, `_vswprintf`, `_snwprintf`) и вызовы с `%s`
- **Класс бага:** `utf16-wchar`
- **Код:**
  ```cpp
  swprintf(Text, 0x100, L"%s %d/%d", Name, UsedCount, CapacityCount);   // cargo_bar_control.cpp:471
  swprintf(Text, 0x80, L"(%d) %s", PickedCount, Name);                   // hud_target.cpp:1850
  _swprintf(Welcome, Format, BaseName, Title);                           // nn_dealer.cpp:348, Format из ресурсов
  ```
- **Проблема:** в MSVC `%s` в широких функциях означает `wchar_t*`, в newlib (стандарт C) — `char*`. Слой совместимости формат не переписывает. Широкая строка читается как узкая: для латиницы вывод обрывается после первого символа (второй байт UTF-32 равен нулю), для кириллицы получается мусор. Места:
  - форматы в коде (подтверждено): `cargo_bar_control.cpp:471`, `hud_target.cpp:1850`, `hud_cruise_progress.cpp:181`, `:196`, `server_classes.cpp:4869` (`L"%s", FormattedMsg`);
  - форматы из ресурсов или от вызывающего кода (проявится там, где в строке формата стоит `%s`; по каждому идентификатору ресурса не сверялось): `nn_dealer.cpp:348`, `nn_modal.cpp:242`, `:292`, `:302`, `:331`, `nn_help.cpp:420`, `nn_navmap_panels.cpp:336`, `:349`, `:405`, `hud_target.cpp:861`, `hud_status_core.cpp:1750`, `server_chat.cpp:418`.
  В ресурсах такие строки есть: `EXE/resources.dll` — 58 вхождений широкого `%s` (например, «система %s .Сектор %s%s», «ВАС ПРИВЕТСТВУЕТ.%s.%s»), `EXE/offerbriberesources.dll` — 100. Корректно (`%ls`) сделано только в `nn_preferences.cpp:2726`, `:3277`.
- **Рекомендуемый фикс:** одна обёртка в `src/compat/`, через которую идут `swprintf`, `_swprintf`, `_snwprintf`, `_vswprintf`, `wsprintfW`: перед вызовом `vswprintf` переписывать в копии формата `%s` → `%ls`, `%S` → `%s`, `%c` → `%lc` (с учётом флагов и ширины). Правка по местам вызова не годится: часть форматов приходит из ресурсов.

---

### AUD-042 — `src/compat/dsound_sdl.cpp:573` (`FDirectSoundBuffer::MixInto`)
- **Класс бага:** прочее (система координат)
- **Код:**
  ```cpp
  // Right-handed listener right vector: cross(vOrientFront, vOrientTop)
  float rX = listener.vOrientFront.y * listener.vOrientTop.z - listener.vOrientFront.z * listener.vOrientTop.y;
  ```
- **Проблема:** `SoundManager` передаёт в DirectSound левостороннюю систему: `Flags(0x113)` содержит бит `0x10` (`SoundManager.cpp:1399`), ключа `rightHandedCoordinates` в `EXE/DACOM.INI` нет, поэтому `CoordScale = -1` (`:3429–3434`) и ось Z в `SetOrientation` инвертируется (`:1735–1750`). Для левосторонней системы правый вектор — `Top × Front`; именно так считает retail-ветка программного панорамирования (`SoundManager.cpp:2428–2436`, «listener right = Up x Front»). В слое совместимости порядок обратный, значит `pan3d` получает противоположный знак и источник справа звучит слева. Через этот путь идут все 3D-буферы (`G_Ds3dCreateFlags = 0x00040090`, `SoundManager.cpp:58`, `:1212`). Вывод получен сопоставлением двух формул; на слух не проверялся.
- **Рекомендуемый фикс:** считать `cross(vOrientTop, vOrientFront)` и исправить комментарий; проверить на источнике с известным положением (например, причаливание к станции сбоку).

---

## [P2] Потенциальные баги и предупреждения

### AUD-043 — `src/DALib/md5hash.cpp:14` (`RotateLeft`, `MD5Hash`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  inline unsigned long RotateLeft(unsigned long Value, unsigned long Bits)
  {
      return (Value << Bits) | (Value >> (32 - Bits));
  }
  ```
- **Проблема:** слова состояния и буфера — `unsigned long` (8 байт), маски до 32 бит нет. Сдвиг вправо заносит в младшие 32 бита разряды, накопленные выше 31-го, поэтому результат отличается от стандартного MD5 и от retail. Дополнительно: `sprintf("%08x-...")` (строка 225) и `sscanf("%x-...")` (строка 232) работают с `unsigned long` через 32-битные спецификаторы — `sscanf` заполняет только младшие половины слов. Используется в `src/Common/common_playeraccount.cpp:54`, `:162–163` (идентификатор учётной записи). В одиночной игре значение ни с чем внешним не сверяется, поэтому приоритет P2.
- **Рекомендуемый фикс:** заменить тип слов на `uint32_t` (состояние, счётчик, `Encode`/`Decode`, `RotateLeft`).

---

### AUD-044 — `src/IVP/ivp_compact_builder/ivp_object_polygon_tetra.cpp:1160` (`IVP_Object_Polygon_Tetra::add_edge_to_hash`)
- **Класс бага:** `LP64-ptr-trunc`
- **Код:**
  ```cpp
  if (edge_hash->Find(Key) == 0)
  {
      edge_hash->Add(Key, static_cast<unsigned>(reinterpret_cast<uintptr_t>(Edge)));
  }
  ```
- **Проблема:** та же пара ошибок, что в AUD-039: ключ из двух указателей при длине ключа 8 (`new IVP_Hash(0x1f4, 8, 0)`, `ivp_surface_builder_polygon_convex.cpp:154`) и обрезанное значение. Значение здесь проверяется только на ноль, поэтому краха нет, но рёбра с общей младшей точкой считаются дубликатами и в хэш не попадают; указатель с нулевыми младшими 32 битами будет принят за «отсутствует».
- **Рекомендуемый фикс:** тот же, что для AUD-039.

---

### AUD-045 — `src/IVP/ivp_compact_builder/ivp_surface_builder_pointsoup.cpp:770`, `:829`, `:835`
- **Класс бага:** `LP64-ptr-trunc`
- **Код:**
  ```cpp
  PointHash.Add(Point, reinterpret_cast<unsigned>(Point));
  TriangleHash.Add(TriangleKey, reinterpret_cast<unsigned>(Triangle));
  ```
- **Проблема:** `reinterpret_cast` указателя в `unsigned` — ошибка C++ («loses precision»), собирается только из-за `-fpermissive`. Значения дальше сравниваются с нулём, поэтому краха нет; ложное «не найдено» возможно только при нулевых младших 32 битах адреса.
- **Рекомендуемый фикс:** хранить `1` (нужен только признак наличия) либо перейти на `uintptr_t` вместе с AUD-039.

---

### AUD-046 — `switch.cmake:42`, `CMakeLists.txt:34` (флаги сборки)
- **Класс бага:** прочее (оптимизация декомпилированного кода)
- **Код:**
  ```cmake
  set(SWITCH_CFLAGS "-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -ftls-model=local-exec -fPIE -O3 -ffunction-sections -fdata-sections")
  ```
- **Проблема:** код, восстановленный из x86-бинарника, массово читает память через указатели несовместимых типов: компилятор выдаёт 1533 предупреждения `-Wstrict-aliasing`. При `-O3` без `-fno-strict-aliasing` оптимизатор вправе переставлять и выбрасывать такие чтения и записи. Retail собирался MSVC, где правил строгого алиасинга нет, а `char` знаковый и переполнение `int` фактически циклическое. На AArch64 `char` по умолчанию беззнаковый. Флагов `-fno-strict-aliasing`, `-fwrapv`, `-fsigned-char`, `-fno-delete-null-pointer-checks` в сборке нет. Конкретного места, где это уже сломало логику, не установлено — находка о классе риска.
- **Рекомендуемый фикс:** добавить `-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks`; по `-fsigned-char` сначала проверить код, который уже адаптирован под беззнаковый `char`. Сравнить поведение открытых визуальных багов до и после.

---

### AUD-047 — `src/compat/fl_win32_sync.cpp:97–117` (`FlCompatTryCloseSyncHandle`) и `:75–80` (`PthreadEntry`)
- **Класс бага:** прочее (гонка, use-after-free)
- **Код:**
  ```cpp
  {
      std::lock_guard<std::mutex> lock(obj->mtx);
      obj->signaled = true;
  }
  obj->cv.notify_all();
  ```
- **Проблема:** завершающийся поток снимает мьютекс и только потом вызывает `obj->cv.notify_all()`. Если в этот промежуток другой поток выполняет `CloseHandle`, он видит `signaled == true` и делает `delete obj` (строка 116) — `notify_all` выполняется на освобождённом объекте. Та же проблема у `WaitForSingleObject` (строки 151–167): указатель `obj` удерживается без счётчика ссылок, параллельный `CloseHandle` события удаляет объект, на мьютексе которого ждёт поток. Если поток ещё работает в момент `CloseHandle`, объект намеренно не освобождается — утечка на каждый такой поток.
- **Рекомендуемый фикс:** хранить объекты в таблице как `std::shared_ptr<SyncObject>`; поток и ожидающие держат свою копию. Минимальный вариант — вызывать `notify_all` под мьютексом.

---

### AUD-048 — `src/compat/fl_win32_sync.cpp:201–208` (`WaitForMultipleObjects`)
- **Класс бага:** прочее (потерянное пробуждение)
- **Код:**
  ```cpp
  std::unique_lock<std::mutex> wlock(WaitAnyMutex());
  if (infinite) {
      WaitAnyCv().wait_for(wlock, std::chrono::milliseconds(50));
  } else {
      ...
      WaitAnyCv().wait_until(wlock, deadline);
  ```
- **Проблема:** состояние объектов проверяется под их собственными мьютексами, а ожидание идёт на отдельном `WaitAnyMutex`, который сигнализирующая сторона не берёт. Сигнал, пришедший между проверкой и `wait`, теряется. При бесконечном ожидании это даёт задержку до 50 мс на каждое событие (так ждёт поток звука, `SoundManager.cpp:961`), при конечном — поток может проспать до истечения срока и вернуть `WAIT_TIMEOUT`, хотя объект был сигнализирован.
- **Рекомендуемый фикс:** в `SetEvent` и в завершении потока брать `WaitAnyMutex` перед `WaitAnyCv().notify_all()`, а в `WaitForMultipleObjects` проверять объекты, удерживая `WaitAnyMutex`.

---

### AUD-049 — `src/compat/fl_win32_sync.cpp:213` (`CreateThread`)
- **Класс бага:** прочее (неполная эмуляция)
- **Код:**
  ```cpp
  HANDLE CreateThread(void*, size_t dwStackSize, LPTHREAD_START_ROUTINE lpStartAddress,
                      LPVOID lpParameter, DWORD, LPDWORD lpThreadId) {
  ```
- **Проблема:** параметр флагов не читается, `CREATE_SUSPENDED` игнорируется: поток стартует сразу. Единственный найденный вызов с этим флагом — `src/DALib/CGunWrapper.cpp:165` — в сборку Switch не входит, поэтому сейчас дефект не проявляется. Кроме того, `obj->hasPthread = true` выставляется после `pthread_create` (строка 233): если поток завершится и его хэндл закроют раньше, `CloseHandle` пойдёт по ветке `std::thread`.
- **Рекомендуемый фикс:** реализовать `CREATE_SUSPENDED` через стартовый семафор и `ResumeThread`; `hasPthread` выставлять до запуска потока.

---

### AUD-050 — `src/compat/dsound_sdl.cpp:308` (`FDirectSoundBuffer::Lock`) и `:377` (`Unlock`)
- **Класс бага:** прочее (владение мьютексом)
- **Код:**
  ```cpp
  owner_->Mutex().lock();
  ...
  return DS_OK;          // мьютекс остаётся захваченным до Unlock
  ```
- **Проблема:** общий мьютекс устройства захватывается в `Lock` и освобождается в `Unlock`. Пока буфер «залочен», аудиоколбэк SDL стоит, что даёт пропуски звука при долгой подготовке данных. `Unlock` без парного `Lock`, повторный `Unlock` или `Unlock` из другого потока — неопределённое поведение `std::recursive_mutex`. Если вызывающий код при ошибке не вызывает `Unlock`, микшер останавливается навсегда.
- **Рекомендуемый фикс:** в `Lock` отдавать указатели на промежуточный буфер и копировать данные в `data_` под мьютексом в `Unlock`; либо хранить флаг «залочено» и игнорировать непарные `Unlock`.

---

### AUD-051 — `src/compat/dsound_sdl.cpp:703` (`FDirectSound::~FDirectSound`), `:236–239`, `:723–725`
- **Класс бага:** прочее (время жизни объектов)
- **Код:**
  ```cpp
  FDirectSound::~FDirectSound() {
  #ifdef RPSDL_HAVE_SDL2
      if (audioDevice_ != 0) {
          SDL_CloseAudioDevice(audioDevice_);
  ```
- **Проблема:** деструктор устройства не отвязывает живые буферы. Буфер, освобождённый после устройства, обращается к `owner_` (снятие регистрации, `Mutex()`), который уже удалён. Счётчики `refCount_` (строки 119, 167) — обычный `ULONG`, а `AddRef`/`Release` вызываются и из игрового потока, и из потока звука. Проявляется при выходе из игры и при пересоздании устройства.
- **Рекомендуемый фикс:** в деструкторе обнулять `owner_` у зарегистрированных буферов и проверять его в методах буфера; `refCount_` сделать `std::atomic<ULONG>`.

---

### AUD-052 — `src/RPSDL/TexDecode.cpp:396` (`DecodeImageFromMemory`)
- **Класс бага:** прочее (чтение за границей буфера)
- **Код:**
  ```cpp
  return ConvertPixelsToRgba8(info.Format, info.Width, info.Height, pitch, bytes + 128, &outImage->rgba);
  ```
- **Проблема:** для DDS проверяется только `size >= 128` (`IsDds`, строка 199). Размер пиксельных данных (`Width`, `Height` из заголовка) с `size` не сверяется, и в `ConvertPixelsToRgba8` размер буфера не передаётся. Обрезанный или повреждённый файл (типично для модов и неполного копирования на SD-карту) приводит к чтению за пределами буфера. Ветка TGA проверки имеет (`offset + need > size`, строка 297).
- **Рекомендуемый фикс:** вычислять требуемый размер по формату и размерам и возвращать `false`, если `128 + need > size`; то же при умножении `Width * Height` проверять на переполнение.

---

### AUD-053 — `src/RPSDL/TexDecode.cpp:351–355` (`DecodeTga`)
- **Класс бага:** прочее (формат данных)
- **Код:**
  ```cpp
  } else {
      dst[0] = src[0];
      dst[1] = src[0];
      dst[2] = src[0];
      dst[3] = 255;
  ```
- **Проблема:** типы 1 и 9 (изображение с палитрой) принимаются (`InspectTga`, строки 246–247), таблица цветов пропускается (строки 285–287), а 8-битные индексы выводятся как оттенки серого. Текстура с палитрой отобразится серой. Есть ли такие TGA в данных игры, не проверялось.
- **Рекомендуемый фикс:** для `colorMapType == 1` читать палитру и раскрывать индексы; либо отклонять такие файлы с сообщением в лог.

---

### AUD-054 — `src/freelancer/Client/nav_bar.cpp:1061`, `:1066` (`NavBar::AddButton`)
- **Класс бага:** прочее (пустой контейнер, класс `BUG-011`)
- **Код:**
  ```cpp
  ControlName = ButtonControlNames.front();
  ButtonControlNames.pop_front();
  ```
- **Проблема:** в очереди по 9 имён (`Rebuild`, строки 939–944). Десятая кнопка одного вида вызовет `front()`/`pop_front()` на пустом `std::list`: в libstdc++ это чтение узла-заглушки как строки и порча счётчика размера, в MSVC retail поведение было иным. На штатных данных (до 9 кнопок) не проявляется.
- **Рекомендуемый фикс:** проверка `empty()` с выходом из функции.

---

### AUD-055 — строка данных в роли формата: `src/Server/server_classes.cpp:3594`, `src/Server/server_pub.cpp:1847`, `src/Server/server_savefile.cpp:300`, `src/Server/server_guided.cpp:175`, `src/Content/MissionSave.cpp:155`, `src/Thorn/ThornScene.cpp:8788`
- **Класс бага:** прочее (форматная строка)
- **Код:**
  ```cpp
  fprintf(Out, Player.weapon_group_name.c_str());       // server_pub.cpp:1847
  std::sprintf(Parms.Name, PhySys::GetCollisionGroup(Object));   // server_guided.cpp:175
  ```
- **Проблема:** повторяет retail, но строка приходит из данных (имя группы оружия, шаблон сохранения, строка миссии, токен Thorn). Символ `%` в данных заставит функцию читать несуществующие аргументы; на x86 это были значения со стека, на AArch64 — содержимое регистров `x1`–`x7`, при `%s`/`%n` возможен крах или запись в память. Наиболее близко к пользовательскому вводу — сохранение (`server_pub.cpp:1847`, `server_classes.cpp:3594`).
- **Рекомендуемый фикс:** `fputs(Text, File)` / `fprintf(File, "%s", Text)` / `strcpy` с ограничением длины.

---

### AUD-056 — `src/Server/server_savegame.cpp:788`
- **Класс бага:** `utf16-wchar`
- **Код:**
  ```cpp
  swprintf(Description, 0x200, L"%S %S", Date, Time);
  ```
- **Проблема:** `Date` и `Time` — узкие строки из `_strdate`/`_strtime`. В MSVC `%S` в широкой функции означает узкую строку, в newlib — широкую (`%ls`). Девятибайтовый буфер читается как `wchar_t[]` с выходом за его границу; описание сохранения получается мусорным. Ветка относится к сетевому сохранению.
- **Рекомендуемый фикс:** `L"%s %s"` (в newlib это узкие строки) либо общая обёртка из AUD-041.

---

### AUD-057 — `src/compat/windows.h:976`, `:1173` (`_vswprintf`, `_swprintf`), `:1154` (`_ltow`)
- **Класс бага:** `LP64-buffer-size` (жёсткая граница)
- **Код:**
  ```cpp
  int r = std::vswprintf(buffer, 1024, format, args);
  ```
- **Проблема:** граница 1024 символа не связана с размером буфера вызывающего. Буферы меньше 1024 (`wchar_t Welcome[...]`, `Sector[0x100]` и т. п.) не защищены, а при результате длиннее 1024 функция возвращает −1 и оставляет неполную строку, тогда как MSVC записал бы её целиком. `_ltow` ограничен 32 символами и обрабатывает только основания 10 и 16 (текущие вызовы — `nn_load_save.cpp:790`, `nn_news.cpp:634` — используют 10).
- **Рекомендуемый фикс:** там, где размер буфера известен, перейти на вызовы с явным размером; в `_ltow` добавить общий перевод по основанию.

---

### AUD-058 — `src/compat/fl_compat.cpp:379` (`SearchPathA`)
- **Класс бага:** прочее (регистр имён файлов)
- **Код:**
  ```cpp
  candidate = std::string(lpPath) + "/" + lpFileName;
  ```
- **Проблема:** существование файла проверяется обычным `stat` без регистронезависимого разрешения пути, которое есть в `fl_vfs.cpp`. Вызов из `dacom.cpp:1316` не найдёт файл, если регистр имени в INI и на SD-карте различается. На FAT32/exFAT карты Switch поиск регистронезависим, поэтому дефект проявится только на файловой системе с учётом регистра (сборка под Linux, romfs).
- **Рекомендуемый фикс:** пропускать путь через ту же функцию разрешения, что использует `CreateFileA`.

---

### AUD-059 — чтение неинициализированных полей: `src/EngBase/EngBase.cpp:2582`, `src/freelancer/Client/win3d.cpp:367`, `src/IVP/ivp_collision/ivp_mindist_limiter.cpp:811`, `src/Content/SystemInfo.cpp:2307`
- **Класс бага:** `uninit-default`
- **Код:**
  ```cpp
  This->PlayFlags &= 0xFFFFFFF8u;                                    // EngBase.cpp:2582
  Flags = static_cast<unsigned char>((Flags & 0xf8) | kWin3DPickable); // win3d.cpp:367
  std::memcpy(&PackedState, &Owner->StateProcessed, sizeof(PackedState)); // ivp_mindist_limiter.cpp:811
  ```
- **Проблема:** конструкторы повторяют retail: сбрасывают младшие биты поля, которое до этого ни разу не записано, так что старшие биты остаются мусором из памяти. В retail аллокатор часто возвращал предсказуемое содержимое; на Switch содержимое другое. Последствия зависят от того, читаются ли старшие биты. В `SystemInfo.cpp:2307` `Vector NearestPosition` остаётся неинициализированным, если все расстояния — NaN.
- **Рекомендуемый фикс:** под `FL_PORT` обнулять поле перед маскированием (`PlayFlags = 0`, `Flags = kWin3DPickable`, `PackedState = 0`), `NearestPosition` инициализировать нулями.

---

### AUD-060 — `src/freelancer/Client/cli_projectile_fx.cpp:457`
- **Класс бага:** прочее (разыменование фиксированного адреса)
- **Код:**
  ```cpp
  else if (Companion[3] != nullptr)
      InstIndex = *reinterpret_cast<long volatile*>(static_cast<uintptr_t>(0x40));
  ```
- **Проблема:** чтение по абсолютному адресу `0x40` воспроизводит retail-разыменование нулевого указателя со смещением. На Switch это гарантированный `Data Abort`, если ветка достижима. Условия достижимости (`Particle == nullptr`, `Sound == nullptr`, `Companion[3] != nullptr`) по коду не исключены.
- **Рекомендуемый фикс:** под `FL_PORT` присваивать `InstIndex` безопасное значение (−1) и писать предупреждение в лог.

---

### AUD-061 — `src/Thorn/ThornScene.cpp:6939`
- **Класс бага:** прочее (доступ за пределы поля)
- **Код:**
  ```cpp
  std::memcpy(&Word, reinterpret_cast<const unsigned char*>(&SnapIn->Fovh) +
                     Field * sizeof(Word), sizeof(Word));
  ```
- **Проблема:** соседние поля `float` адресуются как массив от адреса первого поля. Раскладка на LP64 совпадает (поля одного типа подряд), но формально это выход за объект `Fovh`; при `-O3` компилятор вправе считать, что запись через `&Snap.Fovh + N` не меняет другие поля (`-Warray-bounds`).
- **Рекомендуемый фикс:** объявить поля массивом `float Fields[N]` с именованными индексами либо копировать через `offsetof` от начала структуры.

---

### AUD-062 — `src/Common/common_csolar.cpp:136`, `:195`, `:467`
- **Класс бага:** `LP64-ulong-4b` (мёртвое сравнение)
- **Код:**
  ```cpp
  if (GateAnim.Index == -1 || GateAnim.Index == static_cast<long>(0xFFFFFFFFu))
  ```
- **Проблема:** `Index` имеет тип `int`; `static_cast<long>(0xFFFFFFFFu)` на LP64 равно 4294967295 и никогда не совпадает с `int`. Вторая часть условия мертва. Сейчас безвредно, потому что первая часть (`== -1`) покрывает тот же случай; при смене типа поля на `long` сравнение начнёт вести себя иначе.
- **Рекомендуемый фикс:** убрать вторую часть условия.

---

### AUD-063 — `src/freelancer/Client/nn_group_control.cpp:402–408`
- **Класс бага:** прочее (разыменование нулевого указателя)
- **Код:**
  ```cpp
  FClientGameobj* const ShipGo = (Self->ManagerKind == 1) ? Self : nullptr;
  CObject* const Obj = const_cast<CObject*>(ShipGo->cobject());
  ...
  Ship->set_target(static_cast<IObjRW*>(Trader));
  ```
- **Проблема:** `ShipGo` может быть `nullptr` и сразу разыменовывается; `Ship` может быть `nullptr` и используется в `set_target`. Повторяет retail («null otherwise, used anyway»). Без `-fno-delete-null-pointer-checks` компилятор вправе выбросить сами проверки. Ветка — принятие обмена в сетевой игре.
- **Рекомендуемый фикс:** под `FL_PORT` выходить из ветки при `ShipGo == nullptr` или `Ship == nullptr`.

---

### AUD-064 — несовпадения спецификаторов в логах: `src/alchemy/alchemy_common.cpp:1568`, `:1577`, `src/EngBase/EngBase.cpp:3756`
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  _snprintf(Message, sizeof(Message), kMsgMaxVerticesExceeded, VertCount,
            G_DrawMaxVertices);
  ```
- **Проблема:** по диагностике `-Wformat` в `%d` передаётся `unsigned long` (8 байт). На AArch64 аргумент лежит в 64-битном регистре и читается его младшая половина, поэтому значение печатается верно, пока оно меньше 2³¹. Влияет только на текст сообщений.
- **Рекомендуемый фикс:** `%lu` либо приведение аргумента к `unsigned`.

---

## Проверено и признано корректным

Чтобы не перепроверять повторно:
- Типы слоя совместимости: `DWORD`/`LONG`/`ULONG` — 32 бита, `WPARAM`/`LPARAM` — размер указателя (`src/compat/windows.h:62–105`, `:425–431`); буферы `_strtime`/`_strdate` (9 байт, `:981–996`) достаточны.
- `src/compat/fl_win32_file.cpp` (таблица хэндлов, 64-битные смещения, отображение файла через `malloc` + чтение, `pread`/`pwrite` под мьютексом файла), `fl_vfs.cpp`, `fl_pe_resources.cpp` (разбор PE с проверкой границ) — дефектов не найдено.
- `src/freelancer/main_port.cpp` (часть под `__SWITCH__`): перенаправление лога, обработчик исключений, хук режима док/портатив — дефектов не найдено.
- `FindTextureByCrc` (`TextureLibrary.cpp:1728`, CRC по смещению `sizeof(void*)`) согласован со всеми вызывающими: `MaterialImpl.cpp:2984`, `:3795`, `:3855`, `Material.cpp:2838`, `FLAppearance.cpp:974`, `TextureLibrary.cpp:1879`, `alchemy_genericfx.cpp:476`, `texture_shapes.cpp:107`, `:428`, `:496`, `swapped_material.cpp:24`.
- Вызовы `PickGpuFormat` используют `unsigned long` согласованно; смещения сегментов молнии в `cli_nebula.cpp` под `FL_PORT` пересчитаны; `TriMesh.cpp:2076`.
- Ложные срабатывания `-Wuninitialized`/`-Wmaybe-uninitialized`: `engine_light.cpp:898` (`Dist` — параметр), `input_manager.cpp:837` (защищено возвращаемым значением), `TextureLibrary.cpp:1278`, `:1450`.
- `pop_front`/`erase(begin())` с проверкой на пустоту: `common_textrender.cpp:138–144`, `:237–246`, `nn_messaging.cpp:147–163`, `GotoGuides.cpp:255`, `:306`, `SpacePaths.cpp:849–862`, `font_atlas.cpp:221–232`, `RandomMissionTriggers.cpp:322–372`, `common_csolar.cpp:186–201`, `nn_group_control.cpp:413`, `:427`.
- Размеры из x86 в ветках `#else` от `FL_PORT`: `ivp_surface_builder_pointsoup.cpp:731`, `ivp_oo_watcher.cpp:114`, `font_atlas.cpp:159–164`; `common_sysmgr_timertable.cpp:151`.
- Преобразования идентификатора проигрывания анимации между `int` и указателем: `common_ceqobj.cpp:1443`, `:1465`, `:1538`, `common_cship.cpp:102`, `:1821`, `:1916`, `:2005`, `:2025`, `common_csolar.cpp:577` — значения не разыменовываются.
- Указатель → 32 бита только как вход хэш-функции: `ivp_cluster_manager.cpp:30`, `ivp_ov_element.cpp:229–231`, `:1424–1426`, `:1483`, `ivp_vhash.cpp:440`, `:496`, `:579`, `:617`, `lstring.c:174`, `ltable.c:34–46`. Хэши `ivp_compact_ledge_gen.cpp:137` и `ivp_surface_builder_pointsoup.cpp:215` хранят индексы и флаги, а не указатели (их затрагивает только AUD-038).
- Срабатывания `-Waddress` в `common_dockbehavior.cpp`, `space_camera_*.cpp`, `common_behaviormanager.cpp`, `common_launchbehavior.cpp`; места `ReadFile.cpp:2744`, `EngBase.cpp:7288`, `common_lootbehavior.cpp:394`, `system.cpp:593`, `particle_effect.cpp:160`, `win3d_renderables.cpp:378–389`, `Deformable2.cpp:1251`, `:1277`.
- Функций без возвращаемого значения, кроме AUD-040, нет (`-Wreturn-type` — 0 срабатываний).
- `src/DALib/CDPClient.cpp:278` (`L"x-directplay:/hostname=%s"`) и `CGunWrapper.cpp` в сборку Switch не входят.

## Не проверено до конца

Подозрительные места и области, которые не удалось подтвердить или опровергнуть; находками не считаются:
- `src/InputSDL/*`, `src/SoundStreamer/*`, `src/RPSDL/RPSDL.cpp` (в этом проходе), заглушки GDI в `src/compat/fl_compat.cpp:580–1060` — прочитаны только по срабатываниям поиска.
- Контейнеры STL на уровне файла и порядок статической инициализации (`static-init`): `src/Content/*`, `src/Server/*`, `font_atlas.cpp:45`, `nn_montage_draw.cpp:24`, `nn_navmap.cpp:51`, `mission_created_solars.cpp:15` — обращения из других статических конструкторов не прослежены.
- Зависимость от знака `char` (на AArch64 он беззнаковый): `ReadFile.cpp:142`, `:215–227`, `common_textfile.cpp:498`, `common_id.cpp:108`, `MaterialImpl.cpp:531`, `common_misc.cpp:960`, `common_ini.cpp:265`.
- Оставшиеся срабатывания неинициализированных переменных: `image.cpp:141`, `Thorn/ParamCurve.cpp:954`, `Thorn/SplinePath.cpp:1891–1906`, `Deformable2.cpp:4412`, `common_phyarch.cpp:76–77`, `graph_library.cpp:117`, `font_imp.h:45`, `ivp_ray_solver.cpp:256`, `menu_sound_arch.cpp:1947`.
- Классы предупреждений без разбора: `-Wstringop-truncation` (24), `-Wimplicit-fallthrough` (27), `-Wdelete-non-virtual-dtor` (50), 1533 места `-Wstrict-aliasing` по отдельности, `-Wfloat-conversion` (1028).
- Не искались системно: сдвиги на переменную величину ≥ 32, битовые поля в структурах файлов и пакетов, вызовы по сырому индексу виртуальной таблицы, `0` вместо указателя в функциях с переменным числом аргументов.
- Перешло из `LP64_AUDIT.md`: `Shading/Material.cpp:718–741`, `common_behavior.cpp:46`, `client_ime_focus.cpp:163`, `cli_nebula.cpp:1617`, `nn_navmap_draw.cpp:214–215`. Дополнительно: `cli_nebula.cpp:3735` (`Shape` остаётся нулевым, если в строках 2928–2937 не совпал ни один вес; повторяет retail).
- Около 300 обращений `front()`/`back()` к контейнерам, которые могут быть пустыми, по отдельности не проверены.
- `GameobjSubmitDrawRetail` (AUD-040): использует ли вызывающий код возвращённый указатель, до конца не прослежено.
- Значения и поведение на консоли не проверялись ни для одной находки.
