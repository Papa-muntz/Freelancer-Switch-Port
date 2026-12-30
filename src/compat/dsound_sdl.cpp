#include "dsound.h"
#include "msacm.h"
#include "mmsystem.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "third_party/dr_mp3.h"

#ifdef RPSDL_HAVE_SDL2
#include <SDL.h>
#endif

namespace {

// Retail DirectSound GUIDs
const GUID kGuidNull = {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};
const GUID kClsidDirectSound = {0x47D4D946, 0x62E8, 0x11CF, {0x93, 0xBC, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
const GUID kIidDirectSound = {0x279AFA83, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
const GUID kIidDirectSound3DListener = {0x279AFA84, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
const GUID kIidDirectSound3DBuffer = {0x279AFA86, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
const GUID kIidDirectSoundNotify = {0xB0210783, 0x89CD, 0x11D0, {0xAF, 0x08, 0x00, 0xA0, 0xC9, 0x25, 0xCD, 0x16}};

inline bool GuidEquals(const GUID& a, const GUID& b) {
    return std::memcmp(&a, &b, sizeof(GUID)) == 0;
}

float DbToLinear(LONG millibels) {
    if (millibels <= -10000) return 0.0f;
    if (millibels >= 0) return 1.0f;
    return std::pow(10.0f, static_cast<float>(millibels) / 2000.0f);
}

class FDirectSound;

class FDirectSoundBuffer final : public IDirectSoundBuffer,
                                 public IDirectSound3DBuffer,
                                 public IDirectSound3DListener,
                                 public IDirectSoundNotify {
public:
    FDirectSoundBuffer(FDirectSound* owner, const DSBUFFERDESC* desc);
    ~FDirectSoundBuffer();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // IDirectSoundBuffer
    HRESULT STDMETHODCALLTYPE GetCaps(LPDSBCAPS pDSBufferCaps) override;
    HRESULT STDMETHODCALLTYPE GetCurrentPosition(LPDWORD pdwCurrentPlayCursor, LPDWORD pdwCurrentWriteCursor) override;
    HRESULT STDMETHODCALLTYPE GetFormat(LPWAVEFORMATEX pwfxFormat, DWORD dwSizeAllocated, LPDWORD pdwSizeWritten) override;
    HRESULT STDMETHODCALLTYPE GetVolume(LPLONG plVolume) override;
    HRESULT STDMETHODCALLTYPE GetPan(LPLONG plPan) override;
    HRESULT STDMETHODCALLTYPE GetFrequency(LPDWORD pdwFrequency) override;
    HRESULT STDMETHODCALLTYPE GetStatus(LPDWORD pdwStatus) override;
    HRESULT STDMETHODCALLTYPE Initialize(LPDIRECTSOUND pDirectSound, LPCDSBUFFERDESC pcDSBufferDesc) override;
    HRESULT STDMETHODCALLTYPE Lock(DWORD dwOffset, DWORD dwBytes, LPVOID* ppvAudioPtr1, LPDWORD pdwAudioBytes1,
                                   LPVOID* ppvAudioPtr2, LPDWORD pdwAudioBytes2, DWORD dwFlags) override;
    HRESULT STDMETHODCALLTYPE Play(DWORD dwReserved1, DWORD dwPriority, DWORD dwFlags) override;
    HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD dwNewPosition) override;
    HRESULT STDMETHODCALLTYPE SetFormat(LPCWAVEFORMATEX pcfxFormat) override;
    HRESULT STDMETHODCALLTYPE SetVolume(LONG lVolume) override;
    HRESULT STDMETHODCALLTYPE SetPan(LONG lPan) override;
    HRESULT STDMETHODCALLTYPE SetFrequency(DWORD dwFrequency) override;
    HRESULT STDMETHODCALLTYPE Stop() override;
    HRESULT STDMETHODCALLTYPE Unlock(LPVOID pvAudioPtr1, DWORD dwAudioBytes1, LPVOID pvAudioPtr2, DWORD dwAudioBytes2) override;
    HRESULT STDMETHODCALLTYPE Restore() override;

    // IDirectSound3DBuffer
    HRESULT STDMETHODCALLTYPE GetAllParameters(LPDS3DBUFFER pDs3dBuffer) override;
    HRESULT STDMETHODCALLTYPE GetConeAngles(LPDWORD pdwInsideConeAngle, LPDWORD pdwOutsideConeAngle) override;
    HRESULT STDMETHODCALLTYPE GetConeOrientation(D3DVECTOR* pvOrientation) override;
    HRESULT STDMETHODCALLTYPE GetConeOutsideVolume(LPLONG plConeOutsideVolume) override;
    HRESULT STDMETHODCALLTYPE GetMaxDistance(float* pflMaxDistance) override;
    HRESULT STDMETHODCALLTYPE GetMinDistance(float* pflMinDistance) override;
    HRESULT STDMETHODCALLTYPE GetMode(LPDWORD pdwMode) override;
    HRESULT STDMETHODCALLTYPE GetPosition(D3DVECTOR* pvPosition) override;
    HRESULT STDMETHODCALLTYPE GetVelocity(D3DVECTOR* pvVelocity) override;
    HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDS3DBUFFER pcDs3dBuffer, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetConeAngles(DWORD dwInsideConeAngle, DWORD dwOutsideConeAngle, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetConeOrientation(float x, float y, float z, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetConeOutsideVolume(LONG lConeOutsideVolume, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetMaxDistance(float flMaxDistance, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetMinDistance(float flMinDistance, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetMode(DWORD dwMode, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetPosition(float x, float y, float z, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetVelocity(float x, float y, float z, DWORD dwApply) override;

    // IDirectSound3DListener
    HRESULT STDMETHODCALLTYPE GetAllParameters(LPDS3DLISTENER pListener) override;
    HRESULT STDMETHODCALLTYPE GetDistanceFactor(float* pflDistanceFactor) override;
    HRESULT STDMETHODCALLTYPE GetDopplerFactor(float* pflDopplerFactor) override;
    HRESULT STDMETHODCALLTYPE GetOrientation(D3DVECTOR* pvOrientFront, D3DVECTOR* pvOrientTop) override;
    HRESULT STDMETHODCALLTYPE GetRolloffFactor(float* pflRolloffFactor) override;
    HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDS3DLISTENER pcListener, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetDistanceFactor(float flDistanceFactor, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetDopplerFactor(float flDopplerFactor, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetOrientation(float xFront, float yFront, float zFront, float xTop, float yTop, float zTop, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE SetRolloffFactor(float flRolloffFactor, DWORD dwApply) override;
    HRESULT STDMETHODCALLTYPE CommitDeferredSettings() override;

    // IDirectSoundNotify
    HRESULT STDMETHODCALLTYPE SetNotificationPositions(DWORD dwPositionNotifies, LPCDSBPOSITIONNOTIFY pcPositionNotifies) override;

    void MixInto(int32_t* dstStereo, int numFrames, int dstRate, const DS3DLISTENER& listener);

    bool isPrimary() const { return (flags_ & DSBCAPS_PRIMARYBUFFER) != 0; }

private:
    FDirectSound* owner_ = nullptr;
    ULONG refCount_ = 1;
    DWORD flags_ = 0;
    WAVEFORMATEX format_{};
    std::vector<uint8_t> data_;
    double playSamplePos_ = 0.0;
    bool playing_ = false;
    bool looping_ = false;
    LONG volume_ = 0;
    LONG pan_ = 0;
    DWORD frequency_ = 44100;
    DS3DBUFFER params3d_{};
    DS3DLISTENER listener_{};
    std::vector<DSBPOSITIONNOTIFY> notifies_;
};

class FDirectSound final : public IDirectSound {
public:
    FDirectSound();
    ~FDirectSound();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // IDirectSound
    HRESULT STDMETHODCALLTYPE CreateSoundBuffer(LPCDSBUFFERDESC pcDSBufferDesc, LPDIRECTSOUNDBUFFER* ppDSBuffer, IUnknown* pUnkOuter) override;
    HRESULT STDMETHODCALLTYPE GetCaps(LPDSCAPS pDSCaps) override;
    HRESULT STDMETHODCALLTYPE DuplicateSoundBuffer(LPDIRECTSOUNDBUFFER pDSBufferOriginal, LPDIRECTSOUNDBUFFER* ppDSBufferDuplicate) override;
    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND hwnd, DWORD dwLevel) override;
    HRESULT STDMETHODCALLTYPE Compact() override;
    HRESULT STDMETHODCALLTYPE GetSpeakerConfig(LPDWORD pdwSpeakerConfig) override;
    HRESULT STDMETHODCALLTYPE SetSpeakerConfig(DWORD dwSpeakerConfig) override;
    HRESULT STDMETHODCALLTYPE Initialize(const GUID* pcGuidDevice) override;

    void RegisterBuffer(FDirectSoundBuffer* buf);
    void UnregisterBuffer(FDirectSoundBuffer* buf);
    std::recursive_mutex& Mutex() { return mutex_; }
    void SetListener(const DS3DLISTENER& l) {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        listener_ = l;
    }
    const DS3DLISTENER& Listener() const { return listener_; }

private:
    static void SDLCALL AudioCallback(void* userdata, uint8_t* stream, int len);
    void MixAudio(int16_t* out, int frames);

    ULONG refCount_ = 1;
    std::recursive_mutex mutex_;
    std::vector<FDirectSoundBuffer*> buffers_;
    std::vector<int32_t> accum_;
    DS3DLISTENER listener_{};
    uint32_t audioDevice_ = 0;
    int outputFreq_ = 48000;
};

FDirectSoundBuffer::FDirectSoundBuffer(FDirectSound* owner, const DSBUFFERDESC* desc)
    : owner_(owner) {
    flags_ = desc ? desc->dwFlags : 0;
    if (desc && desc->lpwfxFormat) {
        format_ = *desc->lpwfxFormat;
    } else {
        format_.wFormatTag = WAVE_FORMAT_PCM;
        format_.nChannels = 2;
        format_.nSamplesPerSec = 44100;
        format_.wBitsPerSample = 16;
        format_.nBlockAlign = 4;
        format_.nAvgBytesPerSec = 44100 * 4;
    }
    frequency_ = format_.nSamplesPerSec ? format_.nSamplesPerSec : 44100;
    DWORD bufBytes = (desc && desc->dwBufferBytes > 0) ? desc->dwBufferBytes : 44100 * 4;
    data_.assign(bufBytes, 0);

    params3d_.dwSize = sizeof(DS3DBUFFER);
    params3d_.flMinDistance = 1.0f;
    params3d_.flMaxDistance = 1000000000.0f;
    params3d_.dwInsideConeAngle = 360;
    params3d_.dwOutsideConeAngle = 360;
    params3d_.vConeOrientation = {0.0f, 0.0f, 1.0f};
    params3d_.dwMode = DS3DMODE_NORMAL;

    listener_.dwSize = sizeof(DS3DLISTENER);
    listener_.vOrientFront = {0.0f, 0.0f, 1.0f};
    listener_.vOrientTop = {0.0f, 1.0f, 0.0f};
    listener_.flDistanceFactor = 1.0f;
    listener_.flRolloffFactor = 1.0f;
    listener_.flDopplerFactor = 1.0f;

    if (owner_) owner_->RegisterBuffer(this);
}

FDirectSoundBuffer::~FDirectSoundBuffer() {
    if (owner_) owner_->UnregisterBuffer(this);
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::QueryInterface(REFIID riid, void** ppvObject) {
    if (!ppvObject) return E_POINTER;
    *ppvObject = nullptr;
    if (GuidEquals(riid, kIidDirectSound3DBuffer)) {
        *ppvObject = static_cast<IDirectSound3DBuffer*>(this);
        AddRef();
        return DS_OK;
    }
    if (GuidEquals(riid, kIidDirectSound3DListener)) {
        *ppvObject = static_cast<IDirectSound3DListener*>(this);
        AddRef();
        return DS_OK;
    }
    if (GuidEquals(riid, kIidDirectSoundNotify)) {
        *ppvObject = static_cast<IDirectSoundNotify*>(this);
        AddRef();
        return DS_OK;
    }
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE FDirectSoundBuffer::AddRef() { return ++refCount_; }

ULONG STDMETHODCALLTYPE FDirectSoundBuffer::Release() {
    ULONG r = --refCount_;
    if (r == 0) delete this;
    return r;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetCaps(LPDSBCAPS pDSBufferCaps) {
    if (!pDSBufferCaps) return DSERR_INVALIDPARAM;
    pDSBufferCaps->dwFlags = flags_;
    pDSBufferCaps->dwBufferBytes = static_cast<DWORD>(data_.size());
    pDSBufferCaps->dwUnlockTransferRate = 0;
    pDSBufferCaps->dwPlayCpuOverhead = 0;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetCurrentPosition(LPDWORD pdwCurrentPlayCursor, LPDWORD pdwCurrentWriteCursor) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    DWORD blockAlign = format_.nBlockAlign ? format_.nBlockAlign : 2;
    DWORD bytePos = static_cast<DWORD>(playSamplePos_) * blockAlign;
    if (!data_.empty()) bytePos %= static_cast<DWORD>(data_.size());
    if (pdwCurrentPlayCursor) *pdwCurrentPlayCursor = bytePos;
    if (pdwCurrentWriteCursor) *pdwCurrentWriteCursor = bytePos;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetFormat(LPWAVEFORMATEX pwfxFormat, DWORD dwSizeAllocated, LPDWORD pdwSizeWritten) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    DWORD sz = sizeof(WAVEFORMATEX);
    if (pdwSizeWritten) *pdwSizeWritten = sz;
    if (pwfxFormat && dwSizeAllocated >= sz) {
        *pwfxFormat = format_;
    }
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetVolume(LPLONG plVolume) {
    if (!plVolume) return DSERR_INVALIDPARAM;
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    *plVolume = volume_;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetPan(LPLONG plPan) {
    if (!plPan) return DSERR_INVALIDPARAM;
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    *plPan = pan_;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetFrequency(LPDWORD pdwFrequency) {
    if (!pdwFrequency) return DSERR_INVALIDPARAM;
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    *pdwFrequency = frequency_;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetStatus(LPDWORD pdwStatus) {
    if (!pdwStatus) return DSERR_INVALIDPARAM;
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    DWORD st = 0;
    if (playing_) st |= DSBSTATUS_PLAYING;
    if (looping_) st |= DSBSTATUS_LOOPING;
    *pdwStatus = st;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::Initialize(LPDIRECTSOUND, LPCDSBUFFERDESC) { return DS_OK; }

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::Lock(DWORD dwOffset, DWORD dwBytes, LPVOID* ppvAudioPtr1, LPDWORD pdwAudioBytes1,
                                                   LPVOID* ppvAudioPtr2, LPDWORD pdwAudioBytes2, DWORD dwFlags) {
    owner_->Mutex().lock();
    if (data_.empty()) {
        owner_->Mutex().unlock();
        return DSERR_GENERIC;
    }
    if (dwFlags & DSBLOCK_ENTIREBUFFER) {
        dwOffset = 0;
        dwBytes = static_cast<DWORD>(data_.size());
    }
    dwOffset %= static_cast<DWORD>(data_.size());
    if (dwBytes > data_.size()) dwBytes = static_cast<DWORD>(data_.size());

    DWORD part1 = std::min<DWORD>(dwBytes, static_cast<DWORD>(data_.size()) - dwOffset);
    DWORD part2 = dwBytes - part1;

    if (ppvAudioPtr1) *ppvAudioPtr1 = data_.data() + dwOffset;
    if (pdwAudioBytes1) *pdwAudioBytes1 = part1;
    if (ppvAudioPtr2) *ppvAudioPtr2 = part2 ? data_.data() : nullptr;
    if (pdwAudioBytes2) *pdwAudioBytes2 = part2;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::Play(DWORD, DWORD, DWORD dwFlags) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    playing_ = true;
    looping_ = (dwFlags & DSBPLAY_LOOPING) != 0;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetCurrentPosition(DWORD dwNewPosition) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    DWORD blockAlign = format_.nBlockAlign ? format_.nBlockAlign : 2;
    playSamplePos_ = static_cast<double>(dwNewPosition / blockAlign);
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetFormat(LPCWAVEFORMATEX pcfxFormat) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pcfxFormat) {
        format_ = *pcfxFormat;
        frequency_ = format_.nSamplesPerSec ? format_.nSamplesPerSec : 44100;
    }
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetVolume(LONG lVolume) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    volume_ = lVolume;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetPan(LONG lPan) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    pan_ = lPan;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetFrequency(DWORD dwFrequency) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (dwFrequency > 0) frequency_ = dwFrequency;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::Stop() {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    playing_ = false;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::Unlock(LPVOID, DWORD, LPVOID, DWORD) {
    owner_->Mutex().unlock();
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::Restore() { return DS_OK; }

// IDirectSound3DBuffer
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetAllParameters(LPDS3DBUFFER p) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (p) *p = params3d_;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetConeAngles(LPDWORD inA, LPDWORD outA) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (inA) *inA = params3d_.dwInsideConeAngle;
    if (outA) *outA = params3d_.dwOutsideConeAngle;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetConeOrientation(D3DVECTOR* pv) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pv) *pv = params3d_.vConeOrientation;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetConeOutsideVolume(LPLONG pl) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pl) *pl = params3d_.lConeOutsideVolume;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetMaxDistance(float* pf) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pf) *pf = params3d_.flMaxDistance;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetMinDistance(float* pf) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pf) *pf = params3d_.flMinDistance;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetMode(LPDWORD pdw) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pdw) *pdw = params3d_.dwMode;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetPosition(D3DVECTOR* pv) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pv) *pv = isPrimary() ? listener_.vPosition : params3d_.vPosition;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetVelocity(D3DVECTOR* pv) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pv) *pv = isPrimary() ? listener_.vVelocity : params3d_.vVelocity;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetAllParameters(LPCDS3DBUFFER pc, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pc) params3d_ = *pc;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetConeAngles(DWORD inA, DWORD outA, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    params3d_.dwInsideConeAngle = inA; params3d_.dwOutsideConeAngle = outA; return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetConeOrientation(float x, float y, float z, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    params3d_.vConeOrientation = {x, y, z}; return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetConeOutsideVolume(LONG vol, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    params3d_.lConeOutsideVolume = vol; return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetMaxDistance(float d, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    params3d_.flMaxDistance = d; return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetMinDistance(float d, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    params3d_.flMinDistance = d; return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetMode(DWORD m, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    params3d_.dwMode = m; return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetPosition(float x, float y, float z, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (isPrimary()) {
        listener_.vPosition = {x, y, z};
        if (owner_) owner_->SetListener(listener_);
    } else {
        params3d_.vPosition = {x, y, z};
    }
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetVelocity(float x, float y, float z, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (isPrimary()) {
        listener_.vVelocity = {x, y, z};
        if (owner_) owner_->SetListener(listener_);
    } else {
        params3d_.vVelocity = {x, y, z};
    }
    return DS_OK;
}

// IDirectSound3DListener
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetAllParameters(LPDS3DLISTENER p) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (p) *p = listener_;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetDistanceFactor(float* pf) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pf) *pf = listener_.flDistanceFactor;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetDopplerFactor(float* pf) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pf) *pf = listener_.flDopplerFactor;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetOrientation(D3DVECTOR* f, D3DVECTOR* t) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (f) *f = listener_.vOrientFront;
    if (t) *t = listener_.vOrientTop;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::GetRolloffFactor(float* pf) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pf) *pf = listener_.flRolloffFactor;
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetAllParameters(LPCDS3DLISTENER pc, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (pc) { listener_ = *pc; if (owner_) owner_->SetListener(listener_); }
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetDistanceFactor(float d, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    listener_.flDistanceFactor = d; return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetDopplerFactor(float d, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    listener_.flDopplerFactor = d; return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetOrientation(float xf, float yf, float zf, float xt, float yt, float zt, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    listener_.vOrientFront = {xf, yf, zf};
    listener_.vOrientTop = {xt, yt, zt};
    if (owner_) owner_->SetListener(listener_);
    return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetRolloffFactor(float r, DWORD) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    listener_.flRolloffFactor = r; return DS_OK;
}
HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::CommitDeferredSettings() {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    if (owner_) owner_->SetListener(listener_);
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSoundBuffer::SetNotificationPositions(DWORD count, LPCDSBPOSITIONNOTIFY notifies) {
    std::lock_guard<std::recursive_mutex> lock(owner_->Mutex());
    notifies_.clear();
    if (count > 0 && notifies) {
        notifies_.assign(notifies, notifies + count);
    }
    return DS_OK;
}

void FDirectSoundBuffer::MixInto(int32_t* dstStereo, int numFrames, int dstRate, const DS3DLISTENER& listener) {
    if (!playing_ || isPrimary() || data_.empty() || format_.wFormatTag != WAVE_FORMAT_PCM) return;
    int ch = format_.nChannels ? format_.nChannels : 1;
    int bits = format_.wBitsPerSample ? format_.wBitsPerSample : 16;
    int frameBytes = ch * (bits / 8);
    if (frameBytes <= 0) return;
    size_t totalFrames = data_.size() / static_cast<size_t>(frameBytes);
    if (totalFrames == 0) return;

    float gain = DbToLinear(volume_);
    float panNorm = std::clamp(static_cast<float>(pan_) / 10000.0f, -1.0f, 1.0f);
    if ((flags_ & DSBCAPS_CTRL3D) && params3d_.dwMode != DS3DMODE_DISABLE) {
        float dx = params3d_.vPosition.x - (params3d_.dwMode == DS3DMODE_HEADRELATIVE ? 0.0f : listener.vPosition.x);
        float dy = params3d_.vPosition.y - (params3d_.dwMode == DS3DMODE_HEADRELATIVE ? 0.0f : listener.vPosition.y);
        float dz = params3d_.vPosition.z - (params3d_.dwMode == DS3DMODE_HEADRELATIVE ? 0.0f : listener.vPosition.z);
        float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        float minD = std::max(params3d_.flMinDistance, 0.1f);
        if (dist > params3d_.flMaxDistance && (flags_ & DSBCAPS_MUTE3DATMAXDISTANCE)) {
            gain = 0.0f;
        } else if (dist > minD) {
            gain *= (minD / dist);
        }
        if (dist > 0.001f) {
            float dirX = dx / dist;
            float dirY = dy / dist;
            float dirZ = dz / dist;
            // Right-handed listener right vector: cross(vOrientFront, vOrientTop)
            float rX = listener.vOrientFront.y * listener.vOrientTop.z - listener.vOrientFront.z * listener.vOrientTop.y;
            float rY = listener.vOrientFront.z * listener.vOrientTop.x - listener.vOrientFront.x * listener.vOrientTop.z;
            float rZ = listener.vOrientFront.x * listener.vOrientTop.y - listener.vOrientFront.y * listener.vOrientTop.x;
            float rLen = std::sqrt(rX * rX + rY * rY + rZ * rZ);
            if (rLen > 0.001f) {
                rX /= rLen; rY /= rLen; rZ /= rLen;
            } else {
                rX = 1.0f; rY = 0.0f; rZ = 0.0f;
            }
            float pan3d = std::clamp(dirX * rX + dirY * rY + dirZ * rZ, -1.0f, 1.0f);
            panNorm = std::clamp(panNorm + pan3d, -1.0f, 1.0f);
        }
    }
    float gainL = gain * (panNorm > 0.0f ? (1.0f - panNorm) : 1.0f);
    float gainR = gain * (panNorm < 0.0f ? (1.0f + panNorm) : 1.0f);

    const DWORD bufBytes = static_cast<DWORD>(data_.size());
    const DWORD prevBytePos = (static_cast<DWORD>(playSamplePos_) * static_cast<DWORD>(frameBytes)) % bufBytes;
    bool wrapped = false;
    bool stoppedNow = false;

    double step = static_cast<double>(frequency_) / static_cast<double>(dstRate > 0 ? dstRate : 48000);
    for (int i = 0; i < numFrames; ++i) {
        size_t idx = static_cast<size_t>(playSamplePos_);
        if (idx >= totalFrames) {
            if (looping_) {
                playSamplePos_ = std::fmod(playSamplePos_, static_cast<double>(totalFrames));
                idx = static_cast<size_t>(playSamplePos_);
                wrapped = true;
            } else {
                playing_ = false;
                playSamplePos_ = 0.0;
                stoppedNow = true;
                break;
            }
        }
        const double frac = playSamplePos_ - static_cast<double>(idx);
        size_t idxNext = idx + 1;
        if (idxNext >= totalFrames) {
            idxNext = looping_ ? 0 : idx;
        }
        const uint8_t* ptr0 = data_.data() + idx * static_cast<size_t>(frameBytes);
        const uint8_t* ptr1 = data_.data() + idxNext * static_cast<size_t>(frameBytes);
        float sL = 0.0f, sR = 0.0f;
        if (bits == 16) {
            const int16_t* p0 = reinterpret_cast<const int16_t*>(ptr0);
            const int16_t* p1 = reinterpret_cast<const int16_t*>(ptr1);
            const float f = static_cast<float>(frac);
            sL = static_cast<float>(p0[0]) + (static_cast<float>(p1[0]) - static_cast<float>(p0[0])) * f;
            sR = (ch >= 2)
                ? (static_cast<float>(p0[1]) + (static_cast<float>(p1[1]) - static_cast<float>(p0[1])) * f)
                : sL;
        } else if (bits == 8) {
            const float f = static_cast<float>(frac);
            const float aL = static_cast<float>((static_cast<int32_t>(ptr0[0]) - 128) * 256);
            const float bL = static_cast<float>((static_cast<int32_t>(ptr1[0]) - 128) * 256);
            sL = aL + (bL - aL) * f;
            if (ch >= 2) {
                const float aR = static_cast<float>((static_cast<int32_t>(ptr0[1]) - 128) * 256);
                const float bR = static_cast<float>((static_cast<int32_t>(ptr1[1]) - 128) * 256);
                sR = aR + (bR - aR) * f;
            } else {
                sR = sL;
            }
        }
        dstStereo[i * 2 + 0] += static_cast<int32_t>(sL * gainL);
        dstStereo[i * 2 + 1] += static_cast<int32_t>(sR * gainR);
        playSamplePos_ += step;
    }

    if (!notifies_.empty()) {
        const DWORD newBytePos = stoppedNow
            ? 0
            : (static_cast<DWORD>(playSamplePos_) * static_cast<DWORD>(frameBytes)) % bufBytes;
        for (const auto& n : notifies_) {
            if (!n.hEventNotify) continue;
            if (n.dwOffset == DSBPN_OFFSETSTOP) {
                if (stoppedNow) SetEvent(n.hEventNotify);
            } else {
                const DWORD ofs = n.dwOffset;
                bool crossed = false;
                if (stoppedNow) {
                    crossed = (ofs >= prevBytePos && ofs < bufBytes);
                } else if (wrapped || newBytePos < prevBytePos) {
                    crossed = (ofs >= prevBytePos || ofs < newBytePos);
                } else {
                    crossed = (ofs >= prevBytePos && ofs < newBytePos);
                }
                if (crossed) SetEvent(n.hEventNotify);
            }
        }
    }
}

FDirectSound::FDirectSound() {
    listener_.dwSize = sizeof(DS3DLISTENER);
    listener_.vOrientFront = {0.0f, 0.0f, 1.0f};
    listener_.vOrientTop = {0.0f, 1.0f, 0.0f};
    listener_.flDistanceFactor = 1.0f;
    listener_.flRolloffFactor = 1.0f;
    listener_.flDopplerFactor = 1.0f;

#ifdef RPSDL_HAVE_SDL2
    int initRet = 0;
    if (SDL_WasInit(SDL_INIT_AUDIO) == 0) {
        initRet = SDL_InitSubSystem(SDL_INIT_AUDIO);
    }
    if (SDL_WasInit(SDL_INIT_AUDIO) != 0) {
        SDL_AudioSpec want{}, have{};
        want.freq = 48000;
        want.format = AUDIO_S16SYS;
        want.channels = 2;
        want.samples = 1024;
        want.callback = &FDirectSound::AudioCallback;
        want.userdata = this;
        audioDevice_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
        if (audioDevice_ != 0) {
            outputFreq_ = have.freq > 0 ? have.freq : 48000;
            SDL_PauseAudioDevice(audioDevice_, 0);
        }
        std::fprintf(stderr, "[DirectSound] SDL_InitAudio=%d dev=%u freq=%d ch=%d samples=%d err='%s'\n",
                     initRet, audioDevice_, have.freq, static_cast<int>(have.channels),
                     static_cast<int>(have.samples), SDL_GetError());
    } else {
        std::fprintf(stderr, "[DirectSound] SDL_InitSubSystem(AUDIO) FAILED ret=%d err='%s'\n",
                     initRet, SDL_GetError());
    }
#endif
}

FDirectSound::~FDirectSound() {
#ifdef RPSDL_HAVE_SDL2
    if (audioDevice_ != 0) {
        SDL_CloseAudioDevice(audioDevice_);
        audioDevice_ = 0;
    }
#endif
}

HRESULT STDMETHODCALLTYPE FDirectSound::QueryInterface(REFIID riid, void** ppvObject) {
    if (!ppvObject) return E_POINTER;
    if (GuidEquals(riid, kIidDirectSound) || GuidEquals(riid, kGuidNull)) {
        *ppvObject = static_cast<IDirectSound*>(this);
        AddRef();
        return DS_OK;
    }
    *ppvObject = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE FDirectSound::AddRef() { return ++refCount_; }
ULONG STDMETHODCALLTYPE FDirectSound::Release() {
    ULONG r = --refCount_;
    if (r == 0) delete this;
    return r;
}

HRESULT STDMETHODCALLTYPE FDirectSound::CreateSoundBuffer(LPCDSBUFFERDESC pcDSBufferDesc,
                                                          LPDIRECTSOUNDBUFFER* ppDSBuffer,
                                                          IUnknown*) {
    if (!ppDSBuffer) return DSERR_INVALIDPARAM;
    *ppDSBuffer = new FDirectSoundBuffer(this, pcDSBufferDesc);
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSound::GetCaps(LPDSCAPS pDSCaps) {
    if (!pDSCaps) return DSERR_INVALIDPARAM;
    std::memset(pDSCaps, 0, sizeof(DSCAPS));
    pDSCaps->dwSize = sizeof(DSCAPS);
    pDSCaps->dwMinSecondarySampleRate = 8000;
    pDSCaps->dwMaxSecondarySampleRate = 48000;
    pDSCaps->dwPrimaryBuffers = 1;
    pDSCaps->dwMaxHwMixingAllBuffers = 64;
    pDSCaps->dwFreeHwMixingAllBuffers = 64;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSound::DuplicateSoundBuffer(LPDIRECTSOUNDBUFFER pOrig, LPDIRECTSOUNDBUFFER* ppDup) {
    if (!pOrig || !ppDup) return DSERR_INVALIDPARAM;
    DSBUFFERDESC desc{};
    desc.dwSize = sizeof(desc);
    WAVEFORMATEX wfx{};
    pOrig->GetFormat(&wfx, sizeof(wfx), nullptr);
    DSBCAPS caps{};
    caps.dwSize = sizeof(caps);
    pOrig->GetCaps(&caps);
    desc.dwFlags = caps.dwFlags;
    desc.dwBufferBytes = caps.dwBufferBytes;
    desc.lpwfxFormat = &wfx;
    auto* dup = new FDirectSoundBuffer(this, &desc);
    void* src1 = nullptr; DWORD bytes1 = 0;
    void* dst1 = nullptr; DWORD dbytes1 = 0;
    if (pOrig->Lock(0, 0, &src1, &bytes1, nullptr, nullptr, DSBLOCK_ENTIREBUFFER) == DS_OK) {
        if (dup->Lock(0, 0, &dst1, &dbytes1, nullptr, nullptr, DSBLOCK_ENTIREBUFFER) == DS_OK) {
            std::memcpy(dst1, src1, std::min(bytes1, dbytes1));
            dup->Unlock(dst1, dbytes1, nullptr, 0);
        }
        pOrig->Unlock(src1, bytes1, nullptr, 0);
    }
    *ppDup = dup;
    return DS_OK;
}

HRESULT STDMETHODCALLTYPE FDirectSound::SetCooperativeLevel(HWND, DWORD) { return DS_OK; }
HRESULT STDMETHODCALLTYPE FDirectSound::Compact() { return DS_OK; }
HRESULT STDMETHODCALLTYPE FDirectSound::GetSpeakerConfig(LPDWORD pdw) { if (pdw) *pdw = 0; return DS_OK; }
HRESULT STDMETHODCALLTYPE FDirectSound::SetSpeakerConfig(DWORD) { return DS_OK; }
HRESULT STDMETHODCALLTYPE FDirectSound::Initialize(const GUID*) { return DS_OK; }

void FDirectSound::RegisterBuffer(FDirectSoundBuffer* buf) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    buffers_.push_back(buf);
}

void FDirectSound::UnregisterBuffer(FDirectSoundBuffer* buf) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    buffers_.erase(std::remove(buffers_.begin(), buffers_.end(), buf), buffers_.end());
}

void SDLCALL FDirectSound::AudioCallback(void* userdata, uint8_t* stream, int len) {
    auto* self = static_cast<FDirectSound*>(userdata);
    if (!self || !stream || len <= 0) return;
    self->MixAudio(reinterpret_cast<int16_t*>(stream), len / 4);
}

void FDirectSound::MixAudio(int16_t* out, int frames) {
    const size_t needed = static_cast<size_t>(frames) * 2;
    if (accum_.size() < needed) {
        accum_.resize(needed, 0);
    }
    std::fill_n(accum_.data(), needed, 0);
    {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        for (auto* buf : buffers_) {
            buf->MixInto(accum_.data(), frames, outputFreq_, listener_);
        }
    }
    for (size_t i = 0; i < needed; ++i) {
        int32_t v = std::clamp(accum_[i], -32768, 32767);
        out[i] = static_cast<int16_t>(v);
    }
}

struct FAcmStreamObj {
    WAVEFORMATEX src{};
    WAVEFORMATEX dst{};
    drmp3dec dec{};
    std::vector<int16_t> pendingPcm;
    size_t pendingPcmRead = 0;
};

} // namespace

extern "C" {

HRESULT DirectSoundCreate(const GUID*, LPDIRECTSOUND* ppDS, IUnknown*) {
    if (!ppDS) return DSERR_INVALIDPARAM;
    *ppDS = new FDirectSound();
    return DS_OK;
}

HRESULT CoInitialize(LPVOID) { return 0; }
void CoUninitialize(void) {}

HRESULT CoCreateInstance(REFGUID rclsid, IUnknown*, DWORD, REFGUID, LPVOID* ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (GuidEquals(rclsid, kClsidDirectSound)) {
        *ppv = new FDirectSound();
        return 0;
    }
    return E_NOINTERFACE;
}

MMRESULT acmDriverEnum(ACMDRIVERENUMCB fnCallback, DWORD_PTR dwInstance, DWORD) {
    if (fnCallback) {
        fnCallback(reinterpret_cast<HACMDRIVERID>(1), dwInstance, 0);
    }
    return MMSYSERR_NOERROR;
}

MMRESULT acmDriverDetailsA(HACMDRIVERID, LPACMDRIVERDETAILSA padd, DWORD) {
    if (!padd) return MMSYSERR_ERROR;
    std::memset(padd, 0, sizeof(*padd));
    padd->cbStruct = sizeof(*padd);
    std::snprintf(padd->szShortName, sizeof(padd->szShortName), "Fraunhofer MP3");
    std::snprintf(padd->szLongName, sizeof(padd->szLongName), "Fraunhofer IIS MPEG Layer-3 Codec (advanced)");
    return MMSYSERR_NOERROR;
}

MMRESULT acmDriverOpen(LPHACMDRIVER phad, HACMDRIVERID hadid, DWORD) {
    if (phad) *phad = hadid ? hadid : reinterpret_cast<HACMDRIVER>(1);
    return MMSYSERR_NOERROR;
}

MMRESULT acmDriverClose(HACMDRIVER, DWORD) { return MMSYSERR_NOERROR; }

MMRESULT acmFormatSuggest(HACMDRIVER, LPWAVEFORMATEX pwfxSrc, LPWAVEFORMATEX pwfxDst, DWORD cbwfxDst, DWORD) {
    if (!pwfxSrc || !pwfxDst || cbwfxDst < sizeof(WAVEFORMATEX)) return MMSYSERR_ERROR;
    pwfxDst->wFormatTag = WAVE_FORMAT_PCM;
    pwfxDst->nChannels = pwfxSrc->nChannels ? pwfxSrc->nChannels : 2;
    pwfxDst->nSamplesPerSec = pwfxSrc->nSamplesPerSec ? pwfxSrc->nSamplesPerSec : 44100;
    pwfxDst->wBitsPerSample = 16;
    pwfxDst->nBlockAlign = static_cast<WORD>(pwfxDst->nChannels * 2);
    pwfxDst->nAvgBytesPerSec = pwfxDst->nSamplesPerSec * pwfxDst->nBlockAlign;
    pwfxDst->cbSize = 0;
    return MMSYSERR_NOERROR;
}

MMRESULT acmStreamOpen(LPHACMSTREAM phas, HACMDRIVER, LPWAVEFORMATEX pwfxSrc, LPWAVEFORMATEX pwfxDst,
                       void*, DWORD_PTR, DWORD_PTR, DWORD) {
    if (!phas || !pwfxSrc || !pwfxDst) return MMSYSERR_ERROR;
    auto* st = new FAcmStreamObj();
    st->src = *pwfxSrc;
    st->dst = *pwfxDst;
    drmp3dec_init(&st->dec);
    *phas = st;
    return MMSYSERR_NOERROR;
}

MMRESULT acmStreamClose(HACMSTREAM has, DWORD) {
    delete static_cast<FAcmStreamObj*>(has);
    return MMSYSERR_NOERROR;
}

MMRESULT acmStreamSize(HACMSTREAM has, DWORD cbInput, LPDWORD pdwOutputBytes, DWORD fdwSize) {
    auto* st = static_cast<FAcmStreamObj*>(has);
    if (!st || !pdwOutputBytes) return MMSYSERR_ERROR;
    if (st->src.wFormatTag == WAVE_FORMAT_PCM && st->dst.wFormatTag == WAVE_FORMAT_PCM) {
        *pdwOutputBytes = cbInput;
    } else {
        const uint64_t srcRate = st->src.nAvgBytesPerSec > 0 ? st->src.nAvgBytesPerSec : 8000u;
        const uint64_t dstRate = st->dst.nAvgBytesPerSec > 0
            ? st->dst.nAvgBytesPerSec
            : static_cast<uint64_t>(st->dst.nSamplesPerSec ? st->dst.nSamplesPerSec : 22050) *
              static_cast<uint64_t>(st->dst.nChannels ? st->dst.nChannels : 1) * 2u;
        if (fdwSize == ACM_STREAMSIZEF_DESTINATION) {
            *pdwOutputBytes = std::max<DWORD>(static_cast<DWORD>((cbInput * srcRate) / dstRate), 1u);
        } else {
            *pdwOutputBytes = std::max<DWORD>(static_cast<DWORD>((cbInput * dstRate) / srcRate) + 4608u, 4608u);
        }
    }
    return MMSYSERR_NOERROR;
}

MMRESULT acmStreamPrepareHeader(HACMSTREAM, LPACMSTREAMHEADER, DWORD) { return MMSYSERR_NOERROR; }
MMRESULT acmStreamUnprepareHeader(HACMSTREAM, LPACMSTREAMHEADER, DWORD) { return MMSYSERR_NOERROR; }

MMRESULT acmStreamConvert(HACMSTREAM has, LPACMSTREAMHEADER pash, DWORD fdwConvert) {
    auto* st = static_cast<FAcmStreamObj*>(has);
    if (!st || !pash) return MMSYSERR_ERROR;

    pash->cbSrcLengthUsed = 0;
    pash->cbDstLengthUsed = 0;

    if (st->src.wFormatTag == WAVE_FORMAT_PCM && st->dst.wFormatTag == WAVE_FORMAT_PCM && pash->pbSrc && pash->pbDst) {
        DWORD copyBytes = std::min(pash->cbSrcLength, pash->cbDstLength);
        std::memcpy(pash->pbDst, pash->pbSrc, copyBytes);
        pash->cbSrcLengthUsed = copyBytes;
        pash->cbDstLengthUsed = copyBytes;
        return MMSYSERR_NOERROR;
    }

    if (st->src.wFormatTag == 0x0055 /* WAVE_FORMAT_MPEGLAYER3 */ && pash->pbDst && pash->cbDstLength > 0) {
        if (fdwConvert & ACM_STREAMCONVERTF_START) {
            drmp3dec_init(&st->dec);
            st->pendingPcm.clear();
            st->pendingPcmRead = 0;
        }

        const int dstCh = st->dst.nChannels > 0 ? st->dst.nChannels : 1;
        uint8_t* dstPtr = pash->pbDst;
        DWORD dstRem = pash->cbDstLength;
        const bool isEnd = (fdwConvert & ACM_STREAMCONVERTF_END) != 0;

        auto flushPending = [&]() {
            while (st->pendingPcmRead < st->pendingPcm.size() && dstRem >= sizeof(int16_t)) {
                int16_t sample = st->pendingPcm[st->pendingPcmRead++];
                std::memcpy(dstPtr, &sample, sizeof(int16_t));
                dstPtr += sizeof(int16_t);
                dstRem -= sizeof(int16_t);
            }
            if (st->pendingPcmRead >= st->pendingPcm.size()) {
                st->pendingPcm.clear();
                st->pendingPcmRead = 0;
            }
        };

        // First flush any PCM samples left over from previous call
        flushPending();

        const uint8_t* srcPtr = pash->pbSrc;
        int srcRem = pash->pbSrc ? static_cast<int>(pash->cbSrcLength) : 0;
        int16_t frameBuf[DRMP3_MAX_SAMPLES_PER_FRAME];

        while (srcRem > 0 && dstRem >= static_cast<DWORD>(dstCh * sizeof(int16_t))) {
            drmp3dec_frame_info info{};
            int samples = drmp3dec_decode_frame(&st->dec, srcPtr, srcRem, frameBuf, &info);
            if (info.frame_bytes <= 0) {
                break;
            }
            srcPtr += info.frame_bytes;
            srcRem -= info.frame_bytes;
            pash->cbSrcLengthUsed += static_cast<DWORD>(info.frame_bytes);

            if (samples <= 0) {
                continue;
            }

            const int srcCh = info.channels > 0 ? info.channels : 1;
            if (srcCh == dstCh) {
                const size_t totalSamples = static_cast<size_t>(samples) * static_cast<size_t>(dstCh);
                const size_t canWriteSamples = dstRem / sizeof(int16_t);
                const size_t writeNow = std::min(totalSamples, canWriteSamples);
                if (writeNow > 0) {
                    const size_t bytes = writeNow * sizeof(int16_t);
                    std::memcpy(dstPtr, frameBuf, bytes);
                    dstPtr += bytes;
                    dstRem -= static_cast<DWORD>(bytes);
                }
                if (writeNow < totalSamples) {
                    st->pendingPcm.assign(frameBuf + writeNow, frameBuf + totalSamples);
                    st->pendingPcmRead = 0;
                    break;
                }
            } else {
                // Convert mono <-> stereo
                st->pendingPcm.resize(static_cast<size_t>(samples) * static_cast<size_t>(dstCh));
                for (int s = 0; s < samples; ++s) {
                    if (dstCh == 1 && srcCh >= 2) {
                        st->pendingPcm[s] = static_cast<int16_t>((static_cast<int32_t>(frameBuf[s * srcCh]) + frameBuf[s * srcCh + 1]) / 2);
                    } else if (dstCh == 2 && srcCh == 1) {
                        st->pendingPcm[s * 2 + 0] = frameBuf[s];
                        st->pendingPcm[s * 2 + 1] = frameBuf[s];
                    } else {
                        for (int c = 0; c < dstCh; ++c) {
                            st->pendingPcm[s * dstCh + c] = frameBuf[s * srcCh + std::min(c, srcCh - 1)];
                        }
                    }
                }
                st->pendingPcmRead = 0;
                flushPending();
                if (!st->pendingPcm.empty()) {
                    break;
                }
            }
        }

        // On whole-file decode (ACM_STREAMCONVERTF_END without BLOCKALIGN), consume trailing
        // padding so WavLib does not report "did not decode entire sound". Streaming chunks pass
        // BLOCKALIGN | END (0x24) and MUST keep unconsumed trailing partial MP3 frames.
        if (isEnd && !(fdwConvert & ACM_STREAMCONVERTF_BLOCKALIGN) &&
            pash->cbSrcLengthUsed < pash->cbSrcLength && dstRem > 0) {
            pash->cbSrcLengthUsed = pash->cbSrcLength;
        }
        pash->cbDstLengthUsed = pash->cbDstLength - dstRem;
        return MMSYSERR_NOERROR;
    }

    if (pash->pbDst && pash->cbDstLength > 0) {
        std::memset(pash->pbDst, 0, pash->cbDstLength);
        pash->cbDstLengthUsed = pash->cbDstLength;
        pash->cbSrcLengthUsed = pash->cbSrcLength;
    }
    return MMSYSERR_NOERROR;
}

} // extern "C"
