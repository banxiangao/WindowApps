// Follow-up questions: LCMapStringEx to full width with combining characters, UNC paths, file URLs. Prints TSV: function, input, answer.   usage: wmcheck3.exe
#include <windows.h>
#include <shlwapi.h>
#pragma comment(lib, "shlwapi")
#include <cstdio>
#include <string>
using std::string; using std::wstring;
static string hex(const wstring& s) { string r; char b[8]; for (wchar_t c : s) { sprintf(b, "%s%04X", r.empty() ? "" : " ", c); r += b; } return r; }
int main()
{
	for (wstring s : { L"\x30cf\x3099", L"\x30cf\x309a", L"\x304b\x3099", L"\xff76\x3099", L"\xff76\xff9e", L"\xff76", L"\x30cf\xff9e", L"\x3099", L"e\x0301", L"A\x0323", L"A\x0323\x0301", L"\x00e9", L"e\x0301x", L"q\x0301", L"\x0061\x030a", L"\x1100\x1161", L"\x2985", L"\xff5f", L"\x00c5\x0301", L"\x0915\x093c" })
		for (DWORD f : { LCMAP_FULLWIDTH, LCMAP_HALFWIDTH, LCMAP_HIRAGANA, LCMAP_KATAKANA, LCMAP_UPPERCASE })
		{
			wchar_t b[64]; int need = LCMapStringEx(L"en-US", f, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr, 0), n = LCMapStringEx(L"en-US", f, s.data(), (int)s.size(), b, 64, nullptr, nullptr, 0);
			printf("LCMapStringEx\t%s %s\tsize %d, %s\n", f == LCMAP_FULLWIDTH ? "FULLWIDTH" : f == LCMAP_HALFWIDTH ? "HALFWIDTH" : f == LCMAP_HIRAGANA ? "HIRAGANA" : f == LCMAP_KATAKANA ? "KATAKANA" : "UPPERCASE", hex(s).c_str(), need, hex(wstring(b, n)).c_str());
		}
	for (auto p : { L"\\\\s\\h", L"\\\\s\\h\\", L"\\\\s\\h\\f", L"\\\\s\\\\h", L"\\\\s\\\\\\h", L"\\\\s\\\\h\\f", L"\\\\s\\h\\\\f", L"\\\\s//h", L"\\\\s", L"\\\\s\\", L"\\\\?\\C:\\f", L"\\\\?\\C:\\\\f", L"\\\\.\\C:\\f", L"\\\\s\\h\\..", L"\\\\s\\h\\..\\f", L"\\\\s\\..\\f", L"C:\\\\f" })
	{
		wchar_t b[600], *f = nullptr; DWORD n = GetFullPathNameW(p, 600, b, &f); printf("GetFullPathName\t%ls\t%lu %ls file %ls\n", p, n, b, f ? f : L"none");
	}
	for (auto u : { L"file://srv/", L"file://srv", L"file://srv/sh/", L"file:\\", L"file:///c:/a.html#top", L"file:///c:/a.HTM#top", L"file:///c:/a.hTmL#top", L"file:///c:/a.txt#top", L"file:///c:/a#top", L"file:///c:/a.xhtml#top", L"file:///c:/a.txt#x?q=1", L"file:///c:/a.txt?q#x" })
	{
		wchar_t b[600] = L"(unchanged)"; DWORD n = 600; HRESULT hr = PathCreateFromUrlW(u, b, &n, 0); printf("PathCreateFromUrl\t%ls\t%08lx %lu %ls\n", u, (unsigned long)hr, n, b);
	}
	return 0;
}
