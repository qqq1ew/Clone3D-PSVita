// gfx.h - Portable ARGB8888 software framebuffer and J2ME Graphics primitives.
#pragma once

#include <cstdint>
#include <vector>

namespace c3d {

constexpr int kScreenW = 564; // 16:9 widescreen width for PS Vita (960x544 / 1.7)
constexpr int kScreenH = 320;
constexpr int kHalfW = kScreenW / 2;
constexpr int kView3dH = 252;
constexpr int kView3dTop = 34;

struct Image {
    int w = 0;
    int h = 0;
    std::vector<uint32_t> px;  // 0xAARRGGBB

    int getWidth() const { return w; }
    int getHeight() const { return h; }
    bool empty() const { return w <= 0 || h <= 0 || px.empty(); }
};

struct Font {
    int getHeight() const { return 12; }
    int getBaselinePosition() const { return 10; }
};

class Surface {
public:
    int w = kScreenW;
    int h = kScreenH;
    std::vector<uint32_t> px = std::vector<uint32_t>(kScreenW * kScreenH, 0xFF000000u);

    Surface() = default;
    Surface(int width, int height) { resize(width, height); }

    void resize(int nw, int nh);
    void clear(uint32_t argb = 0xFF000000u);

    void setColor(int rgb) { color_ = 0xFF000000u | static_cast<uint32_t>(rgb); }
    void setColor(int r, int g, int b) {
        color_ = 0xFF000000u |
                 (static_cast<uint32_t>(r & 0xFF) << 16) |
                 (static_cast<uint32_t>(g & 0xFF) << 8) |
                 static_cast<uint32_t>(b & 0xFF);
    }

    void setClip(int x, int y, int cw, int ch);
    void resetClip() { setClip(0, 0, w, h); }
    void translate(int dx, int dy) { tx_ += dx; ty_ += dy; }
    void resetTransform() { tx_ = 0; ty_ = 0; }

    int getClipX() const { return cx_ - tx_; }
    int getClipY() const { return cy_ - ty_; }
    int getClipWidth() const { return cx2_ - cx_; }
    int getClipHeight() const { return cy2_ - cy_; }

    void fillRect(int x, int y, int rw, int rh) { fillRectArgb(x, y, rw, rh, color_); }
    void fillRectTranslucent(int x, int y, int rw, int rh, uint32_t rgb, uint8_t alpha); // m.a
    void drawRect(int x, int y, int rw, int rh);
    void drawLine(int x1, int y1, int x2, int y2);
    void fillRectArgb(int x, int y, int rw, int rh, uint32_t argb);
    void plot(int x, int y, uint32_t argb);

    void drawImage(const Image* img, int x, int y, int anchor);
    void blit(const Image& src, int sx, int sy, int rw, int rh, int trans, int dx, int dy);

    Font* getFont() { return &font_; }
    void setFont(Font*) {}

private:
    uint32_t color_ = 0xFF000000u;
    int cx_ = 0;
    int cy_ = 0;
    int cx2_ = kScreenW;
    int cy2_ = kScreenH;
    int tx_ = 0;
    int ty_ = 0;
    Font font_;
};

}  // namespace c3d
