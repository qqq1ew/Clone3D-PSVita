// unit_ai.cpp - Port of Net Lizard class `q` (UnitAI, line-of-sight, and door controller).
#include "unit_ai.h"
#include "collision_physics.h"
#include "world_state.h"

#include <cstdlib>

namespace c3d {

int8_t UnitAI::turretEffectPhase = 0;
int8_t UnitAI::bFlag = 0;
bool UnitAI::aiEnabled = true;

namespace {

inline int32_t isqrt(int32_t val) {
    uint32_t bit = 0x40000000u;
    uint32_t res = 0;
    uint32_t v = static_cast<uint32_t>(val < 0 ? 0 : val);
    while (bit != 0) {
        uint32_t tmp = res | bit;
        res >>= 1;
        if (v >= tmp) {
            v -= tmp;
            res |= bit;
        }
        bit >>= 2;
    }
    return static_cast<int32_t>(res);
}

inline int16_t wrapAngle(int32_t a) {
    while (a > 359) a -= 360;
    while (a < 0) a += 360;
    return static_cast<int16_t>(a);
}

inline int32_t otherSector(const PortalQuad& q, int32_t sec) {
    return (q.c == sec) ? q.d : q.c;
}

inline void setPatrolFromSector(PlayerUnit& unit, int32_t secIdx, bool setZ) {
    const SceneObject& sec = gWorld.sectors[static_cast<size_t>(secIdx)];
    unit.p = unit.C;
    unit.q = (sec.f + sec.i) >> 1;
    unit.r = (sec.g + sec.j) >> 1;
    if (setZ) {
        unit.s = (sec.h + sec.k) >> 1;
    }
}

inline void triggerUnitFire(PlayerUnit& unit) {
    if (gWorld.onUnitFire) {
        gWorld.onUnitFire(unit);
    }
    unit.B = gWorld.weaponCooldowns[static_cast<size_t>(unit.Q)];
}

}  // namespace

void UnitAI::updateUnit(PlayerUnit& unit) {
    if (!aiEnabled || unit.l) return;

    switch (unit.O) {
        case 1:
            switch (unit.M) {
                case 1:
                case 2:
                case 3:
                case 4:
                    if (gWorld.multiplayerMode) {
                        if (gWorld.netWaitFlag == 0) stepCombatAI(unit);
                    } else {
                        if ((gWorld.currentLevel == 6 || gWorld.currentLevel == 7) && unit.n == -1) {
                            tryBoardVehicle(unit);
                        }
                        if (unit.n == -1) {
                            stepCombatAI(unit);
                        }
                    }
                    break;
                default:
                    return;
            }
            break;
        case 2:
            stepCombatAI(unit);
            break;
        case 3:
            if (unit.n > 0) stepCombatAI(unit);
            break;
        default:
            break;
    }
}

bool UnitAI::steerTowards(PlayerUnit& unit, int32_t tx, int32_t ty, int32_t maxDist, int32_t minDist) {
    int32_t dx = (unit.x - tx) >> 16;
    int32_t dy = (unit.y - ty) >> 16;
    int32_t dist = isqrt(dx * dx + dy * dy);
    if (dist == 0) dist = 1;

    int32_t dirX = (-dx << 16) / dist;
    int32_t dirY = (-dy << 16) / dist;
    unit.F[0] = dirX;
    unit.F[1] = dirY;

    if (dist > maxDist) {
        unit.b[0] = dirX;
        unit.b[1] = dirY;
        return true;
    }
    if (dist < minDist) {
        unit.b[0] = -dirX;
        unit.b[1] = -dirY;
        return true;
    }
    return false;
}

void UnitAI::updateDoorsAndTurrets() {
    auto& doors = gWorld.doorStates;
    auto& pitches = gWorld.doorPitches;
    if (doors.empty() || gWorld.units.empty()) return;

    TransformVertex& pTo = gWorld.tempVertsA[0];
    TransformVertex& pFrom = gWorld.tempVertsA[1];

    size_t unitIdx = 0;
    if (gWorld.multiplayerMode && gWorld.isNetHost && gWorld.unitCount > 0) {
        unitIdx = static_cast<size_t>(gWorld.unitCount - 1);
    }
    PlayerUnit* watcher = &gWorld.units[unitIdx];
    pTo.j = watcher->x;
    pTo.k = watcher->y;
    pTo.l = watcher->z;

    for (size_t i = 0; i + 4 < doors.size(); i += 5) {
        if (doors[i + 4] == 0) continue;

        const SceneObject& sec = gWorld.sectors[static_cast<size_t>(doors[i + 1])];
        int32_t portalIdx = sec.o[0];
        if (portalIdx < 0) continue;

        int8_t adjSec = static_cast<int8_t>(otherSector(gWorld.portals[static_cast<size_t>(portalIdx)], doors[i + 1]));
        MeshSegment& turret = gWorld.meshSegments[static_cast<size_t>(doors[i])];
        pFrom.j = turret.m;
        pFrom.k = turret.n;
        pFrom.l = turret.o - 0x640000;

        bool visible = false;
        if (!watcher->l && hasLineOfSight(pFrom, pTo, adjSec, watcher->C)) {
            visible = true;
        } else if (gWorld.multiplayerMode && gWorld.unitCount > 0) {
            size_t altIdx = gWorld.isNetHost ? 0 : static_cast<size_t>(gWorld.unitCount - 1);
            PlayerUnit* alt = &gWorld.units[altIdx];
            pTo.j = alt->x;
            pTo.k = alt->y;
            pTo.l = alt->z;
            if (!alt->l && hasLineOfSight(pFrom, pTo, adjSec, alt->C)) {
                visible = true;
                watcher = alt;
            }
        }

        switch (doors[i + 3]) {
            case 0:
                if (visible || gWorld.activeDoorTrigger == doors[i]) {
                    doors[i + 3] = 1;
                }
                if (doors[i + 2] > 0) {
                    doors[i + 2] = static_cast<int8_t>(doors[i + 2] - 1);
                }
                break;
            case 1:
                if (doors[i + 2] < 32) {
                    doors[i + 2] = static_cast<int8_t>(doors[i + 2] + 1);
                }
                if (doors[i + 2] == 32) {
                    doors[i + 3] = 127;
                }
                break;
            default: {
                if (visible) {
                    doors[i + 3] = 127;
                    TransformVertex savedPos{};
                    savedPos.j = watcher->x;
                    savedPos.k = watcher->y;
                    savedPos.l = watcher->z;

                    watcher->x = turret.m;
                    watcher->y = turret.n;
                    watcher->z = turret.o - 0x640000;
                    watcher->E = static_cast<int16_t>(359 - turret.q);
                    watcher->D = pitches[i >> 4];

                    int32_t savedFx = watcher->F[0];
                    int32_t savedFy = watcher->F[1];
                    int16_t savedD = watcher->D;
                    int16_t savedE = watcher->E;

                    if (aimYaw(*watcher, savedPos.j, savedPos.k, 10) &&
                        aimPitch(*watcher, savedPos.j, savedPos.k, savedPos.l, 10)) {
                        if (gWorld.onTurretFire) {
                            gWorld.onTurretFire(turret, watcher->D, watcher->E, adjSec);
                        }
                        if (turretEffectPhase == 0) {
                            gWorld.spawnEffect(
                                turret.m - CollisionPhysics::sin360[static_cast<size_t>(watcher->E)] * 155,
                                turret.n - CollisionPhysics::cos360[static_cast<size_t>(watcher->E)] * 155,
                                turret.o - 0x140000,
                                3,
                                adjSec);
                        }
                    }

                    watcher->F[0] = savedFx;
                    watcher->F[1] = savedFy;
                    turret.q = 359 - watcher->E;
                    pitches[i >> 4] = watcher->D;
                    watcher->D = savedD;
                    watcher->E = savedE;
                    watcher->x = savedPos.j;
                    watcher->y = savedPos.k;
                    watcher->z = savedPos.l;
                }
                doors[i + 3] = static_cast<int8_t>(doors[i + 3] - 1);
                if (doors[i + 3] == 1) {
                    doors[i + 3] = 0;
                }
                break;
            }
        }

        int32_t midY = (sec.g + sec.j) >> 1;
        MeshSegment* doorLeft = nullptr;
        MeshSegment* doorRight = nullptr;
        for (int32_t segIdx = sec.q; segIdx < sec.e; ++segIdx) {
            MeshSegment& s = gWorld.meshSegments[static_cast<size_t>(segIdx)];
            if (s.t == 32) doorLeft = &s;
            if (s.t == 33) doorRight = &s;
        }
        if (doors[i + 2] < 17) {
            if (doorLeft) doorLeft->n = midY + (((doors[i + 2] * 150) >> 4) << 16);
            if (doorRight) doorRight->n = midY - (((doors[i + 2] * 150) >> 4) << 16);
        } else {
            turret.o = sec.k + 0x2C0000 - ((((doors[i + 2] - 16) * 100) >> 4) << 16);
            turret.r = (turret.o < sec.k) ? static_cast<int16_t>(adjSec) : static_cast<int16_t>(doors[i + 1]);
        }
    }

    if (++turretEffectPhase > 1) {
        turretEffectPhase = 0;
    }
}

int32_t UnitAI::acquireTarget(PlayerUnit& unit) {
    if (unit.M > 2) {
        for (size_t i = 0; i < gWorld.units.size(); ++i) {
            const PlayerUnit& cand = gWorld.units[i];
            if (!cand.l && cand.M < 3 && hasLineOfSight(unit, cand)) {
                unit.m = static_cast<int8_t>(i);
                break;
            }
        }
    } else {
        for (size_t i = 1; i < gWorld.units.size(); ++i) {
            const PlayerUnit& cand = gWorld.units[i];
            if (!cand.l && cand.M > 2 && hasLineOfSight(unit, cand)) {
                unit.m = static_cast<int8_t>(i);
                break;
            }
        }
    }
    return 0;
}

void UnitAI::tryBoardVehicle(PlayerUnit& unit) {
    for (int32_t i = 1; i < gWorld.unitCount; ++i) {
        PlayerUnit& veh = gWorld.units[static_cast<size_t>(i)];
        if (veh.O == 3 && veh.n == -1) {
            int32_t manhattan = std::abs((veh.x - unit.x) >> 16) +
                                std::abs((veh.y - unit.y) >> 16) +
                                std::abs((veh.z - unit.z) >> 16);
            if (manhattan < 400) {
                unit.n = static_cast<int8_t>(i);
                veh.n = unit.o;
                unit.P = false;
                return;
            }
        }
    }
}

bool UnitAI::hasLineOfSight(const PlayerUnit& unit, const TransformVertex& target, int32_t targetSec) {
    if (unit.C == targetSec) return true;
    TransformVertex& p0 = gWorld.tempVertsA[0];
    TransformVertex& p1 = gWorld.tempVertsA[1];
    p0.j = unit.x;
    p0.k = unit.y;
    p0.l = unit.z;
    p1.j = target.j;
    p1.k = target.k;
    p1.l = target.l;
    return hasLineOfSight(p0, p1, unit.C, targetSec);
}

bool UnitAI::hasLineOfSight(const PlayerUnit& unit, const PlayerUnit& target) {
    if (unit.C == target.C) return true;
    TransformVertex& p0 = gWorld.tempVertsA[0];
    TransformVertex& p1 = gWorld.tempVertsA[1];
    p0.j = unit.x;
    p0.k = unit.y;
    p0.l = unit.z;
    if (target.o == 0) {
        p1.j = gWorld.camPos[0];
        p1.k = gWorld.camPos[1];
        p1.l = gWorld.camPos[2];
    } else {
        p1.j = target.x;
        p1.k = target.y;
        p1.l = target.z;
    }
    return hasLineOfSight(p0, p1, unit.C, target.C);
}

bool UnitAI::hasLineOfSight(TransformVertex& from, const TransformVertex& to, int32_t fromSec, int32_t toSec) {
    if (fromSec == toSec) return true;
    int32_t ignorePortal = -1;
    int32_t sec = fromSec;
    while ((ignorePortal = CollisionPhysics::raycastPortal(sec, from, to, ignorePortal)) != -1) {
        sec = otherSector(gWorld.portals[static_cast<size_t>(ignorePortal)], sec);
        if (sec == toSec) return true;
        if (sec < 0 || static_cast<size_t>(sec) >= gWorld.sectors.size()) return false;
        if (static_cast<size_t>(sec) < gWorld.sectorFlags.size() &&
            gWorld.sectorFlags[static_cast<size_t>(sec)] == 1) {
            return false;
        }
    }
    return false;
}

void UnitAI::stepCombatAI(PlayerUnit& unit) {
    PlayerUnit* target = nullptr;
    bool seesTarget = false;

    if (unit.m < 0) {
        acquireTarget(unit);
    } else if (gWorld.units[static_cast<size_t>(unit.m)].l) {
        unit.m = -1;
        acquireTarget(unit);
    }

    if (unit.m >= 0) {
        target = &gWorld.units[static_cast<size_t>(unit.m)];
        seesTarget = hasLineOfSight(unit, *target);
        if (unit.a < 2) {
            seesTarget = seesTarget && !isFacingTarget(unit, *target);
        }
    }

    unit.R = (unit.a != 0);

    switch (unit.a) {
        case 0:
        case 1:
            if (seesTarget) {
                unit.a = 2;
                unit.d = 35;
                break;
            }
            if (unit.q == 0 && unit.r == 0) {
                pickPatrolTarget(unit);
            }
            if (steerTowards(unit, unit.q, unit.r, 320, 200)) {
                aimYaw(unit, unit.q, unit.r, 10);
                unit.b[0] = unit.F[0];
                unit.b[1] = unit.F[1];
            }
            break;

        case 2:
            if (seesTarget && target) {
                unit.q = target->x;
                unit.r = target->y;
                unit.s = target->z;
                if (aimYaw(unit, target->x, target->y, 10) &&
                    aimPitch(unit, target->x, target->y, target->z, 10) &&
                    unit.B == 0) {
                    triggerUnitFire(unit);
                    unit.v = static_cast<int8_t>(unit.v + 1);
                }
            } else if (seesTarget && aimYaw(unit, unit.q, unit.r, 10) &&
                       aimPitch(unit, unit.q, unit.r, unit.s, 10) && unit.B == 0) {
                triggerUnitFire(unit);
                unit.B = 10;
            }
            break;

        case 3:
            if (!seesTarget) {
                if (steerTowards(unit, unit.q, unit.r, 200, 30)) {
                    aimYaw(unit, unit.q, unit.r, 10);
                    unit.b[0] = unit.F[0];
                    unit.b[1] = unit.F[1];
                }
            } else if (steerTowards(unit, unit.q, unit.r, 200, 30) && target) {
                if (aimYaw(unit, target->x, target->y, 10) &&
                    aimPitch(unit, target->x, target->y, target->z, 10) &&
                    unit.B == 0) {
                    triggerUnitFire(unit);
                    unit.v = static_cast<int8_t>(unit.v + 1);
                }
                unit.b[0] = unit.F[0];
                unit.b[1] = unit.F[1];
            }
            break;

        case 4:
            if (seesTarget && steerTowards(unit, unit.q, unit.r, 200, 30)) {
                aimYaw(unit, unit.q, unit.r, 10);
                unit.b[0] = unit.F[1];
                unit.b[1] = -unit.F[0];
            }
            break;

        case 5:
            if (seesTarget && steerTowards(unit, unit.q, unit.r, 200, 30)) {
                aimYaw(unit, unit.q, unit.r, 10);
                unit.b[0] = -unit.F[1];
                unit.b[1] = unit.F[0];
            }
            break;

        case 6:
            if (target && steerTowards(unit, target->x, target->y, 200, 30)) {
                if (seesTarget && aimYaw(unit, target->x, target->y, 10) &&
                    aimPitch(unit, target->x, target->y, target->z, 10) &&
                    unit.B == 0) {
                    triggerUnitFire(unit);
                    unit.v = static_cast<int8_t>(unit.v + 1);
                }
                unit.b[0] = -unit.F[0];
                unit.b[1] = -unit.F[1];
            }
            break;

        case 7:
            aimYaw(unit, unit.q, unit.r, 10);
            unit.b[0] = unit.F[0];
            unit.b[1] = unit.F[1];
            break;

        default:
            break;
    }

    if (unit.d == 0) {
        switch (unit.a) {
            case 0:
                unit.d = 50;
                if (!steerTowards(unit, unit.q, unit.r, 320, 200)) pickPatrolTarget(unit);
                break;
            case 1:
                unit.d = 30;
                if (!steerTowards(unit, unit.q, unit.r, 320, 200)) pickPatrolTarget(unit);
                break;
            case 2:
                if (unit.t < 40) {
                    if ((CollisionPhysics::randomInt(2) & 1) == 1) {
                        int32_t fleeSec = target ? findRetreatSector(unit.C, unit, *target) : unit.C;
                        if (fleeSec != unit.C) {
                            setPatrolFromSector(unit, fleeSec, true);
                            unit.a = 7;
                            unit.d = 30;
                        }
                    } else {
                        unit.a = 6;
                        unit.d = 20;
                    }
                } else if (seesTarget && target) {
                    unit.d = 30;
                    if (unit.v > 4) {
                        if (std::abs(target->x - unit.x) + std::abs(target->y - unit.y) > 98304000) {
                            unit.d = 50;
                        }
                        unit.a = 3;
                    }
                    if (unit.v > 2) {
                        unit.d = 8;
                        unit.a = static_cast<int8_t>(4 + (CollisionPhysics::randomInt(2) & 1));
                    }
                } else {
                    unit.d = 35;
                    if ((CollisionPhysics::randomInt(2) & 1) == 1 || unit.v > 12) {
                        unit.a = 3;
                    }
                }
                unit.v = 0;
                break;
            case 3:
                unit.a = 0;
                if (seesTarget) {
                    unit.a = 2;
                } else if (!steerTowards(unit, unit.q, unit.r, 200, 30)) {
                    unit.a = 1;
                }
                break;
            case 4:
            case 5:
                unit.a = seesTarget ? 2 : 0;
                break;
            case 6:
                unit.a = 2;
                unit.d = 10;
                break;
            case 7:
                setPatrolFromSector(unit, unit.p, true);
                unit.a = 3;
                unit.d = 30;
                break;
            default:
                break;
        }
    }

    unit.F[0] = -CollisionPhysics::sin360[static_cast<size_t>(unit.E)];
    unit.F[1] = -CollisionPhysics::cos360[static_cast<size_t>(unit.E)];
    if (unit.d > 0) unit.d = static_cast<int8_t>(unit.d - 1);
    if (unit.B > 0) unit.B = static_cast<int8_t>(unit.B - 1);
}

void UnitAI::pickPatrolTarget(PlayerUnit& unit) {
    int16_t secIdx = unit.C;
    const auto& portalIds = gWorld.sectors[static_cast<size_t>(secIdx)].o;
    int32_t pCount = gWorld.sectors[static_cast<size_t>(secIdx)].p;
    if (pCount <= 0) return;

    int32_t rnd = CollisionPhysics::randomInt(pCount);
    const PortalQuad& q = gWorld.portals[static_cast<size_t>(portalIds[static_cast<size_t>(rnd)])];
    int32_t nextSec = otherSector(q, secIdx);
    if (nextSec >= 0 && static_cast<size_t>(nextSec) < gWorld.sectors.size() && nextSec != unit.p) {
        setPatrolFromSector(unit, nextSec, true);
        return;
    }

    int32_t fallbackSec = -1;
    for (int32_t i = 0; i < pCount; ++i) {
        int32_t candSec = otherSector(gWorld.portals[static_cast<size_t>(portalIds[static_cast<size_t>(i)])], unit.C);
        if (candSec < 0 || static_cast<size_t>(candSec) >= gWorld.sectors.size()) continue;
        fallbackSec = candSec;
        if (candSec != unit.p) {
            setPatrolFromSector(unit, candSec, false);
            return;
        }
    }
    if (fallbackSec >= 0) {
        setPatrolFromSector(unit, fallbackSec, false);
    }
}

bool UnitAI::isFacingTarget(const PlayerUnit& unit, const PlayerUnit& target) {
    int32_t dx = (unit.o == 0 ? gWorld.camPos[0] : unit.x) - target.x;
    int32_t dy = (unit.o == 0 ? gWorld.camPos[1] : unit.y) - target.y;
    dx >>= 16;
    dy >>= 16;
    return (static_cast<int64_t>(dx) * unit.F[0] + static_cast<int64_t>(dy) * unit.F[1]) > 0;
}

bool UnitAI::aimPitch(PlayerUnit& unit, int32_t tx, int32_t ty, int32_t tz, int32_t step) {
    int32_t dz = (unit.z - tz) >> 16;
    int32_t fwdDist = ((static_cast<int32_t>((unit.x - tx) >> 16) * CollisionPhysics::sin360[static_cast<size_t>(unit.E)]) +
                       (static_cast<int32_t>((unit.y - ty) >> 16) * CollisionPhysics::cos360[static_cast<size_t>(unit.E)])) >> 16;
    bool moved = false;

    auto crossVal = [&](int16_t pitch) -> int64_t {
        int32_t s = CollisionPhysics::sin360[static_cast<size_t>(pitch)];
        int32_t c = CollisionPhysics::cos360[static_cast<size_t>(pitch)];
        return (static_cast<int64_t>(-s) * dz - static_cast<int64_t>(fwdDist) * c) >> 16;
    };

    int guard = 360;
    if (crossVal(unit.D) > 0) {
        unit.D = wrapAngle(unit.D + step);
        while (crossVal(unit.D) <= 0 && --guard > 0) {
            unit.D = wrapAngle(unit.D - 1);
            moved = true;
        }
    } else {
        unit.D = wrapAngle(unit.D - step);
        while (crossVal(unit.D) > 0 && --guard > 0) {
            unit.D = wrapAngle(unit.D + 1);
            moved = true;
        }
    }
    return moved;
}

bool UnitAI::aimYaw(PlayerUnit& unit, int32_t tx, int32_t ty, int32_t step) {
    int32_t dx = (unit.x - tx) >> 16;
    int32_t dy = (unit.y - ty) >> 16;
    bool moved = false;

    auto updateFwd = [&]() {
        unit.F[0] = -CollisionPhysics::sin360[static_cast<size_t>(unit.E)];
        unit.F[1] = -CollisionPhysics::cos360[static_cast<size_t>(unit.E)];
    };

    auto crossVal = [&]() -> int64_t {
        return (static_cast<int64_t>(dy) * unit.F[0] - static_cast<int64_t>(dx) * unit.F[1]) >> 16;
    };

    int guard = 360;
    updateFwd();
    if (crossVal() < 0) {
        unit.E = wrapAngle(unit.E - step);
        updateFwd();
        while (crossVal() >= 0 && --guard > 0) {
            unit.E = wrapAngle(unit.E + 1);
            updateFwd();
            moved = true;
        }
    } else {
        unit.E = wrapAngle(unit.E + step);
        updateFwd();
        while (crossVal() < 0 && --guard > 0) {
            unit.E = wrapAngle(unit.E - 1);
            updateFwd();
            moved = true;
        }
    }
    return moved;
}

int32_t UnitAI::findRetreatSector(int32_t sectorIdx, PlayerUnit& unit, const PlayerUnit& threat) {
    int32_t bestSec = sectorIdx;
    const auto& portalIds = gWorld.sectors[static_cast<size_t>(sectorIdx)].o;
    int32_t pCount = gWorld.sectors[static_cast<size_t>(sectorIdx)].p;
    int32_t savedX = unit.x;
    int32_t savedY = unit.y;
    int32_t savedZ = unit.z;

    for (int32_t i = 0; i < pCount; ++i) {
        int32_t candSec = otherSector(gWorld.portals[static_cast<size_t>(portalIds[static_cast<size_t>(i)])], sectorIdx);
        if (candSec < 0 || static_cast<size_t>(candSec) >= gWorld.sectors.size()) continue;
        const SceneObject& sec = gWorld.sectors[static_cast<size_t>(candSec)];
        unit.x = (sec.f + sec.i) >> 1;
        unit.y = (sec.g + sec.j) >> 1;
        unit.z = (sec.h + sec.k) >> 1;
        if (!hasLineOfSight(unit, threat)) {
            bestSec = candSec;
            break;
        }
    }

    unit.x = savedX;
    unit.y = savedY;
    unit.z = savedZ;
    return bestSec;
}

}  // namespace c3d
