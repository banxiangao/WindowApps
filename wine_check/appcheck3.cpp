// Third set: differences found by fuzzing the split tests. Each line: id <TAB> answer.
#include <windows.h>
#include <winternl.h>
#pragma comment(lib, "ntdll")
#include <io.h>
#include <cstdio>
#include <cstdarg>
#include <algorithm>
#include <string>
#include <vector>
using std::wstring; using std::string;
static wstring D, N; static FILE *O;   // D: directory, N: the same with \\?\ in front
static void out(const string &id, const char *f, ...) { va_list a; va_start(a, f); fprintf(O, "%s\t", id.c_str()); vfprintf(O, f, a); fprintf(O, "\n"); fflush(O); va_end(a); }
static string show(const wstring &s) { string r; for (wchar_t c : s) { char b[12]; if (c < 32 || c > 126) sprintf_s(b, "<%04x>", c); else sprintf_s(b, "%c", c); r += b; } return r; }
#define E(call) (SetLastError(0), (call) ? string("ok") : std::to_string(GetLastError()))
static bool mk(const wstring &p) { HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 7, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; CloseHandle(h); return true; }
static string cr(const wstring &p, DWORD disp) { SetLastError(0); HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, 7, 0, disp, 0, 0); DWORD e = GetLastError(); if (h == INVALID_HANDLE_VALUE) return std::to_string(e); CloseHandle(h); if (disp != OPEN_EXISTING) DeleteFileW(p.c_str()); return "ok"; }
static std::vector<wstring> ls(const wstring &dir) { std::vector<wstring> v; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do v.push_back(f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); } std::sort(v.begin(), v.end()); return v; }
static void clean(const wstring &dir) { for (auto &x : ls(dir)) if (x != L"." && x != L"..") { DeleteFileW((dir + L"\\" + x).c_str()); RemoveDirectoryW((dir + L"\\" + x).c_str()); } }

static void locks() {
    wstring p = D + L"\\lock.bin"; mk(p); HANDLE a = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 7, 0, OPEN_EXISTING, 0, 0), b = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 7, 0, OPEN_EXISTING, 0, 0); std::vector<char> d(300, 'x'); DWORD n; WriteFile(a, d.data(), 300, &n, 0);
    auto lk = [](HANDLE h, ULONGLONG o, ULONGLONG l, bool ex) { OVERLAPPED v = {}; v.Offset = (DWORD)o; v.OffsetHigh = o >> 32; return E(LockFileEx(h, LOCKFILE_FAIL_IMMEDIATELY | (ex ? LOCKFILE_EXCLUSIVE_LOCK : 0), 0, (DWORD)l, l >> 32, &v)); };
    auto ul = [](HANDLE h, ULONGLONG o, ULONGLONG l) { OVERLAPPED v = {}; v.Offset = (DWORD)o; v.OffsetHigh = o >> 32; return E(UnlockFileEx(h, 0, (DWORD)l, l >> 32, &v)); };
    struct { ULONGLONG o, l; } first[] = {{0, 0}, {1, 0}, {100, 0}, {0, 1}, {0, ~0ull}, {1, ~0ull}, {2, ~0ull}, {~0ull, 0}, {~0ull, 1}, {~0ull, 2}}, second[] = {{0, 0}, {0, 1}, {0, 50}, {50, 10}, {99, 2}, {100, 0}, {100, 5}, {1000000, 1}, {~0ull, 0}, {~0ull, 1}};
    for (auto &f : first) for (int ex : {1, 0}) { string s = "first " + lk(a, f.o, f.l, ex); for (auto &g : second) { string r = lk(b, g.o, g.l, true); if (r == "ok") ul(b, g.o, g.l); s += ", " + std::to_string(g.o) + "+" + std::to_string(g.l) + ":" + r; } s += "; unlock " + ul(a, f.o, f.l) + " again " + ul(a, f.o, f.l);
        out("lock." + std::to_string(f.o) + "+" + std::to_string(f.l) + (ex ? ".exclusive" : ".shared"), "%s", s.c_str()); }
    CloseHandle(a); CloseHandle(b);
}
static void names() {
    struct { const char *id; wstring in; } P[] = {{"missing\\x", L"missing\\x"}, {"file\\x", L"file\\x"}, {"file\\", L"file\\"}, {"file\\x\\y", L"file\\x\\y"}, {"missing\\bad", L"missing\\x|y"}, {"missing\\star", L"missing\\x*y"}, {"missing\\ctl", L"missing\\x\ty"}, {"file\\bad", L"file\\x|y"}, {"file\\ctl", L"file\\x\ty"}, {"dir\\bad", L"dir\\x|y"}, {"dir\\ctl", L"dir\\x\ty"}, {"bad\\x", L"b|d\\x"}, {"dir\\star", L"dir\\x*y"}, {"dir\\quote", L"dir\\x\"y"},
        {"missing\\..\\file", L"missing\\..\\file"}, {"dir\\..\\file", L"dir\\..\\file"}, {"file\\..\\file", L"file\\..\\file"}, {"dir\\.\\in", L"dir\\.\\in"}, {".\\file", L".\\file"}, {"missing\\.\\in", L"missing\\.\\in"}, {"dir\\.", L"dir\\."}, {"dir\\..", L"dir\\.."}, {"dir\\\\in", L"dir\\\\in"}, {"missing\\\\in", L"missing\\\\in"}, {"dir/in", L"dir/in"}, {"missing/in", L"missing/in"}};
    CreateDirectoryW((D + L"\\n").c_str(), 0); CreateDirectoryW((D + L"\\n\\dir").c_str(), 0); mk(D + L"\\n\\file"); mk(D + L"\\n\\dir\\in"); mk(D + L"\\n\\src");
    for (auto &x : P) for (int v : {0, 1}) { wstring p = (v ? N : D) + L"\\n\\" + x.in, src = D + L"\\n\\src"; WIN32_FIND_DATAW fd; string s = "open " + cr(p, OPEN_EXISTING) + ", create " + cr(p, CREATE_NEW) + ", mkdir "; SetLastError(0); BOOL r = CreateDirectoryW(p.c_str(), 0); s += r ? "ok" : std::to_string(GetLastError()); if (r) RemoveDirectoryW(p.c_str());
        s += ", attributes " + E(GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES); s += ", rename to "; SetLastError(0); r = MoveFileW(src.c_str(), p.c_str()); s += r ? "ok" : std::to_string(GetLastError()); if (r) MoveFileW(p.c_str(), src.c_str()); if (x.in != L"dir\\.\\in" && x.in != L"dir/in" && x.in != L"dir\\\\in" && x.in.find(L"..") == wstring::npos && x.in.substr(0, 2) != L".\\") s += ", delete " + E(DeleteFileW(p.c_str()));
        SetLastError(0); HANDLE h = FindFirstFileW(p.c_str(), &fd); s += ", find " + (h != INVALID_HANDLE_VALUE ? "\"" + show(fd.cFileName) + "\"" : std::to_string(GetLastError())); if (h != INVALID_HANDLE_VALUE) FindClose(h); out((v ? "path.verbatim." : "path.normal.") + string(x.id), "%s", s.c_str()); mk(D + L"\\n\\file"); }
}
typedef NTSTATUS (NTAPI *PDir)(HANDLE, HANDLE, void *, void *, IO_STATUS_BLOCK *, void *, ULONG, int, BOOLEAN, UNICODE_STRING *, BOOLEAN);
static void patterns() {
    wstring d = D + L"\\pat", v = N + L"\\pat"; CreateDirectoryW(d.c_str(), 0);
    for (const wchar_t *f : {L"a", L"ab", L"abc", L"abc.txt", L"foo.bar.txt", L"fofoo_bar.dat", L"FOO_baz.bin", L"..foo_bar.dat", L"FOO_bAaz.", L"tail ", L"caf\xe9_01.txt", L"CAF\xc9_02.TXT", L"CAF\xc9_03.TXT\xa0", L"\x1c5x", L"\x1c4y", L"stra\xdf" L"e", L"\x131q", L"\x130q", L"\x212ak", L"\x3c3s", L"\x3c2t", L"x.y.z", L".hidden", L"n."}) mk(v + L"\\" + f);
    const wchar_t *Q[] = {L"*", L"*.*", L"*.", L"*.txt", L"*.TXT", L"FoO*", L"foo*", L"CAF\xc9*", L"*\x1c5*", L"\x1c6*", L"\x1c4*", L"i*", L"I*", L"\x130*", L"\x131*", L"k*", L"K*", L"\x3a3*", L"\x3c3*", L"STRASSE", L"stra\x1e9e" L"e", L"?", L"??", L"???", L"a?", L"a??", L"a*c", L"*a*", L"*.*.*", L"<", L"<.txt", L"<.", L"a>", L"a>>>", L"a\"txt", L"*\"", L"*\"*", L"abc\"txt", L"<\"txt", L">>>", L"", L"nosuch*", L"*.nosuch"};
    PDir q = (PDir)(void *)GetProcAddress(GetModuleHandleW(L"ntdll"), "NtQueryDirectoryFile"); static char buf[65536];
    for (const wchar_t *m : Q) { HANDLE h = CreateFileW(d.c_str(), GENERIC_READ, 7, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, 0); std::vector<string> r; UNICODE_STRING u; RtlInitUnicodeString(&u, m); IO_STATUS_BLOCK io; NTSTATUS st; bool first = true;
        while (!(st = q(h, 0, 0, 0, &io, buf, sizeof buf, 12, FALSE, &u, first))) { first = false; for (char *b = buf;;) { ULONG *w = (ULONG *)b; r.push_back(show(wstring((wchar_t *)(b + 12), w[2] / 2))); if (!w[0]) break; b += w[0]; } } CloseHandle(h);
        std::sort(r.begin(), r.end()); string s; for (auto &x : r) s += " [" + x + "]"; out("nt_pattern." + show(m), "%08lx%s", st, s.c_str()); }
    for (const wchar_t *m : {L"*", L"nosuch", L"nosuch*", L"nosuch|", L"nosuch*|", L"*|", L"no<such", L"no>such", L"no\"such", L"abc\"txt", L"abc<", L"abc>>>>", L"a\tb", L"*\t", L"nosuch*\x01", L"*.", L"a*:", L"abc:", L"abc::$DATA", L"*:*", L"C:*", L"?", L"foo.bar?txt", L"fofoo*", L"foo*", L"*.tx", L"*.txt ", L"*.txt.", L"*. ", L"abc.", L"abc ", L"abc..", L"tail ", L"n."}) for (int k : {0, 1}) {
        WIN32_FIND_DATAW fd; std::vector<string> r; SetLastError(0); HANDLE h = FindFirstFileW(((k ? v : d) + L"\\" + m).c_str(), &fd); DWORD e = GetLastError(); string s; if (h == INVALID_HANDLE_VALUE) s = "error " + std::to_string(e); else { do r.push_back(show(fd.cFileName)); while (FindNextFileW(h, &fd)); FindClose(h); std::sort(r.begin(), r.end()); for (auto &x : r) s += " [" + x + "]"; } out((k ? "find.verbatim." : "find.normal.") + show(m), "%s", s.c_str()); }
    clean(v);
}
int wmain(int c, wchar_t **v) {
    O = _fdopen(_dup(1), "w"); D = c > 1 ? v[1] : L"C:\\appcheck"; N = L"\\\\?\\" + D; CreateDirectoryW(D.c_str(), 0); locks(); names(); patterns(); out("end", "1"); return 0;
}
