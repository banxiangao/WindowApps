// Included after the #include lines of the WinMerge files: notes the Win32 calls of the code under test (adds to fuzz/targets/fuzz_trace.h).
#pragma once
#include "fuzz_trace.h"
#include <winver.h>
#include <cstring>
inline std::string EscA(const char *s, size_t n) { std::string r = "\""; char b[8]; for (size_t i = 0; i < n; i++) { unsigned char c = s[i]; if (c >= 32 && c < 127 && c != '"' && c != '\\') r += (char)c; else { sprintf_s(b, "\\x%02x", c); r += b; } } return r + "\""; }
inline std::string FileText(const wchar_t *p)
{
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "(no file)";
    std::string s; char b[4096]; DWORD n = 0;
    while (ReadFile(h, b, sizeof b, &n, nullptr) && n) s.append(b, n);
    CloseHandle(h);
    return EscA(s.data(), s.size());
}
inline DWORD T_GetFullPathNameW(LPCWSTR s, DWORD n, LPWSTR d, LPWSTR *f)
{ DWORD r = GetFullPathNameW(s, n, d, f); Note("GetFullPathNameW", Esc(s), Num(r) + (r && r < n ? " " + Esc(d) + " file " + (f && *f ? Num(*f - d) : "none") : "")); return r; }
inline LPWSTR T_PathFindExtensionW(LPCWSTR s) { LPWSTR r = PathFindExtensionW(s); Note("PathFindExtensionW", Esc(s), Num(r - s)); return r; }
inline BOOL T_UrlIsW(LPCWSTR s, URLIS t) { BOOL r = UrlIsW(s, t); Note("UrlIsW", Esc(s) + "," + Num(t), Num(!!r)); return r; }
inline UINT T_PathGetCharTypeW(WCHAR c) { UINT r = PathGetCharTypeW(c); Note("PathGetCharTypeW", Hex(c), Hex(r)); return r; }
inline BOOL T_IsValidCodePage(UINT c) { BOOL r = IsValidCodePage(c); Note("IsValidCodePage", Num(c), Num(!!r)); return r; }
inline int T_MultiByteToWideChar(UINT c, DWORD f, LPCSTR s, int n, LPWSTR d, int m)
{ SetLastError(0); int r = MultiByteToWideChar(c, f, s, n, d, m); DWORD e = GetLastError(); Note("MultiByteToWideChar", Num(c) + "," + Hex(f) + "," + EscA(s, n < 0 ? strlen(s) + 1 : n) + "," + Num(m), Num(r) + (r ? (m ? " " + Esc(d, r) : "") : " error " + Num(e))); SetLastError(e); return r; }
inline int T_WideCharToMultiByte(UINT c, DWORD f, LPCWSTR s, int n, LPSTR d, int m, LPCSTR q, LPBOOL u)
{ SetLastError(0); int r = WideCharToMultiByte(c, f, s, n, d, m, q, u); DWORD e = GetLastError(); Note("WideCharToMultiByte", Num(c) + "," + Hex(f) + "," + Esc(s, n < 0 ? wcslen(s) + 1 : n) + "," + Num(m) + "," + (q ? EscA(q, strlen(q)) : "null"), Num(r) + (r ? (m ? " " + EscA(d, r) : "") : " error " + Num(e)) + (u ? " default used " + Num(!!*u) : "")); SetLastError(e); return r; }
inline BOOL T_GetStringTypeW(DWORD t, LPCWSTR s, int n, LPWORD o) { BOOL r = GetStringTypeW(t, s, n, o); Note("GetStringTypeW", Num(t) + "," + Esc(s, n), Num(!!r) + (n == 1 ? " " + Hex(*o) : "")); return r; }
inline BOOL T_WritePrivateProfileStringW(LPCWSTR s, LPCWSTR k, LPCWSTR v, LPCWSTR f)
{ BOOL r = WritePrivateProfileStringW(s, k, v, f); DWORD e = GetLastError(); Note("WritePrivateProfileStringW", Esc(s) + "," + Esc(k) + "," + Esc(v), Num(!!r) + " file " + FileText(f)); SetLastError(e); return r; }
inline const BYTE *g_block; inline DWORD g_block_size;
inline DWORD T_GetFileVersionInfoSizeW(LPCWSTR f, LPDWORD h) { DWORD r = GetFileVersionInfoSizeW(f, h); Note("GetFileVersionInfoSizeW", "", r ? "found" : "0"); return r; }        // the size itself differs by design
inline BOOL T_GetFileVersionInfoW(LPCWSTR f, DWORD h, DWORD n, LPVOID d) { memset(d, 0, n); BOOL r = GetFileVersionInfoW(f, h, n, d); g_block = (const BYTE *)d; g_block_size = n; Note("GetFileVersionInfoW", "", Num(!!r)); return r; }
inline BOOL T_VerQueryValueW(LPCVOID b, LPCWSTR s, LPVOID *p, PUINT n)
{
    BOOL r = VerQueryValueW(b, s, p, n);
    std::string v = Num(!!r);
    if (r) { size_t o = (const BYTE *)*p - (const BYTE *)b; bool in = o < g_block_size; v += " length " + Num(*n) + (in ? " at " + Num(o) : " outside the block"); }
    Note("VerQueryValueW", Esc(s), v); return r;
}
typedef int (WINAPI *FnNormalize)(int, LPCWSTR, int, LPWSTR, int);
typedef int (WINAPI *FnMap)(LPCWSTR, DWORD, LPCWSTR, int, LPWSTR, int, LPNLSVERSIONINFO, LPVOID, LPARAM);
inline FnNormalize g_normalize; inline FnMap g_map;
inline int WINAPI T_NormalizeString(int f, LPCWSTR s, int n, LPWSTR d, int m)
{ SetLastError(0); int r = g_normalize(f, s, n, d, m); DWORD e = GetLastError(); if (m) Note("NormalizeString", Num(f) + "," + Esc(s, n), r > 0 ? Num(r) + " " + Esc(d, r) : "fails " + Num(e)); else if (r <= 0) Note("NormalizeString", Num(f) + "," + Esc(s, n) + ",size", "fails " + Num(e)); return r; }
inline int WINAPI T_LCMapStringEx(LPCWSTR l, DWORD f, LPCWSTR s, int n, LPWSTR d, int m, LPNLSVERSIONINFO v, LPVOID x, LPARAM y)
{ int r = g_map(l, f, s, n, d, m, v, x, y); Note("LCMapStringEx", Hex(f) + "," + Esc(s, n) + (m ? "" : ",size"), Num(r) + (r > 0 && m ? " " + Esc(d, r) : "")); return r; }
inline FARPROC T_GetProcAddress(HMODULE h, LPCSTR n)
{
    FARPROC p = GetProcAddress(h, n);
    if (p && !strcmp(n, "NormalizeString")) { g_normalize = (FnNormalize)p; return (FARPROC)T_NormalizeString; }
    if (p && !strcmp(n, "LCMapStringEx")) { g_map = (FnMap)p; return (FARPROC)T_LCMapStringEx; }
    return p;
}
#define GetFullPathNameW T_GetFullPathNameW
#define PathFindExtensionW T_PathFindExtensionW
#define UrlIsW T_UrlIsW
#define PathGetCharTypeW T_PathGetCharTypeW
#define IsValidCodePage T_IsValidCodePage
#define MultiByteToWideChar T_MultiByteToWideChar
#define WideCharToMultiByte T_WideCharToMultiByte
#define GetStringTypeW T_GetStringTypeW
#define WritePrivateProfileStringW T_WritePrivateProfileStringW
#define GetFileVersionInfoSizeW T_GetFileVersionInfoSizeW
#define GetFileVersionInfoW T_GetFileVersionInfoW
#define VerQueryValueW T_VerQueryValueW
#define GetProcAddress T_GetProcAddress
