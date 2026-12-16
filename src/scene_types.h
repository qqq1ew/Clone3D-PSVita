// scene_types.h - Port of Net Lizard 3D scene/entity data structs (c, e, h, j, p, s, w).
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace c3d {

// Original Java class: `e` (TransformVertexData / clipped vertex & entity sprite state)
struct TransformVertex {
    int32_t a = 0;   // x (fixed-point)
    int32_t b = 0;   // y (fixed-point)
    int32_t c = 0;   // z (fixed-point)
    int16_t d = 0;
    int16_t e = 0;
    int16_t f = 0;   // texture u
    int32_t g = 0;
    int16_t h = 0;   // texture v
    int32_t i = 0;
    int32_t j = 0;   // screen/projected x
    int32_t k = 0;   // screen/projected y
    int32_t l = 0;
    int32_t m = 0;
};

// Original Java class: `j` (PortalQuad / frustum-clipped quad record)
struct PortalQuad {
    int8_t a = 0;
    std::array<TransformVertex, 4> b{};
    int16_t c = 0;
    int16_t d = 0;
    bool e = false;
};

// Original Java class: `c` (SceneObjectData, stored in f.k[])
struct SceneObject {
    std::vector<int16_t> a;
    std::vector<int16_t> b;
    int32_t c = 0;
    int32_t d = 0;
    int16_t e = 0;
    int32_t f = 0;
    int32_t g = 0;
    int32_t h = 0;
    int32_t i = 0;
    int32_t j = 0;
    int32_t k = 0;
    std::vector<int32_t> l;
    int32_t m = 0;
    int32_t n = 0;
    std::array<int8_t, 9> o{{-1, -1, -1, -1, -1, -1, -1, 0, 0}};
    int32_t p = 0;
    int16_t q = 0;
};

// Original Java class: `h` (MeshSegmentData, stored in f.i[])
struct MeshSegment {
    std::vector<int16_t> a;
    std::vector<int16_t> b;
    bool c = false;
    bool d = false;
    int16_t e = 0;
    int32_t f = 0;
    int32_t g = 0;
    int32_t h = 0;
    int32_t i = 0;
    int32_t j = 0;
    int32_t k = 0;
    bool l = false;
    int32_t m = 0;
    int32_t n = 0;
    int32_t o = 0;
    int32_t p = 0;
    int32_t q = 0;
    int16_t r = 0;
    bool s = false;
    int8_t t = 0;
    bool u = true;
};

// Original Java class: `s` (SectorRoomData, stored in f.l[])
struct SectorRoom {
    std::vector<std::vector<int16_t>> a;
    std::vector<int16_t> b;
    int32_t c = 0;
    int32_t d = 0;
    int32_t e = 0;
    int32_t f = 0;
    int32_t g = 0;
    int32_t h = 0;
    std::vector<std::vector<int8_t>> i;
    int32_t j = 0;
    int32_t k = 0;
};

// Original Java class: `w` (WallSpriteData, stored in f.h[])
struct WallSprite {
    std::vector<int16_t> a;
    std::vector<int16_t> b;
    int32_t c = 0;
    int32_t d = 0;
    int32_t e = 0;
    int32_t f = 0;
    int32_t g = 0;
    int32_t h = 0;
    int32_t i = 0;
    int32_t j = 0;
    int32_t k = 0;
};

// Original Java class: `p` (PlayerUnit / actor entity, stored in f.m[])
struct PlayerUnit {
    int8_t a = 0;
    std::array<int32_t, 3> b{};
    bool c = false;
    int8_t d = 20;
    std::vector<std::vector<int16_t>> e;
    std::vector<int16_t> f;
    std::array<int32_t, 3> g{};
    int16_t h = 0;
    bool i = true;
    bool j = false;
    int8_t k = 0;
    bool l = false;
    int8_t m = -1;
    int8_t n = -1;
    int8_t o = 0;
    int32_t p = 0;
    int32_t q = 0;
    int32_t r = 0;
    int32_t s = 0;
    int16_t t = 100;
    int16_t u = 0;
    int8_t v = 0;
    std::vector<std::vector<int8_t>> w;
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;
    int8_t A = 0;
    int8_t B = 0;
    int16_t C = 0;
    int16_t D = 270;
    int16_t E = 0;
    std::array<int32_t, 3> F{};
    int8_t G = 0;
    int8_t H = 0;
    bool I = false;
    int32_t J = 0;
    int32_t K = 0;
    int32_t L = 0;
    int8_t M = 1;
    int8_t N = 0;
    int8_t O = 0;
    bool P = true;
    int8_t Q = 1;
    bool R = false;
};

}  // namespace c3d
