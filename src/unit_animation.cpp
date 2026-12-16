// unit_animation.cpp - Port of Net Lizard class `y` (UnitAnimation).
#include "unit_animation.h"

namespace c3d {

namespace {

// y.b: {frameCount, startOffset} pairs per animation state for entity types O = 0..4.
const uint8_t kAnimDesc0[22] = {1, 0, 8, 1, 6, 10, 1, 17, 6, 18, 1, 25, 6, 26, 5, 33, 4, 38, 1, 42, 1, 43};
const uint8_t kAnimDesc2[16] = {1, 0, 8, 1, 1, 10, 8, 11, 1, 20, 8, 21, 5, 30, 1, 35};
const uint8_t kAnimDesc3[8]  = {1, 0, 8, 1, 1, 10, 1, 11};
const uint8_t kAnimDesc4[6]  = {1, 0, 11, 0, 1, 11};

const uint8_t* const kAnimDescs[5] = {kAnimDesc0, kAnimDesc0, kAnimDesc2, kAnimDesc3, kAnimDesc4};

// y.a: frame index lookup sequences per entity type O = 0..4.
const uint8_t kAnimFrames0[44] = {
    26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 0,
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
    22, 23, 24, 25, 20, 25
};
const uint8_t kAnimFrames2[36] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17,
    18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 34
};
const uint8_t kAnimFrames3[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
const uint8_t kAnimFrames4[12] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 3};

const uint8_t* const kAnimFrames[5] = {kAnimFrames0, kAnimFrames0, kAnimFrames2, kAnimFrames3, kAnimFrames4};

inline void applyFrame(PlayerUnit& unit) {
    size_t typeIdx = static_cast<size_t>(unit.O);
    size_t stateIdx = static_cast<size_t>(unit.N);
    uint8_t baseOffset = kAnimDescs[typeIdx][(stateIdx << 1) + 1];
    unit.h = static_cast<int16_t>(kAnimFrames[typeIdx][baseOffset + static_cast<size_t>(unit.k)]);
}

inline bool isMoving(const PlayerUnit& unit) {
    return unit.b[0] != 0 || unit.b[1] != 0 || unit.b[2] != 0;
}

}  // namespace

void UnitAnimation::stepHumanoid(PlayerUnit& unit) {
    if (unit.N < 7) {
        unit.N = 0;
        if (unit.R) {
            if (unit.Q == 1) unit.N = 3;
            if (unit.Q > 1) unit.N = 5;
        }
        if (isMoving(unit)) {
            if (unit.G < 2 || unit.Q != 0) {
                unit.N = static_cast<int8_t>(1 + unit.G);
                if (unit.R) {
                    if (unit.Q == 1) {
                        unit.N = 4;
                        unit.G = 1;
                    }
                    if (unit.Q > 1) {
                        unit.N = 6;
                        unit.G = 1;
                    }
                }
            } else {
                unit.N = 1;
            }
        }
    }

    unit.k = static_cast<int8_t>(unit.k + 1);
    if (unit.k >= kAnimDescs[static_cast<size_t>(unit.O)][static_cast<size_t>(unit.N) << 1]) {
        unit.k = 0;
        if (unit.l) {
            unit.N = (unit.N == 7) ? 9 : 10;
            unit.i = false;
        }
    }
    applyFrame(unit);
}

void UnitAnimation::stepSpiderOrBot(PlayerUnit& unit) {
    if (unit.N < 6) {
        unit.N = 0;
        if (unit.R) {
            if (unit.Q == 1) unit.N = 2;
            if (unit.Q > 1) unit.N = 4;
        }
        if (isMoving(unit)) {
            if (unit.G < 2 || unit.Q != 0) {
                unit.N = static_cast<int8_t>(1 + unit.G);
                if (unit.Q == 1) {
                    unit.N = 3;
                    unit.G = 1;
                }
                if (unit.Q > 1) {
                    unit.N = 5;
                    unit.G = 1;
                }
            } else {
                unit.N = 1;
            }
        }
    }

    unit.k = static_cast<int8_t>(unit.k + 1);
    if (unit.k >= kAnimDescs[static_cast<size_t>(unit.O)][static_cast<size_t>(unit.N) << 1]) {
        unit.k = 0;
        if (unit.l) {
            unit.N = 7;
            unit.i = false;
        }
    }
    applyFrame(unit);
}

void UnitAnimation::stepVehicle(PlayerUnit& unit) {
    if (!unit.l) {
        if (unit.N < 2) unit.N = 0;
        if (isMoving(unit)) unit.N = 1;
    }

    unit.k = static_cast<int8_t>(unit.k + 1);
    if (unit.k >= kAnimDescs[static_cast<size_t>(unit.O)][static_cast<size_t>(unit.N) << 1]) {
        unit.k = 0;
        if (unit.N > 1) unit.N = 0;
        if (unit.l) {
            unit.N = 7;
            unit.i = false;
            return;
        }
    }
    applyFrame(unit);
}

void UnitAnimation::stepTurret(PlayerUnit& unit) {
    unit.k = static_cast<int8_t>(unit.k + 1);
    if (unit.k >= kAnimDescs[static_cast<size_t>(unit.O)][static_cast<size_t>(unit.N) << 1]) {
        unit.k = 0;
        if (unit.l) {
            unit.N = 2;
            unit.i = false;
        }
    }
    applyFrame(unit);
}

void UnitAnimation::step(PlayerUnit& unit) {
    if (!unit.i) return;
    switch (unit.O) {
        case 0:
        case 1:
            stepHumanoid(unit);
            break;
        case 2:
            stepSpiderOrBot(unit);
            break;
        case 3:
            stepVehicle(unit);
            break;
        case 4:
            stepTurret(unit);
            break;
        default:
            break;
    }
}

}  // namespace c3d
