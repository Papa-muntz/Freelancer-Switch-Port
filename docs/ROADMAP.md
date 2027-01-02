# Roadmap — Freelancer Nintendo Switch Port

> Единственный источник правды по задачам доведения порта до играбельного Single-Player (New Game) на Nintendo Switch.
> Все задачи расположены в порядке выполнения.

---

## Текущий прогресс (`v0.5.137`)

- **Фикс оставшихся сырых чтений `FNebulaClouds::Raw` в `texture_panels.cpp` и очистка логов `[TL]`/`[Maneuver]` (`v0.5.137`):**
  - `src/freelancer/Client/texture_panels.cpp`: заменены все 5 сырых обращений к `Clouds->Raw` на именованные поля `Clouds->ZonePtr` (строка 1081), `Clouds->PuffShapes[0]` (1323, 1385), `Clouds->PuffTable` с null-guard (1497) и `Clouds->PuffShapes[ShapeIdx]` с проверкой границ `0..7` (1641). Устранён краш в `TexturePanelDrawClouds` (`PC=+0xd4ee4 FAR=0x399999993f93939b`).
  - Удалены временные диагностические логи `[TL]` / `[Maneuver]` из `tradelane_fx.cpp` и `hud_maneuvers.cpp`: логами `v0.5.136` подтверждено, что для игрока (`ship=0xb`) звук `jump_in.wav` играет ровно **1 раз**, а дополнительные звуки издают входящие одновременно NPC-напарники звена (`0xd`, `0xe`, `0xc`, штатное поведение оригинала).

## Текущий прогресс (`v0.5.136`)

- **Второй фикс краша `LocalNebulaCloudsUpdate` (`Clouds->ZonePtr`, `v0.5.136`):**
  - `src/freelancer/Client/cli_nebula.cpp:744`: заменён сырой `*(Universe::IZoneImmersion const**)(C + 0xc4)` на именованное поле `Clouds->ZonePtr` (как в строках 919 и 1938). Устранён краш в `v0.5.135` (`PC=+0xcc2a4 FAR=0x5d`). Проверено, что других сырых чтений указателей из `FNebulaClouds::Raw` в `cli_nebula.cpp` не осталось.

## Текущий прогресс (`v0.5.135`)

- **Уменьшенная точка миссии / рамки контактов (`scratchVb_` в `RPSDL`), краш туманностей (`PuffTable`) и диагностика двойного звука торгового пути (`v0.5.135`):**
  - `src/RPSDL/RPSDL.h`, `src/RPSDL/RPSDL.cpp`: добавлены `scratchVb_` и `ResolveVb()` для sentinel-хэндла `(void*)(intptr_t)-1` в `CopyVertices`, `SelectVb`, `LockVb`, `UnlockVb`, `ResizeVb`, `GetVbInfo`, `IsVbValid` и `DrawIndexedPrimitive` (по аналогии с `scratchIb_` / `ResolveIb()`). Ранее `FlushImmedBatch()` (`Win3DImmedDrawLine`) отбрасывался с `GR_GENERIC`, из-за чего не рисовались уменьшенная точка миссии (`DrawWaypointMarker`), невыделенные рамки контактов (`DrawContactBracket`) и маркеры упреждения (`DrawLeadMarkers`).
  - `src/freelancer/Client/cli_nebula.cpp`: в `LocalNebulaCloudsUpdate` (строка 644) заменён сырой `*reinterpret_cast<unsigned char***>(C)` на `reinterpret_cast<unsigned char**>(Clouds->PuffTable)` с null-guard — устранён краш после 12м41с в `v0.5.134` (`PC=+0xcbf84 FAR=0xf50464c20`).
  - `src/freelancer/Client/tradelane_fx.cpp`, `src/freelancer/Client/hud_maneuvers.cpp`: при `bPreservedEnterDone` сохраняется и бит `0x01` (splash) вместе с `0x02` после `&= 0xfau`; добавлены компактные временные логи `[TL]` / `[Maneuver]` для точного определения источника двойного звука при стыковке с торговым путём.

## Текущий прогресс (`v0.5.134`)

- **Ворота док-станции (`_itoa` radix 24), стёкла кораблей (`FIbScratch::Bias` + `RPSDL` cubemap/Stage 1), 3D-маркер миссии и двойной звук торгового пути (`v0.5.134`):**
  - `src/compat/windows.h`: реализовано полноценное форматирование произвольного основания `2..36` в `_itoa` / `_ltoa` / `_ultoa` через `FlFormatUnsignedRadix`. Ранее `_itoa((int)Id, Phy.Name, 0x18)` печатал десятичный `%d` (10–12 байт), переполняя `PhySys::CreateParms::Name[8]` прямо в `bHasInertia`/`Inertia` (для `CSolar` давало `+INF`/`NaN` инерцию и ломало позы всех 4 подвижных створок `dock1a/2a/1b/2b_lod1`).
  - `src/flmaterials/MaterialImpl.cpp`: в `FlmMeshDrawPass` (строка 1498) и `FMaterialImpl::DrawShadow` (строка 3924) заменено сырое `+ 4` на `static_cast<const FIbScratch*>(Submit->IbWrapper)->Bias` (на LP64 `Bias` лежит на `+8`). Чинит битую геометрию стёкол (`KindGlass`/`KindEnvMap`), `KindColorize` (3D фиолетовый маркер миссии `3dnavpoint.3db`), `KindHudIcon`, `KindHudAnim`, `KindEngineGlow`, `KindPlanetWater` и `DrawShadow`.
  - `src/RPSDL/TexDecode.*`, `src/RPSDL/RPSDL.*`: добавлено декодирование 6-гранных DDS cubemap (`DecodeDdsCubemap`), `GL_TEXTURE_CUBE_MAP` в `FRPSDL::LoadCubemap` + резервный `whiteCubeTex_`, расчёт `vRefl` в вершинном шейдере, и поддержка **Stage 1** (2D и cubemap на отдельных texture unit `GL_TEXTURE0..3`).
  - `src/freelancer/Client/tradelane_fx.cpp`: в `TradeLaneRingSideCommand` добавлена проверка `traverse_rings` (с инверсией `bDirection` при отсутствии кольца, как в `ResolveLaneStart`); в `TradeLaneStartCommand` сохраняется бит `TlShipFlags185 & 2u` при переключении `Old != NewRing` на том же кольце — устранён повторный запуск `basic_tl_ship_enter` (`jump_in.wav`).

## Текущий прогресс (`v0.5.133`)

- **Фикс ложного порога указателя `< 0x100000000ULL` в `Watchable` / `BaseWatcher` (`BUG-012`, `v0.5.133`):**
  - `src/Common/common_watchable.cpp:49`, `src/Common/common_basewatcher.cpp:104`: порог снижен с `< 0x100000000ULL` до `< 0x10000ULL`. При ASLR-размещении кучи Switch ниже 4 ГБ (`0x65f14000`, `0x6db6aed0`) `Watchable::unwatch()` преждевременно прерывал отвязку, оставляя висячий `Node->Watched` и вызывая краш в `BaseWatcher::set` из `ScanList::add_in_range` (`FAR=0x3f80000000000008`).

## Текущий прогресс (`v0.5.132`)

- **Фикс сырых x86-смещений `DockBehavior` для стыковочных колец и станций (`v0.5.132`):**
  - `src/Common/common_dockbehavior.cpp`, `src/include/common_dockbehavior.h`: в `DockBehavior::EnterState` заменены 3 обращения `RawAt(0x430)` на `std::memcpy(&SubObjectA.Offset4c, Opaque430, sizeof(SubObjectA.Offset4c))` и `RawAt(0x40c)` (`case 9`) на `Orient40c`; удалён неиспользуемый хелпер `RawAt()`. На LP64 сырые смещения `0x430`/`0x40c` попадали не в те поля и ломали заход/ориентацию при стыковке с кольцами планет и станциями.

## Текущий прогресс (`v0.5.131`)

- **Фикс потери стартовых диалогов миссий при выходе в космос (`v0.5.131`):**
  - `src/freelancer/Client/hud_comm.cpp`: очистка `G_CommInboxPlayer.Count` / `G_CommInboxOther.Count` перенесена из `HUD_Receiver::Init()` в `HUD_Receiver::~HUD_Receiver()` под `#ifdef FL_PORT`. В синхронном SP-loopback `PlayerLaunch` отправляет `SpaceEnter` (и стартовые `Act_StartDialog` / `Act_SendComm`, например `w_tutorialsave` → `dlg_0440_0470`) **до** создания `HUD_Receiver` в `InitPlayerCockpitSlice()`, поэтому `Init()` затирал очередь сообщений и ломал переключение точек миссии (`com_0480` и далее).
  - Удалены временные диагностические логи `[CommDbg]`.

## Текущий прогресс (`v0.5.130`)

- **Фикс краша `std::list::erase(begin())` на пустом `RecentHails` (`v0.5.130`):**
  - `src/Content/Gcs.cpp`: в `FGcsDockHailHandler::HandleMessage` добавлена проверка `!RecentHails.empty()` перед `RecentHails.erase(RecentHails.begin())` (устранён краш в `std::__detail::_List_node_base::_M_unhook()`, `FAR=0x1001`, появившийся после фикса `AUD-006`). Заодно убрано усечение `&RecentHails.back()` в `Timer.Param2`.

## Текущий прогресс (`v0.5.129`)

- **Фикс краша при попадании в динамический астероид (`v0.5.129`):**
  - `src/freelancer/Client/cli_asteroid_dynamic.h`, `cli_asteroid_dynamic.cpp`: в `FCliDynamicAsteroidGameobj::GetOwner`/`SetOwner` убрано 8-байтное `memcpy` указателя `FCliDynamicAsteroid*` поверх 1-байтного поля `bWatchListed` (под `#ifdef FL_PORT` добавлено отдельное поле `OwnerPtr`). Устранён краш в `FCliDynamicAsteroidGameobj::Slot194` (`FAR=0x1001ee048e8`). Проверено: `v0.5.128` стабильно отработала **6м17с** в M01A (торговый маршрут + бой с пиратами).

## Текущий прогресс (`v0.5.128`)

- **Фикс краша `FSpatialSource::GetPosition` на торговом маршруте (`v0.5.128`):**
  - `src/freelancer/Client/tradelane_fx.cpp`: в 5 вызовах `CliCreateEffectOneShotOn` / эффектов торгового пути (строки 541, 580, 662, 704, 896) заменены `static_cast<int>(Index)` на `static_cast<intptr_t>(Index)` — устранён краш в `FEngineObject::GetInstanceTransform` (`X1=0x292c7ac0` вместо `0x25292c7ac0`), когда корабль (игрока или NPC) входил в кольцо торгового маршрута.

## Текущий прогресс (`v0.5.127`)

- **Фикс `Excessive sizelevel` и краша `IVP_VHash::RemoveElem` (`BUG-OPEN-005`, `v0.5.127`):**
  - `src/IVP/ivp_physics/ivp_ov_element.cpp`: защита границ таблицы в `ScaleAt`/`CellSizeAt` через `std::ldexp`, перевод сдвигов в `cell_contains`/`cell_overlaps` на `int64_t` (с guard для `LevelDelta < 0` / `>= 61`), ограничение роста `grow_root` в `insert_ov_element` на `LevelPlus1 >= 0x28` под `#ifdef FL_PORT`.
  - `src/IVP/ivp_utility/ivp_vhash.cpp`: под `#ifdef FL_PORT` при отсутствии ключа в `IVP_VHash::RemoveElem` выводится диагностический лог и возвращается `nullptr` вместо намеренной записи в `0x0`.

## Текущий прогресс (`v0.5.126`)

- **Фикс краша при входе в прыжок/туннель и остатков усечения `IFLAppearance` (`v0.5.126`):**
  - `src/freelancer/Client/jump_effect.cpp`: в `AttachCompanionToShip` параметр `Index` расширен с `int` до `intptr_t` — устранён краш в `FEngineObject::GetInstanceTransform` из `FSpatialSource::GetPosition` (`X1=0x40daa440` вместо `0x4340daa440`).
  - `src/freelancer/Client/client_equip_fx.h`, `client_equip_fx.cpp`, `space_scene_obj_draw.cpp`: `RemoveAppearanceInstanceValue` переведён с `int` на `intptr_t` (дочищен хвост `AUD-030`).

## Текущий прогресс (`v0.5.125`)

- **Фикс стыковки с торговым маршрутом и проверок знака `char` на AArch64 (`v0.5.125`):**
  - На AArch64 тип `char` беззнаковый, поэтому `static_cast<char>(StateFlags32c) < 0` всегда был `false` (торговые кольца `0x80` обрабатывались как обычная стыковка `SlotMode = 0` вместо `SlotMode = 2`, вызывая «стыковка запрещена»).
  - Исправлено на `signed char` в:
    - `src/Common/common_dockbehavior.cpp` (3 места: строки 1434, 1484, 1591);
    - `src/SoundStreamer/SoundStreamer.cpp` (строка 1416 — цикл `PumpStreams`);
    - `src/freelancer/Client/texture_panels.cpp` (строка 101 — `FvfDiffuseNormalBytes`);
    - `src/luaprofile/luaprofile.cpp` (строка 178).

## Текущий прогресс (`v0.5.124`)

- **Закрытие всех 36 находок из `docs/LP64_AUDIT.md` (`v0.5.124`):**
  - **P0 (`AUD-001`–`AUD-005`, `AUD-017`, `AUD-032`):**
    - `src/flmaterials/MaterialImpl.cpp`: в `BindEnvMap` заменён сырой `Context + 0x1c` на `static_cast<const FMaterialSubmitContext*>(Context)->ReplacedMaterial`.
    - `src/freelancer/Client/client_cliobj.cpp`: удалены `CliRedefineTwoDwords`/`CliRedefineFirstDword` со смещением `+0x54`; `Redefine` в `FCliEQThruster`, `FCliSolar`, `FCliRepairDroid`, `FCliShieldGenerator` копируют именованные поля.
    - `src/EngBase/EngBase.cpp`: `uint32_t` вместо `unsigned long` в `ChannelRelocatedKey`, `ChannelArchetypeCollectRange`, `ChannelArchetypeCollectAt`; безопасный возврат `-1` под `#ifdef FL_PORT` в `ChannelCreateTyped` (без `Owner + 0x24`).
  - **P1 (`AUD-006`–`AUD-016`):**
    - `src/Server/server_pub.cpp` + `src/include/common_server_controller.h`: полная 64-битная структура `FPhantomTouchEvent` в `Server_PumpPhantomEvents`.
    - `src/include/content.h` + `src/Content/Story.cpp` + `src/Content/StoryMissions.cpp`: вынесен `FStoryOnLoadCreateParms`, в `FGenericMission` читается `GenericMissionPath` вместо `Parms + 0xc`.
    - `src/freelancer/Client/cli_projectile_fx.cpp`: `CopyOwnerOrientation` использует `OwnerObj->get_orientation()` вместо `OwnerObj + 8`.
    - `src/freelancer/Client/sound_archetype.h` + `menu_sound_arch.cpp` + `voice_profiles.h`: добавлен `Archetype::ISound::GetIdentityId()` вместо чтения `+4`.
    - `src/freelancer/Client/client_gameobj.cpp`: `WatchedGameobj` исправлен на `- sizeof(void*) * 2` и `G_GameobjWatchList` переведён на Construct-On-First-Use.
    - `src/freelancer/Client/hud_target.cpp` + `hud_contact_list.cpp`: `CShip::GroupId` вместо `Ship + 0x1b4`.
    - `src/alchemy/alchemy_ramp.cpp` (`uint32_t OutBits`) и `alchemy_appearances.cpp` (`int32_t Bits`/`GuessBits` в `RetailInverseSqrt`).
    - `src/freelancer/Client/nn_mission_vendor.cpp` + `nn_news.cpp`: шаг `sizeof(uintptr_t)` в `RowDword`.
  - **P1/P2 графика и карта (`AUD-018`–`AUD-021`, `AUD-034`):**
    - `src/RPSDL/RPSDL.h` + `RPSDL.cpp`: в фрагментный шейдер добавлены операции/аргументы стадии 0 (`COLOROP`, `COLORARG1/2`, `ALPHAOP`, `ALPHAARG1/2`, `D3DRS_TEXTUREFACTOR`) и защита `whiteTex_` при отсутствии UV/текстуры; поддержан `D3DRS_ALPHAFUNC` (все 8 сравнений); добавлены `GL_SRC_ALPHA_SATURATE` и `D3DRS_BLENDOP` (`glBlendEquation`); реализован `glScissor` в `ClearBuffers`.
    - `src/freelancer/Client/nn_navmap_draw.cpp`: добавлен RAII-гард `FNavMapDrawGuard` в `DrawZoneShading`, `DrawTerrainPatches`, `DrawTradeLanes`.
  - **P2 (`AUD-022`–`AUD-036`):**
    - Исправлены 8 `memcpy` 4B overread (`unsigned long` → `uint32_t`) в `gf_character_object.cpp`, `gf_object_ship.cpp`, `list_box.cpp`, `nn_story_star.cpp`, `nn_text_control.cpp`, `ui_scroll.cpp`, `alchemy_genericfx.cpp`.
    - `IFLAppearance` (`SetInstanceValue`/`GetInstanceValue`/`RemoveInstanceValue`), `FlmLookupIdValue` и карта `FlmIdValues()` переведены с `int` на `intptr_t`.
    - `Rank = 0` в `client_iclient.cpp`; удалены мёртвые x86-хелперы `CastToShip` и `GetEquipManager`; убрано усечение указателя в `ThornScene.cpp` (`SaveBufAppendIntegerAsDouble`).
    - На Construct-On-First-Use переведены `ClientFuseDB::Fuses`, `FuseDB::m_FuseINIFiles`, `StyleCollection::mStyles`, `G_FontList`, `G_StoryStarHistory`, `G_StoryStarPending`, `G_StoryStarLastObjective`.
  - Сборка `build_switch/freelancer.nro` успешна (код 0). Ожидается визуальная проверка на Switch (стрельба / карта брифинга / звук / окно предпросмотра корабля).

## Текущий прогресс (`v0.5.123`)

- **Звук стрельбы игрока, LP64-фиксы `alchemy`, диагностика выстрелов и карты (`v0.5.123`):**
  - `src/freelancer/Client/menu_sound_arch.cpp`: в `FSoundSource::GetMaxDistance` добавлен fallback `Scale = 1.0f` при `GetPerfOptionSlot(2) <= 0.0f` (ранее при нулевом/отсутствующем `SOUND_MAX_DIST_SCALE` в `PerfOptions.ini` 3D-выстрелы игрока отсеивались в `ComputeMixerScore` с `MixerScale = FLT_MAX`).
  - `src/freelancer/Client/cli_projectile_fx.cpp`: в `CliLauncherFireProjectiles` исправлено приведение `static_cast<IObjRW*>(Launcher->Host)`.
  - `src/alchemy/alchemy_appearances.cpp`: исправлены 4 LP64 overread в `std::memcpy` (`sizeof(float)` вместо `sizeof(unsigned long)` при копировании `float` в `unsigned long` в `DrawOrEnqueue`, `EmitOne`, `Pad5`, `ComposeNodeTransform`).
  - Удалены все временные `#ifdef FL_PORT` диагностические логи (`[FireSoundP]`, `[SmPlayerFire]`, `[SmPlayerPlay]`, `[MixPlayer]`, `[MixPlayerInRanked]`, `[AlQuad]`, `[NavMapTL]`, `[NavMapState]`, `[NavMapDbg]`, `[BeamFlush]`, `[DegEO]`, `[DegMat]`, `[CWBad]`, `[AimDbg]`, `[TFBAD]`, `[FireInput]`, `[TryFire]`).
  - **Оставшиеся известные визуальные проблемы для следующей итерации:** белая прямоугольная вспышка на пол-экрана/весь экран при стрельбе и фиолетовый треугольник поверх карты брифинга.
- **Стыковочные врата и стрельба во все стороны (`v0.5.121`–`v0.5.122`):**
  - `src/freelancer/Client/character_select_equip.cpp`: в `InitCreateParmsScratchRetail` заменён 32-битный цикл по `unsigned* Words` (с захардкоженными смещениями `Words[3/7/0xb/0xf]`) на `*static_cast<CSimple::CreateParms*>(ParmsBytes) = CSimple::CreateParms{};` — на LP64 старые смещения портили `ObjDb`, ставили `Pos.y = 1.0f` и записывали вырожденную матрицу `[0 0 1 | 0 0 0 | 1 0 0]` вместо единичной. Проверено на Switch: 3D-геометрия стыковочных врат восстановлена, стрельба работает в верхней и нижней частях экрана.
  - `src/Common/common_cegun.cpp`: добавлен `DALib::Engine->UpdateInstance((void*)Root, 0, nullptr);` в `CEGun::ComputeTurretFrame()`.
- **Стабильность боя M01A (`v0.5.119`–`v0.5.120`):**
  - `src/include/common_systemmanager.h`: расширены inline-буферы `BestCandidateWatcherBytes` и `TargetWatcherBytes` с `8` байт до `alignas(BaseWatcher) unsigned char ...[sizeof(BaseWatcher)]` (16B на LP64) — устранён краш в `BaseWatcher::set`.
  - `src/Common/common_sysmgr_timertable.cpp`: sentinel `8` → `sizeof(void*) * 2`.
  - `src/Common/common_launchbehavior.cpp`, `common_behaviormanager.cpp`, `common_cedroppers.cpp`: заменены оставшиеся 4 захардкоженных `Watchable - 8` на `ObjRwFromWatchable(...)` — устранён краш `PC=0x0 LR=GetObjectTypeOrZero`; проверено: 3+ мин боя M01A с 0 крашей.
- **Фиксы боя M01A / AI-стрельбы, стыковочных врат и материалов (`v0.5.118`):**
  - `src/include/common_cobjdb.h` + `common_cescanner.cpp` + `common_aiintercept.cpp` + `common_casteroid.cpp` + `server_loot.cpp`: введена общая LP64-безопасная структура `FObjDbIterState { void* Cursor0; void* Cursor1; unsigned int Mask; }` (24B вместо 12B) — исправлен поиск кораблей в `CEScanner::scan_for_types` (ранее NPC не видели цели и не стреляли, из-за чего в M01A не срабатывали `Cnd_ProjHit` на `r_cruiser` и не запускалась битва), поиск стыковочных колец (`FindObjectDockingAtBase`), обновление астероидов и лута.
  - `common_cegun.cpp`: `JointWindowContains(long EngineIndex, ...)` вместо `int` (устранено 32-битное усечение 64-битных `FEngineInstance*` в `CEGun::CanPointAt`).
  - `common_systemmanager_internal.h` + `common_cescanner.cpp` + `common_dockbehavior.cpp`: заменены захардкоженные `Watchable` sentinel `8` на `sizeof(void*) * 2`.
  - `common_dockbehavior.cpp`: `DockBehavior::OnWatchedObjectDestroyed` переведён с `Message + 4` на `FBehaviorManagerEvent`.
  - `common_csolar.cpp` + `EngBase.cpp`: выровнены sentinel `-1` / `static_cast<unsigned long>(-1)` в `AnimationPlayScript` / `AnimationEvalPlayback` и проверках `CSolar`.
  - `client_equip_fx.cpp`: `long const Id = GetId()` в `FTradeLaneRingChannel::Tick` и `CompanionTailBase(Comp)` в `FCliShieldEquipFx::OnNotify`.
  - `src/flmaterials/MaterialImpl.cpp` + `FLAppearance.cpp`: заменены 8-байтные записи `unsigned long` в 4-байтные слоты вершин (позиция/цвет/UV) на `uint32_t`.
  - `client_mesh_load.cpp`: добавлено обнуление `OutAabb` в `ClientMeshQueryAabb` (защита от раздутых AABB в верхнем HUD).
  - `space_camera_game.cpp` + `cli_projectile_fx.cpp`: добавлены временные лимитированные `#ifdef FL_PORT` логи `[FireInput]` и `[TryFire]` для диагностики стрельбы в верхней половине экрана на Switch.
- **Юридическая очистка репозитория и замена ассетов (`v0.5.117`):**
  - Из дерева и истории `master` удалены оригинальные бинарники, иконки, тексты и конфиги Microsoft (`EBUEula.dll`, `EULA.RTF`, `EXE/gundll.dll`, `src/Resources/`, `ICON103_1.ico`, `ICON128_1.ico`, `DACOM.INI`, `freelancer.ini`, `dacomsrv.ini`, `flconfigdatabase.txt`, `NewPlayer.fl`, `MPNewCharacter.fl`, старый `bin/icon.jpg`); локальные копии конфигов сохранены вне Git в `EXE/`.
  - Сгенерированы 100% оригинальные иконка NRO (`bin/icon.jpg`, 256×256 baseline JPEG) и заставка экрана загрузки (`bin/switch_splash.tga`, 1280×720 32-bit BGRA TGA).
  - `src/compat/fl_vfs.cpp`: добавлен поиск конфигов пользователя в `<root>/EXE/` (шаг 4c до `romfs:/`).
  - `src/ReadFile/ReadFile.cpp`: в `JoinRoot` под `FL_PORT` пути с префиксом устройства (`:/`, напр. `romfs:/switch_splash.tga`) трактуются как абсолютные.
  - `src/freelancer/Client/engine_init.cpp`: на Switch используется `romfs:/switch_splash.tga` (с fallback на `Interface/Intro/images/startupscreen_1280.tga`).
  - `src/freelancer/CMakeLists.txt`: `FL_SWITCH_VERSION` → `0.5.117`, NACP title → `"Freelancer Port"`, очистка `romfs/` перед сборкой и упаковка только собственных файлов порта (`sw_test.ini`, `TestFlight.fl`, `switch_splash.tga`).
  - Обновлены `.gitignore`, `LICENSE`, `README.md`, `README.ru.md` (явная область действия лицензии и дисклеймеры по товарным знакам Microsoft/Nintendo).
- **Улучшения запуска и меню (`v0.5.116`):**
  - `loading_screen.cpp` + `engine_init.cpp` + `dataconfig_progress.cpp` + `client_state.cpp`: отключён `D3DRS_CULLMODE` (а также `D3DRS_ALPHATESTENABLE`, `D3DRS_FOGENABLE` и `D3DTSS_TEXTURETRANSFORMFLAGS`) в `DrawPortLoadingOverlay()` — исправлено отсечение панели/полосы загрузки под `Win3DSetOrtho2D()`; поправлен `SplashPath` под `DALib::Data` (без `../Data/`) и локализованы все подписи загрузки на русский (`StepCount` выровнен по `95` записям `[Data]` в `bin/freelancer.ini`).
  - `bin/icon.jpg` + `src/freelancer/CMakeLists.txt`: сгенерирована квадратная иконка `256×256` baseline JPEG с логотипом **Freelancer** из `startupscreen_1280.tga` и вшита в `freelancer.nro` через `elf2nro --icon=...`; `FL_SWITCH_VERSION` поднята до `0.5.116`.
  - `login_mgr.*` + `menu_enter_state.cpp` + `type_select.cpp`: добавлен `FindLatestSaveCharacter()` (по 64-битной метке `FILETIME`, исключая `Restart.fl`) и 5-я кнопка **«Продолжить»** (`0x1a`) в главном меню Switch — загружает самое свежее сохранение или отображается неактивной (`bUsePalette = 0`), если сохранений нет.
- **LP64-фиксы для New Game (до `v0.5.38`):**
  - Исправлены 21 баг переполнения кучи/inline-буфера в `IVP` (включая `IVP_OV_Element`), `star_sphere`, `cli_nebula`, `scroll_control`, `engine_light`, `common_sysmgr_timertable`, `nn_mission_vendor`, `nn_news`, `nn_navmap_panels`; расширены `ConnectionIndex`/`EngineIndex`/`AnimIndex` до `long`; добавлены `CliObjBaseTailOffset()` / `CliEQThrusterHpOffset()`. Временный трекер `--wrap=malloc` удалён.
  - В `v0.5.24`–`v0.5.38`:
    - `client_cliobj.*` + `client_gameobj.cpp` + `cli_projectile_fx.cpp` + `tradelane_fx.cpp` + `flash_light.cpp` + `client_equip_fx.cpp` + `cli_tractor_beam.cpp`: `FCliObj::PadTail[4]`, `CliShipPilotMesh()`/`CliShipCockpitIni()`, все сырые чтения `Archetype::ICliObj*` (`Companion`) переведены на `CliObjBaseTailOffset()`.
    - `particle_effect.cpp` + `cli_projectile_fx.cpp` + `server_cobject.h` + `PatrolGuides.cpp` + `cli_asteroid_med.cpp` + `texture_shapes.cpp`: исправлены `void*[4]` companion, `FGameobjEffectListStorage*`, `EQInfo::CargoOut` (32B), `MapAt08`/`ShapeDbE0` (heap pointer через `memcpy`).
    - `engbase.h` + `cli_projectile_fx.cpp`: убран 8-байтный stack overread в `AsOpaqueDword(float)` и 64-битное усечение `RootIndex` в `PlayScript` — **полностью пройдены `EquippedObjRebuildEquipFx`, `SetJumpState` и `AttachPilotMesh`**.
    - `common_*behavior.h` + `common_behavior.cpp` + `common_behaviortypes.cpp`: нормализован `Opaque18` во всех 21 подклассах `Behavior`, все 12 raw-offset методов `Behavior` переведены на `FBehaviorBaseLayout` (ранее `ConstructBase` перезаписывал vptr!), `SlotArrayOf(Context)` переведён на `IBehaviorManager::Pathfind`.
    - `common_iface.h` + все `Watchable` `+ 8`/`- 8`/`kWatchableOffset`: исправлены **все** захардкоженные 32-битные смещения `Watchable` (`+ 8` → `+ sizeof(void*) * 2` и `- 8` → `- sizeof(void*) * 2`, которые перезаписывали `IObjAffect` vptr у `FClientShipGameobj` в `effect_base.cpp:196`!).
- **Меню, UI и ввод (`v0.5.22`–`v0.5.23`):**
  - `rich_text_win.cpp`: формула NDC → экран в `BaseRichTextWin::EnsureSurface()` исправлена под OpenGL-проекцию `RPSDL` (текст в «Загрузках» и «Настройках» рисуется).
  - `RPSDL.cpp`: исправлена `FRPSDL::GetDisplayModeEnum` под 24-байтную `FPipelineDisplayMode` (устранён вылет при открытии «Настроек»).
  - `CMakeLists.txt` + `widescreen.h`: включён `FREELANCER_WIDESCREEN_SUPPORT` (Hor+ 16:9) и единая переменная `FL_SWITCH_VERSION` (`0.5.24`).
  - `menu_enter_state.cpp` + `type_select.cpp`: 3 кнопки в главном меню Switch (**Новая игра**, **Загрузить игру**, **Настройки**) и вывод версии `v0.5.24` в правом нижнем углу.
  - `common_rdlio.cpp`: добавлен лёгкий RDLX XML-парсер в `XMLReader::read_buffer` под `#ifdef FL_PORT` (фикс сырого `loc="center"/>` на кнопке «Главное меню»).
  - `SwitchInput.*` + `input_manager.cpp`: скрытие стрелки курсора при касании сенсора и появление только от стика; перенос синхронизации тач-координат до `ReadBuffered()` и удаление двойного прибавления дельты (`accumDeltaX_/Y_`).
- **Следующие шаги:** проверить `v0.5.116` на Switch (переработанные «Настройки»: вкладки **ОБЩИЕ**, **УПРАВЛЕНИЕ** со схемой Joy-Con, **АУДИО**, **ГЛАВНОЕ МЕНЮ**; сложность `0..3` и чувствительность стика), затем перейти к оставшимся задачам этапа 4.
- **Переработка экрана настроек (`v0.5.116`):**
  - `nn_preferences.h` / `nn_preferences.cpp`: под `#ifdef FL_PORT` скрыты вкладки **Производительность** (графика всегда 100% через `SeedGraphicsDefaults()`) и **Авторы**; вкладка **Управление** заменена на векторную голографическую схему Nintendo Switch Joy-Con (`ImmedBatchAddLine` в стиле NeuroNet) с номерами `1..15` и двухколоночной русской легендой; на вкладке **Общие** оставлены `Чувствительность`, вынесенная `Сложность` (`1407`, 0..3), `Подсказки`, `Всплывающие подсказки`, `Скрипты переходов`, `Кокпит`; на вкладке **Аудио** оставлены 3 ползунка громкости (без legacy `3D-ЗВУК`); кнопка «По умолчанию» не трогает графический пресет и не запускает смену видеорежима.
  - `SwitchInput.h` / `SwitchInput.cpp` / `input_manager.cpp`: ползунок `mouse_speed` подключён через `SwitchInput::SetSensitivity()` к скорости курсора в меню/HUD и радиусу отклонения стика в полёте.

---

## Этап 1 — Стабильность, жизненный цикл Switch и базовый вывод (`RPSDL`)

### T-001 — Исправить `SwitchOnAtExit`, вызов `SDL_Quit()` и буферизацию логов
- **Статус:** `done`
- **Приоритет:** Critical
- **Зависимости:** нет
- **Цель:** Устранить потенциальный бесконечный цикл дописывания `fl_switch.log` при аварийном выходе, обеспечить корректное завершение SDL при штатном выходе и снизить нагрузку на FAT32 от небуферизованного вывода.
- **Затронутые файлы:** `src/freelancer/main_port.cpp`
- **Критерии приёмки:**
  - Перед `consoleInit(nullptr)` в `SwitchOnAtExit()` `stdout` восстановлен на исходный дескриптор консоли (аварийный текст и дамп лога видны на экране Switch, а не дописываются обратно в `fl_switch.log`).
  - `SDL_Quit()` вызывается при **любом** завершении (включая `exitCode == 0`), до `romfsExit()`.
  - `stdout`/`stderr` переведены на строчную буферизацию (`_IOLBF`) или малый буфер с `fflush`/`fsync` на вехах инициализации и при ошибках.

### T-002 — Синхронизировать путь сохранений `SHGetSpecialFolderPathA` с `VFS_GetRoot()`
- **Статус:** `done`
- **Приоритет:** High
- **Зависимости:** нет
- **Цель:** Сделать так, чтобы профили и сохранения всегда писались в `<appDir>/saves` рядом с запущенным `.nro`, а не в захардкоженный путь `sdmc:/switch/freelancer/saves`.
- **Затронутые файлы:** `src/compat/shlobj.h`, `src/compat/fl_vfs.h`, `src/compat/fl_vfs.cpp`
- **Критерии приёмки:**
  - В `fl_vfs.h`/`.cpp` экспортируется `VFS_GetRoot()`.
  - `SHGetSpecialFolderPathA` формирует путь `<VFS_GetRoot()>/saves` и гарантирует рекурсивное создание каталогов для `My Games/Freelancer`.

### T-003 — Починить критические баги GLES2 в `RPSDL` (`uMVP`, `XYZRHW`, `glViewport`)
- **Статус:** `done`
- **Приоритет:** Critical
- **Зависимости:** нет
- **Цель:** Убрать невалидные для OpenGL ES 2.0 вызовы и обеспечить корректный вывод 2D-интерфейса и sub-viewport'ов.
- **Затронутые файлы:** `src/RPSDL/RPSDL.cpp`
- **Критерии приёмки:**
  - В `DrawGl` матрица `mvp` транспонируется в локальный столбец-мажорный `float mvpT[16]` и передаётся в `glUniformMatrix4fv(..., 1, GL_FALSE, mvpT)` (убрано невалидное для GLES2 `GL_TRUE`).
  - При флаге вершины `D3DFVF_XYZRHW` (`kFvfXyzRhw`) в `uMVP` загружается ортографическая проекция экранных координат `[vpX, vpX+vpW] -> [-1,1]`, `[vpY, vpY+vpH] -> [1,-1]`, `z: [0,1] -> [-1,1]`.
  - В `SetViewport` координата Y переворачивается для OpenGL: `glViewport(X, winH_ - (Y + H), W, H)`.

---

## Этап 2 — Загрузка данных (`DATA/`), файловый маппинг и 64-битные ошибки (AArch64 LP64)

### T-004 — Починить `CreateFileMappingA`, `MapViewOfFile` и `UnmapViewOfFile`
- **Статус:** `done`
- **Приоритет:** Critical
- **Зависимости:** нет
- **Цель:** Устранить чтение закрытых файловых дескрипторов, гонки смещения чтения и тихий возврат неинициализированной памяти, из-за которых INI-файлы (`SOLAR`, `SHIPS`, `UNIVERSE`, `FX`, `INTERFACE`) открываются без заголовков.
- **Затронутые файлы:** `src/compat/fl_win32_file.cpp`
- **Критерии приёмки:**
  - `CreateFileMappingA` дублирует fd через `dup(fileH->fd)` (и закрывает его в `CloseHandle` для `HandleType::Mapping`), а также поддерживает анонимный маппинг для `INVALID_HANDLE_VALUE` через `calloc`.
  - `MapViewOfFile` использует `pread()` вместо `lseek`/`read` и проверяет `totalRead == len` (при ошибке/`n < 0`/коротком чтении логирует `errno`, `totalRead`, `len`, освобождает память и возвращает `nullptr`).
  - `UnmapViewOfFile` сбрасывает изменённые страницы на диск через `pwrite()` для `FILE_MAP_WRITE`.
  - Проверено на Switch, что `DATA/UNIVERSE/universe.ini`, `SOLAR/solararch.ini`, `SHIPS/shiparch.ini`, `INTERFACE/keymap.ini` либо корректно читаются, либо логируют точную причину I/O на SD-карте.

### T-005 — Починить 64-битные смещения структур и размеры аллокаций в клиенте
- **Статус:** `done`
- **Приоритет:** Critical
- **Зависимости:** нет
- **Цель:** Устранить ошибки доступа к полям по 32-битным смещениям и недоаллокации памяти под 64-битные структуры.
- **Затронутые файлы:** `src/freelancer/Client/menu_sound_arch.cpp`, `src/freelancer/Client/input_manager.cpp`, `src/freelancer/Client/main.cpp`
- **Критерии приёмки:**
  - `ArchResolveLod` в `menu_sound_arch.cpp` использует `Arch->Lod[Lod - 1]` (с проверкой `Lod <= 2`) вместо `Arch + 0x18 + Lod * 4`; из лога исчезает `unknown Sound archetype '0xbf800000'` / `lod2 = 0xbf800000`.
  - `LoadCursors` в `input_manager.cpp` выделяет `new FMouseCursor` / `operator new(sizeof(FMouseCursor))` вместо `operator new(0x90)` (реальный размер на LP64 — `0x98`).
  - Crash-block в `Client/main.cpp` не записывает 8-байтные `HANDLE`/`void*` по 4-байтным смещениям (`+0x10`, `+0x14`, `+0x1c`...).

### T-006 — Починить `wchar_t` (4B) vs UTF-16LE (2B) переполнения буферов и касты
- **Статус:** `done`
- **Приоритет:** Critical
- **Зависимости:** нет
- **Цель:** Устранить 2x переполнения кучи и искажение строк из-за того, что на Switch `sizeof(wchar_t) == 4`, а retail-буферы и ресурсы (`RT_STRING`, RDL) рассчитаны на 2-байтный UTF-16LE.
- **Затронутые файлы:** `src/freelancer/Client/ui_page_desc.cpp`, `src/freelancer/Client/font_string.cpp`, `src/freelancer/Client/ids_rdl.cpp`, `src/Common/common_marshalbuffer.cpp`, `src/Common/common_rdlio.cpp`
- **Критерии приёмки:**
  - В `ui_page_desc.cpp` и `font_string.cpp` выделение буферов под `wchar_t*` использует `sizeof(wchar_t)` вместо `* 2`.
  - В `common_marshalbuffer.cpp` чтение UTF-16 строки декодирует `uint16_t` в `wchar_t` корректной длины; `get_image(unsigned long*)` (и смежные методы) не оставляет старшие 4 байта неинициализированными на LP64.
  - В `ids_rdl.cpp` и `common_rdlio.cpp` нет прямого каста бинарного UTF-16LE в `wchar_t*` с вызовом `wcslen`/`wcsncpy` — используется явная конвертация `uint16_t <-> wchar_t`.

### T-007 — Починить сравнения 64-битных хэндлов/размеров с `0xFFFFFFFFu` и 32-битные обрезания указателей
- **Статус:** `done`
- **Приоритет:** Critical
- **Зависимости:** нет
- **Цель:** Исключить пропуск невалидных хэндлов `(unsigned long)-1` и повреждение 64-битных указателей при касте к `int`/`unsigned int`.
- **Затронутые файлы:** `src/SoundStreamer/SoundStreamer.cpp`, `src/RPSDL/RPSDL.cpp`, `src/freelancer/Client/space_scene_obj_draw.cpp` (и аудит остальных ~40 кастов указателей в `Client`/`Common`/`Thorn`)
- **Критерии приёмки:**
  - В `SoundStreamer.cpp` и `RPSDL.cpp` все проверки `unsigned long` хэндлов/размеров используют `static_cast<unsigned long>(-1)` (или `INVALID_FILE_SIZE`) вместо `0xFFFFFFFFu`.
  - В `space_scene_obj_draw.cpp` убрано обрезание `FEngineLight*` до `int` в пространственной сетке источников света; опасные 32-битные усечения указателей (в т.ч. `cargo_bar_control.cpp`, `nn_inventory.cpp`, `nn_navmap_update.cpp`, `wincontrol_base.cpp`, `common_scriptbehavior.cpp`, `ThornScene.cpp`) заменены на `uintptr_t`/индексы.

---

## Этап 3 — Статический реестр DLL и интеграция модулей Single-Player

### T-008 — Реализовать статический реестр модулей и экспортов в `src/compat`
- **Статус:** `done`
- **Приоритет:** Critical
- **Зависимости:** нет
- **Цель:** Заставить `LoadLibraryA` и `GetProcAddress` на Switch резолвить статически слинкованные модули (`freelancer`, `server.dll`/`rpclocal.dll`, `content.dll`) и подготовить CRT-шимы для `Server`/`Content`.
- **Затронутые файлы:** `src/compat/fl_compat.cpp`, `src/compat/windows.h`, `src/freelancer/Client/server_connect.cpp`
- **Критерии приёмки:**
  - В `fl_compat.cpp` реализована регистрация статических модулей (регистронезависимо по базовому имени) с уникальными sentinel `HMODULE` и таблицей `(HMODULE, procName) -> FARPROC` (с учётом Construct-On-First-Use).
  - Модуль `"freelancer"` / `"./freelancer"` зарегистрирован с `GetClientInterface` и `GetChatClientInterface`.
  - В `windows.h` добавлены безопасные шимы `strncpy_s` и `_TRUNCATE`.

### T-009 — Включить `-Wl,--gc-sections` и настроить стек/кучу `libnx`
- **Статус:** `done`
- **Приоритет:** Medium
- **Зависимости:** нет
- **Цель:** Включить удаление неиспользуемого кода линкером перед добавлением ~150K LOC новых модулей и проверить лимиты памяти NRO.
- **Затронутые файлы:** `switch.cmake`, `src/freelancer/main_port.cpp`
- **Критерии приёмки:**
  - В `CMAKE_EXE_LINKER_FLAGS_INIT` (`switch.cmake`) добавлен `-Wl,--gc-sections`.
  - Проверен размер бинарника `freelancer.nro` и при необходимости заданы параметры стека/кучи `libnx` с учётом больших стековых буферов и таблиц вселенной.

### T-010 — Интегрировать модуль `src/flmaterials`
- **Статус:** `done`
- **Приоритет:** High
- **Зависимости:** `T-008`
- **Цель:** Зарегистрировать 19 фабрик материалов и компонент движка `FLAppearance`.
- **Затронутые файлы:** `CMakeLists.txt`, `src/flmaterials/CMakeLists.txt`, `src/flmaterials/flmaterials.cpp`, `src/flmaterials/MaterialImpl.cpp`, `src/freelancer/CMakeLists.txt`, `src/freelancer/main_port.cpp`
- **Критерии приёмки:**
  - Заменена x86 `__asm`-вставка в `MaterialImpl.cpp` (`FlmWireColorByte`) на переносимый C++.
  - Добавлены `DllMain_flmaterials` / `Init_flmaterials()`, вызванная в `main_port.cpp` до `WinMain()`.
  - Из лога исчезает ошибка `aggregation of 'FLAppearance' [] returned [FAILED]`.

### T-011 — Интегрировать модуль `src/alchemy`
- **Статус:** `done`
- **Приоритет:** High
- **Зависимости:** `T-008`
- **Цель:** Включить систему эффектов и частиц (`Alchemy` + `FxRuntime`) и убрать ошибку `missing DA component (IAlchemy)`.
- **Затронутые файлы:** `CMakeLists.txt`, `src/alchemy/CMakeLists.txt`, `src/alchemy/alchemy.cpp`, `src/alchemy/alchemy_common.cpp`, `src/alchemy/alchemy_alchemy.cpp`, `src/alchemy/alchemy_effectobject.cpp`, `src/alchemy/alchemy_effectlibrary.cpp`, `src/freelancer/CMakeLists.txt`, `src/freelancer/main_port.cpp`
- **Критерии приёмки:**
  - В `alchemy_common.cpp` x86 `__asm`/SSE/CPUID заменены на `cosf`/`sinf`.
  - Все 7 `reinterpret_cast<unsigned int>` в `alchemy_*.cpp` заменены на `uintptr_t` или безопасные хэндлы.
  - Добавлена `Init_alchemy()` и вызвана в `main_port.cpp`.
  - Компоненты `Alchemy` и `FxRuntime` загружаются со статусом `[OK]`, `missing DA component (IAlchemy)` не возникает.

### T-012 — Интегрировать модуль `src/Deformable2`
- **Статус:** `done`
- **Приоритет:** High
- **Зависимости:** `T-008`
- **Цель:** Подключить скелетную анимацию персонажей и компонент движка `Deformable`.
- **Затронутые файлы:** `CMakeLists.txt`, `src/Deformable2/CMakeLists.txt`, `src/Deformable2/Deformable2.cpp`, `src/freelancer/CMakeLists.txt`, `src/freelancer/main_port.cpp`
- **Критерии приёмки:**
  - 32-битные pointer-sized `static_assert` в `Deformable2` защищены `#ifndef FL_PORT`.
  - Проверена обработка `D3DRS_INDEXEDVERTEXBLENDENABLE` / `D3DRS_VERTEXBLEND` / `SetWorldN` в `RPSDL` (без падений/ошибок).
  - Добавлена `Init_deformable2()` в `main_port.cpp`; компонент `Deformable` загружается со статусом `[OK]`.

### T-013 — Интегрировать `src/Server` напрямую в одном процессе (в обход `rpclocal`)
- **Статус:** `done`
- **Приоритет:** Critical
- **Зависимости:** `T-008`, `T-009`
- **Цель:** Подключить игровой сервер для одиночной игры, направив запросы `rpclocal.dll`/`Server.dll` напрямую в статический `Server`.
- **Затронутые файлы:** `CMakeLists.txt`, `src/Server/CMakeLists.txt`, `src/Server/IServerImpl.cpp`, `src/freelancer/CMakeLists.txt`, `src/freelancer/main_port.cpp`, `src/compat/fl_compat.cpp`
- **Критерии приёмки:**
  - `src/Server` компилируется под AArch64 без ошибок и линкуется в `freelancer_client`.
  - `DllMain` в `IServerImpl.cpp` изолирован под `FL_PORT` в `Init_server()`; в статическом реестре зарегистрированы `"server.dll"` и алиас `"rpclocal.dll"` с экспортами `GetServerInterface` и `GetChatServerInterface`.
  - Из лога исчезает `Connect - missing server exports in rpclocal.dll`, клиент успешно связывается с сервером (при обнаружении проблем реентерабельности `Server` ↔ `IClient` добавляется тонкая pointer-safe очередь).

### T-014 — Интегрировать `src/Content` (`Content.dll`)
- **Статус:** `done`
- **Приоритет:** Critical
- **Зависимости:** `T-008`, `T-013`
- **Цель:** Подключить контроллеры мира, спавна, баз и сюжетных миссий (`[Initial SP DLLs]`), чтобы запускалась New Game.
- **Затронутые файлы:** `CMakeLists.txt`, `src/Content/CMakeLists.txt`, `src/Content/Content.cpp`, `src/freelancer/CMakeLists.txt`, `src/freelancer/main_port.cpp`, `src/compat/fl_compat.cpp`
- **Критерии приёмки:**
  - `src/Content` собирается и линкуется в `freelancer_client`, `DllMain` переведён в `Init_content()`.
  - `"content.dll"` зарегистрирован в статическом реестре с `CreateInstance` и `DestroyInstance`.
  - `Server::Startup` успешно инстанцирует `GameSupport`, `SpaceSupport`, `BaseSupport`, `StoryLauncher`, `SpacePop`, `BasePop`; в New Game загружается первая сцена/база и космос.

---

## Этап 4 — Играбельность, ввод, звук, графика, синхронизация и порядок в репозитории

### T-015 — Подключить `SwitchInput` к Win32-сообщениям и режиму полёта
- **Статус:** `done`
- **Приоритет:** Critical
- **Зависимости:** нет
- **Цель:** Сделать игру управляемой с Joy-Con / Pro Controller и тачскрина как в меню, так и в космосе.
- **Затронутые файлы:** `src/InputSDL/SwitchInput.cpp`, `src/InputSDL/dinput_sdl.cpp`, `src/compat/windows.h`, `src/freelancer/Client/` (места переключения в режим полёта и текста)
- **Критерии приёмки:**
  - Реализована минимальная очередь Win32-сообщений (`PeekMessageA`/`GetMessageA`) с инъекцией клавиш от `SwitchInput` (`B` / `+` -> `VK_ESCAPE`, D-Pad, хоткеи, и экранная клавиатура `swkbdShow` при необходимости).
  - Клиент вызывает `SetMode(InputMode::Flight)`, `GetFlightState()` и `ConsumeMenuActions()` в космосе.
  - При отключении контроллера (`SDL_CONTROLLERDEVICEREMOVED`) сбрасываются оси/кнопки; обрабатываются `SDL_WINDOWEVENT` (`SIZE_CHANGED`, `FOCUS_LOST`) и `appletHook` (`OnOperationMode`, `OnFocusState`); `DrainPointerEvents()` не теряет избыточные события.

### T-016 — Починить звук и потоковое воспроизведение в `dsound_sdl.cpp`
- **Статус:** `done`
- **Приоритет:** High
- **Зависимости:** нет
- **Цель:** Устранить гонки данных в аудиопотоке, включить декодирование MP3-музыки/речи и уведомления стриминга.
- **Затронутые файлы:** `src/compat/dsound_sdl.cpp`
- **Критерии приёмки:**
  - Все мутаторы/геттеры (`Lock`, `Unlock`, `SetVolume`, `SetPan`, `SetFrequency`, `SetFormat`, `SetPosition`, `SetAllParameters`, `SetListener`, `GetStatus`, `SetNotificationPositions`) синхронизированы через `owner_->Mutex()`.
  - `MixInto` сигнализирует события `notifies_` при пересечении `dwOffset`, чтобы `SoundStreamer` не зависал.
  - В `acmStreamConvert` подключён MP3-декодер (`dr_mp3` или `minimp3`) вместо `memset(0)`.
  - `MixInto` учитывает ориентацию слушателя (`vOrientFront`/`vOrientTop`) для 3D L/R панорамирования; `MixAudio` переиспользует заранее выделенный буфер `accum_` без аллокаций в коллбэке.

### T-017 — Доработать Fixed-Function рендер, сжатие текстур и производительность `RPSDL`
- **Статус:** `done`
- **Приоритет:** High
- **Зависимости:** `T-003`
- **Цель:** Обеспечить корректное отображение 3D-сцены, эффектов и интерфейса на Tegra X1 с экономией RAM/VRAM.
- **Затронутые файлы:** `src/RPSDL/RPSDL.cpp`, `src/RPSDL/TexDecode.cpp`
- **Критерии приёмки:**
  - Реализованы `D3DRS_CULLMODE`, alpha-test (`discard` в фрагментном шейдере), туман (`FOG`), базовое освещение (`D3DRS_LIGHTING`/`lights_`/нормали), мультитекстурирование / `texTransform_` и мипмапы (`Level != 0`).
  - При наличии `GL_EXT_texture_compression_s3tc` DXT1/3/5 грузятся через `glCompressedTexImage2D` (с `TexDecode.cpp` как fallback) и нативные 16-битные форматы; `FTextureObj::rgba` освобождается после `glTexImage2D`.
  - Добавлен кэш GL-состояний, убраны лишние `glTexParameteri` на каждый draw, динамические буферы переведены на кольцевой `glBufferSubData`; исправлено освобождение `FRPSDL::Release()` и обработка смены разрешения 1280×720 ↔ 1920×1080 при докинге.

### T-018 — Починить VFS, синхронизацию, потоки и заглушки `src/compat`
- **Статус:** `done`
- **Приоритет:** High
- **Зависимости:** нет
- **Цель:** Ускорить работу с FAT32 на SD-карте, устранить риски дедлоков/падений в потоках и поправить оставшиеся Win32-заглушки.
- **Затронутые файлы:** `src/compat/fl_vfs.cpp`, `src/compat/fl_win32_sync.cpp`, `src/compat/fl_compat.cpp`, `src/compat/windows.h`
- **Критерии приёмки:**
  - `VFS_ResolvePath` проверяет `CaseCache()` до `StatExists`, кэширует отрицательные результаты и не дописывает `VfsRoot`/`romfs:/` перед путями с `":/"`.
  - В `fl_win32_sync.cpp` хэндлы валидируются через `SyncObjects()`; `CreateThread` задаёт стек (`>= 256 KB`), core affinity и уникальные `ThreadId`; `CloseHandle` делает `detach` вместо блокирующего `join`; `WaitForSingleObject` на потоке учитывает `dwMilliseconds`; `WaitForMultipleObjects` работает без 2ms-поллинга.
  - Поправлены `SearchPathA` (через `VFS_ResolvePath`), `_splitpath` (для `sdmc:/`/`romfs:/`), `GetTempPathA`, `MultiByteToWideChar` (UTF-8), `_swprintf`, заглушки реестра (`Reg*` в памяти/файле для account ID) и перенесён `g_StartTime` внутрь функции `timeGetTime()`.

### T-019 — Устранить нарушения Construct-On-First-Use (19 file-scope STL-глобалов)
- **Статус:** `done`
- **Приоритет:** Medium
- **Зависимости:** нет
- **Цель:** Полностью исключить риск Static Initialization Order Fiasco в статически слинкованном бинарнике.
- **Затронутые файлы:** `src/RendComp/VMeshLibrary.cpp`, `src/Common/common_renderdisplaylist.cpp`, `src/Common/common_textrender.cpp`, `src/freelancer/main_port.cpp`, файлы в `src/freelancer/Client/` (`client_fuse.cpp`, `font_string.cpp`, `best_path.cpp`, `chat_init.cpp`, `commodity_by_base.cpp` и др.)
- **Критерии приёмки:**
  - Все 19 file-scope `std::map`/`std::vector`/`std::string` и `g_StartTime` обёрнуты в accessor-функции с `static T& Instance()`.

### T-020 — Навести порядок в Git и `.gitignore`
- **Статус:** `done`
- **Приоритет:** Medium
- **Зависимости:** нет
- **Цель:** Зафиксировать всю проделанную работу по Switch-порту в Git и исключить случайный коммит гигабайтных дубликатов данных.
- **Затронутые файлы:** `.gitignore`
- **Критерии приёмки:**
  - В `.gitignore` добавлены `DATA 2/`, `src/DATA.zip` (и `build_switch/` при необходимости).
  - Новые и изменённые файлы Switch-порта (`CMakeLists.txt`, `switch.cmake`, `src/compat/`, `src/RPSDL/`, `src/InputSDL/`, `docs/`, `AGENTS.md` и правки в модулях) готовы к коммиту без мусорных артефактов.

### T-021 — Масштабирование и переработка HUD под экран и управление Nintendo Switch
- **Статус:** `todo` (отложено по решению пользователя)
- **Приоритет:** High
- **Зависимости:** `T-015`, `T-017`
- **Цель:** Увеличить слишком мелкий оригинальный Win3D HUD и сделать управление им удобным с Joy-Con / Pro Controller и сенсорного экрана (масштабирование угловых окон, шрифтов, радиальное колесо манёвров, опциональный 2D HUD-оверлей).

---

## Вопросы ко мне

1. **Содержимое `sdmc:/switch/freelancer/DATA/` на карте памяти Switch:** в логе `build_switch/fl_switch.log` файлы из `DATA/EQUIPMENT/` и `DATA/AUDIO/` прочитались успешно, а файлы из `DATA/SOLAR/`, `DATA/SHIPS/`, `DATA/UNIVERSE/`, `DATA/FX/`, `DATA/INTERFACE/` и `mouse.ini` открылись с 0 найденных секций (хотя в локальной папке `DATA/` на Mac они валидные). Нужно проверить на SD-карте, совпадают ли эти файлы с локальной `DATA/` или повреждены при копировании (а также проверить диагностику после исправления `MapViewOfFile` в `T-004`).
2. **Режим запуска на Switch (Title Override vs Applet Mode):** ориентируемся только на запуск через Title Override (полный доступ к RAM), или нужна поддержка Applet Mode с жёстким лимитом памяти?
3. **Оформление `.nro` (`NACP` и иконка):** оставлять дефолтную иконку `libnx` (`default_icon.jpg`) и текущие метаданные `"Freelancer"` / `"Digital Anvil / FreelancerDecomp"` / `"1.1.0"`, или подготовите кастомную иконку/подпись?
4. **Мультиплеер в будущем:** остаётся ли приоритетом строго Single-Player, или в дальнейшем планируется портировать `zlib`, `Remote*`, `FLServer` и `rpclocal`?
5. **Раскладка управления в полёте (`T-015`):** какую схему управления на Joy-Con / Pro Controller вы предпочитаете для `InputMode::Flight` (прицеливание правым/левым стиком, газ/стрейф, стрельба, круиз, наведение)?
