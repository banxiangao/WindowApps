// Differences found with the WinMerge tests, asked directly: INI files, Chinese character conversion, type/findstr of UTF-16 text. Prints TSV: function, input, answer.
// usage: wmcheck.exe WORK_DIR
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#pragma comment(lib, "advapi32")
using std::string; using std::wstring;

static wstring dir;
static string esc(const string& s) { string r; char b[8]; for (unsigned char c : s) if (c < 32 || c > 126 || c == '\\') { sprintf(b, "\\x%02x", c); r += b; } else r += c; return r; }
static string esc(const wstring& s) { string r; char b[12]; for (wchar_t c : s) if (c < 32 || c > 126 || c == '\\') { sprintf(b, "\\u%04x", c); r += b; } else r += (char)c; return r; }
static void put(const char* f, const string& in, const string& out) { printf("%s\t%s\t%s\n", f, in.c_str(), out.c_str()); fflush(stdout); }
static void save(const wstring& p, const string& s) { FILE* f = _wfopen(p.c_str(), L"wb"); fwrite(s.data(), 1, s.size(), f); fclose(f); }
static string load(const wstring& p) { FILE* f = _wfopen(p.c_str(), L"rb"); if (!f) return "(no file)"; string s; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f); return s; }
static wstring get(const wstring& p, const wchar_t* k) { wchar_t b[600]; DWORD n = GetPrivateProfileStringW(L"S", k, L"(none)", b, 600, p.c_str()); return wstring(b, n); }

static void ini()
{
	int no = 0;
	auto path = [&] { return dir + L"\\t" + std::to_wstring(++no) + L".ini"; };
	// 1. a value with spaces is written
	for (const wchar_t* v : { L"abc", L"  abc", L"abc  ", L"  abc  ", L"\tabc", L"abc\t", L" ", L"", L"\" abc \"", L"' abc '", L"  \"abc\"", L"a  b", L"\x1b" L"M  x" })
	{
		wstring p = path(); BOOL r = WritePrivateProfileStringW(L"S", L"K", v, p.c_str());
		put("WritePrivateProfileString", "[" + esc(wstring(v)) + "] new file: result, file", std::to_string(r) + " " + esc(load(p)));
		put("GetPrivateProfileString", "[" + esc(wstring(v)) + "] after writing it", "[" + esc(get(p, L"K")) + "]");
		WritePrivateProfileStringW(L"S", L"K2", L"x", p.c_str());
		put("WritePrivateProfileString", "[" + esc(wstring(v)) + "] file after a second key was written", esc(load(p)));
	}
	// 2. an existing file is changed: what happens to the rest of it
	struct { const char* what; const char* text; } files[] = {
		{"values with spaces", "[S]\r\nA=  one  \r\nB=two\r\n"}, {"spaces around =", "[S]\r\nA = one\r\nB = two\r\n"}, {"indented", "[S]\r\n  A=one\r\n\tB=two\r\n"},
		{"comment", "; head\r\n[S]\r\n; note\r\nA=one\r\nB=two\r\n"}, {"indented comment", "[S]\r\n   ; note\r\nA=one\r\n"}, {"blank lines", "[S]\r\nA=one\r\n\r\n\r\nB=two\r\n\r\n[T]\r\nC=3\r\n"},
		{"LF line ends", "[S]\nA=one\nB=two\n"}, {"no line end", "[S]\r\nA=one"}, {"double key", "[S]\r\nA=one\r\nA=two\r\n"}, {"double section", "[S]\r\nA=one\r\n[T]\r\nC=3\r\n[S]\r\nB=two\r\n"},
		{"text without =", "[S]\r\nhello\r\nA=one\r\n"}, {"spaces in section name", "[ S ]\r\nA=one\r\n"}, {"text after section", "[S] ; x\r\nA=one\r\n"}, {"quoted", "[S]\r\nA=\"  one  \"\r\nB=two\r\n"} };
	for (auto& f : files)
	{
		wstring p = path(); save(p, f.text);
		put("GetPrivateProfileString", string(f.what) + ": A, B", "[" + esc(get(p, L"A")) + "] [" + esc(get(p, L"B")) + "]");
		WritePrivateProfileStringW(L"S", L"New", L"1", p.c_str());
		put("WritePrivateProfileString", string(f.what) + ": file after a new key", esc(load(p)));
		p = path(); save(p, f.text); WritePrivateProfileStringW(L"S", L"B", L"9", p.c_str());
		put("WritePrivateProfileString", string(f.what) + ": file after B was changed", esc(load(p)));
		p = path(); save(p, f.text); WritePrivateProfileStringW(L"S", L"A", nullptr, p.c_str());
		put("WritePrivateProfileString", string(f.what) + ": file after A was deleted", esc(load(p)));
	}
}

static wstring lcmap(DWORD fl, const wstring& s) { wchar_t b[64]; int n = LCMapStringEx(LOCALE_NAME_USER_DEFAULT, fl, s.c_str(), (int)s.size(), b, 64, nullptr, nullptr, 0); return n ? wstring(b, n) : L"(fail " + std::to_wstring(GetLastError()) + L")"; }
static void chinese()
{
	for (auto s : { L"\x7b80\x4f53\x5b57", L"\x8ba1\x7b97\x673a", L"\x7e41\x4f53\x5b57", L"\x7535\x8111" }) put("LCMapStringEx", "LCMAP_TRADITIONAL_CHINESE " + esc(wstring(s)), esc(lcmap(LCMAP_TRADITIONAL_CHINESE, s)));
	for (auto s : { L"\x7e41\x9ad4\x5b57", L"\x96fb\x8166", L"\x7c21\x9ad4\x5b57", L"\x8a08\x7b97\x6a5f" }) put("LCMapStringEx", "LCMAP_SIMPLIFIED_CHINESE " + esc(wstring(s)), esc(lcmap(LCMAP_SIMPLIFIED_CHINESE, s)));
	for (DWORD fl : { LCMAP_TRADITIONAL_CHINESE, LCMAP_SIMPLIFIED_CHINESE })
		for (int c = 0x80; c < 0xfffe; c++)
		{
			if (c >= 0xd800 && c < 0xe000) continue;
			wstring s(1, (wchar_t)c), r = lcmap(fl, s);
			if (r != s) put(fl == LCMAP_TRADITIONAL_CHINESE ? "map traditional" : "map simplified", esc(s), esc(r));
		}
}

static string run(const wstring& cmd) { wstring o = dir + L"\\out.txt"; int r = _wsystem((cmd + L" > \"" + o + L"\"").c_str()); return std::to_string(r) + " " + esc(load(o)).substr(0, 400); }
static void tools()
{
	string u8 = "alpha Path=1\r\nbeta\r\n", u16 = "\xff\xfe", raw; for (char c : u8) { u16 += c; u16 += '\0'; } raw = u16.substr(2);
	wstring a = dir + L"\\a.txt", b = dir + L"\\b.txt", c = dir + L"\\c.txt", g = dir + L"\\r.reg";
	save(a, u8); save(b, u16); save(c, raw);
	for (auto& x : { std::pair<const char*, wstring>("ANSI", a), {"UTF-16 with BOM", b}, {"UTF-16 without BOM", c} })
	{
		put("type", string(x.first) + " to a file", run(L"type \"" + x.second + L"\""));
		put("type | findstr", x.first, run(L"type \"" + x.second + L"\" | findstr Path"));
		put("findstr", x.first, run(L"findstr Path \"" + x.second + L"\""));
		put("find", x.first, run(L"find \"Path\" \"" + x.second + L"\"").substr(0, 1));
	}
	HKEY k; RegCreateKeyW(HKEY_CURRENT_USER, L"Software\\wmcheck", &k); RegSetValueExW(k, L"Path", 0, REG_EXPAND_SZ, (BYTE*)L"abc", 8); RegCloseKey(k);
	run(L"reg export HKCU\\Software\\wmcheck \"" + g + L"\" /y"); put("reg export", "REG_EXPAND_SZ: file", esc(load(g)));
	RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\wmcheck");
}

static void files()
{
	FILE* f; int r = 0;
	put("open CON", "write only: descriptor valid", (f = fopen("CON", "w")) ? (fclose(f), "1") : "0"); put("open NUL", "write only", (f = fopen("NUL", "w")) ? (fclose(f), "1") : "0");
	WIN32_FIND_DATAW d; for (auto n : { L"CON", L"NUL", L"aaaa" }) { HANDLE h = FindFirstFileW(n, &d); put("FindFirstFile", esc(wstring(n)), h == INVALID_HANDLE_VALUE ? "fails " + std::to_string(GetLastError()) : "ok [" + esc(wstring(d.cFileName)) + "] " + std::to_string(d.dwFileAttributes)); }
	(void)r;
}

int wmain(int argc, wchar_t** argv)
{
	dir = argc > 1 ? argv[1] : L"C:\\wmcheck"; CreateDirectoryW(dir.c_str(), nullptr);
	ini(); tools(); files(); chinese();
	return 0;
}
