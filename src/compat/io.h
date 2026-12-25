#pragma once

#include <cstdint>
#include <cstring>
#include <ctime>
#include <unistd.h>
#include <fcntl.h>
#include "fl_vfs.h"
#include "windows.h"

inline int _access(const char* path, int mode) {
    char resolved[1024];
    if (VFS_ResolvePath(path, resolved, sizeof(resolved))) {
        return access(resolved, mode);
    }
    return access(path, mode);
}

inline int _unlink(const char* path) {
    char resolved[1024];
    if (VFS_ResolvePath(path, resolved, sizeof(resolved))) {
        return unlink(resolved);
    }
    return unlink(path);
}

#ifndef _A_NORMAL
#define _A_NORMAL 0x00
#define _A_RDONLY 0x01
#define _A_HIDDEN 0x02
#define _A_SYSTEM 0x04
#define _A_SUBDIR 0x10
#define _A_ARCH   0x20
#endif

struct _finddata_t {
    unsigned attrib;
    time_t time_create;
    time_t time_access;
    time_t time_write;
    unsigned long size;
    char name[260];
};

inline void _fl_fill_finddata(const WIN32_FIND_DATAA& src, struct _finddata_t* dst) {
    if (!dst) return;
    dst->attrib = (src.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? _A_SUBDIR : _A_NORMAL;
    dst->time_create = 0;
    dst->time_access = 0;
    dst->time_write = 0;
    dst->size = static_cast<unsigned long>(src.nFileSizeLow);
    std::strncpy(dst->name, src.cFileName, sizeof(dst->name) - 1);
    dst->name[sizeof(dst->name) - 1] = '\0';
}

inline intptr_t _findfirst(const char* filespec, struct _finddata_t* fileinfo) {
    if (!filespec || !fileinfo) return -1;
    WIN32_FIND_DATAA data = {};
    HANDLE h = FindFirstFileA(filespec, &data);
    if (h == INVALID_HANDLE_VALUE) {
        return -1;
    }
    _fl_fill_finddata(data, fileinfo);
    return reinterpret_cast<intptr_t>(h);
}

inline int _findnext(intptr_t handle, struct _finddata_t* fileinfo) {
    if (handle == -1 || !fileinfo) return -1;
    WIN32_FIND_DATAA data = {};
    if (!FindNextFileA(reinterpret_cast<HANDLE>(handle), &data)) {
        return -1;
    }
    _fl_fill_finddata(data, fileinfo);
    return 0;
}

inline int _findclose(intptr_t handle) {
    if (handle == -1) return -1;
    return FindClose(reinterpret_cast<HANDLE>(handle)) ? 0 : -1;
}
