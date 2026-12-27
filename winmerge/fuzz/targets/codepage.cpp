#include "pch.h"
#include "wm_common.h"
void Setup() { ucr::setDefaultCodepage(1252); }
std::string Target(const std::vector<std::wstring> &in)     // from code page, to code page, bytes
{
    int from = _wtoi(in.at(0).c_str()), to = _wtoi(in.at(1).c_str()); std::string s = Bytes(in.at(2));
    String t; bool lossy = false, ok = ucr::maketstring(t, s.data(), s.size(), from, &lossy);
    std::string r = Num(ok) + Num(lossy) + " " + Esc(t);
    ucr::buffer b(16);
    bool bad = ucr::convert(ucr::NONE, from, (const unsigned char *)s.data(), s.size(), ucr::NONE, to, &b);
    r += "; converted " + Num(bad) + " " + EscA((const char *)b.ptr, b.size);
    if (s.size() == 1) r += "; char " + Hex(ucr::byteToUnicode((unsigned char)s[0], from));
    return r;
}
