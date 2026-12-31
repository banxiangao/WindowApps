// Differences found with the WinMerge fuzz programs, asked directly. Prints TSV: function, input, answer.
// usage: wmcheck2.exe WORK_DIR
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <cstdio>
#include <string>
#include <vector>
#pragma comment(lib, "shlwapi")
#pragma comment(lib, "shell32")
using std::string; using std::wstring;

static string esc(const string& s) { string r; char b[8]; for (unsigned char c : s) if (c < 32 || c > 126) { sprintf(b, "<%02x>", c); r += b; } else r += c; return r; }
static string esc(const wstring& s) { string r; char b[12]; for (wchar_t c : s) if (c < 32 || c > 126) { sprintf(b, "<%04x>", c); r += b; } else r += (char)c; return r; }
static void put(const char* f, const string& in, const string& out) { printf("%s\t%s\t%s\n", f, in.c_str(), out.c_str()); fflush(stdout); }

static void utf8()
{
	auto fn = (LONG(WINAPI*)(WCHAR*, ULONG, ULONG*, const char*, ULONG))GetProcAddress(GetModuleHandleW(L"ntdll"), "RtlUTF8ToUnicodeN");
	for (string s : { "a\xc3", "a\xe4", "a\xe4\xbd", "a\xe4z", "a\xe4zz", "a\xe4\xbdz", "a\xe4\xbdzz", "a\xf0", "a\xf0z", "a\xf0zz", "a\xf0zzz", "a\xf0\x9f", "a\xf0\x9fz", "a\xf0\x9fzz", "a\xf0\x9f\x98", "a\xf0\x9f\x98z", "a\xe4\xc3\xa9", "a\xf0\xe4\xbd\xa0", "a\xf0\xc3\xa9", "a\xe4\"", "caf\xe9\r\n", "caf\xe9\n", "a\xf4\x90z", "a\xe0\x80z", "a\xe4\xbd\xe4" })
	{
		wchar_t b[64]; char u[64];
		int need = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), b, 64);
		put("MultiByteToWideChar", esc(s), "size " + std::to_string(need) + ", " + std::to_string(n) + " " + esc(wstring(b, n)));
		n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, b, 64);
		put("MultiByteToWideChar", esc(s) + " with length -1", std::to_string(n) + " " + esc(wstring(b, n)));
		SetLastError(0); n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), b, 64);
		put("MultiByteToWideChar", esc(s) + " MB_ERR_INVALID_CHARS", std::to_string(n) + " error " + std::to_string(GetLastError()));
		ULONG len = 0; LONG st = fn(b, sizeof b, &len, s.data(), (ULONG)s.size()); sprintf(u, "%08lx ", (unsigned long)st);
		put("RtlUTF8ToUnicodeN", esc(s), u + esc(wstring(b, len / 2)));
	}
}

static string full(const wchar_t* p) { wchar_t b[600], *f = nullptr; DWORD n = GetFullPathNameW(p, 600, b, &f); return std::to_string(n) + " " + esc(wstring(b, n)) + " file " + (f ? esc(wstring(f)) : "none"); }
static void fullpath(const wstring& dir)
{
	CreateDirectoryW(dir.c_str(), nullptr); wstring sub = dir + L"\\sub"; CreateDirectoryW(sub.c_str(), nullptr);
	for (const wstring& cur : { sub, wstring(L"C:\\") })
	{
		SetCurrentDirectoryW(cur.c_str());
		for (auto p : { L"c:", L"C:", L"c:.", L"c:x", L"c:..", L"c: ", L"D:", L"." }) put("GetFullPathName", "in " + esc(cur) + ": " + esc(wstring(p)), full(p));
	}
	SetCurrentDirectoryW(sub.c_str());
	for (auto p : { L"C:\\a.\\b", L"C:\\a..\\b", L"C:\\a...\\b", L"C:\\a....\\b", L"C:\\...\\b", L"C:\\....\\b", L"C:\\a..\\", L"C:\\a..\\b..\\c", L"...\\b", L"C:\\a. .\\b", L"C:\\a.. \\b", L"C:\\a \\b", L"\\\\s\\h\\a..\\b", L"C:\\a..", L"C:\\...", L"C:\\.a..\\b", L"com1.txt", L"C:\\con", L"\\\\?", L"\\\\." })
		put("GetFullPathName", esc(wstring(p)), full(p));
	// does it matter for files: a directory whose name ends with two dots
	wstring lit = L"\\\\?\\" + dir + L"\\x..", lit1 = L"\\\\?\\" + dir + L"\\x.";
	put("CreateDirectory", "\\\\?\\...\\x..", std::to_string(CreateDirectoryW(lit.c_str(), nullptr)));
	put("CreateDirectory", "\\\\?\\...\\x.", std::to_string(CreateDirectoryW(lit1.c_str(), nullptr)));
	SetLastError(0); HANDLE h = CreateFileW((dir + L"\\x..\\f.txt").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
	put("CreateFile", "x..\\f.txt", h == INVALID_HANDLE_VALUE ? "error " + std::to_string(GetLastError()) : "created"); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
	put("CreateFile", "is it in x..", std::to_string(GetFileAttributesW((lit + L"\\f.txt").c_str()) != INVALID_FILE_ATTRIBUTES));
	put("CreateFile", "is it in x.", std::to_string(GetFileAttributesW((lit1 + L"\\f.txt").c_str()) != INVALID_FILE_ATTRIBUTES));
}

static void url()
{
	for (auto u : { L"file:///c:/a.htm", L"file:///c:/a.htm?q=1", L"file:///c:/a.htm?", L"file:///c:/a?b/c.htm", L"file:///c:/a.htm?q=1#top", L"file:///c:/a.htm#top", L"file:///c:/a.htm#top?q=1", L"file:///c:/a%3fb.htm", L"file:///c:/a%23b.htm", L"file://srv/sh/a.htm?q=1", L"file://srv/sh/a.htm#top", L"file://srv/sh#x/a/b.htm", L"file:///c:/x#y/a/b.htm", L"file:a.htm?q=1", L"file:/c:/a.htm?q=1", L"file://localhost/c:/a.htm?q=1", L"file://c:/a.htm?q=1", L"file:////srv/sh/a.htm?q=1", L"file://c:\\a.htm?q=1", L"file:///c:\\a#b\\c.htm",
		L"file:", L"file:/", L"file://", L"file:///", L"file:////", L"file://///", L"file:/a", L"file:///a", L"file://a", L"file:////a", L"file://///a", L"file://////a", L"file:////c:/a", L"file://///c:/a", L"file://////c:/a", L"file:///////c:/a", L"file:///c:/a/%2e", L"file:///c:/a/%2e%2e", L"file:///c:/a/..?q=1", L"file:///c:/a/..#x" })
	{
		wchar_t b[600] = L"(unchanged)"; DWORD n = 600; char t[40]; HRESULT hr = PathCreateFromUrlW(u, b, &n, 0); sprintf(t, "%08lx %lu ", (unsigned long)hr, n);
		put("PathCreateFromUrl", esc(wstring(u)), t + esc(wstring(b)));
	}
}

static void ini(const wstring& dir)
{
	auto has = [](const wstring& p) { WIN32_FILE_ATTRIBUTE_DATA d; return GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d) ? "file of " + std::to_string(d.nFileSizeLow) + " bytes" : string("no file"); };
	auto one = [&](const char* w, const wchar_t* s, const wchar_t* k, const wchar_t* v) { wstring p = dir + L"\\none.ini"; DeleteFileW(p.c_str()); SetLastError(0); BOOL r = WritePrivateProfileStringW(s, k, v, p.c_str()); DWORD e = GetLastError(); put("WritePrivateProfileString", string("no such file, ") + w, std::to_string(r) + " error " + std::to_string(e) + ", " + has(p)); };
	one("delete a key", L"S", L"K", nullptr); one("delete a section", L"S", nullptr, nullptr); one("write a key", L"S", L"K", L"1");
}

int main(int, char**)
{
	int n; wchar_t** a = CommandLineToArgvW(GetCommandLineW(), &n); wstring dir = n > 1 ? a[1] : L"C:\\wmcheck2";
	utf8(); fullpath(dir); url(); ini(dir);
	return 0;
}
