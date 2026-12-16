// scene_renderer.h - Port of Net Lizard 3D portal traversal and scene renderer (`f.java`).
#pragma once

#include "gfx.h"
#include "scene_types.h"

#include <array>
#include <cstdint>

namespace c3d {

class SceneRenderer3D {
public:
    // Full 3D scene pass: f.a(int[]) -> traverse portals, render visible sectors back-to-front, weapon & overlays.
    static void renderScene(Surface& target);

    // Portal visibility traversal: f.a(int[], int) & f.a(int[], int, int[], int)
    static void traversePortals(const std::array<int32_t, 4>& clipRect, int32_t sectorIdx);
    static int32_t testPortal(const std::array<int32_t, 4>& clipRect, int32_t portalIdx, int32_t sectorIdx);

    // Sector rendering: f.a(int, int[][]) -> walls/floors + sorted entities/objects/particles
    static void renderSector(int32_t sectorIdx, std::array<std::array<int32_t, 3>, 5> clipPlanes);

    // First-person weapon RLE blitter: f.u() & f.a(int[], int, int, int)
    static void drawFirstPersonWeapon();
    static void drawRleBipSprite(uint32_t* fb, int32_t texIdx, int32_t xRatio, int32_t yRatio);

private:
    static void renderSectorGeometry(int32_t sectorIdx, const std::array<std::array<int32_t, 3>, 5>& clipPlanes);
    static void renderSectorEntities(const std::array<std::array<int32_t, 3>, 5>& clipPlanes, int32_t entityCount);
    static int32_t gatherAndSortEntities(int32_t sectorIdx);
    static bool frustumCullMesh(const std::array<std::array<int32_t, 3>, 5>& clipPlanes, const MeshSegment& seg);
    static void attachWeaponToUnit(MeshSegment& weaponSeg, const PlayerUnit& unit);
    static void updateUnitScreenVisibility(int32_t unitIdx);
};

}  // namespace c3d
