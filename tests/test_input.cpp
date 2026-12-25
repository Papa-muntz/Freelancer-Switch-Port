#include "SwitchInput.h"
#include "dinput.h"

#include <SDL.h>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace flinput;

static void TestMenuTouchscreen() {
    auto& inp = SwitchInput::Instance();
    inp.Initialize(1280, 720);
    inp.SetMode(InputMode::Menu);

    SDL_Event down{};
    down.type = SDL_FINGERDOWN;
    down.tfinger.fingerId = 1;
    down.tfinger.x = 0.25f;
    down.tfinger.y = 0.50f;
    assert(inp.ProcessSdlEvent(down));

    assert(inp.GetCursorX() == 320);
    assert(inp.GetCursorY() == 360);
    assert(inp.IsButtonDown(0));
    assert(inp.GetLastSource() == InputSource::Touch);
    assert((inp.ConsumeMenuActions() & static_cast<uint32_t>(MenuAction::Confirm)) != 0);

    SDL_Event up{};
    up.type = SDL_FINGERUP;
    up.tfinger.fingerId = 1;
    up.tfinger.x = 0.25f;
    up.tfinger.y = 0.50f;
    assert(inp.ProcessSdlEvent(up));
    assert(!inp.IsButtonDown(0));

    std::printf("[PASS] Menu touchscreen tap -> cursor (320,360) + Confirm\n");
}

static void TestMenuGamepad() {
    auto& inp = SwitchInput::Instance();
    inp.SetMode(InputMode::Menu);
    inp.SetCursorPos(640, 360);

    // Move left stick right
    SDL_Event axis{};
    axis.type = SDL_CONTROLLERAXISMOTION;
    axis.caxis.axis = SDL_CONTROLLER_AXIS_LEFTX;
    axis.caxis.value = 32767;
    inp.ProcessSdlEvent(axis);
    inp.UpdateFrame(0.1f); // +70 px at default 700 px/sec
    assert(inp.GetCursorX() > 640);

    // Reset stick
    axis.caxis.value = 0;
    inp.ProcessSdlEvent(axis);

    // D-Pad Down, A (Confirm), B (Cancel), R (PageNext / Wheel)
    SDL_Event btn{};
    btn.type = SDL_CONTROLLERBUTTONDOWN;
    btn.cbutton.button = SDL_CONTROLLER_BUTTON_DPAD_DOWN;
    inp.ProcessSdlEvent(btn);
    btn.cbutton.button = SDL_CONTROLLER_BUTTON_A;
    inp.ProcessSdlEvent(btn);
    btn.cbutton.button = SDL_CONTROLLER_BUTTON_B;
    inp.ProcessSdlEvent(btn);
    btn.cbutton.button = SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
    inp.ProcessSdlEvent(btn);

    uint32_t actions = inp.ConsumeMenuActions();
    assert((actions & static_cast<uint32_t>(MenuAction::Down)) != 0);
    assert((actions & static_cast<uint32_t>(MenuAction::Confirm)) != 0);
    assert((actions & static_cast<uint32_t>(MenuAction::Cancel)) != 0);
    assert((actions & static_cast<uint32_t>(MenuAction::PageNext)) != 0);
    assert(inp.ConsumeWheelDelta() == -120);

    // Release A
    btn.type = SDL_CONTROLLERBUTTONUP;
    btn.cbutton.button = SDL_CONTROLLER_BUTTON_A;
    inp.ProcessSdlEvent(btn);
    assert(!inp.IsButtonDown(0));

    std::printf("[PASS] Menu gamepad cursor, D-Pad, A/B, R-scroll\n");
}

static void TestFlightGamepadAndDirectInput() {
    auto& inp = SwitchInput::Instance();
    inp.SetMode(InputMode::Flight);
    inp.DrainPointerEvents();
    inp.ConsumeMouseDeltaX();
    inp.ConsumeMouseDeltaY();

    // DirectInput8 interface setup
    IDirectInput8A* di = nullptr;
    assert(DirectInput8Create(nullptr, DIRECTINPUT_VERSION, IID_IDirectInput8A,
                              reinterpret_cast<void**>(&di), nullptr) == DI_OK);
    IDirectInputDevice8A* mouse = nullptr;
    assert(di->CreateDevice(GUID_SysMouse, &mouse, nullptr) == DI_OK);
    assert(mouse->SetDataFormat(&c_dfDIMouse2) == DI_OK);
    assert(mouse->Acquire() == DI_OK);

    // Left stick steer right+up, Right stick aim, ZR fire, A afterburner, L roll left, D-Pad up throttle
    SDL_Event ev{};
    ev.type = SDL_CONTROLLERAXISMOTION;
    ev.caxis.axis = SDL_CONTROLLER_AXIS_LEFTX;
    ev.caxis.value = 24000;
    inp.ProcessSdlEvent(ev);
    ev.caxis.axis = SDL_CONTROLLER_AXIS_LEFTY;
    ev.caxis.value = -16384;
    inp.ProcessSdlEvent(ev);
    ev.caxis.axis = SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
    ev.caxis.value = 30000;
    inp.ProcessSdlEvent(ev);

    ev.type = SDL_CONTROLLERBUTTONDOWN;
    ev.cbutton.button = SDL_CONTROLLER_BUTTON_A;
    inp.ProcessSdlEvent(ev);
    ev.cbutton.button = SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
    inp.ProcessSdlEvent(ev);
    ev.cbutton.button = SDL_CONTROLLER_BUTTON_DPAD_UP;
    inp.ProcessSdlEvent(ev);

    inp.UpdateFrame(1.0f / 60.0f);

    const auto& fs = inp.GetFlightState();
    assert(fs.yaw > 0.5f);
    assert(fs.pitch > 0.2f);
    assert(fs.roll < -0.5f);
    assert(fs.throttle > 0.5f);
    assert(fs.HasAction(FlightAction::FirePrimary));
    assert(fs.HasAction(FlightAction::Afterburner));
    assert(fs.HasAction(FlightAction::RollLeft));
    assert(fs.HasAction(FlightAction::ThrottleUp));

    // Verify DirectInput mouse steering & ZR fire bridge
    DIMOUSESTATE2 state{};
    assert(mouse->GetDeviceState(sizeof(state), &state) == DI_OK);
    assert(state.lX > 0 && state.lY < 0);
    assert((state.rgbButtons[0] & 0x80) != 0);

    POINT pt{};
    assert(GetCursorPos(&pt));
    assert(pt.x > 640);

    mouse->Release();
    di->Release();
    inp.Shutdown();

    std::printf("[PASS] Flight gamepad controls & DirectInput8 steering bridge\n");
}

int main() {
    std::printf("=== Freelancer Native Port: Switch Input (Gamepad + Touch) Test ===\n");
    TestMenuTouchscreen();
    TestMenuGamepad();
    TestFlightGamepadAndDirectInput();
    std::printf(">>> ALL INPUT TESTS PASSED SUCCESSFULLY! <<<\n");
    return 0;
}
