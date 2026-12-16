// jar_unpack.h - Lightweight ZIP/JAR extractor for ux0:data/Clone3D/*.jar.
#pragma once

#include <string>

namespace platform {

// Searches `baseDir` for `clone3d.jar` (or any `*.jar`) and unpacks non-class
// game assets into `outDataDir` (creating subdirectories as needed).
// Returns true if at least one asset was extracted.
bool tryUnpackJarToData(const std::string& baseDir, const std::string& outDataDir);

}  // namespace platform
