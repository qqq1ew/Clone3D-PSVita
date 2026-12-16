// display_vita.cpp - Native SceDisplay double-buffered presentation for Clone 3D.
#include "display.h"
#include "platform_vita.h"

#include <psp2/display.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/sysmem.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace display {
namespace {

constexpr int kVitaW = 960;
constexpr int kVitaH = 544;
constexpr const char* kConfigPath = "ux0:data/Clone3D/display.cfg";

const int kFpsChoices[] = {0, 30, 60, -1};
constexpr int kFpsCount = static_cast<int>(sizeof(kFpsChoices) / sizeof(kFpsChoices[0]));
int g_fpsIdx = 0;
Settings g_settings;

SceUID g_fbUid[2] = {-1, -1};
uint32_t* g_fbPtr[2] = {nullptr, nullptr};
int g_backIdx = 0;
std::vector<int> g_srcXMap;

int widthFor(Aspect m) {
    auto ratio = [](int num, int den) { return (c3d::kScreenH * num + den / 2) / den; };
    switch (m) {
        case Aspect::R4_3: return ratio(4, 3);
        case Aspect::R16_10: return ratio(16, 10);
        case Aspect::R16_9: return ratio(16, 9);
        case Aspect::R21_9: return ratio(21, 9);
        case Aspect::Auto:
            return std::clamp(static_cast<int>(static_cast<long long>(c3d::kScreenH) * kVitaW / kVitaH),
                              c3d::kScreenW, ratio(24, 9));
        default: return c3d::kScreenW;
    }
}

void releaseFramebuffers() {
    for (int i = 0; i < 2; ++i) {
        if (g_fbUid[i] >= 0) {
            sceKernelFreeMemBlock(g_fbUid[i]);
            g_fbUid[i] = -1;
        }
        g_fbPtr[i] = nullptr;
    }
}

}  // namespace

Settings& settings() { return g_settings; }

void load() {
    FILE* f = std::fopen(kConfigPath, "r");
    if (!f) return;
    int a = -1, hz = -1, fps = -1;
    if (std::fscanf(f, "%d %d %d", &a, &hz, &fps) >= 2) {
        if (a >= 0 && a < static_cast<int>(Aspect::Count)) g_settings.aspect = static_cast<Aspect>(a);
        if (hz >= 10 && hz <= 60) g_settings.hz = hz;
    }
    if (fps >= 0 && fps < kFpsCount) g_fpsIdx = fps;
    g_settings.fps = kFpsChoices[g_fpsIdx];
    std::fclose(f);
}

void save() {
    sceIoMkdir("ux0:data/Clone3D", 0777);
    FILE* f = std::fopen(kConfigPath, "w");
    if (!f) return;
    std::fprintf(f, "%d %d %d\n", static_cast<int>(g_settings.aspect), g_settings.hz, g_fpsIdx);
    std::fclose(f);
}

void cycleAspect(int dir) {
    int n = static_cast<int>(Aspect::Count);
    g_settings.aspect = static_cast<Aspect>((static_cast<int>(g_settings.aspect) + dir + n) % n);
    save();
}

const char* aspectName() {
    switch (g_settings.aspect) {
        case Aspect::Auto: return "Auto";
        case Aspect::R4_3: return "4:3";
        case Aspect::R16_10: return "16:10";
        case Aspect::R16_9: return "16:9";
        case Aspect::R21_9: return "21:9";
        default: return "Original";
    }
}

void cycleFps(int dir) {
    g_fpsIdx = (g_fpsIdx + dir + kFpsCount) % kFpsCount;
    g_settings.fps = kFpsChoices[g_fpsIdx];
    save();
}

int logicalWidth() { return widthFor(g_settings.aspect); }

bool init() {
    // CDRAM allocations must be aligned to 256 KB (0x40000).
    constexpr SceSize rawBytes = static_cast<SceSize>(kVitaW) * static_cast<SceSize>(kVitaH) * 4u;
    constexpr SceSize alignedBytes = (rawBytes + 0x3FFFFu) & ~0x3FFFFu;

    for (int i = 0; i < 2; ++i) {
        g_fbUid[i] = sceKernelAllocMemBlock(i == 0 ? "c3d_fb0" : "c3d_fb1",
                                            SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
                                            alignedBytes, nullptr);
        if (g_fbUid[i] < 0) {
            platform::log("display: sceKernelAllocMemBlock(%d) failed: 0x%08X", i, g_fbUid[i]);
            releaseFramebuffers();
            return false;
        }
        void* base = nullptr;
        int rc = sceKernelGetMemBlockBase(g_fbUid[i], &base);
        if (rc < 0 || !base) {
            platform::log("display: sceKernelGetMemBlockBase(%d) failed: 0x%08X", i, rc);
            releaseFramebuffers();
            return false;
        }
        g_fbPtr[i] = static_cast<uint32_t*>(base);
        std::fill_n(g_fbPtr[i], static_cast<size_t>(kVitaW) * static_cast<size_t>(kVitaH), 0xFF000000u);
    }

    g_settings.fps = kFpsChoices[g_fpsIdx];
    g_backIdx = 0;

    SceDisplayFrameBuf fb = {};
    fb.size = sizeof(SceDisplayFrameBuf);
    fb.base = g_fbPtr[1];
    fb.pitch = kVitaW;
    fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
    fb.width = kVitaW;
    fb.height = kVitaH;
    sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
    return true;
}

void shutdown() {
    sceDisplayWaitVblankStart();
    releaseFramebuffers();
}

void present(const c3d::Surface& s) {
    uint32_t* dstFb = g_fbPtr[g_backIdx];
    if (!dstFb || s.w <= 0 || s.h <= 0 || s.px.empty()) return;

    const float scale = std::min(static_cast<float>(kVitaW) / static_cast<float>(s.w),
                                 static_cast<float>(kVitaH) / static_cast<float>(s.h));
    int dw = std::clamp(static_cast<int>(s.w * scale + 0.5f), 1, kVitaW);
    int dh = std::clamp(static_cast<int>(s.h * scale + 0.5f), 1, kVitaH);
    if (g_settings.aspect == Aspect::Auto && std::abs(kVitaW - dw) <= 2 && std::abs(kVitaH - dh) <= 2) {
        dw = kVitaW;
        dh = kVitaH;
    }
    const int ox = (kVitaW - dw) / 2;
    const int oy = (kVitaH - dh) / 2;

    if (static_cast<int>(g_srcXMap.size()) != dw) {
        g_srcXMap.resize(static_cast<size_t>(dw));
    }
    for (int x = 0; x < dw; ++x) {
        g_srcXMap[static_cast<size_t>(x)] = (x * s.w) / dw;
    }

    // Clear top/bottom letterbox rows if any.
    for (int y = 0; y < oy; ++y) {
        std::fill_n(dstFb + static_cast<size_t>(y) * kVitaW, kVitaW, 0xFF000000u);
    }
    for (int y = oy + dh; y < kVitaH; ++y) {
        std::fill_n(dstFb + static_cast<size_t>(y) * kVitaW, kVitaW, 0xFF000000u);
    }

    for (int y = 0; y < dh; ++y) {
        const int sy = (y * s.h) / dh;
        const uint32_t* srcRow = s.px.data() + static_cast<size_t>(sy) * static_cast<size_t>(s.w);
        uint32_t* dstRow = dstFb + static_cast<size_t>(oy + y) * kVitaW;

        if (ox > 0) std::fill_n(dstRow, ox, 0xFF000000u);
        uint32_t* out = dstRow + ox;
        for (int x = 0; x < dw; ++x) {
            uint32_t c = srcRow[g_srcXMap[static_cast<size_t>(x)]];
            // 0xAARRGGBB -> 0xAABBGGRR (SCE_DISPLAY_PIXELFORMAT_A8B8G8R8)
            out[x] = 0xFF000000u | ((c >> 16) & 0xFFu) | (c & 0x0000FF00u) | ((c & 0xFFu) << 16);
        }
        if (ox + dw < kVitaW) {
            std::fill_n(dstRow + ox + dw, kVitaW - (ox + dw), 0xFF000000u);
        }
    }

    SceDisplayFrameBuf fb = {};
    fb.size = sizeof(SceDisplayFrameBuf);
    fb.base = dstFb;
    fb.pitch = kVitaW;
    fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
    fb.width = kVitaW;
    fb.height = kVitaH;
    sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
    sceDisplayWaitVblankStart();

    g_backIdx ^= 1;
}

}  // namespace display
