#pragma once

#include "windows.h"
#include "unknwn.h"
#include "mmreg.h"
#include "d3d8.h"

#define DS_OK                    0
#define DSERR_GENERIC            E_FAIL
#define DSERR_INVALIDPARAM       E_INVALIDARG
#define DSERR_BUFFERLOST         ((HRESULT)0x88780096L)

#define DSSCL_NORMAL             0x00000001
#define DSSCL_PRIORITY           0x00000002
#define DSSCL_EXCLUSIVE          0x00000003
#define DSSCL_WRITEPRIMARY       0x00000004

#define DSBCAPS_PRIMARYBUFFER    0x00000001
#define DSBCAPS_STATIC           0x00000002
#define DSBCAPS_LOCHARDWARE      0x00000004
#define DSBCAPS_LOCSOFTWARE      0x00000008
#define DSBCAPS_CTRL3D           0x00000010
#define DSBCAPS_CTRLFREQUENCY    0x00000020
#define DSBCAPS_CTRLPAN          0x00000040
#define DSBCAPS_CTRLVOLUME       0x00000080
#define DSBCAPS_CTRLPOSITIONNOTIFY 0x00000100
#define DSBCAPS_GLOBALFOCUS      0x00008000
#define DSBCAPS_GETCURRENTPOSITION2 0x00010000
#define DSBCAPS_MUTE3DATMAXDISTANCE 0x00020000

#define DSBPLAY_LOOPING          0x00000001
#define DSBPLAY_LOCHARDWARE      0x00000002
#define DSBPLAY_LOCSOFTWARE      0x00000004

#define DSBSTATUS_PLAYING        0x00000001
#define DSBSTATUS_BUFFERLOST     0x00000002
#define DSBSTATUS_LOOPING        0x00000004

#define DSBLOCK_FROMWRITECURSOR  0x00000001
#define DSBLOCK_ENTIREBUFFER     0x00000002

#define DS3DMODE_NORMAL          0x00000000
#define DS3DMODE_HEADRELATIVE    0x00000001
#define DS3DMODE_DISABLE         0x00000002

#define DS3D_IMMEDIATE           0x00000000
#define DS3D_DEFERRED            0x00000001

#define DSBPN_OFFSETSTOP         0xFFFFFFFF

#define DSSPEAKER_HEADPHONE      0x00000001
#define DSSPEAKER_MONO           0x00000002
#define DSSPEAKER_QUAD           0x00000003
#define DSSPEAKER_STEREO         0x00000004
#define DSSPEAKER_SURROUND       0x00000005
#define DSSPEAKER_5POINT1        0x00000006
#define DSSPEAKER_COMBINED(c, g) ((DWORD)(((BYTE)(c)) | ((DWORD)((BYTE)(g))) << 16))

#define DSCAPS_EMULDRIVER        0x00000020

static const GUID DS3DALG_NO_VIRTUALIZATION = {
    0xc241333f, 0x1c1b, 0x11d2, {0x94, 0xf5, 0x00, 0xc0, 0x4f, 0xc2, 0x8a, 0xca}};

typedef struct _DSCAPS {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwMinSecondarySampleRate;
    DWORD dwMaxSecondarySampleRate;
    DWORD dwPrimaryBuffers;
    DWORD dwMaxHwMixingAllBuffers;
    DWORD dwMaxHwMixingStaticBuffers;
    DWORD dwMaxHwMixingStreamingBuffers;
    DWORD dwFreeHwMixingAllBuffers;
    DWORD dwFreeHwMixingStaticBuffers;
    DWORD dwFreeHwMixingStreamingBuffers;
    DWORD dwMaxHw3DAllBuffers;
    DWORD dwMaxHw3DStaticBuffers;
    DWORD dwMaxHw3DStreamingBuffers;
    DWORD dwFreeHw3DAllBuffers;
    DWORD dwFreeHw3DStaticBuffers;
    DWORD dwFreeHw3DStreamingBuffers;
    DWORD dwTotalHwMemBytes;
    DWORD dwFreeHwMemBytes;
    DWORD dwMaxContigFreeHwMemBytes;
    DWORD dwUnlockTransferRateHwBuffers;
    DWORD dwPlayCpuOverheadSwBuffers;
    DWORD dwReserved1;
    DWORD dwReserved2;
} DSCAPS, *LPDSCAPS;

typedef struct _DSBCAPS {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwUnlockTransferRate;
    DWORD dwPlayCpuOverhead;
} DSBCAPS, *LPDSBCAPS;

typedef struct _DSBUFFERDESC {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwReserved;
    LPWAVEFORMATEX lpwfxFormat;
    GUID guid3DAlgorithm;
} DSBUFFERDESC, *LPDSBUFFERDESC;
typedef const DSBUFFERDESC* LPCDSBUFFERDESC;

typedef struct _DS3DBUFFER {
    DWORD dwSize;
    D3DVECTOR vPosition;
    D3DVECTOR vVelocity;
    DWORD dwInsideConeAngle;
    DWORD dwOutsideConeAngle;
    D3DVECTOR vConeOrientation;
    LONG lConeOutsideVolume;
    float flMinDistance;
    float flMaxDistance;
    DWORD dwMode;
} DS3DBUFFER, *LPDS3DBUFFER;
typedef const DS3DBUFFER* LPCDS3DBUFFER;

typedef struct _DS3DLISTENER {
    DWORD dwSize;
    D3DVECTOR vPosition;
    D3DVECTOR vVelocity;
    D3DVECTOR vOrientFront;
    D3DVECTOR vOrientTop;
    float flDistanceFactor;
    float flRolloffFactor;
    float flDopplerFactor;
} DS3DLISTENER, *LPDS3DLISTENER;
typedef const DS3DLISTENER* LPCDS3DLISTENER;

typedef struct _DSBPOSITIONNOTIFY {
    DWORD dwOffset;
    HANDLE hEventNotify;
} DSBPOSITIONNOTIFY, *LPDSBPOSITIONNOTIFY;
typedef const DSBPOSITIONNOTIFY* LPCDSBPOSITIONNOTIFY;

struct IDirectSound;
struct IDirectSoundBuffer;
struct IDirectSound3DBuffer;
struct IDirectSound3DListener;
struct IDirectSoundNotify;
struct IKsPropertySet;

typedef IDirectSound* LPDIRECTSOUND;
typedef IDirectSoundBuffer* LPDIRECTSOUNDBUFFER;
typedef IDirectSound3DBuffer* LPDIRECTSOUND3DBUFFER;
typedef IDirectSound3DListener* LPDIRECTSOUND3DLISTENER;
typedef IDirectSoundNotify* LPDIRECTSOUNDNOTIFY;
typedef IKsPropertySet* LPKSPROPERTYSET;

struct IDirectSoundBuffer : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCaps(LPDSBCAPS pDSBufferCaps) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentPosition(LPDWORD pdwCurrentPlayCursor, LPDWORD pdwCurrentWriteCursor) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetFormat(LPWAVEFORMATEX pwfxFormat, DWORD dwSizeAllocated, LPDWORD pdwSizeWritten) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetVolume(LPLONG plVolume) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPan(LPLONG plPan) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetFrequency(LPDWORD pdwFrequency) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetStatus(LPDWORD pdwStatus) = 0;
    virtual HRESULT STDMETHODCALLTYPE Initialize(LPDIRECTSOUND pDirectSound, LPCDSBUFFERDESC pcDSBufferDesc) = 0;
    virtual HRESULT STDMETHODCALLTYPE Lock(DWORD dwOffset, DWORD dwBytes, LPVOID* ppvAudioPtr1, LPDWORD pdwAudioBytes1, LPVOID* ppvAudioPtr2, LPDWORD pdwAudioBytes2, DWORD dwFlags) = 0;
    virtual HRESULT STDMETHODCALLTYPE Play(DWORD dwReserved1, DWORD dwPriority, DWORD dwFlags) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD dwNewPosition) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetFormat(LPCWAVEFORMATEX pcfxFormat) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetVolume(LONG lVolume) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPan(LONG lPan) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetFrequency(DWORD dwFrequency) = 0;
    virtual HRESULT STDMETHODCALLTYPE Stop() = 0;
    virtual HRESULT STDMETHODCALLTYPE Unlock(LPVOID pvAudioPtr1, DWORD dwAudioBytes1, LPVOID pvAudioPtr2, DWORD dwAudioBytes2) = 0;
    virtual HRESULT STDMETHODCALLTYPE Restore() = 0;
};

struct IDirectSound3DBuffer : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetAllParameters(LPDS3DBUFFER pDs3dBuffer) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConeAngles(LPDWORD pdwInsideConeAngle, LPDWORD pdwOutsideConeAngle) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConeOrientation(D3DVECTOR* pvOrientation) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConeOutsideVolume(LPLONG plConeOutsideVolume) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMaxDistance(float* pflMaxDistance) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMinDistance(float* pflMinDistance) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMode(LPDWORD pdwMode) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPosition(D3DVECTOR* pvPosition) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetVelocity(D3DVECTOR* pvVelocity) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDS3DBUFFER pcDs3dBuffer, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetConeAngles(DWORD dwInsideConeAngle, DWORD dwOutsideConeAngle, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetConeOrientation(float x, float y, float z, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetConeOutsideVolume(LONG lConeOutsideVolume, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMaxDistance(float flMaxDistance, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMinDistance(float flMinDistance, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMode(DWORD dwMode, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPosition(float x, float y, float z, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetVelocity(float x, float y, float z, DWORD dwApply) = 0;
};

struct IDirectSound3DListener : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetAllParameters(LPDS3DLISTENER pListener) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDistanceFactor(float* pflDistanceFactor) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDopplerFactor(float* pflDopplerFactor) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetOrientation(D3DVECTOR* pvOrientFront, D3DVECTOR* pvOrientTop) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPosition(D3DVECTOR* pvPosition) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRolloffFactor(float* pflRolloffFactor) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetVelocity(D3DVECTOR* pvVelocity) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDS3DLISTENER pcListener, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDistanceFactor(float flDistanceFactor, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDopplerFactor(float flDopplerFactor, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetOrientation(float xFront, float yFront, float zFront, float xTop, float yTop, float zTop, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPosition(float x, float y, float z, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetRolloffFactor(float flRolloffFactor, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetVelocity(float x, float y, float z, DWORD dwApply) = 0;
    virtual HRESULT STDMETHODCALLTYPE CommitDeferredSettings() = 0;
};

struct IDirectSoundNotify : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SetNotificationPositions(DWORD dwPositionNotifies, LPCDSBPOSITIONNOTIFY pcPositionNotifies) = 0;
};

struct IKsPropertySet : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Get(REFGUID rguidPropSet, ULONG ulId, LPVOID pInstanceData, ULONG ulInstanceLength, LPVOID pPropertyData, ULONG ulDataLength, ULONG* pulBytesReturned) = 0;
    virtual HRESULT STDMETHODCALLTYPE Set(REFGUID rguidPropSet, ULONG ulId, LPVOID pInstanceData, ULONG ulInstanceLength, LPVOID pPropertyData, ULONG ulDataLength) = 0;
    virtual HRESULT STDMETHODCALLTYPE QuerySupport(REFGUID rguidPropSet, ULONG ulId, ULONG* pulTypeSupport) = 0;
};

struct IDirectSound : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreateSoundBuffer(LPCDSBUFFERDESC pcDSBufferDesc, LPDIRECTSOUNDBUFFER* ppDSBuffer, IUnknown* pUnkOuter) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCaps(LPDSCAPS pDSCaps) = 0;
    virtual HRESULT STDMETHODCALLTYPE DuplicateSoundBuffer(LPDIRECTSOUNDBUFFER pDSBufferOriginal, LPDIRECTSOUNDBUFFER* ppDSBufferDuplicate) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND hwnd, DWORD dwLevel) = 0;
    virtual HRESULT STDMETHODCALLTYPE Compact() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSpeakerConfig(LPDWORD pdwSpeakerConfig) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetSpeakerConfig(DWORD dwSpeakerConfig) = 0;
    virtual HRESULT STDMETHODCALLTYPE Initialize(const GUID* pcGuidDevice) = 0;
};

#ifdef __cplusplus
extern "C" {
#endif

HRESULT DirectSoundCreate(const GUID* pcGuidDevice, LPDIRECTSOUND* ppDS, IUnknown* pUnkOuter);
HRESULT CoInitialize(LPVOID pvReserved);
void CoUninitialize(void);
HRESULT CoCreateInstance(REFGUID rclsid, IUnknown* pUnkOuter, DWORD dwClsContext, REFGUID riid, LPVOID* ppv);

#ifndef CLSCTX_INPROC_SERVER
#define CLSCTX_INPROC_SERVER 1
#endif

#ifdef __cplusplus
}
#endif
