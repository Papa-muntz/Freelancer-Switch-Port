#pragma once

#include "windows.h"
#include "unknwn.h"

typedef wchar_t OLECHAR;
typedef OLECHAR* BSTR;
typedef unsigned short VARTYPE;
typedef short VARIANT_BOOL;
typedef GUID CLSID;
typedef GUID IID;

#ifndef CLSCTX_INPROC_SERVER
#define CLSCTX_INPROC_SERVER  0x1
#define CLSCTX_INPROC_HANDLER 0x2
#define CLSCTX_LOCAL_SERVER   0x4
#endif

#ifndef VT_EMPTY
#define VT_EMPTY 0
#define VT_BSTR  8
#endif

typedef struct tagVARIANT {
    VARTYPE vt;
    WORD wReserved1;
    WORD wReserved2;
    WORD wReserved3;
    union {
        BSTR bstrVal;
        void* byref;
        int64_t llVal;
    };
} VARIANT;

inline BSTR SysAllocStringByteLen(const char* psz, UINT len) {
    if (!psz && len == 0) return nullptr;
    size_t bytes = len + sizeof(uint32_t) + 2;
    auto* raw = static_cast<uint8_t*>(std::calloc(1, bytes));
    if (!raw) return nullptr;
    *reinterpret_cast<uint32_t*>(raw) = len;
    if (psz && len > 0) std::memcpy(raw + sizeof(uint32_t), psz, len);
    return reinterpret_cast<BSTR>(raw + sizeof(uint32_t));
}

inline UINT SysStringByteLen(BSTR bstr) {
    if (!bstr) return 0;
    return *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(bstr) - sizeof(uint32_t));
}

inline void SysFreeString(BSTR bstr) {
    if (!bstr) return;
    std::free(reinterpret_cast<uint8_t*>(bstr) - sizeof(uint32_t));
}

inline HRESULT VariantClear(VARIANT* pvarg) {
    if (!pvarg) return E_INVALIDARG;
    if (pvarg->vt == VT_BSTR && pvarg->bstrVal) {
        SysFreeString(pvarg->bstrVal);
    }
    std::memset(pvarg, 0, sizeof(*pvarg));
    return S_OK;
}

#ifdef __cplusplus
extern "C" {
#endif
HRESULT CoInitialize(LPVOID pvReserved);
void CoUninitialize(void);
HRESULT CoCreateInstance(REFGUID rclsid, IUnknown* pUnkOuter, DWORD dwClsContext, REFGUID riid, LPVOID* ppv);
#ifdef __cplusplus
}
#endif
