// assets.h - Binary file loading, PNG decoding, and big-endian BinaryReader.
#pragma once

#include "gfx.h"

#include <cstdint>
#include <string>
#include <vector>

namespace c3d {

class BinaryReader {
public:
    BinaryReader() = default;
    BinaryReader(const uint8_t* data, size_t size) : data_(data), size_(size) {}
    explicit BinaryReader(const std::vector<uint8_t>& buf) : data_(buf.data()), size_(buf.size()) {}

    size_t pos() const { return pos_; }
    size_t size() const { return size_; }
    size_t remaining() const { return pos_ < size_ ? size_ - pos_ : 0; }
    bool eof() const { return pos_ >= size_; }

    void seek(size_t offset) { pos_ = (offset <= size_) ? offset : size_; }
    void skip(size_t count) { seek(pos_ + count); }

    int8_t readByte();
    uint8_t readUByte();
    int16_t readShort();
    uint16_t readUShort();
    int32_t readInt();
    void readBytes(uint8_t* dst, size_t count);

private:
    const uint8_t* data_ = nullptr;
    size_t size_ = 0;
    size_t pos_ = 0;
};

struct AssetPaths {
    static std::string dataDir;
    static std::string saveDir;
};

bool loadFileBytes(const std::string& path, std::vector<uint8_t>& out);
bool writeFileBytes(const std::string& path, const void* data, size_t size);
bool loadDataAsset(const std::string& relativeName, std::vector<uint8_t>& out);
bool decodeImageMemory(const uint8_t* data, size_t size, Image& out);

}  // namespace c3d
