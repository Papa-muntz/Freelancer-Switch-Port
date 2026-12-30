#pragma once

#include <cstdint>
#include <vector>

union SDL_Event;
struct _SDL_GameController;

namespace flinput {

enum class InputMode {
    Menu,   // UI navigation: touchscreen + gamepad cursor/buttons + mouse
    Flight  // Ship flight: gamepad sticks/triggers/buttons + mouse steering
};

enum class InputSource {
    None,
    MouseKeyboard,
    Gamepad,
    Touch
};

// High-level flight actions mapped from Switch Joy-Con / Pro Controller
enum class FlightAction : uint32_t {
    FirePrimary   = 1u << 0, // ZR
    FireSecondary = 1u << 1, // ZL (missiles / mines / target)
    Afterburner   = 1u << 2, // A
    BrakeReverse  = 1u << 3, // B
    Cruise        = 1u << 4, // X
    InteractDock  = 1u << 5, // Y (dock / tractor)
    RollLeft      = 1u << 6, // L
    RollRight     = 1u << 7, // R
    ThrottleUp    = 1u << 8, // D-Pad Up
    ThrottleDown  = 1u << 9, // D-Pad Down
    StrafeLeft    = 1u << 10,// D-Pad Left
    StrafeRight   = 1u << 11,// D-Pad Right
    PauseMenu     = 1u << 12,// Plus (+)
    NavMap        = 1u << 13,// Minus (-)
    TargetNearest = 1u << 14 // Right Stick Click (R3)
};

// High-level menu actions
enum class MenuAction : uint32_t {
    Confirm   = 1u << 0, // A / Touch tap / Left Click
    Cancel    = 1u << 1, // B / ESC / Right Click
    Up        = 1u << 2, // D-Pad Up
    Down      = 1u << 3, // D-Pad Down
    Left      = 1u << 4, // D-Pad Left
    Right     = 1u << 5, // D-Pad Right
    PagePrev  = 1u << 6, // L
    PageNext  = 1u << 7  // R
};

struct FlightState {
    float pitch = 0.0f;    // -1.0 .. +1.0 (Left Stick Y)
    float yaw = 0.0f;      // -1.0 .. +1.0 (Left Stick X)
    float roll = 0.0f;     // -1.0 .. +1.0 (L / R)
    float aimX = 0.0f;     // -1.0 .. +1.0 (Right Stick X - free look / turret aim)
    float aimY = 0.0f;     // -1.0 .. +1.0 (Right Stick Y)
    float throttle = 0.0f; // -1.0 .. +1.0 (D-Pad Up/Down)
    uint32_t actionsMask = 0;

    bool HasAction(FlightAction a) const {
        return (actionsMask & static_cast<uint32_t>(a)) != 0;
    }
};

struct PointerEvent {
    enum class Type { Move, ButtonDown, ButtonUp, Wheel };
    Type type = Type::Move;
    int32_t x = 0;
    int32_t y = 0;
    int32_t dx = 0;
    int32_t dy = 0;
    int32_t wheelDelta = 0;
    uint8_t button = 0; // 0 = LMB, 1 = RMB, 2 = MMB
    InputSource source = InputSource::None;
};

class SwitchInput {
public:
    static SwitchInput& Instance();

    void Initialize(int windowWidth = 1280, int windowHeight = 720);
    void Shutdown();

    void SetWindowSize(int width, int height);
    void SetMode(InputMode mode);
    InputMode GetMode() const { return mode_; }
    void SetSensitivity(float scale);
    float GetSensitivity() const { return sensitivity_; }
    void SetCutsceneLock(bool locked);
    bool IsCutsceneLocked() const { return cutsceneLocked_; }
    InputSource GetLastSource() const { return lastSource_; }

    // Polls SDL_PollEvent() and updates per-frame state (call once per frame).
    // Returns false if SDL_QUIT was received.
    bool PollEvents(float dtSeconds = 1.0f / 60.0f);

    // Feeds a single SDL_Event directly (useful for integration with existing event loops or unit tests).
    // Returns false if SDL_QUIT was received.
    bool ProcessSdlEvent(const SDL_Event& ev);

    // Per-frame tick for continuous analog axes (virtual cursor in Menu, steering deltas in Flight).
    void UpdateFrame(float dtSeconds);

    // State accessors
    const FlightState& GetFlightState() const { return flight_; }
    int32_t GetCursorX() const { return cursorX_; }
    int32_t GetCursorY() const { return cursorY_; }
    void SetCursorPos(int32_t x, int32_t y);
    bool IsButtonDown(uint8_t button) const;
    int32_t ConsumeMouseDeltaX();
    int32_t ConsumeMouseDeltaY();
    int32_t ConsumeWheelDelta();

    // Drains queued pointer events for UI / DirectInput buffered mode
    std::vector<PointerEvent> DrainPointerEvents();
    std::vector<PointerEvent> DrainPointerEvents(size_t maxEvents);
    void RequeuePointerEventsFront(const std::vector<PointerEvent>& events);
    uint32_t ConsumeMenuActions();
    void ResetAllInputs();
    bool IsFlightFreeCursor() const { return flightFreeCursor_; }
    bool IsCursorVisible() const { return cursorVisible_; }

    // Tuning
    void SetStickDeadzone(float dz) { deadzone_ = dz; }
    void SetMenuCursorSpeed(float pxPerSec) { menuCursorSpeed_ = pxPerSec; }
    void SetFlightSteeringSpeed(float pxPerSec) { flightSteerSpeed_ = pxPerSec; }
    int GetConnectedControllerCount() const { return static_cast<int>(controllers_.size()); }

private:
    SwitchInput() = default;
    void OpenAvailableControllers();
    float ApplyDeadzone(int16_t rawAxis) const;
    void PushPointerEvent(const PointerEvent& ev);

    bool initialized_ = false;
    InputMode mode_ = InputMode::Menu;
    bool cutsceneLocked_ = false;
    InputSource lastSource_ = InputSource::None;
    int winW_ = 1280;
    int winH_ = 720;

    // Cursor & pointer state (shared across Mouse, Touch, and Gamepad)
    int32_t cursorX_ = 640;
    int32_t cursorY_ = 360;
    float cursorFracX_ = 640.0f;
    float cursorFracY_ = 360.0f;
    int32_t accumDeltaX_ = 0;
    int32_t accumDeltaY_ = 0;
    int32_t accumWheel_ = 0;
    bool buttons_[8]{};
    bool cursorVisible_ = true;
    bool touchActive_ = false;
    int64_t activeFingerId_ = -1;

    // Raw gamepad axes (-1..1 after deadzone)
    float rawLeftX_ = 0.0f;
    float rawLeftY_ = 0.0f;
    float rawRightX_ = 0.0f;
    float rawRightY_ = 0.0f;
    float rawTriggerL_ = 0.0f;
    float rawTriggerR_ = 0.0f;
    uint32_t gamepadButtonsMask_ = 0; // bitmask of SDL_GameControllerButton

    // Flight mode Variant A helpers
    bool flightFreeCursor_ = false;
    bool flightStickWasActive_ = false;
    bool heldW_ = false;
    bool heldS_ = false;
    bool heldA_ = false;
    bool heldD_ = false;
    bool yButtonHeld_ = false;
    bool yDockFired_ = false;
    float yHoldTime_ = 0.0f;

    FlightState flight_{};
    uint32_t pendingMenuActions_ = 0;
    std::vector<PointerEvent> eventQueue_;
    std::vector<_SDL_GameController*> controllers_;

    float deadzone_ = 0.15f;
    float menuCursorSpeed_ = 900.0f;
    float flightSteerSpeed_ = 900.0f;
    float sensitivity_ = 1.0f;
};

} // namespace flinput
