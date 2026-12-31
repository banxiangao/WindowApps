// LCMapStringEx to full width: letters followed by combining characters. Prints TSV: function, input, answer.   usage: wmcheck3.exe
#include <windows.h>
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
	return 0;
}
