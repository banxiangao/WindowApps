#include "pch.h"
#include "../Helper/ShellHelper.h"
#include "../Helper/Pidl.h"
#include "../Helper/PidlHelper.h"
#include "fuzz_main.h"
void Setup() { (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); }
std::string Target(const std::vector<std::wstring> &in)
{
    PidlAbsolute pidl;
    HRESULT hr = CreateSimplePidl(in.at(0), pidl, nullptr, in.at(1) == L"1" ? ShellItemType::Folder : ShellItemType::File, ShellItemExtraAttributes::None);
    if (FAILED(hr)) return "create " + Hex(hr);
    std::string s;
    for (DWORD f : { (DWORD)SHGDN_FORPARSING, (DWORD)(SHGDN_INFOLDER | SHGDN_FORPARSING) })
    {
        std::wstring n;
        hr = GetDisplayName(pidl.Raw(), f, n);
        s += (s.empty() ? "" : " ") + (FAILED(hr) ? Hex(hr) : Esc(n));
    }
    return s;
}
