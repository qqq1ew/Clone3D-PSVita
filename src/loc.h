#pragma once

#include <string>

namespace c3d {
namespace loc {

void init();
void cycleLanguage();
std::string currentLanguageName();
std::u16string utf8ToU16(const std::string& utf8);
std::u16string tr(const char* key);
std::string trUtf8(const char* key);

}  // namespace loc
}  // namespace c3d
