#include "pch.h"
#include "../Helper/StringHelper.h"
#include "fuzz_main.h"
void Setup() {}
std::string Target(const std::vector<std::wstring> &in) { return Num(CheckWildcardMatch(in.at(0).c_str(), in.at(1).c_str(), in.at(2) == L"1")); }
