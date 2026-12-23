// Second, separately written check of the entries in reports/wine_bugs/. Prints "area <tab> question <tab> answer" in UTF-8. Usage: recheck.exe WORK_DIR
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <pathcch.h>
#include <io.h>
#include <fcntl.h>
#include <stdio.h>
#include <string>
#ifndef V5
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif
#pragma comment(lib, "user32")
#pragma comment(lib, "gdi32")
#pragma comment(lib, "comctl32")
#pragma comment(lib, "shell32")
#pragma comment(lib, "shlwapi")
#pragma comment(lib, "pathcch")
#pragma comment(lib, "ole32")
using std::wstring;
static const char *area;
static wstring dir;
static wstring F(const wchar_t *s, ...) { wchar_t b[4000]; va_list a; va_start(a, s); _vsnwprintf_s(b, 4000, _TRUNCATE, s, a); va_end(a); return b; }
static wstring W(const char *s) { wchar_t b[2000]; MultiByteToWideChar(CP_ACP, 0, s, -1, b, 2000); return b; }
static void say(const wstring &q, const wstring &a) { char b[9000], c[9000]; WideCharToMultiByte(CP_UTF8, 0, q.c_str(), -1, b, 9000, 0, 0); WideCharToMultiByte(CP_UTF8, 0, a.c_str(), -1, c, 9000, 0, 0); printf("%s\t%s\t%s\n", area, b, c); fflush(stdout); }

template <class T> static T sym(HMODULE m, const char *n) { return (T)GetProcAddress(m, n); }
static void crt(const wchar_t *dll)
{
    HMODULE m = LoadLibraryW(dll); area = "crt";
    auto Pipe = sym<int(__cdecl *)(int *, unsigned, int)>(m, "_pipe"); auto Fdopen = sym<FILE *(__cdecl *)(int, const char *)>(m, "_fdopen"); auto Fwrite = sym<size_t(__cdecl *)(const void *, size_t, size_t, FILE *)>(m, "fwrite");
    auto Fread = sym<size_t(__cdecl *)(void *, size_t, size_t, FILE *)>(m, "fread"); auto Fclose = sym<int(__cdecl *)(FILE *)>(m, "fclose"); auto Close = sym<int(__cdecl *)(int)>(m, "_close"); auto Wfopen = sym<FILE *(__cdecl *)(const wchar_t *, const wchar_t *)>(m, "_wfopen");
    auto Ferror = sym<int(__cdecl *)(FILE *)>(m, "ferror"); auto Fflush = sym<int(__cdecl *)(FILE *)>(m, "fflush"); auto Clear = sym<void(__cdecl *)(FILE *)>(m, "clearerr"); auto Fgetc = sym<int(__cdecl *)(FILE *)>(m, "fgetc"); auto Fputc = sym<int(__cdecl *)(int, FILE *)>(m, "fputc");
    int h[2]; Pipe(h, 4096, _O_BINARY); FILE *f = Fdopen(h[1], "wb"); int n = (int)Fwrite("abc", 1, 3, f); Close(h[0]); int r = Fclose(f);
    say(F(L"%s fclose: 3 buffered bytes, pipe reader already closed", dll), F(L"fwrite %d, fclose %d", n, r));
    Pipe(h, 4096, _O_BINARY); f = Fdopen(h[1], "wb"); n = (int)Fwrite("abc", 1, 3, f); Close(h[0]); int e = Fflush(f); int g = Ferror(f) != 0; r = Fclose(f);
    say(F(L"%s the same, fflush first", dll), F(L"fflush %d, ferror %d, fclose %d", e, g, r));
    wstring p = dir + L"\\s.txt"; f = Wfopen(p.c_str(), L"w"); Fwrite("hello", 1, 5, f); r = Fclose(f); say(F(L"%s fclose: ordinary write", dll), F(L"%d", r));
    f = Wfopen(p.c_str(), L"r"); r = Fputc('x', f); e = Ferror(f) != 0; g = Fclose(f); say(F(L"%s fclose: fputc on a stream opened with r", dll), F(L"fputc %d, ferror %d, fclose %d", r, e, g));
    f = Wfopen(p.c_str(), L"r"); Fputc('x', f); Clear(f); say(F(L"%s fclose: the same, clearerr first", dll), F(L"%d", Fclose(f)));
    f = Wfopen(p.c_str(), L"w"); char c[4]; n = (int)Fread(c, 1, 3, f); e = Ferror(f) != 0; Clear(f); r = Fgetc(f); g = Ferror(f) != 0; Fclose(f);
    say(F(L"%s fread on a stream opened with w", dll), F(L"fread %d, ferror %d", n, e)); say(F(L"%s fgetc on a stream opened with w", dll), F(L"fgetc %d, ferror %d", r, g));
    f = Wfopen(L"\\\\?\\unix\\dev\\full", L"w"); if (f) { n = (int)Fwrite("abc", 1, 3, f); say(F(L"%s fclose: Linux device /dev/full (disk full)", dll), F(L"fwrite %d, fclose %d", n, Fclose(f))); }
}

static void paths()
{
    const wchar_t *in[] = {L"D:\\docs\\..notes\\x", L"D:\\docs\\..x", L"D:\\p\\q\\..x", L"D:\\p\\...\\q", L"D:\\...", L"\\\\?\\D:\\p\\..\\q", L"\\\\?\\D:\\p", L"\\\\?\\D:\\..", L"\\\\?\\UNC\\srv\\sh\\p\\..\\q", L"D:\\p\\.", L"p\\.", L"D:\\.", L"D:\\p...", L"D:\\p.", L"..\\p", L"..\\..\\p", L".", L"..", L"D:.", L"D:..", L"\\\\srv\\sh\\..\\..\\p", L"\\\\srv\\..",
        L"D:p\\.\\", L"D:p\\.", L"D:p\\.\\q", L"D:p\\..\\q", L"D:p\\q\\.\\r", L"D:.\\p", L"\\\\?\\D:p\\q", L"\\\\?\\D:p", L"\\\\?\\D:", L"D:\\p\\..\\q", L"D:\\p\\.\\q", L"p\\..\\q"};
    for (auto p : in)
    {
        wchar_t a[1000] = L"", b[1000] = L""; BOOL r = PathCanonicalizeW(a, p); HRESULT h = PathCchCanonicalizeEx(b, 260, p, 0);
        area = "PathCanonicalizeW"; say(p, F(L"%d %s", r, a)); area = "PathCchCanonicalizeEx"; say(p, F(L"0x%lx %s", h, b));
        WCHAR *o = 0; h = PathAllocCanonicalize(p, 0, &o); area = "PathAllocCanonicalize"; say(p, F(L"0x%lx %s", h, o ? o : L"")); LocalFree(o);
    }
    area = "PathAppendW"; { wchar_t a[400] = L"D:\\"; BOOL r = PathAppendW(a, L"..notes"); say(L"D:\\ + ..notes", F(L"%d %s", r, a)); }
    area = "PathCombineW"; { wchar_t a[400] = L""; PathCombineW(a, L"D:\\docs", L"..notes"); say(L"D:\\docs + ..notes", a); }
    for (auto p : {L"1:\\a", L".:a", L"\u00e9:a", L"::", L"_:x", L" :x", L"[:x", L"z:x", L"Z:\\x", L"ab:c", L"a", L"\\a"}) { area = "PathIsRelativeW"; say(p, F(L"%d", PathIsRelativeW(p))); }
    for (auto p : {"1:\\a", ".:a", "_:x", "z:x", "a", "\\a"}) { area = "PathIsRelativeA"; say(W(p), F(L"%d", PathIsRelativeA(p))); }
    area = "PathCreateFromUrlW";
    for (auto p : {L"file:..", L"file:.", L"file:a/..", L"file:a/.", L"file:///c:/a/..", L"file:///c:/a/.", L"file:///c:/a/../b", L"file:///c:/a/./b", L"file:///c:/..", L"file://srv/sh/..", L"file://srv/sh/a/..", L"file:///c:/a..", L"file:///c:/a/", L"file:///c:/a", L"file:../a", L"file:a..", L"file:/.."})
    { wchar_t b[300] = L""; DWORD n = 300; HRESULT h = PathCreateFromUrlW(p, b, &n, 0); say(p, F(L"0x%lx %s", h, b)); }
    for (auto p : {L"file:///c:/a", L"file://c:/a", L"file:/c:/a", L"file:c:/a", L"file:////srv/sh", L"file://srv/sh", L"file://localhost/c:/a", L"file:///", L"file://", L"FILE:///c:/a", L"file:\\\\\\c:\\a", L"file:///a", L"http:///a", L"res:///a", L"\u00e9\u00e9:x", L"a\u00e9:x", L"\u4e2d\u6587:x", L"ab:x", L"a1:x", L"a\u0661:x"})
    { PARSEDURLW u{sizeof u}; HRESULT h = ParseURLW(p, &u); area = "ParseURLW"; say(p, h ? F(L"0x%lx", h) : F(L"0x0 scheme %u \"%.*s\" suffix \"%.*s\"", u.nScheme, u.cchProtocol, u.pszProtocol, u.cchSuffix, u.pszSuffix)); }
    for (auto p : {"file:///c:/a", "file://c:/a", "file:/c:/a", "file://srv/sh", "file:////srv/sh", "http:///a"})
    { PARSEDURLA u{sizeof u}; HRESULT h = ParseURLA(p, &u); area = "ParseURLA"; say(W(p), h ? F(L"0x%lx", h) : F(L"0x0 scheme %u suffix \"%s\"", u.nScheme, W(u.pszSuffix).c_str())); }
}
static void environment()
{
    SetEnvironmentVariableW(L"RV", L"value"); SetEnvironmentVariableW(L"nope", 0);
    for (auto p : {L"%RV%", L"50% off %RV%", L"%nope%RV%", L"%nope% %RV%", L"%nope%%RV%", L"%%RV%", L"%%RV%%", L"%%%RV%", L"%nope%RV", L"a%b%c%RV%", L"% %RV%", L"%RV%%", L"%%", L"%"})
    { wchar_t b[300] = L""; DWORD n = ExpandEnvironmentStringsW(p, b, 300); area = "ExpandEnvironmentStringsW"; say(p, F(L"%u %s", n, b)); DWORD k = ExpandEnvironmentStringsW(p, 0, 0); say(wstring(p) + L" (size only)", F(L"%u", k)); }
    for (auto p : {"50% off %RV%", "%nope%RV%"}) { char b[300] = ""; ExpandEnvironmentStringsA(p, b, 300); area = "ExpandEnvironmentStringsA"; say(W(p), W(b)); }
}

// real files and folders only, no made-up file information
static PIDLIST_ABSOLUTE idl(const wstring &p) { PIDLIST_ABSOLUTE q = 0; SHParseDisplayName(p.c_str(), 0, &q, 0, 0); return q; }
static wstring order(const wstring &a, const wstring &b, bool swapKind = false)
{
    auto make = [](const wstring &p, bool folder) { if (folder) CreateDirectoryW(p.c_str(), 0); else CloseHandle(CreateFileW(p.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0)); };
    auto drop = [](const wstring &p) { DeleteFileW(p.c_str()); RemoveDirectoryW(p.c_str()); };
    make(a, swapKind); PIDLIST_ABSOLUTE x = idl(a); if (swapKind) drop(a); make(b, false); PIDLIST_ABSOLUTE y = idl(b); drop(a); drop(b);
    if (!x || !y) return F(L"no pidl %d %d", !!x, !!y);
    IShellFolder *d; SHGetDesktopFolder(&d); wstring s;
    for (LPARAM l : {(LPARAM)0, (LPARAM)SHCIDS_CANONICALONLY}) { short r = (short)HRESULT_CODE(d->CompareIDs(l, x, y)); s += r < 0 ? L"< " : r > 0 ? L"> " : L"equal "; }
    IShellFolder *f = 0; if (SUCCEEDED(SHBindToParent(x, IID_PPV_ARGS(&f), 0))) { short r = (short)HRESULT_CODE(f->CompareIDs(0, ILFindLastID(x), ILFindLastID(y))); s += r < 0 ? L"parent <" : r > 0 ? L"parent >" : L"parent equal"; }
    return s + F(L", ILIsEqual %d", ILIsEqual(x, y));
}
static void shell()
{
    area = "CompareIDs"; wstring d = dir + L"\\";
    say(L"folder t, deleted, then file t (same path)", order(d + L"t", d + L"t", true));
    say(L"folder b / file a", [&] { CreateDirectoryW((d + L"b").c_str(), 0); PIDLIST_ABSOLUTE x = idl(d + L"b"); CloseHandle(CreateFileW((d + L"a").c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0)); PIDLIST_ABSOLUTE y = idl(d + L"a"); RemoveDirectoryW((d + L"b").c_str()); DeleteFileW((d + L"a").c_str());
        if (!x || !y) return wstring(L"no pidl"); IShellFolder *k; SHGetDesktopFolder(&k); short r = (short)HRESULT_CODE(k->CompareIDs(0, x, y)); return wstring(r < 0 ? L"<" : r > 0 ? L">" : L"equal"); }());
    say(L"files \u65e5\u672c / \u4e2d\u56fd", order(d + L"\u65e5\u672c", d + L"\u4e2d\u56fd"));
    say(L"files \u0430\u0431 / \u0432\u0433", order(d + L"\u0430\u0431", d + L"\u0432\u0433"));
    say(L"files \u65e5\u672c / \u65e5\u672c\u8a9e", order(d + L"\u65e5\u672c", d + L"\u65e5\u672c\u8a9e"));
    say(L"files x / y", order(d + L"x", d + L"y")); say(L"ANSI code page", F(L"%u", GetACP()));
}

static HWND ctl(const wchar_t *c, DWORD s, int w, int h, HWND parent = 0) { return CreateWindowExW(0, c, L"", s | (parent ? WS_CHILD : WS_POPUP), 0, 0, w, h, parent, 0, GetModuleHandleW(0), 0); }
static wstring seen;
static LRESULT CALLBACK parentProc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_NOTIFY) { int c = (int)((NMHDR *)b)->code; if (c == NM_RETURN) seen += L"NM_RETURN "; if (c == LVN_ITEMACTIVATE) seen += L"LVN_ITEMACTIVATE "; }
    return DefWindowProcW(w, m, a, b);
}
static HTREEITEM add(HWND t, HTREEITEM p, const wchar_t *s) { TVINSERTSTRUCTW i{}; i.hParent = p; i.hInsertAfter = TVI_LAST; i.item.mask = TVIF_TEXT; i.item.pszText = (LPWSTR)s; return (HTREEITEM)SendMessageW(t, TVM_INSERTITEMW, 0, (LPARAM)&i); }
static void row(HWND l, int i, const wchar_t *s) { LVITEMW x{}; x.mask = LVIF_TEXT; x.iItem = i; x.pszText = (LPWSTR)s; SendMessageW(l, LVM_INSERTITEMW, 0, (LPARAM)&x); }
static void col(HWND l) { LVCOLUMNW c{}; c.mask = LVCF_TEXT | LVCF_WIDTH; c.cx = 150; c.pszText = (LPWSTR)L"col"; SendMessageW(l, LVM_INSERTCOLUMNW, 0, (LPARAM)&c); }
static void controls()
{
    area = "TCM_GETITEMRECT";
    for (int vis : {0, 1}) for (int w : {0, 60, 600}) for (DWORD st : {0ul, (DWORD)TCS_BUTTONS, (DWORD)(TCS_VERTICAL | TCS_MULTILINE), (DWORD)TCS_MULTILINE})
    {
        HWND t = ctl(WC_TABCONTROLW, st | (vis ? WS_VISIBLE : 0), w, w ? 80 : 0); for (int i = 0; i < 4; i++) { TCITEMW x{}; x.mask = TCIF_TEXT; x.pszText = (LPWSTR)L"tab text"; SendMessageW(t, TCM_INSERTITEMW, i, (LPARAM)&x); }
        wstring s; for (int i = 0; i < 5; i++) { RECT r{}; LRESULT k = SendMessageW(t, TCM_GETITEMRECT, i, (LPARAM)&r); s += F(L"%d", (int)k); } say(F(L"width %d, style 0x%x, %s: result for tabs 0-3 and for the missing tab 4", w, st, vis ? L"visible" : L"hidden"), s); DestroyWindow(t);
    }
    area = "LVM_GETHEADER";
    for (DWORD st : {(DWORD)LVS_REPORT, (DWORD)(LVS_REPORT | WS_VISIBLE)}) { HWND l = ctl(WC_LISTVIEWW, st, 200, 200); bool a = SendMessageW(l, LVM_GETHEADER, 0, 0) != 0; col(l); say(st & WS_VISIBLE ? L"visible: right after creation / after inserting a column" : L"hidden: right after creation / after inserting a column", F(L"%d / %d", a, SendMessageW(l, LVM_GETHEADER, 0, 0) != 0)); DestroyWindow(l); }
    WNDCLASSW c{}; c.lpfnWndProc = parentProc; c.lpszClassName = L"recheck"; c.hInstance = GetModuleHandleW(0); RegisterClassW(&c); HWND top = CreateWindowExW(0, L"recheck", L"", WS_POPUP | WS_VISIBLE, 0, 0, 500, 500, 0, 0, c.hInstance, 0);
    area = "ListView VK_RETURN";
    for (DWORD v : {(DWORD)LVS_REPORT, (DWORD)LVS_LIST, (DWORD)LVS_ICON}) for (int k = 0; k < 4; k++)
    {
        HWND l = ctl(WC_LISTVIEWW, v | WS_VISIBLE, 300, 300, top); col(l); if (k) { row(l, 0, L"one"); row(l, 1, L"two"); } LVITEMW x{}; x.stateMask = LVIS_SELECTED | LVIS_FOCUSED; x.state = k == 2 ? LVIS_SELECTED : k == 3 ? LVIS_FOCUSED : 0; if (k > 1) SendMessageW(l, LVM_SETITEMSTATE, 0, (LPARAM)&x);
        seen.clear(); SendMessageW(l, WM_KEYDOWN, VK_RETURN, 0); const wchar_t *n[] = {L"empty list", L"items, none selected or focused", L"item 0 selected, not focused", L"item 0 focused"}; say(F(L"view %d, %s", v & 3, n[k]), seen.empty() ? L"none" : seen); DestroyWindow(l);
    }
    area = "LVM_HITTEST";
    for (int ex : {0, LVS_EX_FULLROWSELECT}) for (int img : {0, 1})
    {
        HWND l = ctl(WC_LISTVIEWW, LVS_REPORT | WS_VISIBLE, 300, 300, top); SendMessageW(l, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, ex); if (img) SendMessageW(l, LVM_SETIMAGELIST, LVSIL_SMALL, (LPARAM)ImageList_Create(16, 16, ILC_COLOR32, 1, 1)); col(l); row(l, 0, L"one"); RECT b; b.left = LVIR_BOUNDS; SendMessageW(l, LVM_GETITEMRECT, 0, (LPARAM)&b); RECT q; q.left = LVIR_LABEL; SendMessageW(l, LVM_GETITEMRECT, 0, (LPARAM)&q);
        wstring s; for (int i = 0; i < 7; i++) { LVHITTESTINFO h{}; h.pt = {b.left + i, b.top + 2}; s += F(L"%d(0x%x) ", (int)SendMessageW(l, LVM_HITTEST, 0, (LPARAM)&h), h.flags); } say(F(L"%s, %s: item (flags) at 0-6 px from the left of the row", ex ? L"full row" : L"no full row", img ? L"image list" : L"no image list"), s + F(L"label at %d", q.left - b.left)); DestroyWindow(l);
    }
    area = "TreeView";
    HWND t = ctl(WC_TREEVIEWW, WS_VISIBLE, 300, 300, top); HTREEITEM a = add(t, TVI_ROOT, L"some words"); add(t, TVI_ROOT, L"x");
    say(L"TVM_SETINSERTMARK item / NULL / NULL", F(L"%d / %d / %d", (int)SendMessageW(t, TVM_SETINSERTMARK, 0, (LPARAM)a), (int)SendMessageW(t, TVM_SETINSERTMARK, 0, 0), (int)SendMessageW(t, TVM_SETINSERTMARK, 0, 0)));
    RECT r; *(HTREEITEM *)&r = a; SendMessageW(t, TVM_GETITEMRECT, TRUE, (LPARAM)&r); wstring s; for (int i = 7; i >= -2; i--) { TVHITTESTINFO h{}; h.pt = {r.right - i, r.top + 2}; SendMessageW(t, TVM_HITTEST, 0, (LPARAM)&h); s += F(L"%d:0x%x ", i, h.flags); }
    say(L"TVM_HITTEST, pixels left of the right edge of the text rectangle : flags", s); say(L"left edge of the root text rectangle", F(L"%d", r.left)); DestroyWindow(t);
    for (int kids : {0, 1}) for (int v : {I_CHILDRENCALLBACK, 0, 1})
    {
        t = ctl(WC_TREEVIEWW, WS_VISIBLE | TVS_HASBUTTONS, 300, 300, top); HTREEITEM p = add(t, TVI_ROOT, L"p"), k = add(t, p, L"k"); SendMessageW(t, TVM_EXPAND, TVE_EXPAND, (LPARAM)p); if (!kids) SendMessageW(t, TVM_DELETEITEM, 0, (LPARAM)k); UINT b4 = (UINT)SendMessageW(t, TVM_GETITEMSTATE, (WPARAM)p, 0xff) & TVIS_EXPANDED;
        TVITEMW i{}; i.mask = TVIF_CHILDREN; i.hItem = p; i.cChildren = v; SendMessageW(t, TVM_SETITEMW, 0, (LPARAM)&i); say(F(L"TVM_SETITEM cChildren %d on an expanded item with %d children: expanded before / after", v, kids), F(L"%d / %d", !!b4, !!(SendMessageW(t, TVM_GETITEMSTATE, (WPARAM)p, 0xff) & TVIS_EXPANDED))); DestroyWindow(t);
    }
}

static void watch()
{
    area = "ReadDirectoryChangesW"; wstring d = dir + L"\\w"; CreateDirectoryW(d.c_str(), 0); int n = 0;
    for (DWORD how : {(DWORD)CREATE_ALWAYS, (DWORD)CREATE_NEW, (DWORD)OPEN_ALWAYS}) for (DWORD flt : {(DWORD)FILE_NOTIFY_CHANGE_LAST_WRITE, (DWORD)FILE_NOTIFY_CHANGE_SIZE}) for (int wr : {0, 1})
    {
        wstring s; for (int run = 0; run < 5; run++)
        {
            HANDLE h = CreateFileW(d.c_str(), FILE_LIST_DIRECTORY, 7, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, 0); OVERLAPPED o{}; o.hEvent = CreateEventW(0, TRUE, FALSE, 0); alignas(8) static BYTE buf[8192]; int events = 0;
            auto arm = [&] { ResetEvent(o.hEvent); ReadDirectoryChangesW(h, buf, sizeof buf, FALSE, flt, 0, &o, 0); }; arm();
            HANDLE f = CreateFileW((d + F(L"\\n%d", n++)).c_str(), GENERIC_WRITE, 7, 0, how, 0, 0); if (wr) { Sleep(60); DWORD k; WriteFile(f, "data", 4, &k, 0); } CloseHandle(f);
            while (WaitForSingleObject(o.hEvent, 300) == WAIT_OBJECT_0) { DWORD k = 0; GetOverlappedResult(h, &o, &k, FALSE); for (BYTE *p = buf; k;) { auto *i = (FILE_NOTIFY_INFORMATION *)p; if (i->Action == FILE_ACTION_MODIFIED) events++; if (!i->NextEntryOffset) break; p += i->NextEntryOffset; } arm(); }
            CancelIo(h); DWORD k; GetOverlappedResult(h, &o, &k, TRUE); CloseHandle(h); CloseHandle(o.hEvent); s += F(L"%d ", events);
        }
        say(F(L"new file, %s, %s, filter %s: MODIFIED events in 5 runs", how == CREATE_ALWAYS ? L"CREATE_ALWAYS" : how == CREATE_NEW ? L"CREATE_NEW" : L"OPEN_ALWAYS", wr ? L"one write after 60 ms" : L"no write", flt == FILE_NOTIFY_CHANGE_SIZE ? L"SIZE" : L"LAST_WRITE"), s);
    }
}
static void keyboard()
{
    area = "MapVirtualKeyW"; wchar_t l[KL_NAMELENGTH] = L""; GetKeyboardLayoutNameW(l); say(L"keyboard layout", l);
    for (int s = 1; s < 0x80; s++) say(F(L"VSC_TO_VK scan code 0x%02x", s), F(L"0x%x", MapVirtualKeyW(s, MAPVK_VSC_TO_VK)));
    for (int v = 1; v < 0xff; v++) say(F(L"VK_TO_VSC key 0x%02x", v), F(L"0x%x", MapVirtualKeyW(v, MAPVK_VK_TO_VSC)));
    area = "GetKeyNameTextW"; for (int s : {0x1c, 0x01, 0x4e, 0x4a, 0x39, 0x149, 0x151, 0x14a, 0x14e, 0x139, 0x36, 0x138, 0x3b, 0x1e}) { wchar_t b[80] = L""; int n = GetKeyNameTextW(s << 16, b, 80); say(F(L"0x%03x", s), F(L"%d %s", n, b)); }
}
int wmain(int c, wchar_t **v)
{
    wchar_t full[MAX_PATH]; GetFullPathNameW(v[1], MAX_PATH, full, 0); dir = full; CreateDirectoryW(full, 0); OleInitialize(0); INITCOMMONCONTROLSEX i{sizeof i, ICC_WIN95_CLASSES}; InitCommonControlsEx(&i);
    controls();
#ifndef V5
    paths(); environment(); crt(L"msvcrt.dll"); crt(L"ucrtbase.dll"); shell(); keyboard(); watch();
#endif
    return 0;
}
