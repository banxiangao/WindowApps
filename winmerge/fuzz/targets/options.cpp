#include "pch.h"
#include "RegOptionsMgr.h"
#include "wm_common.h"
static const wchar_t *const INI = L"C:\\fz\\options.ini";
static std::unique_ptr<CRegOptionsMgr> Manager() { auto m = std::make_unique<CRegOptionsMgr>(String(L"FuzzWinMerge\\Options")); m->InitOption(L"Text", L"def"); m->InitOption(L"Settings/Number", 5); m->InitOption(L"Settings/Flag", true); return m; }
static std::string Values(CRegOptionsMgr &m) { return Esc(m.GetString(L"Text")) + "," + Num(m.GetInt(L"Settings/Number")) + "," + Num(m.GetBool(L"Settings/Flag")); }
void Setup() { FixedPlace(); }
std::string Target(const std::vector<std::wstring> &in)     // 'i' + bytes of an INI file: import it, then export into it; 's' + text: save, export, import, read back
{
    DeleteFileW(INI); RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\FuzzWinMerge");
    auto m = Manager(); std::string r;
    if (in.at(0) == L"i")
    {
        Save(INI, Bytes(in.at(1)));
        int k = m->ImportOptions(INI); m->FlushOptions(); r = "import " + Num(k) + " " + Values(*m);
        for (auto &x : m->ReadStoredSection(L"")) r += "; registry " + Esc(x.first) + "=" + Esc(x.second);
        k = m->ExportOptions(INI); r += "; export " + Num(k) + " " + FileText(INI);
    }
    else
    {
        m->SaveOption(L"Text", in.at(1)); m->FlushOptions(); r = "saved " + Values(*m);
        int k = m->ExportOptions(INI); r += "; export " + Num(k) + " " + FileText(INI);
        m->SaveOption(L"Text", L""); k = m->ImportOptions(INI); m->FlushOptions(); r += "; import " + Num(k) + " " + Values(*m);
    }
    m.reset(); m = Manager();
    return r + "; read again " + Values(*m);
}
