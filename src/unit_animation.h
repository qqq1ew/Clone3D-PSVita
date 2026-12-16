// unit_animation.h - Port of Net Lizard class `y` (UnitAnimation).
#pragma once

#include "scene_types.h"

#include <array>
#include <cstdint>

namespace c3d {

class UnitAnimation {
public:
    // y.e(p) -> advance keyframe animation for unit based on its type (unit.O).
    static void step(PlayerUnit& unit);

private:
    static void stepHumanoid(PlayerUnit& unit);   // y.c
    static void stepSpiderOrBot(PlayerUnit& unit); // y.a
    static void stepVehicle(PlayerUnit& unit);    // y.d
    static void stepTurret(PlayerUnit& unit);     // y.b
};

}  // namespace c3d
