// engine.cpp - Portable Clone 3D full game loop (port of `NET_Lizard.java` & `r.java`).
#include "engine.h"

#include "audio.h"
#include "collision_physics.h"
#include "combat_world.h"
#include "cutscene_engine.h"
#include "invaders_minigame.h"
#include "level_loader.h"
#include "level_mechanics.h"
#include "menu_ui.h"
#include "net_vita.h"
#include "platform_vita.h"
#include "resource_manager.h"
#include "scene_renderer.h"
#include "unit_ai.h"
#include "unit_animation.h"
#include "world_state.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>

namespace c3d {

namespace {

constexpr int64_t kJ2meTickUs = 77000; // r.at = 77 ms (~13 Hz)

void onAudioWeapon(int32_t wId) {
    if (!gWorld.soundEnabled) return;
    if (wId >= 1 && wId <= 5) {
        AudioPlayer::instance().play(wId, 1);
    } else if (wId == 0) {
        AudioPlayer::instance().play(1, 1);
    }
}

void onAudioHurt(int32_t dmg) {
    (void)dmg;
    if (!gWorld.soundEnabled) return;
    AudioPlayer::instance().play(4, 1);
}

void playLevelMusicTrack(int32_t levelNum) {
    int32_t idx = (levelNum > 0) ? ((levelNum - 1) % 6) : 0;
    if (levelNum == 16) idx = 5;
    while (idx >= 3) idx -= 3;
    char name[16];
    std::snprintf(name, sizeof(name), "mm%d.mid", static_cast<int>(idx));
    AudioPlayer::instance().setMusicEnabled(gWorld.soundEnabled && gWorld.musicEnabled);
    AudioPlayer::instance().playMusic(name, true);
}

void onOpenTerminal(int8_t terminalIdx) {
    gWorld.nearTerminalId = terminalIdx;
    gWorld.uiScreenId = 25;
    gWorld.uiShowMenu = true;
    gWorld.menuPaused = true;
    MenuUI::syncScreen();
}

void onCompleteLevel() {
    MenuUI::writeSave(true, false);
    if (gWorld.gameWon) {
        MenuUI::openScreen(29);
        return;
    }
    Game::launchLevel(gWorld.currentLevel, true, false);
}

}  // namespace

Game* Game::activeInstance_ = nullptr;

bool Game::init() {
    activeInstance_ = this;
    gWorld.initTables();

    auto& rm = ResourceManager::instance();
    const bool gotFont = font_.init();
    const bool gotMenu = MenuUI::init(font_);
    MenuUI::setStartLevelCallback(Game::launchLevel);
    MenuUI::loadSave(false, true);

    AudioPlayer::instance().init(7);
    AudioPlayer::instance().setMusicEnabled(gWorld.soundEnabled && gWorld.musicEnabled);
    AudioPlayer::instance().playMusic("mm.mid", true);
    CombatWorld::initCallbacks();
    gWorld.onWeaponSound = onAudioWeapon;
    gWorld.onPlayerHurt = onAudioHurt;
    gWorld.onTerminalOpen = onOpenTerminal;
    gWorld.onLevelComplete = onCompleteLevel;

    InvadersMinigame::init();

    rm.loadImage("lz", logoImg_);
    if (!rm.loadImage("or_wide", titleImg_)) {
        rm.loadImage("or", titleImg_);
    }
    rm.loadImage("or_f", titleOverlayImg_);

    if (!logoImg_.empty()) {
        phase_ = AppPhase::SplashLogo;
        splashTicks_ = 12;
        MenuUI::setLoadingProgress(0, true);
    } else if (!titleImg_.empty()) {
        phase_ = AppPhase::IntroTitle;
        introScroll_ = 125;
        MenuUI::setLoadingProgress(125, true);
    } else {
        phase_ = AppPhase::Active;
        gWorld.uiScreenId = 0;
        gWorld.uiShowMenu = true;
        gWorld.menuPaused = true;
    }

    platform::log("engine: init font=%d menu=%d lz=%dx%d or=%dx%d hasSave=%d",
                  gotFont ? 1 : 0, gotMenu ? 1 : 0,
                  logoImg_.w, logoImg_.h, titleImg_.w, titleImg_.h,
                  gWorld.hasSavedGame ? 1 : 0);

    initialized_ = true;
    return true;
}

void Game::shutdown() {
    if (initialized_) {
        MenuUI::writeSave(false, true);
        AudioPlayer::instance().shutdown();
    }
    activeInstance_ = nullptr;
}

bool Game::isGameplay() const {
    return phase_ == AppPhase::Active &&
           levelLoaded_ &&
           !gWorld.uiShowMenu &&
           !gWorld.minigameActive;
}

bool Game::launchLevel(int32_t levelNum, bool keepInventory, bool restartSame) {
    if (!activeInstance_) return false;
    Game& self = *activeInstance_;

    const auto savedOwned = gWorld.weaponsOwned;
    const auto savedClip = gWorld.clipAmmo;
    const auto savedReserve = gWorld.reserveAmmo;
    const int32_t savedActiveWpn = gWorld.activeWeapon;

    MenuUI::setLoadingProgress(15, true);
    if (!LevelLoader::loadLevel(levelNum)) {
        MenuUI::setLoadingProgress(0, false);
        return false;
    }

    gWorld.currentLevel = levelNum;
    MenuUI::loadLevelSubtitles(levelNum, self.font_);

    bool hasScript = false;
    if (levelNum > 0) {
        hasScript = CutsceneEngine::loadScript(levelNum);
    } else {
        CutsceneEngine::unloadScript();
    }

    LevelMechanics::resetLevelState(levelNum);
    if (hasScript) {
        CutsceneEngine::reset();
        if (restartSame) {
            CutsceneEngine::skipCutscene();
        }
    } else {
        gWorld.cutsceneMode = false;
    }

    if (keepInventory) {
        gWorld.weaponsOwned = savedOwned;
        gWorld.clipAmmo = savedClip;
        gWorld.reserveAmmo = savedReserve;
        gWorld.activeWeapon = savedActiveWpn;
    } else {
        MenuUI::loadSave(true, false);
    }

    if (gWorld.godMode) {
        constexpr std::array<int8_t, 7> kClipCap{0, 9, 5, 30, 5, 10, 0};
        constexpr std::array<int8_t, 7> kMaxResv{0, 72, 50, 120, 30, 50, 0};
        for (size_t i = 1; i < 7; ++i) {
            gWorld.weaponsOwned[i] = 1;
            gWorld.clipAmmo[i] = kClipCap[i];
            gWorld.reserveAmmo[i] = kMaxResv[i];
        }
    }

    CombatWorld::clearProjectilesAndEffects();
    MenuUI::setLoadingProgress(100, false);

    self.levelLoaded_ = true;
    self.keyUp_ = false;
    self.keyDown_ = false;
    self.keyLeft_ = false;
    self.keyRight_ = false;
    self.keyFire_ = false;
    self.keyStrafeLeft_ = false;
    self.keyStrafeRight_ = false;
    self.keyStar_ = false;
    self.keyHash_ = false;
    self.lookX_ = 0;
    self.lookY_ = 0;
    gWorld.uiScreenId = 2;
    gWorld.uiShowMenu = false;
    gWorld.menuPaused = false;
    gWorld.squadMenuOpen = false;
    gWorld.minigameActive = false;

    platform::log("launchLevel(%d): sec=%d port=%u mesh=%d unit=%d tex=%u cam=(%d,%d,%d) camSec=%d cut=%d",
                  levelNum, gWorld.sectorCount, static_cast<unsigned>(gWorld.portals.size()),
                  gWorld.meshSegmentCount, gWorld.unitCount, static_cast<unsigned>(gWorld.loadedTexCount),
                  gWorld.camPos[0] >> 16, gWorld.camPos[1] >> 16, gWorld.camPos[2] >> 16,
                  gWorld.camSector, gWorld.cutsceneMode ? 1 : 0);
    playLevelMusicTrack(levelNum);
    return true;
}

void Game::setLookAxes(int8_t rx, int8_t ry) {
    lookX_ = rx;
    lookY_ = ry;
}

void Game::platformTouch(int32_t x, int32_t y, int32_t swipeDy) {
    if (phase_ == AppPhase::SplashLogo || phase_ == AppPhase::IntroTitle) {
        if (swipeDy == 0) {
            platformKey(-5, true);
        }
        return;
    }
    if (gWorld.uiShowMenu && !gWorld.minigameActive) {
        MenuUI::handleTouch(x, y, swipeDy, font_);
    }
}

void Game::platformKey(int code, bool down) {
    switch (code) {
        case -1: keyUp_ = down; break;
        case -2: keyDown_ = down; break;
        case -3: keyLeft_ = down; break;
        case -4: keyRight_ = down; break;
        case -5: keyFire_ = down; break;
        case 49: keyStrafeLeft_ = down; break;
        case 51: keyStrafeRight_ = down; break;
        case 42: keyStar_ = down; break;
        case 35: keyHash_ = down; break;
        case -6: keySoftLeft_ = down; break;
        case -7: keySoftRight_ = down; break;
        default: break;
    }

    if (!down) return;
    lastKeyCode_ = code;

    if (phase_ == AppPhase::SplashLogo) {
        if (code == -5 || code == -6) {
            logoImg_.px.clear();
            logoImg_.w = logoImg_.h = 0;
            if (!titleImg_.empty()) {
                phase_ = AppPhase::IntroTitle;
                introScroll_ = 125;
                MenuUI::setLoadingProgress(125, true);
            } else {
                phase_ = AppPhase::Active;
                gWorld.uiScreenId = 0;
                gWorld.uiShowMenu = true;
                gWorld.menuPaused = true;
                MenuUI::setLoadingProgress(0, false);
            }
        }
        return;
    }

    if (phase_ == AppPhase::IntroTitle) {
        if (code == -5 || code == -6 || code == -7) {
            titleImg_.px.clear();
            titleImg_.w = titleImg_.h = 0;
            titleOverlayImg_.px.clear();
            titleOverlayImg_.w = titleOverlayImg_.h = 0;
            phase_ = AppPhase::Active;
            gWorld.uiScreenId = 0;
            gWorld.uiShowMenu = true;
            gWorld.menuPaused = true;
            MenuUI::setLoadingProgress(0, false);
            MenuUI::syncScreen();
        }
        return;
    }

    if (gWorld.minigameActive) {
        if (code == -5) {
            InvadersMinigame::fireOrConfirm();
        } else if (code == -3) {
            InvadersMinigame::move(true);
        } else if (code == -4) {
            InvadersMinigame::move(false);
        } else if (code == -7 || code == -6 || code == 35) {
            gWorld.minigameActive = false;
        }
        return;
    }

    if (gWorld.uiShowMenu) {
        switch (code) {
            case -1: MenuUI::handleUp(font_); break;
            case -2: MenuUI::handleDown(font_); break;
            case -3: MenuUI::handleLeft(); break;
            case -4: MenuUI::handleRight(); break;
            case -5: MenuUI::handleConfirm(font_); break;
            case -7:
            case -6: MenuUI::handleBack(); break;
            default:
                MenuUI::handleDigitKey(code);
                break;
        }
        return;
    }

    if (!levelLoaded_) return;

    if (code == -6 || code == 35) {
        if (gWorld.squadMenuOpen) {
            gWorld.squadMenuOpen = false;
        } else {
            MenuUI::handleBack();
        }
        return;
    }

    if (code == 42) {
        gWorld.squadMenuOpen = !gWorld.squadMenuOpen;
        return;
    }

    if (code == 48) {
        if (gWorld.activeDoorTrigger != -1) {
            MenuUI::handleBack();
        } else {
            LevelMechanics::interactOrToggleVehicle();
        }
        return;
    }

    if (code == 119) {
        CombatWorld::cycleWeapon(1);
        return;
    }

    if (code == -7) {
        if (gWorld.activeDoorTrigger != -1) {
            MenuUI::handleBack();
        } else {
            gWorld.camPitch = 270;
            gWorld.camRoll = 270;
        }
        return;
    }

    if (gWorld.squadMenuOpen) {
        if (code == -1) {
            if (--gWorld.commandMode < 0) gWorld.commandMode = 2;
        } else if (code == -2) {
            if (++gWorld.commandMode >= 3) gWorld.commandMode = 0;
        } else if (code == -5) {
            gWorld.squadMenuOpen = false;
            LevelMechanics::issueSquadCommand(gWorld.commandMode);
        }
        return;
    }

    if (code == -5) {
        if (!gWorld.units.empty() && gWorld.units[0].l) {
            MenuUI::openScreen(2);
            return;
        }
        if (gWorld.cutsceneMode) {
            CutsceneEngine::skipCutscene();
        } else if (gWorld.activeDoorTrigger == -1) {
            CombatWorld::playerFire();
        } else {
            LevelMechanics::turretFire();
        }
    }
}

void Game::stepGameplay() {
    if (!levelLoaded_ || gWorld.units.empty()) return;

    PlayerUnit& player = gWorld.units[0];
    player.b[0] = 0;
    player.b[1] = 0;

    if (!gWorld.squadMenuOpen && !gWorld.uiShowMenu && !gWorld.cutsceneMode && !player.l) {
        const int32_t turnSpeed = gWorld.moveSpeedIdx + 2;
        if (keyUp_) {
            if (gWorld.activeDoorTrigger == -1) {
                LevelMechanics::moveForward();
            } else {
                LevelMechanics::pitchDown(gWorld.moveSpeedIdx);
            }
        }
        if (keyDown_) {
            if (gWorld.activeDoorTrigger == -1) {
                LevelMechanics::moveBackward();
            } else {
                LevelMechanics::pitchUp(gWorld.moveSpeedIdx);
            }
        }
        if (keyLeft_) {
            LevelMechanics::turnLeft(turnSpeed);
        }
        if (keyRight_) {
            LevelMechanics::turnRight(turnSpeed);
        }
        if (keyStrafeLeft_) {
            LevelMechanics::strafeLeft();
        }
        if (keyStrafeRight_) {
            LevelMechanics::strafeRight();
        }

        // Right analog stick controls head look (yaw + pitch) purely
        if (lookX_ != 0) {
            const int32_t maxRate = 5 + gWorld.moveSpeedIdx;
            int32_t dYaw = (static_cast<int32_t>(lookX_) * maxRate) / 100;
            if (dYaw == 0) dYaw = (lookX_ > 0) ? 1 : -1;
            if (gWorld.activeDoorTrigger == -1) {
                gWorld.camYaw = (gWorld.camYaw + dYaw + 360) % 360;
                gWorld.camYawVel = 0;
            } else if (static_cast<size_t>(gWorld.activeDoorTrigger) < gWorld.meshSegments.size()) {
                auto& q = gWorld.meshSegments[static_cast<size_t>(gWorld.activeDoorTrigger)].q;
                q = static_cast<int32_t>((q + dYaw + 360) % 360);
            }
        }
        if (lookY_ != 0) {
            const int32_t maxPitchRate = 3 + (gWorld.moveSpeedIdx >> 1);
            int32_t dPitch = (static_cast<int32_t>(lookY_) * maxPitchRate) / 100;
            if (dPitch == 0) dPitch = (lookY_ > 0) ? 1 : -1;
            const int32_t minP = (gWorld.activeDoorTrigger == -1) ? 200 : 210;
            const int32_t maxP = (gWorld.activeDoorTrigger == -1) ? 340 : 329;
            gWorld.camPitch = std::clamp<int32_t>(gWorld.camPitch + dPitch, minP, maxP);
            gWorld.camRoll = gWorld.camPitch;
            gWorld.camPitchVel = 0;
        }

        if (keyFire_) {
            if (gWorld.activeDoorTrigger == -1) {
                CombatWorld::playerFire();
            } else {
                LevelMechanics::turretFire();
            }
        }
    }

    if (LevelMechanics::checkExitReached()) {
        return;
    }

    CutsceneEngine::checkWaitCondition();
    LevelMechanics::updateProximityTriggers();
    LevelMechanics::updatePlayerLight();
    CutsceneEngine::step();

    if (gWorld.cutsceneMode) {
        if (gWorld.cutsceneBars < 8) ++gWorld.cutsceneBars;
    } else if (gWorld.cutsceneBars > 0) {
        --gWorld.cutsceneBars;
    }

    const int32_t cycleIdx = (gWorld.unitCount > 1)
                                 ? static_cast<int32_t>(1 + (frameCount_ % static_cast<uint64_t>(gWorld.unitCount - 1)))
                                 : 0;

    for (int32_t i = 0; i < gWorld.unitCount; ++i) {
        PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
        if (i > 0 && !gWorld.cutsceneMode) {
            if (u.l) {
                CombatWorld::decayCorpse(u);
            } else {
                UnitAI::updateUnit(u);
            }
        }
        if (i != 0 && !u.l && u.P) {
            CollisionPhysics::pushApart(u, 0);
            if (cycleIdx != i && cycleIdx > 0) {
                CollisionPhysics::pushApart(u, cycleIdx);
            }
        }
        CollisionPhysics::stepUnitPhysics(u);
        if (!u.l) {
            CollisionPhysics::fireHitscan(i);
        }
        if (u.P) {
            UnitAnimation::step(u);
        }
        LevelMechanics::decayUnitSpread(u);
    }

    LevelMechanics::updateLifts();
    LevelMechanics::updateWaypointsAndRespawn();
    UnitAI::updateDoorsAndTurrets();
    CollisionPhysics::clearAllForces();
    CombatWorld::tickWorld();
    LevelMechanics::updateDoorsProximity();
    LevelMechanics::updatePlayerRegen();
    LevelMechanics::updateCameraAndDeath();

    if (gWorld.multiplayerMode && gWorld.units.size() > 1) {
        struct NetSyncPkt {
            int32_t x, y, z, yaw;
            int16_t hp, sec;
        };
        NetSyncPkt tx{player.x, player.y, player.z, gWorld.camYaw, player.t, player.C};
        net::sendBytes(reinterpret_cast<const uint8_t*>(&tx), sizeof(tx));
        NetSyncPkt rx{};
        if (net::recvBytes(reinterpret_cast<uint8_t*>(&rx), sizeof(rx)) == static_cast<int>(sizeof(rx))) {
            PlayerUnit& peer = gWorld.units[1];
            peer.x = rx.x;
            peer.y = rx.y;
            peer.z = rx.z;
            peer.E = static_cast<int16_t>(rx.yaw);
            peer.t = rx.hp;
            peer.C = rx.sec;
            peer.P = (rx.hp > 0);
        }
    }
}

void Game::step77msTick() {
    if (phase_ == AppPhase::SplashLogo) {
        --splashTicks_;
        const int32_t pct = std::min<int32_t>(100, (12 - splashTicks_) * 10);
        MenuUI::setLoadingProgress(static_cast<int8_t>(pct), true);
        if (splashTicks_ <= 0) {
            logoImg_.px.clear();
            logoImg_.w = logoImg_.h = 0;
            if (!titleImg_.empty()) {
                phase_ = AppPhase::IntroTitle;
                introScroll_ = 125;
                MenuUI::setLoadingProgress(125, true);
            } else {
                phase_ = AppPhase::Active;
                gWorld.uiScreenId = 0;
                gWorld.uiShowMenu = true;
                gWorld.menuPaused = true;
                MenuUI::setLoadingProgress(0, false);
            }
        }
        return;
    }

    if (phase_ == AppPhase::IntroTitle) {
        if (introScroll_ > 102) {
            --introScroll_;
        } else {
            introBlink_ = (introBlink_ + 1) & 7;
            introScroll_ = (introBlink_ < 4) ? 100 : 101;
        }
        return;
    }

    if (gWorld.quitRequested) {
        quit = true;
        return;
    }

    if (gWorld.minigameActive) {
        if (keyLeft_) InvadersMinigame::move(true);
        if (keyRight_) InvadersMinigame::move(false);
        InvadersMinigame::tick();
    } else if (!gWorld.menuPaused && !gWorld.uiShowMenu) {
        stepGameplay();
    }
}

void Game::tick(int64_t dtUs) {
    ++frameCount_;
    stepAccumUs_ += dtUs;
    int steps = 0;
    while (stepAccumUs_ >= kJ2meTickUs && steps < 2) {
        stepAccumUs_ -= kJ2meTickUs;
        step77msTick();
        ++steps;
    }
    if (stepAccumUs_ >= kJ2meTickUs) {
        stepAccumUs_ = 0;
    }
    if (gWorld.quitRequested) {
        quit = true;
    }
}

void Game::render(Surface& s) {
    s.resetTransform();
    s.resetClip();

    if (phase_ == AppPhase::SplashLogo) {
        s.setColor(0x000000);
        s.fillRect(0, 0, s.w, s.h);
        if (!logoImg_.empty()) {
            s.drawImage(&logoImg_, (s.w - logoImg_.w) >> 1, (s.h - logoImg_.h) >> 1, 20);
        }
        const int32_t pct = std::clamp<int32_t>(MenuUI::loadingProgress(), 0, 100);
        const int32_t barX = (s.w - 180) >> 1;
        s.setColor(0x00BE3A);
        s.fillRect(barX, 302, 180, 1);
        s.setColor(0x00FF00);
        s.fillRect(barX, 300, 180 * pct / 100, 5);
        return;
    }

    if (phase_ == AppPhase::IntroTitle) {
        s.setColor(0x000000);
        s.fillRect(0, 0, s.w, s.h);
        if (!titleImg_.empty()) {
            s.drawImage(&titleImg_, (s.w - titleImg_.w) >> 1, 0, 20);
        }
        if (introScroll_ == 100) {
            const auto& pressTxt = MenuUI::getString(49);
            if (!pressTxt.empty()) {
                font_.drawString(s, pressTxt, (s.w - font_.stringWidth(pressTxt)) >> 1, (s.h - font_.lineHeight()) >> 1, 20);
            } else {
                const int32_t tw = font_.asciiWidth("PRESS CROSS");
                font_.drawAscii(s, "PRESS CROSS", (s.w - tw) >> 1, (s.h - font_.lineHeight()) >> 1, 20);
            }
        }
        if (!titleOverlayImg_.empty()) {
            const int32_t offset = (introScroll_ > 105) ? (introScroll_ - 105) : 0;
            const int32_t yPos = s.h - (titleOverlayImg_.h + 5) + offset * (titleOverlayImg_.h - 5) / 20;
            s.drawImage(&titleOverlayImg_, (s.w - titleOverlayImg_.w) >> 1, yPos, 20);
        }
        return;
    }

    if (gWorld.minigameActive) {
        s.setColor(0x000000);
        s.fillRect(0, 0, s.w, s.h);
        s.translate((s.w - 240) >> 1, 0);
        InvadersMinigame::render(s, font_, MenuUI::getString(10));
        s.resetTransform();
        return;
    }

    if (gWorld.uiShowMenu) {
        MenuUI::renderMenu(s, font_);
        return;
    }

    if (levelLoaded_) {
        SceneRenderer3D::renderScene(s);
        MenuUI::renderGameHud(s, font_);
    } else {
        MenuUI::renderMenu(s, font_);
    }
}

}  // namespace c3d
