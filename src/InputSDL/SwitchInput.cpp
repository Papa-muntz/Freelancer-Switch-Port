#include "SwitchInput.h"
#include "windows.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#ifdef RPSDL_HAVE_SDL2
#include <SDL.h>
#endif

namespace flinput {

namespace {

void InjectKeyCombo(int modifierVk, int keyVk) {
    FL_InjectKeyEvent(modifierVk, true);
    FL_InjectKeyEvent(keyVk, true);
    FL_InjectKeyEvent(keyVk, false);
    FL_InjectKeyEvent(modifierVk, false);
}

void InjectKeyTap(int keyVk) {
    FL_InjectKeyEvent(keyVk, true);
    FL_InjectKeyEvent(keyVk, false);
}

void UpdateHeldKey(bool& state, bool want, int vk) {
    if (state != want) {
        state = want;
        FL_InjectKeyEvent(vk, want);
    }
}

} // namespace

SwitchInput& SwitchInput::Instance() {
    static SwitchInput s_instance;
    return s_instance;
}

void SwitchInput::Initialize(int windowWidth, int windowHeight) {
    winW_ = std::max(1, windowWidth);
    winH_ = std::max(1, windowHeight);
    cursorX_ = winW_ / 2;
    cursorY_ = winH_ / 2;
    cursorFracX_ = static_cast<float>(cursorX_);
    cursorFracY_ = static_cast<float>(cursorY_);
    std::fill(std::begin(buttons_), std::end(buttons_), false);
    eventQueue_.clear();

#ifdef RPSDL_HAVE_SDL2
    if (SDL_WasInit(SDL_INIT_GAMECONTROLLER) == 0) {
        SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK);
    }
    OpenAvailableControllers();
#endif
    initialized_ = true;
}

void SwitchInput::Shutdown() {
#ifdef RPSDL_HAVE_SDL2
    for (auto* gc : controllers_) {
        if (gc) SDL_GameControllerClose(gc);
    }
#endif
    controllers_.clear();
    eventQueue_.clear();
    initialized_ = false;
}

void SwitchInput::OpenAvailableControllers() {
#ifdef RPSDL_HAVE_SDL2
    for (auto* gc : controllers_) {
        if (gc) SDL_GameControllerClose(gc);
    }
    controllers_.clear();
    int n = SDL_NumJoysticks();
    for (int i = 0; i < n; ++i) {
        if (SDL_IsGameController(i)) {
            SDL_GameController* gc = SDL_GameControllerOpen(i);
            if (gc) controllers_.push_back(gc);
        }
    }
    std::fprintf(stderr, "[SwitchInput] NumJoysticks=%d openedControllers=%zu\n", n, controllers_.size());
#endif
}

void SwitchInput::SetWindowSize(int width, int height) {
    winW_ = std::max(1, width);
    winH_ = std::max(1, height);
    SetCursorPos(cursorX_, cursorY_);
}

void SwitchInput::ResetAllInputs() {
    accumDeltaX_ = 0;
    accumDeltaY_ = 0;
    accumWheel_ = 0;
    rawLeftX_ = 0.0f;
    rawLeftY_ = 0.0f;
    rawRightX_ = 0.0f;
    rawRightY_ = 0.0f;
    rawTriggerL_ = 0.0f;
    rawTriggerR_ = 0.0f;
    gamepadButtonsMask_ = 0;
    flightStickWasActive_ = false;
    heldW_ = false;
    heldS_ = false;
    heldA_ = false;
    heldD_ = false;
    yButtonHeld_ = false;
    yDockFired_ = false;
    yHoldTime_ = 0.0f;
    flight_ = {};
    std::fill(std::begin(buttons_), std::end(buttons_), false);
    FL_ResetAllVirtualKeys();
}

void SwitchInput::SetMode(InputMode mode) {
    mode_ = mode;
    flightFreeCursor_ = false;
    cutsceneLocked_ = false;
    // Reset steering/button latches on mode transition to avoid stuck fire/clicks
    ResetAllInputs();
    if (mode_ == InputMode::Flight) {
        // Center virtual steering cursor in Flight mode
        SetCursorPos(winW_ / 2, winH_ / 2);
    }
    std::fprintf(stderr, "[SwitchInput] Mode -> %s\n", mode_ == InputMode::Flight ? "Flight" : "Menu");
}

void SwitchInput::SetCutsceneLock(bool locked) {
    if (cutsceneLocked_ == locked) return;
    cutsceneLocked_ = locked;
    if (locked) {
        flightFreeCursor_ = false;
        ResetAllInputs();
        SetCursorPos(winW_ / 2, winH_ / 2);
    }
    std::fprintf(stderr, "[SwitchInput] CutsceneLock -> %d\n", locked ? 1 : 0);
}

void SwitchInput::SetSensitivity(float scale) {
    sensitivity_ = std::clamp(scale, 0.25f, 2.0f);
}

float SwitchInput::ApplyDeadzone(int16_t rawAxis) const {
    float v = static_cast<float>(rawAxis) / 32767.0f;
    v = std::clamp(v, -1.0f, 1.0f);
    float absV = std::fabs(v);
    if (absV < deadzone_) return 0.0f;
    float scaled = (absV - deadzone_) / (1.0f - deadzone_);
    return (v < 0.0f) ? -scaled : scaled;
}

void SwitchInput::SetCursorPos(int32_t x, int32_t y) {
    cursorX_ = std::clamp(x, 0, winW_ - 1);
    cursorY_ = std::clamp(y, 0, winH_ - 1);
    cursorFracX_ = static_cast<float>(cursorX_);
    cursorFracY_ = static_cast<float>(cursorY_);
}

bool SwitchInput::IsButtonDown(uint8_t button) const {
    return (button < 8) ? buttons_[button] : false;
}

int32_t SwitchInput::ConsumeMouseDeltaX() {
    int32_t d = accumDeltaX_;
    accumDeltaX_ = 0;
    return d;
}

int32_t SwitchInput::ConsumeMouseDeltaY() {
    int32_t d = accumDeltaY_;
    accumDeltaY_ = 0;
    return d;
}

int32_t SwitchInput::ConsumeWheelDelta() {
    int32_t w = accumWheel_;
    accumWheel_ = 0;
    return w;
}

std::vector<PointerEvent> SwitchInput::DrainPointerEvents() {
    std::vector<PointerEvent> out;
    out.swap(eventQueue_);
    return out;
}

std::vector<PointerEvent> SwitchInput::DrainPointerEvents(size_t maxEvents) {
    if (maxEvents == 0 || eventQueue_.empty()) {
        return {};
    }
    if (eventQueue_.size() <= maxEvents) {
        return DrainPointerEvents();
    }
    std::vector<PointerEvent> out(eventQueue_.begin(), eventQueue_.begin() + static_cast<ptrdiff_t>(maxEvents));
    eventQueue_.erase(eventQueue_.begin(), eventQueue_.begin() + static_cast<ptrdiff_t>(maxEvents));
    return out;
}

void SwitchInput::RequeuePointerEventsFront(const std::vector<PointerEvent>& events) {
    if (events.empty()) return;
    eventQueue_.insert(eventQueue_.begin(), events.begin(), events.end());
}

uint32_t SwitchInput::ConsumeMenuActions() {
    uint32_t a = pendingMenuActions_;
    pendingMenuActions_ = 0;
    return a;
}

void SwitchInput::PushPointerEvent(const PointerEvent& ev) {
    if (eventQueue_.size() < 256) {
        eventQueue_.push_back(ev);
    }
}

bool SwitchInput::PollEvents(float dtSeconds) {
    if (!initialized_) Initialize();
#ifdef RPSDL_HAVE_SDL2
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (!ProcessSdlEvent(ev)) {
            return false;
        }
    }
#endif
    UpdateFrame(dtSeconds);
    return true;
}

bool SwitchInput::ProcessSdlEvent(const SDL_Event& ev) {
#ifdef RPSDL_HAVE_SDL2
    switch (ev.type) {
    case SDL_QUIT:
        return false;

    case SDL_WINDOWEVENT:
        if (ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
            SetWindowSize(ev.window.data1, ev.window.data2);
        } else if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
            ResetAllInputs();
        }
        break;

    // --- Controller hotplug ---
    case SDL_CONTROLLERDEVICEADDED:
        OpenAvailableControllers();
        break;
    case SDL_CONTROLLERDEVICEREMOVED:
        ResetAllInputs();
        OpenAvailableControllers();
        break;

    // --- Touchscreen (Nintendo Switch handheld mode & Menu UI) ---
    case SDL_FINGERDOWN: {
        if (mode_ == InputMode::Flight && cutsceneLocked_) break;
        lastSource_ = InputSource::Touch;
        cursorVisible_ = false;
        touchActive_ = true;
        activeFingerId_ = ev.tfinger.fingerId;
        int32_t nx = static_cast<int32_t>(std::lround(ev.tfinger.x * static_cast<float>(winW_)));
        int32_t ny = static_cast<int32_t>(std::lround(ev.tfinger.y * static_cast<float>(winH_)));
        SetCursorPos(nx, ny);
        if (!buttons_[0]) {
            buttons_[0] = true;
            PushPointerEvent({PointerEvent::Type::ButtonDown, cursorX_, cursorY_, 0, 0, 0, 0, InputSource::Touch});
            if (mode_ == InputMode::Menu) {
                pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::Confirm);
            }
        }
        break;
    }
    case SDL_FINGERMOTION: {
        if (mode_ == InputMode::Flight && cutsceneLocked_) break;
        if (!touchActive_ || ev.tfinger.fingerId == activeFingerId_) {
            lastSource_ = InputSource::Touch;
            cursorVisible_ = false;
            int32_t nx = static_cast<int32_t>(std::lround(ev.tfinger.x * static_cast<float>(winW_)));
            int32_t ny = static_cast<int32_t>(std::lround(ev.tfinger.y * static_cast<float>(winH_)));
            SetCursorPos(nx, ny);
        }
        break;
    }
    case SDL_FINGERUP: {
        if (mode_ == InputMode::Flight && cutsceneLocked_) break;
        if (touchActive_ && ev.tfinger.fingerId == activeFingerId_) {
            lastSource_ = InputSource::Touch;
            touchActive_ = false;
            activeFingerId_ = -1;
            int32_t nx = static_cast<int32_t>(std::lround(ev.tfinger.x * static_cast<float>(winW_)));
            int32_t ny = static_cast<int32_t>(std::lround(ev.tfinger.y * static_cast<float>(winH_)));
            SetCursorPos(nx, ny);
            if (buttons_[0]) {
                buttons_[0] = false;
                PushPointerEvent({PointerEvent::Type::ButtonUp, cursorX_, cursorY_, 0, 0, 0, 0, InputSource::Touch});
            }
        }
        break;
    }

    // --- Desktop Mouse (macOS/Linux dev & hybrid testing) ---
    case SDL_MOUSEMOTION: {
        lastSource_ = InputSource::MouseKeyboard;
        cursorVisible_ = true;
        SetCursorPos(ev.motion.x, ev.motion.y);
        accumDeltaX_ += ev.motion.xrel;
        accumDeltaY_ += ev.motion.yrel;
        PushPointerEvent({PointerEvent::Type::Move, cursorX_, cursorY_, ev.motion.xrel, ev.motion.yrel, 0, 0, InputSource::MouseKeyboard});
        break;
    }
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP: {
        lastSource_ = InputSource::MouseKeyboard;
        bool down = (ev.type == SDL_MOUSEBUTTONDOWN);
        uint8_t btn = 0;
        if (ev.button.button == SDL_BUTTON_RIGHT) btn = 1;
        else if (ev.button.button == SDL_BUTTON_MIDDLE) btn = 2;
        SetCursorPos(ev.button.x, ev.button.y);
        buttons_[btn] = down;
        PushPointerEvent({down ? PointerEvent::Type::ButtonDown : PointerEvent::Type::ButtonUp,
                          cursorX_, cursorY_, 0, 0, 0, btn, InputSource::MouseKeyboard});
        if (down && mode_ == InputMode::Menu) {
            if (btn == 0) pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::Confirm);
            if (btn == 1) pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::Cancel);
        }
        break;
    }
    case SDL_MOUSEWHEEL: {
        lastSource_ = InputSource::MouseKeyboard;
        int32_t delta = ev.wheel.y * 120;
        accumWheel_ += delta;
        PushPointerEvent({PointerEvent::Type::Wheel, cursorX_, cursorY_, 0, 0, delta, 0, InputSource::MouseKeyboard});
        break;
    }

    // --- Gamepad (Nintendo Switch Joy-Con / Pro Controller) ---
    case SDL_CONTROLLERAXISMOTION: {
        float val = ApplyDeadzone(ev.caxis.value);
        switch (ev.caxis.axis) {
        case SDL_CONTROLLER_AXIS_LEFTX:
            rawLeftX_ = val;
            if (std::fabs(val) > 0.0f) {
                lastSource_ = InputSource::Gamepad;
                cursorVisible_ = true;
            }
            break;
        case SDL_CONTROLLER_AXIS_LEFTY:
            rawLeftY_ = val;
            if (std::fabs(val) > 0.0f) {
                lastSource_ = InputSource::Gamepad;
                cursorVisible_ = true;
            }
            break;
        case SDL_CONTROLLER_AXIS_RIGHTX:
            rawRightX_ = val;
            if (std::fabs(val) > 0.0f) {
                lastSource_ = InputSource::Gamepad;
                cursorVisible_ = true;
            }
            break;
        case SDL_CONTROLLER_AXIS_RIGHTY:
            rawRightY_ = val;
            if (std::fabs(val) > 0.0f) {
                lastSource_ = InputSource::Gamepad;
                cursorVisible_ = true;
            }
            break;
        case SDL_CONTROLLER_AXIS_TRIGGERLEFT: {
            float prev = rawTriggerL_;
            rawTriggerL_ = std::max(0.0f, static_cast<float>(ev.caxis.value) / 32767.0f);
            if (rawTriggerL_ > 0.35f)
                lastSource_ = InputSource::Gamepad;
            if (mode_ == InputMode::Flight && !flightFreeCursor_ && !cutsceneLocked_) {
                bool wasPressed = prev > 0.35f;
                bool isPressed = rawTriggerL_ > 0.35f;
                if (isPressed != wasPressed) {
                    // ZL: Secondary fire / missile launch ('Q' in keymap.ini)
                    FL_InjectKeyEvent('Q', isPressed);
                }
            }
            break;
        }
        case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: {
            float prev = rawTriggerR_;
            rawTriggerR_ = std::max(0.0f, static_cast<float>(ev.caxis.value) / 32767.0f);
            if (rawTriggerR_ > 0.35f)
                lastSource_ = InputSource::Gamepad;
            if (mode_ == InputMode::Flight && !flightFreeCursor_ && !cutsceneLocked_) {
                bool wasPressed = prev > 0.35f;
                bool isPressed = rawTriggerR_ > 0.35f;
                if (isPressed != wasPressed) {
                    // ZR: Primary fire (RMB -2 = USER_FIRE_WEAPONS in keymap.ini)
                    buttons_[1] = isPressed;
                    PushPointerEvent({isPressed ? PointerEvent::Type::ButtonDown : PointerEvent::Type::ButtonUp,
                                      cursorX_, cursorY_, 0, 0, 0, 1, InputSource::Gamepad});
                }
            }
            break;
        }
        default: break;
        }
        break;
    }

    case SDL_CONTROLLERBUTTONDOWN:
    case SDL_CONTROLLERBUTTONUP: {
        lastSource_ = InputSource::Gamepad;
        bool down = (ev.type == SDL_CONTROLLERBUTTONDOWN);
        uint32_t bit = 1u << ev.cbutton.button;
        if (down) gamepadButtonsMask_ |= bit;
        else gamepadButtonsMask_ &= ~bit;

        if (mode_ == InputMode::Menu || flightFreeCursor_) {
            if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_A) {
                buttons_[0] = down;
                PushPointerEvent({down ? PointerEvent::Type::ButtonDown : PointerEvent::Type::ButtonUp,
                                  cursorX_, cursorY_, 0, 0, 0, 0, InputSource::Gamepad});
                if (down) pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::Confirm);
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                FL_InjectKeyEvent(VK_ESCAPE, down);
                if (down) pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::Cancel);
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_X) {
                buttons_[1] = down;
                PushPointerEvent({down ? PointerEvent::Type::ButtonDown : PointerEvent::Type::ButtonUp,
                                  cursorX_, cursorY_, 0, 0, 0, 1, InputSource::Gamepad});
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_START) {
                if (mode_ == InputMode::Flight) {
                    if (down) InjectKeyTap(VK_F1);
                } else {
                    FL_InjectKeyEvent(VK_ESCAPE, down);
                }
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_BACK && mode_ == InputMode::Flight && down) {
                InjectKeyTap(VK_F6);
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSTICK && mode_ == InputMode::Flight && down) {
                InjectKeyTap('R');
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_LEFTSTICK && mode_ == InputMode::Flight && down) {
                // Toggle Free Cursor <-> Flight mode and center cursor
                flightFreeCursor_ = false;
                rawLeftX_ = 0.0f;
                rawLeftY_ = 0.0f;
                flightStickWasActive_ = false;
                accumDeltaX_ = 0;
                accumDeltaY_ = 0;
                lastSource_ = InputSource::Gamepad;
                SetCursorPos(winW_ / 2, winH_ / 2);
                InjectKeyTap(VK_SPACE);
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_UP) {
                FL_InjectKeyEvent(VK_UP, down);
                if (down) pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::Up);
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
                FL_InjectKeyEvent(VK_DOWN, down);
                if (down) pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::Down);
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT) {
                FL_InjectKeyEvent(VK_LEFT, down);
                if (down) pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::Left);
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
                FL_InjectKeyEvent(VK_RIGHT, down);
                if (down) pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::Right);
            } else if (down && ev.cbutton.button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER) {
                pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::PagePrev);
                accumWheel_ += 120;
                PushPointerEvent({PointerEvent::Type::Wheel, cursorX_, cursorY_, 0, 0, 120, 0, InputSource::Gamepad});
            } else if (down && ev.cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) {
                pendingMenuActions_ |= static_cast<uint32_t>(MenuAction::PageNext);
                accumWheel_ -= 120;
                PushPointerEvent({PointerEvent::Type::Wheel, cursorX_, cursorY_, 0, 0, -120, 0, InputSource::Gamepad});
            }
        } else if (cutsceneLocked_) {
            // During cutscenes (FP7 / letterbox), ignore flight actions except menu (F1) / skip (Esc)
            if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_START) {
                if (down) InjectKeyTap(VK_F1);
            } else if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                FL_InjectKeyEvent(VK_ESCAPE, down);
            }
        } else {
            // Active Flight mode (Variant A)
            switch (ev.cbutton.button) {
            case SDL_CONTROLLER_BUTTON_A:
                // Afterburner (Tab, hold)
                FL_InjectKeyEvent(VK_TAB, down);
                break;
            case SDL_CONTROLLER_BUTTON_B:
                // Brake / Reverse ('X', hold)
                FL_InjectKeyEvent('X', down);
                break;
            case SDL_CONTROLLER_BUTTON_X:
                // Cruise (Shift+W)
                if (down) InjectKeyCombo(VK_SHIFT, 'W');
                break;
            case SDL_CONTROLLER_BUTTON_Y:
                // Short tap = Tractor Beam (Shift+B), Hold > 0.35s = Dock (F3)
                if (down) {
                    yButtonHeld_ = true;
                    yDockFired_ = false;
                    yHoldTime_ = 0.0f;
                } else {
                    if (yButtonHeld_ && !yDockFired_) {
                        InjectKeyCombo(VK_SHIFT, 'B');
                    }
                    yButtonHeld_ = false;
                    yDockFired_ = false;
                    yHoldTime_ = 0.0f;
                }
                break;
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                // Shield Battery ('F')
                if (down) InjectKeyTap('F');
                break;
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                // Nanobots ('G')
                if (down) InjectKeyTap('G');
                break;
            case SDL_CONTROLLER_BUTTON_LEFTSTICK:
                // Toggle Flight <-> Free Cursor HUD mode and center cursor
                if (down) {
                    flightFreeCursor_ = true;
                    rawLeftX_ = 0.0f;
                    rawLeftY_ = 0.0f;
                    flightStickWasActive_ = false;
                    accumDeltaX_ = 0;
                    accumDeltaY_ = 0;
                    lastSource_ = InputSource::Gamepad;
                    cursorVisible_ = true;
                    SetCursorPos(winW_ / 2, winH_ / 2);
                    InjectKeyTap(VK_SPACE);
                }
                break;
            case SDL_CONTROLLER_BUTTON_RIGHTSTICK:
                // Target Nearest Enemy ('R')
                if (down) InjectKeyTap('R');
                break;
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                // Previous Target (Shift+T)
                if (down) InjectKeyCombo(VK_SHIFT, 'T');
                break;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                // Next Target ('T')
                if (down) InjectKeyTap('T');
                break;
            case SDL_CONTROLLER_BUTTON_BACK:
                // NavMap (F6 = 117)
                if (down) InjectKeyTap(VK_F6);
                break;
            case SDL_CONTROLLER_BUTTON_START:
                // In-game menu (F1 = 112 in keymap.ini)
                if (down) InjectKeyTap(VK_F1);
                break;
            default:
                break;
            }
        }
        break;
    }

    default:
        break;
    }
#else
    (void)ev;
#endif
    return true;
}

void SwitchInput::UpdateFrame(float dtSeconds) {
    if (dtSeconds <= 0.0f) dtSeconds = 1.0f / 60.0f;

#ifdef RPSDL_HAVE_SDL2
    auto hasBtn = [this](SDL_GameControllerButton b) -> bool {
        return (gamepadButtonsMask_ & (1u << b)) != 0;
    };

    // Update FlightState (zeroed during cutscenes so no stale stick/button state leaks)
    if (cutsceneLocked_) {
        flight_ = FlightState{};
    } else {
        flight_.yaw = rawLeftX_;
        flight_.pitch = -rawLeftY_; // Stick up = pitch up
        flight_.aimX = rawRightX_;
        flight_.aimY = -rawRightY_;

        float roll = 0.0f;
        if (hasBtn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) roll -= 1.0f;
        if (hasBtn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) roll += 1.0f;
        flight_.roll = roll;

        float throttle = 0.0f;
        if (hasBtn(SDL_CONTROLLER_BUTTON_DPAD_UP)) throttle += 1.0f;
        if (hasBtn(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) throttle -= 1.0f;
        flight_.throttle = throttle;

        uint32_t mask = 0;
        if (rawTriggerR_ > 0.35f) mask |= static_cast<uint32_t>(FlightAction::FirePrimary);
        if (rawTriggerL_ > 0.35f) mask |= static_cast<uint32_t>(FlightAction::FireSecondary);
        if (hasBtn(SDL_CONTROLLER_BUTTON_A)) mask |= static_cast<uint32_t>(FlightAction::Afterburner);
        if (hasBtn(SDL_CONTROLLER_BUTTON_B)) mask |= static_cast<uint32_t>(FlightAction::BrakeReverse);
        if (hasBtn(SDL_CONTROLLER_BUTTON_X)) mask |= static_cast<uint32_t>(FlightAction::Cruise);
        if (hasBtn(SDL_CONTROLLER_BUTTON_Y)) mask |= static_cast<uint32_t>(FlightAction::InteractDock);
        if (hasBtn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) mask |= static_cast<uint32_t>(FlightAction::RollLeft);
        if (hasBtn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) mask |= static_cast<uint32_t>(FlightAction::RollRight);
        if (hasBtn(SDL_CONTROLLER_BUTTON_DPAD_UP)) mask |= static_cast<uint32_t>(FlightAction::ThrottleUp);
        if (hasBtn(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) mask |= static_cast<uint32_t>(FlightAction::ThrottleDown);
        if (hasBtn(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) mask |= static_cast<uint32_t>(FlightAction::StrafeLeft);
        if (hasBtn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) mask |= static_cast<uint32_t>(FlightAction::StrafeRight);
        if (hasBtn(SDL_CONTROLLER_BUTTON_START)) mask |= static_cast<uint32_t>(FlightAction::PauseMenu);
        if (hasBtn(SDL_CONTROLLER_BUTTON_BACK)) mask |= static_cast<uint32_t>(FlightAction::NavMap);
        if (hasBtn(SDL_CONTROLLER_BUTTON_RIGHTSTICK)) mask |= static_cast<uint32_t>(FlightAction::TargetNearest);
        flight_.actionsMask = mask;
    }

    // Drive virtual cursor in Menu / Free Cursor mode, or Variant A steering + throttle/strafe in Flight mode
    if (mode_ == InputMode::Menu || flightFreeCursor_) {
        if (std::fabs(rawLeftX_) > 0.0f || std::fabs(rawLeftY_) > 0.0f) {
            const float resScale = static_cast<float>(winW_) / 1280.0f;
            const float effectiveSpeed = 800.0f * sensitivity_;
            cursorFracX_ = std::clamp(cursorFracX_ + rawLeftX_ * effectiveSpeed * resScale * dtSeconds,
                                      0.0f, static_cast<float>(winW_ - 1));
            cursorFracY_ = std::clamp(cursorFracY_ + rawLeftY_ * effectiveSpeed * resScale * dtSeconds,
                                      0.0f, static_cast<float>(winH_ - 1));
            cursorX_ = static_cast<int32_t>(std::lround(cursorFracX_));
            cursorY_ = static_cast<int32_t>(std::lround(cursorFracY_));
            lastSource_ = InputSource::Gamepad;
        }
    } else if (!cutsceneLocked_) {
        // Flight mode Variant A:
        // Left Stick -> Pitch/Yaw steering around screen center (auto-return to center when released)
        const bool stickActive = (std::fabs(rawLeftX_) > 0.0f || std::fabs(rawLeftY_) > 0.0f);
        if (stickActive) {
            flightStickWasActive_ = true;
            const float flightRadius = 0.35f * (0.5f + 0.5f * sensitivity_);
            int32_t tx = winW_ / 2 + static_cast<int32_t>(rawLeftX_ * (winW_ * flightRadius));
            int32_t ty = winH_ / 2 + static_cast<int32_t>(rawLeftY_ * (winH_ * flightRadius));
            SetCursorPos(tx, ty);
            lastSource_ = InputSource::Gamepad;
        } else if (flightStickWasActive_) {
            flightStickWasActive_ = false;
            SetCursorPos(winW_ / 2, winH_ / 2);
            lastSource_ = InputSource::Gamepad;
        }

        // Right Stick (+ D-Pad Up/Down fallback) -> Throttle W/S and Strafe A/D
        const bool wantW = (rawRightY_ < -0.35f) || hasBtn(SDL_CONTROLLER_BUTTON_DPAD_UP);
        const bool wantS = (rawRightY_ > 0.35f) || hasBtn(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        const bool wantA = (rawRightX_ < -0.35f);
        const bool wantD = (rawRightX_ > 0.35f);
        UpdateHeldKey(heldW_, wantW, 'W');
        UpdateHeldKey(heldS_, wantS, 'S');
        UpdateHeldKey(heldA_, wantA, 'A');
        UpdateHeldKey(heldD_, wantD, 'D');

        // Y hold timer: Dock (F3) after 0.35s
        if (yButtonHeld_ && !yDockFired_) {
            yHoldTime_ += dtSeconds;
            if (yHoldTime_ >= 0.35f) {
                yDockFired_ = true;
                InjectKeyTap(VK_F3);
            }
        }
    }
#endif
}

} // namespace flinput
