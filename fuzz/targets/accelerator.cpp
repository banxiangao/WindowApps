#include "pch.h"
#include "AcceleratorHelper.h"
#include "fuzz_main.h"
void Setup() {}
std::string Target(const std::vector<std::wstring> &in) { ACCEL a = {}; a.key = in.at(0).at(0); a.fVirt = (BYTE)in.at(1).at(0); return Esc(BuildAcceleratorString(a)); }
