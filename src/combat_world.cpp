// combat_world.cpp - Port of Net Lizard `f.java` combat, projectiles, damage, pickups, and weapon logic.
#include "combat_world.h"
#include "collision_physics.h"
#include "unit_ai.h"
#include "world_state.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace c3d {

namespace {

const std::array<uint8_t, 7> kClipCapacity{0, 9, 5, 30, 5, 10, 0};      // f.aq
const std::array<uint8_t, 7> kMaxReserve{0, 72, 50, 120, 30, 50, 0};   // f.ap
const std::array<uint8_t, 7> kWeaponSpread{0, 7, 11, 4, 6, 7, 0};      // f.aX
const std::array<uint8_t, 5> kProjSpeedShift{8, 10, 10, 11, 8};        // f.bB
const std::array<int16_t, 7> kProjLife{2, 8, 7, 6, 70, 8, 2};          // f.bC
const std::array<int8_t, 7> kProjDamage{20, 20, 30, 20, 120, 60, 127}; // f.bz
const std::array<int16_t, 8> kUnitMaxHp{100, 100, 100, 1024, 80, 2000, 100, 2500}; // f.ae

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

void pushDestroyedMesh(int8_t meshIdx) {
    for (int i = 2; i >= 0; --i) {
        gWorld.destroyedMeshHistory[static_cast<size_t>(i + 1)] = gWorld.destroyedMeshHistory[static_cast<size_t>(i)];
    }
    gWorld.destroyedMeshHistory[0] = meshIdx;
}

void addWeaponSpread(PlayerUnit& unit) {
    int32_t wId = (unit.O == 0) ? gWorld.activeWeapon : unit.Q;
    int32_t delta = (unit.n == -1) ? kWeaponSpread[static_cast<size_t>(wId)] : kWeaponSpread[3];
    int32_t next = unit.A + delta;
    unit.A = static_cast<int8_t>(std::min<int32_t>(15, next));
}

bool prepareProjectileSegment(const int32_t* proj) {
    if (proj[9] == -2) return true;
    auto& eA = gWorld.tempVertsB;
    uint32_t shift = static_cast<uint32_t>(proj[8] & 0xFF);
    eA[0].j = proj[0] >> 16;
    eA[0].k = proj[1] >> 16;
    eA[0].l = proj[2] >> 16;
    eA[0].a = proj[3] >> shift;
    eA[0].b = proj[4] >> shift;
    eA[0].c = proj[5] >> shift;
    eA[1].j = (proj[0] + proj[3]) >> 16;
    eA[1].k = (proj[1] + proj[4]) >> 16;
    eA[1].l = (proj[2] + proj[5]) >> 16;
    eA[2].j = 0;
    eA[2].k = 0;
    eA[2].l = 0;
    return true;
}

int32_t raycastMeshSegments() {
    auto& p0 = gWorld.tempVertsB[0];
    auto& p1 = gWorld.tempVertsB[1];
    auto& best = gWorld.tempVertsB[3];
    int32_t hitSeg = -1;
    int32_t hitAxis = -1;

    p0.j <<= 16; p0.k <<= 16; p0.l <<= 16;
    p1.j <<= 16; p1.k <<= 16; p1.l <<= 16;
    best.j = p1.j; best.k = p1.k; best.l = p1.l;

    for (size_t i = 0; i < gWorld.meshSegments.size(); ++i) {
        const MeshSegment& seg = gWorld.meshSegments[i];
        if (!seg.u || seg.t == 31) continue;
        if (hitAxis == -1) {
            hitAxis = CollisionPhysics::raycastMeshBox(best, p0, p1, seg);
            if (hitAxis != -1) hitSeg = static_cast<int32_t>(i);
        } else if (CollisionPhysics::raycastMeshBox(best, p0, p1, seg) != -1) {
            hitSeg = static_cast<int32_t>(i);
        }
    }

    if (hitAxis >= 0) {
        p1.j = best.j; p1.k = best.k; p1.l = best.l;
    }
    p0.j >>= 16; p0.k >>= 16; p0.l >>= 16;
    p1.j >>= 16; p1.k >>= 16; p1.l >>= 16;
    return hitSeg;
}

void hitMeshObject(int32_t* proj, int32_t segIdx, TransformVertex& hitPos) {
    MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(segIdx)];
    hitPos.j <<= 16;
    hitPos.k <<= 16;
    hitPos.l <<= 16;

    if (seg.t == 0 && !gWorld.cutsceneMode) {
        gWorld.spawnEffect(hitPos.j, hitPos.k, hitPos.l, 0, seg.r);
        seg.u = false;
        CombatWorld::applySplashDamage(hitPos, seg.r);
        pushDestroyedMesh(static_cast<int8_t>(segIdx));
        return;
    }

    if (seg.t != 9) {
        for (int i = 0; i < 4; ++i) {
            CombatWorld::spawnSparks(hitPos.j, hitPos.k, hitPos.l, seg.r);
        }
        gWorld.spawnEffect(hitPos.j, hitPos.k, hitPos.l, ((proj[10] & 0xFF) != 4) ? 1 : 0, seg.r);
        if (proj[9] == 1) {
            gWorld.spawnEffect(hitPos.j, hitPos.k, hitPos.l, 0, seg.r);
            CombatWorld::applySplashDamage(hitPos, seg.r);
        }
        --gWorld.projectileCount;
        proj[6] = 0;
        return;
    }

    pushDestroyedMesh(static_cast<int8_t>(segIdx));
    seg.u = false;
    CombatWorld::spawnDebris(hitPos.j, hitPos.k, hitPos.l, seg.r, 3);
    CombatWorld::spawnDebris(hitPos.j + 0x320000, hitPos.k + 0x140000, hitPos.l, seg.r, 3);
    CombatWorld::spawnDebris(hitPos.j - 0x320000, hitPos.k + 0x280000, hitPos.l, seg.r, 3);
    CombatWorld::spawnDebris(hitPos.j - 0x1E0000, hitPos.k + 0x500000, hitPos.l, seg.r, 3);
    CombatWorld::spawnDebris(hitPos.j - 0x320000, hitPos.k - 0x320000, hitPos.l, seg.r, 3);
    CombatWorld::spawnDebris(hitPos.j - 0x280000, hitPos.k - 0x280000, hitPos.l, seg.r, 3);
    --gWorld.projectileCount;
    proj[6] = 0;
}

bool advanceProjectileSector(int32_t* proj, TransformVertex& p0, TransformVertex& p1) {
    p0.j <<= 16; p0.k <<= 16; p0.l <<= 16;
    p1.j <<= 16; p1.k <<= 16; p1.l <<= 16;

    int32_t portalId = CollisionPhysics::raycastPortal(gWorld.projTestSector, p0, p1, gWorld.projLastPortal);
    if (portalId != -1) {
        gWorld.projLastPortal = static_cast<int16_t>(portalId);
        const PortalQuad& q = gWorld.portals[static_cast<size_t>(portalId)];
        gWorld.projTestSector = (q.c == gWorld.projTestSector) ? q.d : q.c;
        p0.j >>= 16; p0.k >>= 16; p0.l >>= 16;
        p1.j >>= 16; p1.k >>= 16; p1.l >>= 16;
        return true;
    }

    proj[7] = gWorld.projTestSector;
    if (CollisionPhysics::raycastSectorPlanes(gWorld.projTestSector, p0, p1) != -1) {
        for (int i = 0; i < 4; ++i) {
            CombatWorld::spawnSparks(p1.j, p1.k, p1.l, gWorld.projTestSector);
        }
        gWorld.spawnEffect(p1.j, p1.k, p1.l, ((proj[10] & 0xFF) != 4) ? 1 : 0, gWorld.projTestSector);
        if (proj[9] == 1) {
            gWorld.spawnEffect(p1.j, p1.k, p1.l, 0, gWorld.projTestSector);
            CombatWorld::applySplashDamage(p1, gWorld.projTestSector);
        }
        --gWorld.projectileCount;
        proj[6] = 0;
    }
    return false;
}

void stepProjectileCollision(int32_t* proj) {
    auto& eA = gWorld.tempVertsB;
    auto& center = eA[2];
    auto& p0 = eA[0];
    auto& p1 = eA[1];
    int32_t ownerIdx = (proj[8] >> 8) & 0xFF;
    gWorld.projTestSector = static_cast<int16_t>(proj[7]);
    int32_t hitRadiusSq = (proj[9] == -2) ? (proj[8] & 0xFF) : (1 << (proj[8] & 0xFF));
    gWorld.projLastPortal = -1;

    do {
        bool hitUnit = false;
        int32_t hitTarget = raycastMeshSegments();

        for (int32_t i = 0; i < gWorld.unitCount; ++i) {
            const PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
            if (u.C == gWorld.projTestSector && !u.l && ownerIdx != i && (u.P || u.n == 0)) {
                center.j = u.x >> 16;
                center.k = u.y >> 16;
                center.l = u.z >> 16;
                center.m = hitRadiusSq;
                if (CollisionPhysics::segmentSphereTest(center, CollisionPhysics::radiiSq[static_cast<size_t>(u.O)], p0, p1)) {
                    hitUnit = true;
                    hitTarget = i;
                }
            }
        }

        if (hitUnit) {
            p1.j <<= 16; p1.k <<= 16; p1.l <<= 16;
            PlayerUnit& victim = gWorld.units[static_cast<size_t>(hitTarget)];
            if (victim.O != 3) {
                for (int i = 0; i < 4; ++i) CombatWorld::spawnBlood(p1.j, p1.k, p1.l, gWorld.projTestSector);
            } else {
                for (int i = 0; i < 4; ++i) CombatWorld::spawnSparks(p1.j, p1.k, p1.l, gWorld.projTestSector);
            }

            if (proj[9] == 1) {
                gWorld.spawnEffect(p1.j, p1.k, p1.l, 0, gWorld.projTestSector);
                CombatWorld::applySplashDamage(p1, gWorld.projTestSector);
            } else {
                if ((proj[10] & 0xFF) == 4) {
                    gWorld.spawnEffect(p1.j, p1.k, p1.l, 0, gWorld.projTestSector);
                }
                if (hitTarget == 0) {
                    gWorld.spawnEffect(p1.j, p1.k, p1.l, 4, gWorld.projTestSector);
                }
            }

            --gWorld.projectileCount;
            proj[6] = 0;
            if (!victim.l) {
                CombatWorld::damageUnit(victim, proj, p1);
            }
            return;
        }

        if (hitTarget != -1) {
            hitMeshObject(proj, hitTarget, p1);
            return;
        }
    } while (advanceProjectileSector(proj, p0, p1));
}

void settleGib(int32_t* proj) {
    const auto& normals = gWorld.planeNormals;
    const SceneObject& sec = gWorld.sectors[static_cast<size_t>(proj[7])];
    const auto& planes = sec.l;
    const auto& verts = sec.a;
    for (int32_t i = static_cast<int32_t>(planes.size()) - 2; i >= 0; i -= 2) {
        int32_t vIdx = planes[static_cast<size_t>(i + 1)];
        int32_t nIdx = planes[static_cast<size_t>(i)];
        int64_t dist = static_cast<int64_t>((proj[0] >> 16) - verts[vIdx]) * normals[nIdx] +
                       static_cast<int64_t>((proj[1] >> 16) - verts[vIdx + 1]) * normals[nIdx + 1] +
                       static_cast<int64_t>((proj[2] >> 16) - verts[vIdx + 2]) * normals[nIdx + 2];
        if (dist <= 0) {
            proj[0] = static_cast<int32_t>(proj[0] + ((-dist * normals[nIdx]) >> 16));
            proj[1] = static_cast<int32_t>(proj[1] + ((-dist * normals[nIdx + 1]) >> 16));
            proj[2] = static_cast<int32_t>(proj[2] + ((-dist * normals[nIdx + 2]) >> 16));
        }
    }
}

void stepGib(int32_t* proj) {
    if (proj[8] == 0) return;
    const auto& normals = gWorld.planeNormals;
    int32_t secIdx = proj[7];

    int32_t vx = proj[3] * proj[8];
    int32_t vy = proj[4] * proj[8];
    int32_t vz = proj[5] * proj[8] - 0x100000;
    int32_t sx = vx >> 16;
    int32_t sy = vy >> 16;
    int32_t sz = (proj[5] * proj[8]) >> 16;

    proj[10] = (proj[10] + 20) % 359;
    proj[11] = (proj[11] + 20) % 359;

    int32_t speed = isqrt(sx * sx + sy * sy + sz * sz);
    if (speed > 100) speed = 100;
    int32_t invS = (speed > 0 && static_cast<size_t>(speed) < gWorld.invSqrtTable.size())
                       ? gWorld.invSqrtTable[static_cast<size_t>(speed)]
                       : 65536;
    proj[3] = static_cast<int32_t>((static_cast<int64_t>(vx) * invS) >> 16);
    proj[4] = static_cast<int32_t>((static_cast<int64_t>(vy) * invS) >> 16);
    proj[5] = static_cast<int32_t>((static_cast<int64_t>(vz) * invS) >> 16);
    proj[8] = speed;

    int32_t nx = proj[0] + proj[3] * speed;
    int32_t ny = proj[1] + proj[4] * speed;
    int32_t nz = proj[2] + proj[5] * speed;

    const SceneObject& sec = gWorld.sectors[static_cast<size_t>(secIdx)];
    const auto& planes = sec.l;
    const auto& verts = sec.a;
    for (int32_t i = static_cast<int32_t>(planes.size()) - 2; i >= 0; i -= 2) {
        int32_t vIdx = planes[static_cast<size_t>(i + 1)];
        int32_t nIdx = planes[static_cast<size_t>(i)];
        int64_t dist = static_cast<int64_t>((nx >> 16) - verts[vIdx]) * normals[nIdx] +
                       static_cast<int64_t>((ny >> 16) - verts[vIdx + 1]) * normals[nIdx + 1] +
                       static_cast<int64_t>((nz >> 16) - verts[vIdx + 2]) * normals[nIdx + 2];
        if (dist < 0) {
            nx = static_cast<int32_t>(nx + (-(dist >> 16) * normals[nIdx]));
            ny = static_cast<int32_t>(ny + (-(dist >> 16) * normals[nIdx + 1]));
            nz = static_cast<int32_t>(nz + (-(dist >> 16) * normals[nIdx + 2]));
            int64_t refl = ((static_cast<int64_t>(normals[nIdx]) * proj[3] +
                             static_cast<int64_t>(normals[nIdx + 1]) * proj[4] +
                             static_cast<int64_t>(normals[nIdx + 2]) * proj[5]) >> 16) << 1;
            proj[3] = static_cast<int32_t>(proj[3] - ((static_cast<int64_t>(normals[nIdx]) * refl) >> 16));
            proj[4] = static_cast<int32_t>(proj[4] - ((static_cast<int64_t>(normals[nIdx + 1]) * refl) >> 16));
            proj[5] = static_cast<int32_t>(proj[5] - ((static_cast<int64_t>(normals[nIdx + 2]) * refl) >> 16));
            proj[8] = (proj[9] > -2020) ? 0 : (proj[8] >> 1);
        }
    }

    if (proj[8] < 3) {
        settleGib(proj);
        CollisionPhysics::updateProjectileSector(proj);
        proj[8] = 0;
        return;
    }
    proj[0] = nx;
    proj[1] = ny;
    proj[2] = nz;
}

void updateHomingMissile(int32_t* proj) {
    size_t ownerIdx = static_cast<size_t>((proj[8] >> 8) & 0xFF);
    if (ownerIdx >= gWorld.units.size()) return;
    PlayerUnit& owner = gWorld.units[ownerIdx];
    owner.D = static_cast<int16_t>(proj[11] >> 16);
    owner.E = static_cast<int16_t>(proj[11] & 0xFFFF);
    int32_t sx = owner.x, sy = owner.y, sz = owner.z;
    owner.x = proj[0]; owner.y = proj[1]; owner.z = proj[2];
    UnitAI::aimYaw(owner, owner.J, owner.K, 10);
    UnitAI::aimPitch(owner, owner.J, owner.K, owner.L, 10);
    proj[11] = (static_cast<int32_t>(owner.D) << 16) | static_cast<uint16_t>(owner.E);
    uint32_t shift = static_cast<uint32_t>(proj[8] & 0xFF);
    proj[3] = static_cast<int32_t>((static_cast<int64_t>(-CollisionPhysics::sin360[static_cast<size_t>(owner.E)]) *
                                      (-CollisionPhysics::sin360[static_cast<size_t>(owner.D)])) >> 16) << shift;
    proj[4] = static_cast<int32_t>((static_cast<int64_t>(-CollisionPhysics::cos360[static_cast<size_t>(owner.E)]) *
                                      (-CollisionPhysics::sin360[static_cast<size_t>(owner.D)])) >> 16) << shift;
    proj[5] = (-CollisionPhysics::cos360[static_cast<size_t>(owner.D)]) << shift;
    proj[0] += proj[3];
    proj[1] += proj[4];
    proj[2] += proj[5];
    owner.x = sx; owner.y = sy; owner.z = sz;
}

void stepProjectile(int32_t* proj) {
    int32_t pType = proj[9];
    if (pType > 1) {
        if (pType == 2) {
            int32_t r = std::max(0, ((proj[11] >> 16) & 0xFF) - 20);
            int32_t g = std::max(0, ((proj[11] >> 8) & 0xFF) - 20);
            proj[11] = (r << 16) | (g << 8);
            proj[5] -= 524288;
        }
        proj[5] -= 524288;
        const SceneObject& sec = gWorld.sectors[static_cast<size_t>(proj[7])];
        const auto& planes = sec.l;
        const auto& verts = sec.a;
        const auto& normals = gWorld.planeNormals;
        for (int32_t i = static_cast<int32_t>(planes.size()) - 2; i >= 0; i -= 2) {
            int32_t vIdx = planes[static_cast<size_t>(i + 1)];
            int32_t nIdx = planes[static_cast<size_t>(i)];
            int64_t dist = static_cast<int64_t>((proj[0] >> 16) - verts[vIdx]) * normals[nIdx] +
                           static_cast<int64_t>((proj[1] >> 16) - verts[vIdx + 1]) * normals[nIdx + 1] +
                           static_cast<int64_t>((proj[2] >> 16) - verts[vIdx + 2]) * normals[nIdx + 2];
            if (dist <= 0) {
                proj[0] = static_cast<int32_t>(proj[0] + ((-dist * normals[nIdx]) >> 16));
                proj[1] = static_cast<int32_t>(proj[1] + ((-dist * normals[nIdx + 1]) >> 16));
                proj[2] = static_cast<int32_t>(proj[2] + ((-dist * normals[nIdx + 2]) >> 16));
            }
        }
    }

    if (pType <= 1 || pType == -1024) {
        if (!prepareProjectileSegment(proj)) return;
        stepProjectileCollision(proj);
    }

    if (proj[9] != 1) {
        proj[0] += proj[3];
        proj[1] += proj[4];
        proj[2] += proj[5];
    } else {
        updateHomingMissile(proj);
    }
}

}  // namespace

void CombatWorld::initCallbacks() {
    gWorld.onUnitFire = CombatWorld::unitFire;
    gWorld.onTurretFire = CombatWorld::turretFire;
}

void CombatWorld::clearProjectilesAndEffects() {
    for (auto& p : gWorld.projectiles) p[6] = 0;
    for (auto& e : gWorld.effects) e[4] = 0;
    gWorld.projectileCount = 0;
    gWorld.effectCount = 0;
}

void CombatWorld::updateProjectiles() {
    for (int i = 49; i >= 0; --i) {
        auto& proj = gWorld.projectiles[static_cast<size_t>(i)];
        if (proj[6] != 0) {
            --proj[6];
            if (proj[6] == 0) {
                --gWorld.projectileCount;
            } else if (proj[9] <= -2000) {
                stepGib(proj.data());
            } else {
                stepProjectile(proj.data());
            }
        }
    }
}

void CombatWorld::updateEffects() {
    int32_t active = 0;
    for (size_t i = 0; i < gWorld.effects.size() && active < gWorld.effectCount; ++i) {
        auto& eff = gWorld.effects[i];
        if (eff[4] <= 0) continue;
        --eff[4];
        if (eff[4] <= 0) {
            --gWorld.effectCount;
            continue;
        }
        ++active;
    }
}

void CombatWorld::spawnBlood(int32_t x, int32_t y, int32_t z, int32_t sector) {
    int32_t dir[3];
    CollisionPhysics::computeForwardDir(dir, CollisionPhysics::randomInt(91) + 180, CollisionPhysics::randomInt(360));
    int32_t pos[3]{x, y, z};
    int32_t params[6]{2, sector, CollisionPhysics::randomInt(2) + 4, 5, 3, 0};
    int32_t r = std::min<int32_t>(240, CollisionPhysics::randomInt(256) + 70);
    params[5] = r << 16;
    CollisionPhysics::spawnProjectile(pos, dir, params);
}

void CombatWorld::spawnSparks(int32_t x, int32_t y, int32_t z, int32_t sector) {
    int32_t dir[3];
    CollisionPhysics::computeForwardDir(dir, CollisionPhysics::randomInt(91) + 180, CollisionPhysics::randomInt(360));
    int32_t pos[3]{x, y, z};
    int32_t params[6]{2, sector, CollisionPhysics::randomInt(2) + 4, 10, 2, 0};
    int32_t g = std::min<int32_t>(255, CollisionPhysics::randomInt(256) + 100);
    params[5] = 0xFF0000 | (g << 8);
    CollisionPhysics::spawnProjectile(pos, dir, params);
}

void CombatWorld::spawnDebris(int32_t x, int32_t y, int32_t z, int32_t sector, int8_t type) {
    int32_t dir[3]{0, 0, 0};
    int32_t extra = 0;
    int32_t objId = type;
    if (objId == 0) {
        objId = 9 + (gWorld.debrisCounterA & 3);
        ++gWorld.debrisCounterA;
        CollisionPhysics::computeForwardDir(dir, 270, CollisionPhysics::randomInt(360));
    } else {
        if (objId > 10) {
            extra = objId - 10;
            objId = 1;
        }
        if (objId == 1) {
            objId = 44 + (gWorld.debrisCounterB & 7);
            ++gWorld.debrisCounterB;
            CollisionPhysics::computeForwardDir(dir, CollisionPhysics::randomInt(91) + 180, CollisionPhysics::randomInt(360));
        } else if (objId == 3) {
            ++gWorld.debrisCounterA;
            objId = 59 + (gWorld.debrisCounterA & 1);
            CollisionPhysics::computeForwardDir(dir, CollisionPhysics::randomInt(91) + 180, CollisionPhysics::randomInt(360));
        } else {
            objId = 58;
        }
    }

    int32_t pos[3]{x, y, z};
    int32_t params[7]{
        -2000 - objId,
        sector,
        (objId == 58) ? 0 : ((objId < 20 || objId > 57) ? 50 : 100),
        (objId < 20) ? 250 : 400,
        CollisionPhysics::randomInt(359),
        CollisionPhysics::randomInt(359),
        (objId > 43 && objId < 52) ? extra : 0
    };
    CollisionPhysics::spawnParticle(pos, dir, params);
}

void CombatWorld::applySplashDamage(const TransformVertex& pos, int16_t sector) {
    size_t startIdx = gWorld.godMode ? 1 : 0;
    for (size_t i = startIdx; i < gWorld.units.size(); ++i) {
        PlayerUnit& u = gWorld.units[i];
        if (!u.P || u.O > 2) continue;
        int32_t dx = (u.x - pos.j) >> 16;
        int32_t dy = (u.y - pos.k) >> 16;
        int32_t dz = (u.z - pos.l) >> 16;
        int32_t distSq = dx * dx + dy * dy + dz * dz;
        if (distSq < 250000 && UnitAI::hasLineOfSight(u, pos, sector)) {
            u.t = static_cast<int16_t>(u.t - ((250000 - distSq) >> 10));
            if (u.t < 0) {
                u.l = true;
                u.N = 7;
                if (((pos.j - u.x) >> 16) * u.F[0] + ((pos.k - u.y) >> 16) * u.F[1] < 0) {
                    u.N = 8;
                }
                if (u.O == 2) u.N = 6;
                u.k = 0;
                explodeUnit(u, true);
            }
        }
    }
}

void CombatWorld::damageUnit(PlayerUnit& unit, const int32_t* proj, const TransformVertex& hitPos) {
    if (gWorld.cutsceneMode) return;

    int32_t dmg = (proj[10] >> 8) & 0xFF;
    dmg += (UnitAI::bFlag == 2 && unit.O != 0) ? 5 : (CollisionPhysics::randomInt(16) + 1);

    size_t attackerIdx = static_cast<size_t>((proj[8] >> 8) & 0xFF);
    if (attackerIdx != 127 && attackerIdx < gWorld.units.size()) {
        PlayerUnit& atk = gWorld.units[attackerIdx];
        if (!atk.l) atk.v = static_cast<int8_t>(atk.v - 1);
        if ((unit.o == 0 && atk.O == 1 && atk.M < 3) || atk.M == unit.M) {
            atk.v = static_cast<int8_t>(atk.v + 1);
            dmg >>= 2;
        }
        if (unit.O == atk.O && unit.M == atk.M) {
            atk.v = static_cast<int8_t>(atk.v + 1);
        }
    }

    if (unit.O == 0) {
        if (gWorld.onPlayerHurt) gWorld.onPlayerHurt(dmg);
        if (gWorld.godMode) return;
        dmg = (UnitAI::bFlag == 0) ? (dmg >> 2) : (dmg >> 1);
    }

    if (unit.O <= 2) {
        if (hitPos.l - unit.z > 0x5F0000) {
            if (unit.o != 0) {
                gWorld.playerScore += 300;
                unit.t = -1;
            } else {
                unit.t = static_cast<int16_t>(unit.t - (dmg << 1));
            }
            spawnDebris(hitPos.j, hitPos.k, hitPos.l, unit.C, 0);
            spawnDebris(hitPos.j, hitPos.k, hitPos.l, unit.C, 0);
        } else {
            unit.t = static_cast<int16_t>(unit.t - dmg);
        }

        if (attackerIdx == 0 && unit.M > 2) gWorld.playerScore += dmg;
        spawnDebris(hitPos.j, hitPos.k, hitPos.l, unit.C, 0);

        if (unit.t <= 0) {
            unit.l = true;
            unit.N = 7;
            if (unit.O == 1 && ((hitPos.j - unit.x) >> 16) * unit.F[0] + ((hitPos.k - unit.y) >> 16) * unit.F[1] < 0) {
                unit.N = 8;
            }
            if (unit.O == 2) unit.N = 6;
            unit.k = 0;
            if (proj[10] != 20) explodeUnit(unit, true);
            dropUnitWeapon(unit);
            if (unit.o == 0 && !gWorld.units.empty()) gWorld.units[0].n = -1;
            return;
        }

        if (attackerIdx != 127 && attackerIdx < gWorld.units.size() && unit.o != 0) {
            const PlayerUnit& atk = gWorld.units[attackerIdx];
            if (unit.m == -1) {
                if (unit.M != atk.M) {
                    unit.a = 2;
                    unit.m = static_cast<int8_t>(attackerIdx);
                    unit.d = 30;
                }
            } else if (unit.M != atk.M) {
                const PlayerUnit& cur = gWorld.units[static_cast<size_t>(unit.m)];
                int32_t dNew = std::abs(atk.x - unit.x) + std::abs(atk.y - unit.y);
                int32_t dOld = std::abs(cur.x - unit.x) + std::abs(cur.y - unit.y);
                if (dNew <= dOld) {
                    unit.a = 2;
                    unit.m = static_cast<int8_t>(attackerIdx);
                    unit.d = 30;
                }
            }
        }
    } else if (unit.O == 3) {
        unit.t = (unit.n != -1 && gWorld.units[static_cast<size_t>(unit.n)].o != 0)
                     ? static_cast<int16_t>(unit.t - (dmg << 3))
                     : static_cast<int16_t>(unit.t - (dmg >> 1));
        if (unit.t <= 0) {
            unit.l = true;
            unit.P = true;
            if (unit.n != -1) {
                PlayerUnit& rider = gWorld.units[static_cast<size_t>(unit.n)];
                rider.n = -1;
                rider.P = true;
                rider.l = true;
                rider.t = 0;
                rider.N = 7;
                rider.k = 0;
            }
            gWorld.spawnEffect(unit.x, unit.y, unit.z, 0, unit.C);
            unit.n = -1;
            if (gWorld.sectorRooms.size() > 4) {
                unit.f = gWorld.sectorRooms[4].b;
                unit.e = gWorld.sectorRooms[4].a;
                unit.w = gWorld.sectorRooms[4].i;
            }
            unit.O = 4;
            unit.N = 1;
            unit.k = -1;
            unit.h = 0;
        }
    }
}

void CombatWorld::explodeUnit(PlayerUnit& unit, bool spawnGibs) {
    if (unit.O > 2 || unit.t >= -30) return;
    unit.P = false;
    for (int i = 0; i < 8; ++i) spawnDebris(unit.x, unit.y, unit.z, unit.C, static_cast<int8_t>(10 + unit.M));
    for (int i = 0; i < 7; ++i) spawnDebris(unit.x, unit.y, unit.z, unit.C, 0);
    gWorld.spawnEffect(unit.x, unit.y, unit.z - 0x400000, 10, unit.C);
    gWorld.spawnEffect(unit.x, unit.y, unit.z, 10, unit.C);
    if (spawnGibs) spawnDebris(unit.x, unit.y, unit.z - 0x800000, unit.C, 2);
}

void CombatWorld::killUnit(PlayerUnit& unit, int8_t dirFlag, int8_t gibFlag) {
    if (unit.l) return;
    gWorld.spawnEffect(unit.x, unit.y, unit.z, 0, unit.C);
    unit.l = true;
    unit.N = static_cast<int8_t>(7 + (dirFlag & 1));
    if (unit.O == 2) unit.N = 7;
    unit.k = 0;
    if ((gibFlag & 1) == 1) {
        unit.t = -120;
        explodeUnit(unit, true);
        return;
    }
    for (int i = 0; i < 4; ++i) spawnBlood(unit.x, unit.y, unit.z, unit.C);
}

void CombatWorld::dropUnitWeapon(const PlayerUnit& unit) {
    for (auto& seg : gWorld.meshSegments) {
        if (!seg.u && seg.t - 51 == unit.Q) {
            seg.u = true;
            seg.m = unit.x;
            seg.n = unit.y;
            seg.o = unit.z - 0x640000;
            seg.r = unit.C;
            return;
        }
    }
}

void CombatWorld::decayCorpse(PlayerUnit& unit) {
    if (unit.l && unit.t > -600) {
        --unit.t;
        if (unit.t <= -600) unit.P = false;
    }
}

void CombatWorld::resetUnit(PlayerUnit& unit) {
    unit.q = 0;
    unit.r = 0;
    unit.l = false;
    unit.P = true;
    unit.i = true;
    unit.R = false;
    unit.t = kUnitMaxHp[static_cast<size_t>(unit.O)];
    unit.a = 0;
    unit.N = 0;
    unit.k = 0;
    unit.h = 0;
    unit.m = -1;
    unit.j = false;
}

bool CombatWorld::consumeAmmo() {
    size_t w = static_cast<size_t>(gWorld.activeWeapon);
    if (gWorld.clipAmmo[w] == 0) {
        if (gWorld.reserveAmmo[w] == 0) return false;
        if (kClipCapacity[w] > gWorld.reserveAmmo[w]) {
            gWorld.clipAmmo[w] = gWorld.reserveAmmo[w];
            gWorld.reserveAmmo[w] = 0;
        } else {
            gWorld.reserveAmmo[w] = static_cast<int8_t>(gWorld.reserveAmmo[w] - kClipCapacity[w]);
            gWorld.clipAmmo[w] = static_cast<int8_t>(kClipCapacity[w]);
        }
        gWorld.weaponFlashFrame = 20;
        return false;
    }
    --gWorld.clipAmmo[w];
    return true;
}

void CombatWorld::playerFire() {
    if (gWorld.units.empty()) return;
    if (gWorld.activeWeapon == 0 && gWorld.units[0].n == -1) return;
    if (gWorld.weaponAnimFrame == 0 && gWorld.weaponDrawShift == 0 && gWorld.weaponFlashFrame == 0) {
        PlayerUnit* shooter = &gWorld.units[0];
        if (shooter->n == -1) {
            if (gWorld.activeWeapon != 0 && !consumeAmmo()) return;
        } else {
            shooter = &gWorld.units[static_cast<size_t>(shooter->n)];
        }

        int32_t wId = gWorld.activeWeapon;
        if (shooter->n != -1) wId = 3;
        if (gWorld.onWeaponSound) gWorld.onWeaponSound(wId);
        gWorld.weaponAnimFrame = gWorld.weaponCooldowns[static_cast<size_t>(wId)];

        int32_t dir[3];
        CollisionPhysics::computeForwardDir(dir,
            CollisionPhysics::jitterAngle(gWorld.camPitch, gWorld.units[0].A),
            CollisionPhysics::jitterAngle(gWorld.camYaw, gWorld.units[0].A));
        addWeaponSpread(gWorld.units[0]);

        int32_t params[6]{
            (wId == 4) ? 1 : 0,
            gWorld.units[0].C,
            (shooter->o << 8) | kProjSpeedShift[static_cast<size_t>(wId)],
            kProjLife[static_cast<size_t>(wId)],
            (static_cast<int32_t>(kProjDamage[static_cast<size_t>(wId)]) << 8) | (wId == 5 ? 4 : 3),
            (gWorld.camPitch << 16) | static_cast<uint16_t>(gWorld.camYaw)
        };
        CollisionPhysics::spawnProjectile(gWorld.camPos.data(), dir, params);
        if (wId == 2) {
            for (int k = 0; k < 2; ++k) {
                CollisionPhysics::computeForwardDir(dir,
                    CollisionPhysics::jitterAngle(gWorld.camPitch, gWorld.units[0].A + 3),
                    CollisionPhysics::jitterAngle(gWorld.camYaw, gWorld.units[0].A + 3));
                CollisionPhysics::spawnProjectile(gWorld.camPos.data(), dir, params);
            }
        }
        gWorld.dynamicLightX = shooter->x;
        gWorld.dynamicLightY = shooter->y;
        gWorld.dynamicLightOn = true;
    }
}

void CombatWorld::unitFire(PlayerUnit& unit) {
    int32_t dir[3];
    CollisionPhysics::computeForwardDir(dir,
        CollisionPhysics::jitterAngle(unit.D, unit.A),
        CollisionPhysics::jitterAngle(unit.E, unit.A));
    addWeaponSpread(unit);
    if (unit.O == 3) {
        unit.k = -1;
        unit.N = static_cast<int8_t>(2 + (unit.v & 1));
    }

    int32_t pos[3]{unit.x + dir[0], unit.y + dir[1], unit.z + 0x230000 + dir[2]};
    CollisionPhysics::fireHitscan(unit.o);
    if (gWorld.onWeaponSound) {
        const int32_t dist = std::abs((unit.x - gWorld.camPos[0]) >> 16) +
                             std::abs((unit.y - gWorld.camPos[1]) >> 16);
        if (dist < 3500) {
            gWorld.onWeaponSound(unit.Q);
        }
    }

    int32_t params[6]{
        (unit.Q == 4) ? 1 : 0,
        unit.C,
        (unit.o << 8) | kProjSpeedShift[static_cast<size_t>(unit.Q)],
        kProjLife[static_cast<size_t>(unit.Q)],
        (static_cast<int32_t>(kProjDamage[static_cast<size_t>(unit.Q)]) << 8) | (gWorld.activeWeapon == 5 ? 4 : 3),
        (static_cast<int32_t>(unit.D) << 16) | static_cast<uint16_t>(unit.E)
    };
    CollisionPhysics::spawnProjectile(pos, dir, params);
    if (unit.Q == 2) {
        for (int k = 0; k < 2; ++k) {
            CollisionPhysics::computeForwardDir(dir,
                CollisionPhysics::jitterAngle(unit.D, unit.A + 3),
                CollisionPhysics::jitterAngle(unit.E, unit.A + 3));
            CollisionPhysics::spawnProjectile(pos, dir, params);
        }
    }
}

void CombatWorld::turretFire(MeshSegment& seg, int32_t pitch, int32_t yaw, int32_t sector) {
    if (gWorld.onWeaponSound) {
        const int32_t dist = std::abs((seg.m - gWorld.camPos[0]) >> 16) +
                             std::abs((seg.n - gWorld.camPos[1]) >> 16);
        if (dist < 3500) {
            gWorld.onWeaponSound(3);
        }
    }
    int32_t dir[3];
    CollisionPhysics::computeForwardDir(dir, CollisionPhysics::jitterAngle(pitch, 10), CollisionPhysics::jitterAngle(yaw, 10));
    int32_t pos[3]{seg.m + dir[0], seg.n + dir[1], seg.o + dir[2]};
    int32_t params[6]{
        0,
        sector,
        0x7F00 | kProjSpeedShift[1],
        kProjLife[1],
        (static_cast<int32_t>(kProjDamage[1]) << 8) | (gWorld.activeWeapon == 5 ? 4 : 3),
        (pitch << 16) | static_cast<uint16_t>(yaw)
    };
    CollisionPhysics::spawnProjectile(pos, dir, params);
}

void CombatWorld::cycleWeapon(int32_t dir) {
    for (int step = 1; step <= 7; ++step) {
        int32_t cand = (gWorld.activeWeapon + dir * step + 7) % 7;
        if (cand >= 1 && cand <= 6 && gWorld.weaponsOwned[static_cast<size_t>(cand)] != 0) {
            gWorld.pendingWeapon = cand;
            gWorld.weaponDrawShift = 8;
            return;
        }
    }
}

void CombatWorld::collectItem(MeshSegment& item) {
    item.u = false;
    int32_t slot = item.t - 51;
    if (slot < 0 || slot >= 7) return;
    if (gWorld.weaponsOwned[static_cast<size_t>(slot)] == 0) {
        gWorld.weaponsOwned[static_cast<size_t>(slot)] = 1;
        gWorld.clipAmmo[static_cast<size_t>(slot)] = static_cast<int8_t>(kClipCapacity[static_cast<size_t>(slot)]);
        gWorld.reserveAmmo[static_cast<size_t>(slot)] = static_cast<int8_t>(kClipCapacity[static_cast<size_t>(slot)]);
        gWorld.pendingWeapon = slot;
        gWorld.weaponDrawShift = 8;
        return;
    }
    int32_t nextRes = gWorld.reserveAmmo[static_cast<size_t>(slot)] + (kClipCapacity[static_cast<size_t>(slot)] << 1);
    if (nextRes > kMaxReserve[static_cast<size_t>(slot)]) nextRes = kMaxReserve[static_cast<size_t>(slot)];
    gWorld.reserveAmmo[static_cast<size_t>(slot)] = static_cast<int8_t>(nextRes);
}

void CombatWorld::pickupNearbyItems() {
    if (gWorld.units.empty()) return;
    const PlayerUnit& p = gWorld.units[0];
    for (auto& seg : gWorld.meshSegments) {
        if (seg.u && seg.t > 51 && seg.t < 56 &&
            std::abs(seg.m - p.x) + std::abs(seg.n - p.y) + std::abs(seg.o - p.z) < 0x1220000) {
            collectItem(seg);
        }
    }
}

void CombatWorld::updateWeaponTimers() {
    if (gWorld.weaponDrawShift > 0 && gWorld.weaponFlashFrame == 0) {
        if (--gWorld.weaponDrawShift == 4) {
            gWorld.activeWeapon = gWorld.pendingWeapon;
        }
    }
    if (gWorld.weaponAnimFrame > 0) --gWorld.weaponAnimFrame;
    if (gWorld.weaponFlashFrame > 0) --gWorld.weaponFlashFrame;
    if (gWorld.weaponBobX > 0 && (gWorld.weaponBobX = static_cast<int8_t>(gWorld.weaponBobX - 5)) < 0) gWorld.weaponBobX = 0;
    if (gWorld.weaponBobX < 0 && (gWorld.weaponBobX = static_cast<int8_t>(gWorld.weaponBobX + 5)) > 0) gWorld.weaponBobX = 0;

    if (gWorld.isWalking) {
        gWorld.weaponKick = static_cast<int8_t>(gWorld.weaponKick + gWorld.weaponBobDir);
        if (gWorld.weaponKick >= 16 || gWorld.weaponKick <= 0) {
            gWorld.weaponBobDir = static_cast<int8_t>(-gWorld.weaponBobDir);
            gWorld.weaponKick = static_cast<int8_t>(gWorld.weaponKick + (gWorld.weaponBobDir << 1));
        }
        gWorld.isWalking = false;
    } else if (gWorld.weaponKick > 0) {
        gWorld.weaponKick = static_cast<int8_t>(gWorld.weaponKick - 4);
        if (gWorld.weaponKick < 0) gWorld.weaponKick = 0;
    }
    gWorld.weaponBobIdx = static_cast<int16_t>((gWorld.weaponBobIdx + 6) % 360);
    gWorld.dynamicLightOn = false;
}

void CombatWorld::updateLevel9Anomaly() {
    for (auto& seg : gWorld.meshSegments) {
        if (seg.t == 29) {
            seg.p += gWorld.levelSubMode;
            if (seg.p > 359) seg.p -= 360;
        }
    }
    for (auto& u : gWorld.units) {
        if (!u.l && u.z > 111411200 && u.z < 0x7D00000 && u.x > -137625600 && u.x < 275251200) {
            int32_t dx = (u.x >> 16) - 1800;
            int32_t dy = (u.y >> 16) + 3300;
            int32_t dSq = dx * dx + dy * dy;
            if (dSq < 15210000) {
                int32_t dist = std::max(1, isqrt(dSq));
                if (dist < 30 || u.x > 0x7080000) {
                    u.l = true;
                    u.N = 7;
                    u.k = 0;
                    u.t = -100;
                    explodeUnit(u, true);
                } else {
                    u.g[0] -= ((dx << 16) / dist) * ((3900 - dist) >> 7);
                    u.g[1] -= ((dy << 16) / dist) * ((3900 - dist) >> 7);
                }
            }
        }
    }
}

void CombatWorld::tickWorld() {
    updateEffects();
    updateProjectiles();
    pickupNearbyItems();
    updateWeaponTimers();
    if (gWorld.currentLevel == 9) updateLevel9Anomaly();
}

}  // namespace c3d
