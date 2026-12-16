// bitmap_font.h - Port of Net Lizard class `n` (BitmapFont / TileRenderer).
#pragma once

#include "gfx.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace c3d {

class BitmapFont {
public:
    // n.a (static line height)
    static int defaultLineHeight;

    bool init(const std::string& metricsSuffix = "", const std::string& atlasSuffix = "");
    bool isLoaded() const { return loaded_; }

    // n.a(char) -> advance width of a single character
    int charWidth(char16_t ch) const;

    // n.a(String) -> total pixel width of a string
    int stringWidth(const std::u16string& text) const;
    int asciiWidth(const std::string& text) const;

    // n.a() -> line height
    int lineHeight() const;

    // n.a(Graphics, char, int, int) -> draw single glyph, returns advance width
    int drawChar(Surface& s, char16_t ch, int x, int y) const;

    // n.a(Graphics, String, int, int, int)
    void drawString(Surface& s, const std::u16string& text, int x, int y, int anchor = 20) const;
    void drawAscii(Surface& s, const std::string& text, int x, int y, int anchor = 20) const;

private:
    int glyphIndex(int code) const;

    bool loaded_ = false;
    Image atlas_;
    std::array<std::vector<int16_t>, 6> metrics_;
    int charSpacing_ = 1;  // n.d
    int linePad_ = 1;      // n.e
    int glyphCount_ = 127; // n.g
};

}  // namespace c3d
