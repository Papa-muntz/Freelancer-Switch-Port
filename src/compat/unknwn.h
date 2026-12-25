#pragma once

#include "windows.h"

#ifndef STDMETHODCALLTYPE
#define STDMETHODCALLTYPE
#endif

#ifndef REFIID
typedef const GUID& REFIID;
#endif

#ifndef REFGUID
typedef const GUID& REFGUID;
#endif

#ifndef LPLONG
typedef LONG* LPLONG;
#endif

#ifndef LPBYTE
typedef BYTE* LPBYTE;
#endif

#ifndef DWORD_PTR
typedef uintptr_t DWORD_PTR;
#endif

#ifndef HICON
typedef void* HICON;
#endif

#ifndef E_NOINTERFACE
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#endif

#ifndef E_POINTER
#define E_POINTER ((HRESULT)0x80004003L)
#endif

struct IUnknown {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) = 0;
    virtual ULONG STDMETHODCALLTYPE AddRef(void) = 0;
    virtual ULONG STDMETHODCALLTYPE Release(void) = 0;
};
