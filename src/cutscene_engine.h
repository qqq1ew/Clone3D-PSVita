// cutscene_engine.h - Port of Net Lizard class `u` (scripted cutscenes s1..s12).
#pragma once

#include <cstdint>
#include <vector>

namespace c3d {

class CutsceneEngine {
public:
    static bool loadScript(int32_t levelNum); // u.a(int)
    static void unloadScript();               // u.a()
    static void reset();                      // u.c()
    static void checkWaitCondition();         // u.b()
    static void step();                       // u.d()
    static void skipCutscene();               // u.e()

    static bool isActive();
    static int16_t programCounter();
    static int8_t waitType();

private:
    static bool executeOp(int8_t op, const std::vector<int16_t>& args); // u.a(byte, short[])
    static void setAllUnitsVisibility(bool inertFlag, bool visibleFlag); // u.a(boolean, boolean)
    static void setUnitVisibility(int32_t unitIdx, bool inertFlag, bool visibleFlag); // u.a(int, boolean, boolean)

    static bool loopActive_;                  // u.a
    static int8_t bState_;                    // u.b
    static int16_t loopEndIdx_;               // u.d
    static int16_t loopTicks_;                // u.e
    static int16_t waitParam_;                // u.f
    static int8_t waitType_;                  // u.g
    static int16_t pc_;                       // u.o
    static std::vector<std::vector<int16_t>> scriptRows_; // u.n
};

}  // namespace c3d
