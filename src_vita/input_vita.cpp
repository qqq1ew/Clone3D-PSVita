// input_vita.cpp - SceCtrl polling with analog twin-stick FPS layout and menu key-repeat.
#include "input.h"
#include "gfx.h"

#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/touch.h>

#include <cstdlib>
#include <map>

namespace input {
namespace {

constexpr int kUp = -1;
constexpr int kDown = -2;
constexpr int kLeft = -3;
constexpr int kRight = -4;
constexpr int kFire = -5;
constexpr int kSoftLeft = -6;
constexpr int kSoftRight = -7;
constexpr int kStar = 42;
constexpr int kKeyActionZero = 48;    // '0'
constexpr int kKeyStrafeLeft = 49;    // '1'
constexpr int kKeyStrafeRight = 51;   // '3'
constexpr int kKeyMenuPause = 35;     // '#'
constexpr int kKeyCycleWeapon = 119;  // 'w'

void (*g_down)(int) = nullptr;
void (*g_up)(int) = nullptr;
Context (*g_context)() = nullptr;

int8_t g_rStickX = 0;
int8_t g_rStickY = 0;
bool g_touchDown = false;
bool g_touchMoved = false;
int g_touchStartX = 0;
int g_touchStartY = 0;
int g_touchLastY = 0;
int g_touchSwipeDy = 0;
bool g_pendingTap = false;
int g_tapX = 0;
int g_tapY = 0;

// Virtual stick IDs outside SceCtrlButtonMask range.
constexpr unsigned kLStickLeft = 0x10000001u;
constexpr unsigned kLStickRight = 0x10000002u;
constexpr unsigned kLStickUp = 0x10000004u;
constexpr unsigned kLStickDown = 0x10000008u;

struct Binding {
    unsigned source;
    Action action;
};

// Right stick is handled purely as continuous analog head look (rightStickX / rightStickY).
const Binding kPad[] = {
    {SCE_CTRL_LEFT, Action::Left},
    {SCE_CTRL_RIGHT, Action::Right},
    {SCE_CTRL_UP, Action::Up},
    {SCE_CTRL_DOWN, Action::Down},
    {kLStickLeft, Action::StrafeLeft},
    {kLStickRight, Action::StrafeRight},
    {kLStickUp, Action::Up},
    {kLStickDown, Action::Down},
    {SCE_CTRL_CROSS, Action::Fire},
    {SCE_CTRL_CIRCLE, Action::Fire},
    {SCE_CTRL_RTRIGGER, Action::Fire},
    {SCE_CTRL_LTRIGGER, Action::CycleWeapon},
    {SCE_CTRL_SQUARE, Action::AltLeft},
    {SCE_CTRL_TRIANGLE, Action::AltRight},
    {SCE_CTRL_START, Action::Pause},
    {SCE_CTRL_SELECT, Action::Back},
};

bool isDirection(Action a) {
    return a == Action::Left || a == Action::Right ||
           a == Action::StrafeLeft || a == Action::StrafeRight ||
           a == Action::Up || a == Action::Down;
}

int translate(Action a, Context ctx) {
    if (ctx == Context::Gameplay) {
        switch (a) {
            case Action::Left: return kLeft;
            case Action::Right: return kRight;
            case Action::Up: return kUp;
            case Action::Down: return kDown;
            case Action::StrafeLeft: return kKeyStrafeLeft;
            case Action::StrafeRight: return kKeyStrafeRight;
            case Action::Fire: return kFire;
            case Action::CycleWeapon: return kKeyCycleWeapon;
            case Action::AltLeft: return kKeyActionZero;
            case Action::AltRight: return kStar;
            case Action::Pause: return kKeyMenuPause;
            case Action::Back: return kSoftRight;
            default: return 0;
        }
    }
    switch (a) {
        case Action::Left:
        case Action::StrafeLeft: return kLeft;
        case Action::Right:
        case Action::StrafeRight: return kRight;
        case Action::Up: return kUp;
        case Action::Down: return kDown;
        case Action::Fire: return kFire;
        case Action::Pause: return kSoftLeft;
        case Action::Back:
        case Action::AltLeft:
        case Action::AltRight: return kSoftRight;
        default: return 0;
    }
}

std::map<unsigned, int> g_emitted;
int g_refs[512] = {};

int refIndex(int code) {
    int i = code + 16;
    return (i >= 0 && i < 512) ? i : 0;
}

void press(unsigned source, Action action, bool isRepeat) {
    Context ctx = g_context ? g_context() : Context::Menu;
    int code = translate(action, ctx);
    if (isRepeat) {
        auto it = g_emitted.find(source);
        if (it != g_emitted.end() && ctx == Context::Menu && isDirection(action) && g_down) {
            g_down(it->second);
        }
        return;
    }
    if (g_emitted.count(source) || code == 0) return;
    g_emitted[source] = code;
    if (++g_refs[refIndex(code)] == 1 && g_down) {
        g_down(code);
    }
}

void release(unsigned source) {
    auto it = g_emitted.find(source);
    if (it == g_emitted.end()) return;
    int code = it->second;
    g_emitted.erase(it);
    if (--g_refs[refIndex(code)] == 0 && g_up) {
        g_up(code);
    }
}

int8_t normalizeStick(unsigned char raw) {
    const int d = static_cast<int>(raw) - 128;
    constexpr int kDeadZone = 22;
    if (d > -kDeadZone && d < kDeadZone) return 0;
    const int sign = (d < 0) ? -1 : 1;
    int mag = (std::abs(d) - kDeadZone) * 100 / (127 - kDeadZone);
    if (mag > 100) mag = 100;
    return static_cast<int8_t>(sign * mag);
}

}  // namespace

void init(void (*keyDown)(int), void (*keyUp)(int), Context (*context)()) {
    g_down = keyDown;
    g_up = keyUp;
    g_context = context;
    g_rStickX = 0;
    g_rStickY = 0;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
}

void releaseAll() {
    g_rStickX = 0;
    g_rStickY = 0;
    std::map<unsigned, int> held;
    held.swap(g_emitted);
    for (const auto& kv : held) {
        if (--g_refs[refIndex(kv.second)] == 0 && g_up) {
            g_up(kv.second);
        }
    }
}

bool quitComboHeld() {
    SceCtrlData pad = {};
    if (sceCtrlPeekBufferPositive(0, &pad, 1) <= 0) return false;
    const unsigned combo = SCE_CTRL_SELECT | SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER;
    return (pad.buttons & combo) == combo;
}

int8_t rightStickX() { return g_rStickX; }
int8_t rightStickY() { return g_rStickY; }

void poll() {
    static bool held[sizeof(kPad) / sizeof(kPad[0])] = {};
    static unsigned long long nextRepeatAt = 0;

    SceCtrlData pad = {};
    if (sceCtrlPeekBufferPositive(0, &pad, 1) <= 0) return;

    g_rStickX = normalizeStick(pad.rx);
    g_rStickY = normalizeStick(pad.ry);

    auto stick = [](unsigned src, int value, bool positive) {
        bool currently = g_emitted.count(src) != 0;
        int v = positive ? value : (255 - value);
        return currently ? (v > 155) : (v > 200);
    };

    for (size_t i = 0; i < sizeof(kPad) / sizeof(kPad[0]); ++i) {
        unsigned src = kPad[i].source;
        bool down = false;
        if (src == kLStickLeft) down = stick(src, pad.lx, false);
        else if (src == kLStickRight) down = stick(src, pad.lx, true);
        else if (src == kLStickUp) down = stick(src, pad.ly, false);
        else if (src == kLStickDown) down = stick(src, pad.ly, true);
        else down = (pad.buttons & src) != 0;

        if (down && !held[i]) {
            press(src, kPad[i].action, false);
            if (isDirection(kPad[i].action)) nextRepeatAt = 0;
        } else if (!down && held[i]) {
            release(src);
        }
        held[i] = down;
    }

    constexpr unsigned long long kFirstRepeatUs = 400000;
    constexpr unsigned long long kRepeatUs = 150000;
    const unsigned long long now = sceKernelGetProcessTimeWide();

    int heldDir = -1;
    for (size_t i = 0; i < sizeof(kPad) / sizeof(kPad[0]); ++i) {
        if (held[i] && isDirection(kPad[i].action)) {
            heldDir = static_cast<int>(i);
            break;
        }
    }
    if (heldDir < 0) {
        nextRepeatAt = 0;
    } else if (nextRepeatAt == 0) {
        nextRepeatAt = now + kFirstRepeatUs;
    } else if (now >= nextRepeatAt) {
        nextRepeatAt = now + kRepeatUs;
        press(kPad[heldDir].source, kPad[heldDir].action, true);
    }

    // Front touch strictly for menu navigation (ignored during gameplay).
    const Context ctx = g_context ? g_context() : Context::Menu;
    if (ctx == Context::Menu) {
        SceTouchData touch{};
        if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1) > 0 && touch.reportNum > 0) {
            const int lx = (static_cast<int>(touch.report[0].x) * c3d::kScreenW) / 1920;
            const int ly = (static_cast<int>(touch.report[0].y) * c3d::kScreenH) / 1088;
            if (!g_touchDown) {
                g_touchDown = true;
                g_touchMoved = false;
                g_touchStartX = lx;
                g_touchStartY = ly;
                g_touchLastY = ly;
            } else {
                const int dy = ly - g_touchLastY;
                if (std::abs(dy) >= 18) {
                    g_touchSwipeDy += dy;
                    g_touchLastY = ly;
                    g_touchMoved = true;
                }
            }
        } else if (g_touchDown) {
            g_touchDown = false;
            if (!g_touchMoved) {
                g_pendingTap = true;
                g_tapX = g_touchStartX;
                g_tapY = g_touchStartY;
            }
        }
    } else {
        g_touchDown = false;
        g_pendingTap = false;
        g_touchSwipeDy = 0;
    }
}

bool consumeMenuTouch(int& outX, int& outY, int& outSwipeDy) {
    if (std::abs(g_touchSwipeDy) >= 18) {
        outX = g_touchStartX;
        outY = g_touchLastY;
        outSwipeDy = g_touchSwipeDy;
        g_touchSwipeDy = 0;
        return true;
    }
    if (g_pendingTap) {
        outX = g_tapX;
        outY = g_tapY;
        outSwipeDy = 0;
        g_pendingTap = false;
        return true;
    }
    return false;
}

}  // namespace input
