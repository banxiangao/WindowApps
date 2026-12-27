#include "pch.h"
#include "codepage_detect.h"
#include "wm_common.h"
void Setup() { ucr::setDefaultCodepage(1252); }
std::string Target(const std::vector<std::wstring> &in)     // extension, bytes; the buffer has exactly the size of the data, so that reading past it is found
{
    std::string s = Bytes(in.at(1)); std::unique_ptr<char[]> b(new char[s.size()]); memcpy(b.get(), s.data(), s.size());
    FileTextEncoding e = codepage_detect::Guess(in.at(0), b.get(), s.size(), 1);
    return Num(e.m_unicoding) + " " + Num(e.m_codepage) + " " + Num(e.m_bom);
}
