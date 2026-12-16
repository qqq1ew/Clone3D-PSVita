// invaders_minigame.cpp - Port of Net Lizard class `b` (hidden Space Invaders minigame).
#include "invaders_minigame.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace c3d {

namespace {

constexpr std::array<int8_t, 6> kSpriteWidths{11, 9, 9, 9, 5, 1}; // b.B

const std::vector<std::vector<uint8_t>> kSprites{
    // 0: alien frame A (11x5)
    {1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1,
     0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0,
     0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0,
     0, 1, 0, 1, 1, 1, 1, 1, 0, 1, 0,
     1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1},
    // 1: alien frame B (9x6)
    {1, 0, 0, 0, 0, 0, 0, 0, 1,
     1, 0, 1, 1, 1, 1, 1, 0, 1,
     0, 1, 0, 0, 1, 0, 0, 1, 0,
     0, 1, 1, 1, 1, 1, 1, 1, 0,
     1, 0, 1, 1, 1, 1, 1, 0, 1,
     1, 0, 1, 0, 0, 0, 1, 0, 1},
    // 2: player ship (9x7)
    {0, 0, 0, 0, 1, 0, 0, 0, 0,
     0, 0, 0, 0, 1, 0, 0, 0, 0,
     0, 0, 0, 0, 1, 0, 0, 0, 0,
     0, 0, 1, 1, 1, 1, 1, 0, 0,
     0, 1, 1, 1, 1, 1, 1, 1, 0,
     1, 1, 0, 1, 1, 1, 0, 1, 1,
     1, 1, 0, 1, 1, 1, 0, 1, 1},
    // 3: explosion frame 1 (9x9)
    {0, 0, 0, 0, 1, 0, 0, 0, 0,
     0, 1, 0, 0, 1, 0, 0, 1, 0,
     0, 0, 1, 0, 0, 0, 1, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0,
     1, 1, 0, 0, 0, 0, 0, 1, 1,
     0, 0, 0, 0, 0, 0, 0, 0, 0,
     0, 0, 1, 0, 0, 0, 1, 0, 0,
     0, 1, 0, 0, 1, 0, 0, 1, 0,
     0, 0, 0, 0, 1, 0, 0, 0, 0},
    // 4: explosion frame 2 (5x5)
    {1, 0, 0, 0, 1,
     0, 1, 0, 1, 0,
     0, 0, 0, 0, 0,
     0, 1, 0, 1, 0,
     1, 0, 0, 0, 1},
    // 5: bullet (1x2)
    {1, 1},
};

constexpr int32_t kBrightGreen = 0x00BE3A; // 48698
constexpr int32_t kDarkGreen = 0x00531A;   // 21274

}  // namespace

int32_t InvadersMinigame::cellW_ = 3;
int32_t InvadersMinigame::cellH_ = 3;
int32_t InvadersMinigame::playerX_ = 120;
int32_t InvadersMinigame::playerBound_ = 0;
int32_t InvadersMinigame::moveSpeed_ = 10;
int16_t InvadersMinigame::waveStartX_ = 0;
int16_t InvadersMinigame::waveAnchorX_ = 0;
int16_t InvadersMinigame::colSpacing_ = 0;
int16_t InvadersMinigame::activeRow_ = 0;
int16_t InvadersMinigame::waveOffsetX_ = 0;
int8_t InvadersMinigame::waveDir_ = -1;
int8_t InvadersMinigame::playerCooldown_ = 0;
int8_t InvadersMinigame::enemyCooldown_ = 0;
int8_t InvadersMinigame::playerState_ = 0;
int8_t InvadersMinigame::lives_ = 3;
int8_t InvadersMinigame::level_ = 0;
int8_t InvadersMinigame::gameState_ = 0;
int8_t InvadersMinigame::animFrame_ = 0;
std::array<int8_t, 20> InvadersMinigame::enemies_{};
std::array<int16_t, 40> InvadersMinigame::enemyCoords_{};
std::array<int16_t, 30> InvadersMinigame::bullets_{};

void InvadersMinigame::resetRound() {
    gameState_ = 0;
    playerCooldown_ = 0;
    enemyCooldown_ = 0;
    playerState_ = 1;
    lives_ = 3;
    if (enemyCoords_[0] == 0 && waveAnchorX_ == 0) {
        level_ = 0;
    }
    waveOffsetX_ = 0;
    activeRow_ = 0;
    waveDir_ = -1;
}

void InvadersMinigame::init() {
    resetRound();
    cellW_ = 3;
    cellH_ = 3;
    playerX_ = kScreenW >> 1;
    playerBound_ = kSpriteWidths[2] * cellW_;
    bullets_.fill(0);

    int32_t alienW = 0;
    int32_t alienH = 0;
    int32_t gapX = 0;
    int32_t gapY = 0;
    int32_t totalW = 0;
    for (int32_t attempt = 3; attempt > 0; --attempt) {
        alienW = kSpriteWidths[0] * cellW_;
        alienH = static_cast<int32_t>(kSprites[0].size() / kSpriteWidths[0]) * cellH_;
        gapX = alienW >> 2;
        gapY = alienH;
        totalW = (gapX + alienW) * kCols;
        const int32_t totalH = (gapY + alienH) * kRows;
        if (totalH - 5 <= ((kScreenH - (kBorderTop << 1)) >> 1)) {
            break;
        }
        --cellW_;
        --cellH_;
    }

    waveStartX_ = static_cast<int16_t>((kScreenW - totalW) >> 1);
    waveAnchorX_ = waveStartX_;
    colSpacing_ = static_cast<int16_t>(gapX + alienW);

    int32_t row = 0;
    for (int32_t i = 0; i < 20; ++i) {
        enemies_[static_cast<size_t>(i)] = 1;
        enemyCoords_[static_cast<size_t>(i << 1)] =
            static_cast<int16_t>(waveAnchorX_ + (i % kCols) * colSpacing_ + (colSpacing_ >> 1));
        enemyCoords_[static_cast<size_t>((i << 1) + 1)] =
            static_cast<int16_t>(kBorderTop + row * (gapY + alienH) + ((gapY + alienH) >> 1));
        if ((i + 1) % kCols == 0) {
            ++row;
        }
    }
}

void InvadersMinigame::spawnBullet(int32_t x, int32_t y, int8_t vy, int32_t startSlot) {
    for (int32_t i = startSlot; i < 10; ++i) {
        const size_t base = static_cast<size_t>(i * 3);
        if ((bullets_[base + 2] & 0x100) == 0) {
            bullets_[base] = static_cast<int16_t>(x);
            bullets_[base + 1] = static_cast<int16_t>(y);
            bullets_[base + 2] = static_cast<int16_t>(0x100 | (static_cast<int16_t>(vy) & 0xFF));
            return;
        }
    }
}

void InvadersMinigame::stepBullets() {
    const int32_t rows0 = static_cast<int32_t>(kSprites[0].size()) / kSpriteWidths[0];
    const int32_t rows2 = static_cast<int32_t>(kSprites[2].size()) / kSpriteWidths[2];

    for (int32_t i = 0; i < 10; ++i) {
        const size_t base = static_cast<size_t>(i * 3);
        if ((bullets_[base + 2] & 0x100) == 0) continue;

        const int8_t vy = static_cast<int8_t>(bullets_[base + 2] & 0xFF);
        bullets_[base + 1] = static_cast<int16_t>(bullets_[base + 1] + vy);
        const int16_t bx = bullets_[base];
        const int16_t by = bullets_[base + 1];

        if (by < cellH_ + 2 + kBorderTop || by > kScreenH - kBorderTop - cellH_ - 1) {
            bullets_[base + 2] = 0;
            continue;
        }

        if (vy < 0) {
            for (int32_t e = 0; e < 20; ++e) {
                const int16_t ex = enemyCoords_[static_cast<size_t>(e << 1)];
                const int16_t ey = enemyCoords_[static_cast<size_t>((e << 1) + 1)];
                const int32_t hw = (kSpriteWidths[0] * cellW_) >> 1;
                const int32_t hh = (rows0 * cellH_) >> 1;
                if (enemies_[static_cast<size_t>(e)] > 0 &&
                    bx > ex - hw && bx < ex + hw &&
                    by >= ey - hh && by <= ey + hh) {
                    enemies_[static_cast<size_t>(e)] = -3;
                    bullets_[base + 2] = 0;
                    break;
                }
            }
        } else if (playerState_ > 0) {
            const int32_t shipTop = kScreenH - kBorderTop - cellH_ - 1 - rows2 * cellH_;
            const int32_t shipBot = kScreenH - kBorderTop - cellH_ - 1;
            const int32_t shipHw = (kSpriteWidths[2] * cellW_) >> 1;
            if (by < shipBot && by > shipTop &&
                bx > playerX_ - shipHw && bx < playerX_ + shipHw) {
                playerState_ = -30;
                --lives_;
                bullets_[base + 2] = 0;
            }
        }
    }
}

void InvadersMinigame::stepWave() {
    const int32_t rowStart = activeRow_ * kCols;
    int32_t deadCount = 0;

    if (enemyCooldown_ == 0) {
        for (int32_t e = 19; e >= 0; --e) {
            if (enemies_[static_cast<size_t>(e)] == 0) {
                ++deadCount;
            }
            const int16_t ex = enemyCoords_[static_cast<size_t>(e << 1)];
            const int32_t hw = (kSpriteWidths[0] * cellW_) >> 1;
            if (enemies_[static_cast<size_t>(e)] > 0 &&
                playerX_ < ex + hw && playerX_ > ex - hw) {
                bool blockedBelow = false;
                for (int32_t below = e + kCols; below < 19; below += kCols) {
                    if (enemies_[static_cast<size_t>(below)] == 1) {
                        blockedBelow = true;
                        break;
                    }
                }
                if (!blockedBelow && playerState_ == 1) {
                    const int32_t rows0 = static_cast<int32_t>(kSprites[0].size()) / kSpriteWidths[0];
                    const int16_t ey = enemyCoords_[static_cast<size_t>((e << 1) + 1)];
                    spawnBullet(playerX_, ey + ((rows0 * cellH_) >> 1), static_cast<int8_t>(kScreenH >> 5), 1);
                    enemyCooldown_ = static_cast<int8_t>(20 - level_);
                    break;
                }
            }
        }
    }

    if (deadCount == kCols * kRows) {
        init();
        gameState_ = 0;
        ++level_;
        if (level_ >= 21) {
            gameState_ = 3;
        }
    }

    int32_t col = 0;
    for (int32_t idx = rowStart; idx < rowStart + kCols && idx < 20; ++idx) {
        enemyCoords_[static_cast<size_t>(idx << 1)] = static_cast<int16_t>(
            waveAnchorX_ + colSpacing_ * col + (colSpacing_ >> 1) + ((waveOffsetX_ / kRows) * waveStartX_ >> 3));
        ++col;
    }
}

void InvadersMinigame::tick() {
    if (gameState_ <= 0) return;

    if (activeRow_ >= kRows) {
        activeRow_ = 0;
        if (std::abs(waveOffsetX_ / kRows) >= 7) {
            waveDir_ = static_cast<int8_t>(-waveDir_);
        }
    }
    stepWave();
    ++activeRow_;
    waveOffsetX_ = static_cast<int16_t>(waveOffsetX_ + waveDir_);
    stepBullets();

    animFrame_ = static_cast<int8_t>((animFrame_ + 1) & 1);
    if (playerCooldown_ > 0) --playerCooldown_;
    if (enemyCooldown_ > 0) --enemyCooldown_;

    if (playerState_ == 0) {
        if (lives_ != 0) {
            playerState_ = 1;
        } else {
            gameState_ = 2;
        }
    }
}

void InvadersMinigame::fireOrConfirm() {
    if (gameState_ != 1) {
        if (gameState_ == 2 || gameState_ == 3) {
            gameState_ = 0;
            lives_ = 3;
            init();
            level_ = 0;
        } else {
            gameState_ = 1;
        }
        return;
    }
    if (playerState_ <= 0) return;
    if (playerCooldown_ == 0) {
        const int32_t rows2 = static_cast<int32_t>(kSprites[2].size()) / kSpriteWidths[2];
        spawnBullet(
            playerX_,
            kScreenH - (kBorderTop << 1) - ((rows2 * cellH_) >> 1),
            static_cast<int8_t>(-(kScreenH >> 5)),
            0);
        playerCooldown_ = 10;
    }
}

void InvadersMinigame::move(bool left) {
    if (playerState_ <= 0) return;
    if (left) {
        playerX_ -= moveSpeed_;
        if (playerX_ < playerBound_) playerX_ = playerBound_;
    } else {
        playerX_ += moveSpeed_;
        if (playerX_ > kScreenW - playerBound_) playerX_ = kScreenW - playerBound_;
    }
}

void InvadersMinigame::drawBlock(Surface& s, int32_t x, int32_t y) {
    s.setColor(kBrightGreen);
    s.fillRect(x, y, cellW_, cellH_);
    s.setColor(kDarkGreen);
    s.drawRect(x, y, cellW_, cellH_);
}

void InvadersMinigame::drawSprite(Surface& s, int32_t spriteIdx, int32_t cx, int32_t cy) {
    if (spriteIdx < 0 || static_cast<size_t>(spriteIdx) >= kSprites.size()) return;
    const auto& data = kSprites[static_cast<size_t>(spriteIdx)];
    const int32_t w = kSpriteWidths[static_cast<size_t>(spriteIdx)];
    const int32_t h = static_cast<int32_t>(data.size()) / w;
    const int32_t halfW = (w * cellW_) >> 1;
    const int32_t halfH = (h * cellH_) >> 1;
    cy -= spriteIdx;
    for (int32_t r = 0; r < h; ++r) {
        for (int32_t c = 0; c < w; ++c) {
            if (data[static_cast<size_t>(r * w + c)] != 0) {
                drawBlock(s, cx + cellW_ * c - halfW, cy + cellH_ * r - halfH);
            }
        }
    }
}

void InvadersMinigame::drawBackground(Surface& s) {
    s.setColor(0x000000);
    s.fillRect(0, kBorderTop, kScreenW, kScreenH - (kBorderTop << 1));
    s.fillRect(0, 0, kScreenW, kBorderTop);
    s.fillRect(0, kScreenH - 36, kScreenW, 36);
}

void InvadersMinigame::drawHud(Surface& s, const BitmapFont& font, const std::u16string& backLabel) {
    if (!backLabel.empty()) {
        const int32_t bw = font.stringWidth(backLabel);
        font.drawString(s, backLabel, kScreenW - bw - 1, kScreenH - ((34 + font.lineHeight()) >> 1), 20);
    } else {
        const int32_t bw = font.asciiWidth("BACK");
        font.drawAscii(s, "BACK", kScreenW - bw - 1, kScreenH - ((34 + font.lineHeight()) >> 1), 20);
    }

    char buf[32];
    std::snprintf(buf, sizeof(buf), "level: %d", static_cast<int>(level_) + 1);
    font.drawAscii(s, buf, 1, (kBorderTop - font.lineHeight()) >> 1, 20);

    const int32_t rows2 = static_cast<int32_t>(kSprites[2].size()) / kSpriteWidths[2];
    const int32_t lifeH = (rows2 * cellH_) >> 3;
    const int32_t halfShipW = (kSpriteWidths[2] * cellW_) >> 1;
    for (int32_t i = 0; i < lives_; ++i) {
        drawSprite(s, 2, halfShipW + 1 + i * (kSpriteWidths[2] + 1) * cellW_, kScreenH - ((lifeH + kBorderTop) >> 1));
    }

    s.setColor(kBrightGreen);
    s.fillRect(0, kBorderTop, kScreenW, 1);
    s.fillRect(0, kScreenH - kBorderTop, kScreenW, 1);
}

void InvadersMinigame::render(Surface& s, const BitmapFont& font, const std::u16string& backLabel) {
    drawBackground(s);
    drawHud(s, font, backLabel);

    auto drawCenteredAscii = [&](const char* msg) {
        const int32_t tw = font.asciiWidth(msg);
        font.drawAscii(s, msg, (kScreenW - tw) >> 1, (kScreenH - font.lineHeight()) >> 1, 20);
    };

    if (gameState_ == 0) {
        if (level_ == 0) {
            drawCenteredAscii("start game");
        } else {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "level %d", static_cast<int>(level_) + 1);
            drawCenteredAscii(buf);
        }
        return;
    }
    if (gameState_ == 2) {
        drawCenteredAscii("game over");
        return;
    }
    if (gameState_ == 3) {
        drawCenteredAscii("you won!!!");
        return;
    }

    for (int32_t e = 0; e < 20; ++e) {
        const int8_t st = enemies_[static_cast<size_t>(e)];
        const int16_t ex = enemyCoords_[static_cast<size_t>(e << 1)];
        const int16_t ey = enemyCoords_[static_cast<size_t>((e << 1) + 1)];
        if (st > 0) {
            drawSprite(s, animFrame_, ex, ey);
        } else if (st != 0) {
            drawSprite(s, -st + 2, ex, ey);
            ++enemies_[static_cast<size_t>(e)];
        }
    }

    for (int32_t i = 0; i < 10; ++i) {
        const size_t base = static_cast<size_t>(i * 3);
        if ((bullets_[base + 2] & 0x100) != 0) {
            drawSprite(s, 5, bullets_[base], bullets_[base + 1]);
        }
    }

    const int32_t rows2 = static_cast<int32_t>(kSprites[2].size()) / kSpriteWidths[2];
    const int32_t shipY = kScreenH - kBorderTop - ((rows2 * cellH_) >> 1);
    if (playerState_ > 0) {
        drawSprite(s, 2, playerX_, shipY);
    } else if (playerState_ != 0) {
        if (playerState_ >= -30 && playerState_ <= -28) {
            drawSprite(s, -playerState_ + 2 - 27, playerX_, shipY);
        }
        ++playerState_;
    }
}

}  // namespace c3d
