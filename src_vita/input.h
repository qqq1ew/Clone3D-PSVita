// input.h - SceCtrl polling and MIDP keypad mapping for Clone 3D PS Vita port.
#pragma once

#include <cstdint>

namespace input {

enum class Context {
    Gameplay,
    Menu,
};

enum class Action {
    Left,
    Right,
    Up,
    Down,
    StrafeLeft,
    StrafeRight,
    Fire,
    CycleWeapon,
    AltLeft,
    AltRight,
    Pause,
    Back,
    Count
};

void init(void (*keyDown)(int), void (*keyUp)(int), Context (*context)());
void poll();
void releaseAll();
bool quitComboHeld();  // SELECT + L + R
int8_t rightStickX();  // -100..+100 (look yaw)
int8_t rightStickY();  // -100..+100 (look pitch)
bool consumeMenuTouch(int& outX, int& outY, int& outSwipeDy);

}  // namespace input
