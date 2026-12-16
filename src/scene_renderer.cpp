// scene_renderer.cpp - Port of Net Lizard 3D portal traversal and scene renderer (`f.java`).
#include "scene_renderer.h"
#include "collision_physics.h"
#include "portal_clipper.h"
#include "rasterizer.h"
#include "world_state.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace c3d {

namespace {

// Weapon screen placement & animation tables from `f.java`:
const std::array<int16_t, 14> kWeaponPos{128, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256}; // f.bH
const std::array<int16_t, 10> kWeaponReloadPos{128, 256, 64, 200, 0, 256, 230, 256, 256, 256}; // f.x
const std::array<uint8_t, 5> kWeaponReloadVariant{0, 2, 2, 2, 1}; // f.v
const std::array<uint8_t, 9> kWeaponReloadFrames{2, 6, 6, 9, 9, 6, 6, 2, 2}; // f.bA
const std::array<int16_t, 40> kFlashOffA{
    70, 0, 70, 0, 70, 0, 90, 40, 100, 80, 150, 255, 150, 255, 150, 255, 200, 255, 200, 255,
    200, 255, 200, 255, 200, 255, 150, 255, 150, 255, 150, 200, 150, 150, 90, 80, 80, 0, 70, 0
}; // f.aS
const std::array<int16_t, 40> kFlashOffB{
    120, 10, 120, 20, 120, 30, 140, 40, 160, 80, 150, 255, 150, 255, 150, 255, 200, 255, 200, 255,
    200, 255, 200, 255, 200, 255, 150, 255, 150, 255, 170, 200, 170, 150, 160, 80, 140, 10, 120, 10
}; // f.B

// Unit weapon attachment offsets from `f.java`:
const std::array<int32_t, 16> kAttachBs{119, 176, 119, 174, 119, 176, 123, 176, 120, 178, 123, 178, 126, 178, 122, 178};
const std::array<int32_t, 16> kAttachBu{66, 183, 69, 182, 71, 181, 74, 177, 68, 183, 72, 180, 74, 179, 66, 182};
const std::array<int32_t, 16> kAttachBr{51, 176, 55, 177, 59, 176, 62, 175, 56, 178, 59, 177, 64, 175, 55, 178};
const std::array<int32_t, 16> kAttachBt{56, 0xB90000, 59, 0xB90000, 62, 0xB80000, 65, 0xB70000, 58, 0xB90000, 62, 0xB70000, 65, 0xB60000, 59, 0xB90000};
const std::array<int8_t, 10> kAttachAv{53, 53, 50, 48, 46, 46, 48, 52, 56, 58};
const std::array<int8_t, 20> kAttachAu{110, -5, 110, -5, 109, -7, 109, -9, 109, -8, 111, -4, 111, -2, 111, -2, 111, -2, 111, -5};
const std::array<int8_t, 20> kAttachAw{85, -15, 75, -15, 74, -15, 73, -17, 73, -18, 73, -18, 75, -18, 78, -16, 81, -15, 82, -13};
const std::array<int8_t, 20> kAttachAt{67, -14, 57, -14, 54, -14, 54, -16, 53, -17, 53, -18, 54, -16, 55, -15, 56, -13, 57, -12};
const std::array<int8_t, 5> kUnitCenterZ{0, 70, 70, 0, 0}; // f.y

inline int32_t addDynLight(int32_t dx, int32_t dy, int32_t baseLight) {
    int32_t atten = static_cast<int32_t>((INT64_C(65536) * (static_cast<int64_t>(dx) * dx + static_cast<int64_t>(dy) * dy)) >> 28);
    if (atten > 255) atten = 255;
    baseLight += 255 - atten;
    if (baseLight > 255) baseLight = 255;
    return baseLight;
}

inline int32_t addMeshDynLight(const std::vector<int16_t>& verts,
                               const std::vector<int16_t>& faces,
                               size_t faceOff,
                               int32_t baseLight,
                               const MeshSegment& seg) {
    int32_t cx = (verts[static_cast<size_t>(faces[faceOff])] +
                  verts[static_cast<size_t>(faces[faceOff + 1])] +
                  verts[static_cast<size_t>(faces[faceOff + 2])]) / 3;
    int32_t cy = (verts[static_cast<size_t>(faces[faceOff]) + 1] +
                  verts[static_cast<size_t>(faces[faceOff + 1]) + 1] +
                  verts[static_cast<size_t>(faces[faceOff + 2]) + 1]) / 3;
    return addDynLight((seg.m >> 16) - cx, (seg.n >> 16) - cy, baseLight);
}

inline uint32_t scaleRgb(int32_t rgb, int32_t scale) {
    uint32_t a = static_cast<uint32_t>(rgb) & 0xFF000000u;
    uint32_t r = static_cast<uint32_t>(((rgb >> 16) & 0xFF) * scale >> 8);
    uint32_t g = static_cast<uint32_t>(((rgb >> 8) & 0xFF) * scale >> 8);
    uint32_t b = static_cast<uint32_t>((rgb & 0xFF) * scale >> 8);
    return a | (r << 16) | (g << 8) | b;
}

}  // namespace

int32_t SceneRenderer3D::testPortal(const std::array<int32_t, 4>& clipRect, int32_t portalIdx, int32_t sectorIdx) {
    if (portalIdx < 0 || static_cast<size_t>(portalIdx) >= gWorld.portals.size()) return -1;
    PortalQuad& q = gWorld.portals[static_cast<size_t>(portalIdx)];
    if (q.e) return -1;

    auto* eA = gWorld.tempVertsA.data();
    auto* eB = gWorld.tempVertsB.data();
    eA[0] = q.b[3];
    eA[1] = q.b[1];
    eA[2] = q.b[0];
    eA[3] = q.b[2];

    int32_t dist = 9830401;
    switch (q.a) {
        case 1:
            if (std::max({eA[0].k, eA[1].k, eA[2].k}) > gWorld.camPos[1] &&
                std::max({eA[0].l, eA[1].l, eA[2].l}) > gWorld.camPos[2]) {
                dist = std::abs(gWorld.camPos[0] - eA[0].j);
            }
            break;
        case 2:
            if (std::max({eA[0].j, eA[1].j, eA[2].j}) > gWorld.camPos[0] &&
                std::max({eA[0].l, eA[1].l, eA[2].l}) > gWorld.camPos[2]) {
                dist = std::abs(gWorld.camPos[1] - eA[0].k);
            }
            break;
        case 3:
            if (std::max({eA[0].k, eA[1].k, eA[2].k}) > gWorld.camPos[1] &&
                std::max({eA[0].j, eA[1].j, eA[2].j}) > gWorld.camPos[0]) {
                dist = std::abs(gWorld.camPos[2] - eA[0].l);
            }
            break;
        default:
            break;
    }

    auto emitSector = [&](int32_t t, int32_t b, int32_t l, int32_t r) -> int32_t {
        if (static_cast<size_t>(gWorld.portalQueueCount + 5) > gWorld.sectorQueue.size()) {
            gWorld.sectorQueue.resize(static_cast<size_t>(gWorld.portalQueueCount + 64), 0);
        }
        size_t pos = static_cast<size_t>(gWorld.portalQueueCount);
        gWorld.sectorQueue[pos + 0] = t;
        gWorld.sectorQueue[pos + 1] = b;
        gWorld.sectorQueue[pos + 2] = l;
        gWorld.sectorQueue[pos + 3] = r;
        int32_t nextSec = (q.c == sectorIdx) ? q.d : q.c;
        gWorld.sectorQueue[pos + 4] = nextSec;
        gWorld.portalQueueCount += 5;
        q.e = true;
        return nextSec;
    };

    if (dist <= 0x960000) {
        return emitSector(clipRect[0], clipRect[1], clipRect[2], clipRect[3]);
    }

    for (int i = 3; i >= 0; --i) {
        CollisionPhysics::transformWorldPoint(eA[i]);
    }

    int n = PortalClipper::clipRight(eB, eA, clipRect[2], 4);
    if (n == 0) return -1;
    n = PortalClipper::clipLeft(eA, eB, clipRect[3], n);
    if (n == 0) return -1;
    n = PortalClipper::clipTop(eB, eA, clipRect[1], n);
    if (n == 0) return -1;
    n = PortalClipper::clipBottom(eA, eB, clipRect[0], n);
    if (n == 0) return -1;

    for (int i = n - 1; i >= 0; --i) {
        CollisionPhysics::projectVertex(eA[i]);
    }

    int16_t maxY = eA[0].e;
    int16_t minY = eA[0].e;
    int16_t maxX = eA[0].d;
    int16_t minX = eA[0].d;
    for (int i = n - 1; i > 0; --i) {
        if (maxX < eA[i].d) maxX = eA[i].d;
        if (minX > eA[i].d) minX = eA[i].d;
        if (maxY < eA[i].e) maxY = eA[i].e;
        if (minY > eA[i].e) minY = eA[i].e;
    }

    return emitSector(126 - minY, maxY - 126 + 1, kHalfW - minX + 1, maxX - kHalfW + 1);
}

void SceneRenderer3D::traversePortals(const std::array<int32_t, 4>& clipRect, int32_t sectorIdx) {
    if (sectorIdx < 0 || static_cast<size_t>(sectorIdx) >= gWorld.sectors.size()) return;
    const SceneObject& sec = gWorld.sectors[static_cast<size_t>(sectorIdx)];
    int32_t pCount = sec.p;

    while (--pCount >= 0) {
        int32_t nextSec = testPortal(clipRect, sec.o[static_cast<size_t>(pCount)], sectorIdx);
        if (nextSec < 0) continue;

        if (static_cast<size_t>(nextSec) < gWorld.sectorFlags.size() &&
            (gWorld.sectorFlags[static_cast<size_t>(nextSec)] == 1 ||
             gWorld.sectorFlags[static_cast<size_t>(nextSec)] < 0)) {
            const auto& adj = gWorld.sectors[static_cast<size_t>(nextSec)].o;
            if (adj[0] >= 0) gWorld.portals[static_cast<size_t>(adj[0])].e = true;
            if (adj[1] >= 0) gWorld.portals[static_cast<size_t>(adj[1])].e = true;
        }

        size_t pos = static_cast<size_t>(gWorld.portalQueueCount - 5);
        std::array<int32_t, 4> childRect{
            gWorld.sectorQueue[pos + 0],
            gWorld.sectorQueue[pos + 1],
            gWorld.sectorQueue[pos + 2],
            gWorld.sectorQueue[pos + 3],
        };
        if (gWorld.sectorQueue[pos + 4] == 999) {
            gWorld.sectorQueue[pos + 4] = -1;
            continue;
        }
        traversePortals(childRect, nextSec);
    }
}

bool SceneRenderer3D::frustumCullMesh(const std::array<std::array<int32_t, 3>, 5>& clipPlanes,
                                      const MeshSegment& seg) {
    if (seg.t > 39 && seg.t < 44) return false;
    const WallSprite& ws = gWorld.wallSprites[static_cast<size_t>(seg.t)];

    int32_t cyaw = CollisionPhysics::cos360[static_cast<size_t>(gWorld.camYaw)];
    int32_t syaw = CollisionPhysics::sin360[static_cast<size_t>(gWorld.camYaw)];
    int32_t cpitch = CollisionPhysics::cos360[static_cast<size_t>(gWorld.camPitch)];
    int32_t spitch = CollisionPhysics::sin360[static_cast<size_t>(gWorld.camPitch)];

    int32_t vx = static_cast<int32_t>((static_cast<int64_t>(gWorld.camPos[0] - seg.m) * cyaw -
                                       static_cast<int64_t>(gWorld.camPos[1] - seg.n) * syaw) >> 16) >> 16;
    int32_t vy = static_cast<int32_t>((static_cast<int64_t>(gWorld.camPos[0] - seg.m) * syaw +
                                       static_cast<int64_t>(gWorld.camPos[1] - seg.n) * cyaw) >> 16);
    int32_t vz = static_cast<int32_t>((static_cast<int64_t>(gWorld.camPos[2] - seg.o) * cpitch -
                                       static_cast<int64_t>(vy) * spitch) >> 16) >> 16;
    vy = static_cast<int32_t>((static_cast<int64_t>(gWorld.camPos[2] - seg.o) * spitch +
                               static_cast<int64_t>(vy) * cpitch) >> 16) >> 16;

    return static_cast<int64_t>(vz) * clipPlanes[0][2] <= 0 ||
           static_cast<int64_t>(vy) * clipPlanes[1][1] + static_cast<int64_t>(vz) * clipPlanes[1][2] <= -ws.c ||
           static_cast<int64_t>(vy) * clipPlanes[2][1] + static_cast<int64_t>(vz) * clipPlanes[2][2] <= -ws.c ||
           static_cast<int64_t>(vx) * clipPlanes[3][0] + static_cast<int64_t>(vz) * clipPlanes[3][2] <= -ws.d ||
           static_cast<int64_t>(vx) * clipPlanes[4][0] + static_cast<int64_t>(vz) * clipPlanes[4][2] <= -ws.d;
}

void SceneRenderer3D::renderSectorGeometry(int32_t sectorIdx,
                                           const std::array<std::array<int32_t, 3>, 5>& clipPlanes) {
    if (sectorIdx < 0 || static_cast<size_t>(sectorIdx) >= gWorld.sectors.size()) return;
    const SceneObject& sec = gWorld.sectors[static_cast<size_t>(sectorIdx)];
    const auto& verts = sec.a;
    const auto& faces = sec.b;
    const auto& uvs = gWorld.levelUVs;

    CollisionPhysics::transformLevelVertices(verts.data(), sec.m);

    auto* eA = gWorld.tempVertsA.data();
    auto* eB = gWorld.tempVertsB.data();
    const int32_t lx = gWorld.dynamicLightX >> 16;
    const int32_t ly = gWorld.dynamicLightY >> 16;
    const size_t faceCount = static_cast<size_t>(sec.n);

    for (size_t f = 0; f < faceCount; ++f) {
        size_t off = f * 7;
        int32_t i0 = faces[off + 0];
        int32_t i1 = faces[off + 1];
        int32_t i2 = faces[off + 2];

        eA[0].a = gWorld.scratchVerts[static_cast<size_t>(i0 + 0)];
        eA[0].b = gWorld.scratchVerts[static_cast<size_t>(i0 + 1)];
        eA[0].c = gWorld.scratchVerts[static_cast<size_t>(i0 + 2)];
        eA[1].a = gWorld.scratchVerts[static_cast<size_t>(i1 + 0)];
        eA[1].b = gWorld.scratchVerts[static_cast<size_t>(i1 + 1)];
        eA[1].c = gWorld.scratchVerts[static_cast<size_t>(i1 + 2)];
        eA[2].a = gWorld.scratchVerts[static_cast<size_t>(i2 + 0)];
        eA[2].b = gWorld.scratchVerts[static_cast<size_t>(i2 + 1)];
        eA[2].c = gWorld.scratchVerts[static_cast<size_t>(i2 + 2)];

        int32_t uv0 = faces[off + 3];
        int32_t uv1 = faces[off + 4];
        int32_t uv2 = faces[off + 5];
        eA[0].f = uvs[static_cast<size_t>(uv0 + 0)];
        eA[0].h = uvs[static_cast<size_t>(uv0 + 1)];
        eA[1].f = uvs[static_cast<size_t>(uv1 + 0)];
        eA[1].h = uvs[static_cast<size_t>(uv1 + 1)];
        eA[2].f = uvs[static_cast<size_t>(uv2 + 0)];
        eA[2].h = uvs[static_cast<size_t>(uv2 + 1)];

        int clipped = PortalClipper::clip5Planes(eB, eA, clipPlanes);
        if (clipped > 0) {
            gWorld.lightLevel = (faces[off + 6] >> 8) & 0xFF;
            if (gWorld.dynamicLightOn) {
                gWorld.lightLevel = addDynLight(lx - verts[static_cast<size_t>(i0)],
                                                ly - verts[static_cast<size_t>(i0 + 1)],
                                                gWorld.lightLevel);
            }
            if (gWorld.currentLevel == 4 && gWorld.meshSegments.size() > 13) {
                gWorld.lightLevel = addMeshDynLight(verts, faces, off, gWorld.lightLevel, gWorld.meshSegments[0]);
                gWorld.lightLevel = addMeshDynLight(verts, faces, off, gWorld.lightLevel, gWorld.meshSegments[13]);
            }

            gWorld.activeTex = faces[off + 6] & 0xFF;
            for (int t = 1; t + 1 < clipped; ++t) {
                SoftwareRasterizer::drawPerspTriangle(eB[0], eB[t], eB[t + 1]);
            }
        }
    }
}

void SceneRenderer3D::attachWeaponToUnit(MeshSegment& weaponSeg, const PlayerUnit& unit) {
    int32_t sYaw = -CollisionPhysics::sin360[static_cast<size_t>(unit.E)];
    int32_t cYaw = -CollisionPhysics::cos360[static_cast<size_t>(unit.E)];
    int32_t gYaw = CollisionPhysics::cos360[static_cast<size_t>(unit.E)];
    int32_t gNegSin = -CollisionPhysics::sin360[static_cast<size_t>(unit.E)];
    int32_t radZ = CollisionPhysics::radiiFixed[static_cast<size_t>(unit.O)];

    if (unit.O < 2) {
        switch (unit.Q) {
            case 1:
                if (unit.h < 8) {
                    size_t idx = static_cast<size_t>(unit.h << 1);
                    weaponSeg.m = unit.x + kAttachBs[idx] * sYaw;
                    weaponSeg.n = unit.y + kAttachBs[idx] * cYaw;
                    weaponSeg.o = unit.z + (kAttachBs[idx + 1] << 16) - radZ;
                }
                return;
            case 2: {
                int32_t f = unit.h - 8;
                if (f >= 0 && f <= 7) {
                    size_t idx = static_cast<size_t>(f << 1);
                    weaponSeg.m = unit.x + kAttachBu[idx] * sYaw - 26 * gYaw;
                    weaponSeg.n = unit.y + kAttachBu[idx] * cYaw - 26 * gNegSin;
                    weaponSeg.o = unit.z + (kAttachBu[idx + 1] << 16) - radZ;
                }
                return;
            }
            case 3: {
                int32_t f = unit.h - 8;
                if (f >= 0 && f <= 7) {
                    size_t idx = static_cast<size_t>(f << 1);
                    weaponSeg.m = unit.x + kAttachBr[idx] * sYaw - 26 * gYaw;
                    weaponSeg.n = unit.y + kAttachBr[idx] * cYaw - 26 * gNegSin;
                    weaponSeg.o = unit.z + (kAttachBr[idx + 1] << 16) - radZ;
                }
                return;
            }
            case 4: {
                int32_t f = unit.h - 8;
                if (f >= 0 && f <= 7) {
                    size_t idx = static_cast<size_t>(f << 1);
                    weaponSeg.m = unit.x + kAttachBt[idx] * sYaw - 37 * gYaw;
                    weaponSeg.n = unit.y + kAttachBt[idx] * cYaw - 37 * gNegSin;
                    weaponSeg.o = unit.z + 0xB60000 - radZ;
                }
                return;
            }
            default:
                return;
        }
    }

    if (unit.O == 2) {
        switch (unit.Q) {
            case 1: {
                int32_t f = unit.h - 10;
                if (f >= 0 && f < 5) {
                    size_t idx = static_cast<size_t>(f << 1);
                    weaponSeg.m = unit.x + kAttachAu[idx] * sYaw + kAttachAu[idx + 1] * gYaw;
                    weaponSeg.n = unit.y + kAttachAu[idx] * cYaw + kAttachAu[idx + 1] * gNegSin;
                    weaponSeg.o = unit.z + 0xB10000 - radZ;
                }
                return;
            }
            case 2: {
                int32_t f = unit.h - 20;
                if (f >= 0 && f < 10) {
                    size_t idx = static_cast<size_t>(f << 1);
                    weaponSeg.m = unit.x + kAttachAw[idx] * sYaw + kAttachAw[idx + 1] * gYaw;
                    weaponSeg.n = unit.y + kAttachAw[idx] * cYaw + kAttachAw[idx + 1] * gNegSin;
                    weaponSeg.o = unit.z + 0xB40000 - radZ;
                }
                return;
            }
            case 3: {
                int32_t f = unit.h - 20;
                if (f >= 0 && f < 10) {
                    size_t idx = static_cast<size_t>(f << 1);
                    weaponSeg.m = unit.x + kAttachAt[idx] * sYaw + kAttachAt[idx + 1] * gYaw;
                    weaponSeg.n = unit.y + kAttachAt[idx] * cYaw + kAttachAt[idx + 1] * gNegSin;
                    weaponSeg.o = unit.z + 0xAD0000 - radZ;
                }
                return;
            }
            case 4: {
                int32_t f = unit.h - 20;
                if (f >= 0 && (f << 1) < 10) {
                    size_t idx = static_cast<size_t>(f << 1);
                    weaponSeg.m = unit.x + kAttachAv[idx] * sYaw - 26 * gYaw;
                    weaponSeg.n = unit.y + kAttachAv[idx] * cYaw - 26 * gNegSin;
                    weaponSeg.o = unit.z + 0xB60000 - radZ;
                }
                return;
            }
            default:
                return;
        }
    }
}

void SceneRenderer3D::updateUnitScreenVisibility(int32_t unitIdx) {
    if (SoftwareRasterizer::triCount == 0) return;
    if (static_cast<size_t>(unitIdx) >= gWorld.units.size()) return;
    const PlayerUnit& u = gWorld.units[static_cast<size_t>(unitIdx)];
    if (u.O == 4) return;

    TransformVertex v{};
    v.j = u.x;
    v.k = u.y;
    v.l = u.z + (static_cast<int32_t>(kUnitCenterZ[static_cast<size_t>(u.O)]) << 16);
    CollisionPhysics::transformWorldPoint(v);
    if (v.c <= 0) return;

    v.e = static_cast<int16_t>(126 - static_cast<int64_t>(v.b) * gWorld.focalLen / v.c);
    int8_t vis = 3;
    if (v.e - 5 >= 126) vis = 1;
    if (v.e + 5 <= 126) vis = 2;
    if (static_cast<size_t>(unitIdx) < gWorld.unitStates.size()) {
        gWorld.unitStates[static_cast<size_t>(unitIdx)] = vis;
    }
}

int32_t SceneRenderer3D::gatherAndSortEntities(int32_t sectorIdx) {
    const int32_t segBase = gWorld.unitCount;
    const int32_t effectBase = segBase + gWorld.meshSegmentCount;
    const int32_t projBase = effectBase + 15;

    int32_t count = 0;
    int32_t startUnit = gWorld.units[0].l ? 0 : 1;
    for (int32_t i = gWorld.unitCount - 1; i >= startUnit; --i) {
        const PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
        if (u.P && u.C == sectorIdx) {
            gWorld.drawOrderBuf[static_cast<size_t>(count)] = i;
            gWorld.drawMaskBuf[static_cast<size_t>(count)] =
                std::abs(u.x - gWorld.camPos[0]) + std::abs(u.y - gWorld.camPos[1]) + std::abs(u.z - gWorld.camPos[2]);
            ++count;
        }
    }

    for (int32_t i = 0; i < gWorld.meshSegmentCount; ++i) {
        const MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(i)];
        if (seg.u && seg.r == sectorIdx) {
            gWorld.drawOrderBuf[static_cast<size_t>(count)] = i + segBase;
            gWorld.drawMaskBuf[static_cast<size_t>(count)] =
                std::abs(seg.m - gWorld.camPos[0]) + std::abs(seg.n - gWorld.camPos[1]) + std::abs(seg.o - gWorld.camPos[2]);
            ++count;
        }
    }

    int32_t found = 0;
    for (int32_t i = 0; i < 15 && found < gWorld.effectCount; ++i) {
        const auto& eff = gWorld.effects[static_cast<size_t>(i)];
        if (eff[4] == 0) continue;
        ++found;
        if (eff[5] == sectorIdx) {
            gWorld.drawOrderBuf[static_cast<size_t>(count)] = i + effectBase;
            gWorld.drawMaskBuf[static_cast<size_t>(count)] =
                std::abs(eff[0] - gWorld.camPos[0]) + std::abs(eff[1] - gWorld.camPos[1]) + std::abs(eff[2] - gWorld.camPos[2]);
            ++count;
        }
    }

    found = 0;
    for (int32_t i = 0; i < 50 && found < gWorld.projectileCount; ++i) {
        const auto& proj = gWorld.projectiles[static_cast<size_t>(i)];
        if (proj[6] == 0) continue;
        ++found;
        if (proj[7] == sectorIdx) {
            gWorld.drawOrderBuf[static_cast<size_t>(count)] = i + projBase;
            gWorld.drawMaskBuf[static_cast<size_t>(count)] =
                std::abs(proj[0] - gWorld.camPos[0]) + std::abs(proj[1] - gWorld.camPos[1]) + std::abs(proj[2] - gWorld.camPos[2]);
            ++count;
        }
    }

    if (count > 1) {
        CollisionPhysics::quicksortDepths(gWorld.drawMaskBuf.data(), gWorld.drawOrderBuf.data(), 0, count - 1);
    }
    return count;
}

void SceneRenderer3D::renderSectorEntities(const std::array<std::array<int32_t, 3>, 5>& clipPlanes,
                                           int32_t entityCount) {
    const int32_t segBase = gWorld.unitCount;
    const int32_t effectBase = segBase + gWorld.meshSegmentCount;
    const int32_t projBase = effectBase + 15;

    int32_t cyaw = CollisionPhysics::cos360[static_cast<size_t>(gWorld.camYaw)];
    int32_t syaw = CollisionPhysics::sin360[static_cast<size_t>(gWorld.camYaw)];
    int32_t cpitch = CollisionPhysics::cos360[static_cast<size_t>(gWorld.camPitch)];
    int32_t spitch = CollisionPhysics::sin360[static_cast<size_t>(gWorld.camPitch)];

    auto* eA = gWorld.tempVertsA.data();
    auto* eB = gWorld.tempVertsB.data();

    for (int32_t k = entityCount - 1; k >= 0; --k) {
        int32_t code = gWorld.drawOrderBuf[static_cast<size_t>(k)];
        int16_t* facePtr = nullptr;
        int32_t faceCount = 0;
        bool isUnit = false;
        bool isAlpha = false;
        bool backfaceCull = false;
        int32_t unitIdx = 0;

        if (code >= projBase) {
            int32_t pIdx = code - projBase;
            const auto& proj = gWorld.projectiles[static_cast<size_t>(pIdx)];
            if (proj[9] <= -2000) {
                if (proj[9] > -2020) {
                    SoftwareRasterizer::drawBillboardSprite(-proj[9] - 2000, proj[0], proj[1], proj[2], clipPlanes);
                    continue;
                }
                MeshSegment tmp{};
                int32_t objId = -proj[9] - 2000;
                if (objId > 58) objId -= 49;
                tmp.t = static_cast<int8_t>(objId);
                tmp.b = gWorld.wallSprites[static_cast<size_t>(objId)].b;
                tmp.a = gWorld.wallSprites[static_cast<size_t>(objId)].a;
                tmp.m = proj[0];
                tmp.n = proj[1];
                tmp.o = proj[2];
                tmp.p = (objId == 58) ? 0 : proj[11];
                tmp.q = static_cast<int16_t>(proj[10]);
                CollisionPhysics::transformMeshRotated(tmp, 0);
                facePtr = tmp.b.data();
                faceCount = static_cast<int32_t>(tmp.b.size() >> 4);
                backfaceCull = true;
            } else if (proj[9] > 1) {
                SoftwareRasterizer::drawParticle(proj.data(), clipPlanes);
                continue;
            } else {
                MeshSegment tmp{};
                tmp.t = static_cast<int8_t>(56 + proj[9]);
                tmp.b = gWorld.wallSprites[static_cast<size_t>(tmp.t)].b;
                tmp.a = gWorld.wallSprites[static_cast<size_t>(tmp.t)].a;
                tmp.m = proj[0];
                tmp.n = proj[1];
                tmp.o = proj[2];
                tmp.p = 359 - (proj[11] >> 16);
                tmp.q = static_cast<int16_t>(359 - (proj[11] & 0xFFFF));
                CollisionPhysics::transformMeshFlipped(tmp);
                facePtr = tmp.b.data();
                faceCount = static_cast<int32_t>(tmp.b.size() >> 4);
                backfaceCull = (proj[9] != 0);
            }
        } else if (code >= effectBase) {
            int32_t eIdx = code - effectBase;
            const auto& eff = gWorld.effects[static_cast<size_t>(eIdx)];
            static const int32_t kEffSprites[11][4] = {
                {3, 2, 1, 0}, {6, 6, 6, 6}, {4, 4, 4, 4}, {5, 5, 5, 5}, {8, 7, 7, 7},
                {9, 9, 9, 9}, {10, 10, 10, 10}, {11, 11, 11, 11}, {12, 12, 12, 12},
                {13, 13, 13, 13}, {8, 8, 7, 7}
            };
            int32_t sprId = kEffSprites[eff[3]][std::max(0, eff[4] - 1) & 3];
            SoftwareRasterizer::drawBillboardSprite(sprId, eff[0], eff[1], eff[2], clipPlanes);
            continue;
        } else if (code >= segBase) {
            int32_t sIdx = code - segBase;
            MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(sIdx)];
            if (frustumCullMesh(clipPlanes, seg)) continue;
            CollisionPhysics::transformMeshRotated(seg, 0);
            facePtr = seg.b.data();
            faceCount = static_cast<int32_t>(seg.b.size() >> 4);
            isAlpha = seg.s;
            backfaceCull = seg.d;
        } else {
            unitIdx = code;
            PlayerUnit& u = gWorld.units[static_cast<size_t>(unitIdx)];
            if (u.f.empty()) continue;
            int32_t modelIdx = (u.O != 0) ? u.O : 1;
            faceCount = gWorld.sectorRooms[static_cast<size_t>(modelIdx)].k;
            CollisionPhysics::transformUnitModel(u);

            if (!u.l && u.O < 3 && u.R && u.Q != 0) {
                MeshSegment weaponSeg{};
                attachWeaponToUnit(weaponSeg, u);
                weaponSeg.p = 0;
                weaponSeg.q = static_cast<int16_t>(359 - u.E);
                weaponSeg.t = static_cast<int8_t>(u.Q + 51);
                weaponSeg.b = gWorld.wallSprites[static_cast<size_t>(weaponSeg.t)].b;
                weaponSeg.a = gWorld.wallSprites[static_cast<size_t>(weaponSeg.t)].a;
                int32_t vertBase = gWorld.sectorRooms[static_cast<size_t>(modelIdx)].j;
                CollisionPhysics::transformMeshRotated(weaponSeg, vertBase);
                int32_t wFaces = static_cast<int32_t>(weaponSeg.b.size() >> 4);
                size_t dstOff = static_cast<size_t>(faceCount << 4);
                int16_t vShift = static_cast<int16_t>(vertBase * 3);
                if (dstOff + static_cast<size_t>(wFaces << 4) <= u.f.size()) {
                    for (int32_t wf = 0; wf < wFaces; ++wf) {
                        size_t src = static_cast<size_t>(wf << 4);
                        std::memcpy(&u.f[dstOff], &weaponSeg.b[src], 16 * sizeof(int16_t));
                        u.f[dstOff + 0] = static_cast<int16_t>(u.f[dstOff + 0] + vShift);
                        u.f[dstOff + 1] = static_cast<int16_t>(u.f[dstOff + 1] + vShift);
                        u.f[dstOff + 2] = static_cast<int16_t>(u.f[dstOff + 2] + vShift);
                        dstOff += 16;
                    }
                    faceCount += wFaces;
                }
            }

            facePtr = u.f.data();
            isUnit = true;
            backfaceCull = true;
        }

        if (!facePtr || faceCount <= 0) continue;
        if (isUnit) {
            CollisionPhysics::sortFaces(facePtr, 0, gWorld.scratchVerts.data(), faceCount);
        } else {
            gWorld.activeTex = facePtr[9];
            CollisionPhysics::sortFaces(facePtr, static_cast<size_t>(faceCount << 4), gWorld.scratchVerts.data(), faceCount);
        }

        for (int32_t f = faceCount - 1; f >= 0; --f) {
            size_t off = static_cast<size_t>(gWorld.sortIndices[static_cast<size_t>(f)] << 4);
            if (backfaceCull) {
                int32_t nx = facePtr[off + 13];
                int32_t ny = facePtr[off + 14];
                int32_t nz = facePtr[off + 15];
                int32_t rx = (nx * cyaw - ny * syaw) >> 16;
                int32_t ry = (nx * syaw + ny * cyaw) >> 16;
                int32_t rz = (nz * cpitch - ry * spitch) >> 16;
                ry = (nz * spitch + ry * cpitch) >> 16;
                facePtr[off + 13] = static_cast<int16_t>(rx);
                facePtr[off + 14] = static_cast<int16_t>(ry);
                facePtr[off + 15] = static_cast<int16_t>(rz);

                int32_t v0 = facePtr[off + 0];
                if (static_cast<int64_t>(rx) * gWorld.scratchVerts[static_cast<size_t>(v0 + 0)] +
                    static_cast<int64_t>(ry) * gWorld.scratchVerts[static_cast<size_t>(v0 + 1)] +
                    static_cast<int64_t>(rz) * gWorld.scratchVerts[static_cast<size_t>(v0 + 2)] <= 0) {
                    continue;
                }
            }

            for (int v = 0; v < 3; ++v) {
                int32_t vi = facePtr[off + static_cast<size_t>(v)];
                eA[v].a = gWorld.scratchVerts[static_cast<size_t>(vi + 0)];
                eA[v].b = gWorld.scratchVerts[static_cast<size_t>(vi + 1)];
                eA[v].c = gWorld.scratchVerts[static_cast<size_t>(vi + 2)];
                eA[v].f = facePtr[off + 3 + static_cast<size_t>(v * 2)];
                eA[v].h = facePtr[off + 4 + static_cast<size_t>(v * 2)];
            }

            int clipped = PortalClipper::clip5Planes(eB, eA, clipPlanes);
            if (clipped <= 2) continue;

            if (isUnit) {
                gWorld.activeTex = facePtr[off + 9];
                if (gWorld.activeTex > 6) {
                    for (int t = 1; t + 1 < clipped; ++t) {
                        SoftwareRasterizer::drawPerspTriangle(eB[0], eB[t], eB[t + 1]);
                    }
                } else {
                    gWorld.activeTex = gWorld.units[static_cast<size_t>(unitIdx)].M;
                    for (int t = 1; t + 1 < clipped; ++t) {
                        SoftwareRasterizer::drawAffineOpaque256(eB[0], eB[t], eB[t + 1]);
                    }
                }
            } else if (gWorld.activeTex > 6) {
                if (isAlpha) {
                    for (int t = 1; t + 1 < clipped; ++t) {
                        SoftwareRasterizer::drawPerspTriangle(eB[0], eB[t], eB[t + 1]);
                    }
                } else {
                    for (int t = 1; t + 1 < clipped; ++t) {
                        SoftwareRasterizer::drawAffineAlpha128(eB[0], eB[t], eB[t + 1]);
                    }
                }
            } else {
                for (int t = 1; t + 1 < clipped; ++t) {
                    SoftwareRasterizer::drawAffineOpaque256(eB[0], eB[t], eB[t + 1]);
                }
            }
        }

        if (isUnit) {
            updateUnitScreenVisibility(unitIdx);
        }
        SoftwareRasterizer::triCount = 0;
    }
}

void SceneRenderer3D::renderSector(int32_t sectorIdx, std::array<std::array<int32_t, 3>, 5> clipPlanes) {
    if (clipPlanes[1][2] > 126) clipPlanes[1][2] = 126;
    if (clipPlanes[2][2] > 126) clipPlanes[2][2] = 126;
    if (clipPlanes[3][2] > kHalfW) clipPlanes[3][2] = kHalfW;
    if (clipPlanes[4][2] > kHalfW + 1) clipPlanes[4][2] = kHalfW + 1;

    renderSectorGeometry(sectorIdx, clipPlanes);
    int32_t count = gatherAndSortEntities(sectorIdx);
    renderSectorEntities(clipPlanes, count);
}

void SceneRenderer3D::drawRleBipSprite(uint32_t* fb, int32_t texIdx, int32_t xRatio, int32_t yRatio) {
    if (!fb || texIdx < 0 || static_cast<size_t>(texIdx) >= gWorld.weaponPixels.size()) return;
    const auto& pal = gWorld.weaponPalettes[static_cast<size_t>(texIdx)];
    const auto& rle = gWorld.weaponPixels[static_cast<size_t>(texIdx)];
    if (pal.empty() || rle.empty()) return;

    int32_t w = gWorld.weaponMeta[static_cast<size_t>(texIdx)][0];
    int32_t h = gWorld.weaponMeta[static_cast<size_t>(texIdx)][1];
    int32_t rawW = w;
    int32_t y0 = kView3dH - ((yRatio * h) >> 8) - 2;
    int32_t x0 = (kScreenW - 240) + ((xRatio * (240 - w)) >> 8);

    if (x0 >= kScreenW || x0 + w < 0 || y0 >= kView3dH || y0 + h < 0) return;

    int32_t light = std::max<int16_t>(30, gWorld.units.empty() ? int16_t(255) : gWorld.units[0].u);
    for (size_t i = 0; i < pal.size() && i < gWorld.weaponPalScratch.size(); ++i) {
        gWorld.weaponPalScratch[i] = static_cast<int32_t>(scaleRgb(pal[i], light));
    }

    int32_t startX = 0;
    int32_t startY = 0;
    int32_t rowAdvance = kScreenW - w;
    if (x0 < 0) {
        startX = -x0;
        rowAdvance -= x0;
        x0 = 0;
    }
    if (y0 < 0) {
        startY = -y0;
        y0 = 0;
    }
    if (x0 + w > kScreenW) {
        w = kScreenW - x0;
        rowAdvance = kScreenW - w;
    }
    if (y0 + h > kView3dH) {
        h = kView3dH - y0;
    }

    size_t rlePos = 0;
    int32_t runLeft = 0;
    int32_t curColor = 0;
    int32_t dst = y0 * kScreenW + x0;

    for (int32_t y = startY; y < h; ++y) {
        for (int32_t x = startX; x < w; ++x) {
            if (runLeft == 0) {
                if (rlePos >= rle.size()) break;
                int8_t b = static_cast<int8_t>(rle[rlePos]);
                if (b < 0) {
                    runLeft = -b;
                    ++rlePos;
                }
                if (rlePos >= rle.size()) break;
                curColor = gWorld.weaponPalScratch[rle[rlePos++]];
                if (curColor == 0 && runLeft > 0) {
                    if (x + runLeft < rawW) {
                        dst += runLeft + 1;
                        x += runLeft;
                        runLeft = 0;
                        continue;
                    }
                    runLeft = runLeft - (rawW - x) + 1;
                    dst += rawW - x;
                    break;
                }
            } else {
                if (curColor == 0 && runLeft > 0 && x + runLeft <= rawW) {
                    dst += runLeft;
                    x += runLeft - 1;
                    runLeft = 0;
                    continue;
                }
                --runLeft;
            }
            if (curColor != 0 && dst >= 0 && dst < kScreenW * kView3dH) {
                fb[dst] = static_cast<uint32_t>(curColor);
            }
            ++dst;
        }
        dst += rowAdvance;
    }
}

void SceneRenderer3D::drawFirstPersonWeapon() {
    int32_t w = gWorld.activeWeapon;
    if (w == 0) return;
    int32_t xRatio = kWeaponPos[static_cast<size_t>(w << 1)] + gWorld.weaponBobX;
    int32_t yRatio = kWeaponPos[static_cast<size_t>((w << 1) + 1)] + gWorld.weaponBobY;

    if (w == 1 && gWorld.weaponFlashFrame != 0 && !gWorld.weaponPixels[5].empty()) w = 5;
    if (w == 2) {
        int32_t alt = kWeaponReloadVariant[static_cast<size_t>(gWorld.weaponAnimFrame)];
        if (!gWorld.weaponPixels[static_cast<size_t>(w + alt)].empty()) w += alt;
        xRatio = kWeaponReloadPos[static_cast<size_t>(gWorld.weaponAnimFrame << 1)];
        yRatio = kWeaponReloadPos[static_cast<size_t>((gWorld.weaponAnimFrame << 1) + 1)];
    }
    if (w == 3 && gWorld.weaponFlashFrame != 0 && !gWorld.weaponPixels[7].empty()) w = 7;
    if (w == 6) {
        int32_t alt = kWeaponReloadVariant[static_cast<size_t>(gWorld.weaponAnimFrame)];
        w += alt;
        xRatio = kWeaponReloadPos[static_cast<size_t>(gWorld.weaponAnimFrame << 1)];
        yRatio = kWeaponReloadPos[static_cast<size_t>((gWorld.weaponAnimFrame << 1) + 1)];
    }

    if (gWorld.weaponDrawShift > 0) {
        yRatio = std::abs(4 - gWorld.weaponDrawShift) << 6;
    } else {
        yRatio -= gWorld.weaponKick << 2;
    }

    int32_t idx2 = (gWorld.weaponBobIdx << 1) % 360;
    int32_t idx3 = (gWorld.weaponBobIdx * 3) % 360;
    yRatio -= 13 + ((CollisionPhysics::cos360[static_cast<size_t>(idx3)] * 12) >> 16);
    xRatio += 13 + ((CollisionPhysics::sin360[static_cast<size_t>(idx2)] * 12) >> 16);

    xRatio = std::clamp(xRatio, 0, 256);
    yRatio = std::clamp(yRatio, 0, 256);

    if (w == 5) {
        int32_t fx = std::max(0, xRatio - kFlashOffA[static_cast<size_t>(gWorld.weaponFlashFrame << 1)]);
        int32_t fy = std::max(0, yRatio - kFlashOffA[static_cast<size_t>((gWorld.weaponFlashFrame << 1) + 1)]);
        drawRleBipSprite(gWorld.framePixels, 10, fx, fy);
    }
    if (w == 7) {
        int32_t fx = std::max(0, xRatio - kFlashOffB[static_cast<size_t>(gWorld.weaponFlashFrame << 1)]);
        int32_t fy = std::max(0, yRatio - kFlashOffB[static_cast<size_t>((gWorld.weaponFlashFrame << 1) + 1)]);
        drawRleBipSprite(gWorld.framePixels, 11, fx, fy);
    }
    drawRleBipSprite(gWorld.framePixels, w, xRatio, yRatio);
}

void SceneRenderer3D::renderScene(Surface& target) {
    if (gWorld.sectors.empty()) return;
    target.clear(0xFF000000u);
    gWorld.framePixels = target.px.data() + kView3dTop * target.w;

    for (auto& q : gWorld.portals) {
        q.e = false;
    }
    gWorld.portalQueueCount = 0;

    std::array<std::array<int32_t, 3>, 5> portalClip{{
        {{0, 0, 1}},
        {{0, -gWorld.focalLen, 0}},
        {{0, gWorld.focalLen, 0}},
        {{gWorld.focalLen, 0, 0}},
        {{-gWorld.focalLen, 0, 0}},
    }};

    traversePortals({126, 127, kHalfW, kHalfW + 1}, gWorld.camSector);

    for (int32_t i = gWorld.portalQueueCount - 5; i >= 0; i -= 5) {
        size_t pos = static_cast<size_t>(i);
        int32_t secId = gWorld.sectorQueue[pos + 4];
        if (secId < 0) continue;
        portalClip[1][2] = gWorld.sectorQueue[pos + 0];
        portalClip[2][2] = gWorld.sectorQueue[pos + 1];
        portalClip[3][2] = gWorld.sectorQueue[pos + 2];
        portalClip[4][2] = gWorld.sectorQueue[pos + 3];
        renderSector(secId, portalClip);
    }

    renderSector(gWorld.camSector, gWorld.frustumPlanes);
    gWorld.portalQueueCount = 0;

    if (!gWorld.cutsceneMode && !gWorld.units.empty() && !gWorld.units[0].l) {
        drawFirstPersonWeapon();
    }
}

}  // namespace c3d
