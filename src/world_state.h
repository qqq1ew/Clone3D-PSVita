// world_state.h - Shared 3D engine state and fixed-point lookup tables (extracted from `f.java` / `u.java`).
#pragma once

#include "gfx.h"
#include "scene_types.h"

#include <array>
#include <cstdint>
#include <vector>

namespace c3d {

struct WorldState {
    // Camera & projection (f.bq, f.bp, f.bn, f.aK, f.aL, f.aT, f.bg)
    std::array<int32_t, 3> camPos{};   // f.bq (16.16 fixed-point)
    int32_t camYaw = 0;                // f.bp (0..359 deg)
    int32_t camPitch = 0;              // f.bn (0..359 deg)
    int32_t focalLen = 240;            // f.aK
    int32_t focalLenFixed = 240 << 16; // f.aL
    int32_t camSector = 0;             // f.bg
    std::array<std::array<int32_t, 3>, 5> frustumPlanes{{
        {{0, 0, 240}},
        {{0, -240, 126}},
        {{0, 240, 127}},
        {{240, 0, kHalfW}},
        {{-240, 0, kHalfW + 1}},
    }}; // f.aT

    // Lookup tables (f.L, f.F, f.aZ)
    std::vector<int32_t> invTable;      // f.L (18-bit reciprocal table)
    std::vector<int32_t> invSqrtTable;  // f.F (16-bit reciprocal table)
    std::array<int32_t, 90> polyWrap{
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        1, 0, 1, 0, 1, 0, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 3, 0,
        1, 2, 3, 0, 1, 1, 2, 3, 4, 0, 1, 2, 3, 4, 1, 2, 3, 4, 5, 0,
        1, 2, 3, 1, 2, 3, 4, 5, 6, 0, 1, 2, 1, 2, 3, 4, 5, 6, 7, 0,
        1, 1, 2, 3, 4, 5, 6, 7, 8, 0
    }; // f.aZ

    // Scratch buffers & arrays (f.ar, f.Y, f.T, f.R, f.U, f.bV, f.g, f.af)
    std::vector<int32_t> scratchVerts;  // f.ar
    std::vector<int32_t> sortIndices;   // f.Y
    std::vector<int32_t> sortDepths;    // f.T
    std::array<TransformVertex, 16> tempVertsA{}; // f.R
    std::array<TransformVertex, 16> tempVertsB{}; // f.U
    std::array<int32_t, 3> tempVec{};   // f.bV
    std::vector<int32_t> planeNormals;  // f.g
    std::vector<int16_t> liftTable;     // f.af

    // Software rasterizer framebuffer & textures (f.J, f.W, f.q, f.bQ, f.aO, f.bR, f.aQ, f.H)
    uint32_t* framePixels = nullptr; // f.J (points to active Surface::px.data())
    int32_t activeTex = 0;           // f.W
    int32_t lightLevel = 256;        // f.q (0..256 shade multiplier)
    std::vector<std::vector<uint8_t>> texPixels;   // f.bQ
    std::vector<std::vector<int32_t>> texPalettes; // f.aO
    std::vector<std::vector<uint8_t>> spritePixels;// f.bR
    std::vector<int32_t> spritePalette;            // f.aQ
    std::vector<std::array<int16_t, 8>> spriteHeaders; // f.H

    // Weapon/HUD BIP textures (f.d, f.e, f.ca)
    std::array<std::vector<int32_t>, 12> weaponPalettes{}; // f.d
    std::array<std::vector<uint8_t>, 12> weaponPixels{};   // f.e
    std::array<std::array<int16_t, 3>, 36> weaponMeta{};   // f.ca

    // Level metadata & visibility flags (f.aW, f.bP, f.ah, f.ag, f.z, f.aM, f.al, f.aj, f.am)
    int32_t camRoll = 270;                  // f.bo
    std::vector<uint8_t> levelPaletteTexIds;// f.aW
    std::vector<int16_t> levelUVs;          // f.bP
    std::vector<int16_t> waypointCoords;    // f.ah
    int32_t waypointCount = 0;              // f.ag
    std::vector<int8_t> switchIds;          // f.z
    std::vector<int16_t> sectorFloorCaps;   // f.aM
    std::vector<int8_t> unitStates;         // f.A
    std::array<bool, 57> usedTextures{};    // f.al
    std::array<bool, 59> usedObjects{};     // f.aj
    std::array<bool, 5> usedUnits{};        // f.am
    std::vector<int32_t> drawOrderBuf;      // f.X
    std::vector<int32_t> drawMaskBuf;       // f.S
    std::vector<int32_t> sectorQueue;       // f.O
    int32_t portalQueueCount = 0;           // f.N
    bool hasSkyPortal = false;              // f.bE
    int8_t levelSubMode = 0;                // f.c
    uint8_t loadedTexCount = 0;             // f.r

    // Dynamic lighting, weapon bob/recoil, and screen flash (f.P, f.cd, f.cf, f.cb, f.D, f.bX, f.bi, f.bI, f.bJ, f.aY, f.by, f.aP)
    bool dynamicLightOn = false;            // f.P
    int32_t dynamicLightX = 0;              // f.cd
    int32_t dynamicLightY = 0;              // f.cf
    int16_t screenTint = 255;               // f.cb
    int8_t weaponDrawShift = 0;             // f.D
    int8_t weaponKick = 0;                  // f.bX
    int16_t weaponBobIdx = 0;               // f.bi
    int8_t weaponBobX = 0;                  // f.bI
    int8_t weaponBobY = 0;                  // f.bJ
    int8_t weaponFlashFrame = 0;            // f.aY
    int8_t weaponAnimFrame = 0;             // f.by
    std::array<int32_t, 128> weaponPalScratch{}; // f.aP
    std::vector<int8_t> unitVisStates;      // f.A (replaced by unitStates)

    // Weapon inventory, ammo, and combat state (f.bF, f.t, f.s, f.Z, f.E, f.by, f.aY, f.bW, f.bY, f.aD, f.bf, f.aU, f.aA, f.aB, f.ai)
    std::array<uint8_t, 7> weaponsOwned{1, 0, 0, 0, 0, 0, 0}; // f.bF
    std::array<int8_t, 7> clipAmmo{0, 0, 0, 0, 0, 0, 0};      // f.t
    std::array<int8_t, 7> reserveAmmo{0, 0, 0, 0, 0, 0, 0};   // f.s
    std::array<int8_t, 4> destroyedMeshHistory{-1, -1, -1, -1}; // f.Z
    int32_t pendingWeapon = 0;   // f.E
    bool isWalking = false;      // f.bW
    int8_t weaponBobDir = 4;     // f.bY
    int8_t playerVehicleTicks = 0; // f.aD
    int16_t projTestSector = 0;  // f.bf
    int16_t projLastPortal = -1; // f.aU
    int8_t debrisCounterA = 0;   // f.aA
    int8_t debrisCounterB = 0;   // f.aB
    bool autoAimDisabled = false;// f.ai
    int32_t playerScore = 0;     // r.b(int) accumulator
    bool godMode = false;        // v.l
    void (*onPlayerHurt)(int32_t dmg) = nullptr; // r.q() hook
    void (*onWeaponSound)(int32_t weaponId) = nullptr; // r.i(int) hook

    // Scene containers (f.h, f.i, f.j, f.k, f.l, f.m)
    std::vector<WallSprite> wallSprites;   // f.h
    std::vector<MeshSegment> meshSegments; // f.i
    std::vector<PortalQuad> portals;       // f.j
    std::vector<SceneObject> sectors;      // f.k
    std::vector<SectorRoom> sectorRooms;   // f.l
    std::vector<PlayerUnit> units;         // f.m

    int16_t meshSegmentCount = 0; // f.aJ
    int16_t sectorCount = 0;      // f.bh
    int16_t unitCount = 0;        // f.bU

    // Active weapon / projectile / effect state (f.bZ, f.bv, f.bD, f.bL, f.bM)
    int32_t activeWeapon = 0; // f.bZ
    std::array<std::array<int32_t, 16>, 50> projectiles{}; // f.bv
    int16_t projectileCount = 0; // f.bD
    std::array<std::array<int32_t, 8>, 16> effects{}; // f.bL
    int16_t effectCount = 0; // f.bM
    std::array<int32_t, 11> effectFrameCounts{4, 2, 1, 1, 2, 1, 1, 1, 1, 1, 4}; // f.ch lengths

    // Cutscene & multiplayer/level flags (u.c, f.G, k.b, r.au, r.ac)
    bool cutsceneMode = false;
    bool multiplayerMode = false; // f.G
    bool isNetHost = false;       // k.b
    int32_t netWaitFlag = 0;      // r.au
    int32_t currentLevel = 0;     // r.ac

    // Door / turret / sector visibility state (f.aN, f.bd, f.be, f.V, f.I)
    std::vector<int8_t> sectorFlags;   // f.aN
    std::vector<int8_t> doorStates;    // f.bd (5 bytes per door)
    std::vector<int16_t> doorPitches;  // f.be
    int8_t activeDoorTrigger = -1;     // f.V
    std::array<int8_t, 7> weaponCooldowns{6, 4, 9, 2, 20, 4, 5}; // f.I

    // Level progression, triggers, camera inertia, and HUD/screen flow (f.*, r.*)
    int32_t camYawVel = 0;             // f.bk
    int32_t camPitchVel = 0;           // f.bj
    bool camTurning = false;           // f.bS
    bool camPitching = false;          // f.bT
    int8_t activeButtonTrigger = 0;    // f.C
    int8_t lastPressedButton = 0;      // f.ad
    int8_t nearTerminalId = -1;        // f.bN
    int8_t respawnWaypointA = 0;       // f.a
    int8_t respawnWaypointB = 1;       // f.b
    int16_t levelKills = 0;            // f.ab
    int16_t regenCounter = 0;          // f.f
    int16_t respawnTimer = 0;          // f.Q
    int16_t deathCamDist = 300;        // f.K
    int32_t deathCamDir = 1;           // f.u
    int32_t unlockedLevel = 1;         // r.af
    int8_t cutsceneBars = 0;           // r.an
    int8_t moveSpeedIdx = 0;           // r.al
    bool turnSmooth = true;            // r.L
    bool autoPitchCenter = true;       // r.x
    int8_t commandMode = 0;            // v.b (squad command)
    int8_t squadCommandFlag = 0;       // r.au / net command sync
    int16_t currentLevelScore = 0;     // r.ah
    std::array<int16_t, 11> levelScores{}; // r.ak
    bool levelExitRequested = false;   // Set when f.P() triggers level completion
    bool gameWon = false;              // Set when level >= 12 completes
    int8_t openedTerminalId = -1;      // Set when f.x() opens a terminal
    int8_t uiScreenId = 0;             // v.E
    bool uiShowMenu = false;           // v.p
    bool uiShowSubtitle = false;       // v.K
    bool menuPaused = false;           // r.f
    bool hasSavedGame = false;         // r.D
    bool soundEnabled = true;          // r.ap
    bool vibraEnabled = true;          // r.aA
    bool musicEnabled = true;          // r.ag (Vita mixes MIDI + SFX simultaneously)
    int8_t difficulty = 1;             // q.b
    int8_t controlPreset = 0;          // r.B
    bool quitRequested = false;        // !r.A
    bool minigameActive = false;       // r.M
    bool squadMenuOpen = false;        // r.Z
    void (*onLevelComplete)() = nullptr;
    void (*onTerminalOpen)(int8_t terminalSegIdx) = nullptr;
    void (*onForceRepaint)() = nullptr;

    // Engine callbacks for UnitAI -> 3D engine firing
    void (*onUnitFire)(PlayerUnit& unit) = nullptr;
    void (*onTurretFire)(MeshSegment& seg, int32_t pitch, int32_t yaw, int32_t sector) = nullptr;

    void initTables();
    void spawnEffect(int32_t x, int32_t y, int32_t z, int8_t type, int16_t sector);
};

extern WorldState gWorld;

}  // namespace c3d
