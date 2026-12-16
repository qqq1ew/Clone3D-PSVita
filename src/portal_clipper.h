// portal_clipper.h - Port of Net Lizard class `j` clipping routines (PortalClipper).
#pragma once

#include "scene_types.h"

#include <array>
#include <cstdint>

namespace c3d {

class PortalClipper {
public:
    // j.a(e[], e[], int[][]) -> clip triangle/quad against 5 frustum planes.
    // Final clipped vertices end up in `dst` (odd number of ping-pong passes).
    static int clip5Planes(TransformVertex* dst,
                           TransformVertex* src,
                           const std::array<std::array<int32_t, 3>, 5>& planes);

    // Unified side-frustum plane clipper (j.a, j.b, j.c, j.d).
    static int clipSidePlane(TransformVertex* dst,
                             const TransformVertex* src,
                             int32_t n2,
                             int32_t n3,
                             bool useY,
                             int32_t axisSign);

    static int clipLeft(TransformVertex* dst, const TransformVertex* src, int32_t n2, int32_t n3) {
        return clipSidePlane(dst, src, n2, n3, false, -1);
    }
    static int clipBottom(TransformVertex* dst, const TransformVertex* src, int32_t n2, int32_t n3) {
        return clipSidePlane(dst, src, n2, n3, true, -1);
    }
    static int clipRight(TransformVertex* dst, const TransformVertex* src, int32_t n2, int32_t n3) {
        return clipSidePlane(dst, src, n2, n3, false, 1);
    }
    static int clipTop(TransformVertex* dst, const TransformVertex* src, int32_t n2, int32_t n3) {
        return clipSidePlane(dst, src, n2, n3, true, 1);
    }
};

}  // namespace c3d
