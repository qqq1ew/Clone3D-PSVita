// bitmap_font.cpp - Port of Net Lizard class `n` (BitmapFont / TileRenderer).
#include "bitmap_font.h"
#include "resource_manager.h"

#include <algorithm>

namespace c3d {

namespace {

// n.f: Latin-1 extended / diacritic glyph remap table (indices >= 192).
constexpr int8_t kExtGlyphMap[194] = {
    0, 4, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 10, 0, 0, 0, 0, 0, 12,
    0, 0, 2, 0, 0, 0, 16, 0, 3, 17, 0, 1, 0, 4, 0, 0, 0, 0, 0, 0,
    0, 8, 0, 0, 0, 10, 0, 0, 0, 0, 0, 12, 0, 0, 2, 0, 0, 0, 16, 0,
    3, 17, 1, 0, 0, 0, 5, 5, 19, 19, 20, 20, 0, 0, 0, 0, 6, 6, 7, 7,
    0, 0, 0, 0, 0, 0, 0, 0, 21, 21, 9, 9, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 22, 22, 23, 23, 0, 0, 11, 11, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 13, 13, 24, 24, 0, 0, 0, 0,
    14, 14, 0, 0, 15, 15, 0, 0, 0, 0, 0, 0, 0, 0, 27, 27, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 25, 25, 26, 26, 18, 18, 0, 0, 0
};

}  // namespace

int BitmapFont::defaultLineHeight = 10;

bool BitmapFont::init(const std::string& metricsSuffix, const std::string& atlasSuffix) {
    loaded_ = false;
    auto& rm = ResourceManager::instance();

    std::vector<uint8_t> rawMetrics;
    if (!rm.loadRawBytes("cf" + metricsSuffix, rawMetrics) || rawMetrics.size() < 6) {
        return false;
    }

    int count = static_cast<int>(rawMetrics.size() / 6);
    if (glyphCount_ < count) glyphCount_ = count;
    for (int r = 0; r < 6; ++r) {
        metrics_[static_cast<size_t>(r)].assign(static_cast<size_t>(glyphCount_ + 2), 0);
    }

    size_t pos = 0;
    for (int i = 0; i < glyphCount_; ++i) {
        for (int r = 0; r < 6; ++r) {
            if (pos >= rawMetrics.size()) break;
            metrics_[static_cast<size_t>(r)][static_cast<size_t>(i)] = static_cast<int8_t>(rawMetrics[pos++]);
        }
        if (metrics_[0][static_cast<size_t>(i)] < 0) {
            metrics_[0][static_cast<size_t>(i)] = static_cast<int16_t>(metrics_[0][static_cast<size_t>(i)] + 256);
        }
        if (metrics_[1][static_cast<size_t>(i)] < 0) {
            metrics_[1][static_cast<size_t>(i)] = static_cast<int16_t>(metrics_[1][static_cast<size_t>(i)] + 256);
        }
        if (pos >= rawMetrics.size()) break;
    }

    if (metrics_[2][0] == 0 && glyphCount_ > 16) {
        metrics_[2][0] = metrics_[2][16];
    }
    metrics_[3][0] = 0;

    if (!rm.loadImage("fnt" + atlasSuffix, atlas_) || atlas_.empty()) {
        return false;
    }

    loaded_ = true;
    defaultLineHeight = lineHeight();
    return true;
}

int BitmapFont::glyphIndex(int code) const {
    int c = code;
    if (c == 946) c = 223;
    if (c >= 192 && c - 192 < static_cast<int>(sizeof(kExtGlyphMap))) {
        return 100 + kExtGlyphMap[c - 192];
    }
    if (c > 848) {
        c = code - 848;  // Unicode Cyrillic -> Win-1251
    }
    if (c >= 97 && c <= 122) {
        c -= 32;  // a-z -> A-Z
    } else if (c >= 192 && c <= 223) {
        c -= 96;  // Cyrillic uppercase
    } else if (c >= 224 && c <= 255) {
        c -= 128; // Cyrillic lowercase -> uppercase
    }
    c -= 32;
    if (c < 0 || c >= glyphCount_) c = 0;
    return c;
}

int BitmapFont::charWidth(char16_t ch) const {
    if (!loaded_ || ch == u'\n' || ch == u'\r') return 0;
    return charSpacing_ + metrics_[2][static_cast<size_t>(glyphIndex(static_cast<int>(ch)))];
}

int BitmapFont::stringWidth(const std::u16string& text) const {
    int w = 0;
    for (char16_t ch : text) {
        w += charWidth(ch);
    }
    return w;
}

int BitmapFont::asciiWidth(const std::string& text) const {
    int w = 0;
    for (unsigned char ch : text) {
        w += charWidth(static_cast<char16_t>(ch));
    }
    return w;
}

int BitmapFont::lineHeight() const {
    if (!loaded_) return 10;
    return linePad_ + metrics_[3][static_cast<size_t>(glyphIndex(1062))];
}

int BitmapFont::drawChar(Surface& s, char16_t ch, int x, int y) const {
    if (!loaded_) return 0;
    int idx = glyphIndex(static_cast<int>(ch));
    int gw = metrics_[2][static_cast<size_t>(idx)];
    int gh = metrics_[3][static_cast<size_t>(idx)];
    int drawY = y - (metrics_[5][static_cast<size_t>(idx)] + gh);
    int drawX = x + metrics_[4][static_cast<size_t>(idx)];

    if (gw > 0 && gh > 0) {
        int sx = metrics_[0][static_cast<size_t>(idx)];
        int sy = metrics_[1][static_cast<size_t>(idx)];
        s.blit(atlas_, sx, sy, gw, gh, 0, drawX, drawY);
    }
    return charWidth(ch);
}

void BitmapFont::drawString(Surface& s, const std::u16string& text, int x, int y, int anchor) const {
    if (!loaded_ || text.empty()) return;
    int drawX = x;
    if (anchor & 1) drawX -= stringWidth(text) / 2;
    else if (anchor & 8) drawX -= stringWidth(text);

    int drawY = y + defaultLineHeight - linePad_;
    for (char16_t ch : text) {
        drawX += drawChar(s, ch, drawX, drawY);
    }
}

void BitmapFont::drawAscii(Surface& s, const std::string& text, int x, int y, int anchor) const {
    std::u16string u;
    u.reserve(text.size());
    for (unsigned char ch : text) {
        u.push_back(static_cast<char16_t>(ch));
    }
    drawString(s, u, x, y, anchor);
}

}  // namespace c3d
