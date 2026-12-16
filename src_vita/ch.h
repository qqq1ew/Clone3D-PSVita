// ch.h - Compatibility alias to c3d::gfx and platform logging for Clone 3D PS Vita port.
#pragma once

#include "gfx.h"
#include "platform_vita.h"

namespace ch {
using c3d::kScreenW;
using c3d::kScreenH;
using c3d::Surface;
using c3d::Image;
using c3d::Font;

inline void audioLog(const char* fmt, ...) {
    (void)fmt;
}
}  // namespace ch
