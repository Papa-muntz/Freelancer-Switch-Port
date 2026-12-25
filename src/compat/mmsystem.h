#pragma once

#include "windows.h"
#include "mmreg.h"

typedef UINT MMRESULT;
typedef DWORD FOURCC;

#define MMSYSERR_NOERROR 0
#define MMSYSERR_ERROR   1

#ifndef MAKEFOURCC
#define MAKEFOURCC(ch0, ch1, ch2, ch3) \
    ((DWORD)(BYTE)(ch0) | ((DWORD)(BYTE)(ch1) << 8) | \
    ((DWORD)(BYTE)(ch2) << 16) | ((DWORD)(BYTE)(ch3) << 24))
#endif

#ifdef __cplusplus
extern "C" {
#endif

DWORD timeGetTime(void);

#ifdef __cplusplus
}
#endif
