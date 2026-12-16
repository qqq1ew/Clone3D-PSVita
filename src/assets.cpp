// assets.cpp - Binary file loading, saving, PNG decoding, and BinaryReader.
#include "assets.h"

#define STBI_NO_STDIO
#include "stb_image.h"

#include <cstdio>
#include <cstring>

namespace c3d {

std::string AssetPaths::dataDir;
std::string AssetPaths::saveDir;

int8_t BinaryReader::readByte() {
    if (pos_ >= size_) return 0;
    return static_cast<int8_t>(data_[pos_++]);
}

uint8_t BinaryReader::readUByte() {
    if (pos_ >= size_) return 0;
    return data_[pos_++];
}

int16_t BinaryReader::readShort() {
    return static_cast<int16_t>(readUShort());
}

uint16_t BinaryReader::readUShort() {
    if (pos_ + 2 > size_) {
        pos_ = size_;
        return 0;
    }
    uint16_t v = (static_cast<uint16_t>(data_[pos_]) << 8) | static_cast<uint16_t>(data_[pos_ + 1]);
    pos_ += 2;
    return v;
}

int32_t BinaryReader::readInt() {
    if (pos_ + 4 > size_) {
        pos_ = size_;
        return 0;
    }
    uint32_t v = (static_cast<uint32_t>(data_[pos_]) << 24) |
                 (static_cast<uint32_t>(data_[pos_ + 1]) << 16) |
                 (static_cast<uint32_t>(data_[pos_ + 2]) << 8) |
                 static_cast<uint32_t>(data_[pos_ + 3]);
    pos_ += 4;
    return static_cast<int32_t>(v);
}

void BinaryReader::readBytes(uint8_t* dst, size_t count) {
    if (!dst || count == 0) return;
    size_t avail = remaining();
    size_t toCopy = (count < avail) ? count : avail;
    if (toCopy > 0) {
        std::memcpy(dst, data_ + pos_, toCopy);
        pos_ += toCopy;
    }
    if (toCopy < count) {
        std::memset(dst + toCopy, 0, count - toCopy);
    }
}

bool loadFileBytes(const std::string& path, std::vector<uint8_t>& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    if (std::fseek(f, 0, SEEK_END) != 0) {
        std::fclose(f);
        return false;
    }
    long len = std::ftell(f);
    if (len < 0) {
        std::fclose(f);
        return false;
    }
    std::fseek(f, 0, SEEK_SET);
    out.resize(static_cast<size_t>(len));
    if (len > 0) {
        size_t n = std::fread(out.data(), 1, static_cast<size_t>(len), f);
        out.resize(n);
    }
    std::fclose(f);
    return true;
}

bool writeFileBytes(const std::string& path, const void* data, size_t size) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    size_t written = size > 0 ? std::fwrite(data, 1, size, f) : 0;
    std::fclose(f);
    return written == size;
}

bool loadDataAsset(const std::string& relativeName, std::vector<uint8_t>& out) {
    if (AssetPaths::dataDir.empty()) return false;
    std::string rel = relativeName;
    while (!rel.empty() && rel.front() == '/') rel.erase(rel.begin());
    std::string full = AssetPaths::dataDir + "/" + rel;
    if (loadFileBytes(full, out)) return true;
    if (AssetPaths::dataDir != "app0:data") {
        return loadFileBytes("app0:data/" + rel, out);
    }
    return false;
}

bool decodeImageMemory(const uint8_t* data, size_t size, Image& out) {
    if (!data || size == 0) return false;
    int w = 0, h = 0, comp = 0;
    uint8_t* rgba = stbi_load_from_memory(data, static_cast<int>(size), &w, &h, &comp, 4);
    if (!rgba || w <= 0 || h <= 0) {
        if (rgba) stbi_image_free(rgba);
        return false;
    }
    out.w = w;
    out.h = h;
    const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
    out.px.resize(total);
    for (size_t i = 0; i < total; ++i) {
        uint32_t r = rgba[i * 4 + 0];
        uint32_t g = rgba[i * 4 + 1];
        uint32_t b = rgba[i * 4 + 2];
        uint32_t a = rgba[i * 4 + 3];
        out.px[i] = (a << 24) | (r << 16) | (g << 8) | b;
    }
    stbi_image_free(rgba);
    return true;
}

}  // namespace c3d
