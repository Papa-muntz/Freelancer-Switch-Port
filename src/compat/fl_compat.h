#pragma once

#include "windows.h"
#include <chrono>
#include <thread>
#include <mutex>

#ifdef __cplusplus
extern "C" {
#endif

// Win32 synchronization API emulation
void InitializeCriticalSection(CRITICAL_SECTION* lpCriticalSection);
void DeleteCriticalSection(CRITICAL_SECTION* lpCriticalSection);
void EnterCriticalSection(CRITICAL_SECTION* lpCriticalSection);
void LeaveCriticalSection(CRITICAL_SECTION* lpCriticalSection);

// Time / Performance Counter emulation (LARGE_INTEGER declared in windows.h)
DWORD timeGetTime(void);
void Sleep(DWORD dwMilliseconds);

#ifdef __cplusplus
}
#endif
