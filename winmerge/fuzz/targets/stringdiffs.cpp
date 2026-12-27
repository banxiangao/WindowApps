#include "pch.h"
#include "stringdiffs.h"
#include "wm_common.h"
void Setup() { strdiff::Init(); }
std::string Target(const std::vector<std::wstring> &in)     // text, text, options
{
    unsigned o = in.at(2).at(0); bool cs = o & 1, num = o & 2; int brk = (o >> 2) & 1, ws = (o >> 3) % 3, eol = (o >> 5) % 3;
    std::string r = "compare " + Num(strdiff::Compare(in[0], in[1], cs, (strdiff::EolCompareMode)eol, ws, num));
    for (auto &d : strdiff::ComputeWordDiffs(in[0], in[1], cs, (strdiff::EolCompareMode)eol, ws, num, brk, false)) r += "; " + Num(d.begin[0]) + "-" + Num(d.end[0]) + "," + Num(d.begin[1]) + "-" + Num(d.end[1]);
    return r;
}
