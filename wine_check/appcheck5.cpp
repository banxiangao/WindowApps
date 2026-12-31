// Fifth set: differences found by fuzzing the split tests of DOSBox, sakura and TortoiseGit. Each line: id <TAB> answer. The C functions are taken from the system's DLLs.
#include <windows.h>
#include <shlwapi.h>
#include <cstdio>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>
#pragma comment(lib, "shlwapi")
using std::string; using std::wstring;
static void out(const string &id, const string &s) { printf("%s\t%s\n", id.c_str(), s.c_str()); fflush(stdout); }
static string show(const wstring &s) { string r; char b[12]; for (wchar_t c : s) { if (c < 32 || c > 126) sprintf_s(b, "<%04x>", c); else sprintf_s(b, "%c", c); r += b; } return r; }
static string bits(double d) { uint64_t u; memcpy(&u, &d, 8); char b[60]; sprintf_s(b, "%.9g [%016llx]", d, u); return b; }
static string N(long long v) { return std::to_string(v); }
static string squeeze(const wstring &s) { string r; for (size_t i = 0; i < s.size();) { size_t j = i; while (j < s.size() && s[j] == s[i]) j++; r += show(s.substr(i, 1)); if (j - i > 3) { r += "{" + N(j - i) + "}"; } else if (j - i > 1) { for (size_t k = 1; k < j - i; k++) r += show(s.substr(i, 1)); } i = j; } return r; }

static void numbers(const char *dll) {
    HMODULE m = LoadLibraryA(dll); if (!m) { out(dll, "missing"); return; }
    auto sd = (double (__cdecl *)(const char *, char **))GetProcAddress(m, "strtod"); auto wd = (double (__cdecl *)(const wchar_t *, wchar_t **))GetProcAddress(m, "wcstod"); auto sf = (float (__cdecl *)(const char *, char **))GetProcAddress(m, "strtof"); auto af = (double (__cdecl *)(const char *))GetProcAddress(m, "atof");
    const char *T[] = {"1", "-6d-6", "6d3", "6D3", "6d", "6d+", "6d-", "6e", "6e+", "6e3", "6E+3", "1.5d2x", ".d1", "d1", "0d0", "0x0", "0x0x0", "0x0=", "0x0$", "0x12=", "0x12 34", "0xffg", "0x1.8,2", "0x.8;", "0x1p2=", "0x1p=", "0x1p-=", "0x123456789abcdef012=", "-0x5,", "0x", "0x.", "0x.8", "0xg", "0x0.", "0x0p", "0x0p1", "0x1p", "0x1p-", "0x1p-1", "0x1.8p1", "0x1e3", "0x1d3", "0X1P1", "0x00000", "-0x0", "-0x", "+0x1", "inf", "INF", "infinity", "infinit", "-inf", "nan", "nan()", "nan(ind)", "nan(snan)", "nan(12)", "nan(", "nanx", "1#INF", "1.#INF", "1.#IND", "1.#QNAN", " \t\n1", "\v\f1", "+-1", "--1", "+", "-", ".", "-.", "1.", ".5", "1..2", "1,5", "1_0", "00001", "1e400", "-1e400", "1e-400", "4.9e-324", "2.4703282292062327e-324", "2.4703282292062328e-324", "1e99999999999", "1e-99999999999", "0e99999999999", "0.1", "9007199254740993", "179769313486231580793728971405303415079934132710037826936173778980444968292764750946649017977587207096330286416692887910946555547851940402630657488671505820681908902000708383676273854845817711531764475730270069855571366959622842914819860834936475292719074168444365510704342711559699508093042880", "0x1.fffffffffffff8p1023", "0x1.fffffffffffff7p1023", "0x1p-1075", "0x1.8p-1075", "0x123456789abcdef01", "0x1.00000000000008", "0x1.000000000000080000001"};
    for (const char *t : T) { string id = string(dll) + ".num." + (strlen(t) > 60 ? "long" : t), r; for (char &c : id) if (c < 32) c = '~';
        char *e = 0; if (sd) { errno = 0; double d = sd(t, &e); r += "strtod " + bits(d) + " +" + N(e - t); }
        if (sf) { float f = sf(t, &e); r += ", strtof " + bits(f) + " +" + N(e - t); }
        if (wd) { wstring w(t, t + strlen(t)); wchar_t *q = 0; double d = wd(w.c_str(), &q); r += ", wcstod " + bits(d) + " +" + N(q - w.c_str()); }
        if (af) r += ", atof " + bits(af(t)); out(id, r); }
}
typedef int (__cdecl *SA)(unsigned __int64, const char *, size_t, const char *, _locale_t, va_list);
static int sc(SA f, const char *b, const char *fmt, ...) { va_list a; va_start(a, fmt); int r = f(0, b, (size_t)-1, fmt, 0, a); va_end(a); return r; }
static void scans() {
    HMODULE m = LoadLibraryA("ucrtbase.dll"); auto f = (SA)GetProcAddress(m, "__stdio_common_vsscanf"); auto wd = (double (__cdecl *)(const wchar_t *, wchar_t **))GetProcAddress(m, "wcstod");
    for (const char *t : {"0x12=7", "0x12 7", "12=7", "0x1.8,7", "6d3=7", "0x0,0x5", "0x1p2=7", "1e2=7", "inf=7", "nan(ind)=7", "0x=7"}) { double a = -1, b = -1; char c = '?'; int r = sc(f, t, "%lf%c%lf", &a, &c, &b); out(string("scan.") + t, N(r) + " " + bits(a) + " '" + c + "' " + bits(b)); }
    for (const wchar_t *t : {L"0x1\x0130", L"0x1\xff11", L"0x\x0131", L"0x1\x0141g", L"1\xff12", L"\xff11", L"0\xff58" L"1", L"\x00a0" L"1", L"\x3000" L"1", L"\x2003" L"1"}) { wchar_t *q = 0; double d = wd(t, &q); out("wide." + show(t), bits(d) + " +" + N(q - t)); }
}
typedef int (__cdecl *VW)(unsigned __int64, wchar_t *, size_t, size_t, const wchar_t *, _locale_t, va_list);
typedef int (__cdecl *VA)(unsigned __int64, char *, size_t, size_t, const char *, _locale_t, va_list);
static int cw(VW f, wchar_t *b, size_t n, size_t c, const wchar_t *fmt, ...) { va_list a; va_start(a, fmt); int r = f(0x24, b, n, c, fmt, 0, a); va_end(a); return r; }
static int ca(VA f, char *b, size_t n, size_t c, const char *fmt, ...) { va_list a; va_start(a, fmt); int r = f(0x24, b, n, c, fmt, 0, a); va_end(a); return r; }
static void formats() {
    HMODULE m = LoadLibraryA("ucrtbase.dll"); auto w = (VW)GetProcAddress(m, "__stdio_common_vsnwprintf_s"); auto a = (VA)GetProcAddress(m, "__stdio_common_vsnprintf_s"); if (!w || !a) { out("printf", "missing"); return; }
    struct { const char *f; bool s; } F[] = {{"%s", 1}, {"%300s", 1}, {"%-300s", 1}, {"%.300s", 1}, {"%9999s", 1}, {"%C|x", 0}, {"%c|x", 0}, {"%lc|x", 0}, {"%hc|x", 0}, {"%5C|x", 0}, {"%-5C|x", 0}, {"%5c|x", 0}, {"%300C|x", 0}, {"%300c|x", 0}, {"%9999C|x", 0}, {"%d", 0}, {"%x|%X", 0}};
    unsigned V[] = {0x41, 0, 0x80, 0xd0, 0xff, 0x1d0, 0x3042, 0xd800, 0xffff, 0xe5d0};
    for (auto &f : F) for (size_t n : {260, 20, 3}) for (unsigned v : V) {
        if (f.s && v != 0x41) continue; string id = string("printf.") + f.f + ".size" + N((long long)n) + (f.s ? "" : "." + N(v)); wstring fw(f.f, f.f + strlen(f.f));
        std::vector<wchar_t> b(400, 0x7e); int r = f.s ? cw(w, b.data(), n, _TRUNCATE, fw.c_str(), L"abcdefghijklmnopqrstuvwxyz") : cw(w, b.data(), n, _TRUNCATE, fw.c_str(), v, v); wstring t(b.data(), wcsnlen(b.data(), n)); string z = "wide " + N(r) + " len " + N(t.size()) + " " + squeeze(t);
        std::vector<char> c(400, 0x7e); r = f.s ? ca(a, c.data(), n, _TRUNCATE, f.f, "abcdefghijklmnopqrstuvwxyz") : ca(a, c.data(), n, _TRUNCATE, f.f, v, v); string u(c.data(), strnlen(c.data(), n)); wstring uw; for (unsigned char k : u) uw += k; z += ", narrow " + N(r) + " len " + N(u.size()) + " " + squeeze(uw); out(id, z); }
}
static void find(const wstring &D) {
    CreateDirectoryW(D.c_str(), 0); wstring d = D + L"\\find"; CreateDirectoryW(d.c_str(), 0);
    for (const wchar_t *n : {L"a", L"a.txt", L"a.txt.b", L"a.b.c", L"ab", L"ab.txt", L"a.t", L"b.a.txt", L"a.txt}99999999999", L".a", L".a.b", L"a b.txt", L"a..b"}) { HANDLE h = CreateFileW((d + L"\\" + n).c_str(), GENERIC_WRITE, 7, 0, CREATE_ALWAYS, 0, 0); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    for (const wchar_t *p : {L"a.*.*", L"*.*.*", L"*.*.*.*", L"a.*", L"a*.*", L"a*.", L"*.", L"*.*.", L"a.*.", L"a.?.?", L"a.?", L"a.???", L"a.????", L"*.?", L"*.t?", L"*.t??", L"*.t*", L"*.txt.*", L"a.txt.*", L"a.txt.?", L"a.txt.", L"a.txt.*.*", L"?.*", L"?.*.*", L"??.*", L"a?.*", L"a.*b", L"a*.*b", L"a*.b", L"a.*?", L"a.*.b", L"*.b.*", L"*a.*", L"a..*", L"a.*..", L".*", L".*.*", L"*..*", L"a?", L"a??", L"a.*c", L"*.*b", L"*.*x*", L"ab.*", L"ab.*.*", L"ab.?", L"ab.*?", L"a.txt*", L"a.txt*.*", L"*b.*"}) {
        WIN32_FIND_DATAW f; std::vector<string> v; SetLastError(0); HANDLE h = FindFirstFileW((d + L"\\" + p).c_str(), &f); DWORD e = GetLastError(); if (h != INVALID_HANDLE_VALUE) { do if (wcscmp(f.cFileName, L".") && wcscmp(f.cFileName, L"..")) v.push_back(show(f.cFileName)); else v.push_back(f.cFileName[1] ? "<dotdot>" : "<dot>"); while (FindNextFileW(h, &f)); FindClose(h); }
        std::sort(v.begin(), v.end()); string s; for (auto &x : v) s += (s.empty() ? "" : " | ") + x; out("find." + show(p), h == INVALID_HANDLE_VALUE ? "error " + N(e) : s); }
}
static void paths() {
    const wchar_t *P[] = {L":rroraaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", L"C:\\abcdefgh\\ijklmnop\\qrstuv.txt", L"abcdefghijklmnopqrstuvwxyz", L"\\abcdefghijklmnopqrstuvwxyz", L"C:abcdefghijklmnopqrstuvwxyz", L"a:bcdefghijklmnopqrstuvwxyz", L"abcdefgh:ijklmnopqrstuvwxyz", L"http://abc/def/ghijklmnopqrst", L"a/b/cdefghijklmnopqrstuvwxyz", L"C:\\a\\bcdefghijklmnopqrstuvwxyz", L"\\\\srv\\share\\dir\\filename.txt", L"dir\\filename_long_name.txt", L"C:\\abcdefghijklmnop\\", L"::abcdefghijklmnopqrstuv", L"abc\\", L"", L"abc"};
    for (auto p : P) for (UINT n : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 12u, 16u, 20u}) { wchar_t b[300]; for (auto &c : b) c = L'~'; b[299] = 0; BOOL r = PathCompactPathExW(b, p, n, 0); wstring s = n ? wstring(b, wcsnlen(b, n)) : L""; out("compact." + show(p) + "." + N(n), N(r) + " " + show(s) + (n && s.size() == n ? " (no end)" : "")); }
    const wchar_t *R[] = {L"C:\\a", L"c:", L"1:\\a", L"\x7f:\\a", L"\x81:\\a", L"\xe9:\\a", L"[:\\a", L"@:\\", L"`:\\", L"{:\\", L"z:\\", L"\xff43:\\a", L"\x130:\\a", L" :\\a", L"::\\a"};
    for (auto p : R) { wstring same = wstring(p) + L"\\b"; wchar_t root[300]; wcscpy_s(root, p); BOOL sr = PathStripToRootW(root); wchar_t can[300] = L"?"; wstring c = wstring(p) + L"\\x\\..\\y"; BOOL cr = PathCanonicalizeW(can, c.c_str());
        out("drive." + show(p), "relative " + N(PathIsRelativeW(p)) + " root " + N(PathIsRootW(p)) + " number " + N(PathGetDriveNumberW(p)) + " sameroot " + N(PathIsSameRootW(p, same.c_str())) + " strip " + N(sr) + " " + show(root) + " canon " + N(cr) + " " + show(can) + " skip " + N(PathSkipRootW(p) ? PathSkipRootW(p) - p : -1) + " filespec " + N(PathIsFileSpecW(p)) + " unc " + N(PathIsUNCW(p))); }
    for (auto p : {L"\\\\.\\Path1", L"\\\\.\\C:\\a", L"\\\\.\\a\\..\\b", L"C:\\a\\..:b", L"C:\\a\\..: b\\c", L"C:\\a\\.:b", L"C:\\a\\..b", L"C:\\a\\...", L"C:\\a\\.. \\b", L"C:\\a\\. \\b", L"\\\\?\\a", L"\\.\\a", L".\\a", L"\\\\srv\\.\\a", L"\\\\srv\\share\\.\\a"}) { wchar_t can[300] = L"?"; BOOL r = PathCanonicalizeW(can, p); out("canon." + show(p), N(r) + " " + show(can)); }
}
int main(int argc, char **argv) { string a = argc > 1 ? argv[1] : "C:\\appcheck5"; numbers("ucrtbase.dll"); numbers("msvcrt.dll"); scans(); formats(); find(wstring(a.begin(), a.end())); paths(); }
