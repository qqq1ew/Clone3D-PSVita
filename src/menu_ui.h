// menu_ui.h - Port of Net Lizard class `v` (MenuUI), `r.ao` localization, save I/O, and game HUD.
#pragma once

#include "bitmap_font.h"
#include "gfx.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace c3d {

class MenuUI {
public:
    static bool init(const BitmapFont& font);             // r.k() + v.m()
    static void unloadLevelSubtitles();
    static void loadLevelSubtitles(int32_t levelNum, const BitmapFont& font); // f.d(int)

    // Save/Load progress (o.a "clone" 400 bytes, f.a(bool, bool), f.b(bool, bool), f.aa())
    static void loadSave(bool keepCurrentLevel, bool loadGlobalOpts);
    static void writeSave(bool saveLevelProgress, bool saveGlobalOpts);
    static void resetSaveDefaults();

    // Text parsing & wrapping helpers (o.g.a, o.g.d)
    static std::vector<std::u16string> wrapText(const std::u16string& text,
                                                const BitmapFont* font,
                                                int32_t maxWidth,
                                                bool useFont,
                                                bool trimTrailingSpaces = true);
    static std::vector<std::vector<std::u16string>> loadTextTable(const std::string& resName,
                                                                  char16_t sep = u'=');
    static const std::u16string& getString(size_t idx);

    // Menu navigation & lifecycle (v.a, v.i, v.D, v.E, v.F, v.G, v.l, v.b(byte))
    static void syncScreen();                             // v.a()
    static void openScreen(int8_t screenId);              // v.b(byte)
    static void togglePause();                            // v.j()
    static void handleBack();                             // v.l()
    static void handleUp(const BitmapFont& font);         // v.G()
    static void handleDown(const BitmapFont& font);       // v.D()
    static void handleLeft();                             // v.E()
    static void handleRight();                            // v.F()
    static void handleConfirm(const BitmapFont& font);    // v.i()
    static void handleTouch(int32_t x, int32_t y, int32_t swipeDy, const BitmapFont& font);
    static void handleDigitKey(int32_t asciiKey);         // cheat/password buffer v.h

    // Level launch callbacks (hooked by engine)
    using StartLevelFn = bool (*)(int32_t levelNum, bool keepInventory, bool restartSame);
    static void setStartLevelCallback(StartLevelFn fn);

    // Rendering (v.a, v.e, v.g, r.b, r.d, r.c, r.f, r.a(Graphics, bool))
    static void setLoadingProgress(int8_t progress, bool show); // r.c(int), v.x / v.S
    static bool isLoading();
    static int8_t loadingProgress();

    static void renderMenu(Surface& s, const BitmapFont& font);       // v.a(Graphics)
    static void renderLoading(Surface& s, const BitmapFont& font);    // v.g(Graphics) / r.c(Graphics)
    static void renderGameHud(Surface& s, const BitmapFont& font);    // r.b / r.d / r.a / r.f
    static void renderSubtitles(Surface& s, const BitmapFont& font);  // v.e(Graphics)
    static void renderExitOverlay(Surface& s, const BitmapFont& font);// r.a(Graphics) sound-confirm / r.g

    static void drawHudIcon(Surface& s, int32_t iconIdx, int32_t x, int32_t y); // v.a(Graphics, int, int, int)
    static void drawLeftActionButton(Surface& s, int32_t x, int32_t y, int32_t w, int32_t h);  // v.b(G,x,y,w,h)
    static void drawRightActionButton(Surface& s, int32_t x, int32_t y, int32_t w, int32_t h); // v.a(G,x,y,w,h)

private:
    static void buildScreen(int8_t screenId, const BitmapFont& font); // v.a(byte)
    static void addItem(int16_t strIdx, int16_t actionId, int16_t param); // v.a(int,int,int)
    static void finalizeLayout(const BitmapFont& font);               // v.c() + v.n()

    static void renderItemList(Surface& s, const BitmapFont& font);   // v.f(Graphics)
    static void renderTextViewer(Surface& s, const BitmapFont& font); // v.b(Graphics)
    static void renderHeaderTitle(Surface& s, const BitmapFont& font, bool topBar); // v.a(Graphics, bool)
    static void renderSquadMenu(Surface& s, const BitmapFont& font);  // v.c(Graphics)

    static std::vector<std::u16string> strings_;          // r.ao (from tm.png)
    static std::vector<std::vector<std::u16string>> levelDescs_; // from hh.png
    static std::vector<std::vector<std::u16string>> terminalTable_; // from tg.png
    static std::vector<std::vector<std::u16string>> subtitlePages_; // f.ay

    static std::vector<std::array<uint8_t, 6>> hudSpritesMeta_; // v.f (from ccc.png)
    static Image hudSpritesImg_;                          // v.Q (from ccu.png)

    struct MenuEntry {
        std::u16string label;
        int16_t strIdx = 0;
        int16_t action = 0;
        int16_t param = 0;
        int8_t slideAnim = 0;
    };

    static int8_t currentScreenSync_;                     // v.D
    static int8_t prevScreen_;                            // v.J
    static int16_t cursor_;                               // v.b
    static int16_t savedCursor_;                          // v.u
    static int16_t scrollSaved_;                          // v.v
    static int32_t scrollOffset_;                         // v.L
    static int16_t visibleRows_;                          // v.z
    static int16_t titleStrIdx_;                          // v.y
    static bool isTextScreen_;                            // v.m
    static bool cheatLevelsUnlocked_;                     // v.k
    static bool cheatFlagJ_;                              // v.j
    static int8_t repeatDelay_;                           // r.c
    static bool showLoading_;                             // v.x
    static int8_t loadingPct_;                            // v.S

    static std::vector<MenuEntry> entries_;
    static std::vector<std::u16string> textLines_;        // v.H (when isTextScreen_)
    static std::string passwordInput_;                    // v.h
    static StartLevelFn startLevelCb_;

    // Layout metrics (v.s, v.t, v.R, v.N, v.O, v.A, v.B, v.X)
    static int16_t rowHeight_;
    static int16_t barHeight_;
    static int16_t listTopY_;
    static int16_t textOffsetY_;
    static int16_t barOffsetY_;
    static int16_t squadBoxW_;

    // Subtitle typewriter state (v.r, v.w, v.g, v.V, v.M)
    static int8_t subPage_;
    static int8_t subLine_;
    static int16_t subChar_;
    static int8_t subPause_;
    static int16_t subScroll_;
};

}  // namespace c3d
