// level_loader.h - Port of Net Lizard 3D level, BIP texture, object mesh, and unit model loaders (`f.java`).
#pragma once

#include <cstdint>
#include <vector>

namespace c3d {

class LevelLoader {
public:
    // BIP paletted texture decoders: f.b(byte[]) & f.a(byte[], boolean, int, int, int, int)
    static bool decodeBipPalette(const std::vector<uint8_t>& raw, std::vector<int32_t>& outPalette);
    static bool decodeBipPixels(const std::vector<uint8_t>& raw,
                                bool cropSubrect,
                                int32_t sx,
                                int32_t sy,
                                int32_t sw,
                                int32_t sh,
                                std::vector<uint8_t>& outPixels);

    // Load weapon/HUD sprites (fp1..fp11): f.C()
    static void loadWeaponSprites();

    // Load level geometry, portals, objects, and units: f.c(int) -> E/F/b/aj/ak/i/I
    static bool loadLevel(int32_t levelNum);
    static void unloadLevel();

private:
    static bool loadLevelGeometry(int32_t levelNum); // f.b(int)
    static void loadObjectMeshes();                  // f.aj()
    static void loadUnitModels();                    // f.ak() + f.D()
    static void pruneUnusedAnimFrames();             // f.i()
    static void loadLevelTexturesAndSprites();       // f.I() + f.ai()
};

}  // namespace c3d
