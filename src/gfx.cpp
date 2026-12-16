// gfx.cpp - Software ARGB8888 rendering primitives.
#include "gfx.h"

#include <algorithm>
#include <cstdlib>

namespace c3d {

void Surface::resize(int nw, int nh) {
    w = std::max(1, nw);
    h = std::max(1, nh);
    px.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0xFF000000u);
    tx_ = 0;
    ty_ = 0;
    resetClip();
}

void Surface::clear(uint32_t argb) {
    std::fill(px.begin(), px.end(), argb);
}

void Surface::setClip(int x, int y, int cw, int ch) {
    int x0 = std::max(0, x + tx_);
    int y0 = std::max(0, y + ty_);
    int x1 = std::min(w, x + tx_ + std::max(0, cw));
    int y1 = std::min(h, y + ty_ + std::max(0, ch));
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    cx_ = x0;
    cy_ = y0;
    cx2_ = x1;
    cy2_ = y1;
}

void Surface::plot(int x, int y, uint32_t argb) {
    int sx = x + tx_;
    int sy = y + ty_;
    if (sx < cx_ || sx >= cx2_ || sy < cy_ || sy >= cy2_) return;
    px[static_cast<size_t>(sy) * static_cast<size_t>(w) + static_cast<size_t>(sx)] = argb;
}

void Surface::fillRectArgb(int x, int y, int rw, int rh, uint32_t argb) {
    if (rw <= 0 || rh <= 0) return;
    int x0 = std::max(cx_, x + tx_);
    int y0 = std::max(cy_, y + ty_);
    int x1 = std::min(cx2_, x + tx_ + rw);
    int y1 = std::min(cy2_, y + ty_ + rh);
    if (x0 >= x1 || y0 >= y1) return;
    for (int py = y0; py < y1; ++py) {
        uint32_t* row = px.data() + static_cast<size_t>(py) * static_cast<size_t>(w);
        std::fill(row + x0, row + x1, argb);
    }
}

void Surface::fillRectTranslucent(int x, int y, int rw, int rh, uint32_t rgb, uint8_t alpha) {
    if (rw <= 0 || rh <= 0 || alpha == 0) return;
    if (alpha == 255) {
        fillRectArgb(x, y, rw, rh, 0xFF000000u | rgb);
        return;
    }
    int x0 = std::max(cx_, x + tx_);
    int y0 = std::max(cy_, y + ty_);
    int x1 = std::min(cx2_, x + tx_ + rw);
    int y1 = std::min(cy2_, y + ty_ + rh);
    if (x0 >= x1 || y0 >= y1) return;

    const uint32_t a = alpha;
    const uint32_t inv = 255u - a;
    const uint32_t sr = (rgb >> 16) & 0xFFu;
    const uint32_t sg = (rgb >> 8) & 0xFFu;
    const uint32_t sb = rgb & 0xFFu;

    for (int py = y0; py < y1; ++py) {
        uint32_t* row = px.data() + static_cast<size_t>(py) * static_cast<size_t>(w);
        for (int pxIdx = x0; pxIdx < x1; ++pxIdx) {
            uint32_t bg = row[pxIdx];
            uint32_t r = (sr * a + ((bg >> 16) & 0xFFu) * inv) >> 8;
            uint32_t g = (sg * a + ((bg >> 8) & 0xFFu) * inv) >> 8;
            uint32_t b = (sb * a + (bg & 0xFFu) * inv) >> 8;
            row[pxIdx] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
}

void Surface::drawRect(int x, int y, int rw, int rh) {
    if (rw < 0 || rh < 0) return;
    fillRect(x, y, rw + 1, 1);
    fillRect(x, y + rh, rw + 1, 1);
    fillRect(x, y, 1, rh + 1);
    fillRect(x + rw, y, 1, rh + 1);
}

void Surface::drawLine(int x1, int y1, int x2, int y2) {
    int dx = std::abs(x2 - x1);
    int sx = (x1 < x2) ? 1 : -1;
    int dy = -std::abs(y2 - y1);
    int sy = (y1 < y2) ? 1 : -1;
    int err = dx + dy;
    while (true) {
        plot(x1, y1, color_);
        if (x1 == x2 && y1 == y2) break;
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x1 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y1 += sy;
        }
    }
}

void Surface::drawImage(const Image* img, int x, int y, int anchor) {
    if (!img || img->empty()) return;
    int ax = x;
    int ay = y;
    if (anchor & 1) ax -= img->w / 2;       // HCENTER
    else if (anchor & 8) ax -= img->w;      // RIGHT
    if (anchor & 2) ay -= img->h / 2;       // VCENTER
    else if (anchor & 32) ay -= img->h;     // BOTTOM
    blit(*img, 0, 0, img->w, img->h, 0, ax, ay);
}

void Surface::blit(const Image& src, int sx, int sy, int rw, int rh, int trans, int dx, int dy) {
    if (src.empty() || rw <= 0 || rh <= 0) return;
    const bool flipX = (trans & 2) != 0;
    const bool flipY = (trans & 1) != 0;
    for (int y = 0; y < rh; ++y) {
        int srcY = sy + (flipY ? (rh - 1 - y) : y);
        if (srcY < 0 || srcY >= src.h) continue;
        int dstY = dy + y + ty_;
        if (dstY < cy_ || dstY >= cy2_) continue;
        const uint32_t* sRow = src.px.data() + static_cast<size_t>(srcY) * static_cast<size_t>(src.w);
        uint32_t* dRow = px.data() + static_cast<size_t>(dstY) * static_cast<size_t>(w);
        for (int x = 0; x < rw; ++x) {
            int srcX = sx + (flipX ? (rw - 1 - x) : x);
            if (srcX < 0 || srcX >= src.w) continue;
            int dstX = dx + x + tx_;
            if (dstX < cx_ || dstX >= cx2_) continue;
            uint32_t c = sRow[srcX];
            uint32_t a = (c >> 24) & 0xFFu;
            if (a == 0) continue;
            if (a == 255) {
                dRow[dstX] = c;
            } else {
                uint32_t bg = dRow[dstX];
                uint32_t inv = 255u - a;
                uint32_t r = (((c >> 16) & 0xFFu) * a + ((bg >> 16) & 0xFFu) * inv) >> 8;
                uint32_t g = (((c >> 8) & 0xFFu) * a + ((bg >> 8) & 0xFFu) * inv) >> 8;
                uint32_t b = ((c & 0xFFu) * a + (bg & 0xFFu) * inv) >> 8;
                dRow[dstX] = 0xFF000000u | (r << 16) | (g << 8) | b;
            }
        }
    }
}

}  // namespace c3d
