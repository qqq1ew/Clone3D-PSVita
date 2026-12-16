// main.cpp - PS Vita entry point for Clone 3D port.
#include "display.h"
#include "engine.h"
#include "input.h"
#include "net_vita.h"
#include "platform_vita.h"

#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/power.h>

#include <cstdint>

namespace {

c3d::Game* g_game = nullptr;

void onKeyDown(int code) {
    if (g_game) g_game->platformKey(code, true);
}

void onKeyUp(int code) {
    if (g_game) g_game->platformKey(code, false);
}

input::Context currentContext() {
    if (g_game && g_game->isGameplay()) return input::Context::Gameplay;
    return input::Context::Menu;
}

}  // namespace

int main() {
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);

    platform::init();
    platform::log("Clone 3D PS Vita port starting");

    display::load();
    if (!display::init()) {
        platform::log("display::init failed");
        platform::shutdown();
        sceKernelExitProcess(1);
        return 1;
    }

    c3d::Game game;
    g_game = &game;
    if (!platform::hasGameData() || !game.init()) {
        platform::log("game data missing or game.init failed (dataDir=%s)", platform::dataDir().c_str());
        c3d::Surface errScreen(c3d::kScreenW, c3d::kScreenH);
        errScreen.clear(0xFF0A100Au);
        errScreen.setColor(0x00BE3A);
        errScreen.drawRect(24, 24, c3d::kScreenW - 48, c3d::kScreenH - 48);
        errScreen.fillRect(40, 90, c3d::kScreenW - 80, 2);
        errScreen.setColor(0xFF4040);
        errScreen.fillRect((c3d::kScreenW - 120) / 2, 54, 120, 18);
        errScreen.setColor(0x00FF00);
        errScreen.fillRect(60, 130, c3d::kScreenW - 120, 10);
        errScreen.fillRect(60, 160, c3d::kScreenW - 180, 10);
        errScreen.fillRect(60, 190, c3d::kScreenW - 140, 10);
        SceCtrlData pad{};
        for (int f = 0; f < 300; ++f) {
            display::present(errScreen);
            sceCtrlPeekBufferPositive(0, &pad, 1);
            if (f > 20 && (pad.buttons & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE | SCE_CTRL_START))) break;
        }
        display::shutdown();
        platform::shutdown();
        sceKernelExitProcess(1);
        return 1;
    }

    input::init(onKeyDown, onKeyUp, currentContext);

    c3d::Surface screen(c3d::kScreenW, c3d::kScreenH);
    uint64_t prevUs = sceKernelGetProcessTimeWide();
    int quitFrames = 0;

    while (!game.quit) {
        if (input::quitComboHeld()) {
            if (++quitFrames >= 20) break;
        } else {
            quitFrames = 0;
        }

        input::poll();
        int touchX = 0, touchY = 0, touchDy = 0;
        if (input::consumeMenuTouch(touchX, touchY, touchDy)) {
            game.platformTouch(touchX, touchY, touchDy);
        }
        game.setLookAxes(input::rightStickX(), input::rightStickY());

        const uint64_t nowUs = sceKernelGetProcessTimeWide();
        int64_t dtUs = static_cast<int64_t>(nowUs - prevUs);
        prevUs = nowUs;
        if (dtUs < 0) dtUs = 0;
        if (dtUs > 100000) dtUs = 100000;

        game.tick(dtUs);
        game.render(screen);
        display::present(screen);
        platform::pumpAudio();
    }

    input::releaseAll();
    net::shutdown();
    game.shutdown();
    g_game = nullptr;
    display::shutdown();
    platform::shutdown();
    sceKernelExitProcess(0);
    return 0;
}
