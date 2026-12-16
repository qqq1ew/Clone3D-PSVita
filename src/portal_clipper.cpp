// portal_clipper.cpp - Port of Net Lizard class `j` fixed-point frustum clipping.
#include "portal_clipper.h"
#include "world_state.h"

#include <utility>

namespace c3d {

namespace {

inline int32_t lookupInv18(int32_t delta) {
    if (delta <= 0) return gWorld.invTable[0];
    size_t idx = static_cast<size_t>(delta);
    if (idx < gWorld.invTable.size()) return gWorld.invTable[idx];
    return static_cast<int32_t>((1 << 18) / delta);
}

inline void copyClippedVertex(TransformVertex& out, const TransformVertex& in) {
    out.a = in.a;
    out.b = in.b;
    out.c = in.c;
    out.f = in.f;
    out.h = in.h;
}

inline void interpClippedVertex(TransformVertex& out,
                                const TransformVertex& v0,
                                const TransformVertex& v1,
                                int64_t w0,
                                int64_t w1) {
    out.a = static_cast<int32_t>((static_cast<int64_t>(v0.a) * w0 + static_cast<int64_t>(v1.a) * w1) >> 18);
    out.b = static_cast<int32_t>((static_cast<int64_t>(v0.b) * w0 + static_cast<int64_t>(v1.b) * w1) >> 18);
    out.c = static_cast<int32_t>((static_cast<int64_t>(v0.c) * w0 + static_cast<int64_t>(v1.c) * w1) >> 18);
    out.f = static_cast<int16_t>((static_cast<int64_t>(v0.f) * w0 + static_cast<int64_t>(v1.f) * w1) >> 18);
    out.h = static_cast<int16_t>((static_cast<int64_t>(v0.h) * w0 + static_cast<int64_t>(v1.h) * w1) >> 18);
}

}  // namespace

int PortalClipper::clip5Planes(TransformVertex* dst,
                               TransformVertex* src,
                               const std::array<std::array<int32_t, 3>, 5>& planes) {
    int32_t zOffset = -2097152;
    int32_t count = 3;
    int32_t outCount = 0;

    TransformVertex* curDst = dst;
    TransformVertex* curSrc = src;

    for (int plane = 0; plane < 5; ++plane) {
        const int32_t nx = planes[static_cast<size_t>(plane)][0];
        const int32_t ny = planes[static_cast<size_t>(plane)][1];
        const int32_t nz = planes[static_cast<size_t>(plane)][2];
        outCount = 0;
        int32_t wrapBase = count * 9;

        for (int32_t i = 0; i < count; ++i) {
            const TransformVertex& v0 = curSrc[i];
            const TransformVertex& v1 = curSrc[gWorld.polyWrap[static_cast<size_t>(wrapBase++)]];

            const int32_t d0 = static_cast<int32_t>(
                (static_cast<int64_t>(v0.a) * nx +
                 static_cast<int64_t>(v0.b) * ny +
                 static_cast<int64_t>(v0.c + zOffset) * nz) >> 22);
            const int32_t d1 = static_cast<int32_t>(
                (static_cast<int64_t>(v1.a) * nx +
                 static_cast<int64_t>(v1.b) * ny +
                 static_cast<int64_t>(v1.c + zOffset) * nz) >> 22);

            if (d0 >= 0) {
                copyClippedVertex(curDst[outCount], v0);
                outCount = static_cast<int32_t>(static_cast<int8_t>(outCount + 1));
            }

            int64_t w0 = 0;
            int64_t w1 = 0;
            if (d1 - d0 > 0) {
                int32_t inv = lookupInv18(d1 - d0);
                w0 = static_cast<int64_t>(d1) * inv;
                w1 = static_cast<int64_t>(-d0) * inv;
            } else {
                int32_t inv = lookupInv18(d0 - d1);
                w0 = static_cast<int64_t>(-d1) * inv;
                w1 = static_cast<int64_t>(d0) * inv;
            }

            if ((d0 > 0 && d1 < 0) || (d1 > 0 && d0 < 0)) {
                interpClippedVertex(curDst[outCount], v0, v1, w0, w1);
                outCount = static_cast<int32_t>(static_cast<int8_t>(outCount + 1));
            }
        }

        if (outCount == 0) {
            return 0;
        }
        if (plane == 0) {
            zOffset = 0;
        }
        std::swap(curDst, curSrc);
        count = outCount;
    }

    return outCount;
}

int PortalClipper::clipSidePlane(TransformVertex* dst,
                                 const TransformVertex* src,
                                 int32_t n2,
                                 int32_t n3,
                                 bool useY,
                                 int32_t axisSign) {
    int32_t outCount = 0;
    const int32_t wrapBase = n3 * 9;
    const int32_t focalCoeff = gWorld.focalLen * axisSign;

    for (int32_t i = 0; i < n3; ++i) {
        const TransformVertex& v0 = src[i];
        const TransformVertex& v1 = src[gWorld.polyWrap[static_cast<size_t>(wrapBase + i)]];

        const int32_t axis0 = useY ? v0.b : v0.a;
        const int32_t axis1 = useY ? v1.b : v1.a;

        const int32_t d0 = static_cast<int32_t>(
            (static_cast<int64_t>(axis0) * focalCoeff + static_cast<int64_t>(v0.c) * n2) >> 24);
        const int32_t d1 = static_cast<int32_t>(
            (static_cast<int64_t>(axis1) * focalCoeff + static_cast<int64_t>(v1.c) * n2) >> 24);

        if (d0 >= 0) {
            copyClippedVertex(dst[outCount], v0);
            ++outCount;
        }

        int64_t w0 = 0;
        int64_t w1 = 0;
        if (d1 - d0 > 0) {
            int32_t inv = lookupInv18(d1 - d0);
            w0 = static_cast<int64_t>(d1) * inv;
            w1 = static_cast<int64_t>(-d0) * inv;
        } else {
            int32_t inv = lookupInv18(d0 - d1);
            w0 = static_cast<int64_t>(-d1) * inv;
            w1 = static_cast<int64_t>(d0) * inv;
        }

        if ((d0 > 0 && d1 < 0) || (d1 > 0 && d0 < 0)) {
            interpClippedVertex(dst[outCount], v0, v1, w0, w1);
            ++outCount;
        }
    }

    return outCount;
}

}  // namespace c3d
