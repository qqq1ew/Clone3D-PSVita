// world_state.cpp - Shared 3D engine state and fixed-point lookup table initialization.
#include "world_state.h"

namespace c3d {

WorldState gWorld;

void WorldState::initTables() {
    // 18-bit reciprocal table (f.L[d] = (1 << 18) / d)
    if (invTable.empty()) {
        invTable.resize(33600, 0);
        invTable[0] = (1 << 18);
        for (size_t i = 1; i < invTable.size(); ++i) {
            invTable[i] = static_cast<int32_t>((1 << 18) / i);
        }
    }

    // 16-bit reciprocal table (f.F[d] = (1 << 16) / d)
    if (invSqrtTable.empty()) {
        invSqrtTable.resize(4096, 0);
        invSqrtTable[0] = (1 << 16);
        for (size_t i = 1; i < invSqrtTable.size(); ++i) {
            invSqrtTable[i] = static_cast<int32_t>((1 << 16) / i);
        }
    }

    if (scratchVerts.empty()) {
        scratchVerts.resize(8192, 0);
    }
    if (sortIndices.empty()) {
        sortIndices.resize(2048, 0);
    }
    if (sortDepths.empty()) {
        sortDepths.resize(2048, 0);
    }
}

void WorldState::spawnEffect(int32_t x, int32_t y, int32_t z, int8_t type, int16_t sector) {
    if (effectCount >= 15) return;
    if (type < 0 || static_cast<size_t>(type) >= effectFrameCounts.size()) return;
    ++effectCount;
    for (size_t i = 0; i < effects.size(); ++i) {
        if (effects[i][4] <= 0) {
            effects[i][0] = x;
            effects[i][1] = y;
            effects[i][2] = z;
            effects[i][3] = type;
            effects[i][4] = effectFrameCounts[static_cast<size_t>(type)] + 1;
            effects[i][5] = sector;
            return;
        }
    }
}

}  // namespace c3d
