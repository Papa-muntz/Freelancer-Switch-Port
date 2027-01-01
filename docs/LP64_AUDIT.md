# LP64 & Switch Audit Report — Freelancer Port

> Режим: READ-ONLY аудит (правки в код не вносились, сборки/тесты/коммиты не запускались).
> Ревизия аудита: `master` @ `8e90494` (v0.5.123).
> **Статус на `v0.5.124`:** все 36 находок (`AUD-001`–`AUD-036`) подтверждены и исправлены; сборка `build_switch/freelancer.nro` проходит без ошибок и без `-Wstringop-overread` предупреждений.
> Охваченные папки: `src/Common/`, `src/freelancer/Client/`, `src/freelancer/main_port.cpp`, `src/Server/`, `src/Content/`, `src/EngBase/`, `src/RendComp/`, `src/Shading/`, `src/flmaterials/`, `src/alchemy/`, `src/Deformable2/`, `src/SoundManager/`, `src/SoundStreamer/`, `src/Thorn/`, `src/ReadFile/`, `src/system/`, `src/dacom/`, `src/DALib/`, `src/x86math/`, `src/RPSDL/`, `src/InputSDL/`, `src/compat/`, `src/include/`.
>
> Метод и глубина покрытия (объём области — около 650 тыс. строк, построчный просмотр невозможен):
> - **Полностью по всей области, каждое срабатывание проверено чтением кода:** `memcpy` с `sizeof` переменной типа `long`/`unsigned long`; сравнения с `0xFFFFFFFF`; `operator new(N)` с константой; приведения указателя к `int`/`unsigned`; арифметика указателей с константными смещениями (`+ 0x..`, `± 4/8`) с учётом препроцессорных веток `FL_PORT`; приведения к `wchar_t*`; file-scope контейнеры.
> - **Прочитано целиком/по существу:** путь отрисовки `src/RPSDL/RPSDL.cpp` (шейдеры, `DrawGl`, состояния, VB/IB), `src/freelancer/Client/nn_navmap_draw.cpp` (зоны, рельеф, trade lanes), `src/freelancer/Client/win3d_immediate.cpp` (стадии текстур, `glEnd`).
> - **Не покрыто или покрыто частично:** непрозрачные байтовые буферы с placement-new, класс `uninit-default` (только попутные находки), `src/compat/dsound_sdl.cpp`, `src/InputSDL/`, `src/Thorn/`, `src/SoundStreamer/`, `src/RPSDL/TexDecode.cpp` — только grep-классы, без чтения логики.
> - Код в ветках `#ifndef FL_PORT` / `#else` от `#ifdef FL_PORT` / `_M_IX86` отфильтрован и в отчёт не включён.

## Сводка

| Приоритет | Количество | Описание |
|-----------|------------|----------|
| P0        | 5          | Краши, переполнение буфера, порча памяти/указателей |
| P1        | 15         | Сломанная логика, графика, звук, ввод |
| P2        | 16         | Потенциальные баги, предупреждения, хрупкий код |

Кандидаты на открытые визуальные баги:
- **Белая вспышка при стрельбе:** AUD-008 (матрица ориентации луча читается со сдвигом), AUD-013 (NaN в кривых FX), AUD-014 (мусор в обратном корне), AUD-018/AUD-019/AUD-020 (операции стадий, альфа-тест и blend в GLES-шейдере).
- **Фиолетовый треугольник на карте брифинга:** AUD-018 (игнорируются операции стадий текстур; примитив без UV красится текселом оставшейся текстуры), AUD-021 (выход из отрисовки trade lanes с неотвязанной текстурой). Однозначной причины не найдено — это кандидаты, нужна проверка на консоли. См. также раздел «Не проверено до конца» (глобальные хэндлы буферов карты).

---

## [P0] Краши и порча памяти

### AUD-001 — `src/flmaterials/MaterialImpl.cpp:3732` (`FMaterialImpl::BindEnvMap`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  IDAComponent* Candidate = Context != nullptr
      ? *(IDAComponent**)((unsigned char*)(Context) + 0x1c)
      : nullptr;
  ```
- **Проблема:** `Context` — это `FMaterialSubmitContext` (`src/include/render/IMaterial.h:89`), девять указателей подряд. `+0x1c` в x86 — поле `ReplacedMaterial` (восьмой указатель). На LP64 оно лежит на `+0x38`, а `+0x1c` попадает в середину `SourceVertices` (`+0x18`): читаются старшие 4 байта `SourceVertices` и младшие 4 байта `Indices`. Получается ненулевой мусорный указатель, по которому сразу вызывается `Candidate->QueryInterface(...)` (строка 3737) — крах при отрисовке любого материала вида `KindEnvMap` (вызов из строки 2535).
- **Рекомендуемый фикс:** `static_cast<const FMaterialSubmitContext*>(Context)->ReplacedMaterial`.

---

### AUD-002 — `src/freelancer/Client/client_cliobj.cpp:3144` (`CliRedefineTwoDwords`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  unsigned* Dst = reinterpret_cast<unsigned*>(reinterpret_cast<char*>(This) + 0x54);
  unsigned const* Src =
      reinterpret_cast<unsigned const*>(reinterpret_cast<char const*>(Donor) + 0x54);
  ```
- **Проблема:** `+0x54` — x86-смещение первого поля наследника (`FCliEQThruster::Particles`, строка 529; `FCliSolar::Id54`). На LP64 база `FCliObj` (строки 278–294: vptr, `LodHead`, два `float`, `CacheString`, `BoundRoot`, `RefCount`, `PendingLoad`, три `FCliVc6Vector` — `Cookie` и три указателя каждый, `client_cliobj.h:35–42`) намного больше `0x54`. Запись двух dword идёт внутрь базовых полей: `+0x54` — старшая половина указателя `MaterialPaths.Capacity`, `+0x58` — начало `ResolvedEntries`. Указатель вектора портится значением донора, а сами поля наследника (`FCliEQThruster::Particles`/`HpParticles`, `FCliSolar::Id54`/`Id58`, строки 395–396) при `Redefine` не копируются. Вызовы: `FCliEQThruster::Redefine` (3167), `FCliSolar::Redefine` (3175).
- **Рекомендуемый фикс:** копировать именованные поля наследника (`Particles`, `HpParticles`; `Id54`, `Id58`) через `static_cast` к конкретному типу, без сырых смещений.

---

### AUD-003 — `src/freelancer/Client/client_cliobj.cpp:3157` (`CliRedefineFirstDword`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  unsigned* Dst = reinterpret_cast<unsigned*>(reinterpret_cast<char*>(This) + 0x54);
  unsigned const* Src =
      reinterpret_cast<unsigned const*>(reinterpret_cast<char const*>(Donor) + 0x54);
  ```
- **Проблема:** то же, что AUD-002, для `FCliRepairDroid::Redefine` (строка 3714) и `FCliShieldGenerator::Redefine` (строка 3810): запись в старшую половину `MaterialPaths.Capacity` базового `FCliObj`, а поле наследника не обновляется.
- **Рекомендуемый фикс:** копировать именованное поле наследника.

---

### AUD-004 — `src/EngBase/EngBase.cpp:4325` (`ChannelArchetypeCollectRange`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  const unsigned long Key = ChannelRelocatedKey(This, (unsigned long)Start);
  std::memcpy(OutKeys + *Count * 2 + 1, &Key, sizeof(Key));
  ```
- **Проблема:** `OutKeys` — `float*` с парами `{время, ключ}` по 4 байта. `sizeof(Key)` на LP64 равен 8, поэтому в 4-байтовый слот пишется 8 байт: затирается время следующей пары, а на последней паре (`*Count == Capacity - 1`) — 4 байта за концом буфера вызывающего.
- **Рекомендуемый фикс:** `uint32_t Key` и `sizeof(uint32_t)` (либо `memcpy(..., 4)`).

---

### AUD-005 — `src/EngBase/EngBase.cpp:4350` (`ChannelArchetypeCollectAt`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  std::memcpy(OutKeys + *Count * 2 + 1, &Key, sizeof(Key));
  ```
- **Проблема:** та же запись 8 байт в 4-байтовый слот `float* OutKeys`, что и в AUD-004; выход за границу буфера на последней паре.
- **Рекомендуемый фикс:** `uint32_t Key`, копировать 4 байта.

---

## [P1] Сломанная логика, графика и звук

### AUD-006 — `src/Server/server_pub.cpp:2261` (`Server_PumpPhantomEvents`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  unsigned int Event[3];
  Event[0] = *Id;                                              // .text:06cffdf7
  Event[1] = static_cast<unsigned int>(reinterpret_cast<uintptr_t>(Ph)); // .text:06cffdf3
  ```
- **Проблема:** отправитель кладёт сообщение как три dword (12 байт) с обрезанным до 32 бит указателем фантома. Получатель (`src/Content/Gcs.cpp:3772`, `FGcsDockHailHandler::HandleMessage`) читает его как `FGcsPhantomTouch` (`src/Content/Gcs.h:1211`: `unsigned Ship; void* Phantom; unsigned System;`), который на LP64 занимает 24 байта: `Phantom` читается с `+8` (это `Event[2]` плюс 4 байта за массивом), `System` — с `+0x10`, то есть за пределами стекового массива. `Phantoms.find(Touch->System)` (строка 3774) получает мусорный ключ, поэтому обработчик приветствия при касании фантома выходит, не найдя систему. То же на строке 2270 (`PhantomExit`).
- **Рекомендуемый фикс:** общий для Server и Content тип сообщения с полем `void* Phantom` полной ширины; заполнять его по именам полей.

---

### AUD-007 — `src/Content/StoryMissions.cpp:62` (`FGenericMission::FGenericMission`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  LoadMissionIni(reinterpret_cast<char const*>(Parms) + 0xc);
  ```
- **Проблема:** путь к INI лежит в `FStoryOnLoadCreateParms::GenericMissionPath` (`src/Content/Story.cpp:41–46`) после `vptr`, `PlayerId` и `StoryEvents`. В x86 это `+0xc`, на LP64 — `+0x18` (vptr 8, `PlayerId` 4 + выравнивание 4, указатель 8). По `+0xc` читается выравнивание и байты указателя `StoryEvents` — в `LoadMissionIni` уходит мусорная строка. Проявляется при загрузке сохранения с `Mission = GenericMission`.
- **Рекомендуемый фикс:** вынести `FStoryOnLoadCreateParms` в общий заголовок и читать `->GenericMissionPath`.

---

### AUD-008 — `src/freelancer/Client/cli_projectile_fx.cpp:112` (`CopyOwnerOrientation`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  float const* Src = reinterpret_cast<float const*>(reinterpret_cast<unsigned char*>(OwnerObj) + 8);
  std::memcpy(Out, Src, sizeof(FMatrix));
  ```
- **Проблема:** в `EngineObject` (`src/include/common_cobject.h:143–144`) после vptr идёт `long EngineInstanceId`, затем `Matrix Orientation`. На LP64 vptr и `long` занимают по 8 байт, матрица начинается с `+0x10`, а на `+8` лежит `EngineInstanceId`. В матрицу попадают 8 байт идентификатора экземпляра и только первые 7 float ориентации со сдвигом на два элемента. Результат используется на строке 572 для ориентации эффекта луча при выстреле — кандидат на причину белой вспышки при стрельбе.
- **Рекомендуемый фикс:** `std::memcpy(Out, &OwnerObj->get_orientation(), sizeof(FMatrix))`.

---

### AUD-009 — `src/freelancer/Client/menu_sound_arch.cpp:1868` (`ArchIdentity`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  return *reinterpret_cast<unsigned const*>(reinterpret_cast<char const*>(Arch) + 4);
  ```
- **Проблема:** в x86 по `+4` лежит `FClientSoundArch::NicknameId` (первое поле после vptr, строка 79). На LP64 vptr занимает 8 байт, и `+4` — это старшая половина vptr, одинаковая для всех объектов. Сравнение на строке 1877 (`ArchIdentity(Arch) == ArchIdentity(Source->Arch)`) всегда истинно: для активного источника любой новый звук считается «тем же архетипом», вместо запуска лишь сдвигается стартовое смещение — новый звук не проигрывается.
- **Рекомендуемый фикс:** виртуальный аксессор идентификатора в `Archetype::ISound` либо чтение `NicknameId`/`FVoiceMsg::Id` по именам.

---

### AUD-010 — `src/freelancer/Client/client_gameobj.cpp:5340` (`WatchedGameobj`)
- **Класс бага:** `LP64-mi-cast`
- **Код:**
  ```cpp
  return reinterpret_cast<IObjRW const*>(reinterpret_cast<unsigned char const*>(Target) - 8);
  ```
- **Проблема:** подобъект `Watchable` находится в `IObjRW` на `sizeof(void*) * 2` (16 на LP64) — так его вычисляют `GameobjWatchListAdd` (строка 5373) и `ObjRwFromWatchable` (`src/include/common_iface.h:613`). Здесь вычитается жёсткая 8, поэтому результат на 8 байт больше настоящего `IObjRW*`. `FindWatchedGameobj` (5346) никогда не находит объект: `GameobjWatchListAdd` добавляет дубликаты при каждом вызове, `GameobjWatchListRemove` ничего не удаляет — список растёт и хранит устаревшие записи.
- **Рекомендуемый фикс:** `- sizeof(void*) * 2` или `ObjRwFromWatchable`.

---

### AUD-011 — `src/freelancer/Client/hud_target.cpp:599` (`HudShipGroupId`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  memcpy(&Value, reinterpret_cast<unsigned char const*>(Ship) + 0x1b4, sizeof(Value));
  ```
- **Проблема:** `0x1b4` — x86-смещение `CShip::GroupId` (проверка в `src/include/common_cobject.h:2608` стоит под `#ifndef FL_PORT`). На LP64 раскладка `CShip` другая, по `+0x1b4` читается постороннее поле. Проверки на строках 1277 и 1291 (`!= 0`, равенство с группой игрока) работают на мусоре — цель может ошибочно отображаться как член группы.
- **Рекомендуемый фикс:** `static_cast<CShip const*>(Ship)->GroupId`.

---

### AUD-012 — `src/freelancer/Client/hud_contact_list.cpp:188` (`ShipGroupId`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  memcpy(&Value, reinterpret_cast<unsigned char const*>(Ship) + 0x1b4, sizeof(Value));
  ```
- **Проблема:** то же чтение `CShip + 0x1b4` по x86-смещению, что и в AUD-011. `OtherPlayerKind` (строки 206–216) по этому значению выбирает вид строки контакта (`0xf` — игрок из своей группы, `0xe` — прочие) и получает результат по постороннему полю.
- **Рекомендуемый фикс:** `static_cast<CShip const*>(Ship)->GroupId`.

---

### AUD-013 — `src/alchemy/alchemy_ramp.cpp:1913` (`FFxAnimatedSingle::EvalSegment`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  unsigned long OutBits = 0;
  std::memcpy(&OutBits, &A->OutSlope, sizeof(OutBits));
  if (OutBits == 0xFFFFFFFFu)
  ```
- **Проблема:** `OutSlope` — последний `float` 16-байтового `FKey` (`src/alchemy/alchemy_ramp.h:301–306`). На LP64 копируется 8 байт: в старшую половину попадает `Value` следующего ключа (для последнего ключа — память за массивом). Маркер ступенчатого сегмента `0xFFFFFFFF` распознаётся только если соседний `Value == 0.0f`; иначе сегмент интерполируется по Эрмиту с наклоном, чьи биты равны `0xFFFFFFFF` (NaN). NaN уходит в параметры частиц (размер, цвет, альфа) — кандидат на причину белой вспышки при стрельбе.
- **Рекомендуемый фикс:** `uint32_t OutBits`, `sizeof(uint32_t)`.

---

### AUD-014 — `src/alchemy/alchemy_appearances.cpp:320` (`RetailInverseSqrt`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  long Bits = 0;
  std::memcpy(&Bits, &Value, sizeof(Bits));
  const long GuessBits = 0x5f3759dfL - (Bits >> 1);
  ```
- **Проблема:** из 4-байтового параметра `float Value` читается 8 байт; в старшую половину попадает мусор со стека, и его младший бит при `>> 1` сдвигается в бит 31 приближения. Результат обратного корня случайно искажается. Используется на строке 424 (`const float Dist = RetailInverseSqrt(LenSq) * LenSq;`) в проверке ограничивающей сферы эффекта.
- **Рекомендуемый фикс:** `int32_t Bits`, `int32_t GuessBits`.

---

### AUD-015 — `src/freelancer/Client/nn_mission_vendor.cpp:165` (`NnMissionVendor::RowDword`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  memcpy(&Value, Bytes + ArrayOffset + static_cast<ptrdiff_t>(Index) * 4, sizeof(Value));
  ```
- **Проблема:** функция читает элементы массивов `WinControl* IconFrames[5]` и `SummaryBoxes[5]` (`nn_mission_vendor.h:111–112`) с шагом 4, тогда как указатели на LP64 занимают 8 байт. Для нечётного `Index` значение склеивается из половин двух соседних указателей, для чётного `Index >= 2` возвращается указатель строки `Index / 2`. Сравнения с `Control` на строках 614–615 и 621–622 верны только для строки 0: у строк 1 и 3 подсветка не срабатывает, у строк 2 и 4 подсвечивается чужая строка.
- **Рекомендуемый фикс:** шаг `sizeof(WinControl*)` либо прямое обращение `IconFrames[Index]`.

---

### AUD-016 — `src/freelancer/Client/nn_news.cpp:183` (`NnNews::RowDword`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  memcpy(&Value, Bytes + ArrayOffset + static_cast<ptrdiff_t>(Index) * 4, sizeof(Value));
  ```
- **Проблема:** то же, что AUD-015, для `WinControl* IconFrames[5]` и `HeadlineBoxes[5]` (`nn_news.h:98–99`); вызовы на строках 723–731. Подсветка заголовков новостей ломается для строк 1–4 (нечётные — нет совпадения, чётные — чужая строка).
- **Рекомендуемый фикс:** шаг `sizeof(WinControl*)` либо прямое индексирование массивов.

---

### AUD-017 — `src/EngBase/EngBase.cpp:4258` (`ChannelRelocatedKey`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  unsigned long Reloc = 0;
  std::memcpy(&Reloc, Payload, sizeof(Reloc));
  ```
- **Проблема:** запись перемещения в файловых данных анимации — 4-байтовый dword. Чтение 8 байт добавляет в старшую половину следующий dword данных; на последнем ключе это чтение за концом буфера. Значение затем возвращается как ключ и попадает в `OutKeys` (AUD-004, AUD-005).
- **Рекомендуемый фикс:** читать `uint32_t`, расширять до `unsigned long` явно.

---

### AUD-018 — `src/RPSDL/RPSDL.cpp:1641` (`FRPSDL::DrawGl`)
- **Класс бага:** `rpsdl-state`
- **Код:**
  ```cpp
  auto tss0Op = texStageStates_[0].find(1u); // D3DTSS_COLOROP (1 == D3DTOP_DISABLE)
  const bool stage0Disabled = (tss0Op != texStageStates_[0].end() && tss0Op->second == 1u);
  if (!stage0Disabled && stageTextures_[0]) {
  ```
- **Проблема:** из всех состояний стадий учитывается только `COLOROP == DISABLE` на стадии 0. Фрагментный шейдер всегда считает `texture2D(uTex, vUv) * vColor` (строка 611): `SELECTARG1/2`, `ADD`, `ALPHAOP`, аргументы `TFACTOR`/`DIFFUSE` и вся стадия 1 игнорируются. Если стадия 0 не отключена, а в ней осталась текстура от предыдущего прохода, примитив без UV в FVF получает `glVertexAttrib2f(2, 0.0f, 0.0f)` (строка 1808) и окрашивается цветом тексела (0,0) чужой текстуры. Это вероятный механизм цветных артефактов на карте (фиолетовый треугольник) и засветок от эффектов, рассчитанных на `SELECTARG`/`ADD`.
- **Рекомендуемый фикс:** передавать в шейдер `COLOROP`/`ALPHAOP` и аргументы стадии 0 (минимум `SELECTARG1`, `SELECTARG2`, `MODULATE`, `ADD`); при FVF без UV принудительно привязывать белую текстуру.

---

### AUD-019 — `src/RPSDL/RPSDL.cpp:1599` (`FRPSDL::DrawGl`)
- **Класс бага:** `rpsdl-state`
- **Код:**
  ```cpp
  const bool alphaTest = (getRsDraw(D3DRS_ALPHATESTENABLE, 0) != 0);
  glUniform1f(uAlphaTestLoc_, alphaTest ? 1.0f : 0.0f);
  ```
- **Проблема:** `D3DRS_ALPHAFUNC` нигде в файле не читается; шейдер жёстко отбрасывает `col.a < uAlphaRef` (строка 612), что соответствует только `GREATEREQUAL`. Для других функций сравнения (`GREATER`, `LESS`, `NOTEQUAL`, `ALWAYS`) фрагменты отбрасываются неверно — непрозрачные прямоугольники там, где должны быть вырезанные спрайты, и наоборот.
- **Рекомендуемый фикс:** передавать `D3DRS_ALPHAFUNC` униформой и реализовать все восемь сравнений в шейдере.

---

### AUD-020 — `src/RPSDL/RPSDL.cpp:1372` (`FRPSDL::ApplyGlRenderStates`)
- **Класс бага:** `rpsdl-state`
- **Код:**
  ```cpp
  glBlendFunc(mapBlend(getRs(D3DRS_SRCBLEND, 5), GL_SRC_ALPHA),
              mapBlend(getRs(D3DRS_DESTBLEND, 6), GL_ONE_MINUS_SRC_ALPHA));
  ```
- **Проблема:** `mapBlend` (строки 1356–1370) знает только факторы 1–10; `D3DBLEND_SRCALPHASAT` (11) и `BOTHSRCALPHA` (12/13) молча заменяются на обычное альфа-смешивание. `D3DRS_BLENDOP` в файле не упоминается, `glBlendEquation` не вызывается — вычитающие и min/max-режимы рисуются как сложение. Для эффектов, которые рассчитывают на иное уравнение, это даёт пересвет.
- **Рекомендуемый фикс:** дополнить `mapBlend` (11 → `GL_SRC_ALPHA_SATURATE`), обрабатывать `D3DRS_BLENDOP` через `glBlendEquation`.

---

## [P2] Потенциальные баги и предупреждения

### AUD-021 — `src/freelancer/Client/nn_navmap_draw.cpp:2414` (`NeuroNetNavMap::DrawTradeLanes`)
- **Класс бага:** `rpsdl-state`
- **Код:**
  ```cpp
  if (!NavMapUploadVertices(bRebuilt, &G_NavMapBufferHandles[2], 0x142, TradeLaneVertexCount,
                            &Desc, &TradeLaneVbOffset))
      return;
  ```
- **Проблема:** к этому моменту на стадию 0 уже привязана текстура trade lane (строка 2403), применены `kNavMapTssTexture` (`COLOROP = MODULATE`) и `ApplyRenderStates(kNavMapRsOn)` (2404–2407). Ранние `return` на строках 2414, 2421 и 2424 пропускают `SetTextureStageTexture(0, nullptr)` и `ApplyRenderStates(kNavMapRsOff)` (2429–2430): текстура остаётся на стадии 0 с включённой операцией. В сочетании с AUD-018 следующий примитив без UV будет окрашен её текселом (0,0). Тот же шаблон без восстановления `kNavMapRsOff` — в `DrawZoneShading` (строки 1753, 1760, 1763) и `DrawTerrainPatches` (2116, 2123, 2126). Срабатывает только при отказе `CreateVb`/`CopyVertices`/`SelectVb`/`CopyIndices`/`SelectIb`; достижимость этих отказов на RPSDL не проверялась.
- **Рекомендуемый фикс:** RAII-объект восстановления состояния и текстуры на входе функции (по образцу `FNavMapLightingOff`, строка 183), чтобы очистка выполнялась при любом выходе.

---

Находки AUD-022…AUD-029 — один шаблон: `memcpy` на `sizeof(unsigned long)` (8 байт) из 4-байтового источника. На little-endian младшие 32 бита получаются верными, но чтение выходит за объект (UB, `-Wstringop-overread`), а старшая половина содержит мусор, который сохраняется, если значение дальше не обрезается до 32 бит.

### AUD-022 — `src/freelancer/Client/gf_character_object.cpp:842` (`FCharacterObject::DrawOpaque`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  unsigned long HeightBits = 0;
  memcpy(&HeightBits, &Height, sizeof(HeightBits));
  ```
- **Проблема:** `Height` — `float`; читается 8 байт, старшая половина — соседние данные стека.
- **Рекомендуемый фикс:** `uint32_t HeightBits`.

---

### AUD-023 — `src/freelancer/Client/gf_object_ship.cpp:543` (`FObjectShip::DrawOpaque`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  unsigned long HeightBits = 0;
  memcpy(&HeightBits, &Height, sizeof(HeightBits));
  ```
- **Проблема:** то же, что AUD-022.
- **Рекомендуемый фикс:** `uint32_t HeightBits`.

---

### AUD-024 — `src/freelancer/Client/gf_object_ship.cpp:950` (`FDealerShipObject::DrawOpaque`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  unsigned long HeightBits = 0;
  memcpy(&HeightBits, &Height, sizeof(HeightBits));
  ```
- **Проблема:** то же, что AUD-022; значение передаётся дальше в отрисовку тени.
- **Рекомендуемый фикс:** `uint32_t HeightBits`.

---

### AUD-025 — `src/freelancer/Client/list_box.cpp:186` (`ListBox::Draw`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  memcpy(&Color, G_HudChromeColorRgba, sizeof(Color));
  ```
- **Проблема:** `Color` — `unsigned long`, источник — глобальный `unsigned char[4]`; читаются 4 байта следующей глобальной переменной.
- **Рекомендуемый фикс:** `uint32_t Color` либо `sizeof(G_HudChromeColorRgba)`.

---

### AUD-026 — `src/freelancer/Client/nn_story_star.cpp:737` (`MissionObjectiveWindow::Update`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  memcpy(&Colour, Bytes, sizeof(Colour));
  ```
- **Проблема:** `Colour` — `unsigned long` (строка 698), `Bytes` — `unsigned char[4]` (строка 699); чтение за границу локального массива.
- **Рекомендуемый фикс:** `uint32_t Colour`.

---

### AUD-027 — `src/freelancer/Client/nn_text_control.cpp:756` (`NnTextControl::Draw`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  unsigned long PackedOverride;
  memcpy(&PackedOverride, OverrideColour, sizeof(PackedOverride));
  ```
- **Проблема:** `OverrideColour` — 4-байтовое поле (`nn_text_control.h:137`); в старшую половину попадает следующее поле объекта.
- **Рекомендуемый фикс:** `uint32_t PackedOverride`.

---

### AUD-028 — `src/freelancer/Client/ui_scroll.cpp:662` (`UiScroll::Draw`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  unsigned long Custom = 0;
  memcpy(&Custom, CustomColor_, sizeof(Custom));
  ```
- **Проблема:** `CustomColor_` — `unsigned char[4]` (`ui_scroll.h:149`); старшая половина заполняется байтами соседнего поля и затем сохраняется в `unsigned long`-цветах стрелок (`ui_scroll.h:174–177`).
- **Рекомендуемый фикс:** `uint32_t Custom`.

---

### AUD-029 — `src/alchemy/alchemy_genericfx.cpp:774` (`FGenericFxObjectBase::ComposeNodeTransform`)
- **Класс бага:** `LP64-ulong-4b`
- **Код:**
  ```cpp
  std::memcpy(&TimeB, &Age_, sizeof(TimeB));
  std::memcpy(&TimeA, &AppearanceOuterTime_, sizeof(TimeA));
  ```
- **Проблема:** `TimeA`/`TimeB` — `unsigned long`, поля `Age_` и `AppearanceOuterTime_` — `float` (`alchemy_genericfx.h:837, 845`). Читается по 8 байт; получатель использует только младшие 4, поэтому значение верное, но чтение выходит за поле. Повтор на строках 801–802.
- **Рекомендуемый фикс:** `uint32_t` для обоих временных значений.

---

### AUD-030 — `src/flmaterials/MaterialImpl.cpp:1355` (`FlmRootInstanceValue`)
- **Класс бага:** `LP64-ptr-trunc`
- **Код:**
  ```cpp
  const int RootId = static_cast<int>(reinterpret_cast<intptr_t>(Root));
  ```
- **Проблема:** указатель экземпляра движка обрезается до 32 бит и служит ключом `std::map<int, void*>` (`src/flmaterials/FLAppearance.cpp:46–48`, проверки `Id == -1` на строках 699, 708). Запись ключа обрезает так же (`room_control.cpp:2632`, `space_scene_obj_draw.cpp:491`, `MaterialImpl.cpp:3764`), поэтому поиск обычно работает, но два экземпляра с одинаковыми младшими 32 битами адреса сливаются в один ключ, а адрес с младшими битами `0xFFFFFFFF` отбрасывается проверкой `Id == -1`.
- **Рекомендуемый фикс:** сменить тип ключа `IFLAppearance::SetInstanceValue`/`GetInstanceValue` и карты на `intptr_t` (или `void*`).

---

### AUD-031 — `src/freelancer/Client/client_iclient.cpp:408` (`IClientImpl::SendServerSetReputation`)
- **Класс бага:** `LP64-ptr-trunc`
- **Код:**
  ```cpp
  unsigned Rank = static_cast<unsigned>(reinterpret_cast<uintptr_t>(&Info));
  Reputation::Vibe::GetRank(Info.VibeHandle, Rank);
  ```
- **Проблема:** начальное значение ранга — обрезанный адрес стека (воспроизведение особенности retail). Если `GetRank` оставляет `Rank` без записи, в `Vibe::Set` уходит случайное число, причём на Switch оно другое, чем в оригинале, и меняется от запуска к запуску.
- **Рекомендуемый фикс:** инициализировать `Rank` нулём и проверять результат `GetRank`.

---

### AUD-032 — `src/EngBase/EngBase.cpp:2786` (`ChannelCreateTyped`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  IDAComponent** Held =
      (IDAComponent**)((unsigned char*)Owner + 0x24);
  ```
- **Проблема:** ветка «Unknown data type» трактует `Owner` как канал и берёт указатель по x86-смещению `+0x24`; на LP64 это произвольные 8 байт объекта, по которым вызывается `Release()`. Ветка достижима только при повреждённых данных анимации, но тогда вместо диагностики будет крах.
- **Рекомендуемый фикс:** после `FATAL`-сообщения возвращать ошибку без эмуляции retail-продолжения либо обращаться к именованному полю.

---

### AUD-033 — `src/include/server_cship.h:322` (`CastToShip`)
- **Класс бага:** `LP64-offset`
- **Код:**
  ```cpp
  unsigned int type_flags = *(unsigned int*)((char*)obj + 0x4C);
  ```
- **Проблема:** встроенный помощник читает класс объекта по x86-смещению `+0x4C`; рядом такой же `GetEquipManager` (`src/include/server_cobject.h:256`, `*(FCEquipManager**)((char*)obj + 0xE4)`). Вызовов в области аудита не найдено, но заголовки подключаются, и любое использование даст неверный результат на LP64.
- **Рекомендуемый фикс:** удалить помощники или переписать через именованные поля `CObject`.

---

### AUD-034 — `src/RPSDL/RPSDL.cpp:882` (`FRPSDL::ClearBuffers`)
- **Класс бага:** `rpsdl-state`
- **Код:**
  ```cpp
  GENRESULT DACOM_API FRPSDL::ClearBuffers(unsigned long Flags, const void* Rects) {
      (void)Rects;
  ```
- **Проблема:** прямоугольник очистки игнорируется, `glScissor` в файле не используется. `ShipViewControl::Draw` (`src/freelancer/Client/ship_view_control.cpp:557`) вызывает `ClearBuffers(2, ClearRect)`, рассчитывая очистить глубину только под окном предпросмотра корабля, — на Switch очищается глубина всего целевого буфера, что может нарушать порядок отрисовки уже нарисованного вне этого прямоугольника.
- **Рекомендуемый фикс:** при ненулевом `Rects` включать `GL_SCISSOR_TEST` с пересчётом Y и отключать после `glClear`.

---

### AUD-035 — `src/freelancer/Client/client_fuse.cpp:920` (file scope)
- **Класс бага:** `static-init`
- **Код:**
  ```cpp
  std::map<unsigned, ClientFuse*> ClientFuseDB::Fuses;
  ```
- **Проблема:** file-scope контейнеры в `Common`/`Client` противоречат правилу Construct-On-First-Use из `AGENTS.md` (п. 4.1). Такие же объявления: `src/Common/common_fuses.cpp:75` (`FuseDB::m_FuseINIFiles`), `src/Common/common_renderdisplaylist.cpp:543` (`StyleCollection::mStyles`), `src/freelancer/Client/font_imp.cpp:39` (`G_FontList`), `src/freelancer/Client/nn_story_star.cpp:55–56`, `src/freelancer/Client/client_gameobj.cpp:5331` (`G_GameobjWatchList`). Обращений к ним из статических инициализаторов других единиц трансляции поиском не найдено, поэтому сейчас это хрупкость, а не подтверждённый сбой.
- **Рекомендуемый фикс:** перевести на `static T& Instance()` с локальной статической переменной.

---

### AUD-036 — `src/Thorn/ThornScene.cpp:8687` (`SaveBufAppendIntegerAsDouble`)
- **Класс бага:** `LP64-ptr-trunc`
- **Код:**
  ```cpp
  const unsigned int Words[2] = {IntegerWord,
      static_cast<unsigned int>(reinterpret_cast<uintptr_t>(SecondaryDesc))};
  ```
- **Проблема:** в ветке порта (`#else` от `__i386__`/`_M_IX86`, строка 8685) указатель обрезается до 32 бит и упаковывается в старшее слово `double`, который печатается через `%.6f`. Воспроизводится retail-особенность записи, но на LP64 в файл попадают младшие 32 бита 64-битного адреса — значение отличается от оригинала и не воспроизводимо между запусками.
- **Рекомендуемый фикс:** записывать фиксированное значение (например, 0) вместо битов указателя либо явно задокументировать, что поле не читается обратно.

---

## Проверено и признано корректным

Чтобы не перепроверять повторно:
- `operator new(N)` с константным размером в области аудита — нарушений размера не найдено; `memset` с константой-размером структуры не найдено.
- UTF-16: `ids_rdl.cpp:316`, `ids_strings.cpp:146`, `common_rdlio.cpp:758` уже разведены через `if constexpr (sizeof(wchar_t) == 2)`.
- Сырые смещения в `common_behavior.cpp:296–586`, `space_camera_game.cpp:711/747`, `space_camera_third.cpp:399`, `space_scene_obj_draw.cpp:2290`, `server_classes.cpp:6131`, `common_gotobehavior.cpp:527` находятся в `#else` от `#ifdef FL_PORT` и в сборку Switch не попадают; блок crash-reporter в `main.cpp` — тоже не `FL_PORT`.
- `nn_ship_trader.cpp` (`RowDword`) — массивы `int`, шаг 4 верен.
- `FCliEquipFirePacket + 0x10`, `IStateGraph + 0x48`, `DirectiveStorage + 8`, смещения вершин `+0xc` — структуры без указателей, смещения совпадают.
- Вершины карты `FNavMapColorVertex`/`FNavMapTexVertex` — размеры 16/24 байта закреплены `static_assert` (`nn_navmap_draw.cpp:239, 249`).
- Сообщения контроллера `PlayerSave`/`PlayerLoad`/`LootAcquired` — отправитель и получатель используют одинаковые структуры.
- `static_cast<long>(intptr_t)` для идентификаторов экземпляров (`long` — 8 байт); идентификаторы звуков/товаров, передаваемые как `void*`.
- `rpc_packet*.h` — `rpclocal` не собирается.

## Не проверено до конца

Подозрительные места, которые не удалось подтвердить или опровергнуть чтением кода; находками не считаются:
- `src/Shading/Material.cpp:718–741` — эмуляция перекрытия полей.
- `src/Common/common_behavior.cpp:46` (`Target + 0x28`), `src/freelancer/Client/client_ime_focus.cpp:163` (`Box + 0x9c`), `src/freelancer/Client/cli_nebula.cpp:1617` (`Lightning + 0x14c`) — сырые смещения, тип объекта не установлен.
- `src/freelancer/Client/nn_navmap_draw.cpp:214–215` (`NavMapUploadVertices`): при `!bRebuilt` и успешном `SelectVb` функция возвращает `true`, не трогая `*OutOffset`. Хэндлы `G_NavMapBufferHandles[3]` глобальные (`nn_navmap.cpp:71`), а смещения `*VbOffset` — поля экземпляра. Если второй экземпляр `NeuroNetNavMap` (карта брифинга) рисует без перестройки при живом хэндле от первого, он использует чужой буфер вершин. Не проверено, возвращают ли `Build*` `true` при первом кадре нового экземпляра и когда выполняется очистка хэндлов (`nn_navmap.cpp:410–413`). Возможный кандидат на фиолетовый треугольник.
