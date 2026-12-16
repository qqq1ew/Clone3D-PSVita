// level_loader.cpp - Port of Net Lizard 3D level, BIP texture, object mesh, and unit model loaders (`f.java`).
#include "level_loader.h"
#include "collision_physics.h"
#include "resource_manager.h"
#include "world_state.h"

#include <algorithm>
#include <cstdio>

namespace c3d {

namespace {

inline int32_t readU16LE(const std::vector<uint8_t>& buf, size_t off) {
    if (off + 1 >= buf.size()) return 0;
    return static_cast<int32_t>(buf[off]) | (static_cast<int32_t>(buf[off + 1]) << 8);
}

inline int16_t readS16LE(const std::vector<uint8_t>& buf, size_t off) {
    return static_cast<int16_t>(readU16LE(buf, off));
}

inline int32_t readS8(const std::vector<uint8_t>& buf, size_t off) {
    if (off >= buf.size()) return 0;
    return static_cast<int8_t>(buf[off]);
}

inline int32_t readU8(const std::vector<uint8_t>& buf, size_t off) {
    if (off >= buf.size()) return 0;
    return buf[off];
}

int32_t readBipHeaderField(const std::vector<uint8_t>& buf, int8_t field) {
    if (buf.size() < 6) return 0;
    if (field == 2) return static_cast<int8_t>(buf[4]);
    const bool hasAlpha = (buf[3] == 1);
    const int32_t palCount = buf[5];
    size_t pos = hasAlpha ? (5u + static_cast<size_t>(palCount << 2))
                          : (5u + static_cast<size_t>(palCount * 3));
    if (field == 1) pos += 2;
    if (pos + 2 >= buf.size()) return 0;
    uint16_t hi = buf[pos + 1];
    uint16_t lo = buf[pos + 2];
    return static_cast<int32_t>((hi << 8) | lo);
}

const std::array<int32_t, 8> kUnitMaxHp{100, 100, 100, 1024, 80, 2000, 100, 2500}; // f.ae

}  // namespace

bool LevelLoader::decodeBipPalette(const std::vector<uint8_t>& raw, std::vector<int32_t>& outPalette) {
    outPalette.clear();
    if (raw.size() < 6) return false;

    const bool hasAlpha = (raw[3] == 1);
    const int32_t count = raw[5];
    size_t idx = 5;

    outPalette.resize(static_cast<size_t>(count), 0);
    if (!hasAlpha) {
        for (int32_t i = 0; i < count; ++i) {
            if (idx + 3 >= raw.size()) break;
            uint32_t r = raw[++idx];
            uint32_t g = raw[++idx];
            uint32_t b = raw[++idx];
            outPalette[static_cast<size_t>(i)] = static_cast<int32_t>((r << 16) | (g << 8) | b);
        }
    } else {
        for (int32_t i = 0; i < count; ++i) {
            if (idx + 4 >= raw.size()) break;
            uint8_t a = raw[++idx];
            if (a != 0) {
                uint32_t r = raw[++idx];
                uint32_t g = raw[++idx];
                uint32_t b = raw[++idx];
                outPalette[static_cast<size_t>(i)] = static_cast<int32_t>(0xFF000000u | (r << 16) | (g << 8) | b);
            } else {
                idx += 3;
                outPalette[static_cast<size_t>(i)] = 0;
            }
        }
    }
    return true;
}

bool LevelLoader::decodeBipPixels(const std::vector<uint8_t>& raw,
                                  bool cropSubrect,
                                  int32_t sx,
                                  int32_t sy,
                                  int32_t sw,
                                  int32_t sh,
                                  std::vector<uint8_t>& outPixels) {
    outPixels.clear();
    if (raw.size() < 8) return false;

    const bool hasAlpha = (raw[3] == 1);
    const bool rawToEof = (raw[4] == 1);
    const int32_t palCount = raw[5];
    size_t pos = hasAlpha ? (5u + static_cast<size_t>(palCount << 2))
                          : (5u + static_cast<size_t>(palCount * 3));

    auto readPairBE = [&](size_t& p) -> int32_t {
        uint16_t hi = raw[++p];
        uint16_t lo = raw[++p];
        return static_cast<int32_t>((hi << 8) | lo);
    };

    if (!cropSubrect) {
        if (pos + 5 >= raw.size()) return false;
        int32_t w = readPairBE(pos);
        int32_t h = readPairBE(pos);
        ++pos;  // skip padding/format byte

        if (!rawToEof) {
            size_t total = static_cast<size_t>(std::max(0, w) * std::max(0, h));
            outPixels.resize(total, 0);
            for (size_t i = 0; i < total && pos + 1 < raw.size(); ++i) {
                outPixels[i] = raw[++pos];
            }
        } else {
            ++pos;
            if (pos > raw.size()) return false;
            outPixels.assign(raw.begin() + static_cast<std::ptrdiff_t>(pos), raw.end());
        }
        return true;
    }

    if (pos + 6 >= raw.size() || sw <= 0 || sh <= 0) return false;
    int32_t sheetW = readPairBE(pos);
    pos += 2;
    if (sheetW < 0) sheetW += 256;
    pos += static_cast<size_t>(sy * sheetW + sx) + 2;

    outPixels.resize(static_cast<size_t>(sw * sh), 0);
    size_t dst = 0;
    for (int32_t y = 0; y < sh; ++y) {
        size_t rowOff = pos + static_cast<size_t>(y * sheetW);
        for (int32_t x = 0; x < sw; ++x) {
            outPixels[dst++] = (rowOff + static_cast<size_t>(x) < raw.size())
                                 ? raw[rowOff + static_cast<size_t>(x)]
                                 : 0;
        }
    }
    return true;
}

void LevelLoader::loadWeaponSprites() {
    auto& rm = ResourceManager::instance();
    for (int i = 1; i < 12; ++i) {
        char nameBuf[32];
        std::snprintf(nameBuf, sizeof(nameBuf), "fp%d", i);
        std::vector<uint8_t> raw;
        if (!rm.loadRawBytes(nameBuf, raw)) continue;
        decodeBipPalette(raw, gWorld.weaponPalettes[static_cast<size_t>(i)]);
        decodeBipPixels(raw, false, 0, 0, 0, 0, gWorld.weaponPixels[static_cast<size_t>(i)]);
        gWorld.weaponMeta[static_cast<size_t>(i)][0] = static_cast<int16_t>(readBipHeaderField(raw, 0));
        gWorld.weaponMeta[static_cast<size_t>(i)][1] = static_cast<int16_t>(readBipHeaderField(raw, 1));
        gWorld.weaponMeta[static_cast<size_t>(i)][2] = static_cast<int16_t>(readBipHeaderField(raw, 2));
    }
}

bool LevelLoader::loadLevelGeometry(int32_t levelNum) {
    auto& rm = ResourceManager::instance();
    gWorld.levelSubMode = (levelNum == 9) ? 61 : 0;

    char lvlName[32];
    std::snprintf(lvlName, sizeof(lvlName), "lvl%d", levelNum);
    std::vector<uint8_t> raw;
    if (!rm.loadRawBytes(lvlName, raw) || raw.size() < 16) return false;

    size_t off = 0;
    auto nextU16 = [&]() -> int32_t {
        int32_t v = readU16LE(raw, off);
        off += 2;
        return v;
    };
    auto nextS16 = [&]() -> int16_t {
        int16_t v = readS16LE(raw, off);
        off += 2;
        return v;
    };

    // Texture palette lookup list
    int32_t texListLen = nextU16();
    gWorld.levelPaletteTexIds.resize(static_cast<size_t>(texListLen), 0);
    for (int32_t i = 0; i < texListLen; ++i) {
        gWorld.levelPaletteTexIds[static_cast<size_t>(i)] = static_cast<uint8_t>(nextU16());
    }

    // Initial camera pose
    gWorld.camPos[0] = nextU16() << 16;
    gWorld.camPos[1] = nextU16() << 16;
    gWorld.camPos[2] = nextU16() << 16;
    gWorld.camPitch = nextU16();
    gWorld.camYaw = nextU16();
    if (gWorld.camYaw > 361) gWorld.camYaw -= 65536;
    if (gWorld.camPitch > 361) gWorld.camPitch -= 65536;
    gWorld.camYaw = (gWorld.camYaw < 0) ? -gWorld.camYaw : (360 - gWorld.camYaw);
    if (gWorld.camYaw == 360) gWorld.camYaw = 0;
    gWorld.camPitch = (gWorld.camPitch < 0) ? (270 + gWorld.camPitch) : (270 - gWorld.camPitch);
    if (gWorld.camPitch == 360) gWorld.camPitch = 0;
    gWorld.camRoll = 270;

    // Sector count, normal table, UV table
    gWorld.sectorCount = static_cast<int16_t>(nextU16());
    int32_t normalCount = nextU16();
    gWorld.planeNormals.resize(static_cast<size_t>(normalCount), 0);
    for (int32_t i = 0; i + 2 < normalCount; i += 3) {
        gWorld.planeNormals[static_cast<size_t>(i + 0)] = static_cast<int32_t>((static_cast<int64_t>(nextS16()) * 65536) / 10000);
        gWorld.planeNormals[static_cast<size_t>(i + 1)] = static_cast<int32_t>((static_cast<int64_t>(nextS16()) * 65536) / 10000);
        gWorld.planeNormals[static_cast<size_t>(i + 2)] = static_cast<int32_t>((static_cast<int64_t>(nextS16()) * 65536) / 10000);
    }

    int32_t uvCount = nextU16();
    gWorld.levelUVs.resize(static_cast<size_t>(uvCount), 0);
    for (int32_t i = 0; i + 1 < uvCount; i += 2) {
        gWorld.levelUVs[static_cast<size_t>(i + 0)] = static_cast<int16_t>((128LL * nextU16()) / 100);
        gWorld.levelUVs[static_cast<size_t>(i + 1)] = static_cast<int16_t>((128LL * nextU16()) / 100);
    }

    // Sectors
    gWorld.sectors.assign(static_cast<size_t>(gWorld.sectorCount), SceneObject{});
    gWorld.sectorFlags.assign(static_cast<size_t>(gWorld.sectorCount), 0);

    for (int32_t s = 0; s < gWorld.sectorCount; ++s) {
        SceneObject& sec = gWorld.sectors[static_cast<size_t>(s)];
        sec.f = nextU16() << 16;
        sec.g = nextU16() << 16;
        sec.h = nextU16() << 16;
        sec.i = nextU16() << 16;
        sec.j = nextU16() << 16;
        sec.k = nextU16() << 16;

        int32_t vCount = nextU16();
        int32_t fCount = nextU16();
        sec.m = vCount;
        sec.n = fCount;
        sec.a.resize(static_cast<size_t>(vCount * 3), 0);
        sec.b.resize(static_cast<size_t>(fCount * 7), 0);

        for (int32_t v = 0; v < vCount; ++v) {
            sec.a[static_cast<size_t>(v * 3 + 0)] = nextS16();
            sec.a[static_cast<size_t>(v * 3 + 1)] = nextS16();
            sec.a[static_cast<size_t>(v * 3 + 2)] = nextS16();
        }
        for (int32_t f = 0; f < fCount; ++f) {
            sec.b[static_cast<size_t>(f * 7 + 0)] = static_cast<int16_t>(nextU16() * 3);
            sec.b[static_cast<size_t>(f * 7 + 1)] = static_cast<int16_t>(nextU16() * 3);
            sec.b[static_cast<size_t>(f * 7 + 2)] = static_cast<int16_t>(nextU16() * 3);
        }

        int32_t planeCount = nextU16();
        sec.l.resize(static_cast<size_t>(planeCount * 2), 0);
        for (int32_t p = 0; p < planeCount; ++p) {
            sec.l[static_cast<size_t>(p * 2 + 0)] = nextU16() * 3;
            int32_t fIdx = nextU16();
            sec.l[static_cast<size_t>(p * 2 + 1)] = sec.b[static_cast<size_t>(fIdx * 7)];
        }
        sec.c = (sec.f + sec.i) >> 1;
        sec.d = (sec.g + sec.j) >> 1;

        for (int32_t f = 0; f < fCount; ++f) {
            sec.b[static_cast<size_t>(f * 7 + 3)] = static_cast<int16_t>(nextU16() << 1);
            sec.b[static_cast<size_t>(f * 7 + 4)] = static_cast<int16_t>(nextU16() << 1);
            sec.b[static_cast<size_t>(f * 7 + 5)] = static_cast<int16_t>(nextU16() << 1);
        }

        for (int32_t f = 0; f < fCount; ++f) {
            int32_t texId = readU8(raw, off++);
            sec.b[static_cast<size_t>(f * 7 + 6)] = static_cast<int16_t>(texId);
            if (texId < 50) {
                gWorld.usedTextures[static_cast<size_t>(texId)] = true;
            }
        }
        for (int32_t f = 0; f < fCount; ++f) {
            int32_t light = readU8(raw, off++);
            if (light < 105) light = 105;
            int32_t texByte = sec.b[static_cast<size_t>(f * 7 + 6)] & 0xFF;
            sec.b[static_cast<size_t>(f * 7 + 6)] = static_cast<int16_t>((light << 8) | texByte);
        }
    }

    // Portals
    int32_t portalCount = nextU16();
    gWorld.portals.assign(static_cast<size_t>(portalCount), PortalQuad{});
    gWorld.hasSkyPortal = false;
    for (int32_t p = 0; p < portalCount; ++p) {
        PortalQuad& q = gWorld.portals[static_cast<size_t>(p)];
        for (int v = 0; v < 4; ++v) {
            q.b[static_cast<size_t>(v)].j = nextU16() << 16;
            q.b[static_cast<size_t>(v)].k = nextU16() << 16;
            q.b[static_cast<size_t>(v)].l = nextU16() << 16;
        }
        int32_t nx = static_cast<int32_t>((static_cast<int64_t>(nextS16()) * 65536) / 10000);
        int32_t ny = static_cast<int32_t>((static_cast<int64_t>(nextS16()) * 65536) / 10000);
        int32_t nz = static_cast<int32_t>((static_cast<int64_t>(nextS16()) * 65536) / 10000);
        q.c = static_cast<int16_t>(nextU16() - 1);
        q.d = static_cast<int16_t>(nextU16() - 1);
        if (q.c == 999 || q.d == 999) gWorld.hasSkyPortal = true;
        if (nx != 0) q.a = 1;
        else if (ny != 0) q.a = 2;
        else if (nz != 0) q.a = 3;
    }

    for (int32_t p = 0; p < portalCount; ++p) {
        const PortalQuad& q = gWorld.portals[static_cast<size_t>(p)];
        if (q.c >= 0 && q.c < gWorld.sectorCount) {
            SceneObject& sc = gWorld.sectors[static_cast<size_t>(q.c)];
            if (sc.p < 9) sc.o[static_cast<size_t>(sc.p++)] = static_cast<int8_t>(p);
        }
        if (q.d >= 0 && q.d < gWorld.sectorCount) {
            SceneObject& sd = gWorld.sectors[static_cast<size_t>(q.d)];
            if (sd.p < 9) sd.o[static_cast<size_t>(sd.p++)] = static_cast<int8_t>(p);
        }
    }

    // Mesh segments / objects
    gWorld.meshSegmentCount = static_cast<int16_t>(nextU16());
    gWorld.meshSegments.assign(static_cast<size_t>(gWorld.meshSegmentCount), MeshSegment{});
    gWorld.sectorFloorCaps.assign(static_cast<size_t>(gWorld.sectorCount), 0);

    int32_t segIdx = 0;
    for (int32_t s = 0; s < gWorld.sectorCount; ++s) {
        int32_t count = nextU16();
        gWorld.sectors[static_cast<size_t>(s)].q = static_cast<int16_t>(segIdx);
        gWorld.sectors[static_cast<size_t>(s)].e = static_cast<int16_t>(segIdx + count);
        for (int32_t k = 0; k < count && segIdx < gWorld.meshSegmentCount; ++k) {
            MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(segIdx)];
            seg.r = static_cast<int16_t>(s);
            seg.m = nextU16() << 16;
            seg.n = nextU16() << 16;
            seg.o = nextU16() << 16;
            seg.p = nextU16();
            seg.q = nextS16();
            if (seg.q > 360) seg.q = static_cast<int16_t>(65536 - seg.q);
            if (seg.p > 360) seg.p = 65536 - seg.p;
            if (seg.q < 0) seg.q = static_cast<int16_t>(360 + seg.q);
            seg.p = (seg.p < 0) ? (360 + seg.p) : (360 - seg.p);
            if (seg.p == 360) seg.p = 0;

            seg.t = static_cast<int8_t>(nextU16());
            if ((seg.t > 2 && seg.t < 7) || (seg.t > 33 && seg.t < 38)) {
                gWorld.sectorFlags[static_cast<size_t>(s)] = 1;
                if (seg.t < 10) gWorld.sectorFloorCaps[static_cast<size_t>(s)] = static_cast<int16_t>((seg.o >> 16) + 150);
                else if (seg.t < 36) gWorld.sectorFloorCaps[static_cast<size_t>(s)] = static_cast<int16_t>((seg.n >> 16) + 300);
                else gWorld.sectorFloorCaps[static_cast<size_t>(s)] = static_cast<int16_t>((seg.m >> 16) + 300);
            }
            if (seg.t >= 0 && seg.t < 59) {
                gWorld.usedObjects[static_cast<size_t>(seg.t)] = true;
            }
            seg.e = static_cast<int16_t>(nextU16() & 0xFF);
            if (seg.e < 105) seg.e = 105;
            off += 2;
            ++segIdx;
        }
    }

    // Sliding doors (type 31)
    int32_t doorCount = 0;
    for (const auto& seg : gWorld.meshSegments) {
        if (seg.t == 31) ++doorCount;
    }
    gWorld.doorStates.assign(static_cast<size_t>(doorCount * 5), 0);
    gWorld.doorPitches.assign(static_cast<size_t>(doorCount), 0);
    int32_t dIdx = 0;
    for (size_t i = 0; i < gWorld.meshSegments.size(); ++i) {
        if (gWorld.meshSegments[i].t == 31) {
            gWorld.doorStates[static_cast<size_t>(dIdx * 5 + 0)] = static_cast<int8_t>(i);
            gWorld.doorStates[static_cast<size_t>(dIdx * 5 + 1)] = static_cast<int8_t>(gWorld.meshSegments[i].r);
            gWorld.doorStates[static_cast<size_t>(dIdx * 5 + 3)] = 0;
            gWorld.doorStates[static_cast<size_t>(dIdx * 5 + 4)] = 1;
            ++dIdx;
        }
    }

    // Units
    gWorld.unitCount = static_cast<int16_t>(nextU16() + 1);
    if (gWorld.multiplayerMode) ++gWorld.unitCount;
    gWorld.unitStates.assign(static_cast<size_t>(gWorld.unitCount), 0);
    gWorld.units.assign(static_cast<size_t>(gWorld.unitCount), PlayerUnit{});
    for (int32_t i = 0; i < gWorld.unitCount; ++i) {
        gWorld.units[static_cast<size_t>(i)].o = static_cast<int8_t>(i);
    }
    gWorld.units[0].x = gWorld.camPos[0];
    gWorld.units[0].y = gWorld.camPos[1];
    gWorld.units[0].z = gWorld.camPos[2];

    int32_t uIdx = 1;
    for (int32_t s = 0; s < gWorld.sectorCount; ++s) {
        int32_t count = nextU16();
        for (int32_t k = 0; k < count && uIdx < gWorld.unitCount; ++k) {
            PlayerUnit& u = gWorld.units[static_cast<size_t>(uIdx)];
            u.x = nextU16() << 16;
            u.y = nextU16() << 16;
            u.z = nextU16() << 16;
            int32_t rawType = nextU16();
            u.O = static_cast<int8_t>(rawType);

            for (int32_t mIdx = 0; mIdx < gWorld.meshSegmentCount; ++mIdx) {
                MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(mIdx)];
                if (seg.t > 51 && seg.t < 56 && seg.m == u.x && seg.n == u.y &&
                    std::abs((seg.o - u.z) >> 16) <= 30) {
                    u.Q = static_cast<int8_t>(seg.t - 51);
                    seg.u = false;
                }
            }

            if (rawType > 30) {
                if ((rawType -= 30) == 1) {
                    u.M = 4;
                    gWorld.usedTextures[4] = true;
                }
            } else if (rawType > 20) {
                if ((rawType -= 20) == 1) {
                    u.M = 3;
                    gWorld.usedTextures[3] = true;
                }
            } else if (rawType > 10) {
                if ((rawType -= 10) == 1) {
                    u.M = 2;
                    gWorld.usedTextures[2] = true;
                }
            }
            if (rawType == 2) u.M = 5;
            if (rawType == 3 || rawType == 4) u.M = 6;
            u.O = static_cast<int8_t>(rawType);
            if (rawType >= 0 && rawType < 5) {
                gWorld.usedUnits[static_cast<size_t>(rawType)] = true;
            }

            int32_t yaw = nextU16();
            if (yaw > 360) yaw -= 65536;
            yaw = (yaw < 0) ? -yaw : (360 - yaw);
            if (yaw == 360) yaw = 0;
            u.F[0] = -CollisionPhysics::sin360[static_cast<size_t>(yaw)];
            u.F[1] = -CollisionPhysics::cos360[static_cast<size_t>(yaw)];
            u.E = static_cast<int16_t>(yaw);
            u.C = static_cast<int16_t>(s);
            ++uIdx;
        }
    }

    for (auto& u : gWorld.units) {
        if (u.O >= 0 && static_cast<size_t>(u.O) < kUnitMaxHp.size()) {
            u.t = static_cast<int16_t>(kUnitMaxHp[static_cast<size_t>(u.O)]);
        }
    }

    // Waypoints & triggers
    gWorld.waypointCount = static_cast<int8_t>(nextU16());
    if (gWorld.waypointCount > 0) {
        gWorld.waypointCoords.resize(static_cast<size_t>(gWorld.waypointCount * 3), 0);
        for (int32_t w = 0; w < gWorld.waypointCount; ++w) {
            gWorld.waypointCoords[static_cast<size_t>(w * 3 + 0)] = nextS16();
            gWorld.waypointCoords[static_cast<size_t>(w * 3 + 1)] = nextS16();
            gWorld.waypointCoords[static_cast<size_t>(w * 3 + 2)] = nextS16();
        }
    } else {
        gWorld.waypointCoords.clear();
    }

    off += 2;
    int32_t swCount = nextU16();
    gWorld.switchIds.resize(static_cast<size_t>(swCount), 0);
    for (int32_t i = 0; i < swCount; ++i) {
        gWorld.switchIds[static_cast<size_t>(i)] = static_cast<int8_t>(nextU16());
    }

    gWorld.camSector = 0;
    for (int32_t i = gWorld.unitCount - 1; i >= 0; --i) {
        CollisionPhysics::updateUnitSector(gWorld.units[static_cast<size_t>(i)]);
        CollisionPhysics::pushOutOfSector(gWorld.units[static_cast<size_t>(i)], gWorld.units[static_cast<size_t>(i)].C);
        if (i == 0) {
            gWorld.camSector = gWorld.units[0].C;
            gWorld.camPos[0] = gWorld.units[0].x;
            gWorld.camPos[1] = gWorld.units[0].y;
            gWorld.camPos[2] = gWorld.units[0].z + 0x460000;
            gWorld.units[0].E = static_cast<int16_t>(gWorld.camYaw);
        } else {
            gWorld.units[static_cast<size_t>(i)].B = static_cast<int8_t>(CollisionPhysics::randomInt(10));
        }
    }
    return true;
}

void LevelLoader::loadObjectMeshes() {
    auto& rm = ResourceManager::instance();
    gWorld.wallSprites.assign(59, WallSprite{});

    for (int i = 0; i < 59; ++i) {
        if (!gWorld.usedObjects[static_cast<size_t>(i)]) continue;
        char nameBuf[32];
        std::snprintf(nameBuf, sizeof(nameBuf), "o/o%d", i);
        std::vector<uint8_t> raw;
        if (!rm.loadRawBytes(nameBuf, raw) || raw.size() < 26) continue;

        WallSprite& ws = gWorld.wallSprites[static_cast<size_t>(i)];
        ws.e = readU16LE(raw, 0) << 16;
        ws.f = readU16LE(raw, 2) << 16;
        ws.g = readU16LE(raw, 4) << 16;
        ws.h = readU16LE(raw, 6) << 16;
        ws.i = readU16LE(raw, 8) << 16;
        ws.j = readU16LE(raw, 10) << 16;

        int32_t rx = ws.e >> 16;
        int32_t ry = ws.f >> 16;
        int32_t rz = ws.g >> 16;
        int32_t rSq = rx * rx + ry * ry + rz * rz;
        int32_t bit = 65536;
        int32_t rad = 0;
        while ((bit >>= 1) > 0) {
            if ((rad + bit) * (rad + bit) <= rSq) rad += bit;
        }
        ws.d = (rad << 3) * 240 * 2;
        ws.c = (rad << 1) * 252;

        int32_t vCount = readU16LE(raw, 20);
        int32_t fCount = readU16LE(raw, 22);
        int32_t uvCount = readU16LE(raw, 24) << 1;
        ws.k = vCount;
        ws.a.resize(static_cast<size_t>(vCount * 3), 0);
        ws.b.resize(static_cast<size_t>(fCount << 4), 0);
        std::vector<int32_t> uvTable(static_cast<size_t>(uvCount), 0);

        size_t off = 26;
        for (int32_t v = 0; v < vCount; ++v) {
            ws.a[static_cast<size_t>(v * 3 + 0)] = readS16LE(raw, off); off += 2;
            ws.a[static_cast<size_t>(v * 3 + 1)] = readS16LE(raw, off); off += 2;
            ws.a[static_cast<size_t>(v * 3 + 2)] = readS16LE(raw, off); off += 2;
        }
        for (int32_t f = 0; f < fCount; ++f) {
            size_t base = static_cast<size_t>(f << 4);
            ws.b[base + 0] = static_cast<int16_t>(readU16LE(raw, off) * 3); off += 2;
            ws.b[base + 1] = static_cast<int16_t>(readU16LE(raw, off) * 3); off += 2;
            ws.b[base + 2] = static_cast<int16_t>(readU16LE(raw, off) * 3); off += 2;
        }
        for (int32_t f = 0; f < fCount; ++f) {
            size_t base = static_cast<size_t>(f << 4);
            ws.b[base + 10] = static_cast<int16_t>(readS8(raw, off++));
            ws.b[base + 11] = static_cast<int16_t>(readS8(raw, off++));
            ws.b[base + 12] = static_cast<int16_t>(readS8(raw, off++));
        }

        int32_t uvScale = (i >= 44 && i <= 51) ? 256 : 128;
        for (int32_t u = 0; u + 1 < uvCount; u += 2) {
            uvTable[static_cast<size_t>(u + 0)] = static_cast<int32_t>((static_cast<int64_t>(uvScale) * readU16LE(raw, off)) / 100);
            off += 2;
            uvTable[static_cast<size_t>(u + 1)] = static_cast<int32_t>((static_cast<int64_t>(uvScale) * readU16LE(raw, off)) / 100);
            off += 2;
        }
        for (int32_t f = 0; f < fCount; ++f) {
            size_t base = static_cast<size_t>(f << 4);
            int32_t idx0 = readU16LE(raw, off); off += 2;
            int32_t idx1 = readU16LE(raw, off); off += 2;
            int32_t idx2 = readU16LE(raw, off); off += 2;
            ws.b[base + 3] = static_cast<int16_t>(uvTable[static_cast<size_t>(idx0 << 1)]);
            ws.b[base + 4] = static_cast<int16_t>(uvTable[static_cast<size_t>((idx0 << 1) + 1)]);
            ws.b[base + 5] = static_cast<int16_t>(uvTable[static_cast<size_t>(idx1 << 1)]);
            ws.b[base + 6] = static_cast<int16_t>(uvTable[static_cast<size_t>((idx1 << 1) + 1)]);
            ws.b[base + 7] = static_cast<int16_t>(uvTable[static_cast<size_t>(idx2 << 1)]);
            ws.b[base + 8] = static_cast<int16_t>(uvTable[static_cast<size_t>((idx2 << 1) + 1)]);
        }
        for (int32_t f = 0; f < fCount; ++f) {
            size_t base = static_cast<size_t>(f << 4);
            int32_t texId = readS8(raw, off++);
            ws.b[base + 9] = static_cast<int16_t>(texId);
            if (texId >= 0 && texId < 57) {
                gWorld.usedTextures[static_cast<size_t>(texId)] = true;
            }
        }
    }

    // Object flags from oi.png
    std::vector<uint8_t> oi;
    if (rm.loadRawBytes("oi", oi)) {
        for (auto& seg : gWorld.meshSegments) {
            if (seg.t >= 0 && seg.t < 120) {
                size_t flagOff = static_cast<size_t>(seg.t << 2);
                if (flagOff + 3 < oi.size()) {
                    seg.d = (oi[flagOff + 0] == 1);
                    seg.s = (oi[flagOff + 1] == 1);
                    seg.c = (oi[flagOff + 2] == 1);
                    seg.l = (oi[flagOff + 3] == 1);
                }
                const WallSprite& ws = gWorld.wallSprites[static_cast<size_t>(seg.t)];
                seg.a = ws.a;
                seg.b = ws.b;
                seg.f = ws.e;
                seg.i = ws.h;
                seg.g = ws.f;
                seg.j = ws.i;
                seg.h = ws.g;
                seg.k = ws.j;
            }
        }
    }

    // Lift table (types 40..43)
    int32_t liftCount = 0;
    for (const auto& seg : gWorld.meshSegments) {
        if (seg.t > 39 && seg.t < 44) ++liftCount;
    }
    gWorld.liftTable.assign(static_cast<size_t>(liftCount * 3), 0);
    int32_t lIdx = 0;
    for (size_t i = 0; i < gWorld.meshSegments.size(); ++i) {
        if (gWorld.meshSegments[i].t > 39 && gWorld.meshSegments[i].t < 44) {
            gWorld.liftTable[static_cast<size_t>(lIdx * 3 + 0)] = static_cast<int16_t>(i);
            gWorld.liftTable[static_cast<size_t>(lIdx * 3 + 1)] = 0;
            gWorld.liftTable[static_cast<size_t>(lIdx * 3 + 2)] = 0;
            ++lIdx;
        }
    }
}

void LevelLoader::loadUnitModels() {
    auto& rm = ResourceManager::instance();
    gWorld.units[0].G = 1;
    gWorld.sectorRooms.assign(5, SectorRoom{});

    for (int i = 0; i < 5; ++i) {
        if (!gWorld.usedUnits[static_cast<size_t>(i)]) continue;
        char nameBuf[32];
        std::snprintf(nameBuf, sizeof(nameBuf), "un%d", i);
        std::vector<uint8_t> raw;
        if (!rm.loadRawBytes(nameBuf, raw) || raw.size() < 20) continue;

        SectorRoom& room = gWorld.sectorRooms[static_cast<size_t>(i)];
        room.c = readU16LE(raw, 0) << 16;
        room.d = readU16LE(raw, 2) << 16;
        room.e = readU16LE(raw, 4) << 16;
        room.f = readU16LE(raw, 6) << 16;
        room.g = readU16LE(raw, 8) << 16;
        room.h = readU16LE(raw, 10) << 16;

        int32_t vCount = readU16LE(raw, 12);
        int32_t fCount = readU16LE(raw, 14);
        int32_t uvCount = readU16LE(raw, 16) << 1;
        int32_t animFrames = readU16LE(raw, 18);

        room.j = vCount;
        room.k = fCount;
        room.a.resize(static_cast<size_t>(animFrames));
        room.i.resize(static_cast<size_t>(animFrames));
        for (int32_t a = 0; a < animFrames; ++a) {
            room.i[static_cast<size_t>(a)].assign(static_cast<size_t>(fCount * 3), 0);
            room.a[static_cast<size_t>(a)].assign(static_cast<size_t>((vCount + 13) * 3), 0);
        }
        room.b.assign(static_cast<size_t>((fCount + 22) << 4), 0);
        std::vector<int16_t> uvTable(static_cast<size_t>(uvCount), 0);

        const int16_t signX = (i < 3) ? -1 : 1;
        const int16_t signY = (i < 3) ? -1 : 1;

        size_t off = 20;
        for (int32_t a = 0; a < animFrames; ++a) {
            for (int32_t v = 0; v < vCount; ++v) {
                room.a[static_cast<size_t>(a)][static_cast<size_t>(v * 3 + 0)] = static_cast<int16_t>(readS16LE(raw, off) * signX); off += 2;
                room.a[static_cast<size_t>(a)][static_cast<size_t>(v * 3 + 1)] = static_cast<int16_t>(readS16LE(raw, off) * signY); off += 2;
                room.a[static_cast<size_t>(a)][static_cast<size_t>(v * 3 + 2)] = readS16LE(raw, off); off += 2;
            }
        }

        for (int32_t f = 0; f < fCount; ++f) {
            size_t base = static_cast<size_t>(f << 4);
            room.b[base + 0] = static_cast<int16_t>(readU16LE(raw, off) * 3); off += 2;
            room.b[base + 1] = static_cast<int16_t>(readU16LE(raw, off) * 3); off += 2;
            room.b[base + 2] = static_cast<int16_t>(readU16LE(raw, off) * 3); off += 2;
        }

        for (int32_t a = 0; a < animFrames; ++a) {
            for (int32_t f = 0; f < fCount; ++f) {
                room.i[static_cast<size_t>(a)][static_cast<size_t>(f * 3 + 0)] = static_cast<int8_t>(readS8(raw, off++) * signX);
                room.i[static_cast<size_t>(a)][static_cast<size_t>(f * 3 + 1)] = static_cast<int8_t>(readS8(raw, off++) * signY);
                room.i[static_cast<size_t>(a)][static_cast<size_t>(f * 3 + 2)] = static_cast<int8_t>(readS8(raw, off++));
            }
        }

        for (int32_t u = 0; u + 1 < uvCount; u += 2) {
            uvTable[static_cast<size_t>(u + 0)] = static_cast<int16_t>((256LL * readU16LE(raw, off)) / 1000); off += 2;
            uvTable[static_cast<size_t>(u + 1)] = static_cast<int16_t>((256LL * readU16LE(raw, off)) / 1000); off += 2;
        }

        for (int32_t f = 0; f < fCount; ++f) {
            size_t base = static_cast<size_t>(f << 4);
            int32_t idx0 = readU16LE(raw, off); off += 2;
            int32_t idx1 = readU16LE(raw, off); off += 2;
            int32_t idx2 = readU16LE(raw, off); off += 2;
            room.b[base + 3] = uvTable[static_cast<size_t>(idx0 << 1)];
            room.b[base + 4] = uvTable[static_cast<size_t>((idx0 << 1) + 1)];
            room.b[base + 5] = uvTable[static_cast<size_t>(idx1 << 1)];
            room.b[base + 6] = uvTable[static_cast<size_t>((idx1 << 1) + 1)];
            room.b[base + 7] = uvTable[static_cast<size_t>(idx2 << 1)];
            room.b[base + 8] = uvTable[static_cast<size_t>((idx2 << 1) + 1)];
        }

        for (int32_t f = 0; f < fCount; ++f) {
            size_t base = static_cast<size_t>(f << 4);
            int16_t texId = static_cast<int16_t>(readU16LE(raw, off)); off += 2;
            room.b[base + 9] = texId;
            if (texId >= 0 && texId < 57) {
                gWorld.usedTextures[static_cast<size_t>(texId)] = true;
            }
        }
    }

    for (auto& u : gWorld.units) {
        int8_t modelIdx = (u.O == 0) ? 1 : u.O;
        if (modelIdx >= 0 && modelIdx < 5 && !gWorld.sectorRooms[static_cast<size_t>(modelIdx)].a.empty()) {
            u.w = gWorld.sectorRooms[static_cast<size_t>(modelIdx)].i;
            u.e = gWorld.sectorRooms[static_cast<size_t>(modelIdx)].a;
            u.f = gWorld.sectorRooms[static_cast<size_t>(modelIdx)].b;
        }
    }
}

void LevelLoader::pruneUnusedAnimFrames() {
    auto clearSlots = [](auto& verts, auto& norms, std::initializer_list<size_t> indices) {
        for (size_t idx : indices) {
            if (idx < verts.size()) verts[idx].clear();
            if (idx < norms.size()) norms[idx].clear();
        }
    };

    for (auto& u : gWorld.units) {
        if (u.O == 1) clearSlots(u.e, u.w, {42, 35, 7, 15});
        else if (u.O == 2) clearSlots(u.e, u.w, {9, 19, 29});
        else if (u.O == 3) clearSlots(u.e, u.w, {9});
    }
}

void LevelLoader::loadLevelTexturesAndSprites() {
    auto& rm = ResourceManager::instance();
    gWorld.loadedTexCount = 0;
    gWorld.texPixels.assign(57, {});
    gWorld.texPalettes.assign(57, {});

    for (int i = 0; i < 57; ++i) {
        if (!gWorld.usedTextures[static_cast<size_t>(i)]) continue;
        ++gWorld.loadedTexCount;
        char nameBuf[32];
        std::snprintf(nameBuf, sizeof(nameBuf), "w/w%d", i);
        std::vector<uint8_t> raw;
        if (rm.loadRawBytes(nameBuf, raw)) {
            decodeBipPalette(raw, gWorld.texPalettes[static_cast<size_t>(i)]);
            decodeBipPixels(raw, false, 0, 0, 0, 0, gWorld.texPixels[static_cast<size_t>(i)]);
        }
    }

    // Billboard sprite atlas (u0.png) & metrics (cu.png)
    std::vector<uint8_t> cuRaw;
    if (rm.loadRawBytes("cu", cuRaw)) {
        size_t count = cuRaw.size() / 6;
        gWorld.spriteHeaders.assign(count, {});
        for (size_t i = 0; i < count; ++i) {
            for (size_t k = 0; k < 6; ++k) {
                gWorld.spriteHeaders[i][k] = static_cast<int16_t>(cuRaw[i * 6 + k]);
            }
        }
    }

    std::vector<uint8_t> u0Raw;
    gWorld.spritePixels.assign(91, {});
    if (rm.loadRawBytes("u0", u0Raw)) {
        decodeBipPalette(u0Raw, gWorld.spritePalette);
        for (size_t i = 0; i < gWorld.spriteHeaders.size() && i < 91; ++i) {
            const auto& h = gWorld.spriteHeaders[i];
            decodeBipPixels(u0Raw, true, h[0], h[1], h[2], h[3], gWorld.spritePixels[i]);
        }
    }
}

bool LevelLoader::loadLevel(int32_t levelNum) {
    unloadLevel();
    gWorld.initTables();
    gWorld.currentLevel = levelNum;

    if (!loadLevelGeometry(levelNum)) return false;

    const size_t visCount = static_cast<size_t>(65 + gWorld.unitCount + gWorld.meshSegmentCount);
    gWorld.drawOrderBuf.assign(visCount, 0);
    gWorld.drawMaskBuf.assign(visCount, 0);
    gWorld.sectorQueue.assign(200, 0);

    loadObjectMeshes();
    loadUnitModels();
    pruneUnusedAnimFrames();
    if (levelNum != 0) loadWeaponSprites();
    loadLevelTexturesAndSprites();
    return true;
}

void LevelLoader::unloadLevel() {
    gWorld.sectors.clear();
    gWorld.portals.clear();
    gWorld.meshSegments.clear();
    gWorld.wallSprites.clear();
    gWorld.sectorRooms.clear();
    gWorld.units.clear();
    gWorld.texPixels.clear();
    gWorld.texPalettes.clear();
    gWorld.spritePixels.clear();
    gWorld.spritePalette.clear();
    gWorld.spriteHeaders.clear();
    gWorld.usedTextures.fill(false);
    gWorld.usedObjects.fill(false);
    gWorld.usedUnits.fill(false);
    gWorld.sectorCount = 0;
    gWorld.meshSegmentCount = 0;
    gWorld.unitCount = 0;
    gWorld.loadedTexCount = 0;
}

}  // namespace c3d
