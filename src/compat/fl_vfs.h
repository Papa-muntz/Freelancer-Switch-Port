#pragma once

#include <cstddef>

#ifdef __cplusplus
extern "C" {
#endif

// Configure optional root directory for VFS fallback (e.g. "sdmc:/switch/freelancer")
void VFS_SetRoot(const char* rootPath);

// Get currently configured root directory for VFS fallback (returns "" if unset; never NULL, no trailing slash)
const char* VFS_GetRoot();

// Pre-index a directory tree into the case-insensitive cache (optional, speeds up lookups)
void VFS_IndexDirectory(const char* dirPath);

// Normalize a Windows/POSIX path (converts '\' to '/', collapses '.' and '..', strips drive letters)
void VFS_NormalizePath(const char* inPath, char* outPath, size_t outSize);

// Resolve a path case-insensitively on POSIX / SD card filesystems.
// Returns 1 if an existing file/directory was found on disk (and writes its real path to outPath),
// or 0 if not found (outPath still receives the normalized path).
int VFS_ResolvePath(const char* inPath, char* outPath, size_t outSize);

#ifdef __cplusplus
}
#endif
