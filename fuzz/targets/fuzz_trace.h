// Included after the #include lines of the slice: every Win32 call of the sliced code goes through a wrapper that notes arguments and result.
#pragma once
#include <windows.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <string>
inline std::string g_trace;
inline std::string Esc(const wchar_t *s, size_t n)
{
    std::string r = "\"";
    char b[8];
    for (size_t i = 0; i < n; i++)
        if (s[i] >= 32 && s[i] < 127 && s[i] != '"' && s[i] != '\\') r += (char)s[i];
        else { sprintf_s(b, "\\u%04x", (unsigned)s[i]); r += b; }
    return r + "\"";
}
inline std::string Esc(const std::wstring &s) { return Esc(s.c_str(), s.size()); }
inline std::string Esc(const wchar_t *s) { return s ? Esc(s, wcslen(s)) : "null"; }
inline std::string Num(long long v) { return std::to_string(v); }
inline std::string Hex(unsigned long v) { char b[16]; sprintf_s(b, "0x%lx", v); return b; }
inline void Note(const char *f, const std::string &args, const std::string &result) { g_trace += std::string("\t") + f + "(" + args + ") = " + result; }

inline DWORD T_ExpandEnvironmentStringsW(LPCWSTR s, LPWSTR d, DWORD n)
{ DWORD r = ExpandEnvironmentStringsW(s, d, n); Note("ExpandEnvironmentStringsW", Esc(s) + "," + Num(n), Num(r) + (d && r && r <= n ? " " + Esc(d) : "")); return r; }
inline HRESULT T_ParseURLW(LPCWSTR s, PARSEDURLW *p)
{ HRESULT r = ParseURLW(s, p); Note("ParseURLW", Esc(s), Hex(r) + (SUCCEEDED(r) ? " scheme " + Num(p->nScheme) + " protocol " + Esc(p->pszProtocol, p->cchProtocol) + " suffix " + Esc(p->pszSuffix, p->cchSuffix) : "")); return r; }
inline BOOL T_PathIsRelativeW(LPCWSTR s) { BOOL r = PathIsRelativeW(s); Note("PathIsRelativeW", Esc(s), Num(!!r)); return r; }
inline HRESULT T_PathCreateFromUrlW(LPCWSTR u, LPWSTR d, DWORD *n, DWORD f)
{ HRESULT r = PathCreateFromUrlW(u, d, n, f); Note("PathCreateFromUrlW", Esc(u), Hex(r) + (SUCCEEDED(r) ? " " + Esc(d) + " " + Num(*n) : "")); return r; }
inline BOOL T_PathStripToRootW(LPWSTR s) { std::string a = Esc(s); BOOL r = PathStripToRootW(s); Note("PathStripToRootW", a, Num(!!r) + " " + Esc(s)); return r; }
inline BOOL T_PathAppendW(LPWSTR s, LPCWSTR m) { std::string a = Esc(s) + "," + Esc(m); BOOL r = PathAppendW(s, m); Note("PathAppendW", a, Num(!!r) + (r ? " " + Esc(s) : "")); return r; }
inline BOOL T_PathCanonicalizeW(LPWSTR d, LPCWSTR s) { BOOL r = PathCanonicalizeW(d, s); Note("PathCanonicalizeW", Esc(s), Num(!!r) + (r ? " " + Esc(d) : "")); return r; }
inline void T_PathRemoveBlanksW(LPWSTR s) { std::string a = Esc(s); PathRemoveBlanksW(s); Note("PathRemoveBlanksW", a, Esc(s)); }
inline int T_LCMapStringW(LCID l, DWORD f, LPCWSTR s, int n, LPWSTR d, int m)
{ int r = LCMapStringW(l, f, s, n, d, m); if (n > 0) Note("LCMapStringW", Hex(f) + "," + Esc(s, n), Num(r) + (r > 0 && m ? " " + Esc(d, r) : "")); return r; }
inline HRESULT T_SHParseDisplayName(PCWSTR s, IBindCtx *b, PIDLIST_ABSOLUTE *p, SFGAOF i, SFGAOF *o)
{ HRESULT r = SHParseDisplayName(s, b, p, i, o); Note("SHParseDisplayName", Esc(s), Hex(r)); return r; }
inline HRESULT T_SHBindToParent(PCIDLIST_ABSOLUTE p, REFIID i, void **v, PCUITEMID_CHILD *c)
{ HRESULT r = SHBindToParent(p, i, v, c); int n = 0; for (auto q = (PCUIDLIST_RELATIVE)p; q && q->mkid.cb; q = ILNext(q)) n++; Note("SHBindToParent", Num(n) + " items", Hex(r)); return r; }
inline HRESULT T_StrRetToStrW(STRRET *s, PCUITEMID_CHILD p, LPWSTR *o) { HRESULT r = StrRetToStrW(s, p, o); Note("StrRetToStrW", "", Hex(r) + (SUCCEEDED(r) ? " " + Esc(*o) : "")); return r; }
inline UINT T_MapVirtualKeyW(UINT k, UINT t) { UINT r = MapVirtualKeyW(k, t); Note("MapVirtualKeyW", Hex(k) + "," + Num(t), Hex(r)); return r; }
inline int T_GetKeyNameTextW(LONG l, LPWSTR s, int n) { int r = GetKeyNameTextW(l, s, n); Note("GetKeyNameTextW", Hex(l), Num(r) + (r ? " " + Esc(s) : "")); return r; }
#define ExpandEnvironmentStringsW T_ExpandEnvironmentStringsW
#define ParseURLW T_ParseURLW
#define PathIsRelativeW T_PathIsRelativeW
#define PathCreateFromUrlW T_PathCreateFromUrlW
#define PathStripToRootW T_PathStripToRootW
#define PathAppendW T_PathAppendW
#define PathCanonicalizeW T_PathCanonicalizeW
#define PathRemoveBlanksW T_PathRemoveBlanksW
#define LCMapStringW T_LCMapStringW
#define SHParseDisplayName T_SHParseDisplayName
#define SHBindToParent T_SHBindToParent
#define StrRetToStrW T_StrRetToStrW
#define MapVirtualKeyW T_MapVirtualKeyW
#define GetKeyNameTextW T_GetKeyNameTextW
