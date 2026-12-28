#include "fl_compat.h"
#include "fl_bitmap_font.h"
#include <mutex>
#include <chrono>
#include <thread>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cwchar>
#include <algorithm>
#include <array>
#include <string>
#include <deque>
#include <unordered_map>
#include <vector>
#include <unistd.h>
#include <sys/stat.h>
#if !defined(_WIN32) && !defined(__SWITCH__)
#include <dlfcn.h>
#endif

struct NativeCriticalSection {
    std::recursive_mutex mutex;
};

namespace {

std::string NormalizeModuleBaseName(const char* path) {
    if (!path || !*path) return {};
    const char* base = path;
    for (const char* p = path; *p; ++p) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }
    if (!*base) return {};
    std::string out(base);
    for (char& ch : out) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return out;
}

struct StaticModuleRecord {
    std::string canonicalName;
    std::unordered_map<std::string, FARPROC> exports;
};

struct StaticModuleRegistry {
    std::mutex mtx;
    std::deque<StaticModuleRecord> records;
    std::unordered_map<std::string, StaticModuleRecord*> byName;
    std::unordered_map<HMODULE, StaticModuleRecord*> byHandle;
};

StaticModuleRegistry& GetStaticModuleRegistry() {
    static StaticModuleRegistry s_registry;
    return s_registry;
}

StaticModuleRecord* FindOrCreateStaticModuleLocked(StaticModuleRegistry& reg, const std::string& key) {
    auto it = reg.byName.find(key);
    if (it != reg.byName.end()) {
        return it->second;
    }
    reg.records.emplace_back(StaticModuleRecord{key, {}});
    StaticModuleRecord* rec = &reg.records.back();
    reg.byName[key] = rec;
    reg.byHandle[static_cast<HMODULE>(rec)] = rec;
    return rec;
}

} // namespace

extern "C" {

void InitializeCriticalSection(CRITICAL_SECTION* lpCriticalSection) {
    if (!lpCriticalSection) return;
    lpCriticalSection->native_mutex = new NativeCriticalSection();
    lpCriticalSection->lock_count = 0;
}

void DeleteCriticalSection(CRITICAL_SECTION* lpCriticalSection) {
    if (!lpCriticalSection || !lpCriticalSection->native_mutex) return;
    delete static_cast<NativeCriticalSection*>(lpCriticalSection->native_mutex);
    lpCriticalSection->native_mutex = nullptr;
    lpCriticalSection->lock_count = 0;
}

void EnterCriticalSection(CRITICAL_SECTION* lpCriticalSection) {
    if (!lpCriticalSection || !lpCriticalSection->native_mutex) return;
    static_cast<NativeCriticalSection*>(lpCriticalSection->native_mutex)->mutex.lock();
    lpCriticalSection->lock_count++;
}

void LeaveCriticalSection(CRITICAL_SECTION* lpCriticalSection) {
    if (!lpCriticalSection || !lpCriticalSection->native_mutex) return;
    lpCriticalSection->lock_count--;
    static_cast<NativeCriticalSection*>(lpCriticalSection->native_mutex)->mutex.unlock();
}

// TODO(T-018): Move g_StartTime into timeGetTime() (Construct-On-First-Use) and unify epoch with GetTickCount() (see docs/ROADMAP.md).
static const auto g_StartTime = std::chrono::steady_clock::now();

BOOL QueryPerformanceCounter(LARGE_INTEGER* lpPerformanceCount) {
    if (!lpPerformanceCount) return FALSE;
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
    lpPerformanceCount->QuadPart = duration;
    return TRUE;
}

BOOL QueryPerformanceFrequency(LARGE_INTEGER* lpFrequency) {
    if (!lpFrequency) return FALSE;
    lpFrequency->QuadPart = 1000000000LL; // 1 GHz (nanoseconds)
    return TRUE;
}

DWORD timeGetTime(void) {
    auto now = std::chrono::steady_clock::now();
    auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_StartTime).count();
    return static_cast<DWORD>(millis);
}

void Sleep(DWORD dwMilliseconds) {
    std::this_thread::sleep_for(std::chrono::milliseconds(dwMilliseconds));
}

DWORD GetFileVersionInfoSizeA(LPCSTR lptstrFilename, LPDWORD lpdwHandle) {
    if (lpdwHandle) *lpdwHandle = 0;
    return sizeof(VS_FIXEDFILEINFO);
}

BOOL GetFileVersionInfoA(LPCSTR lptstrFilename, DWORD dwHandle, DWORD dwLen, LPVOID lpData) {
    if (!lpData || dwLen < sizeof(VS_FIXEDFILEINFO)) return FALSE;
    memset(lpData, 0, dwLen);
    VS_FIXEDFILEINFO* info = static_cast<VS_FIXEDFILEINFO*>(lpData);
    info->dwSignature = 0xFEEF04BD;
    info->dwProductVersionMS = (1 << 16) | 1; // 1.1
    info->dwProductVersionLS = 0;
    info->dwFileVersionMS = (1 << 16) | 1;
    info->dwFileVersionLS = 0;
    return TRUE;
}

BOOL VerQueryValueA(LPCVOID pBlock, LPCSTR lpSubBlock, LPVOID *lplpBuffer, PUINT puLen) {
    if (!pBlock || !lplpBuffer) return FALSE;
    *lplpBuffer = const_cast<LPVOID>(pBlock);
    if (puLen) *puLen = sizeof(VS_FIXEDFILEINFO);
    return TRUE;
}

int MessageBoxA(HWND hWnd, LPCSTR lpText, LPCSTR lpCaption, UINT uType) {
    fprintf(stderr, "[%s] %s\n", lpCaption ? lpCaption : "Alert", lpText ? lpText : "");
    return IDIGNORE;
}

namespace {

struct Win32InputQueueState {
    std::mutex mtx;
    std::deque<MSG> queue;
    std::array<uint8_t, 256> keyStates{};
};

Win32InputQueueState& GetWin32InputQueue() {
    static Win32InputQueueState s;
    return s;
}

} // namespace

extern "C" {

short GetKeyState(int nVirtKey) {
    if (nVirtKey < 0 || nVirtKey >= 256) return 0;
    auto& q = GetWin32InputQueue();
    std::lock_guard<std::mutex> lock(q.mtx);
    return q.keyStates[static_cast<size_t>(nVirtKey)] ? static_cast<short>(0x8000) : 0;
}

short GetAsyncKeyState(int nVirtKey) {
    return GetKeyState(nVirtKey);
}

BOOL PostMessageA(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam) {
    auto& q = GetWin32InputQueue();
    std::lock_guard<std::mutex> lock(q.mtx);
    if (q.queue.size() >= 512) {
        return FALSE;
    }
    MSG m{};
    m.hwnd = hWnd ? hWnd : reinterpret_cast<HWND>(1);
    m.message = Msg;
    m.wParam = wParam;
    m.lParam = lParam;
    m.time = timeGetTime();
    q.queue.push_back(m);
    return TRUE;
}

BOOL PeekMessageA(LPMSG lpMsg, HWND, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg) {
    auto& q = GetWin32InputQueue();
    std::lock_guard<std::mutex> lock(q.mtx);
    for (auto it = q.queue.begin(); it != q.queue.end(); ++it) {
        if ((wMsgFilterMin != 0 || wMsgFilterMax != 0) &&
            (it->message < wMsgFilterMin || it->message > wMsgFilterMax)) {
            continue;
        }
        if (lpMsg) *lpMsg = *it;
        if (wRemoveMsg & PM_REMOVE) {
            MSG m = *it;
            if (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN) {
                q.keyStates[m.wParam & 0xFF] = 1u;
            } else if (m.message == WM_KEYUP || m.message == WM_SYSKEYUP) {
                q.keyStates[m.wParam & 0xFF] = 0u;
            }
            q.queue.erase(it);
        }
        return TRUE;
    }
    return FALSE;
}

BOOL GetMessageA(LPMSG lpMsg, HWND, UINT wMsgFilterMin, UINT wMsgFilterMax) {
    auto& q = GetWin32InputQueue();
    std::lock_guard<std::mutex> lock(q.mtx);
    for (auto it = q.queue.begin(); it != q.queue.end(); ++it) {
        if ((wMsgFilterMin != 0 || wMsgFilterMax != 0) &&
            (it->message < wMsgFilterMin || it->message > wMsgFilterMax)) {
            continue;
        }
        MSG m = *it;
        if (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN) {
            q.keyStates[m.wParam & 0xFF] = 1u;
        } else if (m.message == WM_KEYUP || m.message == WM_SYSKEYUP) {
            q.keyStates[m.wParam & 0xFF] = 0u;
        }
        q.queue.erase(it);
        if (lpMsg) *lpMsg = m;
        return (m.message == WM_QUIT) ? FALSE : TRUE;
    }
    return FALSE;
}

void FL_SetVirtualKeyState(int vk, bool down) {
    if (vk < 0 || vk >= 256) return;
    auto& q = GetWin32InputQueue();
    std::lock_guard<std::mutex> lock(q.mtx);
    q.keyStates[static_cast<size_t>(vk)] = down ? 1u : 0u;
}

void FL_InjectKeyEvent(int vk, bool down) {
    if (vk < 0 || vk >= 256) return;
    {
        auto& q = GetWin32InputQueue();
        std::lock_guard<std::mutex> lock(q.mtx);
        q.keyStates[static_cast<size_t>(vk)] = down ? 1u : 0u;
    }
    PostMessageA(reinterpret_cast<HWND>(1),
                 down ? WM_KEYDOWN : WM_KEYUP,
                 static_cast<WPARAM>(vk),
                 down ? 1 : static_cast<LPARAM>(0xC0000001u));
}

void FL_ResetAllVirtualKeys(void) {
    std::vector<int> toRelease;
    {
        auto& q = GetWin32InputQueue();
        std::lock_guard<std::mutex> lock(q.mtx);
        for (int vk = 0; vk < 256; ++vk) {
            if (q.keyStates[static_cast<size_t>(vk)]) {
                q.keyStates[static_cast<size_t>(vk)] = 0u;
                toRelease.push_back(vk);
            }
        }
    }
    for (int vk : toRelease) {
        PostMessageA(reinterpret_cast<HWND>(1), WM_KEYUP, static_cast<WPARAM>(vk), static_cast<LPARAM>(0xC0000001u));
    }
}

static int g_testFlightMode = 0;

void FL_SetTestFlightMode(int enabled) {
    g_testFlightMode = enabled ? 1 : 0;
}

int FL_IsTestFlightMode(void) {
    return g_testFlightMode;
}

} // extern "C"

void PostQuitMessage(int nExitCode) {
    fprintf(stderr, "PostQuitMessage called with code %d\n", nExitCode);
    PostMessageA(reinterpret_cast<HWND>(1), WM_QUIT, static_cast<WPARAM>(nExitCode), 0);
}

void _splitpath(const char* path, char* drive, char* dir, char* fname, char* ext) {
    if (drive) drive[0] = '\0';
    if (dir) dir[0] = '\0';
    if (fname) fname[0] = '\0';
    if (ext) ext[0] = '\0';
    if (!path || !*path) return;

    std::string s(path);
    // Check drive (e.g. C:)
    if (s.length() >= 2 && s[1] == ':') {
        if (drive) {
            drive[0] = s[0];
            drive[1] = ':';
            drive[2] = '\0';
        }
        s = s.substr(2);
    }

    // Split dir and filename
    size_t last_slash = s.find_last_of("/\\");
    std::string filename_part;
    if (last_slash != std::string::npos) {
        if (dir) {
            std::string dir_str = s.substr(0, last_slash + 1);
            strncpy(dir, dir_str.c_str(), _MAX_DIR - 1);
            dir[_MAX_DIR - 1] = '\0';
        }
        filename_part = s.substr(last_slash + 1);
    } else {
        filename_part = s;
    }

    // Split filename and ext
    size_t dot = filename_part.find_last_of('.');
    if (dot != std::string::npos) {
        if (fname) {
            std::string fn_str = filename_part.substr(0, dot);
            strncpy(fname, fn_str.c_str(), _MAX_FNAME - 1);
            fname[_MAX_FNAME - 1] = '\0';
        }
        if (ext) {
            std::string ext_str = filename_part.substr(dot);
            strncpy(ext, ext_str.c_str(), _MAX_EXT - 1);
            ext[_MAX_EXT - 1] = '\0';
        }
    } else {
        if (fname) {
            strncpy(fname, filename_part.c_str(), _MAX_FNAME - 1);
            fname[_MAX_FNAME - 1] = '\0';
        }
    }
}

void _makepath(char* path, const char* drive, const char* dir, const char* fname, const char* ext) {
    if (!path) return;
    path[0] = '\0';
    if (drive && *drive) {
        strcat(path, drive);
    }
    if (dir && *dir) {
        strcat(path, dir);
        char last = dir[strlen(dir) - 1];
        if (last != '/' && last != '\\') {
            strcat(path, "/");
        }
    }
    if (fname && *fname) {
        strcat(path, fname);
    }
    if (ext && *ext) {
        if (ext[0] != '.') strcat(path, ".");
        strcat(path, ext);
    }
}

DWORD SearchPathA(LPCSTR lpPath, LPCSTR lpFileName, LPCSTR lpExtension, DWORD nBufferLength, LPSTR lpBuffer, LPSTR* lpFilePart) {
    if (!lpFileName || !lpBuffer || nBufferLength == 0) return 0;

    std::string candidate;
    if (lpPath && *lpPath) {
        candidate = std::string(lpPath) + "/" + lpFileName;
    } else {
        candidate = lpFileName;
    }

    if (lpExtension && candidate.find('.') == std::string::npos) {
        candidate += lpExtension;
    }

    struct stat st;
    if (stat(candidate.c_str(), &st) != 0) {
        // Try without path
        if (lpPath && stat(lpFileName, &st) == 0) {
            candidate = lpFileName;
        } else {
            return 0;
        }
    }

    strncpy(lpBuffer, candidate.c_str(), nBufferLength - 1);
    lpBuffer[nBufferLength - 1] = '\0';

    if (lpFilePart) {
        char* last_slash = strrchr(lpBuffer, '/');
        if (!last_slash) last_slash = strrchr(lpBuffer, '\\');
        *lpFilePart = last_slash ? last_slash + 1 : lpBuffer;
    }

    return static_cast<DWORD>(strlen(lpBuffer));
}

// AGENT-NOTE: Static modules registered via FL_RegisterStatic* resolve first (case-insensitive basename); PE resource DLLs still use FL_LoadPeResourceModule.
static int s_dummy_handle = 1;

HMODULE FL_RegisterStaticModule(const char* moduleName) {
    std::string key = NormalizeModuleBaseName(moduleName);
    if (key.empty()) return nullptr;
    auto& reg = GetStaticModuleRegistry();
    std::lock_guard<std::mutex> lock(reg.mtx);
    return static_cast<HMODULE>(FindOrCreateStaticModuleLocked(reg, key));
}

HMODULE FL_RegisterStaticModuleAlias(const char* aliasName, const char* targetModuleName) {
    std::string aliasKey = NormalizeModuleBaseName(aliasName);
    std::string targetKey = NormalizeModuleBaseName(targetModuleName);
    if (aliasKey.empty() || targetKey.empty()) return nullptr;
    auto& reg = GetStaticModuleRegistry();
    std::lock_guard<std::mutex> lock(reg.mtx);
    StaticModuleRecord* target = FindOrCreateStaticModuleLocked(reg, targetKey);
    reg.byName[aliasKey] = target;
    return static_cast<HMODULE>(target);
}

void FL_RegisterStaticExport(const char* moduleName, const char* procName, FARPROC proc) {
    std::string key = NormalizeModuleBaseName(moduleName);
    if (key.empty() || !procName || !*procName) return;
    auto& reg = GetStaticModuleRegistry();
    std::lock_guard<std::mutex> lock(reg.mtx);
    StaticModuleRecord* rec = FindOrCreateStaticModuleLocked(reg, key);
    rec->exports[procName] = proc;
}

HMODULE LoadLibraryA(LPCSTR lpLibFileName) {
    if (!lpLibFileName || !*lpLibFileName) return nullptr;
    {
        std::string key = NormalizeModuleBaseName(lpLibFileName);
        if (!key.empty()) {
            auto& reg = GetStaticModuleRegistry();
            std::lock_guard<std::mutex> lock(reg.mtx);
            auto it = reg.byName.find(key);
            if (it != reg.byName.end()) {
                return static_cast<HMODULE>(it->second);
            }
        }
    }
#if !defined(_WIN32) && !defined(__SWITCH__)
    void* handle = dlopen(lpLibFileName, RTLD_LAZY | RTLD_LOCAL);
    if (handle) return handle;
#endif
    if (HMODULE peMod = FL_LoadPeResourceModule(lpLibFileName)) {
        return peMod;
    }
    // For static builds or internal modules, return a pseudo-handle
    return &s_dummy_handle;
}

BOOL FreeLibrary(HMODULE hLibModule) {
    if (!hLibModule) return FALSE;
    if (hLibModule == &s_dummy_handle) return TRUE;
    {
        auto& reg = GetStaticModuleRegistry();
        std::lock_guard<std::mutex> lock(reg.mtx);
        if (reg.byHandle.find(hLibModule) != reg.byHandle.end()) {
            return TRUE;
        }
    }
    if (FL_FreePeResourceModule(hLibModule)) {
        return TRUE;
    }
#if !defined(_WIN32) && !defined(__SWITCH__)
    dlclose(hLibModule);
#endif
    return TRUE;
}

FARPROC GetProcAddress(HMODULE hModule, LPCSTR lpProcName) {
    if (!hModule || !lpProcName) return nullptr;
    if (reinterpret_cast<uintptr_t>(lpProcName) <= 0xFFFFu) return nullptr;
    {
        auto& reg = GetStaticModuleRegistry();
        std::lock_guard<std::mutex> lock(reg.mtx);
        auto it = reg.byHandle.find(hModule);
        if (it != reg.byHandle.end()) {
            auto expIt = it->second->exports.find(lpProcName);
            return (expIt != it->second->exports.end()) ? expIt->second : nullptr;
        }
    }
    if (hModule == &s_dummy_handle) return nullptr;
#if !defined(_WIN32) && !defined(__SWITCH__)
    return reinterpret_cast<FARPROC>(dlsym(hModule, lpProcName));
#else
    return nullptr;
#endif
}

DWORD GetModuleFileNameA(HMODULE hModule, LPSTR lpFilename, DWORD nSize) {
    if (!lpFilename || nSize == 0) return 0;
    if (hModule != nullptr) {
        auto& reg = GetStaticModuleRegistry();
        std::lock_guard<std::mutex> lock(reg.mtx);
        auto it = reg.byHandle.find(hModule);
        if (it != reg.byHandle.end()) {
            const std::string& name = it->second->canonicalName;
            strncpy(lpFilename, name.c_str(), nSize - 1);
            lpFilename[nSize - 1] = '\0';
            return static_cast<DWORD>(strlen(lpFilename));
        }
    }
    // Default to current executable directory or relative name
    const char* default_path = "./freelancer";
    strncpy(lpFilename, default_path, nSize - 1);
    lpFilename[nSize - 1] = '\0';
    return static_cast<DWORD>(strlen(lpFilename));
}

HMODULE GetModuleHandleA(LPCSTR lpModuleName) {
    {
        auto& reg = GetStaticModuleRegistry();
        std::lock_guard<std::mutex> lock(reg.mtx);
        std::string key = (lpModuleName != nullptr && *lpModuleName != '\0')
                              ? NormalizeModuleBaseName(lpModuleName)
                              : std::string("freelancer");
        if (!key.empty()) {
            auto it = reg.byName.find(key);
            if (it != reg.byName.end()) {
                return static_cast<HMODULE>(it->second);
            }
        }
    }
    static int s_main_handle = 1;
    return &s_main_handle;
}

#undef stricmp
#undef strnicmp
int stricmp(const char* s1, const char* s2) {
    return strcasecmp(s1, s2);
}
int strnicmp(const char* s1, const char* s2, size_t n) {
    return strncasecmp(s1, s2, n);
}

} // extern "C"

namespace {
struct GdiBitmapObj {
    int width = 0;
    int height = 0;
    std::vector<uint16_t> pixels555;
};

struct GdiDcAttr {
    DWORD textColor = 0x00FFFFFFu; // COLORREF 0x00BBGGRR
    DWORD bkColor = 0x00000000u;
    int bkMode = OPAQUE;
    UINT textAlign = 0;
};

struct GdiFontState {
    std::mutex mtx;
    std::unordered_map<HDC, HFONT> dcFonts;
    std::unordered_map<HDC, HBITMAP> dcBitmaps;
    std::unordered_map<HDC, GdiDcAttr> dcAttrs;
    std::unordered_map<HFONT, int> fontHeights;
    std::unordered_map<HBITMAP, GdiBitmapObj*> bitmaps;
    std::unordered_map<HBRUSH, DWORD> brushes;
    HFONT__ defaultFont{16};
    int defaultBitmap = 1;
};

uint16_t ColorRefToRgb555(DWORD cr, bool nonBlackFloor) {
    uint16_t const r5 = static_cast<uint16_t>((cr & 0xFFu) >> 3);
    uint16_t const g5 = static_cast<uint16_t>(((cr >> 8) & 0xFFu) >> 3);
    uint16_t const b5 = static_cast<uint16_t>(((cr >> 16) & 0xFFu) >> 3);
    uint16_t packed = static_cast<uint16_t>((r5 << 10) | (g5 << 5) | b5);
    if (packed == 0 && nonBlackFloor && (cr & 0x00FFFFFFu) != 0) {
        packed = 0x0421u;
    }
    return packed;
}

GdiFontState& GetGdiFontState() {
    static GdiFontState s_state;
    return s_state;
}

int GetDcFontHeightLocked(GdiFontState& state, HDC hdc) {
    auto dcIt = state.dcFonts.find(hdc);
    if (dcIt == state.dcFonts.end() || dcIt->second == nullptr || dcIt->second == &state.defaultFont) {
        return 16;
    }
    auto fontIt = state.fontHeights.find(dcIt->second);
    if (fontIt == state.fontHeights.end() || fontIt->second <= 0) {
        return 16;
    }
    return fontIt->second;
}

int GetDcFontHeight(HDC hdc) {
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    return GetDcFontHeightLocked(state, hdc);
}

int MeasureStringWidthPx(int height, int count) {
    if (count <= 0) {
        return 0;
    }
    int const h = std::max(1, height);
    return std::max(1, (count * h + 1) / 2);
}
} // namespace

extern "C" {

HDC CreateCompatibleDC(HDC) {
    auto& state = GetGdiFontState();
    int* dc = new int(1);
    std::lock_guard<std::mutex> lock(state.mtx);
    state.dcFonts[dc] = &state.defaultFont;
    state.dcBitmaps[dc] = &state.defaultBitmap;
    state.dcAttrs[dc] = GdiDcAttr{};
    return dc;
}

BOOL DeleteDC(HDC hdc) {
    if (!hdc) return FALSE;
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    state.dcBitmaps.erase(hdc);
    state.dcAttrs.erase(hdc);
    auto it = state.dcFonts.find(hdc);
    if (it != state.dcFonts.end()) {
        state.dcFonts.erase(it);
        delete static_cast<int*>(hdc);
    }
    return TRUE;
}

BOOL DeleteObject(HGDIOBJ obj) {
    if (!obj) return TRUE;
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    if (obj == &state.defaultFont || obj == &state.defaultBitmap) {
        return TRUE;
    }
    HFONT f = static_cast<HFONT>(obj);
    auto fontIt = state.fontHeights.find(f);
    if (fontIt != state.fontHeights.end()) {
        for (auto& kv : state.dcFonts) {
            if (kv.second == f) {
                kv.second = &state.defaultFont;
            }
        }
        state.fontHeights.erase(fontIt);
        delete f;
        return TRUE;
    }
    auto bmpIt = state.bitmaps.find(obj);
    if (bmpIt != state.bitmaps.end()) {
        for (auto& kv : state.dcBitmaps) {
            if (kv.second == obj) {
                kv.second = &state.defaultBitmap;
            }
        }
        delete bmpIt->second;
        state.bitmaps.erase(bmpIt);
        return TRUE;
    }
    auto brIt = state.brushes.find(obj);
    if (brIt != state.brushes.end()) {
        state.brushes.erase(brIt);
        delete static_cast<int*>(obj);
        return TRUE;
    }
    auto dcIt = state.dcFonts.find(obj);
    if (dcIt != state.dcFonts.end()) {
        state.dcFonts.erase(dcIt);
        state.dcBitmaps.erase(obj);
        state.dcAttrs.erase(obj);
        delete static_cast<int*>(obj);
        return TRUE;
    }
    return TRUE;
}

HGDIOBJ SelectObject(HDC hdc, HGDIOBJ obj) {
    if (!hdc || !obj) return obj;
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    HFONT f = static_cast<HFONT>(obj);
    if (f == &state.defaultFont || state.fontHeights.find(f) != state.fontHeights.end()) {
        HFONT prev = &state.defaultFont;
        auto it = state.dcFonts.find(hdc);
        if (it != state.dcFonts.end() && it->second != nullptr) {
            prev = it->second;
        }
        state.dcFonts[hdc] = f;
        return prev;
    }
    if (obj == &state.defaultBitmap || state.bitmaps.find(obj) != state.bitmaps.end()) {
        HBITMAP prev = &state.defaultBitmap;
        auto it = state.dcBitmaps.find(hdc);
        if (it != state.dcBitmaps.end() && it->second != nullptr) {
            prev = it->second;
        }
        state.dcBitmaps[hdc] = obj;
        return prev;
    }
    return obj;
}

HFONT CreateFontIndirectA(const LOGFONTA* lplf) {
    int h = 16;
    if (lplf && lplf->lfHeight != 0) {
        h = std::max(1, std::abs(static_cast<int>(lplf->lfHeight)));
    }
    auto& state = GetGdiFontState();
    HFONT f = new HFONT__{h};
    std::lock_guard<std::mutex> lock(state.mtx);
    state.fontHeights[f] = h;
    return f;
}

BOOL GetTextMetricsA(HDC hdc, LPTEXTMETRICA tm) {
    if (!tm) return FALSE;
    int const h = GetDcFontHeight(hdc);
    std::memset(tm, 0, sizeof(*tm));
    tm->tmHeight = h;
    tm->tmAscent = std::max(1, (h * 4 + 2) / 5);
    tm->tmDescent = std::max(0, h - tm->tmAscent);
    tm->tmAveCharWidth = std::max(1, (h + 1) / 2);
    tm->tmMaxCharWidth = std::max(1, h);
    return TRUE;
}

BOOL GetCharWidthW(HDC hdc, UINT first, UINT last, int* widths) {
    if (!widths || last < first) return FALSE;
    int const h = GetDcFontHeight(hdc);
    int const cw = std::max(1, (h + 1) / 2);
    for (UINT i = first; i <= last; ++i) {
        widths[i - first] = cw;
    }
    return TRUE;
}

BOOL GetTextExtentPoint32W(HDC hdc, const wchar_t* str, int count, LPSIZE sz) {
    if (!sz) return FALSE;
    if (count < 0) {
        count = str ? static_cast<int>(std::wcslen(str)) : 0;
    }
    int const h = GetDcFontHeight(hdc);
    sz->cx = MeasureStringWidthPx(h, count);
    sz->cy = h;
    return TRUE;
}

BOOL GetTextExtentPointW(HDC hdc, const wchar_t* str, int count, LPSIZE sz) {
    return GetTextExtentPoint32W(hdc, str, count, sz);
}

BOOL GetTextExtentPoint32A(HDC hdc, const char* str, int count, LPSIZE sz) {
    if (!sz) return FALSE;
    if (count < 0) {
        count = str ? static_cast<int>(std::strlen(str)) : 0;
    }
    int const h = GetDcFontHeight(hdc);
    sz->cx = MeasureStringWidthPx(h, count);
    sz->cy = h;
    return TRUE;
}

BOOL GetTextExtentExPointW(HDC hdc, const wchar_t* str, int cchString, int nMaxExtent,
                           int* lpnFit, int* alpDx, LPSIZE lpSize) {
    if (cchString < 0) {
        cchString = str ? static_cast<int>(std::wcslen(str)) : 0;
    }
    int const h = GetDcFontHeight(hdc);
    if (lpnFit) {
        int fit = cchString;
        if (nMaxExtent >= 0) {
            while (fit > 0 && MeasureStringWidthPx(h, fit) > nMaxExtent) {
                --fit;
            }
        }
        *lpnFit = fit;
    }
    if (alpDx) {
        for (int i = 0; i < cchString; ++i) {
            alpDx[i] = MeasureStringWidthPx(h, i + 1);
        }
    }
    if (lpSize) {
        lpSize->cx = MeasureStringWidthPx(h, cchString);
        lpSize->cy = h;
    }
    return TRUE;
}

DWORD SetTextColor(HDC hdc, DWORD color) {
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    auto& attr = state.dcAttrs[hdc];
    DWORD prev = attr.textColor;
    attr.textColor = color;
    return prev;
}

DWORD SetBkColor(HDC hdc, DWORD color) {
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    auto& attr = state.dcAttrs[hdc];
    DWORD prev = attr.bkColor;
    attr.bkColor = color;
    return prev;
}

int SetBkMode(HDC hdc, int mode) {
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    auto& attr = state.dcAttrs[hdc];
    int prev = attr.bkMode;
    attr.bkMode = mode;
    return prev;
}

UINT SetTextAlign(HDC hdc, UINT align) {
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    auto& attr = state.dcAttrs[hdc];
    UINT prev = attr.textAlign;
    attr.textAlign = align;
    return prev;
}

HBITMAP CreateCompatibleBitmap(HDC, int cx, int cy) {
    int const w = std::max(1, cx);
    int const h = std::max(1, cy);
    auto* bmp = new GdiBitmapObj();
    bmp->width = w;
    bmp->height = h;
    bmp->pixels555.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0u);
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    state.bitmaps[bmp] = bmp;
    return bmp;
}

HBRUSH CreateSolidBrush(DWORD color) {
    int* handle = new int(1);
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    state.brushes[handle] = color;
    return handle;
}

int FillRect(HDC hDC, const RECT* lprc, HBRUSH hbr) {
    if (!hDC || !lprc) return 0;
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    auto bmpKeyIt = state.dcBitmaps.find(hDC);
    if (bmpKeyIt == state.dcBitmaps.end()) return 1;
    auto bmpIt = state.bitmaps.find(bmpKeyIt->second);
    if (bmpIt == state.bitmaps.end() || !bmpIt->second) return 1;

    DWORD color = 0;
    auto brIt = state.brushes.find(hbr);
    if (brIt != state.brushes.end()) {
        color = brIt->second;
    }
    uint16_t const px = ColorRefToRgb555(color, false);
    GdiBitmapObj* bmp = bmpIt->second;
    int const x0 = std::max(0, static_cast<int>(lprc->left));
    int const y0 = std::max(0, static_cast<int>(lprc->top));
    int const x1 = std::min(bmp->width, static_cast<int>(lprc->right));
    int const y1 = std::min(bmp->height, static_cast<int>(lprc->bottom));
    for (int y = y0; y < y1; ++y) {
        uint16_t* row = bmp->pixels555.data() + static_cast<size_t>(y) * bmp->width;
        for (int x = x0; x < x1; ++x) {
            row[x] = px;
        }
    }
    return 1;
}

BOOL ExtTextOutW(HDC hdc, int x, int y, UINT options, const RECT* lprc,
                 const wchar_t* lpString, UINT c, const int* lpDx) {
    if (!hdc) return FALSE;
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    auto bmpKeyIt = state.dcBitmaps.find(hdc);
    if (bmpKeyIt == state.dcBitmaps.end()) return TRUE;
    auto bmpIt = state.bitmaps.find(bmpKeyIt->second);
    if (bmpIt == state.bitmaps.end() || !bmpIt->second) return TRUE;

    GdiBitmapObj* bmp = bmpIt->second;
    GdiDcAttr const attr = state.dcAttrs[hdc];
    int const fontH = std::max(1, GetDcFontHeightLocked(state, hdc));

    int clipL = 0;
    int clipT = 0;
    int clipR = bmp->width;
    int clipB = bmp->height;
    if (lprc && (options & (ETO_OPAQUE | ETO_CLIPPED)) != 0) {
        int const rl = std::max(0, static_cast<int>(lprc->left));
        int const rt = std::max(0, static_cast<int>(lprc->top));
        int const rr = std::min(bmp->width, static_cast<int>(lprc->right));
        int const rb = std::min(bmp->height, static_cast<int>(lprc->bottom));
        if ((options & ETO_OPAQUE) != 0) {
            uint16_t const bgPx = ColorRefToRgb555(attr.bkColor, false);
            for (int py = rt; py < rb; ++py) {
                uint16_t* row = bmp->pixels555.data() + static_cast<size_t>(py) * bmp->width;
                for (int px = rl; px < rr; ++px) {
                    row[px] = bgPx;
                }
            }
        }
        if ((options & ETO_CLIPPED) != 0 || (options & ETO_OPAQUE) != 0) {
            clipL = rl;
            clipT = rt;
            clipR = rr;
            clipB = rb;
        }
    }

    if (!lpString || c == 0 || clipL >= clipR || clipT >= clipB) {
        return TRUE;
    }

    int const count = static_cast<int>(c);
    int totalW = 0;
    if (lpDx) {
        for (int i = 0; i < count; ++i) totalW += lpDx[i];
    } else {
        totalW = MeasureStringWidthPx(fontH, count);
    }

    int drawX = x;
    int drawY = y;
    if ((attr.textAlign & 6u) == 6u) {
        drawX -= totalW / 2;
    } else if ((attr.textAlign & 6u) == 2u) {
        drawX -= totalW;
    }
    if ((attr.textAlign & 24u) == 24u) {
        drawY -= std::max(1, (fontH * 4 + 2) / 5);
    } else if ((attr.textAlign & 24u) == 8u) {
        drawY -= fontH;
    }

    uint16_t const fgPx = ColorRefToRgb555(attr.textColor, true);
    uint16_t const bgPx = ColorRefToRgb555(attr.bkColor, false);
    bool const fillCellBg = (attr.bkMode == OPAQUE) && ((options & ETO_OPAQUE) == 0);

    int curX = drawX;
    for (int i = 0; i < count; ++i) {
        int const nextX = lpDx ? (curX + lpDx[i])
                               : (drawX + ((i + 1) * fontH + 1) / 2);
        int const cellW = std::max(1, nextX - curX);
        uint32_t const cp = static_cast<uint32_t>(lpString[i]);
        uint8_t const* const glyph = flfont::GetGlyph8x8(cp);

        // Leave ~12% horizontal & vertical breathing room inside each cell so characters stay separated
        int const padX = (cellW >= 6) ? 1 : 0;
        int const glyphW = std::max(1, cellW - padX);
        int const padTop = (fontH >= 10) ? (fontH / 10) : 0;
        int const glyphH = std::max(1, fontH - padTop);

        int const py0 = std::max(clipT, drawY);
        int const py1 = std::min(clipB, drawY + fontH);
        int const px0 = std::max(clipL, curX);
        int const px1 = std::min(clipR, nextX);

        for (int py = py0; py < py1; ++py) {
            uint16_t* row = bmp->pixels555.data() + static_cast<size_t>(py) * bmp->width;
            int const localY = py - (drawY + padTop);
            int const gy = (localY >= 0 && localY < glyphH) ? ((localY * 8) / glyphH) : -1;
            uint8_t const rowBits = (gy >= 0 && gy < 8) ? glyph[gy] : 0u;

            for (int px = px0; px < px1; ++px) {
                int const localX = px - curX;
                bool lit = false;
                if (rowBits != 0 && localX >= 0 && localX < glyphW) {
                    int const gx = (localX * 8) / glyphW;
                    if (gx >= 0 && gx < 8) {
                        lit = (rowBits & (0x80u >> gx)) != 0;
                    }
                }
                if (lit) {
                    row[px] = fgPx;
                } else if (fillCellBg) {
                    row[px] = bgPx;
                }
            }
        }
        curX = nextX;
    }
    return TRUE;
}

BOOL ExtTextOutA(HDC hdc, int x, int y, UINT options, const RECT* lprc,
                 const char* lpString, UINT c, const int* lpDx) {
    if (!lpString || c == 0) {
        return ExtTextOutW(hdc, x, y, options, lprc, nullptr, 0, lpDx);
    }
    std::vector<wchar_t> wide(c);
    for (UINT i = 0; i < c; ++i) {
        wide[i] = static_cast<wchar_t>(static_cast<unsigned char>(lpString[i]));
    }
    return ExtTextOutW(hdc, x, y, options, lprc, wide.data(), c, lpDx);
}

int GetDIBits(HDC, HBITMAP hbm, UINT start, UINT cLines,
              LPVOID lpvBits, LPBITMAPINFO lpbmi, UINT) {
    auto& state = GetGdiFontState();
    std::lock_guard<std::mutex> lock(state.mtx);
    auto bmpIt = state.bitmaps.find(hbm);
    if (bmpIt == state.bitmaps.end() || !bmpIt->second) {
        return 0;
    }
    GdiBitmapObj* bmp = bmpIt->second;
    if (lpbmi) {
        if (lpbmi->bmiHeader.biWidth == 0) lpbmi->bmiHeader.biWidth = bmp->width;
        if (lpbmi->bmiHeader.biHeight == 0) lpbmi->bmiHeader.biHeight = -bmp->height;
        if (lpbmi->bmiHeader.biPlanes == 0) lpbmi->bmiHeader.biPlanes = 1;
        if (lpbmi->bmiHeader.biBitCount == 0) lpbmi->bmiHeader.biBitCount = 16;
    }
    if (!lpvBits || cLines == 0) {
        return 1;
    }
    if (static_cast<int>(start) >= bmp->height) {
        return 0;
    }
    int const linesToCopy = std::min(static_cast<int>(cLines), bmp->height - static_cast<int>(start));
    bool const topDown = (!lpbmi || lpbmi->bmiHeader.biHeight < 0);
    int const dstWidth = (lpbmi && lpbmi->bmiHeader.biWidth > 0) ? lpbmi->bmiHeader.biWidth : bmp->width;
    size_t const dstRowBytes = ((static_cast<size_t>(dstWidth) * 2u) + 3u) & ~static_cast<size_t>(3u);
    size_t const copyPixels = static_cast<size_t>(std::min(bmp->width, dstWidth));

    auto* dstBase = static_cast<uint8_t*>(lpvBits);
    for (int i = 0; i < linesToCopy; ++i) {
        int const srcY = topDown ? (static_cast<int>(start) + i)
                                 : (bmp->height - 1 - (static_cast<int>(start) + i));
        uint16_t const* srcRow = bmp->pixels555.data() + static_cast<size_t>(srcY) * bmp->width;
        uint8_t* dstRow = dstBase + static_cast<size_t>(i) * dstRowBytes;
        std::memcpy(dstRow, srcRow, copyPixels * sizeof(uint16_t));
    }
    return linesToCopy;
}

void GetLocalTime(LPSYSTEMTIME lpSystemTime) {
    if (!lpSystemTime) return;
    std::time_t now = std::time(nullptr);
    struct tm tmbuf = {};
    localtime_r(&now, &tmbuf);
    lpSystemTime->wYear = static_cast<WORD>(tmbuf.tm_year + 1900);
    lpSystemTime->wMonth = static_cast<WORD>(tmbuf.tm_mon + 1);
    lpSystemTime->wDayOfWeek = static_cast<WORD>(tmbuf.tm_wday);
    lpSystemTime->wDay = static_cast<WORD>(tmbuf.tm_mday);
    lpSystemTime->wHour = static_cast<WORD>(tmbuf.tm_hour);
    lpSystemTime->wMinute = static_cast<WORD>(tmbuf.tm_min);
    lpSystemTime->wSecond = static_cast<WORD>(tmbuf.tm_sec);
    lpSystemTime->wMilliseconds = 0;
}

LONG CompareFileTime(const FILETIME* lpFileTime1, const FILETIME* lpFileTime2) {
    if (!lpFileTime1 || !lpFileTime2) return 0;
    uint64_t t1 = (static_cast<uint64_t>(lpFileTime1->dwHighDateTime) << 32) | lpFileTime1->dwLowDateTime;
    uint64_t t2 = (static_cast<uint64_t>(lpFileTime2->dwHighDateTime) << 32) | lpFileTime2->dwLowDateTime;
    if (t1 < t2) return -1;
    if (t1 > t2) return 1;
    return 0;
}

BOOL GetStringTypeW(DWORD dwInfoType, LPCWSTR lpSrcStr, int cchSrc, LPWORD lpCharType) {
    if (!lpSrcStr || !lpCharType || dwInfoType != CT_CTYPE1) return FALSE;
    int len = cchSrc;
    if (len < 0) {
        len = static_cast<int>(std::wcslen(lpSrcStr)) + 1;
    }
    for (int i = 0; i < len; ++i) {
        WORD flags = 0;
        if (std::iswspace(static_cast<std::wint_t>(lpSrcStr[i]))) {
            flags |= C1_SPACE;
        }
        lpCharType[i] = flags;
    }
    return TRUE;
}

#ifdef __SWITCH__
int __real_rand(void);
int __wrap_rand(void) {
    // Retail Win32/MSVCRT RAND_MAX is 0x7fff (32767); newlib RAND_MAX is 0x7fffffff.
    // Over 50 decompiled call sites compute (rand() * N) / 32768 or rand() / 32768.0f.
    return (__real_rand() >> 16) & 0x7fff;
}
#endif

}
