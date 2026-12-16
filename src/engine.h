// engine.h - Portable Clone 3D game engine interface (NET_Lizard + r.java GameLoop).
#pragma once

#include "bitmap_font.h"
#include "gfx.h"

#include <cstdint>

namespace c3d {

class Game {
public:
    enum class AppPhase {
        SplashLogo,
        IntroTitle,
        Active
    };

    bool quit = false;

    bool init();
    void shutdown();
    void platformKey(int code, bool down);
    void platformTouch(int32_t x, int32_t y, int32_t swipeDy);
    void setLookAxes(int8_t rx, int8_t ry);
    void tick(int64_t dtUs);
    void render(Surface& s);
    bool isGameplay() const;

    static bool launchLevel(int32_t levelNum, bool keepInventory, bool restartSame);

private:
    void step77msTick();
    void stepGameplay();

    static Game* activeInstance_;

    AppPhase phase_ = AppPhase::SplashLogo;
    bool initialized_ = false;
    uint64_t frameCount_ = 0;
    int64_t stepAccumUs_ = 0;
    int lastKeyCode_ = 0;

    Image logoImg_;         // lz.png (splash)
    Image titleImg_;        // or.png (intro background)
    Image titleOverlayImg_; // or_f.png (intro foreground banner)
    int32_t splashTicks_ = 16;
    int32_t introScroll_ = 125;
    int32_t introBlink_ = 0;

    BitmapFont font_;
    bool levelLoaded_ = false;

    bool keyUp_ = false;
    bool keyDown_ = false;
    bool keyLeft_ = false;
    bool keyRight_ = false;
    bool keyFire_ = false;
    bool keyStrafeLeft_ = false;
    bool keyStrafeRight_ = false;
    bool keyStar_ = false;
    bool keyHash_ = false;
    bool keySoftLeft_ = false;
    bool keySoftRight_ = false;
    int8_t lookX_ = 0;
    int8_t lookY_ = 0;
};

}  // namespace c3d
