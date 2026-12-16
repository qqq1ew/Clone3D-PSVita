// level_mechanics.h - Port of Net Lizard `f.java` level mechanics, triggers, progression, and camera controller.
#pragma once

#include "scene_types.h"

#include <cstdint>

namespace c3d {

class LevelMechanics {
public:
    static void resetLevelState(int32_t levelNum);        // f.e(int)
    static void stepLevelSystems();                       // f.N, B, A, Q, y, q/R, S, T, P
    static void updateDoorsProximity();                   // f.R()
    static void updateLifts();                            // f.A()
    static void updatePlayerLight();                      // f.B()
    static void updateProximityTriggers();                // f.N()
    static void activateButton();                         // f.s()
    static void updateWaypointsAndRespawn();              // f.Q() + f.y()
    static void updateTerminalsProximity();               // f.x()
    static void updatePlayerRegen();                      // f.S()
    static bool checkExitReached();                       // f.P()
    static bool completeLevel();                          // f.O()

    static void updateCameraAndDeath();                   // f.d(), f.c(), f.a(p), f.af(), f.ah()
    static void updatePlayerBob();                        // f.af()
    static bool updateAutoAimPitch();                     // f.ah()
    static void decayUnitSpread(PlayerUnit& unit);        // f.g(p)
    static void addUnitSpread(PlayerUnit& unit);          // f.e(p)

    static void issueSquadCommand(int8_t commandMode);    // f.g()
    static void toggleVehicle();                          // f.g(0) / f.a(0)
    static void interactOrToggleVehicle();                // r.P==48 handler

    // Player movement & camera controls (f.M/J/K/L/i/j/h/k/ae/ad/W)
    static void moveForward();                            // f.M()
    static void moveBackward();                           // f.J()
    static void strafeLeft();                             // f.K()
    static void strafeRight();                            // f.L()
    static void turnLeft(int32_t speed);                  // f.i(int)
    static void turnRight(int32_t speed);                 // f.j(int)
    static void pitchUp(int32_t speed);                   // f.h(int)
    static void pitchDown(int32_t speed);                 // f.k(int)
    static void tiltUp();                                 // f.ae()
    static void tiltDown();                               // f.ad()
    static void turretFire();                             // f.W()

    static bool isUnitNearSector(const SceneObject& sec); // f.a(c)
};

}  // namespace c3d
