#include "dinput.h"
#include "SwitchInput.h"

#include <algorithm>
#include <cstring>

const DIDATAFORMAT c_dfDIMouse2 = {
    sizeof(DIDATAFORMAT),
    0,
    0,
    sizeof(DIMOUSESTATE2),
    0,
    nullptr
};

namespace {

class FDiMouseDevice8A final : public IDirectInputDevice8A {
public:
    ULONG refCount_ = 1;
    bool acquired_ = false;
    DWORD bufferSize_ = 64;
    DWORD seq_ = 1;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        *ppvObject = this;
        AddRef();
        return DI_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refCount_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --refCount_;
        if (r == 0) delete this;
        return r;
    }

    HRESULT STDMETHODCALLTYPE GetCapabilities(void*) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE EnumObjects(void*, LPVOID, DWORD) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE GetProperty(const void*, LPDIPROPHEADER) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE SetProperty(const void* rguidProp, const DIPROPHEADER* pdiph) override {
        if (rguidProp == DIPROP_BUFFERSIZE && pdiph) {
            const auto* dw = reinterpret_cast<const DIPROPDWORD*>(pdiph);
            bufferSize_ = dw->dwData;
        }
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE Acquire(void) override { acquired_ = true; return DI_OK; }
    HRESULT STDMETHODCALLTYPE Unacquire(void) override { acquired_ = false; return DI_OK; }

    HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD cbData, LPVOID lpvData) override {
        if (!acquired_) return DIERR_NOTACQUIRED;
        if (!lpvData || cbData < sizeof(DIMOUSESTATE2)) return DIERR_INVALIDPARAM;
        auto& inp = flinput::SwitchInput::Instance();
        auto* st = static_cast<DIMOUSESTATE2*>(lpvData);
        std::memset(st, 0, sizeof(*st));
        st->lX = inp.ConsumeMouseDeltaX();
        st->lY = inp.ConsumeMouseDeltaY();
        st->lZ = inp.ConsumeWheelDelta();
        for (uint8_t i = 0; i < 8; ++i) {
            st->rgbButtons[i] = inp.IsButtonDown(i) ? 0x80 : 0x00;
        }
        return DI_OK;
    }

    HRESULT STDMETHODCALLTYPE GetDeviceData(DWORD cbObjectData, LPDIDEVICEOBJECTDATA rgdod,
                                            LPDWORD pdwInOut, DWORD) override {
        if (!acquired_) return DIERR_NOTACQUIRED;
        if (!pdwInOut || cbObjectData < sizeof(DIDEVICEOBJECTDATA)) return DIERR_INVALIDPARAM;
        auto& inp = flinput::SwitchInput::Instance();
        auto events = inp.DrainPointerEvents();
        DWORD maxOut = *pdwInOut;
        DWORD count = 0;
        if (rgdod) {
            std::vector<flinput::PointerEvent> overflow;
            for (size_t i = 0; i < events.size(); ++i) {
                const auto& e = events[i];
                if (e.type == flinput::PointerEvent::Type::Move) {
                    const DWORD need = ((e.dx != 0) ? 1u : 0u) + ((e.dy != 0) ? 1u : 0u);
                    if (count + need > maxOut) {
                        overflow.assign(events.begin() + static_cast<ptrdiff_t>(i), events.end());
                        break;
                    }
                    if (e.dx != 0) {
                        rgdod[count++] = {DIMOFS_X, static_cast<DWORD>(e.dx), 0, seq_++, 0};
                    }
                    if (e.dy != 0) {
                        rgdod[count++] = {DIMOFS_Y, static_cast<DWORD>(e.dy), 0, seq_++, 0};
                    }
                } else {
                    if (count >= maxOut) {
                        overflow.assign(events.begin() + static_cast<ptrdiff_t>(i), events.end());
                        break;
                    }
                    if (e.type == flinput::PointerEvent::Type::Wheel) {
                        rgdod[count++] = {DIMOFS_Z, static_cast<DWORD>(e.wheelDelta), 0, seq_++, 0};
                    } else if (e.type == flinput::PointerEvent::Type::ButtonDown ||
                               e.type == flinput::PointerEvent::Type::ButtonUp) {
                        DWORD ofs = DIMOFS_BUTTON0 + std::min<uint8_t>(e.button, 7);
                        DWORD data = (e.type == flinput::PointerEvent::Type::ButtonDown) ? 0x80u : 0x00u;
                        rgdod[count++] = {ofs, data, 0, seq_++, 0};
                    }
                }
            }
            if (!overflow.empty()) {
                inp.RequeuePointerEventsFront(overflow);
            }
        }
        *pdwInOut = count;
        return DI_OK;
    }

    HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE SetEventNotification(HANDLE) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND, DWORD) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE GetObjectInfo(void*, DWORD, DWORD) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE GetDeviceInfo(void*) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE RunControlPanel(HWND, DWORD) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE, DWORD, REFGUID) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE Poll(void) override { return acquired_ ? DI_OK : DIERR_NOTACQUIRED; }
};

class FDirectInput8A final : public IDirectInput8A {
public:
    ULONG refCount_ = 1;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        *ppvObject = this;
        AddRef();
        return DI_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refCount_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --refCount_;
        if (r == 0) delete this;
        return r;
    }

    HRESULT STDMETHODCALLTYPE CreateDevice(REFGUID, IDirectInputDevice8A** lplpDirectInputDevice, IUnknown*) override {
        if (!lplpDirectInputDevice) return DIERR_INVALIDPARAM;
        *lplpDirectInputDevice = new FDiMouseDevice8A();
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE EnumDevices(DWORD, void*, LPVOID, DWORD) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE GetDeviceStatus(REFGUID) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE RunControlPanel(HWND, DWORD) override { return DI_OK; }
    HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE, DWORD) override { return DI_OK; }
};

} // namespace

extern "C" {

HRESULT DirectInput8Create(HINSTANCE, DWORD, REFIID, LPVOID* ppvOut, IUnknown*) {
    if (!ppvOut) return E_POINTER;
    *ppvOut = new FDirectInput8A();
    return DI_OK;
}

BOOL GetCursorPos(LPPOINT lpPoint) {
    if (!lpPoint) return FALSE;
    lpPoint->x = flinput::SwitchInput::Instance().GetCursorX();
    lpPoint->y = flinput::SwitchInput::Instance().GetCursorY();
    return TRUE;
}

BOOL SetCursorPos(int X, int Y) {
    flinput::SwitchInput::Instance().SetCursorPos(X, Y);
    return TRUE;
}

} // extern "C"
