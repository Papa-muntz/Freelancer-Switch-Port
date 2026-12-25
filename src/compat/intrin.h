#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifndef _ReturnAddress
#define _ReturnAddress() __builtin_return_address(0)
#endif

#ifndef _AddressOfReturnAddress
#define _AddressOfReturnAddress() __builtin_frame_address(0)
#endif

inline uint64_t __rdtsc(void) {
#if defined(__aarch64__)
    uint64_t val = 0;
#if defined(__SWITCH__)
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(val));
#else
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(val));
#endif
    return val;
#elif defined(__x86_64__) || defined(__i386__)
    return __builtin_ia32_rdtsc();
#else
    return 0;
#endif
}
