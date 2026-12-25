#pragma once

#include "windows.h"
#include "unknwn.h"

#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif

#define DI_OK               0
#define DIERR_GENERIC       E_FAIL
#define DIERR_INVALIDPARAM  E_INVALIDARG
#define DIERR_INPUTLOST     ((HRESULT)0x8007001EL)
#define DIERR_NOTACQUIRED   ((HRESULT)0x8007001CL)

#define DISCL_EXCLUSIVE     0x00000001
#define DISCL_NONEXCLUSIVE  0x00000002
#define DISCL_FOREGROUND    0x00000004
#define DISCL_BACKGROUND    0x00000008

#define DIPH_DEVICE         0
#define DIPH_BYOFFSET       1
#define DIPROP_BUFFERSIZE   ((const void*)1)

#define DIMOFS_X            0
#define DIMOFS_Y            4
#define DIMOFS_Z            8
#define DIMOFS_BUTTON0      12
#define DIMOFS_BUTTON1      13
#define DIMOFS_BUTTON2      14
#define DIMOFS_BUTTON3      15
#define DIMOFS_BUTTON4      16
#define DIMOFS_BUTTON5      17
#define DIMOFS_BUTTON6      18
#define DIMOFS_BUTTON7      19

typedef struct _DIMOUSESTATE2 {
    LONG lX;
    LONG lY;
    LONG lZ;
    BYTE rgbButtons[8];
} DIMOUSESTATE2, *LPDIMOUSESTATE2;

typedef struct _DIDEVICEOBJECTDATA {
    DWORD     dwOfs;
    DWORD     dwData;
    DWORD     dwTimeStamp;
    DWORD     dwSequence;
    DWORD_PTR uAppData;
} DIDEVICEOBJECTDATA, *LPDIDEVICEOBJECTDATA;

typedef struct _DIPROPHEADER {
    DWORD dwSize;
    DWORD dwHeaderSize;
    DWORD dwObj;
    DWORD dwHow;
} DIPROPHEADER, *LPDIPROPHEADER;

typedef struct _DIPROPDWORD {
    DIPROPHEADER diph;
    DWORD        dwData;
} DIPROPDWORD, *LPDIPROPDWORD;

typedef struct _DIDATAFORMAT {
    DWORD dwSize;
    DWORD dwObjSize;
    DWORD dwFlags;
    DWORD dwDataSize;
    DWORD dwNumObjs;
    void* rgodf;
} DIDATAFORMAT, *LPDIDATAFORMAT;
typedef const DIDATAFORMAT* LPCDIDATAFORMAT;

static const GUID GUID_SysMouse = {
    0x6F1D2B60, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
static const GUID IID_IDirectInput8A = {
    0xBF798030, 0x483A, 0x4DA2, {0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00}};

extern const DIDATAFORMAT c_dfDIMouse2;

struct IDirectInputDevice8A : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCapabilities(void* lpDIDevCaps) = 0;
    virtual HRESULT STDMETHODCALLTYPE EnumObjects(void* lpCallback, LPVOID pvRef, DWORD dwFlags) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProperty(const void* rguidProp, LPDIPROPHEADER pdiph) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProperty(const void* rguidProp, const DIPROPHEADER* pdiph) = 0;
    virtual HRESULT STDMETHODCALLTYPE Acquire(void) = 0;
    virtual HRESULT STDMETHODCALLTYPE Unacquire(void) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD cbData, LPVOID lpvData) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceData(DWORD cbObjectData, LPDIDEVICEOBJECTDATA rgdod, LPDWORD pdwInOut, DWORD dwFlags) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT lpdf) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEventNotification(HANDLE hEvent) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND hwnd, DWORD dwFlags) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetObjectInfo(void* pdidoi, DWORD dwObj, DWORD dwHow) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceInfo(void* pdidi) = 0;
    virtual HRESULT STDMETHODCALLTYPE RunControlPanel(HWND hwndOwner, DWORD dwFlags) = 0;
    virtual HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE hinst, DWORD dwVersion, REFGUID rguid) = 0;
    virtual HRESULT STDMETHODCALLTYPE Poll(void) = 0;
};

struct IDirectInput8A : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreateDevice(REFGUID rguid, IDirectInputDevice8A** lplpDirectInputDevice, IUnknown* pUnkOuter) = 0;
    virtual HRESULT STDMETHODCALLTYPE EnumDevices(DWORD dwDevType, void* lpCallback, LPVOID pvRef, DWORD dwFlags) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceStatus(REFGUID rguidInstance) = 0;
    virtual HRESULT STDMETHODCALLTYPE RunControlPanel(HWND hwndOwner, DWORD dwFlags) = 0;
    virtual HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE hinst, DWORD dwVersion) = 0;
};

#ifdef __cplusplus
extern "C" {
#endif

HRESULT DirectInput8Create(HINSTANCE hinst, DWORD dwVersion, REFIID riidltf, LPVOID* ppvOut, IUnknown* punkOuter);
BOOL GetCursorPos(LPPOINT lpPoint);
BOOL SetCursorPos(int X, int Y);

#ifdef __cplusplus
}
#endif
