#pragma once

#include "windows.h"

typedef void* HIMC;
typedef struct tagCANDIDATELIST {
    DWORD dwSize;
    DWORD dwStyle;
    DWORD dwCount;
    DWORD dwSelection;
    DWORD dwPageStart;
    DWORD dwPageSize;
    DWORD dwOffset[1];
} CANDIDATELIST, *LPCANDIDATELIST;

#ifndef GCS_COMPSTR
#define GCS_COMPSTR       0x0008
#define GCS_COMPATTR      0x0010
#define GCS_COMPCLAUSE    0x0020
#define GCS_CURSORPOS     0x0080
#define GCS_RESULTSTR     0x0800
#define IME_CMODE_NATIVE  0x0001
#define IME_CMODE_FULLSHAPE 0x0008
#endif

inline HIMC ImmGetContext(HWND) { return nullptr; }
inline BOOL ImmReleaseContext(HWND, HIMC) { return TRUE; }
inline HIMC ImmAssociateContext(HWND, HIMC) { return nullptr; }
inline LONG ImmGetCompositionStringW(HIMC, DWORD, LPVOID, DWORD) { return 0; }
inline LONG ImmGetCompositionStringA(HIMC, DWORD, LPVOID, DWORD) { return 0; }
inline DWORD ImmGetCandidateListW(HIMC, DWORD, LPCANDIDATELIST, DWORD) { return 0; }
inline BOOL ImmGetConversionStatus(HIMC, LPDWORD lpfdwConversion, LPDWORD lpfdwSentence) {
    if (lpfdwConversion) *lpfdwConversion = 0;
    if (lpfdwSentence) *lpfdwSentence = 0;
    return FALSE;
}
inline BOOL ImmSetConversionStatus(HIMC, DWORD, DWORD) { return FALSE; }
inline BOOL ImmGetOpenStatus(HIMC) { return FALSE; }
inline BOOL ImmSetOpenStatus(HIMC, BOOL) { return FALSE; }
inline BOOL ImmNotifyIME(HIMC, DWORD, DWORD, DWORD) { return FALSE; }
inline DWORD ImmGetProperty(void*, DWORD) { return 0; }
inline void* GetKeyboardLayout(DWORD) { return nullptr; }
inline UINT ImmGetVirtualKey(HWND) { return 0; }
