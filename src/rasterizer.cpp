// rasterizer.cpp - Port of Net Lizard class `l` (SoftwareRasterizer).
#include "rasterizer.h"
#include "collision_physics.h"
#include "gfx.h"
#include "world_state.h"

#include <algorithm>
#include <cstdlib>

namespace c3d {

int32_t SoftwareRasterizer::triCount = 0;
int16_t SoftwareRasterizer::flags = 0;

namespace {

inline int32_t ceilFixed16(int32_t val) {
    int32_t floored = (val >> 16) << 16;
    if (floored < val) return (floored >> 16) + 1;
    return floored >> 16;
}

inline int32_t lookupInv18(int32_t idx) {
    if (idx <= 0) return gWorld.invTable[0];
    size_t u = static_cast<size_t>(idx);
    if (u < gWorld.invTable.size()) return gWorld.invTable[u];
    return static_cast<int32_t>((1 << 18) / idx);
}

inline int32_t lookupInv16(int32_t idx) {
    if (idx <= 0) return gWorld.invSqrtTable[0];
    size_t u = static_cast<size_t>(idx);
    if (u < gWorld.invSqrtTable.size()) return gWorld.invSqrtTable[u];
    return static_cast<int32_t>((1 << 16) / idx);
}

inline uint32_t shadeRgb(int32_t rgb, int32_t shade) {
    uint32_t r = static_cast<uint32_t>(((rgb >> 16) & 0xFF) * shade >> 8);
    uint32_t g = static_cast<uint32_t>(((rgb >> 8) & 0xFF) * shade >> 8);
    uint32_t b = static_cast<uint32_t>((rgb & 0xFF) * shade >> 8);
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

void projectAndSortTriangle(TransformVertex*& v0, TransformVertex*& v1, TransformVertex*& v2) {
    auto proj = [](TransformVertex* v) {
        if (v->c == 0) return;
        v->d = static_cast<int16_t>(((static_cast<int64_t>(kHalfW) << 16) + static_cast<int64_t>(v->a) * INT64_C(0xF00000) / v->c) >> 16);
        v->e = static_cast<int16_t>((INT64_C(0x7E0000) - static_cast<int64_t>(v->b) * INT64_C(0xF00000) / v->c) >> 16);
    };
    proj(v0);
    proj(v1);
    proj(v2);
    if (v0->e > v1->e) std::swap(v0, v1);
    if (v0->e > v2->e) std::swap(v0, v2);
    if (v1->e > v2->e) std::swap(v1, v2);
}

void rasterizeAffineCommon(const TransformVertex& v0,
                           const TransformVertex& v1,
                           const TransformVertex& v2,
                           int32_t du,
                           int32_t dv,
                           int texShift,
                           uint32_t texMask,
                           bool alphaKey) {
    if (!gWorld.framePixels) return;
    if (static_cast<size_t>(gWorld.activeTex) >= gWorld.texPixels.size()) return;
    if (gWorld.texPixels[static_cast<size_t>(gWorld.activeTex)].empty() ||
        gWorld.texPalettes[static_cast<size_t>(gWorld.activeTex)].empty()) {
        return;
    }
    const uint8_t* tex = gWorld.texPixels[static_cast<size_t>(gWorld.activeTex)].data();
    const int32_t* pal = gWorld.texPalettes[static_cast<size_t>(gWorld.activeTex)].data();
    uint32_t* fb = gWorld.framePixels;

    int32_t x02 = v0.d << 16;
    int32_t x12 = v1.d << 16;
    int32_t x01 = v0.d << 16;
    int32_t u02 = v0.f << 16;
    int32_t u12 = v1.f << 16;
    int32_t u01 = v0.f << 16;
    int32_t w02 = v0.h << 16;
    int32_t w12 = v1.h << 16;
    int32_t w01 = v0.h << 16;

    const int32_t inv02 = lookupInv16(v2.e - v0.e);
    const int32_t inv01 = lookupInv16(v1.e - v0.e);
    const int32_t inv12 = lookupInv16(v2.e - v1.e);

    const int32_t dx02 = (v2.d - v0.d) * inv02;
    const int32_t dx01 = (v1.d - v0.d) * inv01;
    const int32_t dx12 = (v2.d - v1.d) * inv12;
    const int32_t du02 = (v2.f - v0.f) * inv02;
    const int32_t du01 = (v1.f - v0.f) * inv01;
    const int32_t du12 = (v2.f - v1.f) * inv12;
    const int32_t dv02 = (v2.h - v0.h) * inv02;
    const int32_t dv01 = (v1.h - v0.h) * inv01;
    const int32_t dv12 = (v2.h - v1.h) * inv12;

    auto drawSpan = [&](int32_t rowY, int32_t xStart, int32_t count, int32_t u, int32_t v) {
        if (rowY < 0 || rowY >= kView3dH || count <= 0) return;
        if (!alphaKey) ++count;
        if (xStart < 0) {
            const int32_t skip = -xStart;
            if (skip >= count) return;
            u += du * skip;
            v += dv * skip;
            count -= skip;
            xStart = 0;
        }
        if (xStart >= kScreenW) return;
        if (xStart + count > kScreenW) {
            count = kScreenW - xStart;
        }
        int32_t dstIdx = rowY * kScreenW + xStart;
        while (--count >= 0) {
            u += du;
            v += dv;
            uint32_t tIdx = (static_cast<uint32_t>((v >> 16) << texShift) +
                             static_cast<uint32_t>(u >> 16)) & texMask;
            int32_t c = pal[tex[tIdx]];
            if (!alphaKey || c != 0) {
                fb[dstIdx] = 0xFF000000u | static_cast<uint32_t>(c);
            }
            ++dstIdx;
        }
    };

    int32_t y = v0.e;
    if (dx02 < dx01) {
        while (y <= v1.e) {
            drawSpan(y, x02 >> 16, ceilFixed16(x01 - x02), u02, w02);
            x02 += dx02;
            x01 += dx01;
            u02 += du02;
            w02 += dv02;
            ++y;
        }
    } else {
        while (y <= v1.e) {
            drawSpan(y, x01 >> 16, ceilFixed16(x02 - x01), u01, w01);
            x02 += dx02;
            x01 += dx01;
            u01 += du01;
            w01 += dv01;
            ++y;
        }
    }

    if (dx02 + x02 < dx12 + x12) {
        while (y < v2.e) {
            drawSpan(y, x02 >> 16, ceilFixed16(x12 - x02), u02, w02);
            x02 += dx02;
            x12 += dx12;
            u02 += du02;
            w02 += dv02;
            ++y;
        }
    } else {
        while (y < v2.e) {
            drawSpan(y, x12 >> 16, ceilFixed16(x02 - x12), u12, w12);
            x02 += dx02;
            x12 += dx12;
            u12 += du12;
            w12 += dv12;
            ++y;
        }
    }
}

void rasterizePerspHalf(int32_t yStart,
                        int32_t yEnd,
                        const TransformVertex& l0,
                        const TransformVertex& l1,
                        const TransformVertex& r0,
                        const TransformVertex& r1,
                        int32_t dudx,
                        int32_t dvdx,
                        int32_t dzdx) {
    if (!gWorld.framePixels || yStart >= yEnd) return;
    if (static_cast<size_t>(gWorld.activeTex) >= gWorld.texPixels.size()) return;
    if (gWorld.texPixels[static_cast<size_t>(gWorld.activeTex)].empty() ||
        gWorld.texPalettes[static_cast<size_t>(gWorld.activeTex)].empty()) {
        return;
    }

    const uint8_t* tex = gWorld.texPixels[static_cast<size_t>(gWorld.activeTex)].data();
    const int32_t* pal = gWorld.texPalettes[static_cast<size_t>(gWorld.activeTex)].data();
    uint32_t* fb = gWorld.framePixels;
    const int32_t shade = gWorld.lightLevel;

    const int32_t invL = lookupInv16(l1.e - l0.e);
    const int32_t invR = lookupInv16(r1.e - r0.e);

    const int32_t yBegin = std::max<int32_t>(0, yStart);
    const int32_t yFinish = std::min<int32_t>(kView3dH, yEnd);
    for (int32_t y = yBegin; y < yFinish; ++y) {
        int32_t tL = (y - l0.e) * invL;
        int32_t xl = l0.d + static_cast<int32_t>((static_cast<int64_t>(l1.d - l0.d) * tL) >> 16);
        int32_t uoz = l0.g + static_cast<int32_t>((static_cast<int64_t>(l1.g - l0.g) * tL) >> 16);
        int32_t voz = l0.i + static_cast<int32_t>((static_cast<int64_t>(l1.i - l0.i) * tL) >> 16);
        int32_t ooz = l0.m + static_cast<int32_t>((static_cast<int64_t>(l1.m - l0.m) * tL) >> 16);

        int32_t tR = (y - r0.e) * invR;
        int32_t xr = r0.d + static_cast<int32_t>((static_cast<int64_t>(r1.d - r0.d) * tR) >> 16);
        int32_t oozR = r0.m + static_cast<int32_t>((static_cast<int64_t>(r1.m - r0.m) * tR) >> 16);

        int32_t xCur = xl;
        int32_t dstIdx = y * kScreenW + xl;
        int32_t span = xr - xl;
        int32_t z = lookupInv18(ooz);
        int32_t u = uoz * z;
        int32_t v = voz * z;

        while (span >= 16) {
            ooz += dzdx;
            uoz += dudx;
            voz += dvdx;
            z = lookupInv18(ooz);
            int32_t uNext = uoz * z;
            int32_t vNext = voz * z;
            int32_t du = (uNext - u) >> 4;
            int32_t dv = (vNext - v) >> 4;
            for (int k = 0; k < 16; ++k) {
                if (static_cast<uint32_t>(xCur) < static_cast<uint32_t>(kScreenW)) {
                    int32_t c = pal[tex[((v >> 18) << 7 | (u >> 18)) & 0x3FFF]];
                    fb[dstIdx] = shadeRgb(c, shade);
                }
                ++xCur;
                ++dstIdx;
                u += du;
                v += dv;
            }
            span -= 16;
            u = uNext;
            v = vNext;
        }

        if (span > 0) {
            int32_t zEnd = lookupInv18(oozR);
            int32_t invSpan = lookupInv16(span);
            int32_t uozR = r0.g + static_cast<int32_t>((static_cast<int64_t>(r1.g - r0.g) * tR) >> 16);
            int32_t vozR = r0.i + static_cast<int32_t>((static_cast<int64_t>(r1.i - r0.i) * tR) >> 16);
            int32_t du = static_cast<int32_t>((static_cast<int64_t>(uozR * zEnd - u) * invSpan) >> 16);
            int32_t dv = static_cast<int32_t>((static_cast<int64_t>(vozR * zEnd - v) * invSpan) >> 16);
            while (span-- > 0) {
                if (static_cast<uint32_t>(xCur) < static_cast<uint32_t>(kScreenW)) {
                    int32_t c = pal[tex[((v >> 18) << 7 | (u >> 18)) & 0x3FFF]];
                    fb[dstIdx] = shadeRgb(c, shade);
                }
                ++xCur;
                ++dstIdx;
                u += du;
                v += dv;
            }
        }
    }
}

}  // namespace

void SoftwareRasterizer::drawPerspTriangle(TransformVertex& a, TransformVertex& b, TransformVertex& c) {
    TransformVertex* v0 = &a;
    TransformVertex* v1 = &b;
    TransformVertex* v2 = &c;
    projectAndSortTriangle(v0, v1, v2);

    auto initPerspVert = [](TransformVertex* v) {
        int32_t z16 = v->c >> 16;
        v->m = (z16 < 0) ? -lookupInv18(-z16) : lookupInv18(z16);
        v->g = v->f * v->m;
        v->i = v->h * v->m;
    };
    initPerspVert(v0);
    initPerspVert(v1);
    initPerspVert(v2);

    int32_t tSplit = (v1->e - v0->e) * lookupInv16(v2->e - v0->e);
    int32_t dxMid = v0->d + static_cast<int32_t>((static_cast<int64_t>(v2->d - v0->d) * tSplit) >> 16) - v1->d;

    int32_t dudx = 0, dvdx = 0, dzdx = 0;
    int32_t sign = (dxMid < 0) ? -1 : 1;
    int32_t invDx = lookupInv16(dxMid < 0 ? -dxMid : dxMid);
    dudx = sign * static_cast<int32_t>((static_cast<int64_t>(
        v0->g + static_cast<int32_t>((static_cast<int64_t>(v2->g - v0->g) * tSplit) >> 16) - v1->g) * invDx) >> 12);
    dvdx = sign * static_cast<int32_t>((static_cast<int64_t>(
        v0->i + static_cast<int32_t>((static_cast<int64_t>(v2->i - v0->i) * tSplit) >> 16) - v1->i) * invDx) >> 12);
    dzdx = sign * static_cast<int32_t>((static_cast<int64_t>(
        v0->m + static_cast<int32_t>((static_cast<int64_t>(v2->m - v0->m) * tSplit) >> 16) - v1->m) * invDx) >> 12);

    int32_t slope02 = (v2->d - v0->d) * lookupInv18(v2->e - v0->e);
    int32_t slope01 = (v1->d - v0->d) * lookupInv18(v1->e - v0->e);
    int32_t slope12 = (v2->d - v1->d) * lookupInv18(v2->e - v1->e);

    if (slope02 < slope01) {
        rasterizePerspHalf(v0->e, v1->e, *v0, *v2, *v0, *v1, dudx, dvdx, dzdx);
    } else {
        rasterizePerspHalf(v0->e, v1->e, *v0, *v1, *v0, *v2, dudx, dvdx, dzdx);
    }

    if (slope02 > slope12) {
        rasterizePerspHalf(v1->e, v2->e, *v0, *v2, *v1, *v2, dudx, dvdx, dzdx);
    } else {
        rasterizePerspHalf(v1->e, v2->e, *v1, *v2, *v0, *v2, dudx, dvdx, dzdx);
    }
}

void SoftwareRasterizer::drawAffineAlpha128(TransformVertex& a, TransformVertex& b, TransformVertex& c) {
    TransformVertex* v0 = &a;
    TransformVertex* v1 = &b;
    TransformVertex* v2 = &c;
    projectAndSortTriangle(v0, v1, v2);

    int32_t t = (v1->e - v0->e) * lookupInv16(v2->e - v0->e);
    int32_t dx = v0->d + ((v2->d - v0->d) * t >> 16) - v1->d;
    int32_t s = (dx < 0) ? -1 : 1;
    int32_t invDx = lookupInv16(dx < 0 ? -dx : dx);
    int32_t du = s * (v0->f + ((v2->f - v0->f) * t >> 16) - v1->f) * invDx;
    int32_t dv = s * (v0->h + ((v2->h - v0->h) * t >> 16) - v1->h) * invDx;
    rasterizeAffineCommon(*v0, *v1, *v2, du, dv, 7, 16383u, true);
}

void SoftwareRasterizer::drawAffineOpaque256(TransformVertex& a, TransformVertex& b, TransformVertex& c) {
    ++triCount;
    TransformVertex* v0 = &a;
    TransformVertex* v1 = &b;
    TransformVertex* v2 = &c;
    projectAndSortTriangle(v0, v1, v2);

    int32_t t = (v1->e - v0->e) * lookupInv16(v2->e - v0->e);
    int32_t dx = v0->d + ((v2->d - v0->d) * t >> 16) - v1->d;
    int32_t s = (dx < 0) ? -1 : 1;
    int32_t invDx = lookupInv16(dx < 0 ? -dx : dx);
    int32_t du = s * (v0->f + ((v2->f - v0->f) * t >> 16) - v1->f) * invDx;
    int32_t dv = s * (v0->h + ((v2->h - v0->h) * t >> 16) - v1->h) * invDx;
    rasterizeAffineCommon(*v0, *v1, *v2, du, dv, 8, 65535u, false);
}

void SoftwareRasterizer::drawParticle(const int32_t* proj, const std::array<std::array<int32_t, 3>, 5>& clipPlanes) {
    if (!gWorld.framePixels) return;
    const uint32_t color = 0xFF000000u | static_cast<uint32_t>(proj[11]);

    int32_t cyaw = CollisionPhysics::cos360[static_cast<size_t>(gWorld.camYaw)];
    int32_t syaw = CollisionPhysics::sin360[static_cast<size_t>(gWorld.camYaw)];
    int32_t cpitch = CollisionPhysics::cos360[static_cast<size_t>(gWorld.camPitch)];
    int32_t spitch = CollisionPhysics::sin360[static_cast<size_t>(gWorld.camPitch)];

    int32_t vx = static_cast<int32_t>((static_cast<int64_t>(gWorld.camPos[0] - proj[0]) * cyaw -
                                       static_cast<int64_t>(gWorld.camPos[1] - proj[1]) * syaw) >> 16);
    int32_t vy = static_cast<int32_t>((static_cast<int64_t>(gWorld.camPos[0] - proj[0]) * syaw +
                                       static_cast<int64_t>(gWorld.camPos[1] - proj[1]) * cyaw) >> 16);
    int32_t vz = static_cast<int32_t>((static_cast<int64_t>(gWorld.camPos[2] - proj[2]) * cpitch -
                                       static_cast<int64_t>(vy) * spitch) >> 16);
    if (vz <= 0) return;
    vy = static_cast<int32_t>((static_cast<int64_t>(gWorld.camPos[2] - proj[2]) * spitch +
                               static_cast<int64_t>(vy) * cpitch) >> 16);

    int32_t sx = static_cast<int32_t>(kHalfW + static_cast<int64_t>(vx) * 240 / vz);
    int32_t sy = static_cast<int16_t>(126 - static_cast<int64_t>(vy) * 240 / vz);
    int32_t sz = proj[10] & 0xFF;

    int32_t x0 = sx - (sz >> 1);
    int32_t y0 = sy - (sz >> 1);
    int32_t x1 = x0 + sz;
    int32_t y1 = y0 + sz;

    const int32_t clipL = std::max<int32_t>(0, kHalfW - clipPlanes[3][2]);
    const int32_t clipR = std::min<int32_t>(kScreenW, kHalfW + clipPlanes[4][2]);
    const int32_t clipT = std::max<int32_t>(0, 126 - clipPlanes[1][2]);
    const int32_t clipB = std::min<int32_t>(kView3dH, 126 + clipPlanes[2][2]);

    if (x0 > clipR || y0 > clipB || x1 < clipL || y1 < clipT) return;
    if (x0 <= clipL) x0 = clipL;
    if (y0 <= clipT) y0 = clipT;
    if (x1 >= clipR) x1 = clipR - 2;
    if (y1 >= clipB) y1 = clipB - 3;

    int32_t h = y1 - y0;
    int32_t w = x1 - x0;
    if (w <= 0 || h <= 0) return;

    const int fbSize = kScreenW * kView3dH;
    int32_t rowBase = y0 * kScreenW + x0;
    while (h-- > 0) {
        rowBase += kScreenW;
        for (int32_t x = 0; x < w; ++x) {
            int32_t idx = rowBase + x;
            if (idx >= 0 && idx < fbSize) gWorld.framePixels[idx] = color;
        }
    }
}

void SoftwareRasterizer::drawBillboardSprite(int32_t spriteIdx,
                                             int32_t wx,
                                             int32_t wy,
                                             int32_t wz,
                                             const std::array<std::array<int32_t, 3>, 5>& clipPlanes) {
    if (!gWorld.framePixels) return;
    if (static_cast<size_t>(spriteIdx) >= gWorld.spritePixels.size()) return;
    if (static_cast<size_t>(spriteIdx) >= gWorld.spriteHeaders.size()) return;

    const auto& pix = gWorld.spritePixels[static_cast<size_t>(spriteIdx)];
    const auto& hdr = gWorld.spriteHeaders[static_cast<size_t>(spriteIdx)];
    const auto& pal = gWorld.spritePalette;

    TransformVertex v0{}, v1{};
    v0.j = wx;
    v0.k = wy;
    v0.l = wz;
    CollisionPhysics::transformWorldPoint(v0);
    if (v0.c <= 0) return;

    int32_t texW = hdr[2];
    int32_t texH = hdr[3];
    v1.a = v0.a + (static_cast<int32_t>(hdr[4]) << 16);
    v1.b = v0.b + (static_cast<int32_t>(hdr[5]) << 16);
    v1.c = v0.c;

    v0.d = static_cast<int16_t>(kHalfW + static_cast<int64_t>(v0.a) * 240 / v0.c);
    v0.e = static_cast<int16_t>(126 - static_cast<int64_t>(v0.b) * 240 / v0.c);
    v1.d = static_cast<int16_t>(kHalfW + static_cast<int64_t>(v1.a) * 240 / v0.c);
    v1.e = static_cast<int16_t>(126 - static_cast<int64_t>(v1.b) * 240 / v0.c);

    int32_t scrH = std::abs((v0.e - v1.e) << 1);
    int32_t scrW = std::abs((v0.d - v1.d) << 1);
    if (scrW <= 0 || scrH <= 0 || scrW >= 33600 || scrH >= 33600) return;

    int32_t du = texW * gWorld.invTable[static_cast<size_t>(scrW)];
    int32_t dv = texH * gWorld.invTable[static_cast<size_t>(scrH)];

    int32_t x0 = v1.d - scrW;
    int32_t y0 = v0.e - (scrH >> 1);
    int32_t x1 = x0 + scrW;
    int32_t y1 = y0 + scrH;

    const int32_t clipL = std::max<int32_t>(0, kHalfW - clipPlanes[3][2]);
    const int32_t clipR = std::min<int32_t>(kScreenW, kHalfW + clipPlanes[4][2]);
    const int32_t clipT = std::max<int32_t>(0, 126 - clipPlanes[1][2]);
    const int32_t clipB = std::min<int32_t>(kView3dH, 126 + clipPlanes[2][2]);

    if (x0 > clipR || y0 > clipB || x1 < clipL || y1 < clipT) return;

    int32_t uStart = 0;
    int32_t vStart = 0;
    if (x0 <= clipL) {
        uStart = du * (clipL - x0);
        x0 = clipL;
    }
    if (y0 <= clipT) {
        vStart = dv * (clipT - y0);
        y0 = clipT;
    }
    if (x1 >= clipR) x1 = clipR - 2;
    if (y1 >= clipB) y1 = clipB - 3;

    int32_t h = y1 - y0;
    int32_t w = x1 - x0;
    if (w <= 0 || h <= 0) return;

    const int fbSize = kScreenW * kView3dH;
    int32_t rowBase = y0 * kScreenW + x0;
    int32_t vAcc = vStart;

    while (h-- > 0) {
        rowBase += kScreenW;
        int32_t uAcc = uStart + (((vAcc >> 18) * texW) << 18);
        for (int32_t x = 0; x < w; ++x) {
            size_t tIdx = static_cast<size_t>(uAcc >> 18);
            int32_t dstIdx = rowBase + x + 1;
            if (tIdx < pix.size() && dstIdx >= 0 && dstIdx < fbSize) {
                int32_t c = pal[pix[tIdx]];
                if (c != 0) {
                    uint32_t bg = gWorld.framePixels[dstIdx];
                    uint32_t r = (((bg >> 16) & 0xFFu) + static_cast<uint32_t>((c >> 16) & 0xFF)) >> 1;
                    uint32_t g = (((bg >> 8) & 0xFFu) + static_cast<uint32_t>((c >> 8) & 0xFF)) >> 1;
                    uint32_t b = ((bg & 0xFFu) + static_cast<uint32_t>(c & 0xFF)) >> 1;
                    gWorld.framePixels[dstIdx] = 0xFF000000u | (r << 16) | (g << 8) | b;
                }
            }
            uAcc += du;
        }
        vAcc += dv;
    }
}

}  // namespace c3d
