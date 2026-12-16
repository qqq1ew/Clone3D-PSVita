// level_mechanics.cpp - Port of Net Lizard `f.java` level triggers, progression, doors, lifts, and camera control.
#include "level_mechanics.h"

#include "collision_physics.h"
#include "combat_world.h"
#include "unit_ai.h"
#include "world_state.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace c3d {

namespace {

// Level 11 lift console coordinates (f.ak, 48 shorts = 16 triplets)
constexpr std::array<int16_t, 48> kLevel11LiftCoords{
    3290, -1650, 135, 1050, 4790, 3430, 1050, -1190, 4642, 1050, 2390, 5857,
    3590, 300, 7049, 750, 2690, 9142, -750, 2690, 9142, -2690, 750, 9142,
    -750, -2690, 9125, 1050, -2955, 9137, 2840, -1200, 9149, 750, 2690, 10055,
    -750, 2690, 10055, -2690, 750, 10055, -750, -2690, 10038, 1050, -2955, 10050
};

constexpr std::array<int8_t, 7> kWeaponSpreadAdd{0, 7, 11, 4, 6, 7, 0};

int8_t findNearbyTerminal(const PlayerUnit& player) {
    int8_t bestIdx = -1;
    int32_t bestDist = 700;
    for (int32_t i = 0; i < gWorld.meshSegmentCount && static_cast<size_t>(i) < gWorld.meshSegments.size(); ++i) {
        const MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(i)];
        if (seg.t != 12) continue;
        const int32_t dxy = std::abs((seg.m - player.x) >> 16) + std::abs((seg.n - player.y) >> 16);
        const int32_t dz = std::abs((seg.o - player.z) >> 16);
        if (dxy < 450 && dz < 280 && (dxy + dz) < bestDist) {
            bestDist = dxy + dz;
            bestIdx = static_cast<int8_t>(i);
        }
    }
    return bestIdx;
}

void updateTurretCamera() {
    if (gWorld.activeDoorTrigger < 0 ||
        static_cast<size_t>(gWorld.activeDoorTrigger) >= gWorld.meshSegments.size()) {
        gWorld.activeDoorTrigger = -1;
        return;
    }
    MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(gWorld.activeDoorTrigger)];
    gWorld.camPos[0] = seg.m;
    gWorld.camPos[1] = seg.n;
    gWorld.camPos[2] = seg.o;
    CollisionPhysics::updateCameraSector();

    auto dampVel = [](int32_t& vel, bool active) {
        if (vel > 0) {
            if (active) --vel;
            else {
                vel -= 8;
                if (vel < 0) vel = 0;
            }
        } else if (vel < 0) {
            if (active) ++vel;
            else {
                vel += 8;
                if (vel > 0) vel = 0;
            }
        }
    };
    dampVel(gWorld.camYawVel, gWorld.camTurning);
    dampVel(gWorld.camPitchVel, gWorld.camPitching);

    if (!gWorld.cutsceneMode) {
        seg.q += gWorld.camYawVel;
        gWorld.camPitch += gWorld.camPitchVel;
    }
    while (seg.q < 0) seg.q += 360;
    while (seg.q >= 360) seg.q -= 360;
    if (gWorld.camPitch > 329) gWorld.camPitch = 329;
    if (gWorld.camPitch < 210) gWorld.camPitch = 210;
    gWorld.camTurning = false;
    gWorld.camPitching = false;
    gWorld.camYaw = seg.q;
}

void updateDeathCamera(PlayerUnit& player) {
    player.R = true;
    player.Q = static_cast<int8_t>(gWorld.activeWeapon);
    player.E = static_cast<int16_t>(gWorld.camYaw);
    player.D = static_cast<int16_t>(gWorld.camPitch);

    if (std::abs(gWorld.deathCamDist) >= 500 || std::abs(gWorld.deathCamDist) <= 200) {
        gWorld.deathCamDir = -gWorld.deathCamDir;
    }
    gWorld.deathCamDist = static_cast<int16_t>(gWorld.deathCamDist + gWorld.deathCamDir * 10);

    const int32_t yaw = gWorld.camYaw % 360;
    if (player.h == 20) {
        gWorld.camPos[0] = player.x - player.F[0] * 160 + CollisionPhysics::cos360[yaw] * gWorld.deathCamDist;
        gWorld.camPos[1] = player.y - player.F[1] * 160 + CollisionPhysics::sin360[yaw] * gWorld.deathCamDist;
        gWorld.camPos[2] = player.z + 0x460000;
    } else {
        gWorld.camPos[0] = player.x + player.F[0] * 200 + CollisionPhysics::cos360[yaw] * gWorld.deathCamDist;
        gWorld.camPos[1] = player.y + player.F[1] * 200 + CollisionPhysics::sin360[yaw] * gWorld.deathCamDist;
        gWorld.camPos[2] = player.z + 0x460000;
    }

    const int32_t savedX = player.x;
    const int32_t savedY = player.y;
    const int32_t savedZ = player.z - CollisionPhysics::radiiFixed[0];
    player.x = gWorld.camPos[0];
    player.y = gWorld.camPos[1];
    player.z = gWorld.camPos[2];
    CollisionPhysics::pushOutOfSector(player, 20);
    player.x = savedX;
    player.y = savedY;
    player.z = savedZ + CollisionPhysics::radiiFixed[0];

    gWorld.camPitch = player.D;
    CollisionPhysics::pushPointOutOfSector(gWorld.camPos.data(), gWorld.camSector);
    CollisionPhysics::updateCameraSector();
    gWorld.camYaw = (gWorld.camYaw + 4) % 360;
}

bool tryRespawnUnit() {
    if (gWorld.cutsceneMode || gWorld.unitCount <= 1 || gWorld.units.empty() || gWorld.switchIds.empty()) {
        return false;
    }
    int32_t limit = gWorld.unitCount;
    if (gWorld.multiplayerMode) {
        --limit;
    }
    if (limit <= 1) return false;

    PlayerUnit* best = &gWorld.units[static_cast<size_t>(limit - 1)];
    for (int32_t i = 1; i < limit; ++i) {
        PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
        if (u.O < 3 && u.l && u.t < best->t) {
            best = &u;
        }
    }
    if (!best->l || best->t >= -100) return false;

    int32_t wpIdx = (best->M < 3) ? gWorld.respawnWaypointA : gWorld.respawnWaypointB;
    if (wpIdx < 0 || static_cast<size_t>(wpIdx) >= gWorld.switchIds.size()) return false;

    const int16_t sectorIdx = static_cast<int16_t>(static_cast<uint8_t>(gWorld.switchIds[static_cast<size_t>(wpIdx)]));
    if (sectorIdx < 0 || static_cast<size_t>(sectorIdx) >= gWorld.sectors.size()) return false;

    const SceneObject& sec = gWorld.sectors[static_cast<size_t>(sectorIdx)];
    const int16_t oldSec = best->C;
    const int32_t oldX = best->x;
    const int32_t oldY = best->y;
    const int32_t oldZ = best->z;

    best->C = sectorIdx;
    best->x = sec.i + CollisionPhysics::randomInt(sec.f - sec.i);
    best->y = sec.j + CollisionPhysics::randomInt(sec.g - sec.j);
    best->z = sec.k + CollisionPhysics::randomInt(sec.h - sec.k);
    CollisionPhysics::stepUnitPhysics(*best);

    const PlayerUnit& player = gWorld.units[0];
    const int32_t manhattan = std::abs((best->x - player.x) >> 16) + std::abs((best->y - player.y) >> 16);
    if (manhattan < 700 || (UnitAI::hasLineOfSight(*best, player) && !UnitAI::isFacingTarget(player, *best))) {
        best->C = oldSec;
        best->x = oldX;
        best->y = oldY;
        best->z = oldZ;
        return false;
    }

    CombatWorld::resetUnit(*best);
    if (best->M < 3) {
        const int8_t savedCmd = gWorld.commandMode;
        gWorld.commandMode = 1;
        LevelMechanics::issueSquadCommand(1);
        gWorld.commandMode = savedCmd;
    }
    return true;
}

}  // namespace

void LevelMechanics::resetLevelState(int32_t levelNum) {
    (void)levelNum;
    gWorld.currentLevelScore = 0;
    gWorld.lastPressedButton = 0;
    gWorld.squadCommandFlag = 5;
    gWorld.activeDoorTrigger = -1;
    gWorld.activeButtonTrigger = 0;
    gWorld.respawnWaypointA = 0;
    gWorld.respawnWaypointB = 1;
    gWorld.playerVehicleTicks = 0;
    gWorld.cutsceneBars = 0;
    gWorld.unlockedLevel = gWorld.unlockedLevel > 0 ? gWorld.unlockedLevel : 1;
    gWorld.playerScore = 0;
    gWorld.autoAimDisabled = false;
    gWorld.effectCount = 0;
    gWorld.projectileCount = 0;
    gWorld.tempVec = {0, 0, 0};
    gWorld.weaponFlashFrame = 0;
    gWorld.screenTint = 255;
    gWorld.levelKills = 0;
    gWorld.regenCounter = 0;
    gWorld.respawnTimer = 0;
    gWorld.levelExitRequested = false;
    gWorld.openedTerminalId = -1;
}

bool LevelMechanics::isUnitNearSector(const SceneObject& sec) {
    if (gWorld.cutsceneMode) return false;
    const int32_t cx = (sec.i + sec.f) >> 1;
    const int32_t cy = (sec.j + sec.g) >> 1;
    for (int32_t i = 0; i < gWorld.unitCount; ++i) {
        const PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
        if (u.l) continue;
        const int32_t dx = (cx - u.x) >> 16;
        const int32_t dy = (cy - u.y) >> 16;
        if (dx * dx + dy * dy < 202500) {
            return true;
        }
    }
    return false;
}

void LevelMechanics::updateDoorsProximity() {
    for (int32_t i = 0; i < gWorld.sectorCount; ++i) {
        const SceneObject& sec = gWorld.sectors[static_cast<size_t>(i)];
        if (sec.e - sec.q != 2) continue;
        if (static_cast<size_t>(i) < gWorld.sectorFlags.size() && gWorld.sectorFlags[static_cast<size_t>(i)] == 10) {
            continue;
        }
        if (sec.q < 0 || static_cast<size_t>(sec.q + 1) >= gWorld.meshSegments.size()) continue;

        MeshSegment* left = nullptr;
        MeshSegment* right = nullptr;
        MeshSegment& first = gWorld.meshSegments[static_cast<size_t>(sec.q)];
        MeshSegment& second = gWorld.meshSegments[static_cast<size_t>(sec.q + 1)];

        if (first.t > 2 && first.t < 7) {
            if (first.t == 3 || first.t == 5) {
                left = &first;
                right = &second;
            } else {
                left = &second;
                right = &first;
            }
        } else if (first.t > 33 && first.t < 38) {
            if (first.t == 34 || first.t == 37) {
                left = &first;
                right = &second;
            } else {
                left = &second;
                right = &first;
            }
        } else {
            continue;
        }

        const bool isYAxis = (right->t == 34 || right->t == 35);
        const bool isXAxis = !isYAxis && (right->t > 10);
        const int32_t cap = (static_cast<size_t>(i) < gWorld.sectorFloorCaps.size())
                                ? gWorld.sectorFloorCaps[static_cast<size_t>(i)]
                                : 0;
        const int32_t span = (isYAxis || isXAxis) ? 2 : 1;

        int32_t pos = isYAxis ? right->n : (isXAxis ? right->m : right->o);
        const bool open = isUnitNearSector(sec);

        int32_t lo = 0;
        int32_t hi = 0;
        if (open) {
            pos -= 0x140000;
            if ((pos >> 16) < cap - span * 300) {
                pos = (cap << 16) - span * 19660800;
            }
        } else {
            pos += 0x140000;
            if ((pos >> 16) > cap - span * 150) {
                pos = (cap << 16) - span * 0x960000;
            }
        }
        lo = pos;
        hi = pos + span * 0x960000;

        if (isYAxis) {
            right->j = lo; right->g = hi; right->n = pos;
            pos = left->n;
        } else if (isXAxis) {
            right->i = lo; right->f = hi; right->m = pos;
            pos = left->m;
        } else {
            right->k = lo; right->h = hi; right->o = pos;
            pos = left->o;
        }

        if (static_cast<size_t>(i) < gWorld.sectorFlags.size() && gWorld.sectorFlags[static_cast<size_t>(i)] >= 0) {
            gWorld.sectorFlags[static_cast<size_t>(i)] = 0;
        }

        if (open) {
            pos += 0x140000;
            if ((pos >> 16) > cap) {
                pos = cap << 16;
            }
        } else {
            pos -= 0x140000;
            if ((pos >> 16) < cap - span * 150) {
                pos = (cap << 16) - span * 0x960000;
                if (static_cast<size_t>(i) < gWorld.sectorFlags.size() && gWorld.sectorFlags[static_cast<size_t>(i)] >= 0) {
                    gWorld.sectorFlags[static_cast<size_t>(i)] = 1;
                }
            }
        }
        lo = pos;
        hi = pos + span * 0x960000;

        if (isYAxis) {
            left->j = lo; left->g = hi; left->n = pos;
        } else if (isXAxis) {
            left->i = lo; left->f = hi; left->m = pos;
        } else {
            left->k = lo; left->h = hi; left->o = pos;
        }
    }
}

void LevelMechanics::updateLifts() {
    if (gWorld.liftTable.empty() || gWorld.units.empty()) return;
    const PlayerUnit& p = gWorld.multiplayerMode
                              ? gWorld.units[static_cast<size_t>(gWorld.unitCount - 1)]
                              : gWorld.units[0];

    for (size_t i = 0; i + 2 < gWorld.liftTable.size(); i += 3) {
        if (gWorld.liftTable[i + 2] == 0) continue;
        const int16_t segIdx = gWorld.liftTable[i];
        if (segIdx < 0 || static_cast<size_t>(segIdx) >= gWorld.meshSegments.size()) continue;
        MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(segIdx)];

        if (seg.m - seg.f < p.x && seg.m + seg.f > p.x &&
            seg.n - seg.f < p.y && seg.n + seg.f > p.y &&
            std::abs(p.z - seg.o) <= 0x1900000) {
            if (gWorld.liftTable[i + 2] < 0) {
                seg.o -= 655360;
                if (CollisionPhysics::updateMeshSector(seg) == 2) {
                    if (seg.r >= 0 && static_cast<size_t>(seg.r) < gWorld.sectors.size()) {
                        seg.o = gWorld.sectors[static_cast<size_t>(seg.r)].k;
                    }
                    gWorld.liftTable[i + 2] = 0;
                    gWorld.liftTable[i + 1] = 0;
                }
            } else if (gWorld.liftTable[i + 1] < 2) {
                seg.o += 655360;
                if (CollisionPhysics::updateMeshSector(seg) == 1) {
                    ++gWorld.liftTable[i + 1];
                    if (gWorld.liftTable[i + 1] >= 2) {
                        gWorld.liftTable[i + 1] = 2;
                        if (seg.r >= 0 && static_cast<size_t>(seg.r) < gWorld.sectors.size()) {
                            seg.o = gWorld.sectors[static_cast<size_t>(seg.r)].k;
                        }
                    }
                }
            }
        }
    }
}

void LevelMechanics::updatePlayerLight() {
    if (gWorld.units.empty()) return;
    PlayerUnit& player = gWorld.units[0];
    if (gWorld.dynamicLightOn) {
        player.u = 255;
        return;
    }

    const int32_t px = player.x >> 16;
    const int32_t py = player.y >> 16;
    const int32_t pz = player.z >> 16;
    const size_t total = static_cast<size_t>(gWorld.waypointCount * 3);
    player.u = 0;

    for (size_t i = 0; i + 2 < total && i + 2 < gWorld.waypointCoords.size(); i += 3) {
        const int32_t dx = px - gWorld.waypointCoords[i];
        const int32_t dy = py - gWorld.waypointCoords[i + 1];
        const int32_t dz = pz - gWorld.waypointCoords[i + 2];
        int32_t att = static_cast<int32_t>((65536LL * static_cast<int64_t>(dx * dx + dy * dy + dz * dz)) >> 30);
        if (att > 255) att = 255;
        player.u = static_cast<int16_t>(player.u + (255 - att));
        if (player.u > 255) {
            player.u = 255;
            break;
        }
        if (player.u < 20) {
            player.u = 30;
        }
    }
    if (player.u < 0) player.u = 0;

    if (gWorld.currentLevel == 4 && gWorld.meshSegments.size() > 13) {
        auto addLamp = [&](const MeshSegment& seg, int32_t floorMin) {
            const int32_t dx = px - (seg.m >> 16);
            const int32_t dy = py - (seg.n >> 16);
            int32_t att = static_cast<int32_t>((65536LL * static_cast<int64_t>(dx * dx + dy * dy)) >> 28);
            if (att > 255) att = 255;
            player.u = static_cast<int16_t>(player.u + (255 - att));
            if (player.u > 255) player.u = 255;
            if (player.u < 20) player.u = static_cast<int16_t>(floorMin);
        };
        addLamp(gWorld.meshSegments[0], 20);
        addLamp(gWorld.meshSegments[13], 30);
    }
}

void LevelMechanics::updateProximityTriggers() {
    if ((gWorld.multiplayerMode && !gWorld.isNetHost) || gWorld.units.empty()) return;
    PlayerUnit& p = gWorld.units[0];
    gWorld.activeButtonTrigger = 0;
    if (!gWorld.uiShowMenu) {
        gWorld.nearTerminalId = findNearbyTerminal(p);
    }

    auto secFlag = [](size_t idx) -> int8_t {
        return idx < gWorld.sectorFlags.size() ? gWorld.sectorFlags[idx] : 0;
    };
    auto liftVal = [](size_t idx) -> int16_t {
        return idx < gWorld.liftTable.size() ? gWorld.liftTable[idx] : 1;
    };

    switch (gWorld.currentLevel) {
        case 2:
            if (secFlag(9) == 10) {
                if (p.C == 8 && p.x < 304742400) p.x = 304742400;
                if (std::abs(p.x - 284819456) + std::abs(p.y - 110755840) < 19660800) gWorld.activeButtonTrigger = 9;
            }
            if (secFlag(32) == 10) {
                if (p.C == 31 && p.x < -285081600) p.x = -285081600;
                if (std::abs(p.x + 281280512) + std::abs(p.y - 0xE060000) < 19660800) gWorld.activeButtonTrigger = 32;
            }
            break;
        case 3:
            if (liftVal(2) == 0) {
                if (std::abs(p.x + 274595840) + std::abs(p.y - 0x7080000) < 19660800) gWorld.activeButtonTrigger = 1;
                break;
            }
            if (secFlag(39) == 10) {
                if (p.x > 0x640000) p.x = 0x640000;
                if (std::abs(p.x + 274595840) + std::abs(p.y + 0x980000) < 19660800) gWorld.activeButtonTrigger = 39;
            }
            break;
        case 4:
            if (secFlag(15) == 10) {
                if (p.C == 13 && p.y > -134348800) p.y = -134348800;
                if (std::abs(p.x - 88473600) + std::abs(p.y - 38666240) < 19660800) gWorld.activeButtonTrigger = 15;
            }
            if (secFlag(30) == 10) {
                if (p.C == 29 && p.y < 108134400) p.y = 108134400;
                if (std::abs(p.x) + std::abs(p.y - 108134400) < 19660800) gWorld.activeButtonTrigger = 30;
                break;
            }
            if (liftVal(2) == 0 && std::abs(p.x - 0x430000) + std::abs(p.y - 655360) < 19660800) {
                gWorld.activeButtonTrigger = -1;
            }
            break;
        case 5:
            if (secFlag(18) == 10) {
                if ((p.C == 13 || p.C == 23) && p.x > 68812800) p.x = 68812800;
                if (std::abs(p.x + 0xFA0000) + std::abs(p.y - 59441152) + std::abs(p.z - 0x2CC0000) < 19660800) {
                    gWorld.activeButtonTrigger = 18;
                }
            }
            break;
        case 6:
            if (liftVal(2) == 0 && std::abs(p.x - 0x4B00000) + std::abs(p.y - 274595840) + std::abs(p.z - 65536000) < 19660800) {
                gWorld.activeButtonTrigger = -1;
            }
            break;
        case 8:
            if (liftVal(2) == 0 && std::abs(p.x - 39321600) + std::abs(p.y + 472514560) < 19660800) {
                gWorld.activeButtonTrigger = -1;
            }
            break;
        case 9:
            if (liftVal(2) == 0 && std::abs(p.x - 77987840) + std::abs(p.y + 373555200) < 19660800) {
                gWorld.activeButtonTrigger = -1;
            }
            if (secFlag(44) == 10) {
                if (p.C == 45 && p.y < -522649600) p.y = -522649600;
                if (std::abs(p.x + 0x8D0000) + std::abs(p.y + 530186240) < 19660800) gWorld.activeButtonTrigger = 44;
            }
            if (gWorld.levelSubMode != 0 &&
                std::abs(p.x + 29818880) + std::abs(p.y + 294256640) < 19660800) {
                gWorld.activeButtonTrigger = 100;
            }
            break;
        case 10:
            if (liftVal(2) == 0 && std::abs(p.x) + std::abs(p.y - 77660160) < 19660800) gWorld.activeButtonTrigger = -1;
            if (liftVal(5) == 0 && std::abs(p.x - 176291840) + std::abs(p.y + 265420800) < 19660800) gWorld.activeButtonTrigger = -2;
            if (liftVal(8) == 0 && std::abs(p.x + 176291840) + std::abs(p.y + 265420800) < 19660800) gWorld.activeButtonTrigger = -3;
            if (secFlag(42) == 10) {
                if (p.C == 41 && p.x < -104857600) p.x = -104857600;
                if (std::abs(p.x + 28835840) + std::abs(p.y - 933888000) < 19660800) gWorld.activeButtonTrigger = 42;
            }
            if (secFlag(45) == 10) {
                if (p.C == 41 && p.y > 792985600) p.y = 792985600;
                if (std::abs(p.x - 206438400) + std::abs(p.y - 737280000) < 19660800) gWorld.activeButtonTrigger = 45;
            }
            break;
        case 11: {
            for (int32_t i = 0; i < 11; ++i) {
                const int16_t lv = liftVal(static_cast<size_t>(2 + i * 3));
                if ((lv == 0 || lv == -1) &&
                    std::abs(p.x - (static_cast<int32_t>(kLevel11LiftCoords[static_cast<size_t>(i * 3)]) << 16)) +
                        std::abs(p.y - (static_cast<int32_t>(kLevel11LiftCoords[static_cast<size_t>(i * 3 + 1)]) << 16)) +
                        std::abs(p.z - (static_cast<int32_t>(kLevel11LiftCoords[static_cast<size_t>(i * 3 + 2)]) << 16)) < 19660800) {
                    gWorld.activeButtonTrigger = static_cast<int8_t>(-(i + 1));
                }
            }
            if (gWorld.activeButtonTrigger == 0) {
                for (int32_t i = 5; i < 10; ++i) {
                    const int16_t lv = liftVal(static_cast<size_t>(2 + i * 3));
                    if ((lv == 0 || lv == 1) &&
                        std::abs(p.x - (static_cast<int32_t>(kLevel11LiftCoords[static_cast<size_t>(i * 3 + 15)]) << 16)) +
                            std::abs(p.y - (static_cast<int32_t>(kLevel11LiftCoords[static_cast<size_t>(i * 3 + 16)]) << 16)) +
                            std::abs(p.z - (static_cast<int32_t>(kLevel11LiftCoords[static_cast<size_t>(i * 3 + 17)]) << 16)) < 19660800) {
                        gWorld.activeButtonTrigger = static_cast<int8_t>(i);
                    }
                }
            }
            if (secFlag(65) == 10 && p.C == 39 && p.x > 128450560) {
                p.x = 128450560;
            }
            if ((gWorld.levelSubMode & 1) == 0 &&
                std::abs(p.x - 30277632) + std::abs(p.y + 0x11C0000) + std::abs(p.z - 660471808) < 19660800) {
                gWorld.activeButtonTrigger = 64;
            }
            if ((gWorld.levelSubMode & 2) == 0 &&
                std::abs(p.x + 29294592) + std::abs(p.y + 39714816) + std::abs(p.z - 660471808) < 19660800) {
                gWorld.activeButtonTrigger = 65;
            }
            break;
        }
        default:
            break;
    }
}

void LevelMechanics::activateButton() {
    auto setSec = [](int32_t idx, int8_t val) {
        if (idx >= 0 && static_cast<size_t>(idx) < gWorld.sectorFlags.size()) {
            gWorld.sectorFlags[static_cast<size_t>(idx)] = val;
        }
    };
    auto setLift = [](size_t idx, int16_t val) {
        if (idx < gWorld.liftTable.size()) {
            gWorld.liftTable[idx] = val;
        }
    };

    const int8_t btn = gWorld.activeButtonTrigger;
    switch (gWorld.currentLevel) {
        case 2:
            setSec(btn, 0);
            break;
        case 3:
            if (gWorld.liftTable.size() > 2 && gWorld.liftTable[2] == 0) {
                setLift(2, 1);
            } else {
                setSec(btn, 0);
            }
            break;
        case 4:
            if (btn == -1) setLift(2, 1);
            else setSec(btn, 0);
            break;
        case 5:
            if (btn == 18) {
                setSec(18, 0);
                setSec(21, 0);
            }
            break;
        case 6:
        case 8:
            if (btn == -1) setLift(2, 1);
            break;
        case 9:
            if (btn == 100) {
                gWorld.levelSubMode = 0;
            } else if (btn < 0) {
                setLift(2, static_cast<int16_t>(std::abs(btn)));
            } else {
                setSec(btn, 0);
            }
            break;
        case 10:
            if (btn < 0) {
                const int32_t idx = std::abs(btn) - 1;
                gWorld.activeButtonTrigger = static_cast<int8_t>(idx);
                setLift(static_cast<size_t>(idx * 3 + 2), 1);
            } else {
                setSec(btn, 0);
            }
            break;
        case 11:
            if (btn > 50) {
                if (btn == 64) gWorld.levelSubMode = static_cast<int8_t>(gWorld.levelSubMode | 1);
                if (btn == 65) gWorld.levelSubMode = static_cast<int8_t>(gWorld.levelSubMode | 2);
                if (gWorld.levelSubMode == 3) setSec(65, 0);
            } else if (btn < 0) {
                const int32_t idx = std::abs(btn) - 1;
                gWorld.activeButtonTrigger = static_cast<int8_t>(idx);
                if (static_cast<size_t>(idx * 3 + 1) < gWorld.liftTable.size() &&
                    gWorld.liftTable[static_cast<size_t>(idx * 3 + 1)] != 0) {
                    setLift(static_cast<size_t>(idx * 3 + 1), 0);
                }
                setLift(static_cast<size_t>(idx * 3 + 2), 1);
            } else {
                const int32_t idx = btn - 1;
                gWorld.activeButtonTrigger = static_cast<int8_t>(idx);
                setLift(static_cast<size_t>(idx * 3 + 2), -1);
            }
            break;
        default:
            break;
    }
    gWorld.lastPressedButton = gWorld.activeButtonTrigger;
}

void LevelMechanics::updateWaypointsAndRespawn() {
    if (!gWorld.multiplayerMode || gWorld.isNetHost) {
        if (!gWorld.units.empty() && gWorld.respawnWaypointB >= 0 &&
            static_cast<size_t>(gWorld.respawnWaypointB) < gWorld.switchIds.size()) {
            if (gWorld.units[0].C == static_cast<int16_t>(static_cast<uint8_t>(gWorld.switchIds[static_cast<size_t>(gWorld.respawnWaypointB)]))) {
                ++gWorld.respawnWaypointA;
                ++gWorld.respawnWaypointB;
            }
        }
        if (gWorld.respawnTimer <= 0) {
            if (static_cast<size_t>(gWorld.respawnWaypointB) < gWorld.switchIds.size() && tryRespawnUnit()) {
                gWorld.respawnTimer = 100;
            }
        } else {
            --gWorld.respawnTimer;
        }
    }
}

void LevelMechanics::updateTerminalsProximity() {
    if ((gWorld.multiplayerMode && !gWorld.isNetHost) || gWorld.units.empty()) return;
    const int8_t bestIdx = findNearbyTerminal(gWorld.units[0]);
    if (bestIdx >= 0) {
        gWorld.nearTerminalId = bestIdx;
        gWorld.openedTerminalId = bestIdx;
        if (gWorld.onTerminalOpen) {
            gWorld.onTerminalOpen(gWorld.nearTerminalId);
        }
    }
}

void LevelMechanics::updatePlayerRegen() {
    if (gWorld.units.empty() || gWorld.units[0].l) return;
    gWorld.regenCounter = static_cast<int16_t>(gWorld.regenCounter + 2);
    if (gWorld.regenCounter >= 17) {
        gWorld.regenCounter = 0;
        if (gWorld.units[0].t < 100) {
            ++gWorld.units[0].t;
        }
        if (gWorld.units[0].t > 100) {
            gWorld.units[0].t = 100;
        }
    }
}

bool LevelMechanics::completeLevel() {
    if (gWorld.currentLevel >= 12) {
        gWorld.gameWon = true;
        gWorld.levelExitRequested = true;
        if (gWorld.onLevelComplete) gWorld.onLevelComplete();
        return true;
    }
    if (gWorld.currentLevel >= 1 && static_cast<size_t>(gWorld.currentLevel - 1) < gWorld.levelScores.size()) {
        gWorld.levelScores[static_cast<size_t>(gWorld.currentLevel - 1)] = gWorld.currentLevelScore;
    }
    ++gWorld.currentLevel;
    if (gWorld.currentLevel == 6 || gWorld.currentLevel == 7) {
        gWorld.currentLevel = 8;
    }
    if (gWorld.unlockedLevel < gWorld.currentLevel) {
        gWorld.unlockedLevel = gWorld.currentLevel;
    }
    gWorld.levelExitRequested = true;
    if (gWorld.onLevelComplete) gWorld.onLevelComplete();
    return false;
}

bool LevelMechanics::checkExitReached() {
    if (gWorld.levelPaletteTexIds.empty()) return false;
    if (gWorld.camSector != static_cast<int32_t>(gWorld.levelPaletteTexIds[0])) {
        return false;
    }
    if (gWorld.currentLevel == 6) {
        if (std::abs(-345178112 - gWorld.camPos[0]) + std::abs(-1060110336 - gWorld.camPos[1]) < 32768000) {
            completeLevel();
        }
        return false;
    }
    if (gWorld.currentLevel == 7) {
        if (std::abs(-967966720 - gWorld.camPos[0]) + std::abs(-452198400 - gWorld.camPos[1]) < 32768000) {
            completeLevel();
        }
        return false;
    }
    if (!gWorld.multiplayerMode) {
        return completeLevel();
    }
    gWorld.squadCommandFlag = 2;
    return false;
}

void LevelMechanics::updatePlayerBob() {
    if (gWorld.isWalking) {
        gWorld.weaponKick = static_cast<int8_t>(gWorld.weaponKick + gWorld.weaponBobDir);
        if (gWorld.weaponKick >= 16 || gWorld.weaponKick <= 0) {
            gWorld.weaponBobDir = static_cast<int8_t>(-gWorld.weaponBobDir);
            gWorld.weaponKick = static_cast<int8_t>(gWorld.weaponKick + (gWorld.weaponBobDir << 1));
        }
        gWorld.isWalking = false;
    } else {
        if (gWorld.weaponBobDir < 0) {
            gWorld.weaponBobDir = static_cast<int8_t>(-gWorld.weaponBobDir);
        }
        if (gWorld.weaponKick > 0) {
            gWorld.weaponKick = static_cast<int8_t>(gWorld.weaponKick - gWorld.weaponBobDir);
        }
        if (gWorld.weaponKick < 0) {
            gWorld.weaponKick = 0;
        }
    }
    gWorld.camPos[2] += (static_cast<int32_t>(gWorld.weaponKick) << 16);
}

bool LevelMechanics::updateAutoAimPitch() {
    if (gWorld.autoAimDisabled || gWorld.units.empty()) return true;
    int32_t bestDist = 0;
    int8_t bestDir = 0;
    bool found = false;
    const PlayerUnit& player = gWorld.units[0];

    for (int32_t i = 1; i < gWorld.unitCount; ++i) {
        const PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
        const int8_t vis = static_cast<size_t>(i) < gWorld.unitStates.size() ? gWorld.unitStates[static_cast<size_t>(i)] : 0;
        if (!u.l && vis > 0 && u.M > 2) {
            const int32_t dist = std::abs(u.x - player.x) + std::abs(u.y - player.y) + std::abs(u.z - player.z);
            if (!found || dist < bestDist) {
                bestDist = dist;
                bestDir = vis;
                found = true;
            }
        }
        if (static_cast<size_t>(i) < gWorld.unitStates.size()) {
            gWorld.unitStates[static_cast<size_t>(i)] = 0;
        }
    }
    if (bestDir == 1) ++gWorld.camPitch;
    if (bestDir == 2) --gWorld.camPitch;
    return found;
}

void LevelMechanics::updateCameraAndDeath() {
    if (gWorld.units.empty()) return;
    if (gWorld.activeDoorTrigger != -1) {
        updateTurretCamera();
        return;
    }

    PlayerUnit* active = &gWorld.units[0];
    if (active->n >= 0 && static_cast<size_t>(active->n) < gWorld.units.size()) {
        active = &gWorld.units[static_cast<size_t>(active->n)];
        gWorld.units[0].x = active->x;
        gWorld.units[0].y = active->y;
        gWorld.units[0].z = active->z;
        gWorld.units[0].C = active->C;
    }

    if (!gWorld.cutsceneMode) {
        if (!active->l) {
            gWorld.camSector = active->C;
            gWorld.camPos[0] = active->x;
            gWorld.camPos[1] = active->y;
            gWorld.camPos[2] = active->z + 0x460000;
            active->R = true;
            active->Q = static_cast<int8_t>(gWorld.activeWeapon);
            const int32_t yaw = ((gWorld.camYaw % 360) + 360) % 360;
            active->F[0] = -CollisionPhysics::sin360[static_cast<size_t>(yaw)];
            active->F[1] = -CollisionPhysics::cos360[static_cast<size_t>(yaw)];
            active->E = static_cast<int16_t>(yaw);
            active->D = static_cast<int16_t>(gWorld.camPitch);
        } else {
            updateDeathCamera(*active);
        }

        updatePlayerBob();
        const bool aimActive = updateAutoAimPitch();
        if (!gWorld.autoPitchCenter || !aimActive) {
            if (gWorld.camPitch < gWorld.camRoll) {
                gWorld.camPitch += 2;
                if (gWorld.camPitch > gWorld.camRoll) gWorld.camPitch = gWorld.camRoll;
            } else if (gWorld.camPitch > gWorld.camRoll) {
                gWorld.camPitch -= 2;
                if (gWorld.camPitch < gWorld.camRoll) gWorld.camPitch = gWorld.camRoll;
            }
        }
    }

    auto dampVel = [](int32_t& vel, bool activeTurn) {
        if (vel > 0) {
            if (activeTurn) --vel;
            else {
                vel -= 8;
                if (vel < 0) vel = 0;
            }
        } else if (vel < 0) {
            if (activeTurn) ++vel;
            else {
                vel += 8;
                if (vel > 0) vel = 0;
            }
        }
    };
    dampVel(gWorld.camYawVel, gWorld.camTurning);
    dampVel(gWorld.camPitchVel, gWorld.camPitching);

    if (!gWorld.cutsceneMode) {
        gWorld.camYaw += gWorld.camYawVel;
        gWorld.camPitch += gWorld.camPitchVel;
    }
    while (gWorld.camYaw < 0) gWorld.camYaw += 360;
    while (gWorld.camYaw >= 360) gWorld.camYaw -= 360;
    if (gWorld.camPitch > 359) gWorld.camPitch = 359;
    if (gWorld.camPitch < 180) gWorld.camPitch = 180;
    gWorld.camTurning = false;
    gWorld.camPitching = false;
}

void LevelMechanics::decayUnitSpread(PlayerUnit& unit) {
    if (unit.A > 0) --unit.A;
}

void LevelMechanics::addUnitSpread(PlayerUnit& unit) {
    const int32_t wpn = (unit.n == -1) ? (unit.O == 0 ? gWorld.activeWeapon : unit.Q) : 3;
    const size_t idx = (wpn >= 0 && wpn < 7) ? static_cast<size_t>(wpn) : 0;
    const int32_t next = static_cast<int32_t>(unit.A) + kWeaponSpreadAdd[idx];
    unit.A = static_cast<int8_t>(next > 15 ? 15 : next);
}

void LevelMechanics::issueSquadCommand(int8_t commandMode) {
    if (gWorld.units.empty()) return;
    gWorld.commandMode = commandMode;
    switch (commandMode) {
        case 0:
            CollisionPhysics::raycastCameraTarget();
            for (int32_t i = 1; i < gWorld.unitCount; ++i) {
                PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
                if (u.O == 1 && u.M < 3 && UnitAI::hasLineOfSight(gWorld.units[0], u)) {
                    u.m = -1;
                    u.a = 1;
                    u.q = gWorld.tempVertsA[9].j;
                    u.r = gWorld.tempVertsA[9].k;
                    u.d = 50;
                }
            }
            break;
        case 1:
            for (int32_t i = 1; i < gWorld.unitCount; ++i) {
                PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
                if (u.O == 1 && u.M < 3 && UnitAI::hasLineOfSight(gWorld.units[0], u)) {
                    u.m = -1;
                    u.a = 1;
                    u.d = 50;
                    u.q = gWorld.units[0].x;
                    u.r = gWorld.units[0].y;
                }
            }
            break;
        case 2:
            for (int32_t i = 1; i < gWorld.unitCount; ++i) {
                PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
                if (u.O == 1 && u.M < 3 && UnitAI::hasLineOfSight(gWorld.units[0], u)) {
                    u.m = -1;
                    u.d = 0;
                }
            }
            break;
        default:
            break;
    }
}

void LevelMechanics::toggleVehicle() {
    if (gWorld.units.empty()) return;
    PlayerUnit& p0 = gWorld.units[0];
    if (p0.n >= 0) {
        const size_t vehIdx = static_cast<size_t>(p0.n);
        if (vehIdx < gWorld.units.size()) {
            gWorld.units[vehIdx].n = -1;
            gWorld.units[vehIdx].P = true;
        }
        p0.n = -1;
        p0.P = true;
        gWorld.playerVehicleTicks = 0;
        return;
    }
    if (gWorld.currentLevel == 6 || gWorld.currentLevel == 7) {
        for (int32_t i = 0; i < gWorld.unitCount; ++i) {
            PlayerUnit& veh = gWorld.units[static_cast<size_t>(i)];
            if (veh.O == 3 && veh.n == -1) {
                const int32_t dist = std::abs((veh.x - p0.x) >> 16) +
                                     std::abs((veh.y - p0.y) >> 16) +
                                     std::abs((veh.z - p0.z) >> 16);
                if (dist < 400) {
                    p0.n = static_cast<int8_t>(i);
                    veh.n = 0;
                    veh.P = false;
                    p0.P = false;
                    gWorld.playerVehicleTicks = 15;
                    return;
                }
            }
        }
    }
}

void LevelMechanics::interactOrToggleVehicle() {
    if (gWorld.activeButtonTrigger != 0) {
        activateButton();
        return;
    }
    toggleVehicle();
    updateTerminalsProximity();
}

void LevelMechanics::moveForward() {
    if (gWorld.units.empty()) return;
    PlayerUnit& p = (gWorld.units[0].n >= 0)
                        ? gWorld.units[static_cast<size_t>(gWorld.units[0].n)]
                        : gWorld.units[0];
    const size_t yaw = static_cast<size_t>(((gWorld.camYaw % 360) + 360) % 360);
    p.b[0] = -CollisionPhysics::sin360[yaw];
    p.b[1] = -CollisionPhysics::cos360[yaw];
    gWorld.isWalking = true;
}

void LevelMechanics::moveBackward() {
    if (gWorld.units.empty()) return;
    PlayerUnit& p = (gWorld.units[0].n >= 0)
                        ? gWorld.units[static_cast<size_t>(gWorld.units[0].n)]
                        : gWorld.units[0];
    const size_t yaw = static_cast<size_t>(((gWorld.camYaw % 360) + 360) % 360);
    p.b[0] = CollisionPhysics::sin360[yaw];
    p.b[1] = CollisionPhysics::cos360[yaw];
    gWorld.isWalking = true;
}

void LevelMechanics::strafeLeft() {
    if (gWorld.units.empty()) return;
    PlayerUnit& p = (gWorld.units[0].n >= 0)
                        ? gWorld.units[static_cast<size_t>(gWorld.units[0].n)]
                        : gWorld.units[0];
    const size_t yaw = static_cast<size_t>(((gWorld.camYaw % 360) + 360) % 360);
    p.b[0] = CollisionPhysics::cos360[yaw];
    p.b[1] = -CollisionPhysics::sin360[yaw];
    gWorld.isWalking = true;
}

void LevelMechanics::strafeRight() {
    if (gWorld.units.empty()) return;
    PlayerUnit& p = (gWorld.units[0].n >= 0)
                        ? gWorld.units[static_cast<size_t>(gWorld.units[0].n)]
                        : gWorld.units[0];
    const size_t yaw = static_cast<size_t>(((gWorld.camYaw % 360) + 360) % 360);
    p.b[0] = -CollisionPhysics::cos360[yaw];
    p.b[1] = CollisionPhysics::sin360[yaw];
    gWorld.isWalking = true;
}

void LevelMechanics::turnLeft(int32_t speed) {
    gWorld.camTurning = true;
    if (gWorld.turnSmooth) {
        gWorld.camYawVel -= speed + 1;
    }
    if (gWorld.camYawVel < -(5 << speed)) {
        gWorld.camYawVel = -(5 << speed);
        return;
    }
    gWorld.camYaw -= speed;
    if (gWorld.camYaw < 0) gWorld.camYaw += 360;
}

void LevelMechanics::turnRight(int32_t speed) {
    gWorld.camTurning = true;
    if (gWorld.turnSmooth) {
        gWorld.camYawVel += speed + 1;
    }
    if (gWorld.camYawVel > (5 << speed)) {
        gWorld.camYawVel = (5 << speed);
        return;
    }
    gWorld.camYaw += speed;
    if (gWorld.camYaw > 359) gWorld.camYaw -= 360;
}

void LevelMechanics::pitchUp(int32_t speed) {
    gWorld.camPitching = true;
    gWorld.camPitchVel += speed + 2;
    if (gWorld.camPitchVel > (5 << speed)) {
        gWorld.camPitchVel = (5 << speed);
    }
}

void LevelMechanics::pitchDown(int32_t speed) {
    gWorld.camPitching = true;
    gWorld.camPitchVel -= speed + 2;
    if (gWorld.camPitchVel < -(5 << speed)) {
        gWorld.camPitchVel = -(5 << speed);
    }
}

void LevelMechanics::tiltUp() {
    gWorld.camRoll += 2;
    if (gWorld.camRoll > 359) gWorld.camRoll = 359;
}

void LevelMechanics::tiltDown() {
    gWorld.camRoll -= 2;
    if (gWorld.camRoll < 180) gWorld.camRoll = 180;
}

void LevelMechanics::turretFire() {
    if (gWorld.activeDoorTrigger < 0 ||
        static_cast<size_t>(gWorld.activeDoorTrigger) >= gWorld.meshSegments.size()) {
        return;
    }
    CombatWorld::turretFire(
        gWorld.meshSegments[static_cast<size_t>(gWorld.activeDoorTrigger)],
        gWorld.camPitch, gWorld.camYaw, gWorld.camSector);
}

void LevelMechanics::stepLevelSystems() {
    updateProximityTriggers();
    updatePlayerLight();
    if (!gWorld.multiplayerMode || gWorld.isNetHost) {
        updateWaypointsAndRespawn();
    }
    updateLifts();
    updateDoorsProximity();
    updatePlayerRegen();
}

}  // namespace c3d
