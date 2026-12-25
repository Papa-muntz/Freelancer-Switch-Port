#pragma once

#include "windows.h"
#include "fl_vfs.h"

#include <cerrno>
#include <sys/stat.h>

#ifndef CSIDL_PERSONAL
#define CSIDL_PERSONAL 0x0005
#endif
#ifndef CSIDL_LOCAL_APPDATA
#define CSIDL_LOCAL_APPDATA 0x001c
#endif
#ifndef CSIDL_MYPICTURES
#define CSIDL_MYPICTURES 0x0027
#endif
#ifndef CSIDL_FLAG_CREATE
#define CSIDL_FLAG_CREATE 0x8000
#endif

inline bool FL_EnsureDirRecursive(const char* path) {
    if (!path || !path[0]) return false;

    char tmp[MAX_PATH];
    int n = std::snprintf(tmp, sizeof(tmp), "%s", path);
    if (n <= 0 || n >= static_cast<int>(sizeof(tmp))) {
        std::fprintf(stderr, "[shlobj] Directory path exceeds MAX_PATH (%d): '%s'\n", MAX_PATH, path);
        return false;
    }

    size_t len = static_cast<size_t>(n);
    for (size_t i = 0; i < len; ++i) {
        if (tmp[i] == '\\') tmp[i] = '/';
    }
    while (len > 1 && tmp[len - 1] == '/') {
        tmp[--len] = '\0';
    }

    // Skip device prefix (e.g. "sdmc:/") or leading '/' so we never mkdir("sdmc:")
    size_t start = 0;
    const char* colonSlash = std::strstr(tmp, ":/");
    if (colonSlash) {
        start = static_cast<size_t>((colonSlash - tmp) + 2);
    } else if (tmp[0] == '/') {
        start = 1;
    }

    for (size_t i = start; i < len; ++i) {
        if (tmp[i] == '/') {
            tmp[i] = '\0';
            if (tmp[0] != '\0' && std::strcmp(tmp, ".") != 0) {
                struct stat st;
                if (stat(tmp, &st) != 0) {
                    if (mkdir(tmp, 0777) != 0 && errno != EEXIST) {
                        int err = errno;
                        std::fprintf(stderr, "[shlobj] mkdir('%s') failed: errno=%d (%s)\n",
                                     tmp, err, std::strerror(err));
                        return false;
                    }
                } else if (!S_ISDIR(st.st_mode)) {
                    std::fprintf(stderr, "[shlobj] Path exists and is not a directory: '%s'\n", tmp);
                    return false;
                }
            }
            tmp[i] = '/';
        }
    }

    struct stat st;
    if (stat(tmp, &st) == 0) {
        if (S_ISDIR(st.st_mode)) return true;
        std::fprintf(stderr, "[shlobj] Path exists and is not a directory: '%s'\n", tmp);
        return false;
    }
    if (mkdir(tmp, 0777) == 0) {
        return true;
    }
    int err = errno;
    if (err == EEXIST && stat(tmp, &st) == 0 && S_ISDIR(st.st_mode)) {
        return true;
    }
    std::fprintf(stderr, "[shlobj] mkdir('%s') failed: errno=%d (%s)\n",
                 tmp, err, std::strerror(err));
    return false;
}

inline BOOL SHGetSpecialFolderPathA(HWND, LPSTR pszPath, int csidl, BOOL fCreate) {
    if (!pszPath) return FALSE;

    const char* root = VFS_GetRoot();
    char saveRoot[MAX_PATH];
    int n = 0;
    if (root && root[0] != '\0') {
        size_t rootLen = std::strlen(root);
        while (rootLen > 0 && (root[rootLen - 1] == '/' || root[rootLen - 1] == '\\')) {
            --rootLen;
        }
        if (rootLen == 0) {
            n = std::snprintf(saveRoot, sizeof(saveRoot), "/saves");
        } else {
            n = std::snprintf(saveRoot, sizeof(saveRoot), "%.*s/saves", static_cast<int>(rootLen), root);
        }
    } else {
#ifdef __SWITCH__
        n = std::snprintf(saveRoot, sizeof(saveRoot), "sdmc:/switch/freelancer/saves");
#else
        n = std::snprintf(saveRoot, sizeof(saveRoot), "./saves");
#endif
    }

    if (n <= 0 || n >= MAX_PATH) {
        std::fprintf(stderr, "[shlobj] Save path exceeds MAX_PATH (%d)\n", MAX_PATH);
        return FALSE;
    }

    for (int i = 0; i < n; ++i) {
        if (saveRoot[i] == '\\') saveRoot[i] = '/';
    }

    if (fCreate || (csidl & CSIDL_FLAG_CREATE)) {
        if (!FL_EnsureDirRecursive(saveRoot)) {
            return FALSE;
        }
        if ((csidl & 0xFF) == CSIDL_PERSONAL) {
            char gameSaveDir[MAX_PATH];
            int m = std::snprintf(gameSaveDir, sizeof(gameSaveDir), "%s/My Games/Freelancer", saveRoot);
            if (m <= 0 || m >= MAX_PATH) {
                std::fprintf(stderr, "[shlobj] Freelancer save path exceeds MAX_PATH (%d): '%s/My Games/Freelancer'\n",
                             MAX_PATH, saveRoot);
                return FALSE;
            }
            if (!FL_EnsureDirRecursive(gameSaveDir)) {
                return FALSE;
            }
        }
    }

    std::memcpy(pszPath, saveRoot, static_cast<size_t>(n) + 1);
    return TRUE;
}

inline HRESULT SHGetFolderPathA(HWND hwnd, int csidl, HANDLE, DWORD, LPSTR pszPath) {
    return SHGetSpecialFolderPathA(hwnd, pszPath, csidl, TRUE) ? S_OK : E_FAIL;
}
