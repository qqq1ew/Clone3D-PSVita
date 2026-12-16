#include "loc.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

#ifdef __vita__
#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#endif

namespace c3d {
namespace loc {

namespace {

struct LangPack {
    std::string name;
    std::unordered_map<std::string, std::string> entries;
};

std::vector<LangPack> g_langs;
size_t g_curLang = 0;
bool g_inited = false;

void populateEnglish(std::unordered_map<std::string, std::string>& m) {
    m["NEW_GAME"]     = "NEW GAME";
    m["CONTINUE"]     = "CONTINUE";
    m["MULTIPLAYER"]  = "MULTIPLAYER";
    m["SETTINGS"]     = "SETTINGS";
    m["HELP"]         = "HELP";
    m["ABOUT"]        = "ABOUT";
    m["EXIT"]         = "EXIT";
    m["SOUND"]        = "SOUND";
    m["MUSIC"]        = "MUSIC";
    m["VIBRATION"]    = "VIBRATION";
    m["LANG"]         = "LANG";
    m["ON"]           = "ON";
    m["OFF"]          = "OFF";
    m["BACK"]         = "BACK";
    m["HOST"]         = "HOST";
    m["JOIN"]         = "JOIN";
    m["PING"]         = "PING";
    m["SERVER"]       = "SRV";
    m["ROOM"]         = "ROOM";
    m["PASS"]         = "PASS";
    m["RANDOM"]       = "RANDOM";
    m["NONE"]         = "NONE";
    m["RESUME"]       = "RESUME";
    m["RESTART"]      = "RESTART";
    m["MAIN_MENU"]    = "MAIN MENU";
    m["LOADING"]      = "LOADING...";
}

void populateRussian(std::unordered_map<std::string, std::string>& m) {
    m["NEW_GAME"]     = "НОВАЯ ИГРА";
    m["CONTINUE"]     = "ПРОДОЛЖИТЬ";
    m["MULTIPLAYER"]  = "МУЛЬТИПЛЕЕР";
    m["SETTINGS"]     = "НАСТРОЙКИ";
    m["HELP"]         = "ПОМОЩЬ";
    m["ABOUT"]        = "ОБ ИГРЕ";
    m["EXIT"]         = "ВЫХОД";
    m["SOUND"]        = "ЗВУК";
    m["MUSIC"]        = "МУЗЫКА";
    m["VIBRATION"]    = "ВИБРАЦИЯ";
    m["LANG"]         = "ЯЗЫК";
    m["ON"]           = "ВКЛ";
    m["OFF"]          = "ВЫКЛ";
    m["BACK"]         = "НАЗАД";
    m["HOST"]         = "СОЗДАТЬ";
    m["JOIN"]         = "ВОЙТИ";
    m["PING"]         = "ПИНГ";
    m["SERVER"]       = "СЕРВ";
    m["ROOM"]         = "КОМН";
    m["PASS"]         = "ПАР";
    m["RANDOM"]       = "СЛУЧ";
    m["NONE"]         = "НЕТ";
    m["RESUME"]       = "ПРОДОЛЖИТЬ";
    m["RESTART"]      = "ЗАНОВО";
    m["MAIN_MENU"]    = "ГЛАВНОЕ МЕНЮ";
    m["LOADING"]      = "ЗАГРУЗКА...";
}

std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

void loadTxtFile(const std::string& path, std::unordered_map<std::string, std::string>& out) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return;
    char lineBuf[512];
    bool firstLine = true;
    while (std::fgets(lineBuf, sizeof(lineBuf), f)) {
        std::string line(lineBuf);
        if (firstLine) {
            firstLine = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = trim(line.substr(0, eq));
        std::string v = trim(line.substr(eq + 1));
        if (!k.empty()) out[k] = v;
    }
    std::fclose(f);
}

}  // namespace

void init() {
    if (g_inited) return;
    g_inited = true;
    g_langs.clear();

    LangPack en;
    en.name = "EN";
    populateEnglish(en.entries);
    g_langs.push_back(std::move(en));

    LangPack ru;
    ru.name = "RU";
    populateRussian(ru.entries);
    g_langs.push_back(std::move(ru));

#ifdef __vita__
    sceIoMkdir("ux0:data/Clone3D/lang", 0777);
    SceUID dfd = sceIoDopen("ux0:data/Clone3D/lang");
    if (dfd >= 0) {
        SceIoDirent dir;
        std::memset(&dir, 0, sizeof(dir));
        while (sceIoDread(dfd, &dir) > 0) {
            std::string fn(dir.d_name);
            if (fn.size() > 4 && fn.substr(fn.size() - 4) == ".txt") {
                std::string stem = fn.substr(0, fn.size() - 4);
                for (char& ch : stem) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                LangPack mod;
                mod.name = stem;
                loadTxtFile("ux0:data/Clone3D/lang/" + fn, mod.entries);
                if (!mod.entries.empty()) {
                    g_langs.push_back(std::move(mod));
                }
            }
            std::memset(&dir, 0, sizeof(dir));
        }
        sceIoDclose(dfd);
    }
#endif
}

void cycleLanguage() {
    if (!g_inited) init();
    if (!g_langs.empty()) {
        g_curLang = (g_curLang + 1) % g_langs.size();
    }
}

std::string currentLanguageName() {
    if (!g_inited) init();
    if (g_langs.empty()) return "EN";
    return g_langs[g_curLang].name;
}

std::u16string utf8ToU16(const std::string& utf8) {
    std::u16string out;
    out.reserve(utf8.size());
    size_t i = 0;
    while (i < utf8.size()) {
        uint8_t c = static_cast<uint8_t>(utf8[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char16_t>(c));
            ++i;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < utf8.size()) {
            uint32_t cp = ((c & 0x1F) << 6) | (static_cast<uint8_t>(utf8[i + 1]) & 0x3F);
            out.push_back(static_cast<char16_t>(cp));
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < utf8.size()) {
            uint32_t cp = ((c & 0x0F) << 12) |
                          ((static_cast<uint8_t>(utf8[i + 1]) & 0x3F) << 6) |
                          (static_cast<uint8_t>(utf8[i + 2]) & 0x3F);
            out.push_back(static_cast<char16_t>(cp));
            i += 3;
        } else {
            ++i;
        }
    }
    return out;
}

std::string trUtf8(const char* key) {
    if (!g_inited) init();
    if (!key) return "";
    std::string k(key);
    if (!g_langs.empty()) {
        const auto& m = g_langs[g_curLang].entries;
        auto it = m.find(k);
        if (it != m.end()) return it->second;
        const auto& en = g_langs[0].entries;
        auto itEn = en.find(k);
        if (itEn != en.end()) return itEn->second;
    }
    return k;
}

std::u16string tr(const char* key) {
    return utf8ToU16(trUtf8(key));
}

}  // namespace loc
}  // namespace c3d
