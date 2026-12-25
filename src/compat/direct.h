#pragma once

#include <unistd.h>
#include <sys/stat.h>
#include "fl_vfs.h"

inline int _mkdir(const char* dirname) {
    return mkdir(dirname, 0755);
}

inline int _rmdir(const char* dirname) {
    char resolved[1024];
    if (VFS_ResolvePath(dirname, resolved, sizeof(resolved))) {
        return rmdir(resolved);
    }
    return rmdir(dirname);
}

inline int _chdir(const char* dirname) {
    return chdir(dirname);
}

inline char* _getcwd(char* buffer, int maxlen) {
    return getcwd(buffer, static_cast<size_t>(maxlen));
}
