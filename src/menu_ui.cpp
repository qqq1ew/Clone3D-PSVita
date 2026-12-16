// menu_ui.cpp - Port of Net Lizard `v.java` (MenuUI), `r.java` HUD/save integration, and `o.java` text tables.
#include "menu_ui.h"
#include "loc.h"

#include "audio.h"
#include "combat_world.h"
#include "cutscene_engine.h"
#include "invaders_minigame.h"
#include "level_mechanics.h"
#include "net_vita.h"
#include "resource_manager.h"
#include "world_state.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace c3d {

namespace {

constexpr int32_t kSaveRecordSize = 400; // r.V
constexpr const char* kSaveRecordName = "clone";

constexpr int32_t kBrightGreen = 0x00BE3A; // 48698
constexpr int32_t kDarkGreen = 0x006D21;   // 27937
constexpr int32_t kScrollTrack = 0x007700; // 30464
constexpr int32_t kGridGreen = 0x006600;   // 26112
constexpr int32_t kFullGreen = 0x00FF00;   // 65280
constexpr int32_t kSquadBg = 0x005500;     // 21760

std::string g_ipEditBuf;
std::string g_pingStatus;
std::string g_roomId;
std::string g_roomPass;
int g_oskMode = 0; // 0=IP, 1=Room, 2=Pass
bool g_oskOpen = false;
int g_oskRow = 0;
int g_oskCol = 0;

std::string buildClone3dGameId() {
    if (g_roomId.empty() && g_roomPass.empty()) return "CLONE3D";
    return "CLONE3D_" + (g_roomId.empty() ? "0" : g_roomId) + "_" + (g_roomPass.empty() ? "0" : g_roomPass);
}

constexpr const char* kOskKeys[4][4] = {
    {"1", "2", "3", "DEL"},
    {"4", "5", "6", "."},
    {"7", "8", "9", ":"},
    {"0", "CLR", "OK", "ESC"},
};

void renderOskOverlay(c3d::Surface& s, const c3d::BitmapFont& font) {
    s.setColor(0x000000);
    s.fillRect(0, 34, c3d::kScreenW, 252);
    s.setColor(0x00BE3A);
    s.fillRect(0, 34, c3d::kScreenW, 1);
    s.fillRect(0, 286, c3d::kScreenW, 1);

    const std::string& activeBuf = (g_oskMode == 1) ? g_roomId : ((g_oskMode == 2) ? g_roomPass : g_ipEditBuf);
    const std::string hdr = activeBuf.empty() ? "_" : (activeBuf + "_");
    font.drawAscii(s, hdr.c_str(), (c3d::kScreenW - font.asciiWidth(hdr.c_str())) >> 1, 52, 20);

    const int32_t keyW = 92;
    const int32_t keyH = 42;
    const int32_t gap = 8;
    const int32_t startX = (c3d::kScreenW - (4 * keyW + 3 * gap)) >> 1;
    const int32_t startY = 86;

    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            const int32_t x = startX + c * (keyW + gap);
            const int32_t y = startY + r * (keyH + gap);
            const bool sel = (r == g_oskRow && c == g_oskCol);
            s.setColor(sel ? 0x00FF00 : 0x00BE3A);
            s.fillRect(x, y, keyW, keyH);
            s.setColor(sel ? 0x005500 : 0x000000);
            s.fillRect(x + 2, y + 2, keyW - 4, keyH - 4);
            const char* lbl = kOskKeys[r][c];
            font.drawAscii(s, lbl, x + ((keyW - font.asciiWidth(lbl)) >> 1),
                           y + ((keyH - font.lineHeight()) >> 1), 20);
        }
    }
}

void pressOskKey(int r, int c) {
    std::string& buf = (g_oskMode == 1) ? g_roomId : ((g_oskMode == 2) ? g_roomPass : g_ipEditBuf);
    const char* k = kOskKeys[r][c];
    if (std::strcmp(k, "DEL") == 0) {
        if (!buf.empty()) buf.pop_back();
    } else if (std::strcmp(k, "CLR") == 0) {
        buf.clear();
    } else if (std::strcmp(k, "OK") == 0) {
        if (g_oskMode == 0 && !g_ipEditBuf.empty()) {
            net::setServerAddress(g_ipEditBuf);
            g_pingStatus = "SAVED";
        }
        g_oskOpen = false;
    } else if (std::strcmp(k, "ESC") == 0) {
        if (g_oskMode == 0) g_ipEditBuf = net::serverAddress();
        g_oskOpen = false;
    } else if (buf.size() < 48) {
        if (g_oskMode != 0 && (k[0] < '0' || k[0] > '9')) return;
        buf.push_back(k[0]);
    }
}

void syncMenuAudioState() {
    AudioPlayer::instance().setMusicEnabled(gWorld.soundEnabled && gWorld.musicEnabled);
    if (!gWorld.soundEnabled) {
        AudioPlayer::instance().stopAll();
    }
}

void fillTriangleFlat(Surface& s, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
    struct Pt { int32_t x, y; };
    Pt p[3] = {{x0, y0}, {x1, y1}, {x2, y2}};
    if (p[0].y > p[1].y) std::swap(p[0], p[1]);
    if (p[0].y > p[2].y) std::swap(p[0], p[2]);
    if (p[1].y > p[2].y) std::swap(p[1], p[2]);

    const int32_t totalH = p[2].y - p[0].y;
    if (totalH <= 0) {
        const int32_t minX = std::min({p[0].x, p[1].x, p[2].x});
        const int32_t maxX = std::max({p[0].x, p[1].x, p[2].x});
        s.fillRect(minX, p[0].y, maxX - minX + 1, 1);
        return;
    }

    for (int32_t i = 0; i <= totalH; ++i) {
        const bool secondHalf = (i > p[1].y - p[0].y) || (p[1].y == p[0].y);
        const int32_t segH = secondHalf ? (p[2].y - p[1].y) : (p[1].y - p[0].y);
        if (segH == 0) continue;
        const float alpha = static_cast<float>(i) / static_cast<float>(totalH);
        const float beta = static_cast<float>(i - (secondHalf ? (p[1].y - p[0].y) : 0)) / static_cast<float>(segH);
        int32_t ax = p[0].x + static_cast<int32_t>((p[2].x - p[0].x) * alpha);
        int32_t bx = secondHalf
                         ? p[1].x + static_cast<int32_t>((p[2].x - p[1].x) * beta)
                         : p[0].x + static_cast<int32_t>((p[1].x - p[0].x) * beta);
        if (ax > bx) std::swap(ax, bx);
        s.fillRect(ax, p[0].y + i, bx - ax + 1, 1);
    }
}

void drawStripeDiagonal(Surface& s, int32_t x, int32_t y, int32_t count) {
    --count;
    while (count >= 0) {
        s.fillRect(x, y, count, 1);
        ++y;
        --count;
    }
}

std::u16string asciiToU16(const std::string& ascii) {
    std::u16string out;
    out.reserve(ascii.size());
    for (char ch : ascii) {
        out.push_back(static_cast<char16_t>(static_cast<uint8_t>(ch)));
    }
    return out;
}

}  // namespace

std::vector<std::u16string> MenuUI::strings_;
std::vector<std::vector<std::u16string>> MenuUI::levelDescs_;
std::vector<std::vector<std::u16string>> MenuUI::terminalTable_;
std::vector<std::vector<std::u16string>> MenuUI::subtitlePages_;
std::vector<std::array<uint8_t, 6>> MenuUI::hudSpritesMeta_;
Image MenuUI::hudSpritesImg_;

int8_t MenuUI::currentScreenSync_ = -1;
int8_t MenuUI::prevScreen_ = -1;
int16_t MenuUI::cursor_ = 0;
int16_t MenuUI::savedCursor_ = 0;
int16_t MenuUI::scrollSaved_ = 0;
int32_t MenuUI::scrollOffset_ = 0;
int16_t MenuUI::visibleRows_ = 0;
int16_t MenuUI::titleStrIdx_ = -1;
bool MenuUI::isTextScreen_ = false;
bool MenuUI::cheatLevelsUnlocked_ = false;
bool MenuUI::cheatFlagJ_ = false;
int8_t MenuUI::repeatDelay_ = 0;
bool MenuUI::showLoading_ = false;
int8_t MenuUI::loadingPct_ = 0;

std::vector<MenuUI::MenuEntry> MenuUI::entries_;
std::vector<std::u16string> MenuUI::textLines_;
std::string MenuUI::passwordInput_;
MenuUI::StartLevelFn MenuUI::startLevelCb_ = nullptr;

int16_t MenuUI::rowHeight_ = 28;
int16_t MenuUI::barHeight_ = 18;
int16_t MenuUI::listTopY_ = 56;
int16_t MenuUI::textOffsetY_ = 8;
int16_t MenuUI::barOffsetY_ = 5;
int16_t MenuUI::squadBoxW_ = 120;

int8_t MenuUI::subPage_ = 0;
int8_t MenuUI::subLine_ = 0;
int16_t MenuUI::subChar_ = 0;
int8_t MenuUI::subPause_ = 5;
int16_t MenuUI::subScroll_ = 0;

const std::u16string& MenuUI::getString(size_t idx) {
    static const std::u16string kEmpty;
    return idx < strings_.size() ? strings_[idx] : kEmpty;
}

std::vector<std::u16string> MenuUI::wrapText(const std::u16string& text,
                                             const BitmapFont* font,
                                             int32_t maxWidth,
                                             bool useFont,
                                             bool trimTrailingSpaces) {
    std::vector<std::u16string> result;
    const size_t n = text.size();
    size_t lineStart = 0;
    size_t wordBreak = 1;
    size_t nextStart = 0;
    size_t charsInLine = 0;
    int32_t lineW = 0;
    int32_t wordW = 0;

    for (size_t i = 0; i <= n; ++i) {
        char16_t ch = (i >= n) ? u'\n' : text[i];
        const char16_t origCh = ch;
        const int32_t cw = (useFont && font) ? font->charWidth(ch) : 5;
        if (ch != u'\n' && ch != u'\r') {
            lineW += cw;
            wordW += cw;
        }
        if (origCh == u' ') {
            wordBreak = i + 1;
            wordW = 0;
        } else if (origCh == u'\n' || origCh == u'\r') {
            wordBreak = i;
            lineW = maxWidth + 1;
            wordW = 0;
            if (i < n) {
                if (i + 1 < n) {
                    const char16_t nextCh = text[i + 1];
                    if ((nextCh == u'\n' || nextCh == u'\r') && nextCh != origCh) {
                        ++i;
                    }
                }
                nextStart = i + 1;
            } else {
                nextStart = n;
            }
            ch = u'\n';
        }

        if (!((lineW > maxWidth && useFont) || ch == u'\n')) {
            ++charsInLine;
        } else {
            if (wordBreak == lineStart && charsInLine > 0) {
                wordBreak = lineStart + charsInLine;
                wordW = 0;
                if (i < n && i + 1 > wordBreak && useFont && font) {
                    wordW = font->stringWidth(text.substr(wordBreak, i + 1 - wordBreak));
                }
            }
            std::u16string line = (wordBreak > lineStart)
                                      ? text.substr(lineStart, wordBreak - lineStart)
                                      : std::u16string();
            lineStart = wordBreak;
            if (lineStart < nextStart) lineStart = nextStart;
            wordBreak = lineStart;
            lineW = wordW;
            charsInLine = (i >= wordBreak) ? (i - wordBreak + 1) : 1;
            if (trimTrailingSpaces) {
                while (!line.empty() && line.back() == u' ') {
                    line.pop_back();
                }
            }
            result.push_back(std::move(line));
        }
    }
    return result;
}

std::vector<std::vector<std::u16string>> MenuUI::loadTextTable(const std::string& resName, char16_t sep) {
    std::vector<std::vector<std::u16string>> table;
    std::u16string raw;
    if (!ResourceManager::instance().loadText(resName, raw)) {
        return table;
    }
    auto lines = wrapText(raw, nullptr, 0, false, false);
    table.resize(lines.size());
    for (size_t r = 0; r < lines.size(); ++r) {
        const std::u16string& ln = lines[r];
        size_t start = 0;
        for (size_t i = 0; i <= ln.size(); ++i) {
            if (i == ln.size() || ln[i] == sep) {
                table[r].push_back(ln.substr(start, i - start));
                start = i + 1;
            }
        }
    }
    return table;
}

bool MenuUI::init(const BitmapFont& font) {
    auto& rm = ResourceManager::instance();
    std::u16string tmRaw;
    if (rm.loadText("tm", tmRaw)) {
        strings_ = wrapText(tmRaw, &font, 0, false, true);
    }
    levelDescs_ = loadTextTable("hh", u'=');
    terminalTable_ = loadTextTable("tg", u'=');

    // HUD/HUD icon spritesheet (ccc + ccu)
    std::vector<uint8_t> cccRaw;
    if (rm.loadRawBytes("ccc", cccRaw) && !cccRaw.empty()) {
        const size_t count = cccRaw.size() / 6;
        hudSpritesMeta_.resize(count);
        for (size_t i = 0; i < count; ++i) {
            for (size_t j = 0; j < 6; ++j) {
                hudSpritesMeta_[i][j] = cccRaw[i * 6 + j];
            }
        }
        rm.loadImage("ccu", hudSpritesImg_);
    }

    currentScreenSync_ = -1;
    return !strings_.empty();
}

void MenuUI::unloadLevelSubtitles() {
    subtitlePages_.clear();
    subPage_ = 0;
    subLine_ = 0;
    subChar_ = 0;
    subPause_ = 5;
    subScroll_ = 0;
}

void MenuUI::loadLevelSubtitles(int32_t levelNum, const BitmapFont& font) {
    unloadLevelSubtitles();
    if (levelNum <= 0 || static_cast<size_t>(levelNum - 1) >= terminalTable_.size()) return;
    const auto& row = terminalTable_[static_cast<size_t>(levelNum - 1)];
    subtitlePages_.resize(row.size());
    for (size_t i = 0; i < row.size(); ++i) {
        subtitlePages_[i] = wrapText(row[i], &font, kScreenW - 16, true, true);
    }
}

void MenuUI::resetSaveDefaults() {
    gWorld.vibraEnabled = true;
    gWorld.unlockedLevel = 0;
    gWorld.hasSavedGame = false;
    gWorld.autoPitchCenter = true;
    gWorld.currentLevel = 1;
    gWorld.moveSpeedIdx = 0;
    gWorld.controlPreset = 0;
    gWorld.levelScores.fill(0);
    gWorld.soundEnabled = true;
    gWorld.musicEnabled = true;
    writeSave(false, true);
    syncMenuAudioState();
}

void MenuUI::loadSave(bool keepCurrentLevel, bool loadGlobalOpts) {
    auto& rm = ResourceManager::instance();
    std::vector<uint8_t> buf(kSaveRecordSize, 0);
    const bool existed = rm.loadSaveRecord(kSaveRecordName, buf);
    rm.configBuffer = buf;
    rm.firstRun = !existed;

    if (!existed) {
        resetSaveDefaults();
        return;
    }

    gWorld.hasSavedGame = true;
    if (loadGlobalOpts) {
        gWorld.soundEnabled = (buf[1] == 1); // buf[0] = music/volume
        gWorld.turnSmooth = (buf[2] != 1);
        gWorld.autoPitchCenter = (buf[3] == 1);
        gWorld.moveSpeedIdx = static_cast<int8_t>(buf[11]);
        gWorld.vibraEnabled = (buf[16] == 1);
        gWorld.controlPreset = static_cast<int8_t>(buf[20]);
        gWorld.autoPitchCenter = (buf[21] == 1);
    }
    if (!keepCurrentLevel) {
        gWorld.currentLevel = buf[17];
    }
    if (gWorld.currentLevel == 0) gWorld.currentLevel = 1;

    gWorld.difficulty = static_cast<int8_t>(buf[18]);
    gWorld.unlockedLevel = buf[19];

    int32_t lvl = gWorld.currentLevel;
    if (lvl < 1) lvl = 1;
    if (lvl > 12) lvl = 12;
    size_t off = static_cast<size_t>(22 + 18 * (lvl - 1));
    if (off + 18 + 22 <= buf.size()) {
        gWorld.difficulty = static_cast<int8_t>(buf[off++]);
        const uint8_t mask = buf[off++];
        for (int i = 0; i < 7; ++i) {
            gWorld.weaponsOwned[static_cast<size_t>(i)] = ((mask & (1u << i)) != 0) ? 1 : 0;
        }
        for (int i = 0; i < 7; ++i) {
            gWorld.clipAmmo[static_cast<size_t>(i)] = static_cast<int8_t>(buf[off++]);
        }
        for (int i = 0; i < 7; ++i) {
            gWorld.reserveAmmo[static_cast<size_t>(i)] = static_cast<int8_t>(buf[off++]);
        }
        gWorld.weaponsOwned[0] = 1;
        gWorld.pendingWeapon = buf[off++];
        gWorld.activeWeapon = buf[off++];
        for (size_t i = 0; i < gWorld.levelScores.size(); ++i) {
            gWorld.levelScores[i] = static_cast<int16_t>(
                (static_cast<uint16_t>(buf[off]) << 8) | buf[off + 1]);
            off += 2;
        }
    }
}

void MenuUI::writeSave(bool saveLevelProgress, bool saveGlobalOpts) {
    auto& rm = ResourceManager::instance();
    if (rm.configBuffer.size() < kSaveRecordSize) {
        rm.configBuffer.assign(kSaveRecordSize, 0);
    }
    auto& buf = rm.configBuffer;

    if (saveGlobalOpts) {
        buf[0] = gWorld.soundEnabled ? 60 : 0;
        buf[1] = gWorld.soundEnabled ? 1 : 0;
        buf[2] = gWorld.turnSmooth ? 0 : 1;
        buf[3] = gWorld.autoPitchCenter ? 1 : 0;
        buf[11] = static_cast<uint8_t>(gWorld.moveSpeedIdx);
        buf[12] = 1;
        buf[13] = 1;
        buf[15] = gWorld.soundEnabled ? 1 : 0;
        buf[16] = gWorld.vibraEnabled ? 1 : 0;
    }

    int32_t unlocked = gWorld.unlockedLevel;
    if (unlocked > 15) unlocked = 15;
    buf[19] = static_cast<uint8_t>(unlocked);

    if (saveLevelProgress) {
        gWorld.hasSavedGame = true;
        buf[17] = static_cast<uint8_t>(gWorld.currentLevel);
        buf[18] = static_cast<uint8_t>(gWorld.difficulty);
        buf[20] = static_cast<uint8_t>(gWorld.controlPreset);
        buf[21] = gWorld.autoPitchCenter ? 1 : 0;

        int32_t lvl = gWorld.currentLevel;
        if (lvl < 1) lvl = 1;
        if (lvl > 12) lvl = 12;
        size_t off = static_cast<size_t>(22 + 18 * (lvl - 1));
        if (off + 18 + 22 <= buf.size()) {
            buf[off++] = static_cast<uint8_t>(gWorld.difficulty);
            uint8_t mask = 0;
            for (int i = 0; i < 7; ++i) {
                if (gWorld.weaponsOwned[static_cast<size_t>(i)] != 0) {
                    mask |= static_cast<uint8_t>(1u << i);
                }
            }
            buf[off++] = mask;
            for (int i = 0; i < 7; ++i) {
                buf[off++] = static_cast<uint8_t>(gWorld.clipAmmo[static_cast<size_t>(i)]);
            }
            for (int i = 0; i < 7; ++i) {
                buf[off++] = static_cast<uint8_t>(gWorld.reserveAmmo[static_cast<size_t>(i)]);
            }
            buf[off++] = static_cast<uint8_t>(gWorld.pendingWeapon);
            buf[off++] = static_cast<uint8_t>(gWorld.activeWeapon);
            for (size_t i = 0; i < gWorld.levelScores.size(); ++i) {
                buf[off++] = static_cast<uint8_t>((static_cast<uint16_t>(gWorld.levelScores[i]) >> 8) & 0xFF);
                buf[off++] = static_cast<uint8_t>(static_cast<uint16_t>(gWorld.levelScores[i]) & 0xFF);
            }
        }
    }
    rm.writeSaveRecord(kSaveRecordName, buf);
}

void MenuUI::setStartLevelCallback(StartLevelFn fn) {
    startLevelCb_ = fn;
}

void MenuUI::setLoadingProgress(int8_t progress, bool show) {
    loadingPct_ = progress;
    showLoading_ = show;
}

bool MenuUI::isLoading() {
    return showLoading_;
}

int8_t MenuUI::loadingProgress() {
    return loadingPct_;
}

void MenuUI::addItem(int16_t strIdx, int16_t actionId, int16_t param) {
    MenuEntry e;
    e.strIdx = strIdx;
    e.label = getString(static_cast<size_t>(strIdx));
    e.action = actionId;
    e.param = param;
    entries_.push_back(std::move(e));
}

void MenuUI::finalizeLayout(const BitmapFont& font) {
    const int32_t lh = std::max(8, font.lineHeight());
    if (!isTextScreen_) {
        int32_t maxW = font.stringWidth(getString(5));
        maxW = std::max(maxW, font.stringWidth(getString(14)));
        maxW = std::max(maxW, font.stringWidth(getString(27)));
        maxW = std::max(maxW, font.stringWidth(getString(28)));
        squadBoxW_ = static_cast<int16_t>(maxW + 5);

        rowHeight_ = static_cast<int16_t>(lh + 20);
        barHeight_ = static_cast<int16_t>(lh + 10);
        textOffsetY_ = static_cast<int16_t>((rowHeight_ - lh) >> 1);
        barOffsetY_ = static_cast<int16_t>((rowHeight_ - barHeight_) >> 1);
        const int32_t count = static_cast<int32_t>(entries_.size());
        visibleRows_ = static_cast<int16_t>(std::max<int32_t>(1, 208 / rowHeight_));
        if (visibleRows_ > count) visibleRows_ = static_cast<int16_t>(count);
        listTopY_ = static_cast<int16_t>(160 - ((visibleRows_ * rowHeight_) >> 1));
    } else {
        rowHeight_ = static_cast<int16_t>(lh + 4);
        textOffsetY_ = static_cast<int16_t>((rowHeight_ - lh) >> 1);
        const int32_t count = static_cast<int32_t>(textLines_.size());
        visibleRows_ = static_cast<int16_t>(std::max<int32_t>(1, 230 / rowHeight_));
        if (visibleRows_ > count) visibleRows_ = static_cast<int16_t>(count);
        listTopY_ = static_cast<int16_t>(160 - ((visibleRows_ * rowHeight_) >> 1));
    }
}

void MenuUI::buildScreen(int8_t screenId, const BitmapFont& font) {
    const int16_t prevCur = cursor_;
    if (gWorld.commandMode < 0) {
        cursor_ = prevCur;
        scrollOffset_ = scrollSaved_;
    } else {
        cursor_ = 0;
        scrollOffset_ = 0;
    }

    entries_.clear();
    textLines_.clear();
    isTextScreen_ = false;

    switch (screenId) {
        case 0: // Sound confirmation (v.J)
            titleStrIdx_ = 15;
            addItem(0, 0, -1);
            addItem(1, 0, -2);
            cursor_ = 1;
            break;
        case 1: // Main Menu (v.v)
            titleStrIdx_ = 5;
            addItem(2, 1, 0);
            if (gWorld.unlockedLevel > 0) {
                addItem(3, 9, 120);
            }
            if (gWorld.unlockedLevel > 0 || cheatLevelsUnlocked_) {
                addItem(6, 7, 0);
            }
            addItem(50, 21, 0);
            addItem(68, 32, 0);
            addItem(7, 2, 0);
            addItem(8, 4, 0);
            addItem(9, 5, 0);
            addItem(10, 14, 0);
            break;
        case 2: // In-game Pause Menu (v.r)
            titleStrIdx_ = -1;
            addItem(3, 6, 0);
            if (!gWorld.multiplayerMode || gWorld.isNetHost) {
                addItem(24, 17, 0);
            }
            addItem(16, 0, 1);
            addItem(17, 0, 2);
            addItem(41, 0, 4);
            addItem(61, 0, 6);
            addItem(67, 0, 8);
            addItem(58, 0, 9);
            addItem(25, 12, 0);
            addItem(10, 13, 0);
            break;
        case 3: // Gameplay Options (v.y)
            titleStrIdx_ = 7;
            addItem(16, 0, 1);
            addItem(44, 0, 3);
            addItem(17, 0, 2);
            addItem(41, 0, 4);
            addItem(61, 0, 6);
            addItem(67, 0, 8);
            addItem(58, 0, 9);
            addItem(42, 15, 0);
            {
                MenuEntry langEntry;
                langEntry.strIdx = -1;
                langEntry.action = 44;
                langEntry.label = loc::tr("LANG") + u": " + loc::utf8ToU16(loc::currentLanguageName());
                entries_.push_back(std::move(langEntry));
            }
            addItem(23, 0, 0);
            savedCursor_ = prevCur;
            break;
        case 4: { // Select Level (v.K)
            titleStrIdx_ = 47;
            int32_t maxLv = cheatLevelsUnlocked_ ? 12 : gWorld.unlockedLevel;
            if (maxLv > 12) maxLv = 12;
            for (int32_t i = 0; i < maxLv; ++i) {
                const int16_t strIdx = (i < 10)
                                           ? static_cast<int16_t>(i + 31)
                                           : static_cast<int16_t>(i != 11 ? i + 50 : 10);
                addItem(strIdx, 9, static_cast<int16_t>(i + 100));
            }
            addItem(23, 0, 0);
            savedCursor_ = prevCur;
            break;
        }
        case 5: // Difficulty Select (v.s)
            titleStrIdx_ = 22;
            addItem(20, 9, 11);
            addItem(21, 9, 12);
            addItem(23, 0, 0);
            savedCursor_ = prevCur;
            break;
        case 6: // Main Menu Confirm (v.k)
            titleStrIdx_ = 47;
            addItem(0, 3, 0);
            addItem(1, 10, 0);
            break;
        case 7: // Confirm Exit to OS? (v.f)
            titleStrIdx_ = 47;
            addItem(0, 3, 0);
            addItem(1, 11, 0);
            break;
        case 8: // Exit Confirm from Main Menu (v.g)
            titleStrIdx_ = 47;
            addItem(0, 0, 0);
            addItem(1, 11, 0);
            savedCursor_ = prevCur;
            break;
        case 9: // High scores / Erase save confirm (v.H)
            titleStrIdx_ = 43;
            addItem(0, 2, 0);
            addItem(1, 16, 0);
            break;
        case 14: { // Help (v.u)
            titleStrIdx_ = 8;
            std::u16string raw;
            ResourceManager::instance().loadText("he", raw);
            textLines_ = wrapText(raw, &font, kScreenW - 24, true, true);
            isTextScreen_ = true;
            savedCursor_ = prevCur;
            break;
        }
        case 15: { // About / Credits + cheat input (v.p)
            titleStrIdx_ = 9;
            std::u16string raw;
            ResourceManager::instance().loadText("ab", raw);
            textLines_ = wrapText(raw, &font, kScreenW - 24, true, true);
            isTextScreen_ = true;
            savedCursor_ = prevCur;
            break;
        }
        case 16: // Save Erased (v.A)
            titleStrIdx_ = 48;
            addItem(23, 2, 0);
            break;
        case 17: // Victory / Continue prompt (v.q)
            titleStrIdx_ = 28;
            addItem(58, 101, 0);
            addItem(59, 102, 0);
            addItem(60, 103, 0);
            break;
        case 19: // Restart prompt (v.B)
            titleStrIdx_ = 28;
            savedCursor_ = prevCur;
            break;
        case 20: // Multiplayer (v.w)
            titleStrIdx_ = 50;
            addItem(51, 22, 0);
            addItem(52, 23, 0);
            {
                MenuEntry rEntry;
                rEntry.strIdx = -1;
                rEntry.label = asciiToU16(g_roomId.empty() ? "ROOM: RANDOM" : ("ROOM: #" + g_roomId).c_str());
                rEntry.action = 42;
                entries_.push_back(std::move(rEntry));

                MenuEntry pEntry;
                pEntry.strIdx = -1;
                pEntry.label = asciiToU16(g_roomPass.empty() ? "PASS: NONE" : ("PASS: " + g_roomPass).c_str());
                pEntry.action = 43;
                entries_.push_back(std::move(pEntry));

                MenuEntry ipEntry;
                ipEntry.strIdx = -1;
                ipEntry.label = u"IP / PING";
                ipEntry.action = 36;
                entries_.push_back(std::move(ipEntry));
            }
            addItem(23, 0, 0);
            savedCursor_ = prevCur;
            break;
        case 31: { // Server IP & Ping screen
            titleStrIdx_ = 50;
            if (g_ipEditBuf.empty()) g_ipEditBuf = net::serverAddress();
            auto addAsciiItem = [&](const char* txt, int16_t act, int16_t prm) {
                MenuEntry e;
                e.strIdx = -1;
                e.label = asciiToU16(txt);
                e.action = act;
                e.param = prm;
                entries_.push_back(std::move(e));
            };
            addAsciiItem("EDIT IP", 37, 0);
            addAsciiItem("PING", 38, 0);
            addItem(23, 21, 0);
            break;
        }
        case 25: // Terminal Root (v.x)
            titleStrIdx_ = gWorld.nearTerminalId;
            addItem(53, 24, 0);
            addItem(54, 30, 0);
            addItem(55, 29, 0);
            break;
        case 26: // Security Cameras list (v.I)
            titleStrIdx_ = 53;
            for (int32_t i = 0; i < gWorld.meshSegmentCount && static_cast<size_t>(i) < gWorld.meshSegments.size(); ++i) {
                if (gWorld.meshSegments[static_cast<size_t>(i)].t == 31) {
                    addItem(57, 25, static_cast<int16_t>(i + 20));
                }
            }
            addItem(23, 27, 0);
            break;
        case 27: // Single Camera / Door control (v.a(int))
            titleStrIdx_ = gWorld.commandMode >= 0 ? titleStrIdx_ : titleStrIdx_;
            addItem(58, 28, 0);
            addItem(59, 0, titleStrIdx_);
            addItem(23, 24, 0);
            break;
        case 28: { // Terminal Briefing Text (v.t)
            titleStrIdx_ = 54;
            size_t rowIdx = static_cast<size_t>(std::max<int32_t>(0, gWorld.currentLevel - 1 + 11));
            if (rowIdx > 18) rowIdx = 18;
            if (rowIdx < terminalTable_.size() && !terminalTable_[rowIdx].empty()) {
                textLines_ = wrapText(terminalTable_[rowIdx][0], &font, kScreenW - 24, true, true);
            }
            isTextScreen_ = true;
            break;
        }
        case 29: // Game Won / End (v.e)
            titleStrIdx_ = 49;
            addItem(10, 31, 0);
            break;
        case 30: // Bonus Minigame submenu (v.z)
            titleStrIdx_ = 68;
            addItem(68, 33, 0);
            addItem(69, 34, 0);
            addItem(23, 0, 0);
            savedCursor_ = prevCur;
            break;
        default:
            break;
    }

    finalizeLayout(font);
    if (gWorld.commandMode == 1) {
        cursor_ = savedCursor_;
        const int32_t count = static_cast<int32_t>(entries_.size());
        if (count <= cursor_) cursor_ = static_cast<int16_t>(std::max<int32_t>(0, count - 1));
        if (visibleRows_ <= cursor_) scrollOffset_ = cursor_ - visibleRows_ + 1;
    }
}

void MenuUI::syncScreen() {
    currentScreenSync_ = -1;
}

void MenuUI::openScreen(int8_t screenId) {
    if (gWorld.activeDoorTrigger >= 0 &&
        static_cast<size_t>(gWorld.activeDoorTrigger) < gWorld.meshSegments.size()) {
        gWorld.meshSegments[static_cast<size_t>(gWorld.activeDoorTrigger)].u = true;
    }
    gWorld.activeDoorTrigger = -1;
    gWorld.uiShowMenu = true;
    gWorld.menuPaused = true;
    if (gWorld.multiplayerMode) {
        gWorld.multiplayerMode = false;
    }
    showLoading_ = true;
    loadingPct_ = 0;
    gWorld.uiScreenId = 1;
    showLoading_ = false;
    if (screenId >= 0) {
        gWorld.uiScreenId = screenId;
    }
    if (gWorld.uiScreenId == 1) {
        AudioPlayer::instance().playMusic("mm.mid", true);
    }
    currentScreenSync_ = -1;
}

void MenuUI::togglePause() {
    if (gWorld.uiScreenId == 2 || gWorld.uiScreenId == 25) {
        gWorld.menuPaused = !gWorld.menuPaused;
        gWorld.uiShowMenu = !gWorld.uiShowMenu;
    }
    if (gWorld.uiScreenId == 27 && !gWorld.menuPaused) {
        gWorld.menuPaused = true;
        gWorld.uiShowMenu = true;
        if (gWorld.activeDoorTrigger >= 0 &&
            static_cast<size_t>(gWorld.activeDoorTrigger) < gWorld.meshSegments.size()) {
            gWorld.meshSegments[static_cast<size_t>(gWorld.activeDoorTrigger)].u = true;
        }
        gWorld.activeDoorTrigger = -1;
    }
}

void MenuUI::handleBack() {
    if (gWorld.uiScreenId == 29) return;
    if (gWorld.cutsceneMode) {
        CutsceneEngine::skipCutscene();
        return;
    }
    if (gWorld.minigameActive) {
        gWorld.minigameActive = false;
        return;
    }
    togglePause();
    switch (gWorld.uiScreenId) {
        case 0:
        case 3:
        case 4:
        case 5:
        case 8:
        case 14:
        case 15:
        case 20:
        case 30:
            gWorld.uiScreenId = 1;
            break;
        case 6:
        case 7:
        case 25:
            gWorld.uiScreenId = 2;
            break;
        case 26:
        case 28:
            gWorld.uiScreenId = 25;
            break;
        case 27:
            gWorld.uiScreenId = 26;
            break;
        case 1:
            gWorld.uiScreenId = 8;
            break;
        case 22:
        case 31:
            net::disconnect();
            gWorld.uiScreenId = 20;
            break;
        default:
            break;
    }
    currentScreenSync_ = -1;
}

void MenuUI::handleUp(const BitmapFont& font) {
    if (g_oskOpen) {
        if (--g_oskRow < 0) g_oskRow = 3;
        return;
    }
    if (currentScreenSync_ != gWorld.uiScreenId) {
        buildScreen(gWorld.uiScreenId, font);
        currentScreenSync_ = gWorld.uiScreenId;
    }
    if (!isTextScreen_) {
        const int32_t count = static_cast<int32_t>(entries_.size());
        if (count <= 0) return;
        if (--cursor_ < 0) {
            cursor_ = static_cast<int16_t>(count - 1);
            scrollOffset_ = std::max<int32_t>(0, count - visibleRows_);
        }
        if (cursor_ < scrollOffset_) {
            scrollOffset_ = cursor_;
        }
    } else if (scrollOffset_ > 0) {
        --scrollOffset_;
    }
}

void MenuUI::handleDown(const BitmapFont& font) {
    if (g_oskOpen) {
        if (++g_oskRow >= 4) g_oskRow = 0;
        return;
    }
    if (currentScreenSync_ != gWorld.uiScreenId) {
        buildScreen(gWorld.uiScreenId, font);
        currentScreenSync_ = gWorld.uiScreenId;
    }
    if (!isTextScreen_) {
        const int32_t count = static_cast<int32_t>(entries_.size());
        if (count <= 0) return;
        if (++cursor_ >= count) {
            cursor_ = 0;
            scrollOffset_ = 0;
        }
        if (cursor_ >= visibleRows_ + scrollOffset_) {
            ++scrollOffset_;
        }
    } else if (visibleRows_ < static_cast<int32_t>(textLines_.size()) &&
               visibleRows_ + scrollOffset_ < static_cast<int32_t>(textLines_.size())) {
        ++scrollOffset_;
    }
}

void MenuUI::handleLeft() {
    if (g_oskOpen) {
        if (--g_oskCol < 0) g_oskCol = 3;
        return;
    }
    if (entries_.empty() || cursor_ < 0 || static_cast<size_t>(cursor_) >= entries_.size()) return;
    const int16_t param = entries_[static_cast<size_t>(cursor_)].param;
    switch (param) {
        case 1:
            gWorld.soundEnabled = !gWorld.soundEnabled;
            syncMenuAudioState();
            writeSave(false, true);
            break;
        case 2:
            gWorld.vibraEnabled = !gWorld.vibraEnabled;
            writeSave(false, true);
            break;
        case 3:
            gWorld.musicEnabled = !gWorld.musicEnabled;
            syncMenuAudioState();
            writeSave(false, true);
            break;
        case 4:
            if (--gWorld.moveSpeedIdx < 0) gWorld.moveSpeedIdx = 4;
            writeSave(false, true);
            break;
        default:
            break;
    }
}

void MenuUI::handleRight() {
    if (g_oskOpen) {
        if (++g_oskCol >= 4) g_oskCol = 0;
        return;
    }
    if (entries_.empty() || cursor_ < 0 || static_cast<size_t>(cursor_) >= entries_.size()) return;
    const int16_t param = entries_[static_cast<size_t>(cursor_)].param;
    switch (param) {
        case 1:
            gWorld.soundEnabled = !gWorld.soundEnabled;
            syncMenuAudioState();
            writeSave(false, true);
            break;
        case 2:
            gWorld.vibraEnabled = !gWorld.vibraEnabled;
            writeSave(false, true);
            break;
        case 3:
            gWorld.musicEnabled = !gWorld.musicEnabled;
            syncMenuAudioState();
            writeSave(false, true);
            break;
        case 4:
            if (++gWorld.moveSpeedIdx > 4) gWorld.moveSpeedIdx = 0;
            writeSave(false, true);
            break;
        default:
            break;
    }
}

void MenuUI::handleTouch(int32_t x, int32_t y, int32_t swipeDy, const BitmapFont& font) {
    if (g_oskOpen) {
        const int32_t keyW = 92;
        const int32_t keyH = 42;
        const int32_t gap = 8;
        const int32_t startX = (kScreenW - (4 * keyW + 3 * gap)) >> 1;
        const int32_t startY = 86;
        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 4; ++c) {
                const int32_t kx = startX + c * (keyW + gap);
                const int32_t ky = startY + r * (keyH + gap);
                if (x >= kx && x < kx + keyW && y >= ky && y < ky + keyH) {
                    g_oskRow = r;
                    g_oskCol = c;
                    pressOskKey(r, c);
                    if (!g_oskOpen) buildScreen(gWorld.uiScreenId, font);
                    return;
                }
            }
        }
        return;
    }
    if (currentScreenSync_ != gWorld.uiScreenId) {
        buildScreen(gWorld.uiScreenId, font);
        currentScreenSync_ = gWorld.uiScreenId;
    }

    if (swipeDy <= -18) {
        handleDown(font);
        return;
    }
    if (swipeDy >= 18) {
        handleUp(font);
        return;
    }

    if (y >= 284 && x >= kScreenW - 140) {
        handleBack();
        return;
    }

    if (isTextScreen_) {
        if (y < 160) {
            handleUp(font);
        } else {
            handleDown(font);
        }
        return;
    }

    if (y >= listTopY_ && y < listTopY_ + visibleRows_ * rowHeight_) {
        const int32_t rh = std::max<int32_t>(1, rowHeight_);
        const int32_t idx = scrollOffset_ + (y - listTopY_) / rh;
        if (idx >= 0 && static_cast<size_t>(idx) < entries_.size()) {
            cursor_ = static_cast<int16_t>(idx);
            handleConfirm(font);
        }
        return;
    }

    if (y < listTopY_) {
        handleUp(font);
    } else if (y < 284) {
        handleDown(font);
    }
}

void MenuUI::handleDigitKey(int32_t asciiKey) {
    if (gWorld.uiScreenId != 15) return;
    if (asciiKey == '#') {
        passwordInput_.push_back('#');
    } else if (asciiKey >= '0' && asciiKey <= '9') {
        passwordInput_.push_back(static_cast<char>(asciiKey));
    }
    if (passwordInput_.size() >= 8) {
        passwordInput_.clear();
    }
}

void MenuUI::handleConfirm(const BitmapFont& font) {
    if (g_oskOpen) {
        pressOskKey(g_oskRow, g_oskCol);
        if (!g_oskOpen) buildScreen(gWorld.uiScreenId, font);
        return;
    }
    if (currentScreenSync_ != gWorld.uiScreenId) {
        buildScreen(gWorld.uiScreenId, font);
        currentScreenSync_ = gWorld.uiScreenId;
    }
    gWorld.commandMode = 1;

    if (gWorld.uiScreenId == 19) {
        if (gWorld.units.size() > 1) {
            gWorld.uiScreenId = 2;
            gWorld.menuPaused = false;
            gWorld.uiShowMenu = false;
            if (startLevelCb_) startLevelCb_(gWorld.currentLevel, true, true);
        } else {
            gWorld.uiScreenId = 1;
            AudioPlayer::instance().playMusic("mm.mid", true);
        }
        currentScreenSync_ = -1;
        return;
    }

    if (isTextScreen_) {
        if (gWorld.uiScreenId == 15 && passwordInput_.size() >= 5) {
            if (passwordInput_ == "#2225") cheatLevelsUnlocked_ = !cheatLevelsUnlocked_;
            if (passwordInput_ == "#7775") cheatFlagJ_ = !cheatFlagJ_;
            if (passwordInput_ == "#8885") gWorld.godMode = !gWorld.godMode;
        }
        handleBack();
        return;
    }

    if (gWorld.uiScreenId == 10) {
        togglePause();
        return;
    }

    if (entries_.empty() || cursor_ < 0 || static_cast<size_t>(cursor_) >= entries_.size()) return;
    const MenuEntry sel = entries_[static_cast<size_t>(cursor_)];

    if (sel.param != 0 && sel.action != 10) {
        switch (sel.param) {
            case -3: gWorld.quitRequested = true; break;
            case -2:
                gWorld.soundEnabled = true;
                syncMenuAudioState();
                AudioPlayer::instance().playMusic("mm.mid", true);
                if (gWorld.onWeaponSound) gWorld.onWeaponSound(1);
                break;
            case -1:
                gWorld.soundEnabled = false;
                syncMenuAudioState();
                break;
            case 1: handleRight(); return;
            case 2: gWorld.vibraEnabled = !gWorld.vibraEnabled; return;
            case 3:
                gWorld.musicEnabled = !gWorld.musicEnabled;
                syncMenuAudioState();
                return;
            case 4:
                if (++gWorld.moveSpeedIdx > 4) gWorld.moveSpeedIdx = 0;
                return;
            case 5:
                gWorld.soundEnabled = !gWorld.soundEnabled;
                syncMenuAudioState();
                return;
            case 6: gWorld.turnSmooth = !gWorld.turnSmooth; return;
            case 8: gWorld.autoPitchCenter = !gWorld.autoPitchCenter; return;
            case 9:
                if (++gWorld.controlPreset >= 2) gWorld.controlPreset = 0;
                return;
            default:
                break;
        }
        if (gWorld.uiScreenId == 27 && sel.param >= 20) {
            const int32_t doorId = sel.param - 20;
            for (size_t i = 0; i + 4 < gWorld.doorStates.size(); i += 5) {
                if (gWorld.doorStates[i] == doorId) {
                    gWorld.doorStates[i + 4] = (gWorld.doorStates[i + 4] == 1) ? 0 : 1;
                    return;
                }
            }
            return;
        }
    }

    prevScreen_ = gWorld.uiScreenId;
    switch (sel.action) {
        case 0: gWorld.uiScreenId = 1; break;
        case 1: gWorld.uiScreenId = 5; break;
        case 2: gWorld.uiScreenId = 3; break;
        case 3: gWorld.uiScreenId = 2; break;
        case 4: gWorld.uiScreenId = 14; break;
        case 5:
            gWorld.uiScreenId = 15;
            passwordInput_.clear();
            break;
        case 6: togglePause(); break;
        case 7: gWorld.uiScreenId = 4; break;
        case 9: {
            int32_t lvl = 1;
            gWorld.activeWeapon = 0;
            bool keepInv = false;
            if (sel.param == 120) {
                loadSave(false, false);
                lvl = gWorld.currentLevel;
            } else if (sel.param >= 100 && sel.param != 120) {
                lvl = cursor_ + 1;
                gWorld.currentLevel = lvl;
                loadSave(true, false);
            } else if (sel.param >= 10 && sel.param <= 12) {
                gWorld.difficulty = static_cast<int8_t>(sel.param - 11);
                gWorld.weaponsOwned.fill(0);
                gWorld.weaponsOwned[0] = 1;
                gWorld.clipAmmo.fill(0);
                gWorld.reserveAmmo.fill(0);
                gWorld.activeWeapon = 0;
                gWorld.currentLevel = 1;
                writeSave(true, false);
                keepInv = true;
            }
            gWorld.currentLevel = lvl;
            if (startLevelCb_) {
                startLevelCb_(lvl, keepInv, false);
            }
            gWorld.uiScreenId = 2;
            gWorld.menuPaused = false;
            gWorld.uiShowMenu = false;
            break;
        }
        case 10: openScreen(-1); break;
        case 11: gWorld.quitRequested = true; break;
        case 12: gWorld.uiScreenId = 6; break;
        case 13: gWorld.uiScreenId = 7; break;
        case 14: gWorld.uiScreenId = 8; break;
        case 15: gWorld.uiScreenId = 9; break;
        case 16:
            gWorld.uiScreenId = 16;
            resetSaveDefaults();
            break;
        case 17:
            if (!gWorld.multiplayerMode && startLevelCb_) {
                startLevelCb_(gWorld.currentLevel, false, true);
                gWorld.menuPaused = false;
                gWorld.uiShowMenu = false;
            }
            break;
        case 21:
            net::init();
            gWorld.uiScreenId = 20;
            break;
        case 22:
            gWorld.isNetHost = true;
            net::startHost(buildClone3dGameId().c_str());
            gWorld.uiScreenId = 22;
            break;
        case 23:
            gWorld.isNetHost = false;
            net::startJoin(buildClone3dGameId().c_str());
            gWorld.uiScreenId = 22;
            break;
        case 24: gWorld.uiScreenId = 26; break;
        case 25:
            titleStrIdx_ = sel.param;
            gWorld.uiScreenId = 27;
            break;
        case 27: gWorld.uiScreenId = 25; break;
        case 28:
            if (gWorld.activeDoorTrigger >= 0 &&
                static_cast<size_t>(gWorld.activeDoorTrigger) < gWorld.meshSegments.size()) {
                gWorld.meshSegments[static_cast<size_t>(gWorld.activeDoorTrigger)].u = true;
            }
            gWorld.uiShowMenu = false;
            gWorld.menuPaused = false;
            gWorld.activeDoorTrigger = static_cast<int8_t>(titleStrIdx_ - 20);
            if (gWorld.activeDoorTrigger >= 0 &&
                static_cast<size_t>(gWorld.activeDoorTrigger) < gWorld.meshSegments.size()) {
                gWorld.meshSegments[static_cast<size_t>(gWorld.activeDoorTrigger)].u = false;
            }
            break;
        case 29:
            gWorld.minigameActive = true;
            InvadersMinigame::init();
            break;
        case 30: gWorld.uiScreenId = 28; break;
        case 31: openScreen(15); break;
        case 32: gWorld.uiScreenId = 30; break;
        case 33:
        case 34:
            // Leaderboard stub on PS Vita (no online MIDP scores); show Credits/End cleanly
            openScreen(15);
            break;
        case 35:
            loadSave(false, false);
            if (startLevelCb_) startLevelCb_(gWorld.currentLevel, false, false);
            gWorld.uiScreenId = 2;
            gWorld.menuPaused = false;
            gWorld.uiShowMenu = false;
            break;
        case 36:
            net::init();
            g_ipEditBuf = net::serverAddress();
            g_pingStatus.clear();
            gWorld.uiScreenId = 31;
            break;
        case 37:
            g_oskMode = 0;
            g_ipEditBuf = net::serverAddress();
            g_oskRow = 0;
            g_oskCol = 0;
            g_oskOpen = true;
            return;
        case 42:
            g_oskMode = 1;
            g_oskRow = 0;
            g_oskCol = 0;
            g_oskOpen = true;
            return;
        case 43:
            g_oskMode = 2;
            g_oskRow = 0;
            g_oskCol = 0;
            g_oskOpen = true;
            return;
        case 44:
            loc::cycleLanguage();
            buildScreen(gWorld.uiScreenId, font);
            return;
        case 38: {
            net::setServerAddress(g_ipEditBuf);
            int ms = -1;
            if (net::pingServer(ms)) {
                char pbuf[32];
                std::snprintf(pbuf, sizeof(pbuf), "PING: %d ms", ms);
                g_pingStatus = pbuf;
            } else {
                g_pingStatus = "PING: FAIL";
            }
            return;
        }
        case 39:
            net::setServerAddress(g_ipEditBuf);
            g_pingStatus = "SAVED";
            return;
        case 40:
            if (!g_ipEditBuf.empty()) g_ipEditBuf.pop_back();
            return;
        case 41:
            if (g_ipEditBuf.size() < 48) {
                g_ipEditBuf.push_back(static_cast<char>(sel.param));
            }
            return;
        default:
            break;
    }
    currentScreenSync_ = -1;
}

void MenuUI::drawHudIcon(Surface& s, int32_t iconIdx, int32_t x, int32_t y) {
    if (hudSpritesImg_.empty() || iconIdx < 0 ||
        static_cast<size_t>(iconIdx) >= hudSpritesMeta_.size()) {
        return;
    }
    const auto& m = hudSpritesMeta_[static_cast<size_t>(iconIdx)];
    const int32_t dx = x + static_cast<int8_t>(m[4]);
    const int32_t dy = y + static_cast<int8_t>(m[5]);
    s.setClip(dx, dy, m[2], m[3]);
    s.drawImage(&hudSpritesImg_, dx - m[0], dy - m[1], 20);
    s.resetClip();
}

void MenuUI::drawRightActionButton(Surface& s, int32_t x, int32_t y, int32_t w, int32_t h) {
    s.setColor(kBrightGreen);
    s.fillRect(x, y, w, h);
    s.setColor(kDarkGreen);
    s.drawRect(x, y, w, h);
    s.setColor(0x000000);
    s.fillRect(x, y, 1, 1);
    s.fillRect(x + w, y, 1, 1);
    s.fillRect(x, y + h, 1, 1);
    s.fillRect(x + w, y + h, 1, 1);

    const int32_t boxW = (w >> 1) + (w >> 2);
    const int32_t boxH = (h >> 1) + (h >> 2);
    const int32_t bx = x + ((w - boxW) >> 1);
    const int32_t by = y + ((h - boxH) >> 1);
    s.fillRect(bx, by, boxW, boxH);
    s.setColor(kBrightGreen);
    const int32_t cw = boxW / 3;
    s.fillRect(bx + cw, by, 1, boxH);
    s.fillRect(bx + (cw << 1), by, 1, boxH);
    s.fillRect(bx, by + (boxH >> 2), boxW, 1);
}

void MenuUI::drawLeftActionButton(Surface& s, int32_t x, int32_t y, int32_t w, int32_t h) {
    s.setColor(kBrightGreen);
    s.fillRect(x, y, w, h);
    s.setColor(kDarkGreen);
    s.drawRect(x, y, w, h);
    s.setColor(0x000000);
    s.fillRect(x, y, 1, 1);
    s.fillRect(x + w, y, 1, 1);
    s.fillRect(x, y + h, 1, 1);
    s.fillRect(x + w, y + h, 1, 1);

    const int32_t hw = (w >> 1) + (w >> 2);
    const int32_t nw = w >> 2;
    const int32_t hh = (h >> 1) + (h >> 2);
    const int32_t nh = h >> 2;
    s.fillRect(x + ((w - nw) >> 1) + 1, y + ((h - hh) >> 1) + 1, nw, hh - 1);
    s.fillRect(x + ((w - hw) >> 1) + 1, y + ((h - nh) >> 1) + 1, hw - 1, nh);
}

void MenuUI::renderHeaderTitle(Surface& s, const BitmapFont& font, bool topBar) {
    if (topBar) {
        s.setColor(0x000000);
        s.fillRect(0, 0, kScreenW, 34);
    }
    if (titleStrIdx_ < 0) return;

    std::u16string title;
    if (gWorld.uiScreenId == 27) {
        char numBuf[16];
        std::snprintf(numBuf, sizeof(numBuf), " %d", static_cast<int>(titleStrIdx_ - 20));
        title = getString(57) + asciiToU16(numBuf);
    } else if (gWorld.uiScreenId == 25) {
        char numBuf[16];
        std::snprintf(numBuf, sizeof(numBuf), " %d", static_cast<int>(titleStrIdx_));
        title = getString(56) + asciiToU16(numBuf);
    } else {
        title = getString(static_cast<size_t>(titleStrIdx_));
    }

    const int32_t y = topBar ? ((34 - font.lineHeight()) >> 1)
                             : (textOffsetY_ + ((barHeight_ - font.lineHeight()) >> 1));
    font.drawString(s, title, (kScreenW - font.stringWidth(title)) >> 1, y, 20);
}

void MenuUI::renderItemList(Surface& s, const BitmapFont& font) {
    renderHeaderTitle(s, font, true);

    const int32_t end = std::min<int32_t>(static_cast<int32_t>(entries_.size()), scrollOffset_ + visibleRows_);
    for (int32_t i = scrollOffset_; i < end; ++i) {
        auto& entry = entries_[static_cast<size_t>(i)];
        std::u16string text = entry.label;
        if (entry.param != 0) {
            switch (entry.param) {
                case 1:
                    text += u" " + (gWorld.soundEnabled ? asciiToU16("60%") : getString(12));
                    break;
                case 2:
                    text += u" " + getString(gWorld.vibraEnabled ? 11 : 12);
                    break;
                case 3:
                    text += u" " + getString(!gWorld.musicEnabled ? 45 : 46);
                    break;
                case 4: {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), " %d", static_cast<int>(gWorld.moveSpeedIdx));
                    text += asciiToU16(buf);
                    break;
                }
                case 5:
                    text += u" " + getString(gWorld.soundEnabled ? 11 : 12);
                    break;
                case 6:
                    text += u" " + getString(gWorld.turnSmooth ? 11 : 12);
                    break;
                case 8:
                    text += u" " + getString(gWorld.autoPitchCenter ? 11 : 12);
                    break;
                case 9:
                    text += gWorld.controlPreset == 0 ? u" A" : u" B";
                    break;
                default:
                    break;
            }
            if (gWorld.uiScreenId == 26) {
                char buf[16];
                std::snprintf(buf, sizeof(buf), " %d", static_cast<int>(entry.param - 20));
                text += asciiToU16(buf);
            }
            if (gWorld.uiScreenId == 27) {
                for (size_t d = 0; d + 4 < gWorld.doorStates.size(); d += 5) {
                    if (gWorld.doorStates[d] == entry.param - 20) {
                        text += u" " + getString(gWorld.doorStates[d + 4] == 1 ? 11 : 12);
                    }
                }
            }
        }

        int32_t shiftX = 0;
        if (i == cursor_) {
            shiftX = 10;
            const int32_t lineY = listTopY_ + (i - scrollOffset_) * rowHeight_;
            s.setColor(kGridGreen);
            for (int32_t j = 0; j < barHeight_; j += 2) {
                s.drawLine(0, lineY + j, kScreenW, lineY + j);
            }
            if (entry.slideAnim < 8) ++entry.slideAnim;
        } else if (entry.slideAnim > 0) {
            --entry.slideAnim;
        }

        const int32_t bx = shiftX;
        const int32_t by = listTopY_ + (i - scrollOffset_) * rowHeight_ + barOffsetY_;
        constexpr int32_t barW = kScreenW - 80;
        s.setColor(kBrightGreen);
        s.fillRect(0, by, bx + barW, barHeight_);
        s.setColor(0x000000);
        s.fillRect(bx + 10, by + 1, barW - 10, barHeight_ - 2);

        const int32_t triX = bx + barW;
        const int32_t botY = by + barHeight_;
        const int32_t halfB = barHeight_ >> 1;
        s.setColor(kBrightGreen);
        s.drawLine(triX, botY - 1, triX + halfB, botY - halfB - 1);
        s.drawRect(triX, by, halfB, halfB);
        s.fillRect(0, 34, kScreenW, 1);
        s.fillRect(0, 286, kScreenW, 1);

        s.setColor(0x000000);
        s.fillRect(triX, by + 1, halfB, halfB - 2);
        drawStripeDiagonal(s, triX, botY - halfB - 1, halfB + 1);

        int32_t labelX = ((kScreenW - font.stringWidth(text)) >> 1) - 20;
        labelX = 20 + ((labelX * entry.slideAnim) >> 3);
        font.drawString(s, text, labelX, listTopY_ + (i - scrollOffset_) * rowHeight_ + textOffsetY_, 20);
    }

    int32_t rightStr = 23;
    if (gWorld.uiScreenId == 1) rightStr = 10;
    if (gWorld.uiScreenId == 2) rightStr = 3;
    if (gWorld.uiScreenId != 29) {
        const auto& rTxt = getString(static_cast<size_t>(rightStr));
        font.drawString(s, rTxt, kScreenW - font.stringWidth(rTxt) - 1, kScreenH - ((34 + font.lineHeight()) >> 1), 20);
    }

    const int32_t cx = kHalfW - 5;
    s.setColor(kBrightGreen);
    if (scrollOffset_ > 0) {
        fillTriangleFlat(s, cx, listTopY_, cx + 10, listTopY_, cx + 5, listTopY_ - 10);
    }
    if (visibleRows_ + scrollOffset_ < static_cast<int32_t>(entries_.size())) {
        fillTriangleFlat(s, cx, kScreenH - listTopY_, cx + 10, kScreenH - listTopY_, cx + 5, kScreenH - listTopY_ + 10);
    }
}

void MenuUI::renderTextViewer(Surface& s, const BitmapFont& font) {
    s.setColor(0x000000);
    for (int32_t y = 0; y < 252; y += 2) {
        s.fillRect(0, y + 34, kScreenW, 1);
    }

    const int32_t total = static_cast<int32_t>(textLines_.size());
    const int32_t end = std::min<int32_t>(total, scrollOffset_ + visibleRows_);
    for (int32_t i = scrollOffset_; i < end; ++i) {
        const std::u16string& ln = textLines_[static_cast<size_t>(i)];
        const int32_t ly = listTopY_ + (i - scrollOffset_) * rowHeight_ + textOffsetY_;
        if (!ln.empty() && ln[0] == u'|') {
            const std::u16string centered = ln.substr(1);
            font.drawString(s, centered, (kScreenW - font.stringWidth(ln)) >> 1, ly, 20);
        } else {
            font.drawString(s, ln, 10, ly, 20);
        }
    }

    if (total > visibleRows_ && total > 0) {
        const int32_t trackH = visibleRows_ * rowHeight_;
        const int32_t maxScroll = std::max<int32_t>(1, total - visibleRows_);
        const int32_t thumbH = std::max<int32_t>(6, visibleRows_ * trackH / total);
        const int32_t thumbY = listTopY_ + scrollOffset_ * (trackH - thumbH) / maxScroll;
        s.setColor(kScrollTrack);
        s.fillRect(kScreenW - 7, listTopY_, 5, kScreenH - (listTopY_ << 1));
        s.setColor(kFullGreen);
        s.fillRect(kScreenW - 7, thumbY, 5, thumbH);
    }

    const int32_t halfB = barHeight_ >> 1;
    const int32_t botY = barHeight_ + textOffsetY_;
    constexpr int32_t hdrW = kScreenW - 50;
    s.setColor(kBrightGreen);
    s.fillRect(0, textOffsetY_, hdrW, barHeight_);
    s.setColor(0x000000);
    s.fillRect(20, 1 + textOffsetY_, hdrW - 20, barHeight_ - 2);
    s.setColor(kBrightGreen);
    s.drawLine(hdrW, botY - 1, hdrW + halfB, botY - halfB - 1);
    s.drawRect(hdrW, textOffsetY_, halfB, halfB);
    s.setColor(0x000000);
    s.fillRect(hdrW, 1 + textOffsetY_, halfB, barHeight_ > 3 ? halfB - 2 : 1);
    drawStripeDiagonal(s, hdrW, botY - halfB - 1, halfB + 1);

    s.setColor(kBrightGreen);
    s.fillRect(0, 34, kScreenW, 1);
    s.fillRect(0, 286, kScreenW, 1);

    const auto& backTxt = getString(23);
    font.drawString(s, backTxt, kScreenW - font.stringWidth(backTxt) - 1, kScreenH - ((34 + font.lineHeight()) >> 1), 20);
    renderHeaderTitle(s, font, false);
}

void MenuUI::renderMenu(Surface& s, const BitmapFont& font) {
    if (currentScreenSync_ != gWorld.uiScreenId) {
        buildScreen(gWorld.uiScreenId, font);
        currentScreenSync_ = gWorld.uiScreenId;
    }

    if (showLoading_) {
        renderLoading(s, font);
        return;
    }
    if (gWorld.uiScreenId == 10) {
        renderSubtitles(s, font);
        return;
    }

    // Bottom / top HUD black bars (r.a(graphics, false))
    s.setColor(0x000000);
    s.fillRect(0, 0, kScreenW, 34);
    s.fillRect(0, 284, kScreenW, 36);
    if (!showLoading_ || gWorld.uiScreenId == 10) {
        s.fillRect(0, 34, kScreenW, 252);
    }

    if (gWorld.uiScreenId == 22) {
        const net::State st = net::poll();
        if (st == net::State::Connected) {
            gWorld.multiplayerMode = true;
            if (startLevelCb_) startLevelCb_(1, false, false);
            gWorld.uiScreenId = 2;
            gWorld.menuPaused = false;
            gWorld.uiShowMenu = false;
            return;
        }
        renderHeaderTitle(s, font, true);
        s.setColor(kBrightGreen);
        s.fillRect(0, 34, kScreenW, 1);
        s.fillRect(0, 286, kScreenW, 1);
        const std::string roomInfo = g_roomId.empty() ? "ROOM: RANDOM" : ("ROOM: #" + g_roomId);
        font.drawAscii(s, roomInfo.c_str(), (kScreenW - font.asciiWidth(roomInfo.c_str())) >> 1, 76, 20);
        const char* s1 = gWorld.isNetHost ? "SLOT 1 [HOST]: READY" : "SLOT 1 [HOST]: SEARCHING";
        const char* s2 = (st == net::State::Failed) ? "SLOT 2 [CLIENT]: FAILED" :
                         (gWorld.isNetHost ? "SLOT 2 [CLIENT]: WAITING..." : "SLOT 2 [CLIENT]: JOINING...");
        font.drawAscii(s, s1, (kScreenW - font.asciiWidth(s1)) >> 1, 120, 20);
        font.drawAscii(s, s2, (kScreenW - font.asciiWidth(s2)) >> 1, 150, 20);
        const std::string& addr = net::serverAddress();
        font.drawAscii(s, addr.c_str(), (kScreenW - font.asciiWidth(addr.c_str())) >> 1, 194, 20);
        const auto& backMsg = getString(23);
        font.drawString(s, backMsg, kScreenW - font.stringWidth(backMsg), kScreenH - ((34 + font.lineHeight()) >> 1), 20);
        return;
    }

    if (!isTextScreen_) {
        if (g_oskOpen) {
            renderOskOverlay(s, font);
            return;
        }
        renderItemList(s, font);
        if (gWorld.uiScreenId == 31) {
            s.setColor(0x000000);
            s.fillRect(0, 0, kScreenW, 34);
            const std::string line = g_pingStatus.empty() ? g_ipEditBuf : (g_ipEditBuf + "  [" + g_pingStatus + "]");
            font.drawAscii(s, line.c_str(), (kScreenW - font.asciiWidth(line.c_str())) >> 1, (34 - font.lineHeight()) >> 1, 20);
        }
    } else {
        renderTextViewer(s, font);
    }
}

void MenuUI::renderLoading(Surface& s, const BitmapFont& font) {
    if (loadingPct_ == 101) {
        s.setColor(0x000000);
        s.fillRect(0, 286, kScreenW, 34);
        return;
    }
    s.setColor(kBrightGreen);
    s.fillRect(0, 34, kScreenW, 1);
    s.fillRect(0, 286, kScreenW, 1);

    if (loadingPct_ == 15 && gWorld.currentLevel >= 1 &&
        static_cast<size_t>(gWorld.currentLevel - 1) < levelDescs_.size() &&
        !levelDescs_[static_cast<size_t>(gWorld.currentLevel - 1)].empty()) {
        const auto lines = wrapText(
            levelDescs_[static_cast<size_t>(gWorld.currentLevel - 1)][0],
            &font, kScreenW, true, true);
        for (size_t i = 0; i < lines.size(); ++i) {
            font.drawString(s, lines[i], (kScreenW - font.stringWidth(lines[i])) >> 1, 34 + static_cast<int32_t>(i) * font.lineHeight() + 3, 20);
        }
    }

    const int32_t barX = (kScreenW - 180) >> 1;
    s.setColor(kBrightGreen);
    s.fillRect(barX, 302, 180, 2);
    const int32_t pct = std::clamp<int32_t>(loadingPct_, 0, 100);
    s.setColor(kFullGreen);
    s.fillRect(barX, 300, 180 * pct / 100, 6);

    if (gWorld.currentLevel != 0) {
        const size_t nameIdx = (gWorld.currentLevel == 12)
                                   ? 10
                                   : static_cast<size_t>(gWorld.currentLevel <= 10 ? 30 + gWorld.currentLevel : 49 + gWorld.currentLevel);
        const auto& title = getString(nameIdx);
        const int32_t ty = (kScreenH - font.lineHeight()) >> 1;
        s.setColor(0x000000);
        s.fillRect(0, ty - 2, kScreenW, font.lineHeight() + 4);
        s.setColor(kBrightGreen);
        s.fillRect(0, ty - 2, kScreenW, 1);
        s.fillRect(0, ty + font.lineHeight() + 2, kScreenW, 1);
        font.drawString(s, title, (kScreenW - font.stringWidth(title)) >> 1, ty, 20);
    }
}

void MenuUI::renderSubtitles(Surface& s, const BitmapFont& font) {
    if (!gWorld.uiShowSubtitle) return;
    if (subPage_ < 0 || static_cast<size_t>(subPage_) >= subtitlePages_.size()) return;
    const auto& lines = subtitlePages_[static_cast<size_t>(subPage_)];
    if (lines.empty()) return;

    const int32_t lh = std::max(1, font.lineHeight());
    const int32_t maxLines = std::max<int32_t>(1, 51 / lh);
    const int32_t visLines = std::min<int32_t>(subLine_, maxLines - 1);

    for (int32_t i = 0; i < visLines && static_cast<size_t>(i + subScroll_) < lines.size(); ++i) {
        font.drawString(s, lines[static_cast<size_t>(i + subScroll_)], 0, 269 + lh * i, 20);
    }

    if (static_cast<size_t>(subLine_) >= lines.size()) {
        if (subPause_ != 0) {
            --subPause_;
            return;
        }
        if (static_cast<size_t>(subPage_ + 1) < subtitlePages_.size()) {
            ++subPage_;
            subLine_ = 0;
            subChar_ = 0;
            subPause_ = 5;
            subScroll_ = 0;
        }
        return;
    }

    ++subChar_;
    const auto& cur = lines[static_cast<size_t>(subLine_)];
    if (static_cast<size_t>(subChar_) < cur.size()) {
        font.drawString(s, cur.substr(0, static_cast<size_t>(subChar_)), 0, 269 + lh * visLines, 20);
        return;
    }
    if (subPause_ != 0) {
        --subPause_;
        font.drawString(s, cur, 0, 269 + lh * visLines, 20);
        return;
    }

    subPause_ = (static_cast<size_t>(subPage_) + 1 == subtitlePages_.size()) ? 15 : 5;
    subChar_ = 0;
    if (visLines < maxLines - 1) {
        for (int32_t i = 0; i <= visLines && static_cast<size_t>(i) < lines.size(); ++i) {
            font.drawString(s, lines[static_cast<size_t>(i)], 0, 269 + lh * i, 20);
        }
    }
    if (++subLine_ >= maxLines) {
        ++subScroll_;
    }
}

void MenuUI::renderSquadMenu(Surface& s, const BitmapFont& font) {
    const int32_t lh = std::max(1, font.lineHeight());
    const int32_t boxH = (lh + 20) * 3 / 4;
    const int32_t w = squadBoxW_;
    s.setColor(0x000000);
    s.fillRect(0, 34, w, boxH * 3);
    s.setColor(kFullGreen);
    s.drawRect(0, 34 + boxH * gWorld.commandMode, w, boxH);
    s.setColor(kSquadBg);
    s.fillRect(2, 36 + boxH * gWorld.commandMode, std::max(1, w - 3), std::max(1, boxH - 3));

    int32_t y = 34 + ((boxH - lh) >> 1);
    const auto& s14 = getString(14);
    const auto& s27 = getString(27);
    const auto& s28 = getString(28);
    font.drawString(s, s14, (w - font.stringWidth(s14)) >> 1, y, 20);
    font.drawString(s, s27, (w - font.stringWidth(s27)) >> 1, y += boxH, 20);
    font.drawString(s, s28, (w - font.stringWidth(s28)) >> 1, y += boxH, 20);
}

void MenuUI::renderGameHud(Surface& s, const BitmapFont& font) {
    // Cutscene black bars (r.f)
    if (gWorld.cutsceneBars > 0) {
        const int32_t barH = (17 * gWorld.cutsceneBars) >> 3;
        s.setColor(0x000000);
        s.fillRect(0, 34, kScreenW, barH);
        s.fillRect(0, 284 - barH, kScreenW, barH);
    }

    if (gWorld.cutsceneMode) {
        s.setColor(0x000000);
        s.fillRect(0, 0, kScreenW, 34);
        s.fillRect(0, 284, kScreenW, 36);
        renderSubtitles(s, font);
        return;
    }

    if (gWorld.units.empty()) return;
    const PlayerUnit& player = gWorld.units[0];

    // Vehicle or turret HUD (r.d)
    if (player.n != -1 || gWorld.activeDoorTrigger != -1) {
        const int32_t n2 = 6 + player.A;
        s.setColor(0x000000);
        s.fillRect(0, 284, kScreenW, 36);
        s.fillRect(0, 0, kScreenW, 34);
        s.setColor(kFullGreen);
        s.fillRect(0, 284, kScreenW, 1);
        s.fillRect(0, 34, kScreenW, 1);

        constexpr int32_t cx = kHalfW;
        constexpr int32_t cy = 160;
        s.setColor(0xFFFFFF);
        s.fillRect(cx - 5 - n2, cy - n2, 5, 1);
        s.fillRect(cx - n2, cy - 5 - n2, 1, 5);
        s.fillRect(cx + n2, cy - n2, 5, 1);
        s.fillRect(cx + n2, cy - 5 - n2, 1, 5);
        s.fillRect(cx - 5 - n2, cy + n2, 5, 1);
        s.fillRect(cx - n2, cy + n2, 1, 5);
        s.fillRect(cx + n2, cy + n2, 5, 1);
        s.fillRect(cx + n2, cy + n2, 1, 5);

        if (gWorld.activeDoorTrigger != -1) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), " %d", static_cast<int>(gWorld.activeDoorTrigger));
            const auto msg = getString(57) + asciiToU16(buf);
            font.drawString(s, msg, (kScreenW - font.stringWidth(msg)) >> 1, (34 - font.lineHeight()) >> 1, 20);
            return;
        }
        const size_t vehIdx = static_cast<size_t>(player.n);
        if (vehIdx < gWorld.units.size()) {
            const int32_t hp = std::clamp<int32_t>(gWorld.units[vehIdx].t, 0, 1024);
            const int32_t rgb = (((1024 - hp) >> 2) << 16) | (((std::max(1, hp) - 1) >> 2) << 8);
            s.setColor(rgb);
            int32_t blocks = hp >> 6;
            if ((hp & 0x3FF) != 0) ++blocks;
            for (int32_t i = 0; i < blocks; ++i) {
                s.fillRect(cx + (i << 3), 295, 7, 17);
                s.fillRect(cx - (i << 3), 295, 7, 17);
            }
            const int32_t fillW = (128 * hp) >> 10;
            s.setColor(0x000000);
            s.fillRect(cx + fillW, 295, 128 - fillW, 17);
            s.fillRect(cx - 128 + 7, 295, 128 - fillW, 17);
        }
        return;
    }

    // Standard infantry HUD (r.b)
    if (gWorld.cutsceneBars > 0) --gWorld.cutsceneBars;
    s.setColor(0x000000);
    s.fillRect(0, 284, kScreenW, 36);
    s.fillRect(0, 0, kScreenW, 34);

    if (player.t > 0) {
        char hpBuf[16];
        std::snprintf(hpBuf, sizeof(hpBuf), "%d", static_cast<int>(player.t));
        font.drawAscii(s, hpBuf, 35, kScreenH - ((34 + font.lineHeight()) >> 1), 20);
    }
    if (gWorld.activeWeapon > 0 && gWorld.activeWeapon < 7) {
        char ammoBuf[24];
        std::snprintf(ammoBuf, sizeof(ammoBuf), "%d/%d",
                      static_cast<int>(gWorld.clipAmmo[static_cast<size_t>(gWorld.activeWeapon)]),
                      static_cast<int>(gWorld.reserveAmmo[static_cast<size_t>(gWorld.activeWeapon)]));
        const int32_t aw = font.asciiWidth(ammoBuf);
        font.drawAscii(s, ammoBuf, kScreenW - aw - 2 - 27, 286 + ((34 - font.lineHeight()) >> 1), 20);
    }

    s.setClip(0, 0, kScreenW, kScreenH);
    if (gWorld.autoAimDisabled) {
        s.setColor(0xFFFFFF);
        fillTriangleFlat(s, kHalfW, 34, kHalfW + 5, 39, kHalfW - 5, 39);
        fillTriangleFlat(s, kHalfW, 284, kHalfW + 5, 279, kHalfW - 5, 279);
        fillTriangleFlat(s, 0, 160, 5, 165, 5, 155);
        fillTriangleFlat(s, kScreenW, 160, kScreenW - 5, 165, kScreenW - 5, 155);
    }

    drawLeftActionButton(s, 1, 290, 27, 27);
    drawRightActionButton(s, kScreenW - 28, 290, 27, 27);
    if (gWorld.squadMenuOpen) {
        renderSquadMenu(s, font);
    }

    if ((gWorld.activeButtonTrigger != 0 || gWorld.nearTerminalId >= 0) && !gWorld.multiplayerMode) {
        const auto& btnMsg = getString(26);
        font.drawString(s, btnMsg, (kScreenW - font.stringWidth(btnMsg)) >> 1, 286 - font.lineHeight(), 20);
    }

    // Dynamic spread crosshair
    constexpr int32_t hx = kHalfW;
    constexpr int32_t hy = 160;
    const int32_t sp = player.A;
    s.setColor(0xFFFFFF);
    s.fillRect(hx, hy + sp, 1, 1);
    s.fillRect(hx, hy - sp, 1, 1);
    s.fillRect(hx + sp, hy, 1, 1);
    s.fillRect(hx - sp, hy, 1, 1);
}

void MenuUI::renderExitOverlay(Surface& s, const BitmapFont& font) {
    std::u16string raw;
    ResourceManager::instance().loadText("se", raw);
    const auto lines = wrapText(raw, &font, kScreenW, true, true);
    const int32_t lh = std::max(1, font.lineHeight());
    const int32_t topY = (kScreenH - static_cast<int32_t>(lines.size()) * lh) >> 1;
    s.setColor(0x000000);
    s.fillRect(0, 0, kScreenW, kScreenH);
    for (size_t i = 0; i < lines.size(); ++i) {
        font.drawString(s, lines[i], (kScreenW - font.stringWidth(lines[i])) >> 1, topY + static_cast<int32_t>(i) * lh, 20);
    }
}

}  // namespace c3d
