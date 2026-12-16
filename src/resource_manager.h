// resource_manager.h - Port of Net Lizard class `o` (ResourceManager).
#pragma once

#include "assets.h"
#include "gfx.h"

#include <cstdint>
#include <string>
#include <vector>

namespace c3d {

class ResourceManager {
public:
    static constexpr int kDefaultXorKey = 100;

    static ResourceManager& instance();

    // o.b(String) -> normalize resource path and append ".png" if no extension.
    static std::string normalizePath(const std::string& name);

    // o.a(int[]) -> unpack 4-ASCII-bytes-per-int string constants.
    static std::string decodePackedString(const uint32_t* words, size_t count);

    // o.a(byte[], int) & o.b(byte[], int) -> Net Lizard XOR obfuscation helpers.
    static void xorDecode100(std::vector<uint8_t>& data, int key = kDefaultXorKey);
    static void xorDecodeByte(std::vector<uint8_t>& data, int key);

    // o.b(String, int) / o.c(String) -> load raw resource bytes from dataDir.
    bool loadRawBytes(const std::string& name, std::vector<uint8_t>& out) const;
    int getResourceSize(const std::string& name) const;

    // o.a(String) -> load PNG image (supporting plain & Net Lizard XOR-wrapped PNGs).
    bool loadImage(const std::string& name, Image& out) const;

    // o.a(String, char) / o.e(String) -> load localized text as UTF-16 (handles Win-1251 & UTF-16LE).
    bool loadText(const std::string& name, std::u16string& out, char16_t replaceChar = u' ') const;

    // o.a(String, byte[]) / o.b(String, byte[]) -> RecordStore replacement in saveDir.
    // Returns true if existing save was loaded; false if defaults were written (new save).
    bool loadSaveRecord(const std::string& recordName, std::vector<uint8_t>& buffer) const;
    bool writeSaveRecord(const std::string& recordName, const std::vector<uint8_t>& buffer) const;

    // Persistent game config/progress buffer (o.a).
    std::vector<uint8_t> configBuffer;
    bool firstRun = false;

private:
    static std::string sanitizeRecordName(const std::string& recordName);
};

}  // namespace c3d
