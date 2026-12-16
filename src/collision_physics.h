// collision_physics.h - Port of Net Lizard class `g` (fixed-point trig LUTs, 3D transforms, and collision physics).
#pragma once

#include "scene_types.h"

#include <array>
#include <cstdint>

namespace c3d {

class CollisionPhysics {
public:
    // 16.16 fixed-point cosine and sine lookup tables (0..359 degrees): g.a, g.e
    static const std::array<int32_t, 360> cos360;
    static const std::array<int32_t, 360> sin360;

    // Entity type tables (O = 0..4): g.b, g.f, g.g, g.c
    static const std::array<std::array<int32_t, 4>, 5> speedCaps;
    static const std::array<int32_t, 5> radiiInt;
    static const std::array<int32_t, 5> radiiFixed;
    static const std::array<int32_t, 5> radiiSq;

    // Random helper: g.a(int)
    static int32_t randomInt(int32_t bound);
    // Angle jitter: g.a(int, int)
    static int32_t jitterAngle(int32_t angle, int32_t spread);
    // Pack 2 signed bytes into 16-bit key: g.b(int, int)
    static int32_t packBytePair(int32_t lo, int32_t hi);

    // 3D fixed-point transforms & projection
    static void computeForwardDir(int32_t* outVec, int32_t pitch, int32_t yaw);          // g.a(int[], int, int)
    static void projectVertex(TransformVertex& v);                                       // g.a(e)
    static void transformWorldPoint(TransformVertex& v);                                 // g.b(e)
    static void transformLevelVertices(const int16_t* verts, int32_t count);             // g.a(short[], int)
    static void transformMeshRotated(MeshSegment& seg, int32_t vertOffset);              // g.a(h, int)
    static void transformMeshFlipped(MeshSegment& seg);                                  // g.b(h)
    static void transformUnitModel(PlayerUnit& unit);                                    // g.c(p)

    // Depth sort: g.a(int[], int[], int, int), g.a(short[], int[]), g.a(short[], int[], int)
    static void quicksortDepths(int32_t* keys, int32_t* vals, int32_t left, int32_t right);
    static void sortFaces(const int16_t* faces, size_t faceBytesLen, const int32_t* verts, int32_t count = -1);

    // Sector tracking & collision
    static void updateCameraSector();                                                    // g.a()
    static int8_t updateMeshSector(MeshSegment& seg);                                    // g.a(h)
    static bool updateProjectileSector(int32_t* proj);                                   // g.a(int[])
    static bool updateUnitSector(PlayerUnit& unit);                                      // g.a(p)
    static void pushApart(const PlayerUnit& source, int32_t targetIdx);                  // g.a(p, int)
    static void pushOutOfSector(PlayerUnit& unit, int32_t sectorIdx);                    // g.b(p, int)
    static void pushPointOutOfSector(int32_t* pos, int32_t sectorIdx);                   // g.a(int[], int)
    static bool slideMove(PlayerUnit& unit, int32_t speed);                              // g.c(p, int)
    static void stepUnitPhysics(PlayerUnit& unit);                                       // g.b(p)
    static void clearAllForces();                                                        // g.c()

    // Raycasting & portal traversal
    static int32_t raycastSectorPlanes(int32_t sectorIdx, const TransformVertex& start, TransformVertex& end); // g.a(int, e, e)
    static int32_t raycastPortal(int32_t sectorIdx, TransformVertex& start, const TransformVertex& end, int32_t ignorePortal); // g.a(int, e, e, int)
    static bool segmentSphereTest(const TransformVertex& center, int32_t radiusSq, const TransformVertex& p0, TransformVertex& p1); // g.a(e, int, e, e)
    static int32_t raycastMeshBox(TransformVertex& origin, const TransformVertex& p0, TransformVertex& p1, const MeshSegment& seg); // g.a(e, e, e, h)
    static void fireHitscan(int32_t unitIdx);                                            // g.b(int)
    static void raycastCameraTarget();                                                   // g.b()

    // Projectiles / particles
    static void spawnProjectile(const int32_t* pos, const int32_t* dir, const int32_t* params); // g.a(int[], int[], int[])
    static void spawnParticle(const int32_t* pos, const int32_t* dir, const int32_t* params);   // g.b(int[], int[], int[])
};

}  // namespace c3d
