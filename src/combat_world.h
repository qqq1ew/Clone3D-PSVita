// combat_world.h - Port of Net Lizard `f.java` combat, projectiles, damage, pickups, and weapon logic.
#pragma once

#include "scene_types.h"

#include <cstdint>

namespace c3d {

class CombatWorld {
public:
    static void initCallbacks();
    static void clearProjectilesAndEffects(); // f.f()

    // Per-frame world updates
    static void tickWorld();                  // steps projectiles, effects, pickups, weapon timers, level9 anomaly
    static void updateProjectiles();          // f.a()
    static void updateEffects();              // f.b()
    static void pickupNearbyItems();          // f.z()
    static void updateWeaponTimers();         // f.ab(), f.af(), f.U(), f.Z()
    static void updateLevel9Anomaly();        // f.ac()

    // Weapon firing & ammo
    static bool consumeAmmo();                // f.w()
    static void playerFire();                 // f.Y()
    static void unitFire(PlayerUnit& unit);   // f.f(p)
    static void turretFire(MeshSegment& seg, int32_t pitch, int32_t yaw, int32_t sector); // f.a(h, int, int, int)
    static void cycleWeapon(int32_t dir);
    static void collectItem(MeshSegment& item); // f.a(h)

    // Particles & debris
    static void spawnBlood(int32_t x, int32_t y, int32_t z, int32_t sector);   // f.a(int,int,int,int)
    static void spawnSparks(int32_t x, int32_t y, int32_t z, int32_t sector);  // f.b(int,int,int,int)
    static void spawnDebris(int32_t x, int32_t y, int32_t z, int32_t sector, int8_t type); // f.a(int,int,int,int,byte)

    // Damage & death
    static void applySplashDamage(const TransformVertex& pos, int16_t sector); // f.a(e, short)
    static void damageUnit(PlayerUnit& unit, const int32_t* proj, const TransformVertex& hitPos); // f.a(p, int[], e)
    static void explodeUnit(PlayerUnit& unit, bool spawnGibs);               // f.a(p, boolean)
    static void killUnit(PlayerUnit& unit, int8_t dirFlag, int8_t gibFlag);    // f.a(p, byte, byte)
    static void dropUnitWeapon(const PlayerUnit& unit);                        // f.b(p)
    static void decayCorpse(PlayerUnit& unit);                                 // f.d(p)
    static void resetUnit(PlayerUnit& unit);                                   // f.h(p)
};

}  // namespace c3d
