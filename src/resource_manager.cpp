// resource_manager.cpp - Port of Net Lizard class `o` (ResourceManager).
#include "resource_manager.h"

#include <cstdio>

namespace c3d {

ResourceManager& ResourceManager::instance() {
    static ResourceManager inst;
    return inst;
}

std::string ResourceManager::normalizePath(const std::string& name) {
    std::string s = name;
    while (!s.empty() && s.front() == '/') {
        s.erase(s.begin());
    }
    bool hasDot = false;
    for (char ch : s) {
        if (ch == '.') {
            hasDot = true;
            break;
        }
    }
    if (!hasDot) {
        s += ".png";
    }
    return s;
}

std::string ResourceManager::decodePackedString(const uint32_t* words, size_t count) {
    std::string out;
    if (!words) return out;
    for (size_t i = 0; i < count; ++i) {
        uint32_t w = words[i];
        uint8_t b0 = static_cast<uint8_t>((w >> 24) & 0xFFu);
        if (b0 == 0) break;
        out.push_back(static_cast<char>(b0));
        uint8_t b1 = static_cast<uint8_t>((w >> 16) & 0xFFu);
        if (b1 == 0) break;
        out.push_back(static_cast<char>(b1));
        uint8_t b2 = static_cast<uint8_t>((w >> 8) & 0xFFu);
        if (b2 == 0) break;
        out.push_back(static_cast<char>(b2));
        uint8_t b3 = static_cast<uint8_t>(w & 0xFFu);
        if (b3 == 0) break;
        out.push_back(static_cast<char>(b3));
    }
    return out;
}

void ResourceManager::xorDecode100(std::vector<uint8_t>& data, int key) {
    for (size_t i = 0; i < data.size(); ++i) {
        data[i] ^= static_cast<uint8_t>(key & 0xFF);
        if (++key > 255) key = 0;
    }
}

void ResourceManager::xorDecodeByte(std::vector<uint8_t>& data, int key) {
    uint8_t k = static_cast<uint8_t>(key & 0xFF);
    for (size_t i = 0; i < data.size(); ++i) {
        data[i] ^= k;
        k = static_cast<uint8_t>(k + 1);
    }
}

bool ResourceManager::loadRawBytes(const std::string& name, std::vector<uint8_t>& out) const {
    return loadDataAsset(normalizePath(name), out);
}

int ResourceManager::getResourceSize(const std::string& name) const {
    std::vector<uint8_t> tmp;
    if (!loadRawBytes(name, tmp)) return -1;
    return static_cast<int>(tmp.size());
}

bool ResourceManager::loadImage(const std::string& name, Image& out) const {
    std::vector<uint8_t> data;
    if (!loadRawBytes(name, data) || data.empty()) return false;

    // 1. Try plain PNG
    if (decodeImageMemory(data.data(), data.size(), out)) return true;

    // 2. Try XOR key = 100
    xorDecode100(data, kDefaultXorKey);
    if (decodeImageMemory(data.data(), data.size(), out)) return true;

    // 3. Revert XOR 100, then apply byte XOR from data[2] - 3 and skip 3-byte header
    if (data.size() > 3) {
        xorDecode100(data, kDefaultXorKey);
        int key = static_cast<int>(static_cast<int8_t>(data[2])) - 3;
        xorDecodeByte(data, key);
        if (decodeImageMemory(data.data() + 3, data.size() - 3, out)) return true;
    }
    return false;
}

bool ResourceManager::loadText(const std::string& name, std::u16string& out, char16_t replaceChar) const {
    std::vector<uint8_t> data;
    if (!loadRawBytes(name, data) || data.empty()) return false;

    if (data.size() > 1 &&
        ((data[0] == 59 && data[1] == 67) || (data[0] == 0x9B && data[1] == 0x9B))) {
        xorDecode100(data, kDefaultXorKey);
    }

    // UTF-16LE with BOM (0xFF, 0xFE)
    if (data.size() >= 2 && data[0] == 0xFF && data[1] == 0xFE) {
        out.clear();
        for (size_t i = 2; i + 1 < data.size(); i += 2) {
            char16_t ch = static_cast<char16_t>(data[i] | (static_cast<uint16_t>(data[i + 1]) << 8));
            if (ch == 0) break;
            out.push_back(ch);
        }
        if (out.size() >= 2 && out[0] == u'_' && out[1] == u'&') {
            out.erase(0, 2);
        }
        return true;
    }

    size_t start = (data[0] == 95) ? 2 : 0;
    if (start > data.size()) start = data.size();

    out.clear();
    for (size_t i = start; i < data.size(); ++i) {
        uint8_t b = data[i];
        if (b == 0) break;
        char16_t ch = static_cast<char16_t>(b);
        if (static_cast<char16_t>(b) == replaceChar || b < 10) {
            ch = u' ';
        } else if (b >= 192) {
            ch = static_cast<char16_t>(b + 848);  // Windows-1251 -> Cyrillic Unicode
        }
        out.push_back(ch);
    }
    return true;
}

std::string ResourceManager::sanitizeRecordName(const std::string& recordName) {
    std::string out;
    out.reserve(recordName.size());
    for (char c : recordName) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_' || c == '-') {
            out.push_back(c);
        } else {
            out.push_back('_');
        }
    }
    if (out.empty()) out = "save";
    return out;
}

bool ResourceManager::loadSaveRecord(const std::string& recordName, std::vector<uint8_t>& buffer) const {
    if (AssetPaths::saveDir.empty()) return false;
    std::string path = AssetPaths::saveDir + "/" + sanitizeRecordName(recordName) + ".sav";
    std::vector<uint8_t> loaded;
    if (loadFileBytes(path, loaded) && !loaded.empty()) {
        size_t copyLen = (loaded.size() < buffer.size()) ? loaded.size() : buffer.size();
        for (size_t i = 0; i < copyLen; ++i) {
            buffer[i] = loaded[i];
        }
        return true;
    }
    writeFileBytes(path, buffer.data(), buffer.size());
    return false;
}

bool ResourceManager::writeSaveRecord(const std::string& recordName, const std::vector<uint8_t>& buffer) const {
    if (AssetPaths::saveDir.empty()) return false;
    std::string path = AssetPaths::saveDir + "/" + sanitizeRecordName(recordName) + ".sav";
    return writeFileBytes(path, buffer.data(), buffer.size());
}

}  // namespace c3d
