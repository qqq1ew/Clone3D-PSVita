// rasterizer.h - Port of Net Lizard class `l` (SoftwareRasterizer).
#pragma once

#include "scene_types.h"

#include <array>
#include <cstdint>

namespace c3d {

class SoftwareRasterizer {
public:
    static int32_t triCount; // l.a
    static int16_t flags;    // l.b

    // l.a(e, e, e) -> perspective-correct 16px-subdivided shaded textured triangle (128x128).
    static void drawPerspTriangle(TransformVertex& v0, TransformVertex& v1, TransformVertex& v2);

    // l.b(e, e, e) -> affine alpha-keyed 128x128 textured triangle.
    static void drawAffineAlpha128(TransformVertex& v0, TransformVertex& v1, TransformVertex& v2);

    // l.c(e, e, e) -> affine opaque 256x256 textured triangle.
    static void drawAffineOpaque256(TransformVertex& v0, TransformVertex& v1, TransformVertex& v2);

    // l.a(int[], int[][]) -> 3D frustum-clipped particle square.
    static void drawParticle(const int32_t* proj, const std::array<std::array<int32_t, 3>, 5>& clipPlanes);

    // l.a(int, int, int, int, int[][]) -> 3D frustum-clipped translucent billboard sprite.
    static void drawBillboardSprite(int32_t spriteIdx,
                                    int32_t wx,
                                    int32_t wy,
                                    int32_t wz,
                                    const std::array<std::array<int32_t, 3>, 5>& clipPlanes);
};

}  // namespace c3d
