#pragma once

#include "windows.h"

#ifndef _P_WAIT
#define _P_WAIT 0
#endif

inline intptr_t _spawnl(int, const char*, const char*, ...) { return -1; }

inline uintptr_t _beginthreadex(void* security, unsigned stack_size,
                                unsigned (__stdcall *start_address)(void*),
                                void* arglist, unsigned initflag, unsigned* thrdaddr) {
    DWORD tid = 0;
    HANDLE h = CreateThread(security, stack_size,
                            reinterpret_cast<LPTHREAD_START_ROUTINE>(start_address),
                            arglist, initflag, &tid);
    if (thrdaddr) *thrdaddr = tid;
    return reinterpret_cast<uintptr_t>(h);
}

inline void _endthreadex(unsigned) {}
