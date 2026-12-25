#include "windows.h"
#include "fl_vfs.h"

#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

#if !defined(__SWITCH__)
#include <sys/mman.h>
#endif

namespace {

thread_local DWORD g_LastError = 0;

enum class HandleType {
    File,
    Mapping,
    Find
};

struct Win32Handle {
    HandleType type;
    int fd = -1;
    uint64_t size = 0;
    bool isAnonymous = false;
    std::shared_ptr<void> anonBuffer;
    std::string path;
    std::shared_ptr<std::mutex> ioMutex;
    // For Find
    std::vector<std::string> findResults;
    std::string findDir;
    size_t findIndex = 0;
};

struct MappedRegion {
    size_t size = 0;
    bool isMmap = false;
    bool writable = false;
    int fd = -1;
    uint64_t offset = 0;
    std::string path;
    std::shared_ptr<std::mutex> ioMutex;
    std::shared_ptr<void> anonBuffer;
    uint32_t refCount = 1;
};

std::mutex& HandleMutex() {
    static std::mutex s_mtx;
    return s_mtx;
}
uint32_t g_NextHandleId = 1;
std::unordered_map<uint32_t, Win32Handle*>& Handles() {
    static std::unordered_map<uint32_t, Win32Handle*> s_map;
    return s_map;
}
std::unordered_map<const void*, MappedRegion>& MappedViews() {
    static std::unordered_map<const void*, MappedRegion> s_map;
    return s_map;
}

HANDLE AllocHandle(Win32Handle* entry) {
    std::lock_guard<std::mutex> lock(HandleMutex());
    auto& handles = Handles();
    uint32_t id = g_NextHandleId++;
    if (id == 0 || id == 0xFFFFFFFFu) {
        id = g_NextHandleId = 1;
    }
    while (handles.find(id) != handles.end()) {
        id = g_NextHandleId++;
        if (id == 0 || id == 0xFFFFFFFFu) id = 1;
    }
    handles[id] = entry;
    return reinterpret_cast<HANDLE>(static_cast<uintptr_t>(id));
}

Win32Handle* LookupHandle(HANDLE h) {
    if (h == nullptr || h == INVALID_HANDLE_VALUE) return nullptr;
    uint32_t id = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(h));
    std::lock_guard<std::mutex> lock(HandleMutex());
    auto& handles = Handles();
    auto it = handles.find(id);
    return (it != handles.end()) ? it->second : nullptr;
}

Win32Handle* RemoveHandle(HANDLE h) {
    if (h == nullptr || h == INVALID_HANDLE_VALUE) return nullptr;
    uint32_t id = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(h));
    std::lock_guard<std::mutex> lock(HandleMutex());
    auto& handles = Handles();
    auto it = handles.find(id);
    if (it == handles.end()) return nullptr;
    Win32Handle* entry = it->second;
    handles.erase(it);
    return entry;
}

void UnixTimeToFileTime(time_t t, FILETIME* ft) {
    if (!ft) return;
    // Windows epoch (1601-01-01) to Unix epoch (1970-01-01) in 100ns intervals
    uint64_t ll = static_cast<uint64_t>(t) * 10000000ULL + 116444736000000000ULL;
    ft->dwLowDateTime = static_cast<DWORD>(ll & 0xFFFFFFFFULL);
    ft->dwHighDateTime = static_cast<DWORD>(ll >> 32);
}

bool WildcardMatch(const char* pattern, const char* str) {
    while (*pattern) {
        if (*pattern == '*') {
            while (*pattern == '*') ++pattern;
            if (!*pattern) return true;
            while (*str) {
                if (WildcardMatch(pattern, str)) return true;
                ++str;
            }
            return false;
        } else if (*pattern == '?') {
            if (!*str) return false;
            ++pattern;
            ++str;
        } else {
            if (std::tolower(static_cast<unsigned char>(*pattern)) !=
                std::tolower(static_cast<unsigned char>(*str))) {
                return false;
            }
            ++pattern;
            ++str;
        }
    }
    return *str == '\0';
}

void FillFindData(const std::string& dir, const std::string& name, WIN32_FIND_DATAA* data) {
    std::memset(data, 0, sizeof(WIN32_FIND_DATAA));
    std::strncpy(data->cFileName, name.c_str(), MAX_PATH - 1);

    std::string fullPath = (dir == "/") ? ("/" + name) :
                           (dir == ".") ? name : (dir + "/" + name);
    struct stat st;
    if (stat(fullPath.c_str(), &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            data->dwFileAttributes = FILE_ATTRIBUTE_DIRECTORY;
        } else {
            data->dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
            uint64_t sz = static_cast<uint64_t>(st.st_size);
            data->nFileSizeLow = static_cast<DWORD>(sz & 0xFFFFFFFFULL);
            data->nFileSizeHigh = static_cast<DWORD>(sz >> 32);
        }
        UnixTimeToFileTime(st.st_ctime, &data->ftCreationTime);
        UnixTimeToFileTime(st.st_atime, &data->ftLastAccessTime);
        UnixTimeToFileTime(st.st_mtime, &data->ftLastWriteTime);
    } else {
        data->dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
    }
}

DWORD MapErrnoToWin32(int err) {
    switch (err) {
        case ENOENT: return 2; // ERROR_FILE_NOT_FOUND
        case EACCES: return 5; // ERROR_ACCESS_DENIED
        case EEXIST: return 80; // ERROR_FILE_EXISTS
        default: return 1;
    }
}

ssize_t PreadCompat(int fd, std::mutex* ioMutex, void* buf, size_t count, off_t offset) {
#if defined(__SWITCH__)
    // devkitA64/libsysbase does not provide pread(); serialize seek+read per open file.
    std::unique_lock<std::mutex> ioLock;
    if (ioMutex) {
        ioLock = std::unique_lock<std::mutex>(*ioMutex);
    }
    off_t savedPos = lseek(fd, 0, SEEK_CUR);
    if (lseek(fd, offset, SEEK_SET) < 0) {
        int savedErrno = errno;
        if (savedPos >= 0) {
            lseek(fd, savedPos, SEEK_SET);
        }
        errno = savedErrno;
        return -1;
    }
    ssize_t n = read(fd, buf, count);
    int savedErrno = errno;
    if (savedPos >= 0) {
        lseek(fd, savedPos, SEEK_SET);
    }
    if (n < 0) {
        errno = savedErrno;
    }
    return n;
#else
    (void)ioMutex;
    return ::pread(fd, buf, count, offset);
#endif
}

ssize_t PwriteCompat(int fd, std::mutex* ioMutex, const void* buf, size_t count, off_t offset) {
#if defined(__SWITCH__)
    // devkitA64/libsysbase does not provide pwrite(); serialize seek+write per open file.
    std::unique_lock<std::mutex> ioLock;
    if (ioMutex) {
        ioLock = std::unique_lock<std::mutex>(*ioMutex);
    }
    off_t savedPos = lseek(fd, 0, SEEK_CUR);
    if (lseek(fd, offset, SEEK_SET) < 0) {
        int savedErrno = errno;
        if (savedPos >= 0) {
            lseek(fd, savedPos, SEEK_SET);
        }
        errno = savedErrno;
        return -1;
    }
    ssize_t n = write(fd, buf, count);
    int savedErrno = errno;
    if (savedPos >= 0) {
        lseek(fd, savedPos, SEEK_SET);
    }
    if (n < 0) {
        errno = savedErrno;
    }
    return n;
#else
    (void)ioMutex;
    return ::pwrite(fd, buf, count, offset);
#endif
}

} // namespace

extern "C" {

DWORD GetLastError(void) {
    return g_LastError;
}

void SetLastError(DWORD dwErrCode) {
    g_LastError = dwErrCode;
}

HANDLE CreateFileA(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD /*dwShareMode*/,
                   LPSECURITY_ATTRIBUTES /*lpSecurityAttributes*/, DWORD dwCreationDisposition,
                   DWORD /*dwFlagsAndAttributes*/, HANDLE /*hTemplateFile*/) {
    if (!lpFileName) {
        g_LastError = 87; // ERROR_INVALID_PARAMETER
        return INVALID_HANDLE_VALUE;
    }

    char resolved[1024];
    int exists = VFS_ResolvePath(lpFileName, resolved, sizeof(resolved));

    int flags = 0;
    if ((dwDesiredAccess & GENERIC_READ) && (dwDesiredAccess & GENERIC_WRITE)) {
        flags = O_RDWR;
    } else if (dwDesiredAccess & GENERIC_WRITE) {
        flags = O_WRONLY;
    } else {
        flags = O_RDONLY;
    }

    switch (dwCreationDisposition) {
        case CREATE_NEW:
            flags |= O_CREAT | O_EXCL;
            break;
        case CREATE_ALWAYS:
            flags |= O_CREAT | O_TRUNC;
            break;
        case OPEN_EXISTING:
            if (!exists) {
                g_LastError = 2; // ERROR_FILE_NOT_FOUND
                return INVALID_HANDLE_VALUE;
            }
            break;
        case OPEN_ALWAYS:
            flags |= O_CREAT;
            break;
        case TRUNCATE_EXISTING:
            if (!exists) {
                g_LastError = 2;
                return INVALID_HANDLE_VALUE;
            }
            flags |= O_TRUNC;
            break;
        default:
            break;
    }

    int fd = open(resolved, flags, 0644);
    if (fd < 0) {
        g_LastError = MapErrnoToWin32(errno);
        return INVALID_HANDLE_VALUE;
    }

    Win32Handle* h = new Win32Handle();
    h->type = HandleType::File;
    h->fd = fd;
    h->path = resolved;
    h->ioMutex = std::make_shared<std::mutex>();
    g_LastError = 0;
    return AllocHandle(h);
}

BOOL ReadFile(HANDLE hFile, LPVOID lpBuffer, DWORD nNumberOfBytesToRead,
              LPDWORD lpNumberOfBytesRead, LPOVERLAPPED /*lpOverlapped*/) {
    if (lpNumberOfBytesRead) *lpNumberOfBytesRead = 0;
    Win32Handle* h = LookupHandle(hFile);
    if (!h || h->type != HandleType::File || h->fd < 0) {
        g_LastError = 6; // ERROR_INVALID_HANDLE
        return FALSE;
    }

#if defined(__SWITCH__)
    auto ioMutex = h->ioMutex;
    std::unique_lock<std::mutex> ioLock;
    if (ioMutex) ioLock = std::unique_lock<std::mutex>(*ioMutex);
#endif
    ssize_t n = read(h->fd, lpBuffer, nNumberOfBytesToRead);
    if (n < 0) {
        g_LastError = MapErrnoToWin32(errno);
        return FALSE;
    }
    if (lpNumberOfBytesRead) *lpNumberOfBytesRead = static_cast<DWORD>(n);
    g_LastError = 0;
    return TRUE;
}

BOOL WriteFile(HANDLE hFile, LPCVOID lpBuffer, DWORD nNumberOfBytesToWrite,
               LPDWORD lpNumberOfBytesWritten, LPOVERLAPPED /*lpOverlapped*/) {
    if (lpNumberOfBytesWritten) *lpNumberOfBytesWritten = 0;
    Win32Handle* h = LookupHandle(hFile);
    if (!h || h->type != HandleType::File || h->fd < 0) {
        g_LastError = 6;
        return FALSE;
    }

#if defined(__SWITCH__)
    auto ioMutex = h->ioMutex;
    std::unique_lock<std::mutex> ioLock;
    if (ioMutex) ioLock = std::unique_lock<std::mutex>(*ioMutex);
#endif
    ssize_t n = write(h->fd, lpBuffer, nNumberOfBytesToWrite);
    if (n < 0) {
        g_LastError = MapErrnoToWin32(errno);
        return FALSE;
    }
    if (lpNumberOfBytesWritten) *lpNumberOfBytesWritten = static_cast<DWORD>(n);
    g_LastError = 0;
    return TRUE;
}

extern "C" bool FlCompatTryCloseSyncHandle(HANDLE h);

BOOL CloseHandle(HANDLE hObject) {
    Win32Handle* h = RemoveHandle(hObject);
    if (!h) {
        if (FlCompatTryCloseSyncHandle(hObject)) {
            g_LastError = 0;
            return TRUE;
        }
        g_LastError = 6;
        return FALSE;
    }
    if ((h->type == HandleType::File || h->type == HandleType::Mapping) && h->fd >= 0) {
        close(h->fd);
    }
    delete h;
    g_LastError = 0;
    return TRUE;
}

DWORD SetFilePointer(HANDLE hFile, LONG lDistanceToMove, LONG* lpDistanceToMoveHigh, DWORD dwMoveMethod) {
    Win32Handle* h = LookupHandle(hFile);
    if (!h || h->type != HandleType::File || h->fd < 0) {
        g_LastError = 6;
        return INVALID_SET_FILE_POINTER;
    }

    int whence = SEEK_SET;
    if (dwMoveMethod == FILE_CURRENT) whence = SEEK_CUR;
    else if (dwMoveMethod == FILE_END) whence = SEEK_END;

    int64_t offset = static_cast<int32_t>(lDistanceToMove);
    if (lpDistanceToMoveHigh) {
        offset = (static_cast<int64_t>(*lpDistanceToMoveHigh) << 32) |
                 static_cast<uint32_t>(lDistanceToMove);
    }

#if defined(__SWITCH__)
    auto ioMutex = h->ioMutex;
    std::unique_lock<std::mutex> ioLock;
    if (ioMutex) ioLock = std::unique_lock<std::mutex>(*ioMutex);
#endif
    off_t res = lseek(h->fd, static_cast<off_t>(offset), whence);
    if (res < 0) {
        g_LastError = MapErrnoToWin32(errno);
        return INVALID_SET_FILE_POINTER;
    }
    if (lpDistanceToMoveHigh) {
        *lpDistanceToMoveHigh = static_cast<LONG>(static_cast<uint64_t>(res) >> 32);
    }
    g_LastError = 0;
    return static_cast<DWORD>(static_cast<uint64_t>(res) & 0xFFFFFFFFULL);
}

BOOL SetEndOfFile(HANDLE hFile) {
    Win32Handle* h = LookupHandle(hFile);
    if (!h || h->type != HandleType::File || h->fd < 0) {
        g_LastError = 6;
        return FALSE;
    }
#if defined(__SWITCH__)
    auto ioMutex = h->ioMutex;
    std::unique_lock<std::mutex> ioLock;
    if (ioMutex) ioLock = std::unique_lock<std::mutex>(*ioMutex);
#endif
    off_t pos = lseek(h->fd, 0, SEEK_CUR);
    if (pos < 0 || ftruncate(h->fd, pos) != 0) {
        g_LastError = MapErrnoToWin32(errno);
        return FALSE;
    }
    return TRUE;
}

DWORD GetFileSize(HANDLE hFile, LPDWORD lpFileSizeHigh) {
    Win32Handle* h = LookupHandle(hFile);
    if (!h || h->type != HandleType::File || h->fd < 0) {
        g_LastError = 6;
        return INVALID_FILE_SIZE;
    }
    struct stat st;
    if (fstat(h->fd, &st) != 0) {
        g_LastError = MapErrnoToWin32(errno);
        return INVALID_FILE_SIZE;
    }
    uint64_t sz = static_cast<uint64_t>(st.st_size);
    if (lpFileSizeHigh) *lpFileSizeHigh = static_cast<DWORD>(sz >> 32);
    g_LastError = 0;
    return static_cast<DWORD>(sz & 0xFFFFFFFFULL);
}

BOOL GetFileTime(HANDLE hFile, LPFILETIME lpCreationTime, LPFILETIME lpLastAccessTime, LPFILETIME lpLastWriteTime) {
    Win32Handle* h = LookupHandle(hFile);
    if (!h || h->type != HandleType::File || h->fd < 0) {
        g_LastError = 6;
        return FALSE;
    }
    struct stat st;
    if (fstat(h->fd, &st) != 0) {
        g_LastError = MapErrnoToWin32(errno);
        return FALSE;
    }
    if (lpCreationTime) UnixTimeToFileTime(st.st_ctime, lpCreationTime);
    if (lpLastAccessTime) UnixTimeToFileTime(st.st_atime, lpLastAccessTime);
    if (lpLastWriteTime) UnixTimeToFileTime(st.st_mtime, lpLastWriteTime);
    g_LastError = 0;
    return TRUE;
}

DWORD GetFileAttributesA(LPCSTR lpFileName) {
    if (!lpFileName) {
        g_LastError = 87;
        return INVALID_FILE_ATTRIBUTES;
    }
    char resolved[1024];
    if (!VFS_ResolvePath(lpFileName, resolved, sizeof(resolved))) {
        g_LastError = 2; // ERROR_FILE_NOT_FOUND
        return INVALID_FILE_ATTRIBUTES;
    }
    struct stat st;
    if (stat(resolved, &st) != 0) {
        g_LastError = MapErrnoToWin32(errno);
        return INVALID_FILE_ATTRIBUTES;
    }
    g_LastError = 0;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}

HANDLE CreateFileMappingA(HANDLE hFile, LPSECURITY_ATTRIBUTES /*lpFileMappingAttributes*/,
                          DWORD flProtect, DWORD dwMaximumSizeHigh, DWORD dwMaximumSizeLow, LPCSTR /*lpName*/) {
    uint64_t mapSize = (static_cast<uint64_t>(dwMaximumSizeHigh) << 32) | dwMaximumSizeLow;

    if (hFile == INVALID_HANDLE_VALUE) {
        if (mapSize == 0 || mapSize > std::numeric_limits<size_t>::max()) {
            g_LastError = 87; // ERROR_INVALID_PARAMETER
            return nullptr;
        }
        void* buf = std::calloc(1, static_cast<size_t>(mapSize));
        if (!buf) {
            g_LastError = 8; // ERROR_NOT_ENOUGH_MEMORY
            return nullptr;
        }
        Win32Handle* mapH = new Win32Handle();
        mapH->type = HandleType::Mapping;
        mapH->fd = -1;
        mapH->size = mapSize;
        mapH->isAnonymous = true;
        mapH->anonBuffer = std::shared_ptr<void>(buf, std::free);
        g_LastError = 0;
        return AllocHandle(mapH);
    }

    Win32Handle* fileH = LookupHandle(hFile);
    if (!fileH || fileH->type != HandleType::File || fileH->fd < 0) {
        g_LastError = 6;
        return nullptr;
    }
    struct stat st;
    if (fstat(fileH->fd, &st) != 0) {
        int savedErrno = errno;
        std::fprintf(stderr,
                     "[fl_win32_file] CreateFileMappingA: fstat failed for '%s' (fd=%d): errno=%d (%s)\n",
                     fileH->path.c_str(), fileH->fd, savedErrno, std::strerror(savedErrno));
        g_LastError = MapErrnoToWin32(savedErrno);
        return nullptr;
    }

    uint64_t fileSize = (st.st_size > 0) ? static_cast<uint64_t>(st.st_size) : 0;
    if (mapSize == 0) {
        mapSize = fileSize;
    }
    if (mapSize == 0) {
        g_LastError = 1006; // ERROR_FILE_INVALID
        return nullptr;
    }

    int dupFd = dup(fileH->fd);
    if (dupFd < 0) {
        int savedErrno = errno;
        std::fprintf(stderr,
                     "[fl_win32_file] CreateFileMappingA: dup(fd=%d) failed for '%s': errno=%d (%s)\n",
                     fileH->fd, fileH->path.c_str(), savedErrno, std::strerror(savedErrno));
        g_LastError = MapErrnoToWin32(savedErrno);
        return nullptr;
    }

    if ((flProtect == PAGE_READWRITE) && mapSize > fileSize) {
        if (ftruncate(dupFd, static_cast<off_t>(mapSize)) != 0) {
            int savedErrno = errno;
            std::fprintf(stderr,
                         "[fl_win32_file] CreateFileMappingA: ftruncate(fd=%d, size=%llu) failed for '%s': errno=%d (%s)\n",
                         dupFd, static_cast<unsigned long long>(mapSize), fileH->path.c_str(),
                         savedErrno, std::strerror(savedErrno));
            close(dupFd);
            g_LastError = MapErrnoToWin32(savedErrno);
            return nullptr;
        }
    }

    Win32Handle* mapH = new Win32Handle();
    mapH->type = HandleType::Mapping;
    mapH->fd = dupFd;
    mapH->size = mapSize;
    mapH->isAnonymous = false;
    mapH->path = fileH->path;
    mapH->ioMutex = fileH->ioMutex;
    g_LastError = 0;
    return AllocHandle(mapH);
}

LPVOID MapViewOfFile(HANDLE hFileMappingObject, DWORD dwDesiredAccess,
                     DWORD dwFileOffsetHigh, DWORD dwFileOffsetLow, size_t dwNumberOfBytesToMap) {
    Win32Handle* mapH = LookupHandle(hFileMappingObject);
    if (!mapH || mapH->type != HandleType::Mapping ||
        (mapH->isAnonymous ? !mapH->anonBuffer : mapH->fd < 0)) {
        g_LastError = 6;
        return nullptr;
    }

    uint64_t offset = (static_cast<uint64_t>(dwFileOffsetHigh) << 32) | dwFileOffsetLow;
    if (offset >= mapH->size) {
        g_LastError = 87; // ERROR_INVALID_PARAMETER
        return nullptr;
    }

    uint64_t remaining = mapH->size - offset;
    if (dwNumberOfBytesToMap == 0 && remaining > std::numeric_limits<size_t>::max()) {
        g_LastError = 8; // ERROR_NOT_ENOUGH_MEMORY
        return nullptr;
    }

    size_t len = dwNumberOfBytesToMap ? dwNumberOfBytesToMap : static_cast<size_t>(remaining);
    if (len == 0 || static_cast<uint64_t>(len) > remaining) {
        g_LastError = 87; // ERROR_INVALID_PARAMETER
        return nullptr;
    }

    if (mapH->isAnonymous) {
        void* ptr = static_cast<char*>(mapH->anonBuffer.get()) + offset;
        {
            std::lock_guard<std::mutex> lock(HandleMutex());
            auto& views = MappedViews();
            auto it = views.find(ptr);
            if (it != views.end() && it->second.anonBuffer) {
                ++it->second.refCount;
            } else {
                MappedRegion region;
                region.size = len;
                region.offset = offset;
                region.anonBuffer = mapH->anonBuffer;
                region.refCount = 1;
                views[ptr] = std::move(region);
            }
        }
        g_LastError = 0;
        return ptr;
    }

    bool wantWrite = (dwDesiredAccess & FILE_MAP_WRITE) != 0;
    void* ptr = nullptr;
    bool usedMmap = false;

#if !defined(__SWITCH__)
    // Try mmap on POSIX desktop platforms
    if (offset == 0) {
        int prot = wantWrite ? (PROT_READ | PROT_WRITE) : PROT_READ;
        void* mapped = mmap(nullptr, len, prot, MAP_SHARED, mapH->fd, static_cast<off_t>(offset));
        if (mapped != MAP_FAILED) {
            ptr = mapped;
            usedMmap = true;
        }
    }
#endif

    // Fallback (and primary path on Nintendo Switch SD card where mmap is unsupported):
    // allocate buffer and read file contents via positioned I/O.
    if (!ptr) {
        ptr = std::malloc(len);
        if (!ptr) {
            g_LastError = 8; // ERROR_NOT_ENOUGH_MEMORY
            return nullptr;
        }
        size_t totalRead = 0;
        int readErrno = 0;
        while (totalRead < len) {
            ssize_t n = PreadCompat(mapH->fd, mapH->ioMutex.get(),
                                    static_cast<char*>(ptr) + totalRead,
                                    len - totalRead,
                                    static_cast<off_t>(offset + totalRead));
            if (n < 0) {
                if (errno == EINTR) continue;
                readErrno = errno;
                break;
            }
            if (n == 0) {
                break;
            }
            totalRead += static_cast<size_t>(n);
        }
        if (totalRead != len) {
            std::fprintf(stderr,
                         "[fl_win32_file] MapViewOfFile failed for '%s' (fd=%d, offset=%llu): "
                         "totalRead=%zu len=%zu errno=%d (%s)\n",
                         mapH->path.c_str(), mapH->fd,
                         static_cast<unsigned long long>(offset),
                         totalRead, len, readErrno,
                         readErrno ? std::strerror(readErrno) : "unexpected EOF");
            std::free(ptr);
            g_LastError = readErrno ? MapErrnoToWin32(readErrno) : 38; // ERROR_HANDLE_EOF
            return nullptr;
        }
    }

    MappedRegion region;
    region.size = len;
    region.isMmap = usedMmap;
    region.offset = offset;

    if (!usedMmap && wantWrite) {
        int viewFd = dup(mapH->fd);
        if (viewFd < 0) {
            int savedErrno = errno;
            std::fprintf(stderr,
                         "[fl_win32_file] MapViewOfFile: dup(fd=%d) for writable view failed for '%s': errno=%d (%s)\n",
                         mapH->fd, mapH->path.c_str(), savedErrno, std::strerror(savedErrno));
            std::free(ptr);
            g_LastError = MapErrnoToWin32(savedErrno);
            return nullptr;
        }
        region.writable = true;
        region.fd = viewFd;
        region.path = mapH->path;
        region.ioMutex = mapH->ioMutex;
    }

    {
        std::lock_guard<std::mutex> lock(HandleMutex());
        MappedViews()[ptr] = std::move(region);
    }
    g_LastError = 0;
    return ptr;
}

BOOL UnmapViewOfFile(LPCVOID lpBaseAddress) {
    if (!lpBaseAddress) {
        g_LastError = 87;
        return FALSE;
    }
    MappedRegion region;
    {
        std::lock_guard<std::mutex> lock(HandleMutex());
        auto& views = MappedViews();
        auto it = views.find(lpBaseAddress);
        if (it == views.end()) {
            g_LastError = 87;
            return FALSE;
        }
        if (it->second.anonBuffer && it->second.refCount > 1) {
            --it->second.refCount;
            g_LastError = 0;
            return TRUE;
        }
        region = std::move(it->second);
        views.erase(it);
    }

    if (region.anonBuffer) {
        g_LastError = 0;
        return TRUE;
    }

#if !defined(__SWITCH__)
    if (region.isMmap) {
        munmap(const_cast<void*>(lpBaseAddress), region.size);
        g_LastError = 0;
        return TRUE;
    }
#endif

    bool writeFailed = false;
    int writeErrno = 0;
    if (region.writable && region.fd >= 0) {
        size_t totalWritten = 0;
        while (totalWritten < region.size) {
            ssize_t n = PwriteCompat(region.fd, region.ioMutex.get(),
                                     static_cast<const char*>(lpBaseAddress) + totalWritten,
                                     region.size - totalWritten,
                                     static_cast<off_t>(region.offset + totalWritten));
            if (n < 0) {
                if (errno == EINTR) continue;
                writeErrno = errno;
                writeFailed = true;
                break;
            }
            if (n == 0) {
                writeFailed = true;
                break;
            }
            totalWritten += static_cast<size_t>(n);
        }
        if (totalWritten != region.size) {
            writeFailed = true;
            std::fprintf(stderr,
                         "[fl_win32_file] UnmapViewOfFile: pwrite failed for '%s' (fd=%d, offset=%llu): "
                         "totalWritten=%zu len=%zu errno=%d (%s)\n",
                         region.path.c_str(), region.fd,
                         static_cast<unsigned long long>(region.offset),
                         totalWritten, region.size, writeErrno,
                         writeErrno ? std::strerror(writeErrno) : "short write");
        }
        close(region.fd);
    }

    std::free(const_cast<void*>(lpBaseAddress));
    if (writeFailed) {
        g_LastError = writeErrno ? MapErrnoToWin32(writeErrno) : 29; // ERROR_WRITE_FAULT
        return FALSE;
    }
    g_LastError = 0;
    return TRUE;
}

HANDLE FindFirstFileA(LPCSTR lpFileName, LPWIN32_FIND_DATAA lpFindFileData) {
    if (!lpFileName || !lpFindFileData) {
        g_LastError = 87;
        return INVALID_HANDLE_VALUE;
    }

    char norm[1024];
    VFS_NormalizePath(lpFileName, norm, sizeof(norm));
    std::string pathStr(norm);

    std::string dirPart = ".";
    std::string pattern = pathStr;
    size_t lastSlash = pathStr.find_last_of('/');
    if (lastSlash != std::string::npos) {
        dirPart = (lastSlash == 0) ? "/" : pathStr.substr(0, lastSlash);
        pattern = pathStr.substr(lastSlash + 1);
    }

    char resolvedDir[1024];
    if (!VFS_ResolvePath(dirPart.c_str(), resolvedDir, sizeof(resolvedDir))) {
        g_LastError = 2;
        return INVALID_HANDLE_VALUE;
    }

    DIR* dir = opendir(resolvedDir);
    if (!dir) {
        g_LastError = 2;
        return INVALID_HANDLE_VALUE;
    }

    std::vector<std::string> matches;
    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        if (WildcardMatch(pattern.c_str(), entry->d_name)) {
            matches.emplace_back(entry->d_name);
        }
    }
    closedir(dir);

    if (matches.empty()) {
        g_LastError = 2; // ERROR_FILE_NOT_FOUND
        return INVALID_HANDLE_VALUE;
    }

    Win32Handle* h = new Win32Handle();
    h->type = HandleType::Find;
    h->findDir = resolvedDir;
    h->findResults = std::move(matches);
    h->findIndex = 1;

    FillFindData(h->findDir, h->findResults[0], lpFindFileData);
    g_LastError = 0;
    return AllocHandle(h);
}

BOOL FindNextFileA(HANDLE hFindFile, LPWIN32_FIND_DATAA lpFindFileData) {
    if (!lpFindFileData) return FALSE;
    Win32Handle* h = LookupHandle(hFindFile);
    if (!h || h->type != HandleType::Find) {
        g_LastError = 6;
        return FALSE;
    }
    if (h->findIndex >= h->findResults.size()) {
        g_LastError = 18; // ERROR_NO_MORE_FILES
        return FALSE;
    }
    FillFindData(h->findDir, h->findResults[h->findIndex++], lpFindFileData);
    g_LastError = 0;
    return TRUE;
}

BOOL FindClose(HANDLE hFindFile) {
    return CloseHandle(hFindFile);
}

char* _fullpath(char* absPath, const char* relPath, size_t maxLength) {
    if (!relPath || !absPath || maxLength == 0) return nullptr;

    char vfsResolved[1024];
    if (VFS_ResolvePath(relPath, vfsResolved, sizeof(vfsResolved))) {
        std::strncpy(absPath, vfsResolved, maxLength - 1);
        absPath[maxLength - 1] = '\0';
        return absPath;
    }

    char norm[1024];
    VFS_NormalizePath(relPath, norm, sizeof(norm));

    if (norm[0] == '/') {
        std::strncpy(absPath, norm, maxLength - 1);
        absPath[maxLength - 1] = '\0';
        return absPath;
    }

    char cwd[1024];
    if (!getcwd(cwd, sizeof(cwd))) {
        std::strncpy(absPath, norm, maxLength - 1);
        absPath[maxLength - 1] = '\0';
        return absPath;
    }

    std::string combined = std::string(cwd) + "/" + norm;
    char finalNorm[1024];
    VFS_NormalizePath(combined.c_str(), finalNorm, sizeof(finalNorm));
    std::strncpy(absPath, finalNorm, maxLength - 1);
    absPath[maxLength - 1] = '\0';
    return absPath;
}

LPVOID VirtualAlloc(LPVOID /*lpAddress*/, size_t dwSize, DWORD /*flAllocationType*/, DWORD /*flProtect*/) {
    if (dwSize == 0) return nullptr;
    return std::calloc(1, dwSize);
}

BOOL VirtualFree(LPVOID lpAddress, size_t /*dwSize*/, DWORD /*dwFreeType*/) {
    if (!lpAddress) return FALSE;
    std::free(lpAddress);
    return TRUE;
}

BOOL DosDateTimeToFileTime(WORD wFatDate, WORD wFatTime, FILETIME* lpFileTime) {
    if (!lpFileTime) return FALSE;
    int year = ((wFatDate >> 9) & 0x7F) + 1980;
    int month = (wFatDate >> 5) & 0x0F;
    int day = wFatDate & 0x1F;
    int hour = (wFatTime >> 11) & 0x1F;
    int minute = (wFatTime >> 5) & 0x3F;
    int second = (wFatTime & 0x1F) * 2;
    struct tm t = {};
    t.tm_year = year - 1900;
    t.tm_mon = month > 0 ? month - 1 : 0;
    t.tm_mday = day > 0 ? day : 1;
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_sec = second;
    time_t unixTime = mktime(&t);
    if (unixTime < 0) unixTime = 0;
    UnixTimeToFileTime(unixTime, lpFileTime);
    return TRUE;
}

BOOL CopyFileA(LPCSTR lpExistingFileName, LPCSTR lpNewFileName, BOOL bFailIfExists) {
    if (!lpExistingFileName || !lpNewFileName) {
        g_LastError = 87; // ERROR_INVALID_PARAMETER
        return FALSE;
    }

    char srcPath[1024];
    if (!VFS_ResolvePath(lpExistingFileName, srcPath, sizeof(srcPath))) {
        VFS_NormalizePath(lpExistingFileName, srcPath, sizeof(srcPath));
    }

    char dstPath[1024];
    VFS_NormalizePath(lpNewFileName, dstPath, sizeof(dstPath));

    if (bFailIfExists && access(dstPath, F_OK) == 0) {
        g_LastError = 80; // ERROR_FILE_EXISTS
        return FALSE;
    }

    FILE* in = std::fopen(srcPath, "rb");
    if (!in) {
        g_LastError = 2; // ERROR_FILE_NOT_FOUND
        return FALSE;
    }

    FILE* out = std::fopen(dstPath, "wb");
    if (!out) {
        std::fclose(in);
        g_LastError = 5; // ERROR_ACCESS_DENIED
        return FALSE;
    }

    char buf[16384];
    bool ok = true;
    while (true) {
        size_t n = std::fread(buf, 1, sizeof(buf), in);
        if (n > 0) {
            if (std::fwrite(buf, 1, n, out) != n) {
                ok = false;
                break;
            }
        }
        if (n < sizeof(buf)) {
            if (std::ferror(in)) {
                ok = false;
            }
            break;
        }
    }

    std::fclose(in);
    if (std::fclose(out) != 0) {
        ok = false;
    }
    g_LastError = ok ? 0 : 5;
    return ok ? TRUE : FALSE;
}

} // extern "C"
