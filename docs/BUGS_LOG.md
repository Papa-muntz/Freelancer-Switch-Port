# BUGS_LOG — Журнал багов и классов ошибок (Freelancer Switch Port)

> **Обязательное правило:** Каждый раз, когда в ходе разработки, аудита или тестирования на Switch обнаруживается **новый** баг или проблема, она записывается в этот файл с комментарием (симптом, причина, затронутые файлы, статус и как исправлено).
> **Дедупликация:** Если подобный баг / класс ошибки уже записан здесь — повторно его добавлять **не нужно** (при необходимости можно кратко дописать новое проявление в комментарий существующей записи).

---

## 1. Открытые / на проверке

### BUG-OPEN-001 — Отсутствующий звуковой файл `"0x87D89A80"` в `SoundArch.cpp`
- **Статус:** `open`
- **Симптом:** В логе M01A периодически появляется предупреждение:
  `SoundArch.cpp(551) : *** WARNING: Sound filename "0x87D89A80" not found.`
  `SoundArch.cpp(555) : *** WARNING: Failed to create archetype for sound filename "0x87D89A80"`
- **Файлы:** `src/freelancer/Client/menu_sound_arch.cpp`, ресурсы `DATA/AUDIO/`
- **Комментарий:** Проверить, является ли `"0x87D89A80"` ненайденной строкой голосового/звукового `.utf` или отсутствующим ассетом в `DATA/`.

### BUG-OPEN-002 — Фиолетовый треугольник поверх карты брифинга
- **Статус:** `open`
- **Симптом:** Фиолетовый треугольник на карте брифинга / NavMap. Пользователь подтвердил, что на `v0.5.131` баг сохраняется.
- **Файлы:** `src/RPSDL/RPSDL.cpp`, `src/freelancer/Client/nn_navmap_draw.cpp`
- **Комментарий:** В `v0.5.124` добавлены операции стадий текстур (`AUD-018`), `whiteTex_` при отсутствии UV и RAII-гард `FNavMapDrawGuard` (`AUD-021`). Также зафиксирован риск переиспользования глобальных `G_NavMapBufferHandles[3]` вторым экземпляром `NeuroNetNavMap` (`NavMapUploadVertices`).

### BUG-OPEN-003 — Ошибка инициализации `SW_TEST`: нет `msg_id_prefix`
- **Статус:** `low`
- **Симптом:** `Systems.cpp(2889) : *** ERROR: System "SW_TEST" has no msg_id_prefix information, which it will need to be referred to by space GCS`
- **Файлы:** `bin/sw_test.ini`
- **Комментарий:** Косметическая ошибка тестового полигона `SW_TEST`, на запуск не влияет.

### BUG-OPEN-004 — Непроверенное сырое смещение `Target + 0x28` в `common_behavior.cpp`
- **Статус:** `watch`
- **Файлы:** `src/Common/common_behavior.cpp:46`
- **Комментарий:** Непрозрачный указатель `Target` в `Behavior_ReleaseDirectiveTarget`; тип не подтверждён, остаётся на наблюдении.

### BUG-OPEN-005 — `Excessive sizelevel (41..130)` и краш в `IVP_VHash::RemoveElem` (`FAR=0x0`)
- **Статус:** `fixed` (`v0.5.127`)
- **Симптом:** В `v0.5.126` (M01A, 1m27s) спам `*** ERROR *** Excessive sizelevel (51..130) for element`, затем краш:
  `PC=+0x471018 LR=+0x470f14 FAR=0x0` → `IVP_VHash::RemoveElem(void*, unsigned int)` (намеренная запись в `0x0` при отсутствии элемента в `NodeHash`).
- **Причина:** В `IVP_OV_Tree_Manager::grow_root` (`src/IVP/ivp_physics/ivp_ov_element.cpp:700`) при `LevelPlus1 > 0x28` `CellSizeAt` читает за границей `CellSizeTable`, а `Coarse->CellX << LevelDelta` в `cell_contains` при `LevelDelta >= 32` на AArch64 оборачивается по модулю 32. В результате дерево бесконечно растёт и/или теряет узел в `NodeHash`.
- **Решение (`v0.5.127`):** `std::ldexp` fallback при выходе за таблицу в `ScaleAt`/`CellSizeAt`, 64-битные сдвиги в `cell_contains`/`cell_overlaps` с проверкой `LevelDelta`, лимит `LevelPlus1 >= 0x28` в `insert_ov_element`, безопасный `return nullptr` с логом вместо записи в `0x0` в `IVP_VHash::RemoveElem`.
- **Файлы:** `src/IVP/ivp_physics/ivp_ov_element.cpp`, `src/IVP/ivp_utility/ivp_vhash.cpp`

---

## 2. Исправленные классы багов (LP64 / AArch64 / Switch)

### BUG-001 — Беззнаковый `char` на AArch64 (`static_cast<char>(x) < 0` / `>= 0`)
- **Статус:** `fixed` (`v0.5.125`)
- **Симптом:** Невозможно состыковаться с торговым маршрутом — при нажатии стыковки звучит «стыковка запрещена» и ничего не происходит.
- **Причина:** На x86/MSVC `char` знаковый (`-128..127`), а на AArch64 (Switch) `char` беззнаковый (`0..255`). Поэтому проверка бита `0x80` через `static_cast<char>(StateFlags32c) < 0` всегда давала `false`: торговые кольца обрабатывались как обычная стыковка (`SlotMode = 0`) вместо `TradelaneRequest` (`SlotMode = 2`).
- **Файлы:**
  - `src/Common/common_dockbehavior.cpp` (строки 1434, 1484, 1591)
  - `src/SoundStreamer/SoundStreamer.cpp` (строка 1416 — цикл `PumpStreams`)
  - `src/freelancer/Client/texture_panels.cpp` (строка 101 — `FvfDiffuseNormalBytes`)
  - `src/luaprofile/luaprofile.cpp` (строка 178)
- **Комментарий:** Все найденные проверки заменены на `signed char`. При появлении новых проверок знакового байта всегда использовать `signed char` / `int8_t` или явную маску `& 0x80`.

### BUG-002 — Захардкоженные 32-битные смещения структур и множественного наследования (`LP64-offset` / `LP64-mi-cast`)
- **Статус:** `fixed` (`v0.5.24`–`v0.5.124`)
- **Симптом:** Краши при обращении к мусорным указателям/vptr, сломанные стыковочные врата, сломанное прицеливание, AI не видит цели, отсутствие приветствий от фантомов, сломанная подсветка списков миссий/новостей, «залипание» звуковых архетипов.
- **Причина:** На LP64 указатели и `long` занимают 8 байт (vptr = 8B, `Watchable` в `IObjRW` = `+sizeof(void*)*2` = 16B). Чтение/запись по retail x86-смещениям (`+4`, `+8`, `-8`, `+0x1c`, `+0x54`, `+0x1b4`, шаги `* 4` по массивам указателей) попадают в середину соседних полей или vptr.
- **Примеры (включая `LP64_AUDIT.md`):**
  - `AUD-001` (`MaterialImpl.cpp:3732`): `Context + 0x1c` → `FMaterialSubmitContext::ReplacedMaterial`.
  - `AUD-002` / `AUD-003` (`client_cliobj.cpp:3144, 3157`): сырой `+0x54` в `Redefine` → именованные поля.
  - `AUD-006` (`server_pub.cpp:2261` / `Gcs.h`): `unsigned Event[3]` → `FPhantomTouchEvent` с полным `void* Phantom`.
  - `AUD-007` (`StoryMissions.cpp:62`): `Parms + 0xc` → `FStoryOnLoadCreateParms::GenericMissionPath`.
  - `AUD-008` (`cli_projectile_fx.cpp:112`): `OwnerObj + 8` → `OwnerObj->get_orientation()` (кандидат на белую вспышку при стрельбе).
  - `AUD-009` (`menu_sound_arch.cpp:1868`): `Arch + 4` → `Archetype::ISound::GetIdentityId()`.
  - `AUD-010` (`client_gameobj.cpp:5340`): `Target - 8` → `Target - sizeof(void*) * 2`.
  - `AUD-011` / `AUD-012` (`hud_target.cpp:599`, `hud_contact_list.cpp:188`): `Ship + 0x1b4` → `static_cast<CShip const*>(Ship)->GroupId`.
  - `AUD-015` / `AUD-016` (`nn_mission_vendor.cpp:165`, `nn_news.cpp:183`): шаг `* 4` → `* sizeof(uintptr_t)`.
  - `AUD-032` (`EngBase.cpp:2786`): `Owner + 0x24` в ветке `FATAL` → ранний `return -1`.
  - `AUD-033` (`server_cship.h:322`, `server_cobject.h:256`): удалены мёртвые x86-хелперы `CastToShip` / `GetEquipManager`.
  - `v0.5.129`: `cli_asteroid_dynamic.cpp:327-340` (`FCliDynamicAsteroidGameobj::GetOwner`/`SetOwner` копировали 8B `FCliDynamicAsteroid*` поверх 1B `bWatchListed` → краш `Slot194` `FAR=0x1001ee048e8`). Вынесено в `OwnerPtr`.
  - `v0.5.132`: `src/Common/common_dockbehavior.cpp:1108,1114,1142,1183` (`RawAt(0x430)`/`RawAt(0x40c)` → `Opaque430`/`Orient40c`, ломало заход и ориентацию корабля при стыковке со стыковочными кольцами планет и станциями).
  - Ранее также исправлены `CreateParms` (`character_select_equip.cpp`), `BaseWatcher` inline-буферы (`common_systemmanager.h`), `FObjDbIterState`, `Watchable` (`ObjRwFromWatchable`), `FBehaviorBaseLayout`, `FCliObj::PadTail[4]`, `IVP_OV_Element`, `IVP_Friction_Basis_Context`, `FD3dLight8::Type`.

### BUG-003 — `std::memcpy` с `sizeof(unsigned long)` / `sizeof(long)` на 4-байтовом источнике или слоте (`LP64-ulong-4b`)
- **Статус:** `fixed` (`v0.5.123`–`v0.5.124`)
- **Симптом:** Переполнение буфера, затирание соседних float/полей, NaN в кривых эффектов, искажённый `RetailInverseSqrt`, предупреждения `-Wstringop-overread`.
- **Причина:** На LP64 `sizeof(long) == sizeof(unsigned long) == 8`, а целевой слот или источник (`float`, `unsigned char[4]`, файловый dword) имеет размер 4 байта.
- **Файлы (`LP64_AUDIT.md`):**
  - `AUD-004` / `AUD-005` / `AUD-017` (`EngBase.cpp:4258, 4325, 4350`)
  - `AUD-013` (`alchemy_ramp.cpp:1913` — NaN в ступенчатом сегменте кривой FX)
  - `AUD-014` (`alchemy_appearances.cpp:320` — `RetailInverseSqrt`)
  - `AUD-022`–`AUD-029` (`gf_character_object.cpp`, `gf_object_ship.cpp`, `list_box.cpp`, `nn_story_star.cpp`, `nn_text_control.cpp`, `ui_scroll.cpp`, `alchemy_genericfx.cpp`)
  - Ранее: `alchemy_appearances.cpp` (`v0.5.123`), `VMeshPart.cpp`, `common_spatial.cpp`, `MaterialImpl.cpp`/`FLAppearance.cpp`.
- **Комментарий:** Всегда использовать `uint32_t` / `int32_t` и `sizeof(uint32_t)` для 4-байтовых значений.

### BUG-004 — 32-битное усечение 64-битных указателей (`LP64-ptr-trunc`)
- **Статус:** `fixed` (`v0.5.65`–`v0.5.124`)
- **Симптом:** Падения при разыменовании обрезанного указателя, коллизии ключей в `std::map<int, void*>`, случайные значения вместо адреса.
- **Причина:** Каст `void*`/`FEngineInstance*`/`intptr_t` в `int` или `unsigned int`.
- **Файлы:**
  - `AUD-030`: `IFLAppearance`, `FLAppearance.cpp`, `flmaterials.h`, `MaterialImpl.cpp`, `room_control.cpp`, `space_scene_obj_draw.cpp`, `client_gameobj.cpp` (ключ `int` → `intptr_t`).
  - `AUD-031`: `client_iclient.cpp:408` (`Rank = 0` вместо обрезанного `&Info`).
  - `AUD-036`: `ThornScene.cpp:8687` (`{IntegerWord, 0u}` вместо обрезанного `SecondaryDesc`).
  - `v0.5.126`: `jump_effect.cpp:671` (`AttachCompanionToShip` `int Index` → `intptr_t Index`, краш `FSpatialSource::GetPosition` → `GetInstanceTransform` `X1=0x40daa440`) и `RemoveAppearanceInstanceValue` (`int` → `intptr_t`).
  - `v0.5.128`: `tradelane_fx.cpp:541,580,662,704,896` (`static_cast<int>(Index)` → `static_cast<intptr_t>(Index)`, тот же краш `FSpatialSource::GetPosition` → `GetInstanceTransform` `X1=0x292c7ac0` на торговом маршруте).
  - Ранее: `Deformable2` (`BoneSlots`, `FirstBoneInstance`, `GetFirstBone`, `PlayInstanceAnim`, IK), `effect_base`, `client_equip_fx`, `common_cegun`, `common_animdb`.

### BUG-005 — Упрощённый GLES2-пайплайн в `RPSDL` (стадии текстур, `ALPHAFUNC`, `BLENDOP`, `glScissor`, `uMVP`)
- **Статус:** `fixed` (`v0.5.124`, подтверждено по стрельбе и графике на Switch)
- **Симптом:** Белая вспышка при стрельбе, неверный альфа-тест спрайтов, неверные режимы смешивания, очистка глубины всего экрана вместо окна предпросмотра корабля, неверные UV при оставшейся текстуре на стадии 0.
- **Причина:** Игнорировались `D3DTSS_COLOROP`/`ALPHAOP`/аргументы стадии 0 (`AUD-018`), `D3DRS_ALPHAFUNC` (`AUD-019`), `D3DRS_BLENDOP` и `D3DBLEND_SRCALPHASAT` (`AUD-020`), `Rects` в `ClearBuffers` (`AUD-034`). Ранее также исправлены `uMVP` транспонирование, `D3DFVF_XYZRHW`, инверсия Y в `glViewport`, инвертированный `D3DRS_CULLMODE`, `D3DFVF_XYZB4/B5` скиннинг и освещение.
- **Файлы:** `src/RPSDL/RPSDL.h`, `src/RPSDL/RPSDL.cpp`, `src/freelancer/Client/nn_navmap_draw.cpp` (`AUD-021`).

### BUG-006 — Нарушения Construct-On-First-Use (file-scope STL-глобалы)
- **Статус:** `fixed` (`v0.5.84`, `v0.5.124`)
- **Симптом:** Риск Static Initialization Order Fiasco при статической линковке модулей.
- **Файлы:** `AUD-035` (`client_gameobj.cpp`, `client_fuse.cpp`, `common_fuses.cpp`, `common_renderdisplaylist.cpp`, `font_imp.cpp`, `nn_story_star.cpp`), а также ранее `T-019` (19 file-scope контейнеров).
- **Комментарий:** Все обёрнуты в локальные `static T& Instance()`.

### BUG-007 — `wchar_t` (4B UTF-32) vs PE/RDL UTF-16LE (2B)
- **Статус:** `fixed` (`T-006`)
- **Симптом:** 2x переполнение буферов и искажение строк на Switch.
- **Файлы:** `ui_page_desc.cpp`, `font_string.cpp`, `ids_rdl.cpp`, `common_marshalbuffer.cpp`, `common_rdlio.cpp`.

### BUG-008 — Сравнения 64-битных хэндлов/размеров с `0xFFFFFFFFu`
- **Статус:** `fixed` (`T-007`)
- **Симптом:** Пропуск невалидных хэндлов `(unsigned long)-1`.
- **Файлы:** `SoundStreamer.cpp`, `RPSDL.cpp` и смежные модули.

### BUG-009 — Потоки, VFS и звук (`src/compat`, `dsound_sdl`)
- **Статус:** `fixed` (`T-004`, `T-016`, `T-018`, `v0.5.123`)
- **Причина / фиксы:**
  - `CreateFileMappingA`/`MapViewOfFile`: `dup(fd)` и `pread()` вместо закрытого fd / `lseek`+`read`.
  - `dsound_sdl.cpp`: `std::recursive_mutex`, `dr_mp3` для потоковых MP3-чанков, `IDirectSoundNotify`, 3D L/R панорамирование.
  - `menu_sound_arch.cpp`: `Scale = 1.0f` fallback при нулевом `GetPerfOptionSlot(2)` в `GetMaxDistance` (иначе 3D-звуки выстрелов игрока отсеивались).
  - `voice_profiles.cpp`: срезка ведущего `DATA/` перед `DALib::Data->CreateInstance`.

### BUG-010 — Синхронный SP-loopback и порядок инициализации
- **Статус:** `fixed` (`v0.5.107`, `v0.5.131`)
- **Причина:** В одиночной игре вызовы сервера (`LocationInfoRequest`, `PlayerLaunch`) выполняют коллбэки клиента синхронно до возврата.
  - `v0.5.107`: `EnsureRoomRuntime()` должен создавать `Entry->Runtime` **до** вызова `LocationInfoRequest`.
  - `v0.5.131`: `HUD_Receiver::Init()` затирал `G_CommInboxPlayer`/`G_CommInboxOther` **после** `PlayerLaunch` → `SpaceEnter` → `Act_StartDialog`, из-за чего терялись стартовые диалоги миссий (`dlg_0440_0470` → `com_0480`) и не переключались точки миссии. Очистка перенесена в `~HUD_Receiver()`.
- **Файлы:** `src/freelancer/Client/menu_universe_base.cpp`, `src/freelancer/Client/room_control.cpp`, `src/freelancer/Client/hud_comm.cpp`.

### BUG-011 — `erase(begin())` на пустом `std::list` по истечении таймера
- **Статус:** `fixed` (`v0.5.130`)
- **Симптом:** Краш через ~30с после входа в космос в `v0.5.129` (`PC=+0x9e9dc4 LR=+0x2cc0a8 FAR=0x1001` → `std::__detail::_List_node_base::_M_unhook()` из `FGcsDockHailHandler::HandleMessage`).
- **Причина:** В `src/Content/Gcs.cpp:3755` при срабатывании `GGcsDockHailTimerId` вызывался `RecentHails.erase(RecentHails.begin())` без проверки `!RecentHails.empty()`.
- **Файлы:** `src/Content/Gcs.cpp`
- **Комментарий:** Заодно убрано 32-битное усечение `&RecentHails.back()` в неиспользуемом `Timer.Param2`.

### BUG-012 — Ложный порог валидности указателя `< 0x100000000ULL` при ASLR-куче Switch
- **Статус:** `fixed` (`v0.5.133`)
- **Симптом:** В `v0.5.132` `[Watchable] unwatch corrupted node=0x6db6aed0 head=0x6db6aed0`, затем краш `PC=+0x4150b8` (`BaseWatcher::set`) / `LR=+0x3de03c` (`ScanList::add_in_range`) `FAR=0x3f80000000000008`.
- **Причина:** ASLR на Switch может размещать кучу ниже 4 ГБ (`0x65f14000`, `0x6db6aed0`); эвристика `< 0x100000000ULL` в `Watchable::unwatch()` и `BaseWatcher::set_pointer()` преждевременно прерывала отвязку `BaseWatcher`, оставляя висячий `Node->Watched` на освобождённую и переиспользованную память (`0x3f80000000000000` в `Head`).
- **Файлы:** `src/Common/common_watchable.cpp`, `src/Common/common_basewatcher.cpp`
- **Решение (`v0.5.133`):** порог снижен до `< 0x10000ULL`.

### BUG-013 — Переполнение `PhySys::CreateParms::Name[8]` из-за `_itoa(..., 0x18)`
- **Статус:** `fixed` (`v0.5.134`)
- **Симптом:** Сломанные ворота стыковочных колец (`dock1a/2a/1b/2b_lod1` повёрнуты/смещены и торчат из колец).
- **Причина:** `CSolar::init_physics` (`src/Common/common_csolar.cpp:399`) и ещё 8 вызовов в `Common` передают в `_itoa(..., Phy.Name, 0x18)` основание `24` (7 цифр + `\0` = 8 байт для любого 32-битного ID). Шим `_itoa` в `src/compat/windows.h` поддерживал только `base == 16`, а для `24` писал `%d` (10–12 байт), переполняя `Name[8]` в `bHasInertia`/`Inertia` → `InvRotInertia = +INF`/`NaN` → `FLControllerGolem` ломал позы подвижных створок.
- **Файлы:** `src/compat/windows.h`
- **Решение (`v0.5.134`):** добавлен `FlFormatUnsignedRadix` (`base` `2..36`) для `_itoa`, `_ltoa` и `_ultoa` (знаковый вывод только при `base == 10`).

### BUG-014 — Сырое смещение `+ 4` в `FIbScratch` (`FlmMeshDrawPass` / `DrawShadow`) и отсутствие cubemap/Stage 1 в `RPSDL`
- **Статус:** `fixed` (`v0.5.134`)
- **Симптом:** Сломанные/чёрные стёкла у кораблей (`HighGlassMaterial` / `EnvMapMaterial`), сломанная отрисовка 3D-маркера миссии (`3dnavpoint.3db` / `KindColorize`), `KindHudIcon`, `KindHudAnim`, `KindEngineGlow`.
- **Причина:**
  1. `FlmMeshDrawPass` (`src/flmaterials/MaterialImpl.cpp:1498`) и `FMaterialImpl::DrawShadow` (`:3924`) читали `*(uintptr_t*)(IbWrapper + 4)` вместо `FIbScratch::Bias` (`+8` на LP64), беря старшие 32 бита указателя `IndexBuffer` как `StartIndex`.
  2. `RPSDL::LoadCubemap` загружал только 1-ю грань DDS cubemap как 2D-текстуру, шейдер не считал `reflect()` для `D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR` (`0x30000`) и игнорировал Stage 1.
- **Файлы:** `src/flmaterials/MaterialImpl.cpp`, `src/RPSDL/TexDecode.h`, `src/RPSDL/TexDecode.cpp`, `src/RPSDL/RPSDL.h`, `src/RPSDL/RPSDL.cpp`
- **Решение (`v0.5.134`):** переход на `FIbScratch::Bias`; добавлены `DecodeDdsCubemap`, `GL_TEXTURE_CUBE_MAP`, `whiteCubeTex_`, `vRefl` и Stage 1 (на отдельных texture unit `GL_TEXTURE0..3`).

### BUG-015 — Двойной звук стыковки с торговым путём (`jump_in.wav`)
- **Статус:** `fixed` (`v0.5.134`)
- **Симптом:** При стыковке с торговым путём звук входа `basic_tl_ship_enter` (`jump_in.wav`) проигрывается дважды.
- **Причина:** `TradeLaneRingSideCommand` выбирал `bDirection` только по `get_lane_direction` без проверки `traverse_rings`, привязывая корабль к `Old` с неверным `SideKey`. При подлёте `TlRingUpdateShips(Old)` проигрывал `jump_in.wav` (#1) и ставил `TlShipFlags185 |= 2u`. Затем `TradeLaneStartCommand` находил истинный `LaneSide` (`Old != NewRing`), вызывал `TlShipLeaveRingEffects(Old, Ship)` → `TlShipClearFlags` (стирая бит `2u`), и на следующем кадре `TlRingUpdateShips(NewRing)` проигрывал `jump_in.wav` (#2).
- **Файлы:** `src/freelancer/Client/tradelane_fx.cpp`
- **Решение (`v0.5.134`–`v0.5.135`):** проверка `traverse_rings` в `TradeLaneRingSideCommand` и сохранение битов `TlShipFlags185 & 3u` в `TradeLaneStartCommand` при `Old != NewRing` на том же `Anchor`. Логи `v0.5.136` подтвердили, что для игрока (`ship=0xb`) звук `jump_in.wav` играет ровно 1 раз; слышимое «удвоение» при полёте в строю вызывают входящие в то же кольцо NPC-напарники (`0xd`, `0xe`, `0xc`, штатное поведение оригинала).

### BUG-016 — Краш в `LocalNebulaCloudsUpdate` / `TexturePanelDrawClouds` (сырые чтения `FNebulaClouds::Raw`)
- **Статус:** `fixed` (`v0.5.135`–`v0.5.137`)
- **Симптом:** Краш в `v0.5.134` (`PC=+0xcbf84 FAR=0xf50464c20`), `v0.5.135` (`PC=+0xcc2a4 FAR=0x5d`) и `v0.5.136` (`PC=+0xd4ee4 FAR=0x399999993f93939b`).
- **Причина:** В `cli_nebula.cpp` (644, 744) и `texture_panels.cpp` (1081, 1323, 1385, 1497, 1641) читались/писались сырые указатели из `FNebulaClouds::Raw` вместо именованных полей `Clouds->PuffTable`, `Clouds->ZonePtr` и `Clouds->PuffShapes`.
- **Файлы:** `src/freelancer/Client/cli_nebula.cpp`, `src/freelancer/Client/texture_panels.cpp`
- **Решение (`v0.5.135`–`v0.5.137`):** все 7 обращений переведены на `Clouds->PuffTable`, `Clouds->ZonePtr` и `Clouds->PuffShapes` (с null- и bounds-проверками).

### BUG-017 — `FRPSDL` отбрасывает sentinel-VB `(void*)(intptr_t)-1` (`Win3DImmedDrawLine`)
- **Статус:** `fixed` (`v0.5.135`)
- **Симптом:** Не рисуется уменьшенная точка миссии до выбора (`DrawWaypointMarker`), а также невыделенные рамки контактов, маркеры упреждения и проволочные контролы (`FlushImmedBatch`).
- **Причина:** В `FRPSDL` поддерживался `(void*)-1` для индексных буферов (`scratchIb_` / `ResolveIb()`), но отсутствовали `scratchVb_` / `ResolveVb()` для вершинных буферов в `CopyVertices`, `SelectVb` и `DrawIndexedPrimitive`.
- **Файлы:** `src/RPSDL/RPSDL.h`, `src/RPSDL/RPSDL.cpp`
- **Решение (`v0.5.135`):** добавлены `scratchVb_` и `ResolveVb()` во все методы `IRPVertexBuffer` и `DrawIndexedPrimitive`.
