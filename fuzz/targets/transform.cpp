#include "pch.h"
#include "../Helper/ShellHelper.h"
#include "fuzz_main.h"
void Setup()
{
    // the same environment on both systems
    std::vector<std::wstring> names;
    wchar_t *e = GetEnvironmentStringsW();
    for (wchar_t *p = e; *p; p += wcslen(p) + 1) { std::wstring s = p; size_t q = s.find(L'=', 1); if (q != s.npos) names.push_back(s.substr(0, q)); }
    FreeEnvironmentStringsW(e);
    for (auto &n : names) SetEnvironmentVariableW(n.c_str(), nullptr);
    const wchar_t *v[][2] = { { L"CustomDir", L"h:\\folder\\" }, { L"CustomVar", L"    d:\\    " }, { L"CustomFileName", L"custom_file_name.txt" }, { L"FilePath", L"file:///c:/path/to/file" }, { L"ShellFolderPath", L"shell:public" }, { L"a", L"%CustomDir%" } };
    for (auto &x : v) SetEnvironmentVariableW(x[0], x[1]);
}
std::string Target(const std::vector<std::wstring> &in)
{
    auto r = TransformUserEnteredPathToAbsolutePathAndNormalize(in.at(0), in.at(1), in.at(2) == L"1" ? EnvVarsExpansion::Expand : EnvVarsExpansion::DontExpand);
    return r ? Esc(*r) : "none";
}
