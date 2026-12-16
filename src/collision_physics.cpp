// collision_physics.cpp - Port of Net Lizard class `g` (trig LUTs, transforms, and collision physics).
#include "collision_physics.h"
#include "world_state.h"

#include <algorithm>
#include <cstdlib>

namespace c3d {

const std::array<std::array<int32_t, 4>, 5> CollisionPhysics::speedCaps{{
    {20, 40, 200, 70},
    {20, 40, 200, 70},
    {20, 40, 200, 70},
    {40, 120, 200, 70},
    {20, 60, 200, 70},
}};

const std::array<int32_t, 5> CollisionPhysics::radiiInt{125, 125, 125, 200, 200};
const std::array<int32_t, 5> CollisionPhysics::radiiFixed{0x7D0000, 0x7D0000, 0x7D0000, 0xDC0000, 0xC80000};
const std::array<int32_t, 5> CollisionPhysics::radiiSq{15625, 16900, 15625, 48400, 40000};

const std::array<int32_t, 360> CollisionPhysics::cos360{
    65536, 65526, 65496, 65446, 65376, 65287, 65177, 65048, 64898, 64729, 64540, 64332,
    64104, 63856, 63589, 63303, 62997, 62672, 62328, 61966, 61584, 61183, 60764, 60326,
    59870, 59396, 58903, 58393, 57865, 57319, 56756, 56175, 55578, 54963, 54332, 53684,
    53020, 52339, 51643, 50931, 50203, 49461, 48703, 47930, 47143, 46341, 45525, 44695,
    43852, 42995, 42126, 41243, 40348, 39441, 38521, 37590, 36647, 35693, 34729, 33754,
    32768, 31772, 30767, 29753, 28729, 27697, 26656, 25607, 24550, 23486, 22415, 21336,
    20252, 19161, 18064, 16962, 15855, 14742, 13626, 12505, 11380, 10252, 9121, 7987,
    6850, 5712, 4572, 3430, 2287, 1144, 0, -1144, -2287, -3430, -4572, -5712,
    -6850, -7987, -9121, -10252, -11380, -12505, -13626, -14742, -15855, -16962, -18064, -19161,
    -20252, -21336, -22415, -23486, -24550, -25607, -26656, -27697, -28729, -29753, -30767, -31772,
    -32768, -33754, -34729, -35693, -36647, -37590, -38521, -39441, -40348, -41243, -42126, -42995,
    -43852, -44695, -45525, -46341, -47143, -47930, -48703, -49461, -50203, -50931, -51643, -52339,
    -53020, -53684, -54332, -54963, -55578, -56175, -56756, -57319, -57865, -58393, -58903, -59396,
    -59870, -60326, -60764, -61183, -61584, -61966, -62328, -62672, -62997, -63303, -63589, -63856,
    -64104, -64332, -64540, -64729, -64898, -65048, -65177, -65287, -65376, -65446, -65496, -65526,
    -65536, -65526, -65496, -65446, -65376, -65287, -65177, -65048, -64898, -64729, -64540, -64332,
    -64104, -63856, -63589, -63303, -62997, -62672, -62328, -61966, -61584, -61183, -60764, -60326,
    -59870, -59396, -58903, -58393, -57865, -57319, -56756, -56175, -55578, -54963, -54332, -53684,
    -53020, -52339, -51643, -50931, -50203, -49461, -48703, -47930, -47143, -46341, -45525, -44695,
    -43852, -42995, -42126, -41243, -40348, -39441, -38521, -37590, -36647, -35693, -34729, -33754,
    -32768, -31772, -30767, -29753, -28729, -27697, -26656, -25607, -24550, -23486, -22415, -21336,
    -20252, -19161, -18064, -16962, -15855, -14742, -13626, -12505, -11380, -10252, -9121, -7987,
    -6850, -5712, -4572, -3430, -2287, -1144, 0, 1144, 2287, 3430, 4572, 5712,
    6850, 7987, 9121, 10252, 11380, 12505, 13626, 14742, 15855, 16962, 18064, 19161,
    20252, 21336, 22415, 23486, 24550, 25607, 26656, 27697, 28729, 29753, 30767, 31772,
    32768, 33754, 34729, 35693, 36647, 37590, 38521, 39441, 40348, 41243, 42126, 42995,
    43852, 44695, 45525, 46341, 47143, 47930, 48703, 49461, 50203, 50931, 51643, 52339,
    53020, 53684, 54332, 54963, 55578, 56175, 56756, 57319, 57865, 58393, 58903, 59396,
    59870, 60326, 60764, 61183, 61584, 61966, 62328, 62672, 62997, 63303, 63589, 63856,
    64104, 64332, 64540, 64729, 64898, 65048, 65177, 65287, 65376, 65446, 65496, 65526
};

const std::array<int32_t, 360> CollisionPhysics::sin360{
    0, 1144, 2287, 3430, 4572, 5712, 6850, 7987, 9121, 10252, 11380, 12505,
    13626, 14742, 15855, 16962, 18064, 19161, 20252, 21336, 22415, 23486, 24550, 25607,
    26656, 27697, 28729, 29753, 30767, 31772, 32768, 33754, 34729, 35693, 36647, 37590,
    38521, 39441, 40348, 41243, 42126, 42995, 43852, 44695, 45525, 46341, 47143, 47930,
    48703, 49461, 50203, 50931, 51643, 52339, 53020, 53684, 54332, 54963, 55578, 56175,
    56756, 57319, 57865, 58393, 58903, 59396, 59870, 60326, 60764, 61183, 61584, 61966,
    62328, 62672, 62997, 63303, 63589, 63856, 64104, 64332, 64540, 64729, 64898, 65048,
    65177, 65287, 65376, 65446, 65496, 65526, 65536, 65526, 65496, 65446, 65376, 65287,
    65177, 65048, 64898, 64729, 64540, 64332, 64104, 63856, 63589, 63303, 62997, 62672,
    62328, 61966, 61584, 61183, 60764, 60326, 59870, 59396, 58903, 58393, 57865, 57319,
    56756, 56175, 55578, 54963, 54332, 53684, 53020, 52339, 51643, 50931, 50203, 49461,
    48703, 47930, 47143, 46341, 45525, 44695, 43852, 42995, 42126, 41243, 40348, 39441,
    38521, 37590, 36647, 35693, 34729, 33754, 32768, 31772, 30767, 29753, 28729, 27697,
    26656, 25607, 24550, 23486, 22415, 21336, 20252, 19161, 18064, 16962, 15855, 14742,
    13626, 12505, 11380, 10252, 9121, 7987, 6850, 5712, 4572, 3430, 2287, 1144,
    0, -1144, -2287, -3430, -4572, -5712, -6850, -7987, -9121, -10252, -11380, -12505,
    -13626, -14742, -15855, -16962, -18064, -19161, -20252, -21336, -22415, -23486, -24550, -25607,
    -26656, -27697, -28729, -29753, -30767, -31772, -32768, -33754, -34729, -35693, -36647, -37590,
    -38521, -39441, -40348, -41243, -42126, -42995, -43852, -44695, -45525, -46341, -47143, -47930,
    -48703, -49461, -50203, -50931, -51643, -52339, -53020, -53684, -54332, -54963, -55578, -56175,
    -56756, -57319, -57865, -58393, -58903, -59396, -59870, -60326, -60764, -61183, -61584, -61966,
    -62328, -62672, -62997, -63303, -63589, -63856, -64104, -64332, -64540, -64729, -64898, -65048,
    -65177, -65287, -65376, -65446, -65496, -65526, -65536, -65526, -65496, -65446, -65376, -65287,
    -65177, -65048, -64898, -64729, -64540, -64332, -64104, -63856, -63589, -63303, -62997, -62672,
    -62328, -61966, -61584, -61183, -60764, -60326, -59870, -59396, -58903, -58393, -57865, -57319,
    -56756, -56175, -55578, -54963, -54332, -53684, -53020, -52339, -51643, -50931, -50203, -49461,
    -48703, -47930, -47143, -46341, -45525, -44695, -43852, -42995, -42126, -41243, -40348, -39441,
    -38521, -37590, -36647, -35693, -34729, -33754, -32768, -31772, -30767, -29753, -28729, -27697,
    -26656, -25607, -24550, -23486, -22415, -21336, -20252, -19161, -18064, -16962, -15855, -14742,
    -13626, -12505, -11380, -10252, -9121, -7987, -6850, -5712, -4572, -3430, -2287, -1144
};

namespace {

uint32_t g_rngState = 0x12345678u;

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

inline int32_t lookupInv18(int32_t delta) {
    if (delta <= 0) return gWorld.invTable[0];
    size_t idx = static_cast<size_t>(delta);
    if (idx < gWorld.invTable.size()) return gWorld.invTable[idx];
    return static_cast<int32_t>((1 << 18) / delta);
}

inline void interpWeights(int32_t d0, int32_t d1, int64_t& w0, int64_t& w1) {
    if (d1 - d0 > 0) {
        int32_t inv = lookupInv18(d1 - d0);
        w0 = static_cast<int64_t>(d1) * inv;
        w1 = static_cast<int64_t>(-d0) * inv;
    } else {
        int32_t inv = lookupInv18(d0 - d1);
        w0 = static_cast<int64_t>(-d1) * inv;
        w1 = static_cast<int64_t>(d0) * inv;
    }
}

int32_t partitionDepths(int32_t* keys, int32_t* vals, int32_t left, int32_t right) {
    int32_t pivotIdx = left;
    while (left <= right) {
        if (keys[left] <= keys[right]) {
            std::swap(keys[pivotIdx], keys[left]);
            std::swap(vals[pivotIdx], vals[left]);
            ++pivotIdx;
        }
        ++left;
    }
    return pivotIdx - 1;
}

int8_t collideAABB6(int32_t x0, int32_t y0, int32_t z0,
                    int32_t x1, int32_t y1, int32_t z1,
                    int32_t maxX, int32_t maxY, int32_t maxZ,
                    int32_t minX, int32_t minY, int32_t minZ,
                    PlayerUnit& unit) {
    int8_t hitAxis = 0;

    auto testFace = [&](int32_t d0, int32_t d1,
                        int32_t uMin, int32_t vMin, int32_t uMax, int32_t vMax,
                        int axisPick, int32_t pushOffset, int8_t axisCode) {
        if (d1 < 0 || d0 > 0) return;
        int64_t w0 = 0, w1 = 0;
        interpWeights(d0, d1, w0, w1);
        int32_t ix = static_cast<int32_t>((static_cast<int64_t>(x0) * w0 + static_cast<int64_t>(x1) * w1) >> 18);
        int32_t iy = static_cast<int32_t>((static_cast<int64_t>(y0) * w0 + static_cast<int64_t>(y1) * w1) >> 18);
        int32_t iz = static_cast<int32_t>((static_cast<int64_t>(z0) * w0 + static_cast<int64_t>(z1) * w1) >> 18);
        int32_t u = (axisPick == 0) ? iy : ix;
        int32_t v = (axisPick == 2) ? iy : iz;
        if (uMin <= u && vMin <= v && uMax >= u && vMax >= v) {
            if (axisPick == 0) x1 = ix + pushOffset;
            else if (axisPick == 1) y1 = iy + pushOffset;
            else z1 = iz + pushOffset;
            hitAxis = axisCode;
        }
    };

    testFace((maxX - x0) >> 16, (maxX - x1) >> 16, minY, minZ, maxY, maxZ, 0, +65536, 1);
    testFace((maxY - y0) >> 16, (maxY - y1) >> 16, minX, minZ, maxX, maxZ, 1, +65536, 2);
    testFace((x0 - minX) >> 16, (x1 - minX) >> 16, minY, minZ, maxY, maxZ, 0, -65536, -1);
    testFace((y0 - minY) >> 16, (y1 - minY) >> 16, minX, minZ, maxX, maxZ, 1, -65536, -2);
    testFace((z0 - minZ) >> 16, (z1 - minZ) >> 16, minX, minY, maxX, maxY, 2, -65536, 3);
    testFace((maxZ - z0) >> 16, (maxZ - z1) >> 16, minX, minY, maxX, maxY, 2, +65536, -3);

    unit.x = x1;
    unit.y = y1;
    unit.z = z1;
    return hitAxis;
}

bool collideMeshSegments(PlayerUnit& unit) {
    if (unit.g[0] == 0 && unit.g[1] == 0 && unit.g[2] == 0) return false;
    int32_t prevX = unit.x - unit.g[0];
    int32_t prevY = unit.y - unit.g[1];
    int32_t prevZ = unit.z - unit.g[2];
    bool hit = false;
    int32_t pad = CollisionPhysics::radiiFixed[static_cast<size_t>(unit.O)];

    for (int32_t i = 0; i < gWorld.meshSegmentCount; ++i) {
        const MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(i)];
        if (!seg.l || !seg.u) continue;
        int8_t axis = collideAABB6(prevX, prevY, prevZ, unit.x, unit.y, unit.z,
                                   seg.f + seg.m + pad, seg.g + seg.n + pad, seg.h + seg.o + pad,
                                   seg.i + seg.m - pad, seg.j + seg.n - pad, seg.k + seg.o - pad,
                                   unit);
        if (axis != 0) {
            hit = true;
            int32_t idx = (axis < 0) ? -axis : axis;
            if (idx >= 1 && idx <= 3) unit.g[static_cast<size_t>(idx - 1)] = 0;
        }
    }
    return hit;
}

void writeProjectileSlot(std::array<int32_t, 16>& slot,
                         const int32_t* pos,
                         const int32_t* dir,
                         const int32_t* params,
                         bool shiftDir,
                         bool writeExtra12) {
    uint32_t shift = static_cast<uint32_t>(params[2] & 0xFF);
    slot[8] = params[2];
    slot[3] = shiftDir ? (dir[0] << shift) : dir[0];
    slot[4] = shiftDir ? (dir[1] << shift) : dir[1];
    slot[5] = shiftDir ? (dir[2] << shift) : dir[2];
    slot[0] = pos[0];
    slot[1] = pos[1];
    slot[2] = pos[2];
    slot[6] = params[3];
    slot[7] = params[1];
    slot[9] = params[0];
    slot[10] = params[4];
    slot[11] = params[5];
    if (writeExtra12) slot[12] = params[6];
}

}  // namespace

int32_t CollisionPhysics::randomInt(int32_t bound) {
    if (bound <= 0) return 0;
    g_rngState = g_rngState * 1664525u + 1013904223u;
    int32_t r = static_cast<int32_t>(g_rngState >> 1);
    return std::abs(r % bound);
}

int32_t CollisionPhysics::jitterAngle(int32_t angle, int32_t spread) {
    if (spread != 0) {
        angle += (spread >> 1) - randomInt(spread);
    }
    if (angle > 359) angle -= 360;
    if (angle < 0) angle += 360;
    return angle;
}

int32_t CollisionPhysics::packBytePair(int32_t lo, int32_t hi) {
    if (lo < 0) lo += 256;
    if (hi < 0) hi += 256;
    return lo + (hi << 8);
}

void CollisionPhysics::computeForwardDir(int32_t* outVec, int32_t pitch, int32_t yaw) {
    size_t p = static_cast<size_t>((pitch % 360 + 360) % 360);
    size_t y = static_cast<size_t>((yaw % 360 + 360) % 360);
    outVec[0] = static_cast<int32_t>((static_cast<int64_t>(-sin360[y]) * (-sin360[p])) >> 16);
    outVec[1] = static_cast<int32_t>((static_cast<int64_t>(-cos360[y]) * (-sin360[p])) >> 16);
    outVec[2] = -cos360[p];
}

void CollisionPhysics::projectVertex(TransformVertex& v) {
    if (v.c == 0) return;
    v.d = static_cast<int16_t>(((static_cast<int64_t>(kHalfW) << 16) + static_cast<int64_t>(v.a) * gWorld.focalLenFixed / v.c) >> 16);
    v.e = static_cast<int16_t>((INT64_C(0x7E0000) - static_cast<int64_t>(v.b) * gWorld.focalLenFixed / v.c) >> 16);
}

void CollisionPhysics::transformWorldPoint(TransformVertex& v) {
    size_t yIdx = static_cast<size_t>((gWorld.camYaw % 360 + 360) % 360);
    size_t pIdx = static_cast<size_t>((gWorld.camPitch % 360 + 360) % 360);
    int64_t dx = gWorld.camPos[0] - v.j;
    int64_t dy = gWorld.camPos[1] - v.k;
    int64_t dz = gWorld.camPos[2] - v.l;
    v.a = static_cast<int32_t>((dx * cos360[yIdx] - dy * sin360[yIdx]) >> 16);
    v.b = static_cast<int32_t>((dx * sin360[yIdx] + dy * cos360[yIdx]) >> 16);
    v.c = static_cast<int32_t>((dz * cos360[pIdx] - static_cast<int64_t>(v.b) * sin360[pIdx]) >> 16);
    v.b = static_cast<int32_t>((dz * sin360[pIdx] + static_cast<int64_t>(v.b) * cos360[pIdx]) >> 16);
}

void CollisionPhysics::transformLevelVertices(const int16_t* verts, int32_t count) {
    int32_t cx = gWorld.camPos[0] >> 16;
    int32_t cy = gWorld.camPos[1] >> 16;
    int32_t cz = gWorld.camPos[2] >> 16;
    int32_t cyaw = cos360[static_cast<size_t>(gWorld.camYaw)];
    int32_t syaw = sin360[static_cast<size_t>(gWorld.camYaw)];
    int32_t cpitch = cos360[static_cast<size_t>(gWorld.camPitch)];
    int32_t spitch = sin360[static_cast<size_t>(gWorld.camPitch)];

    for (int32_t i = count - 1; i >= 0; --i) {
        int32_t idx = i * 3;
        int32_t dy = cy - verts[idx + 1];
        int32_t dx = cx - verts[idx];
        gWorld.scratchVerts[idx] = static_cast<int32_t>(static_cast<int64_t>(dx) * cyaw - static_cast<int64_t>(dy) * syaw);
        int32_t rotY = static_cast<int32_t>(static_cast<int64_t>(dx) * syaw + static_cast<int64_t>(dy) * cyaw);
        int32_t dz = cz - verts[idx + 2];
        int32_t ry16 = rotY >> 16;
        gWorld.scratchVerts[idx + 2] = static_cast<int32_t>(static_cast<int64_t>(dz) * cpitch - static_cast<int64_t>(ry16) * spitch);
        gWorld.scratchVerts[idx + 1] = static_cast<int32_t>(static_cast<int64_t>(dz) * spitch + static_cast<int64_t>(ry16) * cpitch);
    }
}

void CollisionPhysics::transformMeshRotated(MeshSegment& seg, int32_t vertOffset) {
    const auto& sArray = seg.a;
    auto& faces = seg.b;
    int32_t cx = gWorld.camPos[0];
    int32_t cy = gWorld.camPos[1];
    int32_t cz = gWorld.camPos[2];
    int32_t cyaw = cos360[static_cast<size_t>(gWorld.camYaw)];
    int32_t syaw = sin360[static_cast<size_t>(gWorld.camYaw)];
    int32_t cpitch = cos360[static_cast<size_t>(gWorld.camPitch)];
    int32_t spitch = sin360[static_cast<size_t>(gWorld.camPitch)];

    int32_t cQ = cos360[static_cast<size_t>(seg.q)];
    int32_t sQ = sin360[static_cast<size_t>(seg.q)];
    int32_t cP = cos360[static_cast<size_t>(seg.p)];
    int32_t sP = sin360[static_cast<size_t>(seg.p)];

    int32_t count = gWorld.wallSprites[static_cast<size_t>(seg.t)].k;
    int32_t srcIdx = (count - 1) * 3;
    int32_t dstIdx = srcIdx + vertOffset * 3;

    while (--count >= 0) {
        gWorld.scratchVerts[dstIdx] = static_cast<int32_t>(
            static_cast<int64_t>(sArray[srcIdx]) * cQ - static_cast<int64_t>(sArray[srcIdx + 1]) * sQ);
        int32_t tmp = static_cast<int32_t>(
            (static_cast<int64_t>(sArray[srcIdx]) * sQ + static_cast<int64_t>(sArray[srcIdx + 1]) * cQ) >> 16);
        gWorld.scratchVerts[dstIdx + 2] = static_cast<int32_t>(
            static_cast<int64_t>(sArray[srcIdx + 2]) * cP - static_cast<int64_t>(tmp) * sP);
        tmp = static_cast<int32_t>(
            static_cast<int64_t>(sArray[srcIdx + 2]) * sP + static_cast<int64_t>(tmp) * cP);

        int32_t dy = (cy - (tmp + seg.n)) >> 16;
        int32_t dx = (cx - (gWorld.scratchVerts[dstIdx] + seg.m)) >> 16;
        gWorld.scratchVerts[dstIdx] = static_cast<int32_t>(
            static_cast<int64_t>(dx) * cyaw - static_cast<int64_t>(dy) * syaw);
        tmp = static_cast<int32_t>((static_cast<int64_t>(dx) * syaw + static_cast<int64_t>(dy) * cyaw) >> 16);
        int32_t dz = (cz - (gWorld.scratchVerts[dstIdx + 2] + seg.o)) >> 16;
        gWorld.scratchVerts[dstIdx + 2] = static_cast<int32_t>(
            static_cast<int64_t>(dz) * cpitch - static_cast<int64_t>(tmp) * spitch);
        gWorld.scratchVerts[dstIdx + 1] = static_cast<int32_t>(
            static_cast<int64_t>(dz) * spitch + static_cast<int64_t>(tmp) * cpitch);

        srcIdx -= 3;
        dstIdx -= 3;
    }

    int32_t faceCount = static_cast<int32_t>(faces.size() >> 4);
    while (--faceCount >= 0) {
        int32_t f = faceCount << 4;
        int32_t nx = faces[f + 10];
        int32_t ny = faces[f + 11];
        faces[f + 13] = static_cast<int16_t>((static_cast<int64_t>(nx) * cQ - static_cast<int64_t>(ny) * sQ) >> 16);
        int16_t rny = static_cast<int16_t>((static_cast<int64_t>(nx) * sQ + static_cast<int64_t>(ny) * cQ) >> 16);
        faces[f + 15] = static_cast<int16_t>((static_cast<int64_t>(faces[f + 12]) * cP - static_cast<int64_t>(rny) * sP) >> 16);
        faces[f + 14] = static_cast<int16_t>((static_cast<int64_t>(faces[f + 12]) * sP + static_cast<int64_t>(rny) * cP) >> 16);
    }
}

void CollisionPhysics::transformMeshFlipped(MeshSegment& seg) {
    const auto& sArray = seg.a;
    auto& faces = seg.b;
    int32_t cx = gWorld.camPos[0];
    int32_t cy = gWorld.camPos[1];
    int32_t cz = gWorld.camPos[2];
    int32_t cyaw = cos360[static_cast<size_t>(gWorld.camYaw)];
    int32_t syaw = sin360[static_cast<size_t>(gWorld.camYaw)];
    int32_t cpitch = cos360[static_cast<size_t>(gWorld.camPitch)];
    int32_t spitch = sin360[static_cast<size_t>(gWorld.camPitch)];

    int32_t cQ = cos360[static_cast<size_t>(seg.q)];
    int32_t sQ = sin360[static_cast<size_t>(seg.q)];
    int32_t cP = cos360[static_cast<size_t>(seg.p)];
    int32_t sP = sin360[static_cast<size_t>(seg.p)];

    int32_t count = gWorld.wallSprites[static_cast<size_t>(seg.t)].k;
    int32_t idx = (count - 1) * 3;

    while (--count >= 0) {
        gWorld.scratchVerts[idx + 2] = static_cast<int32_t>(
            static_cast<int64_t>(sArray[idx + 1]) * cP - static_cast<int64_t>(sArray[idx + 2]) * sP);
        int32_t tmp = static_cast<int32_t>(
            (static_cast<int64_t>(sArray[idx + 1]) * sP + static_cast<int64_t>(sArray[idx + 2]) * cP) >> 16);
        gWorld.scratchVerts[idx] = static_cast<int32_t>(
            static_cast<int64_t>(sArray[idx]) * cQ - static_cast<int64_t>(tmp) * sQ);
        tmp = static_cast<int32_t>(
            static_cast<int64_t>(sArray[idx]) * sQ + static_cast<int64_t>(tmp) * cQ);

        int32_t dy = (cy - (tmp + seg.n)) >> 16;
        int32_t dx = (cx - (gWorld.scratchVerts[idx] + seg.m)) >> 16;
        gWorld.scratchVerts[idx] = static_cast<int32_t>(
            static_cast<int64_t>(dx) * cyaw - static_cast<int64_t>(dy) * syaw);
        tmp = static_cast<int32_t>((static_cast<int64_t>(dx) * syaw + static_cast<int64_t>(dy) * cyaw) >> 16);
        int32_t dz = (cz - (gWorld.scratchVerts[idx + 2] + seg.o)) >> 16;
        gWorld.scratchVerts[idx + 2] = static_cast<int32_t>(
            static_cast<int64_t>(dz) * cpitch - static_cast<int64_t>(tmp) * spitch);
        gWorld.scratchVerts[idx + 1] = static_cast<int32_t>(
            static_cast<int64_t>(dz) * spitch + static_cast<int64_t>(tmp) * cpitch);

        idx -= 3;
    }

    int32_t faceCount = static_cast<int32_t>(faces.size() >> 4);
    while (--faceCount >= 0) {
        int32_t f = faceCount << 4;
        int32_t ny = faces[f + 11];
        int32_t nz = faces[f + 12];
        faces[f + 15] = static_cast<int16_t>((static_cast<int64_t>(ny) * cP - static_cast<int64_t>(nz) * sP) >> 16);
        int16_t rny = static_cast<int16_t>((static_cast<int64_t>(ny) * sP + static_cast<int64_t>(nz) * cP) >> 16);
        faces[f + 13] = static_cast<int16_t>((static_cast<int64_t>(faces[f + 10]) * cQ - static_cast<int64_t>(rny) * sQ) >> 16);
        faces[f + 14] = static_cast<int16_t>((static_cast<int64_t>(faces[f + 10]) * sQ + static_cast<int64_t>(rny) * cQ) >> 16);
    }
}

void CollisionPhysics::transformUnitModel(PlayerUnit& unit) {
    const auto& sArray = unit.e[static_cast<size_t>(unit.h)];
    const auto& byArray = unit.w[static_cast<size_t>(unit.h)];
    auto& faces = unit.f;

    int32_t cx = gWorld.camPos[0];
    int32_t cy = gWorld.camPos[1];
    int32_t cz = gWorld.camPos[2];
    int32_t cyaw = cos360[static_cast<size_t>(gWorld.camYaw)];
    int32_t syaw = sin360[static_cast<size_t>(gWorld.camYaw)];
    int32_t cpitch = cos360[static_cast<size_t>(gWorld.camPitch)];
    int32_t spitch = sin360[static_cast<size_t>(gWorld.camPitch)];

    int32_t baseZ = unit.z - radiiFixed[static_cast<size_t>(unit.O)];
    int32_t fx = -unit.F[0];
    int32_t fy = -unit.F[1];
    int32_t roomIdx = (unit.O != 0) ? unit.O : 1;
    int32_t vertCount = gWorld.sectorRooms[static_cast<size_t>(roomIdx)].j;
    int32_t idx = (vertCount - 1) * 3;

    while (--vertCount >= 0) {
        gWorld.scratchVerts[idx] = static_cast<int32_t>(
            static_cast<int64_t>(sArray[idx]) * fx - static_cast<int64_t>(sArray[idx + 1]) * fy);
        int32_t tmpY = static_cast<int32_t>(
            static_cast<int64_t>(sArray[idx]) * fy + static_cast<int64_t>(sArray[idx + 1]) * fx);
        gWorld.scratchVerts[idx + 2] = static_cast<int32_t>(sArray[idx + 2]) << 16;

        int32_t dy = (cy - (tmpY + unit.y)) >> 16;
        int32_t dx = (cx - (gWorld.scratchVerts[idx] + unit.x)) >> 16;
        gWorld.scratchVerts[idx] = static_cast<int32_t>(
            static_cast<int64_t>(dx) * cyaw - static_cast<int64_t>(dy) * syaw);
        int32_t rotY = static_cast<int32_t>((static_cast<int64_t>(dx) * syaw + static_cast<int64_t>(dy) * cyaw) >> 16);
        int32_t dz = (cz - (gWorld.scratchVerts[idx + 2] + baseZ)) >> 16;
        gWorld.scratchVerts[idx + 2] = static_cast<int32_t>(
            static_cast<int64_t>(dz) * cpitch - static_cast<int64_t>(rotY) * spitch);
        gWorld.scratchVerts[idx + 1] = static_cast<int32_t>(
            static_cast<int64_t>(dz) * spitch + static_cast<int64_t>(rotY) * cpitch);
        idx -= 3;
    }

    int32_t faceCount = gWorld.sectorRooms[static_cast<size_t>(roomIdx)].k;
    int32_t nIdx = faceCount * 3 - 1;
    while (--faceCount >= 0) {
        int32_t f = faceCount << 4;
        int32_t nx = byArray[nIdx - 2];
        int32_t ny = byArray[nIdx - 1];
        faces[f + 13] = static_cast<int16_t>((static_cast<int64_t>(nx) * fx - static_cast<int64_t>(ny) * fy) >> 16);
        faces[f + 14] = static_cast<int16_t>((static_cast<int64_t>(nx) * fy + static_cast<int64_t>(ny) * fx) >> 16);
        faces[f + 15] = byArray[nIdx];
        nIdx -= 3;
    }
}

void CollisionPhysics::quicksortDepths(int32_t* keys, int32_t* vals, int32_t left, int32_t right) {
    if (left >= right) return;
    int32_t p = partitionDepths(keys, vals, left, right);
    quicksortDepths(keys, vals, left, p - 1);
    quicksortDepths(keys, vals, p + 1, right);
}

void CollisionPhysics::sortFaces(const int16_t* faces, size_t faceBytesLen, const int32_t* verts, int32_t count) {
    int32_t n = (count >= 0) ? count : static_cast<int32_t>(faceBytesLen >> 4);
    if (n <= 0) return;
    for (int32_t i = 0; i < n; ++i) {
        int32_t f = i << 4;
        gWorld.sortDepths[static_cast<size_t>(i)] =
            verts[faces[f] + 5] + verts[faces[f + 1] + 5] + verts[faces[f + 2] + 5];
        gWorld.sortIndices[static_cast<size_t>(i)] = i;
    }
    quicksortDepths(gWorld.sortDepths.data(), gWorld.sortIndices.data(), 0, n - 1);
}

void CollisionPhysics::updateCameraSector() {
    if (gWorld.sectors.empty()) return;
    const SceneObject& cur = gWorld.sectors[static_cast<size_t>(gWorld.camSector)];
    if (cur.f < gWorld.camPos[0] || cur.i > gWorld.camPos[0] ||
        cur.g < gWorld.camPos[1] || cur.j > gWorld.camPos[1] ||
        cur.h < gWorld.camPos[2] || cur.k > gWorld.camPos[2]) {
        for (int32_t i = gWorld.sectorCount - 1; i >= 0; --i) {
            const SceneObject& s = gWorld.sectors[static_cast<size_t>(i)];
            if (s.f > gWorld.camPos[0] && s.i < gWorld.camPos[0] &&
                s.g > gWorld.camPos[1] && s.j < gWorld.camPos[1] &&
                s.h > gWorld.camPos[2] && s.k < gWorld.camPos[2]) {
                gWorld.camSector = i;
                return;
            }
        }
    }
}

int8_t CollisionPhysics::updateMeshSector(MeshSegment& seg) {
    const SceneObject& cur = gWorld.sectors[static_cast<size_t>(seg.r)];
    if (cur.f < seg.m || cur.i > seg.m || cur.g < seg.n || cur.j > seg.n || cur.h < seg.o || cur.k > seg.o) {
        for (int32_t i = gWorld.sectorCount - 1; i >= 0; --i) {
            const SceneObject& s = gWorld.sectors[static_cast<size_t>(i)];
            if (s.f > seg.m && s.i < seg.m && s.g > seg.n && s.j < seg.n && s.h >= seg.o && s.k <= seg.o) {
                seg.r = static_cast<int16_t>(i);
                return 1;
            }
        }
        return 2;
    }
    return 0;
}

bool CollisionPhysics::updateProjectileSector(int32_t* proj) {
    const SceneObject& cur = gWorld.sectors[static_cast<size_t>(proj[7])];
    if (cur.f < proj[0] || cur.i > proj[0] || cur.g < proj[1] || cur.j > proj[1] ||
        cur.h < proj[2] || cur.k > proj[2]) {
        for (int32_t i = gWorld.sectorCount - 1; i >= 0; --i) {
            const SceneObject& s = gWorld.sectors[static_cast<size_t>(i)];
            if (s.f > proj[0] && s.i < proj[0] && s.g > proj[1] && s.j < proj[1] &&
                s.h >= proj[2] && s.k <= proj[2]) {
                proj[7] = static_cast<int16_t>(i);
                return true;
            }
        }
        return false;
    }
    return true;
}

void CollisionPhysics::pushOutOfSector(PlayerUnit& unit, int32_t sectorIdx) {
    const auto& normals = gWorld.planeNormals;
    const auto& planes = gWorld.sectors[static_cast<size_t>(sectorIdx)].l;
    const auto& verts = gWorld.sectors[static_cast<size_t>(sectorIdx)].a;
    const int32_t radius = radiiFixed[static_cast<size_t>(unit.O)];

    for (int32_t i = static_cast<int32_t>(planes.size()) - 2; i >= 0; i -= 2) {
        int32_t nIdx = planes[static_cast<size_t>(i)];
        int32_t vIdx = planes[static_cast<size_t>(i + 1)];
        int64_t dist = static_cast<int64_t>(normals[nIdx]) * ((unit.x >> 16) - verts[vIdx]) +
                       static_cast<int64_t>(normals[nIdx + 1]) * ((unit.y >> 16) - verts[vIdx + 1]) +
                       static_cast<int64_t>(normals[nIdx + 2]) * ((unit.z >> 16) - verts[vIdx + 2]);
        if (dist < static_cast<int64_t>(radius)) {
            int64_t push = static_cast<int64_t>(radius) - dist;
            unit.x = static_cast<int32_t>(unit.x + ((static_cast<int64_t>(normals[nIdx]) * push) >> 16));
            unit.y = static_cast<int32_t>(unit.y + ((static_cast<int64_t>(normals[nIdx + 1]) * push) >> 16));
            unit.z = static_cast<int32_t>(unit.z + ((static_cast<int64_t>(normals[nIdx + 2]) * push) >> 16));
        }
    }
}

void CollisionPhysics::pushPointOutOfSector(int32_t* pos, int32_t sectorIdx) {
    const auto& normals = gWorld.planeNormals;
    const auto& planes = gWorld.sectors[static_cast<size_t>(sectorIdx)].l;
    const auto& verts = gWorld.sectors[static_cast<size_t>(sectorIdx)].a;
    const int32_t radius = radiiFixed[0];

    for (int32_t i = static_cast<int32_t>(planes.size()) - 2; i >= 0; i -= 2) {
        int32_t nIdx = planes[static_cast<size_t>(i)];
        int32_t vIdx = planes[static_cast<size_t>(i + 1)];
        int64_t dist = static_cast<int64_t>(normals[nIdx]) * ((pos[0] >> 16) - verts[vIdx]) +
                       static_cast<int64_t>(normals[nIdx + 1]) * ((pos[1] >> 16) - verts[vIdx + 1]) +
                       static_cast<int64_t>(normals[nIdx + 2]) * ((pos[2] >> 16) - verts[vIdx + 2]);
        if (dist < static_cast<int64_t>(radius)) {
            int64_t push = static_cast<int64_t>(radius) - dist;
            pos[0] = static_cast<int32_t>(pos[0] + ((static_cast<int64_t>(normals[nIdx]) * push) >> 16));
            pos[1] = static_cast<int32_t>(pos[1] + ((static_cast<int64_t>(normals[nIdx + 1]) * push) >> 16));
            pos[2] = static_cast<int32_t>(pos[2] + ((static_cast<int64_t>(normals[nIdx + 2]) * push) >> 16));
        }
    }
}

bool CollisionPhysics::updateUnitSector(PlayerUnit& unit) {
    auto& nArray = gWorld.tempVec;
    const SceneObject& cur = gWorld.sectors[static_cast<size_t>(unit.C)];
    if (cur.f < unit.x || cur.i > unit.x || cur.g < unit.y || cur.j > unit.y || cur.h < unit.z || cur.k > unit.z) {
        for (int32_t i = gWorld.sectorCount - 1; i >= 0; --i) {
            const SceneObject& s = gWorld.sectors[static_cast<size_t>(i)];
            if (s.f > unit.x && s.i < unit.x && s.g > unit.y && s.j < unit.y && s.h > unit.z && s.k < unit.z) {
                unit.C = static_cast<int16_t>(i);
                break;
            }
        }
    }

    if (nArray[0] == 0 && nArray[1] == 0 && nArray[2] == 0) return false;

    int32_t r = radiiInt[static_cast<size_t>(unit.O)];
    nArray[0] = unit.x + nArray[0] * r;
    nArray[1] = unit.y + nArray[1] * r;
    nArray[2] = unit.z + nArray[2] * r;

    const SceneObject& sec = gWorld.sectors[static_cast<size_t>(unit.C)];
    if (sec.f < nArray[0] || sec.i > nArray[0] || sec.g < nArray[1] || sec.j > nArray[1] ||
        sec.h < nArray[2] || sec.k > nArray[2]) {
        for (int32_t i = gWorld.sectorCount - 1; i >= 0; --i) {
            const SceneObject& s = gWorld.sectors[static_cast<size_t>(i)];
            if (s.f > nArray[0] && s.i < nArray[0] && s.g > nArray[1] && s.j < nArray[1] &&
                s.h > nArray[2] && s.k < nArray[2]) {
                pushOutOfSector(unit, i);
                return false;
            }
        }
        if (nArray[0] > sec.f) unit.x += sec.f - nArray[0];
        if (nArray[0] < sec.i) unit.x += sec.i - nArray[0];
        if (nArray[1] > sec.g) unit.y += sec.g - nArray[1];
        if (nArray[1] < sec.j) unit.y += sec.j - nArray[1];
        if (nArray[2] > sec.h) unit.z += sec.h - nArray[2];
        if (nArray[2] < sec.k) unit.z += sec.k - nArray[2];
    }
    return true;
}

void CollisionPhysics::pushApart(const PlayerUnit& source, int32_t targetIdx) {
    if (gWorld.cutsceneMode) return;
    PlayerUnit& target = gWorld.units[static_cast<size_t>(targetIdx)];
    int32_t dx = (source.x - target.x) >> 16;
    int32_t dy = (source.y - target.y) >> 16;
    int32_t dz = (source.z - target.z) >> 16;
    int32_t distSq = dx * dx + dy * dy + dz * dz;
    if (radiiSq[static_cast<size_t>(target.O)] > distSq) {
        int32_t dist = isqrt(distSq);
        int32_t scale = gWorld.invSqrtTable[static_cast<size_t>(dist)];
        int32_t diff = (radiiFixed[static_cast<size_t>(target.O)] >> 16) - dist;
        target.x -= dx * scale * diff;
        target.y -= dy * scale * diff;
        target.z -= dz * scale * diff;
    }
}

bool CollisionPhysics::slideMove(PlayerUnit& unit, int32_t speed) {
    auto& vel = unit.g;
    auto& dir = gWorld.tempVec;
    bool grounded = false;

    const auto& planes = gWorld.sectors[static_cast<size_t>(unit.C)].l;
    const auto& verts = gWorld.sectors[static_cast<size_t>(unit.C)].a;
    const auto& normals = gWorld.planeNormals;
    const int32_t radius = radiiFixed[static_cast<size_t>(unit.O)];

    for (int32_t i = static_cast<int32_t>(planes.size()) - 2; i >= 0; i -= 2) {
        int32_t nIdx = planes[static_cast<size_t>(i)];
        int32_t nx = normals[nIdx];
        int32_t ny = normals[nIdx + 1];
        int32_t nz = normals[nIdx + 2];
        int32_t vIdx = planes[static_cast<size_t>(i + 1)];
        int64_t dist = static_cast<int64_t>(nx) * ((unit.x >> 16) - verts[vIdx]) +
                       static_cast<int64_t>(ny) * ((unit.y >> 16) - verts[vIdx + 1]) +
                       static_cast<int64_t>(nz) * ((unit.z >> 16) - verts[vIdx + 2]);
        if (dist < static_cast<int64_t>(radius)) {
            if (nz > 0) grounded = true;
            int64_t push = static_cast<int64_t>(radius) - dist;
            unit.x = static_cast<int32_t>(unit.x + ((static_cast<int64_t>(nx) * push) >> 16));
            unit.y = static_cast<int32_t>(unit.y + ((static_cast<int64_t>(ny) * push) >> 16));
            unit.z = static_cast<int32_t>(unit.z + ((static_cast<int64_t>(nz) * push) >> 16));

            int64_t dot = (static_cast<int64_t>(nx) * dir[0] +
                           static_cast<int64_t>(ny) * dir[1] +
                           static_cast<int64_t>(nz) * dir[2]) >> 16;
            dir[0] = static_cast<int32_t>(dir[0] - ((static_cast<int64_t>(nx) * dot) >> 16));
            dir[1] = static_cast<int32_t>(dir[1] - ((static_cast<int64_t>(ny) * dot) >> 16));
            dir[2] = static_cast<int32_t>(dir[2] - ((static_cast<int64_t>(nz) * dot) >> 16));
            vel[0] = dir[0] * speed;
            vel[1] = dir[1] * speed;
            vel[2] = dir[2] * speed;
        }
    }

    for (size_t i = 0; i + 2 < gWorld.liftTable.size(); i += 3) {
        if (gWorld.liftTable[i + 2] == 0) continue;
        const MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(gWorld.liftTable[i])];
        if (seg.m - seg.f < unit.x && seg.m + seg.f > unit.x &&
            seg.n - seg.f < unit.y && seg.n + seg.f > unit.y) {
            int64_t dz = static_cast<int64_t>(unit.z - seg.o);
            if (std::abs(dz) <= INT64_C(0x1900000) && dz < static_cast<int64_t>(radius)) {
                unit.z = static_cast<int32_t>(unit.z + (static_cast<int64_t>(radius) - dz));
                vel[2] = 0;
                grounded = true;
            }
        }
    }

    if (collideMeshSegments(unit)) grounded = true;
    return grounded;
}

void CollisionPhysics::stepUnitPhysics(PlayerUnit& unit) {
    auto& force = unit.b;
    auto& vel = unit.g;
    int32_t capIdx = unit.G;
    if (!unit.c) {
        vel[0] += force[0] * 40;
        vel[1] += force[1] * 40;
        vel[2] += force[2] * 40;
    } else {
        vel[2] -= 0x100000;
        capIdx = 2;
    }

    int32_t vx = vel[0] >> 16;
    int32_t vy = vel[1] >> 16;
    int32_t vz = vel[2] >> 16;
    int32_t speed = isqrt(vx * vx + vy * vy + vz * vz);
    int32_t invS = gWorld.invSqrtTable[static_cast<size_t>(speed)];

    gWorld.tempVec[0] = static_cast<int32_t>((static_cast<int64_t>(vel[0]) * invS) >> 16);
    gWorld.tempVec[1] = static_cast<int32_t>((static_cast<int64_t>(vel[1]) * invS) >> 16);
    gWorld.tempVec[2] = static_cast<int32_t>((static_cast<int64_t>(vel[2]) * invS) >> 16);

    int32_t maxSpeed = speedCaps[static_cast<size_t>(unit.O)][static_cast<size_t>(capIdx)];
    if (maxSpeed < speed) {
        speed = maxSpeed;
        vel[0] = gWorld.tempVec[0] * speed;
        vel[1] = gWorld.tempVec[1] * speed;
        vel[2] = gWorld.tempVec[2] * speed;
    } else if (!unit.c && speed > 0) {
        int32_t drag = (unit.O != 0) ? 20 : 16;
        vel[0] += -gWorld.tempVec[0] * drag;
        vel[1] += -gWorld.tempVec[1] * drag;
        vel[2] += -gWorld.tempVec[2] * drag;
    }

    if (speed < 15) {
        vel[0] = 0;
        vel[1] = 0;
        vel[2] = 0;
    }

    unit.H = static_cast<int8_t>(speed);
    unit.x += vel[0];
    unit.y += vel[1];
    unit.z += vel[2];
    unit.c = !slideMove(unit, speed);
    updateUnitSector(unit);
}

void CollisionPhysics::clearAllForces() {
    for (int32_t i = 0; i < gWorld.unitCount; ++i) {
        gWorld.units[static_cast<size_t>(i)].b = {0, 0, 0};
    }
}

int32_t CollisionPhysics::raycastSectorPlanes(int32_t sectorIdx, const TransformVertex& start, TransformVertex& end) {
    int32_t hitPlane = -1;
    const auto& planes = gWorld.sectors[static_cast<size_t>(sectorIdx)].l;
    const auto& verts = gWorld.sectors[static_cast<size_t>(sectorIdx)].a;
    const auto& normals = gWorld.planeNormals;

    for (int32_t i = static_cast<int32_t>(planes.size()) - 2; i >= 0; i -= 2) {
        int32_t nIdx = planes[static_cast<size_t>(i)];
        int32_t vIdx = planes[static_cast<size_t>(i + 1)];
        int32_t d0 = static_cast<int32_t>(
            (static_cast<int64_t>((start.j >> 16) - verts[vIdx]) * normals[nIdx] +
             static_cast<int64_t>((start.k >> 16) - verts[vIdx + 1]) * normals[nIdx + 1] +
             static_cast<int64_t>((start.l >> 16) - verts[vIdx + 2]) * normals[nIdx + 2]) >> 16);
        int32_t d1 = static_cast<int32_t>(
            (static_cast<int64_t>((end.j >> 16) - verts[vIdx]) * normals[nIdx] +
             static_cast<int64_t>((end.k >> 16) - verts[vIdx + 1]) * normals[nIdx + 1] +
             static_cast<int64_t>((end.l >> 16) - verts[vIdx + 2]) * normals[nIdx + 2]) >> 16);

        int64_t w0 = 0;
        int64_t w1 = 0;
        int32_t diff = d1 - d0;
        if (diff > 0) {
            int32_t inv = lookupInv18(diff);
            w0 = static_cast<int64_t>(d1) * inv;
            w1 = static_cast<int64_t>(-d0) * inv;
        } else if (-diff < 33600) {
            int32_t inv = lookupInv18(-diff);
            w0 = static_cast<int64_t>(-d1) * inv;
            w1 = static_cast<int64_t>(d0) * inv;
        } else {
            w0 = -d1;
            w1 = d0;
        }

        if (d1 <= 0) {
            end.j = static_cast<int32_t>((static_cast<int64_t>(start.j) * w0 + static_cast<int64_t>(end.j) * w1) >> 18);
            end.k = static_cast<int32_t>((static_cast<int64_t>(start.k) * w0 + static_cast<int64_t>(end.k) * w1) >> 18);
            end.l = static_cast<int32_t>((static_cast<int64_t>(start.l) * w0 + static_cast<int64_t>(end.l) * w1) >> 18);
            hitPlane = i;
        }
    }
    return hitPlane;
}

bool CollisionPhysics::segmentSphereTest(const TransformVertex& center,
                                         int32_t radiusSq,
                                         const TransformVertex& p0,
                                         TransformVertex& p1) {
    auto distSq = [&](const TransformVertex& p) -> int32_t {
        int32_t dx = p.j - center.j;
        int32_t dy = p.k - center.k;
        int32_t dz = p.l - center.l;
        return ((dx * dx) << 3) + ((dy * dy) << 3) + (dz * dz);
    };

    if (distSq(p0) <= radiusSq) {
        p1.j = p0.j;
        p1.k = p0.k;
        p1.l = p0.l;
        return true;
    }
    if (distSq(p1) <= radiusSq) {
        return true;
    }

    int32_t proj = ((center.j * p0.a + center.k * p0.b + center.l * p0.c) >> 16) -
                   ((p0.j * p0.a + p0.k * p0.b + p0.l * p0.c) >> 16);
    int32_t cx = p0.j + ((proj * p0.a) >> 16);
    int32_t cy = p0.k + ((proj * p0.b) >> 16);
    int32_t cz = p0.l + ((proj * p0.c) >> 16);

    int32_t dx = cx - center.j;
    int32_t dy = cy - center.k;
    int32_t dz = cz - center.l;
    int32_t dSq = ((dx * dx) << 3) + ((dy * dy) << 3) + (dz * dz);

    if (dSq <= radiusSq && proj >= 0 && proj <= center.m) {
        p1.j = cx;
        p1.k = cy;
        p1.l = cz;
        return true;
    }
    return false;
}

int32_t CollisionPhysics::raycastPortal(int32_t sectorIdx,
                                        TransformVertex& start,
                                        const TransformVertex& end,
                                        int32_t ignorePortal) {
    const auto& portalIds = gWorld.sectors[static_cast<size_t>(sectorIdx)].o;
    int32_t pCount = gWorld.sectors[static_cast<size_t>(sectorIdx)].p;

    for (int32_t i = pCount - 1; i >= 0; --i) {
        int32_t pid = portalIds[static_cast<size_t>(i)];
        if (pid < 0 || pid == ignorePortal) continue;

        const PortalQuad& q = gWorld.portals[static_cast<size_t>(pid)];
        const TransformVertex& v0 = q.b[0];
        const TransformVertex& v1 = q.b[1];
        const TransformVertex& v2 = q.b[2];

        int32_t d0 = 0, d1 = 0;
        int32_t minX = 0, maxX = 0, minY = 0, maxY = 0, minZ = 0, maxZ = 0;
        switch (q.a) {
            case 1:
                d0 = start.j - v0.j;
                d1 = end.j - v0.j;
                maxY = std::max({v0.k, v1.k, v2.k});
                minY = std::min({v0.k, v1.k, v2.k});
                maxZ = std::max({v0.l, v1.l, v2.l});
                minZ = std::min({v0.l, v1.l, v2.l});
                break;
            case 2:
                d0 = start.k - v0.k;
                d1 = end.k - v0.k;
                maxX = std::max({v0.j, v1.j, v2.j});
                minX = std::min({v0.j, v1.j, v2.j});
                maxZ = std::max({v0.l, v1.l, v2.l});
                minZ = std::min({v0.l, v1.l, v2.l});
                break;
            case 3:
                d0 = start.l - v0.l;
                d1 = end.l - v0.l;
                maxX = std::max({v0.j, v1.j, v2.j});
                minX = std::min({v0.j, v1.j, v2.j});
                maxY = std::max({v0.k, v1.k, v2.k});
                minY = std::min({v0.k, v1.k, v2.k});
                break;
            default:
                continue;
        }

        if ((d1 >= 0 && d0 <= 0) || (d0 >= 0 && d1 <= 0)) {
            int32_t s0 = d0 >> 16;
            int32_t s1 = d1 >> 16;
            int64_t w0 = 0, w1 = 0;
            if (s1 - s0 > 0) {
                int32_t inv = lookupInv18(s1 - s0);
                w0 = static_cast<int64_t>(s1) * inv;
                w1 = static_cast<int64_t>(-s0) * inv;
            } else if (s0 - s1 >= 33600) {
                w0 = -s1;
                w1 = s0;
            } else {
                int32_t inv = lookupInv18(s0 - s1);
                w0 = static_cast<int64_t>(-s1) * inv;
                w1 = static_cast<int64_t>(s0) * inv;
            }

            int32_t ix = static_cast<int32_t>((static_cast<int64_t>(start.j) * w0 + static_cast<int64_t>(end.j) * w1) >> 18);
            int32_t iy = static_cast<int32_t>((static_cast<int64_t>(start.k) * w0 + static_cast<int64_t>(end.k) * w1) >> 18);
            int32_t iz = static_cast<int32_t>((static_cast<int64_t>(start.l) * w0 + static_cast<int64_t>(end.l) * w1) >> 18);

            bool inside = false;
            if (q.a == 1) inside = !(minZ > iz || minY > iy || maxZ < iz || maxY < iy);
            else if (q.a == 2) inside = !(minZ > iz || minX > ix || maxZ < iz || maxX < ix);
            else if (q.a == 3) inside = !(minX > ix || minY > iy || maxX < ix || maxY < iy);

            if (inside) {
                start.j = ix;
                start.k = iy;
                start.l = iz;
                return pid;
            }
        }
    }
    return -1;
}

void CollisionPhysics::fireHitscan(int32_t unitIdx) {
    PlayerUnit& unit = gWorld.units[static_cast<size_t>(unitIdx)];
    if (unitIdx != 0 ? (!unit.R || unit.Q != 4) : (gWorld.activeWeapon != 4)) return;

    TransformVertex& p0 = gWorld.tempVertsA[8];
    TransformVertex& p1 = gWorld.tempVertsA[9];
    p0.j = unit.x;
    p0.k = unit.y;
    p0.l = unit.z + 0x460000;

    int16_t sec = unit.C;
    int32_t ignorePortal = -1;
    bool tracing = true;

    auto stepRay = [&]() {
        int32_t yaw = (unitIdx == 0) ? gWorld.camYaw : unit.E;
        int32_t pitch = (unitIdx == 0) ? gWorld.camPitch : unit.D;
        p1.j = p0.j + (static_cast<int32_t>((static_cast<int64_t>(-sin360[yaw]) * (-sin360[pitch])) >> 16) << 9);
        p1.k = p0.k + (static_cast<int32_t>((static_cast<int64_t>(-cos360[yaw]) * (-sin360[pitch])) >> 16) << 9);
        p1.l = p0.l + (-cos360[pitch] << 9);
    };

    while (tracing) {
        stepRay();
        while (tracing) {
            int32_t pid = raycastPortal(sec, p0, p1, ignorePortal);
            if (pid != -1) {
                ignorePortal = pid;
                sec = (gWorld.portals[static_cast<size_t>(pid)].c == sec)
                          ? gWorld.portals[static_cast<size_t>(pid)].d
                          : gWorld.portals[static_cast<size_t>(pid)].c;
                continue;
            }
            if (raycastSectorPlanes(sec, p0, p1) == -1) break;
            gWorld.spawnEffect(p1.j, p1.k, p1.l, 2, sec);
            unit.J = p1.j;
            unit.K = p1.k;
            unit.L = p1.l;
            tracing = false;
            break;
        }
        if (tracing) {
            p0.j = p1.j;
            p0.k = p1.k;
            p0.l = p1.l;
        }
    }
}

void CollisionPhysics::raycastCameraTarget() {
    computeForwardDir(gWorld.tempVec.data(), gWorld.camPitch, gWorld.camYaw);
    const PlayerUnit& player = gWorld.units[0];
    TransformVertex& p0 = gWorld.tempVertsA[8];
    TransformVertex& p1 = gWorld.tempVertsA[9];
    p0.j = gWorld.camPos[0];
    p0.k = gWorld.camPos[1];
    p0.l = gWorld.camPos[2];
    p1.j = p0.j + gWorld.tempVec[0] * 7000;
    p1.k = p0.k + gWorld.tempVec[1] * 7000;
    p1.l = p0.l + gWorld.tempVec[2] * 7000;

    int16_t sec = player.C;
    int32_t ignorePortal = -1;
    while (sec != 999) {
        int32_t pid = raycastPortal(sec, p0, p1, ignorePortal);
        if (pid != -1) {
            ignorePortal = pid;
            sec = (gWorld.portals[static_cast<size_t>(pid)].c == sec)
                      ? gWorld.portals[static_cast<size_t>(pid)].d
                      : gWorld.portals[static_cast<size_t>(pid)].c;
            continue;
        }
        if (raycastSectorPlanes(sec, p0, p1) == -1) break;
        return;
    }
}

int32_t CollisionPhysics::raycastMeshBox(TransformVertex& origin,
                                         const TransformVertex& p0,
                                         TransformVertex& p1,
                                         const MeshSegment& seg) {
    const WallSprite& ws = gWorld.wallSprites[static_cast<size_t>(seg.t)];
    int32_t maxX = ws.e + seg.m;
    int32_t maxY = ws.f + seg.n;
    int32_t maxZ = ws.g + seg.o;
    int32_t minX = ws.h + seg.m;
    int32_t minY = ws.i + seg.n;
    int32_t minZ = ws.j + seg.o;
    int64_t bestDist = std::abs(origin.j - p0.j) + std::abs(origin.k - p0.k) + std::abs(origin.l - p0.l);
    int32_t hitAxis = -1;

    auto testSlab = [&](int32_t d0, int32_t d1,
                        int32_t uMin, int32_t vMin, int32_t uMax, int32_t vMax,
                        int axisPick, int32_t pushOffset, int32_t axisCode) {
        if (!((d1 >= 0 && d0 <= 0) || (d0 >= 0 && d1 <= 0))) return;
        int64_t w0 = 0, w1 = 0;
        interpWeights(d0, d1, w0, w1);
        int32_t ix = static_cast<int32_t>((static_cast<int64_t>(p0.j) * w0 + static_cast<int64_t>(p1.j) * w1) >> 18);
        int32_t iy = static_cast<int32_t>((static_cast<int64_t>(p0.k) * w0 + static_cast<int64_t>(p1.k) * w1) >> 18);
        int32_t iz = static_cast<int32_t>((static_cast<int64_t>(p0.l) * w0 + static_cast<int64_t>(p1.l) * w1) >> 18);
        int32_t u = (axisPick == 0) ? iy : ix;
        int32_t v = (axisPick == 2) ? iy : iz;
        if (uMin <= u && vMin <= v && uMax >= u && vMax >= v) {
            p1.j = ix + (axisPick == 0 ? pushOffset : 0);
            p1.k = iy + (axisPick == 1 ? pushOffset : 0);
            p1.l = iz + (axisPick == 2 ? pushOffset : 0);
            hitAxis = axisCode;
        }
    };

    testSlab((maxX - p0.j) >> 16, (maxX - p1.j) >> 16, minY, minZ, maxY, maxZ, 0, +65536, 1);
    testSlab((maxY - p0.k) >> 16, (maxY - p1.k) >> 16, minX, minZ, maxX, maxZ, 1, +65536, 2);
    testSlab((maxZ - p0.l) >> 16, (maxZ - p1.l) >> 16, minX, minY, maxX, maxY, 2, +65536, 3);
    testSlab((p0.j - minX) >> 16, (p1.j - minX) >> 16, minY, minZ, maxY, maxZ, 0, 0, 1);
    testSlab((p0.k - minY) >> 16, (p1.k - minY) >> 16, minX, minZ, maxX, maxZ, 1, 0, 2);
    testSlab((p0.l - minZ) >> 16, (p1.l - minZ) >> 16, minX, minY, maxX, maxY, 2, 0, 3);

    if (static_cast<int64_t>(std::abs(p1.j - p0.j)) + std::abs(p1.k - p0.k) + std::abs(p1.l - p0.l) < bestDist) {
        origin.j = p1.j;
        origin.k = p1.k;
        origin.l = p1.l;
    }
    return hitAxis;
}

void CollisionPhysics::spawnProjectile(const int32_t* pos, const int32_t* dir, const int32_t* params) {
    for (int i = 49; i >= 0; --i) {
        if (gWorld.projectiles[static_cast<size_t>(i)][6] == 0) {
            writeProjectileSlot(gWorld.projectiles[static_cast<size_t>(i)], pos, dir, params, true, false);
            ++gWorld.projectileCount;
            return;
        }
    }
    for (int i = 49; i >= 0; --i) {
        auto& slot = gWorld.projectiles[static_cast<size_t>(i)];
        if (slot[9] <= -2000 && slot[6] != 0) {
            writeProjectileSlot(slot, pos, dir, params, true, false);
            return;
        }
    }
}

void CollisionPhysics::spawnParticle(const int32_t* pos, const int32_t* dir, const int32_t* params) {
    for (int i = 49; i >= 0; --i) {
        if (gWorld.projectiles[static_cast<size_t>(i)][6] == 0) {
            writeProjectileSlot(gWorld.projectiles[static_cast<size_t>(i)], pos, dir, params, false, true);
            ++gWorld.projectileCount;
            return;
        }
    }
    for (int i = 0; i < 50; ++i) {
        auto& slot = gWorld.projectiles[static_cast<size_t>(i)];
        if (slot[9] <= -2000 && slot[6] != 0) {
            writeProjectileSlot(slot, pos, dir, params, false, true);
            return;
        }
    }
}

}  // namespace c3d
