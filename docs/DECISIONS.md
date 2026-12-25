# Architectural Decisions — Freelancer Nintendo Switch Port

Этот документ фиксирует ключевые архитектурные решения порта и причины, по которым они приняты.

## 1. Статическая линковка DACOM-модулей через `Init_*()`
- **Решение:** На Nintendo Switch (`.nro` под `libnx`) все подсистемы движка собираются как `STATIC` библиотеки и регистрируются явно из `main_port.cpp` вызовами `Init_<module>()` до `WinMain()`, вместо динамической загрузки DLL через `dlopen` / `DACOM.INI [Libraries]`.
- **Причина:** Homebrew `.nro` не использует динамическую загрузку Windows DLL; ошибки `DACOM: AddLibrary: unable to find dll ...` в логе являются ожидаемым шумом при чтении `bin/DACOM.INI`, пока нужные компоненты зарегистрированы статически.

## 2. Статический реестр экспортов + PE `.rsrc` ридер для ресурсных DLL
- **Решение:** Для игровых модулей (`Server`, `Content`, `freelancer`) в `src/compat/fl_compat.cpp` используется статический реестр модулей/экспортов (`LoadLibraryA` / `GetProcAddress`), а для локализованных ресурсных DLL (`InfoCards.dll`, `MiscText.dll`, `NameResources.dll`, `EquipResources.dll`, `OfferBribeResources.dll`, `MiscTextInfo2.dll`) сохраняется парсер PE `.rsrc` секций (`src/compat/fl_pe_resources.cpp`).
- **Причина:** Кодовые DLL должны быть скомпилированы под AArch64 и слинкованы статически, тогда как ресурсные DLL содержат только данные (`RT_STRING`, HTML `0x17`) в UTF-16LE и могут читаться напрямую из `DATA/` или `EXE/` через VFS.

## 3. Прямая связь `Server` ↔ `IClientImpl` в одном процессе (обход `rpclocal`)
- **Решение:** Для одиночной игры `src/Server` и `src/Content` линкуются напрямую, а запросы к `"rpclocal.dll"` / `"server.dll"` перенаправляются через статический реестр экспортов на `Server` (`GetServerInterface`, `GetChatServerInterface`). Модуль `src/rpclocal` не портируется на текущем этапе.
- **Причина:** `rpclocal` является внутрипроцессным RPC-маршалером для Windows и содержит 293 `static_assert`, x86 `__asm`, 48 кастов указателей в 32-битный `unsigned int` и конфликты символов с `Server`/`freelancer`. Клиент (`server_connect.cpp`) уже поддерживает прямую работу с `Server.dll`.

## 4. Отказ от портирования `src/movie` и `src/zlib` для Single-Player
- **Решение:** `src/movie` и `src/zlib` не включаются в Switch-сборку; физика `src/IVP` уже вкомпилирована в `src/Common`.
- **Причина:** `src/movie` зависит от Windows DirectShow/VfW/OLE и DRM (`NtOpenFile` в `MovieCca.cpp`) для `.wmv` роликов, а `engine_init.cpp` уже корректно пропускает ролики при отсутствии экспортов `movie.dll`. `src/zlib` используется только в сетевом кодеке `CDPNetCodec` для мультиплеера DirectPlay (уже заглушен в `dalib_net_port_stub.cpp`).

## 5. Рендер поверх `SDL2` + `OpenGL ES 2.0` (`RPSDL`) вместо `RP8`/`RP9`
- **Решение:** Реализация `IRenderPipeline` выполнена в `src/RPSDL` на шейдерном GLES 2.0 поверх `switch-sdl2` и `EGL`/`GLESv2`.
- **Причина:** Direct3D 8/9 (`RP8`/`RP9`) недоступны на Horizon OS. Для производительности и экономии VRAM на Tegra X1 в `RPSDL` предусмотрено расширение через `GL_EXT_texture_compression_s3tc` с программным `TexDecode.cpp` в качестве fallback.

## 6. Construct-On-First-Use вместо file-scope STL-глобалов
- **Решение:** Все разделяемые мьютексы, мапы, строки и кэши, к которым обращаются декомпилированные модули (`Common`, `Client`) во время статической инициализации до `main()`, обязаны создаваться внутри функций-аксессоров (`static T& Instance()`).
- **Причина:** При статической линковке 20+ библиотек в один ELF порядок инициализации единиц трансляции не определён, что вызывает падения до входа в `main()` (Static Initialization Order Fiasco).

## 7. VFS с приоритетом `sdmc:` и fallback на `romfs:/`
- **Решение:** `src/compat/fl_vfs.cpp` разрешает пути без учёта регистра сначала относительно `VFS_GetRoot()` (`sdmc:/switch/freelancer/`), а при отсутствии — в встроенном `romfs:/` (куда `src/freelancer/CMakeLists.txt` упаковывает конфиги из `bin/`).
- **Причина:** Оригинальные INI-файлы Freelancer ссылаются на пути в произвольном регистре и со смешанными разделителями `/` и `\`, тогда как `sdmc:` (FAT32) требует нормализации, а `romfs:` гарантирует наличие базовых конфигов из коробки.

## 8. Оптимизация размера бинарника через `-Wl,--gc-sections`
- **Решение:** В `switch.cmake` компиляторные флаги `-ffunction-sections -fdata-sections` должны дополняться флагом линкера `-Wl,--gc-sections`.
- **Причина:** Без `--gc-sections` статическая линковка всех подсистем (`Common`, `Server`, `Content`, `alchemy`) удерживает в `.nro` неиспользуемый код и данные.
