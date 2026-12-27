#pragma once
#include "UnicodeString.h"
#include "unicoder.h"
#include "wm_trace.h"
#include "fuzz_main.h"
inline std::string Bytes(const std::wstring &s) { std::string r; for (wchar_t c : s) r += (char)c; return r; }      // a field that holds bytes: one unit per byte
inline void FixedPlace()        // same current directory and environment on both systems
{
    std::vector<std::wstring> names;
    wchar_t *e = GetEnvironmentStringsW();
    for (wchar_t *p = e; *p; p += wcslen(p) + 1) { std::wstring s = p; size_t q = s.find(L'=', 1); if (q != s.npos) names.push_back(s.substr(0, q)); }
    FreeEnvironmentStringsW(e);
    for (auto &n : names) if (_wcsicmp(n.c_str(), L"SystemRoot") && _wcsicmp(n.c_str(), L"TEMP") && _wcsicmp(n.c_str(), L"TMP") && n.compare(0, 4, L"WINE")) SetEnvironmentVariableW(n.c_str(), nullptr);
    CreateDirectoryW(L"C:\\fz", nullptr); SetCurrentDirectoryW(L"C:\\fz");
}
inline void Save(const wchar_t *p, const std::string &s) { HANDLE h = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n; WriteFile(h, s.data(), (DWORD)s.size(), &n, nullptr); CloseHandle(h); }
