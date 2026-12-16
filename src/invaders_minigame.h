// invaders_minigame.h - Port of Net Lizard class `b` (hidden Space Invaders minigame).
#pragma once

#include "bitmap_font.h"
#include "gfx.h"

#include <array>
#include <cstdint>
#include <string>

namespace c3d {

class InvadersMinigame {
public:
    static void init();                                     // b.c()
    static void tick();                                     // b.d()
    static void fireOrConfirm();                            // b.b()
    static void move(bool left);                            // b.a(boolean)
    static void render(Surface& s,
                       const BitmapFont& font,
                       const std::u16string& backLabel = u""); // b.b(Graphics)

private:
    static void resetRound();                               // b.f()
    static void stepWave();                                 // b.a()
    static void stepBullets();                              // b.e()
    static void spawnBullet(int32_t x, int32_t y, int8_t vy, int32_t startSlot); // b.a(int,int,byte,byte)
    static void drawBackground(Surface& s);                 // b.a(Graphics)
    static void drawHud(Surface& s, const BitmapFont& font, const std::u16string& backLabel); // b.c(Graphics)
    static void drawSprite(Surface& s, int32_t spriteIdx, int32_t cx, int32_t cy); // b.a(Graphics,int,int,int)
    static void drawBlock(Surface& s, int32_t x, int32_t y); // b.a(Graphics,int,int)

    static constexpr int32_t kScreenW = 240;                // b.c
    static constexpr int32_t kScreenH = 320;                // b.a
    static constexpr int32_t kBorderTop = 34;               // b.h
    static constexpr int32_t kCols = 5;                     // b.r
    static constexpr int32_t kRows = 4;                     // b.q

    static int32_t cellW_;                                  // b.C
    static int32_t cellH_;                                  // b.j
    static int32_t playerX_;                                // b.e
    static int32_t playerBound_;                            // b.b
    static int32_t moveSpeed_;                              // b.w
    static int16_t waveStartX_;                             // b.f
    static int16_t waveAnchorX_;                            // b.g
    static int16_t colSpacing_;                             // b.d
    static int16_t activeRow_;                              // b.o
    static int16_t waveOffsetX_;                            // b.p
    static int8_t waveDir_;                                 // b.v
    static int8_t playerCooldown_;                          // b.s
    static int8_t enemyCooldown_;                           // b.t
    static int8_t playerState_;                             // b.n
    static int8_t lives_;                                   // b.m
    static int8_t level_;                                   // b.l
    static int8_t gameState_;                               // b.x
    static int8_t animFrame_;                               // b.y
    static std::array<int8_t, 20> enemies_;                 // b.z
    static std::array<int16_t, 40> enemyCoords_;            // b.A
    static std::array<int16_t, 30> bullets_;                // b.u
};

}  // namespace c3d
