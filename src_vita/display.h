// display.h - Native SceDisplay presentation and display settings for PS Vita (960x544).
#pragma once

#include "gfx.h"

namespace display {

enum class Aspect { Original, Auto, R4_3, R16_10, R16_9, R21_9, Count };

struct Settings {
    Aspect aspect = Aspect::Auto;
    int hz = 30;
    int fps = 0;  // 0 = vsync/logic rate
};

Settings& settings();

void load();  // ux0:data/Clone3D/display.cfg
void save();

void cycleAspect(int dir);
const char* aspectName();
void cycleFps(int dir);
int logicalWidth();

bool init();
void shutdown();
void present(const c3d::Surface& s);

}  // namespace display
