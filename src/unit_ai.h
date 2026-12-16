// unit_ai.h - Port of Net Lizard class `q` (UnitAI, line-of-sight, and door controller).
#pragma once

#include "scene_types.h"

#include <cstdint>

namespace c3d {

class UnitAI {
public:
    static int8_t turretEffectPhase; // q.a
    static int8_t bFlag;             // q.b
    static bool aiEnabled;           // q.c

    // q.a(p) -> step AI / vehicle boarding for one unit.
    static void updateUnit(PlayerUnit& unit);

    // q.a() -> update sliding doors & ceiling turrets (f.bd, f.be).
    static void updateDoorsAndTurrets();

    // q.a(p, int, int, int, int) -> seek/flee target position within [minDist, maxDist].
    static bool steerTowards(PlayerUnit& unit, int32_t tx, int32_t ty, int32_t maxDist, int32_t minDist);

    // q.b(p) -> acquire nearest visible enemy target.
    static int32_t acquireTarget(PlayerUnit& unit);

    // q.c(p) -> check vehicle boarding proximity on levels 6/7.
    static void tryBoardVehicle(PlayerUnit& unit);

    // Line-of-sight checks through portals (q.a overloads).
    static bool hasLineOfSight(const PlayerUnit& unit, const TransformVertex& target, int32_t targetSec);
    static bool hasLineOfSight(const PlayerUnit& unit, const PlayerUnit& target);
    static bool hasLineOfSight(TransformVertex& from, const TransformVertex& to, int32_t fromSec, int32_t toSec);

    // Facing / orientation checks (q.b(p,p), q.a(p,x,y,step), q.b(p,x,y,z,step)).
    static bool isFacingTarget(const PlayerUnit& unit, const PlayerUnit& target);
    static bool aimYaw(PlayerUnit& unit, int32_t tx, int32_t ty, int32_t step);
    static bool aimPitch(PlayerUnit& unit, int32_t tx, int32_t ty, int32_t tz, int32_t step);

    // State machine & pathing (q.d, q.e, q.a(int,p,p)).
    static void stepCombatAI(PlayerUnit& unit);
    static void pickPatrolTarget(PlayerUnit& unit);
    static int32_t findRetreatSector(int32_t sectorIdx, PlayerUnit& unit, const PlayerUnit& threat);
};

}  // namespace c3d
