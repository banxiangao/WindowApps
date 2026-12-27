#include "pch.h"
#include "wm_common.h"
void Setup() {}
std::string Target(const std::vector<std::wstring> &in)     // operation, text
{
    const String &s = in.at(1);
    switch (in.at(0).at(0))
    {
    case L'C': return Esc(ucr::normalizeString(s, ucr::NormC));
    case L'D': return Esc(ucr::normalizeString(s, ucr::NormD));
    case L'c': return Esc(ucr::normalizeString(s, ucr::NormKC));
    case L'd': return Esc(ucr::normalizeString(s, ucr::NormKD));
    case L'U': return Esc(ucr::toUpper(s));
    case L'L': return Esc(ucr::toLower(s));
    case L'h': return Esc(ucr::toHalfWidth(s));
    case L'f': return Esc(ucr::toFullWidth(s));
    case L'K': return Esc(ucr::toKatakana(s));
    case L'H': return Esc(ucr::toHiragana(s));
    case L'S': return Esc(ucr::toSimplifiedChinese(s));
    default: return Esc(ucr::toTraditionalChinese(s));
    }
}
