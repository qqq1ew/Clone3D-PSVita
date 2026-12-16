// jar_unpack.cpp - Lightweight ZIP/JAR extractor using zlib for PS Vita.
#include "jar_unpack.h"
#include "platform_vita.h"

#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>

#include "stb_image.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace platform {
namespace {

uint16_t u16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t u32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

bool endsWithCI(const std::string& s, const char* suffix) {
    const size_t sl = std::strlen(suffix);
    if (s.size() < sl) return false;
    for (size_t i = 0; i < sl; ++i) {
        if (std::tolower(static_cast<unsigned char>(s[s.size() - sl + i])) !=
            std::tolower(static_cast<unsigned char>(suffix[i]))) {
            return false;
        }
    }
    return true;
}

bool startsWithCI(const std::string& s, const char* prefix) {
    const size_t pl = std::strlen(prefix);
    if (s.size() < pl) return false;
    for (size_t i = 0; i < pl; ++i) {
        if (std::tolower(static_cast<unsigned char>(s[i])) !=
            std::tolower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    return true;
}

void ensureParentDirs(const std::string& fullPath) {
    for (size_t i = 0; i < fullPath.size(); ++i) {
        if (fullPath[i] == '/') {
            const std::string sub = fullPath.substr(0, i);
            if (!sub.empty() && sub.back() != ':') {
                sceIoMkdir(sub.c_str(), 0777);
            }
        }
    }
}

bool inflateRaw(const uint8_t* src, uint32_t srcLen, uint32_t dstLen, std::vector<uint8_t>& out) {
    out.assign(dstLen, 0);
    if (dstLen == 0) return true;
    const int decoded = stbi_zlib_decode_noheader_buffer(
        reinterpret_cast<char*>(out.data()), static_cast<int>(dstLen),
        reinterpret_cast<const char*>(src), static_cast<int>(srcLen));
    return decoded == static_cast<int>(dstLen);
}

std::string findJarInDir(const std::string& baseDir) {
    const std::string preferred = baseDir + "/clone3d.jar";
    SceUID test = sceIoOpen(preferred.c_str(), SCE_O_RDONLY, 0);
    if (test >= 0) {
        sceIoClose(test);
        return preferred;
    }

    SceUID dfd = sceIoDopen(baseDir.c_str());
    if (dfd < 0) return {};
    SceIoDirent dir{};
    std::string found;
    while (sceIoDread(dfd, &dir) > 0) {
        std::string name = dir.d_name;
        if (endsWithCI(name, ".jar")) {
            found = baseDir + "/" + name;
            break;
        }
    }
    sceIoDclose(dfd);
    return found;
}

}  // namespace

bool tryUnpackJarToData(const std::string& baseDir, const std::string& outDataDir) {
    const std::string jarPath = findJarInDir(baseDir);
    if (jarPath.empty()) return false;

    FILE* f = std::fopen(jarPath.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    const long fsize = std::ftell(f);
    if (fsize < 22) {
        std::fclose(f);
        return false;
    }
    std::fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> zip(static_cast<size_t>(fsize));
    if (std::fread(zip.data(), 1, zip.size(), f) != zip.size()) {
        std::fclose(f);
        return false;
    }
    std::fclose(f);

    // Locate End of Central Directory (0x06054b50)
    size_t eocd = zip.size() - 22;
    const size_t minOff = (zip.size() > 65557) ? (zip.size() - 65557) : 0;
    bool foundEocd = false;
    while (true) {
        if (zip[eocd] == 0x50 && zip[eocd + 1] == 0x4B &&
            zip[eocd + 2] == 0x05 && zip[eocd + 3] == 0x06) {
            foundEocd = true;
            break;
        }
        if (eocd == minOff) break;
        --eocd;
    }
    if (!foundEocd) return false;

    const uint16_t entryCount = u16LE(zip.data() + eocd + 10);
    const uint32_t cdOffset = u32LE(zip.data() + eocd + 16);
    if (cdOffset >= zip.size()) return false;

    sceIoMkdir(outDataDir.c_str(), 0777);
    int extracted = 0;
    size_t off = cdOffset;

    for (uint16_t i = 0; i < entryCount && off + 46 <= zip.size(); ++i) {
        if (u32LE(zip.data() + off) != 0x02014B50u) break;
        const uint16_t method = u16LE(zip.data() + off + 10);
        const uint32_t compSize = u32LE(zip.data() + off + 20);
        const uint32_t uncompSize = u32LE(zip.data() + off + 24);
        const uint16_t nameLen = u16LE(zip.data() + off + 28);
        const uint16_t extraLen = u16LE(zip.data() + off + 30);
        const uint16_t commentLen = u16LE(zip.data() + off + 32);
        const uint32_t localOff = u32LE(zip.data() + off + 42);
        if (off + 46 + nameLen > zip.size()) break;

        std::string name(reinterpret_cast<const char*>(zip.data() + off + 46), nameLen);
        off += 46 + nameLen + extraLen + commentLen;

        if (name.empty() || name.back() == '/') continue;
        if (endsWithCI(name, ".class") || startsWithCI(name, "META-INF/")) continue;
        if (localOff + 30 > zip.size() || u32LE(zip.data() + localOff) != 0x04034B50u) continue;

        const uint16_t lNameLen = u16LE(zip.data() + localOff + 26);
        const uint16_t lExtraLen = u16LE(zip.data() + localOff + 28);
        const size_t dataOff = static_cast<size_t>(localOff) + 30 + lNameLen + lExtraLen;
        if (dataOff + compSize > zip.size()) continue;

        std::vector<uint8_t> payload;
        if (method == 0) {
            payload.assign(zip.data() + dataOff, zip.data() + dataOff + compSize);
        } else if (method == 8) {
            if (!inflateRaw(zip.data() + dataOff, compSize, uncompSize, payload)) continue;
        } else {
            continue;
        }

        const std::string outPath = outDataDir + "/" + name;
        ensureParentDirs(outPath);
        FILE* outF = std::fopen(outPath.c_str(), "wb");
        if (outF) {
            if (!payload.empty()) {
                std::fwrite(payload.data(), 1, payload.size(), outF);
            }
            std::fclose(outF);
            ++extracted;
        }
    }

    log("jar_unpack: extracted %d files from %s -> %s", extracted, jarPath.c_str(), outDataDir.c_str());
    return extracted > 0;
}

}  // namespace platform
