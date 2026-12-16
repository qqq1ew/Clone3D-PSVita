// cutscene_engine.cpp - Port of Net Lizard class `u` (scripted cutscenes and level events).
#include "cutscene_engine.h"

#include "collision_physics.h"
#include "combat_world.h"
#include "level_mechanics.h"
#include "rasterizer.h"
#include "resource_manager.h"
#include "unit_ai.h"
#include "unit_animation.h"
#include "world_state.h"

#include <array>
#include <cstddef>
#include <cstdlib>
#include <string>

namespace c3d {

namespace {

constexpr std::array<int16_t, 8> kCutsceneUnitMaxHp{100, 100, 100, 1024, 80, 2000, 100, 2500};

}  // namespace

bool CutsceneEngine::loopActive_ = false;
int8_t CutsceneEngine::bState_ = 0;
int16_t CutsceneEngine::loopEndIdx_ = 0;
int16_t CutsceneEngine::loopTicks_ = 0;
int16_t CutsceneEngine::waitParam_ = 0;
int8_t CutsceneEngine::waitType_ = -1;
int16_t CutsceneEngine::pc_ = 0;
std::vector<std::vector<int16_t>> CutsceneEngine::scriptRows_;

bool CutsceneEngine::isActive() {
    return gWorld.cutsceneMode;
}

int16_t CutsceneEngine::programCounter() {
    return pc_;
}

int8_t CutsceneEngine::waitType() {
    return waitType_;
}

void CutsceneEngine::unloadScript() {
    scriptRows_.clear();
}

void CutsceneEngine::reset() {
    waitType_ = -1;
    bState_ = 0;
    gWorld.cutsceneMode = true;
    pc_ = 0;
    loopTicks_ = 0;
    loopEndIdx_ = 0;
    loopActive_ = false;
}

void CutsceneEngine::setAllUnitsVisibility(bool inertFlag, bool visibleFlag) {
    for (int32_t i = 1; i < gWorld.unitCount && static_cast<size_t>(i) < gWorld.units.size(); ++i) {
        PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
        if (!u.l) {
            u.I = inertFlag;
            u.P = visibleFlag;
        }
    }
}

void CutsceneEngine::setUnitVisibility(int32_t unitIdx, bool inertFlag, bool visibleFlag) {
    if (unitIdx < 0 || static_cast<size_t>(unitIdx) >= gWorld.units.size()) return;
    gWorld.units[static_cast<size_t>(unitIdx)].I = inertFlag;
    gWorld.units[static_cast<size_t>(unitIdx)].P = visibleFlag;
}

bool CutsceneEngine::loadScript(int32_t levelNum) {
    unloadScript();
    if (levelNum <= 0) return false;

    std::vector<uint8_t> raw;
    const std::string resName = "s" + std::to_string(levelNum);
    if (!ResourceManager::instance().loadRawBytes(resName, raw) || raw.empty()) {
        return false;
    }

    size_t pos = 0;
    while (pos < raw.size()) {
        // Skip empty CR/LF lines if any
        while (pos < raw.size() && (raw[pos] == '\r' || raw[pos] == '\n')) {
            ++pos;
        }
        if (pos >= raw.size()) break;

        const size_t lineStart = pos;
        size_t lineEnd = pos;
        while (lineEnd < raw.size() && raw[lineEnd] != '\r' && raw[lineEnd] != '\n') {
            ++lineEnd;
        }

        std::vector<int16_t> row;
        row.push_back(static_cast<int16_t>(raw[lineStart]));

        size_t cur = lineStart + 1;
        while (cur < lineEnd) {
            if (raw[cur] == ',') {
                ++cur;
                continue;
            }
            size_t tokEnd = cur;
            while (tokEnd < lineEnd && raw[tokEnd] != ',') {
                ++tokEnd;
            }
            int32_t sign = 1;
            int32_t val = 0;
            bool hasDigits = false;
            for (size_t k = cur; k < tokEnd; ++k) {
                const uint8_t ch = raw[k];
                if (ch == '-') {
                    sign = -1;
                } else if (ch >= '0' && ch <= '9') {
                    val = val * 10 + static_cast<int32_t>(ch - '0');
                    hasDigits = true;
                }
            }
            if (hasDigits) {
                row.push_back(static_cast<int16_t>(val * sign));
            } else {
                row.push_back(0);
            }
            cur = tokEnd + 1;
        }

        // Pad to at least 6 entries so fixed opcode arg lookups remain safe
        while (row.size() < 6) {
            row.push_back(0);
        }
        scriptRows_.push_back(std::move(row));
        pos = lineEnd + 1;
    }

    return !scriptRows_.empty();
}

bool CutsceneEngine::executeOp(int8_t op, const std::vector<int16_t>& args) {
    auto arg = [&](size_t idx) -> int16_t {
        return idx < args.size() ? args[idx] : 0;
    };

    switch (op) {
        case 97: { // 'a' - teleport camera
            gWorld.camPos[0] = static_cast<int32_t>(arg(1)) << 16;
            gWorld.camPos[1] = static_cast<int32_t>(arg(2)) << 16;
            gWorld.camPos[2] = static_cast<int32_t>(arg(3)) << 16;
            gWorld.camPitch = arg(4);
            gWorld.camYaw = arg(5);
            CollisionPhysics::updateCameraSector();
            break;
        }
        case 98: { // 'b' - teleport unit
            const int16_t uIdx = arg(1);
            if (uIdx >= 0 && static_cast<size_t>(uIdx) < gWorld.units.size()) {
                PlayerUnit& u = gWorld.units[static_cast<size_t>(uIdx)];
                u.x = static_cast<int32_t>(arg(2)) << 16;
                u.y = static_cast<int32_t>(arg(3)) << 16;
                u.z = static_cast<int32_t>(arg(4)) << 16;
                gWorld.tempVec = {0, 0, 0};
                u.g = {0, 0, 0};
                CollisionPhysics::updateUnitSector(u);
            }
            break;
        }
        case 99: { // 'c' - shift mesh segments by type t == arg(1)
            const int16_t targetType = arg(1);
            const int16_t axis = arg(2);
            const int32_t delta = static_cast<int32_t>(arg(3)) << 16;
            for (auto& seg : gWorld.meshSegments) {
                if (seg.t == targetType) {
                    if (axis == 0) seg.m += delta;
                    else if (axis == 1) seg.n += delta;
                    else if (axis == 2) seg.o += delta;
                }
            }
            break;
        }
        case 100: { // 'd' - exit check or end credits / terminal state
            if (gWorld.currentLevel != 16) {
                LevelMechanics::checkExitReached();
                return false;
            }
            gWorld.uiScreenId = 15;
            break;
        }
        case 101: { // 'e' - revive/activate unit
            const int16_t uIdx = arg(1);
            if (uIdx >= 0 && static_cast<size_t>(uIdx) < gWorld.units.size()) {
                PlayerUnit& u = gWorld.units[static_cast<size_t>(uIdx)];
                u.l = false;
                u.P = true;
                u.I = false;
                const size_t typeIdx = (u.O >= 0 && u.O < 8) ? static_cast<size_t>(u.O) : 0;
                u.t = kCutsceneUnitMaxHp[typeIdx];
                u.N = 0;
                u.i = true;
            }
            break;
        }
        case 102: { // 'f' - orbit camera on level 16 or force draw
            if (gWorld.currentLevel == 16) {
                gWorld.camYaw += arg(1);
                while (gWorld.camYaw < 0) gWorld.camYaw += 360;
                while (gWorld.camYaw >= 360) gWorld.camYaw -= 360;
                const int16_t segIdx = arg(3);
                if (segIdx >= 0 && static_cast<size_t>(segIdx) < gWorld.meshSegments.size()) {
                    const MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(segIdx)];
                    const size_t yaw = static_cast<size_t>(gWorld.camYaw);
                    gWorld.camPos[0] = seg.m + CollisionPhysics::sin360[yaw] * arg(2);
                    gWorld.camPos[1] = seg.n + CollisionPhysics::cos360[yaw] * arg(2);
                    gWorld.camPos[2] = seg.o;
                }
            } else if (gWorld.onForceRepaint) {
                gWorld.onForceRepaint();
            }
            break;
        }
        case 103: { // 'g' - spawn particle effect
            gWorld.spawnEffect(
                static_cast<int32_t>(arg(1)) << 16,
                static_cast<int32_t>(arg(2)) << 16,
                static_cast<int32_t>(arg(3)) << 16,
                static_cast<int8_t>(arg(4)),
                static_cast<int16_t>(static_cast<int8_t>(arg(5))));
            break;
        }
        case 104: { // 'h' - hide segments in sector arg(1) matching type arg(2)
            const int16_t secIdx = arg(1);
            const int16_t targetType = arg(2);
            if (secIdx >= 0 && static_cast<size_t>(secIdx) < gWorld.sectors.size()) {
                const SceneObject& sec = gWorld.sectors[static_cast<size_t>(secIdx)];
                for (int32_t s = sec.q; s < sec.e && s >= 0 && static_cast<size_t>(s) < gWorld.meshSegments.size(); ++s) {
                    if (gWorld.meshSegments[static_cast<size_t>(s)].t == targetType) {
                        gWorld.meshSegments[static_cast<size_t>(s)].u = false;
                    }
                }
            }
            break;
        }
        case 105: { // 'i' - hide all segments matching type arg(1)
            const int16_t targetType = arg(1);
            for (auto& seg : gWorld.meshSegments) {
                if (seg.t == targetType) {
                    seg.u = false;
                }
            }
            break;
        }
        case 106: { // 'j' - begin script loop
            loopActive_ = true;
            loopTicks_ = arg(1);
            loopEndIdx_ = static_cast<int16_t>(arg(2) + pc_);
            break;
        }
        case 107: { // 'k' - rotate camera pitch/yaw
            if (arg(1) == 0) {
                gWorld.camPitch += arg(2);
                while (gWorld.camPitch >= 360) gWorld.camPitch -= 360;
                while (gWorld.camPitch < 0) gWorld.camPitch += 360;
            } else {
                gWorld.camYaw += arg(2);
                while (gWorld.camYaw >= 360) gWorld.camYaw -= 360;
                while (gWorld.camYaw < 0) gWorld.camYaw += 360;
                if (!gWorld.units.empty()) {
                    const size_t yaw = static_cast<size_t>(gWorld.camYaw);
                    gWorld.units[0].F[0] = -CollisionPhysics::sin360[yaw];
                    gWorld.units[0].F[1] = -CollisionPhysics::cos360[yaw];
                }
            }
            break;
        }
        case 108: { // 'l' - pan camera along axis/look vector
            const size_t yaw = static_cast<size_t>(((gWorld.camYaw % 360) + 360) % 360);
            const size_t pitch = static_cast<size_t>(((gWorld.camPitch % 360) + 360) % 360);
            const int16_t amt = arg(2);
            switch (arg(1)) {
                case 0:
                    gWorld.camPos[0] += static_cast<int32_t>((static_cast<int64_t>(-CollisionPhysics::sin360[yaw]) *
                                                              static_cast<int64_t>(-CollisionPhysics::sin360[pitch])) >> 16) * amt;
                    gWorld.camPos[1] += static_cast<int32_t>((static_cast<int64_t>(-CollisionPhysics::cos360[yaw]) *
                                                              static_cast<int64_t>(-CollisionPhysics::sin360[pitch])) >> 16) * amt;
                    gWorld.camPos[2] += -CollisionPhysics::cos360[pitch] * amt;
                    break;
                case 1:
                    gWorld.camPos[0] -= CollisionPhysics::cos360[yaw] * amt;
                    gWorld.camPos[1] -= CollisionPhysics::sin360[yaw] * amt;
                    break;
                case 2:
                case 5:
                    gWorld.camPos[2] += static_cast<int32_t>(amt) << 16;
                    break;
                case 3:
                    gWorld.camPos[0] += static_cast<int32_t>(amt) << 16;
                    break;
                case 4:
                    gWorld.camPos[1] += static_cast<int32_t>(amt) << 16;
                    break;
                default:
                    break;
            }
            break;
        }
        case 109: { // 'm' - shift team arg(2) units in sector arg(1) along X
            const int16_t secIdx = arg(1);
            const int16_t team = arg(2);
            const int32_t dx = static_cast<int32_t>(arg(3)) << 16;
            for (int32_t i = 0; i < gWorld.unitCount && static_cast<size_t>(i) < gWorld.units.size(); ++i) {
                PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
                if (!u.l && u.C == secIdx && u.O == team) {
                    u.x += dx;
                }
            }
            break;
        }
        case 110: { // 'n' - adjust rasterizer flag / ambient
            SoftwareRasterizer::flags = static_cast<int16_t>(SoftwareRasterizer::flags + arg(1));
            if (SoftwareRasterizer::flags > 256) SoftwareRasterizer::flags = 256;
            if (SoftwareRasterizer::flags < 0) SoftwareRasterizer::flags = 0;
            break;
        }
        case 111: { // 'o' - steer unit towards point
            const int16_t uIdx = arg(1);
            if (uIdx >= 0 && static_cast<size_t>(uIdx) < gWorld.units.size()) {
                PlayerUnit& u = gWorld.units[static_cast<size_t>(uIdx)];
                UnitAI::steerTowards(
                    u,
                    static_cast<int32_t>(arg(2)) << 16,
                    static_cast<int32_t>(arg(3)) << 16,
                    45, 0);
                if (u.O == 4) {
                    u.c = false;
                }
            }
            break;
        }
        case 112: { // 'p' - enable subtitle / caption trigger (v.K = true)
            gWorld.uiShowSubtitle = true;
            break;
        }
        case 113: { // 'q' - screen tint / flash (f.cb)
            gWorld.screenTint = (arg(1) == 0)
                                    ? arg(2)
                                    : static_cast<int16_t>(gWorld.screenTint + arg(2));
            if (gWorld.screenTint < 0) gWorld.screenTint = 0;
            if (gWorld.screenTint > 255) gWorld.screenTint = 255;
            break;
        }
        case 114: { // 'r' - arm trigger wait condition and resume player control
            waitType_ = static_cast<int8_t>(arg(1));
            waitParam_ = arg(2);
            gWorld.cutsceneMode = false;
            break;
        }
        case 115: { // 's' - clear projectiles & effects
            CombatWorld::clearProjectilesAndEffects();
            break;
        }
        case 116: { // 't' - toggle all enemy visibility/inert state
            if (arg(1) > 0) setAllUnitsVisibility(false, true);
            else setAllUnitsVisibility(true, false);
            break;
        }
        case 117: { // 'u' - toggle single unit visibility/inert state
            if (arg(2) > 0) setUnitVisibility(arg(1), false, true);
            else setUnitVisibility(arg(1), true, false);
            break;
        }
        case 118: { // 'v' - invert visibility on segments in sector arg(1)
            const int16_t secIdx = arg(1);
            if (secIdx >= 0 && static_cast<size_t>(secIdx) < gWorld.sectors.size()) {
                const SceneObject& sec = gWorld.sectors[static_cast<size_t>(secIdx)];
                for (int32_t s = sec.q; s < sec.e && s >= 0 && static_cast<size_t>(s) < gWorld.meshSegments.size(); ++s) {
                    gWorld.meshSegments[static_cast<size_t>(s)].u = !gWorld.meshSegments[static_cast<size_t>(s)].u;
                }
            }
            break;
        }
        case 119: { // 'w' - set sector barrier flag and offset Z
            const int16_t secIdx = arg(1);
            if (secIdx >= 0 && static_cast<size_t>(secIdx) < gWorld.sectorFlags.size()) {
                gWorld.sectorFlags[static_cast<size_t>(secIdx)] = static_cast<int8_t>(arg(3));
            }
            if (secIdx >= 0 && static_cast<size_t>(secIdx) < gWorld.sectors.size()) {
                const SceneObject& sec = gWorld.sectors[static_cast<size_t>(secIdx)];
                const int32_t dz = static_cast<int32_t>(arg(2)) << 16;
                for (int32_t s = sec.q; s < sec.e && s >= 0 && static_cast<size_t>(s) < gWorld.meshSegments.size(); ++s) {
                    MeshSegment& seg = gWorld.meshSegments[static_cast<size_t>(s)];
                    if (seg.t == 3) seg.o += dz;
                    else seg.o -= dz;
                }
            }
            break;
        }
        case 120: { // 'x' - scripted squad/enemy maneuvers & attacks
            const int16_t a1 = arg(1);
            const int16_t a2 = arg(2);
            const int16_t a3 = arg(3);
            const int16_t a4 = arg(4);
            if (a1 == -40) {
                const int32_t team = std::abs(a2);
                int8_t dir = 1;
                for (int32_t i = 1; i < gWorld.unitCount; ++i) {
                    PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
                    if (!u.l && u.M == team) {
                        const int32_t limit = static_cast<int32_t>(a4) << 16;
                        const bool hit = (a3 == 0 && u.x > limit) ||
                                         (a3 == 1 && u.y > limit) ||
                                         (a3 == 2 && u.z > limit);
                        if (hit) {
                            dir = static_cast<int8_t>(-dir);
                            u.E = static_cast<int16_t>(u.E + dir * 9);
                            while (u.E > 359) u.E = static_cast<int16_t>(u.E - 360);
                            while (u.E < 0) u.E = static_cast<int16_t>(u.E + 360);
                            u.F[0] = -CollisionPhysics::sin360[static_cast<size_t>(u.E)];
                            u.F[1] = -CollisionPhysics::cos360[static_cast<size_t>(u.E)];
                        }
                    }
                }
            } else if (a1 == -30) {
                const int32_t team = std::abs(a2);
                for (int32_t i = 1; i < gWorld.unitCount; ++i) {
                    PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
                    if (!u.l && u.M == team) {
                        const int32_t limit = static_cast<int32_t>(a4) << 16;
                        const bool hit = (a3 == 0 && u.x > limit) ||
                                         (a3 == 1 && u.x < limit) ||
                                         (a3 == 2 && u.y > limit) ||
                                         (a3 == 3 && u.y < limit);
                        if (hit) {
                            const size_t yaw = static_cast<size_t>(((u.E % 360) + 360) % 360);
                            u.b[0] = -CollisionPhysics::sin360[yaw];
                            u.b[1] = -CollisionPhysics::cos360[yaw];
                        }
                    }
                }
            } else if (a1 == -20) {
                if (a2 < 0) {
                    const int32_t team = std::abs(a2);
                    for (int32_t i = 1; i < gWorld.unitCount; ++i) {
                        PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
                        if (!u.l && u.M == team) {
                            const size_t yaw = static_cast<size_t>(((u.E % 360) + 360) % 360);
                            if (a4 == 0) {
                                u.b[0] = -CollisionPhysics::sin360[yaw] * a3;
                                u.b[1] = -CollisionPhysics::cos360[yaw] * a3;
                            } else {
                                u.b[0] = -CollisionPhysics::cos360[yaw] * a4;
                                u.b[1] = CollisionPhysics::sin360[yaw] * a4;
                            }
                        }
                    }
                } else if (static_cast<size_t>(a2) < gWorld.units.size()) {
                    CombatWorld::unitFire(gWorld.units[static_cast<size_t>(a2)]);
                }
            } else if (a1 == -10) {
                if (a2 < 0) {
                    const int32_t team = std::abs(a2);
                    for (int32_t i = 1; i < gWorld.unitCount; ++i) {
                        PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
                        if (!u.l && u.M == team && !(a4 < 0 && u.C != std::abs(a4))) {
                            u.R = true;
                            if (u.B == 0) {
                                CombatWorld::unitFire(u);
                                const size_t wIdx = (u.Q >= 0 && u.Q < 7) ? static_cast<size_t>(u.Q) : 0;
                                u.B = gWorld.weaponCooldowns[wIdx];
                            }
                        }
                    }
                } else if (static_cast<size_t>(a2) < gWorld.units.size()) {
                    CombatWorld::unitFire(gWorld.units[static_cast<size_t>(a2)]);
                }
            } else if (a1 < 0) {
                if (a2 < 0) {
                    const int32_t team = std::abs(a2);
                    for (int32_t i = 1; i < gWorld.unitCount; ++i) {
                        if (gWorld.units[static_cast<size_t>(i)].M == team) {
                            CombatWorld::killUnit(
                                gWorld.units[static_cast<size_t>(i)],
                                static_cast<int8_t>(a3),
                                static_cast<int8_t>(a4));
                        }
                    }
                } else if (static_cast<size_t>(a2) < gWorld.units.size()) {
                    CombatWorld::killUnit(
                        gWorld.units[static_cast<size_t>(a2)],
                        static_cast<int8_t>(a3),
                        static_cast<int8_t>(a4));
                }
            } else {
                if (a2 < 0) {
                    const int32_t team = std::abs(a2);
                    for (int32_t i = 1; i < gWorld.unitCount; ++i) {
                        PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
                        if (u.M == team && u.C == a1) {
                            CombatWorld::killUnit(u, static_cast<int8_t>(a3), static_cast<int8_t>(a4));
                        }
                    }
                } else if (static_cast<size_t>(a2) < gWorld.units.size()) {
                    CombatWorld::killUnit(
                        gWorld.units[static_cast<size_t>(a2)],
                        static_cast<int8_t>(a3),
                        static_cast<int8_t>(a4));
                }
            }
            break;
        }
        case 121: { // 'y' - force immediate redraw if requested
            if (gWorld.onForceRepaint) {
                gWorld.onForceRepaint();
            }
            break;
        }
        case 122: { // 'z' - end cutscene / show UI state
            if (arg(1) < 0) {
                gWorld.uiShowMenu = true;
                gWorld.uiScreenId = 17;
            }
            ++pc_;
            gWorld.cutsceneMode = false;
            return false;
        }
        default:
            break;
    }
    return true;
}

void CutsceneEngine::checkWaitCondition() {
    if (waitType_ < 0 || gWorld.units.empty()) return;

    const PlayerUnit& player = gWorld.units[0];
    switch (waitType_) {
        case 0:
            if (gWorld.camSector == waitParam_) {
                gWorld.cutsceneMode = true;
                waitType_ = -1;
            }
            break;
        case 1:
            if (waitParam_ >= 0 && static_cast<size_t>(waitParam_) < gWorld.units.size() &&
                gWorld.units[static_cast<size_t>(waitParam_)].l) {
                gWorld.cutsceneMode = true;
                waitType_ = -1;
                const PlayerUnit& target = gWorld.units[static_cast<size_t>(waitParam_)];
                for (auto& seg : gWorld.meshSegments) {
                    if (seg.t >= 120) {
                        seg.m = target.x;
                        seg.n = target.y;
                        seg.o = target.z;
                        seg.r = target.C;
                        break;
                    }
                }
            }
            break;
        case 2:
            --waitParam_;
            if (waitParam_ <= 0) {
                gWorld.cutsceneMode = true;
                waitType_ = -1;
            }
            break;
        case 3:
            if (waitParam_ >= 0 && static_cast<size_t>(waitParam_) < gWorld.meshSegments.size() &&
                !gWorld.meshSegments[static_cast<size_t>(waitParam_)].u) {
                gWorld.cutsceneMode = true;
                waitType_ = -1;
            }
            break;
        case 4:
            if (player.y < (static_cast<int32_t>(waitParam_) << 16)) {
                gWorld.cutsceneMode = true;
                waitType_ = -1;
            }
            break;
        case 5:
            if (player.y > (static_cast<int32_t>(waitParam_) << 16)) {
                gWorld.cutsceneMode = true;
                waitType_ = -1;
            }
            break;
        case 6:
            if (player.z > (static_cast<int32_t>(waitParam_) << 16)) {
                gWorld.cutsceneMode = true;
                waitType_ = -1;
            }
            break;
        case 7:
            if (gWorld.levelKills == waitParam_) {
                gWorld.cutsceneMode = true;
                waitType_ = -1;
            }
            break;
        case 8:
            if (player.x > (static_cast<int32_t>(waitParam_) << 16)) {
                gWorld.cutsceneMode = true;
                waitType_ = -1;
            }
            break;
        default:
            break;
    }
}

void CutsceneEngine::step() {
    if (gWorld.uiScreenId == 10 || gWorld.uiScreenId == 17) return;
    if (!gWorld.cutsceneMode || scriptRows_.empty()) return;

    const int32_t rowCount = static_cast<int32_t>(scriptRows_.size());
    if (loopTicks_ < 0) {
        loopTicks_ = 0;
        if (pc_ >= 0 && pc_ < rowCount && scriptRows_[static_cast<size_t>(pc_)].size() > 2) {
            pc_ = static_cast<int16_t>(pc_ + scriptRows_[static_cast<size_t>(pc_)][2] + 1);
        }
        loopActive_ = false;
    }

    if (!loopActive_) {
        while (pc_ >= 0 && pc_ < rowCount) {
            const auto& row = scriptRows_[static_cast<size_t>(pc_)];
            const int8_t op = static_cast<int8_t>(row[0]);
            if (!executeOp(op, row)) {
                return;
            }
            if (loopActive_) break;
            ++pc_;
            if (waitType_ >= 0) {
                break;
            }
        }
    } else {
        for (int32_t idx = pc_ + 1; idx <= loopEndIdx_ && idx >= 0 && idx < rowCount; ++idx) {
            const auto& row = scriptRows_[static_cast<size_t>(idx)];
            executeOp(static_cast<int8_t>(row[0]), row);
        }
        --loopTicks_;
    }

    if (pc_ >= rowCount - 1) {
        gWorld.cutsceneMode = false;
    }
    CollisionPhysics::updateCameraSector();
}

void CutsceneEngine::skipCutscene() {
    for (int32_t guard = 0; gWorld.cutsceneMode && guard < 4096; ++guard) {
        step();
        for (int32_t i = 0; i < gWorld.unitCount && static_cast<size_t>(i) < gWorld.units.size(); ++i) {
            PlayerUnit& u = gWorld.units[static_cast<size_t>(i)];
            if (u.O != 5) {
                CollisionPhysics::stepUnitPhysics(u);
            }
        }
        for (int32_t i = 0; i < gWorld.unitCount && static_cast<size_t>(i) < gWorld.units.size(); ++i) {
            UnitAnimation::step(gWorld.units[static_cast<size_t>(i)]);
        }
        CollisionPhysics::clearAllForces();
        CombatWorld::tickWorld();
        LevelMechanics::updateDoorsProximity();
    }
}

}  // namespace c3d
