// Same questions to Windows and to Wine: one line per question, "section <tab> question <tab> answer", UTF-8. Usage: probe.exe WORK_DIR
#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <pathcch.h>
#include <io.h>
#include <stdio.h>
#include <fstream>
#include <functional>
#include <string>
#include <vector>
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
#pragma comment(lib, "uuid")
#pragma comment(lib, "advapi32")
using std::wstring;
static const char *section;
static wstring f(const wchar_t *fmt, ...)
{
    wchar_t b[2048]; va_list a; va_start(a, fmt); _vsnwprintf_s(b, 2048, _TRUNCATE, fmt, a); va_end(a); return b;
}
static void out(const wstring &q, const wstring &a)
{
    char b[8192]; wstring l = q + L"\t" + a;
    for (auto &c : l) if (c == '\n' || c == '\r') c = ' ';
    WideCharToMultiByte(CP_UTF8, 0, l.c_str(), -1, b, sizeof b, 0, 0);
    printf("%s\t%s\n", section, b); fflush(stdout);
}
static wstring work;

// ---- shell32: IShellFolder::CompareIDs
struct BindData : IFileSystemBindData
{
    WIN32_FIND_DATAW d{};
    HRESULT __stdcall QueryInterface(REFIID r, void **p) override { if (r == IID_IUnknown || r == __uuidof(IFileSystemBindData)) { *p = this; return S_OK; } *p = 0; return E_NOINTERFACE; }
    ULONG __stdcall AddRef() override { return 2; }
    ULONG __stdcall Release() override { return 1; }
    HRESULT __stdcall SetFindData(const WIN32_FIND_DATAW *x) override { d = *x; return S_OK; }
    HRESULT __stdcall GetFindData(WIN32_FIND_DATAW *x) override { *x = d; return S_OK; }
};
static PIDLIST_ABSOLUTE simple(const wchar_t *path, DWORD attr)
{
    static BindData b; b.d = {}; b.d.dwFileAttributes = attr;
    IBindCtx *c; CreateBindCtx(0, &c); BIND_OPTS o{sizeof o, 0, STGM_CREATE, 0}; c->SetBindOptions(&o);
    c->RegisterObjectParam((LPOLESTR)STR_FILE_SYS_BIND_DATA, &b);
    PIDLIST_ABSOLUTE p = 0; HRESULT h = SHParseDisplayName(path, c, &p, 0, 0); c->Release();
    if (FAILED(h)) out(f(L"parse %s", path), f(L"0x%08x", h));
    return p;
}
static PIDLIST_ABSOLUTE real(const wchar_t *path) { PIDLIST_ABSOLUTE p = 0; SHParseDisplayName(path, 0, &p, 0, 0); return p; }
static int typeByte(PCIDLIST_ABSOLUTE p) { return p ? ((BYTE *)ILFindLastID(p))[2] : -1; }
static wstring cmp(PCIDLIST_ABSOLUTE a, PCIDLIST_ABSOLUTE b, LPARAM l)
{
    if (!a || !b) return L"no pidl";
    IShellFolder *d; SHGetDesktopFolder(&d); HRESULT h = d->CompareIDs(l, a, b); d->Release();
    if (FAILED(h)) return f(L"0x%08x", h);
    short r = (short)HRESULT_CODE(h); return r < 0 ? L"<" : r > 0 ? L">" : L"equal";
}
static void compareIds()
{
    section = "CompareIDs";
    const DWORD DIR = FILE_ATTRIBUTE_DIRECTORY, FIL = FILE_ATTRIBUTE_NORMAL;
    struct { const wchar_t *what; PIDLIST_ABSOLUTE a, b; } c[] = {
        {L"same path, both folder", simple(L"C:\\zz\\item", DIR), simple(L"C:\\zz\\item", DIR)},
        {L"same path, folder / file", simple(L"C:\\zz\\item", DIR), simple(L"C:\\zz\\item", FIL)},
        {L"C:\\item folder / file", simple(L"C:\\item", DIR), simple(L"C:\\item", FIL)},
        {L"existing folder: real / simple as file", real(L"C:\\windows"), simple(L"C:\\windows", FIL)},
        {L"existing folder: real / simple as folder", real(L"C:\\windows"), simple(L"C:\\windows", DIR)},
        {L"different case", simple(L"C:\\zz\\Item", DIR), simple(L"C:\\zz\\iTEM", DIR)},
        {L"different names a / b", simple(L"C:\\zz\\a", DIR), simple(L"C:\\zz\\b", DIR)},
        {L"different names below missing folder c\\a / c\\b", simple(L"C:\\zz\\c\\a", FIL), simple(L"C:\\zz\\c\\b", FIL)},
        {L"different names outside the code page \u65e5\u672c / \u4e2d\u56fd", simple(L"C:\\zz\\\u65e5\u672c", FIL), simple(L"C:\\zz\\\u4e2d\u56fd", FIL)},
        {L"folder b / file a", simple(L"C:\\zz\\b", DIR), simple(L"C:\\zz\\a", FIL)},
    };
    for (auto &x : c)
    {
        out(f(L"%s, type bytes", x.what), f(L"%02x %02x", typeByte(x.a), typeByte(x.b)));
        for (auto l : {std::pair<const wchar_t *, LPARAM>{L"0", 0}, {L"CANONICALONLY", (LPARAM)SHCIDS_CANONICALONLY}, {L"ALLFIELDS", (LPARAM)SHCIDS_ALLFIELDS}})
            out(f(L"%s, lParam %s", x.what, l.first), cmp(x.a, x.b, l.second));
    }
    PIDLIST_ABSOLUTE d = real(L"C:\\");
    out(L"C:\\ type byte", f(L"%02x", typeByte(d)));
    if (d) for (int t : {0x23, 0x25, 0x29, 0x2f})
    {
        PIDLIST_ABSOLUTE e = ILClone(d); ((BYTE *)ILFindLastID(e))[2] = (BYTE)t;
        out(f(L"C:\\ / C:\\ with type byte %02x, CANONICALONLY", t), cmp(d, e, (LPARAM)SHCIDS_CANONICALONLY)); ILFree(e);
    }
    wstring a = work + L"\\a_big", b = work + L"\\b_small";
    std::ofstream(a.c_str()) << std::string(50000, 'x'); std::ofstream(b.c_str()) << "x";
    PIDLIST_ABSOLUTE pa = real(a.c_str()), pb = real(b.c_str());
    IShellFolder *sf; PCUITEMID_CHILD ca, cb;
    if (pa && pb && SUCCEEDED(SHBindToParent(pa, IID_PPV_ARGS(&sf), &ca)) && SUCCEEDED(SHBindToParent(pb, IID_PPV_ARGS(&sf), &cb)))
        for (int col = 0; col < 2; col++)
        {
            short r = (short)HRESULT_CODE(sf->CompareIDs(col, ca, cb));
            out(f(L"a_big (50000 bytes) / b_small (1 byte), column %d", col), r < 0 ? L"<" : r > 0 ? L">" : L"equal");
        }
}

// ---- comctl32
static HWND make(const wchar_t *cls, DWORD style, int w, int h)
{
    HWND x = CreateWindowExW(0, cls, L"", style, 0, 0, w, h, 0, 0, GetModuleHandleW(0), 0);
    if (!x) out(f(L"create %s", cls), f(L"error %u", GetLastError()));
    return x;
}
static int rectOf(HWND t, int i, RECT *r) { __try { return TabCtrl_GetItemRect(t, i, r); } __except (EXCEPTION_EXECUTE_HANDLER) { return -999; } }
static void tab()
{
    section = "TCM_GETITEMRECT";
    struct { const wchar_t *what; int w, h; DWORD style; } c[] = {{L"0x0", 0, 0, 0}, {L"40x30", 40, 30, 0}, {L"400x30", 400, 30, 0}, {L"0x0 TCS_VERTICAL", 0, 0, TCS_VERTICAL | TCS_MULTILINE}, {L"40x30 TCS_BUTTONS", 40, 30, TCS_BUTTONS}};
    for (auto &x : c)
    {
        HWND t = make(WC_TABCONTROLW, WS_POPUP | x.style, x.w, x.h);
        for (int i = 0; i < 3; i++) { TCITEMW it{}; it.mask = TCIF_TEXT; it.pszText = (LPWSTR)L"some text"; TabCtrl_InsertItem(t, i, &it); }
        for (int i : {0, 1, 2, 3, -1})
        {
            RECT r{-7, -7, -7, -7}; int ok = rectOf(t, i, &r); if (ok == -999) { out(f(L"control %s, tab %d of 3", x.what, i), L"access violation inside the control"); continue; }
            out(f(L"control %s, tab %d of 3", x.what, i), f(L"%d, %s", ok, r.left == -7 && r.right == -7 ? L"rect untouched" : IsRectEmpty(&r) ? L"rect empty" : L"rect filled"));
        }
        DestroyWindow(t);
    }
}
static void listview()
{
    section = "LVM_GETHEADER";
    struct { const wchar_t *what; DWORD style; } c[] = {{L"LVS_REPORT hidden", LVS_REPORT}, {L"LVS_REPORT visible", LVS_REPORT | WS_VISIBLE}, {L"LVS_ICON hidden", LVS_ICON}, {L"LVS_LIST hidden", LVS_LIST}, {L"LVS_REPORT|LVS_NOCOLUMNHEADER hidden", LVS_REPORT | LVS_NOCOLUMNHEADER}};
    for (auto &x : c)
    {
        HWND l = make(WC_LISTVIEWW, WS_POPUP | x.style, 300, 300);
        auto h = [&] { return wstring(ListView_GetHeader(l) ? L"header" : L"NULL"); };
        out(f(L"%s, after creation", x.what), h());
        LVCOLUMNW col{}; col.mask = LVCF_TEXT | LVCF_WIDTH; col.cx = 50; col.pszText = (LPWSTR)L"c"; ListView_InsertColumn(l, 0, &col);
        out(f(L"%s, after inserting a column", x.what), h());
        ShowWindow(l, SW_SHOWNA); out(f(L"%s, after ShowWindow", x.what), h());
        DestroyWindow(l);
    }
}
static HTREEITEM node(HWND t, HTREEITEM parent, const wchar_t *text)
{
    TVINSERTSTRUCTW i{}; i.hParent = parent; i.hInsertAfter = TVI_LAST; i.item.mask = TVIF_TEXT; i.item.pszText = (LPWSTR)text; return TreeView_InsertItem(t, &i);
}
static wstring hit(HWND t, int x, int y)
{
    TVHITTESTINFO h{}; h.pt = {x, y}; TreeView_HitTest(t, &h);
    return h.flags == TVHT_ONITEMLABEL ? L"ONITEMLABEL" : h.flags == TVHT_ONITEMRIGHT ? L"ONITEMRIGHT" : h.flags == TVHT_ONITEMINDENT ? L"ONITEMINDENT" : f(L"0x%x", h.flags);
}
static void treeview()
{
    section = "TreeView";
    HWND t = make(WC_TREEVIEWW, WS_POPUP | TVS_HASBUTTONS | TVS_EDITLABELS, 300, 300);
    HTREEITEM empty = node(t, TVI_ROOT, L""), full = node(t, TVI_ROOT, L"some text"), p = node(t, TVI_ROOT, L"parent"), q = node(t, TVI_ROOT, L"other"), ch = node(t, p, L"child"), ch2 = node(t, p, L"child2");
    out(L"TVM_SETINSERTMARK valid item", f(L"%d", (int)TreeView_SetInsertMark(t, full, FALSE)));
    out(L"TVM_SETINSERTMARK NULL (removes the mark)", f(L"%d", (int)TreeView_SetInsertMark(t, 0, FALSE)));
    out(L"TVM_SETINSERTMARK NULL again", f(L"%d", (int)TreeView_SetInsertMark(t, 0, FALSE)));
    for (auto n : {std::pair<const wchar_t *, HTREEITEM>{L"empty text", empty}, {L"some text", full}})
    {
        RECT r; TreeView_GetItemRect(t, n.second, &r, TRUE); int y = (r.top + r.bottom) / 2;
        out(f(L"text rectangle of node with %s, width", n.first), r.right > r.left ? (n.second == empty ? f(L"%d", r.right - r.left) : L"> 0") : L"0");
        out(f(L"hit at left edge of the text rectangle, %s", n.first), hit(t, r.left, y));
        for (int k : {1, 2, 3, 4, 5, 6}) out(f(L"hit %d px inside the right edge, %s", k, n.first), hit(t, r.right - k, y));
        out(f(L"hit at the right edge, %s", n.first), hit(t, r.right, y));
    }
    auto exp = [&] { return wstring(TreeView_GetItemState(t, p, TVIS_EXPANDED) & TVIS_EXPANDED ? L"expanded" : L"not expanded"); };
    out(L"TVM_EXPAND", f(L"%d", TreeView_Expand(t, p, TVE_EXPAND))); out(L"parent state", exp());
    TreeView_DeleteItem(t, ch); out(L"parent state after deleting one of two children", exp());
    TreeView_DeleteItem(t, ch2); out(L"parent state after deleting the last child", exp());
    node(t, p, L"new"); out(L"parent state after inserting a new child", exp()); (void)q;
    struct { const wchar_t *what; int kids, cChildren; } sets[] = {{L"no children left, cChildren I_CHILDRENCALLBACK", 0, I_CHILDRENCALLBACK}, {L"no children left, cChildren 0", 0, 0}, {L"no children left, cChildren 1", 0, 1}, {L"one child, cChildren I_CHILDRENCALLBACK", 1, I_CHILDRENCALLBACK}, {L"one child, cChildren 0", 1, 0}};
    for (auto &s : sets)
    {
        TreeView_DeleteAllItems(t); p = node(t, TVI_ROOT, L"parent"); ch = node(t, p, L"child"); TreeView_Expand(t, p, TVE_EXPAND); if (!s.kids) TreeView_DeleteItem(t, ch);
        TVITEMW it{}; it.mask = TVIF_CHILDREN; it.hItem = p; it.cChildren = s.cChildren; BOOL ok = TreeView_SetItem(t, &it);
        UINT st = TreeView_GetItemState(t, p, TVIS_EXPANDED | TVIS_EXPANDEDONCE);
        out(f(L"TVM_SETITEM on an expanded item, %s", s.what), f(L"%d, EXPANDED %d, EXPANDEDONCE %d", ok, !!(st & TVIS_EXPANDED), !!(st & TVIS_EXPANDEDONCE)));
    }
    DestroyWindow(t);
}
// ---- second layer: found when tests still failed after the first cause was removed
static wstring notes;
static LRESULT CALLBACK notifyProc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_NOTIFY)
    {
        int c = (int)((NMHDR *)b)->code;
        if (c == NM_RETURN) notes += L"NM_RETURN "; else if (c == LVN_ITEMACTIVATE) notes += L"LVN_ITEMACTIVATE "; else if (c == LVN_KEYDOWN) notes += L"LVN_KEYDOWN ";
    }
    return DefWindowProcW(w, m, a, b);
}
static void second()
{
    section = "TreeView text position";
    struct { const wchar_t *what; DWORD style; } c[] = {{L"no style", 0}, {L"HASBUTTONS", TVS_HASBUTTONS}, {L"HASLINES", TVS_HASLINES}, {L"LINESATROOT", TVS_LINESATROOT}, {L"HASLINES|LINESATROOT", TVS_HASLINES | TVS_LINESATROOT}, {L"HASBUTTONS|HASLINES|LINESATROOT", TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT}};
    for (auto &x : c) for (int img : {0, 1})
    {
        HWND t = make(WC_TREEVIEWW, WS_POPUP | x.style, 300, 300);
        if (img) TreeView_SetImageList(t, ImageList_Create(16, 16, ILC_COLOR32, 1, 1), TVSIL_NORMAL);
        HTREEITEM a = node(t, TVI_ROOT, L"text"), b = node(t, a, L"child"); TreeView_Expand(t, a, TVE_EXPAND);
        RECT r, l, k; TreeView_GetItemRect(t, a, &r, TRUE); TreeView_GetItemRect(t, a, &l, FALSE); TreeView_GetItemRect(t, b, &k, TRUE);
        wstring s; for (int i = 0; i < 6; i++) s += hit(t, i, r.top) + L" ";
        out(f(L"%s%s, indent / left of root text / left of child text / left of line", x.what, img ? L", image list" : L""), f(L"%d / %d / %d / %d", TreeView_GetIndent(t), r.left, k.left, l.left));
        out(f(L"%s%s, hit at x = 0..5 of the root line", x.what, img ? L", image list" : L""), s);
        DestroyWindow(t);
    }
    section = "ListView second layer";
    for (auto s : {std::pair<const wchar_t *, const wchar_t *>{L"empty text", L""}, {L"some text", L"some text"}}) for (DWORD vis : {0ul, (DWORD)WS_VISIBLE})
    {
        HWND l = make(WC_LISTVIEWW, WS_POPUP | LVS_REPORT | vis, 300, 300);
        LVCOLUMNW col{}; col.mask = LVCF_TEXT | LVCF_WIDTH; col.cx = 100; col.pszText = (LPWSTR)L"c"; ListView_InsertColumn(l, 0, &col);
        for (int i = 0; i < 3; i++) { LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = i; it.pszText = (LPWSTR)s.second; ListView_InsertItem(l, &it); }
        RECT b, t, n; ListView_GetItemRect(l, 1, &b, LVIR_BOUNDS); ListView_GetItemRect(l, 1, &t, LVIR_LABEL); ListView_GetItemRect(l, 1, &n, LVIR_ICON);
        wstring w = f(L"%s, %s", s.first, vis ? L"visible" : L"hidden");
        out(w + L": left of bounds / icon / label", f(L"%d / %d / %d", b.left, n.left, t.left));
        for (int x = b.left; x < b.left + 8; x++) { LVHITTESTINFO h{}; h.pt = {x, b.top}; int i = ListView_HitTest(l, &h); out(w + f(L": hit at x = %d of item 1", x), f(L"item %d flags 0x%x", i, h.flags)); }
        LVINSERTMARK m{sizeof m, LVIM_AFTER, 0, 0};
        out(w + L": LVM_SETINSERTMARK item 0", f(L"%d", (int)ListView_SetInsertMark(l, &m)));
        LVINSERTMARK g{sizeof g}; g.iItem = 77; int ok = (int)ListView_GetInsertMark(l, &g); out(w + L": LVM_GETINSERTMARK", f(L"%d, item %d, flags %d", ok, g.iItem, g.dwFlags));
        m.iItem = -1; m.dwFlags = 0; out(w + L": LVM_SETINSERTMARK item -1", f(L"%d", (int)ListView_SetInsertMark(l, &m)));
        DestroyWindow(l);
    }
    WNDCLASSW wc{}; wc.lpfnWndProc = notifyProc; wc.lpszClassName = L"notes"; wc.hInstance = GetModuleHandleW(0); RegisterClassW(&wc);
    for (int mode : {0, 1, 2, 3})
    {
        HWND p = CreateWindowExW(0, L"notes", L"", WS_POPUP, 0, 0, 400, 400, 0, 0, wc.hInstance, 0), l = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | LVS_REPORT, 0, 0, 300, 300, p, 0, wc.hInstance, 0);
        LVCOLUMNW col{}; col.mask = LVCF_TEXT | LVCF_WIDTH; col.cx = 100; col.pszText = (LPWSTR)L"c"; ListView_InsertColumn(l, 0, &col);
        for (int i = 0; i < 2; i++) { LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = i; it.pszText = (LPWSTR)L"t"; ListView_InsertItem(l, &it); }
        UINT st = (mode & 1 ? LVIS_SELECTED : 0) | (mode & 2 ? LVIS_FOCUSED : 0); if (st) ListView_SetItemState(l, 1, st, st);
        const wchar_t *w = mode == 0 ? L"nothing selected or focused" : mode == 1 ? L"selected, not focused" : mode == 2 ? L"focused, not selected" : L"selected and focused";
        out(f(L"%s: focused item", w), f(L"%d", ListView_GetNextItem(l, -1, LVNI_FOCUSED)));
        notes.clear(); SendMessageW(l, WM_KEYDOWN, VK_RETURN, 0); out(f(L"%s: notifications after VK_RETURN", w), notes.empty() ? L"none" : notes);
        DestroyWindow(p);
    }
    section = "Paths second layer";
    for (auto s : {L"c:h\\.\\", L"c:h\\..", L"c:.", L"c:..", L"c:a\\..\\b", L"c:\\h\\.\\", L"c:h", L"c:h\\.", L"h\\.\\", L"h\\.."})
    {
        wchar_t b[MAX_PATH] = L""; BOOL ok = PathCanonicalizeW(b, s); out(f(L"PathCanonicalizeW \"%s\"", s), f(L"%d \"%s\"", ok, b));
        b[0] = 0; HRESULT h = PathCchCanonicalizeEx(b, MAX_PATH, s, 0); out(f(L"PathCchCanonicalizeEx \"%s\"", s), f(L"0x%x \"%s\"", h, b));
    }
}
static void redraw()
{
    section = "WM_SETREDRAW"; HWND l = make(WC_LISTVIEWW, WS_POPUP | WS_VISIBLE, 100, 100);
    auto g = [&] { return wstring(GetPropW(l, L"SysSetRedraw") ? L"set" : L"not set"); };
    out(L"property SysSetRedraw at start", g()); SendMessageW(l, WM_SETREDRAW, FALSE, 0); out(L"property SysSetRedraw after FALSE", g());
    SendMessageW(l, WM_SETREDRAW, TRUE, 0); out(L"property SysSetRedraw after TRUE", g()); DestroyWindow(l);
    WNDCLASSW c{}; c.lpfnWndProc = DefWindowProcW; c.lpszClassName = L"plain"; c.hInstance = GetModuleHandleW(0); RegisterClassW(&c);
    for (auto w : {std::pair<const wchar_t *, HWND>{L"message-only window", HWND_MESSAGE}, {L"popup window", nullptr}})
    {
        l = CreateWindowExW(0, L"plain", L"", w.second ? WS_DISABLED : WS_POPUP, 0, 0, 50, 50, w.second, 0, c.hInstance, 0); ShowWindow(l, SW_SHOW);
        out(f(L"%s with DefWindowProc: SysSetRedraw at start", w.first), g()); SendMessageW(l, WM_SETREDRAW, FALSE, 0); out(f(L"%s with DefWindowProc: after FALSE, SysSetRedraw / WS_VISIBLE", w.first), g() + (IsWindowVisible(l) ? L" / visible" : L" / not visible"));
        SendMessageW(l, WM_SETREDRAW, TRUE, 0); out(f(L"%s with DefWindowProc: after TRUE, SysSetRedraw / WS_VISIBLE", w.first), g() + (IsWindowVisible(l) ? L" / visible" : L" / not visible")); DestroyWindow(l);
    }
}

// ---- kernelbase
static void paths()
{
    section = "PathCanonicalizeW";
    for (const wchar_t *p : {L"C:\\a\\..\\b", L"C:\\a\\.\\b", L"C:\\a\\.", L"C:\\a\\..", L"C:\\.", L"C:\\..", L"C:\\..\\a", L"C:\\a\\b\\..\\..\\..\\c", L"\\\\?\\C:\\a\\..\\b", L"\\\\?\\C:\\", L"\\\\?\\C:\\a",
         L"\\\\?\\C:", L"\\\\?\\C:\\..", L"\\\\?\\UNC\\server\\share\\a\\..\\b", L"\\\\?\\UNC\\server\\share", L"\\\\server\\share\\a\\..\\b", L"\\\\server\\share\\..", L"\\\\server\\share\\..\\..\\a", L"\\\\server\\..", L"\\a\\..\\..\\b",
         L"a\\..", L"a\\..\\b", L"a\\.", L".\\a", L"..\\a", L".", L"..", L"a\\b\\..\\..\\c", L"C:a\\..\\b", L"C:", L"", L"C:\\a.\\b", L"C:\\a..\\b", L"C:\\a...", L"C:\\...", L"C:\\a\\...\\b", L"C:\\a\\", L"C:\\a\\\\b", L"C:\\a/../b", L"C:\\a\\..\\", L"C:\\a\\.\\", L"\\", L"\\\\", L"\\\\.\\C:\\a\\.."})
    {
        wchar_t b[MAX_PATH + 300] = L"?"; BOOL r = PathCanonicalizeW(b, p); out(p, f(L"%d %s", r, b));
        wchar_t c[MAX_PATH + 300] = L"?"; HRESULT h = PathCchCanonicalizeEx(c, MAX_PATH, p, 0); section = "PathCchCanonicalizeEx"; out(p, f(L"0x%x %s", h, SUCCEEDED(h) ? c : L"")); section = "PathCanonicalizeW";
    }
    section = "PathIsRelativeW"; for (const wchar_t *p : {L"C:a", L"c:\\a", L"1:\\a", L".:a", L"\u00e9:a", L"\\a", L"a"}) out(p, f(L"%d", PathIsRelativeW(p)));
    section = "ExpandEnvironmentStringsW"; SetEnvironmentVariableW(L"ProbeVar", L"VALUE");
    for (const wchar_t *p : {L"%ProbeVar%", L"%none%", L"%none%ProbeVar%", L"%%ProbeVar%", L"%%%ProbeVar%", L"100%ProbeVar%", L"100% of %ProbeVar%", L"%none%none%", L"%ProbeVar"}) { wchar_t b[200]; ExpandEnvironmentStringsW(p, b, 200); out(p, b); }
    section = "SHParseDisplayName, simple item"; for (const wchar_t *p : {L"C:\\a<b", L"C:\\a*", L"C:\\a\x01", L"C:\\a:b", L"C:\\a\\..\\b", L"C:\\a.", L"C:\\a ", L"C:\\a"}) { PIDLIST_ABSOLUTE q = 0; static BindData b; b.d.dwFileAttributes = FILE_ATTRIBUTE_NORMAL; IBindCtx *c; CreateBindCtx(0, &c); BIND_OPTS o{sizeof o, 0, STGM_CREATE, 0}; c->SetBindOptions(&o); c->RegisterObjectParam((LPOLESTR)STR_FILE_SYS_BIND_DATA, &b); HRESULT h = SHParseDisplayName(p, c, &q, 0, 0); c->Release(); wchar_t t[MAX_PATH] = L""; if (q) SHGetPathFromIDListW(q, t); out(p, f(L"0x%08x %s", h, t)); }
    section = "PathCanonicalizeW";
    for (int n : {258, 259, 260, 261, 300})
    {
        wstring s = L"C:\\" + wstring(n - 3, 'a'); wchar_t b[1000] = L"?"; SetLastError(0); BOOL r = PathCanonicalizeW(b, s.c_str());
        out(f(L"path of %d characters", n), f(L"%d, error %u, %d characters", r, r ? 0 : GetLastError(), (int)wcslen(b)));
    }
}
static void messages()
{
    section = "FormatMessageW"; 
    for (int e : {2, 3, 5, 6, 32, 87, 183}) { wchar_t b[500] = L""; FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM, 0, e, MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), b, 500, 0); out(f(L"error %d", e), b); }
}
static void fileTimes()
{
    section = "SetFileTime"; wstring p = work + L"\\times.txt";
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    SYSTEMTIME s{2005, 6, 0, 3, 10, 0, 0, 0}; FILETIME t, c, a, w; SystemTimeToFileTime(&s, &t);
    out(L"set creation, access, write time to 2005-06-03", f(L"%d", SetFileTime(h, &t, &t, &t))); GetFileTime(h, &c, &a, &w); CloseHandle(h);
    auto y = [](FILETIME x) { SYSTEMTIME z; FileTimeToSystemTime(&x, &z); return z.wYear == 2005 ? L"2005" : L"other"; };
    out(L"creation time read back", y(c)); out(L"access time read back", y(a)); out(L"write time read back", y(w));
}

// ---- directory notifications
struct Watch
{
    HANDLE dir, port; OVERLAPPED ov{}; alignas(8) BYTE buf[16384]; DWORD filter;
    Watch(const wstring &p, DWORD flt) : filter(flt)
    {
        dir = CreateFileW(p.c_str(), FILE_LIST_DIRECTORY, 7, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, 0); ov.hEvent = CreateEventW(0, TRUE, FALSE, 0); arm();
    }
    void arm() { ResetEvent(ov.hEvent); ReadDirectoryChangesW(dir, buf, sizeof buf, FALSE, filter, 0, &ov, 0); }
    wstring collect()      // everything until 400 ms of silence, [..] = one completed read
    {
        wstring r; const wchar_t *n[] = {L"?", L"ADDED", L"REMOVED", L"MODIFIED", L"OLD_NAME", L"NEW_NAME"};
        while (WaitForSingleObject(ov.hEvent, 400) == WAIT_OBJECT_0)
        {
            DWORD k = 0; GetOverlappedResult(dir, &ov, &k, FALSE); r += L"["; if (!k) r += L"lost";
            for (BYTE *p = buf; k;) { auto *i = (FILE_NOTIFY_INFORMATION *)p; if (p != buf) r += L" "; r += n[i->Action < 6 ? i->Action : 0]; if (!i->NextEntryOffset) break; p += i->NextEntryOffset; }
            r += L"]"; arm();
        }
        return r.empty() ? L"none" : r;
    }
    ~Watch() { CancelIo(dir); DWORD k; GetOverlappedResult(dir, &ov, &k, TRUE); CloseHandle(dir); CloseHandle(ov.hEvent); }
};
static void notifications()
{
    section = "ReadDirectoryChangesW"; wstring d = work + L"\\watch"; CreateDirectoryW(d.c_str(), 0);
    struct { const wchar_t *n; DWORD v; } filters[] = {{L"SIZE", FILE_NOTIFY_CHANGE_SIZE}, {L"LAST_WRITE", FILE_NOTIFY_CHANGE_LAST_WRITE}, {L"SECURITY", FILE_NOTIFY_CHANGE_SECURITY}, {L"ATTRIBUTES", FILE_NOTIFY_CHANGE_ATTRIBUTES},
        {L"LAST_ACCESS", FILE_NOTIFY_CHANGE_LAST_ACCESS}, {L"CREATION", FILE_NOTIFY_CHANGE_CREATION}, {L"FILE_NAME", FILE_NOTIFY_CHANGE_FILE_NAME}, {L"all of Explorer++", 1 | 2 | 4 | 8 | 0x10 | 0x100}};
    auto open = [](const wstring &p, DWORD how) { return CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 7, 0, how, FILE_ATTRIBUTE_NORMAL, 0); };
    auto put = [](HANDLE h) { DWORD k; WriteFile(h, "data", 4, &k, 0); };
    struct { const wchar_t *n; bool exists; std::function<void(const wstring &)> act; } acts[] = {
        {L"create a file with ofstream and write once", false, [](auto &p) { std::ofstream s(p.c_str()); s << "data"; }},
        {L"create an empty file", false, [&](auto &p) { CloseHandle(open(p, CREATE_NEW)); }},
        {L"existing file: open, write once, close", true, [&](auto &p) { HANDLE h = open(p, OPEN_EXISTING); put(h); CloseHandle(h); }},
        {L"existing file: open, write 3 times, close", true, [&](auto &p) { HANDLE h = open(p, OPEN_EXISTING); put(h); put(h); put(h); CloseHandle(h); }},
        {L"existing file: truncate (CREATE_ALWAYS)", true, [&](auto &p) { CloseHandle(open(p, CREATE_ALWAYS)); }},
        {L"existing file: read only", true, [&](auto &p) { HANDLE h = open(p, OPEN_EXISTING); char c[4]; DWORD k; ReadFile(h, c, 4, &k, 0); CloseHandle(h); }},
        {L"existing file: set read-only attribute", true, [](auto &p) { SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_READONLY); }},
        {L"delete", true, [](auto &p) { DeleteFileW(p.c_str()); }}};
    int n = 0;
    for (auto &a : acts) for (auto &x : filters)
    {
        wstring p = d + f(L"\\item%d", n++); if (a.exists) { std::ofstream(p.c_str()) << "previous content"; Sleep(30); }
        Watch w(d, x.v); a.act(p); out(f(L"%s, filter %s", a.n, x.n), w.collect()); SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(p.c_str());
    }
}

// ---- C runtime
static void crt(const wchar_t *dll)
{
    section = "fclose"; HMODULE m = LoadLibraryW(dll);
    auto g = [&](const char *n) { return (void *)GetProcAddress(m, n); };
    auto fo = (FILE * (__cdecl *)(const char *, const char *))g("fopen"); auto fw = (size_t(__cdecl *)(const void *, size_t, size_t, FILE *))g("fwrite"); auto fr = (size_t(__cdecl *)(void *, size_t, size_t, FILE *))g("fread");
    auto fc = (int(__cdecl *)(FILE *))g("fclose"); auto fe = (int(__cdecl *)(FILE *))g("ferror"); auto ce = (void(__cdecl *)(FILE *))g("clearerr"); auto fn = (int(__cdecl *)(FILE *))g("_fileno"); auto cl = (int(__cdecl *)(int))g("_close"); auto ff = (int(__cdecl *)(FILE *))g("fflush");
    char p[MAX_PATH]; WideCharToMultiByte(CP_ACP, 0, (work + L"\\crt.txt").c_str(), -1, p, MAX_PATH, 0, 0);
    FILE *x = fo(p, "w"); fw("abc", 1, 3, x); out(f(L"%s: normal write", dll), f(L"fclose %d", fc(x)));
    x = fo(p, "r"); int n = (int)fw("abc", 1, 3, x), e = fe(x) != 0; out(f(L"%s: write to a stream opened with r", dll), f(L"fwrite %d, ferror %d, fclose %d", n, e, fc(x)));
    x = fo(p, "r"); fw("abc", 1, 3, x); ce(x); out(f(L"%s: the same, clearerr before fclose", dll), f(L"fclose %d", fc(x)));
    char b[4]; x = fo(p, "w"); n = (int)fr(b, 1, 3, x); e = fe(x) != 0; out(f(L"%s: read from a stream opened with w", dll), f(L"fread %d, ferror %d, fclose %d", n, e, fc(x)));
    // an error that happens while fclose writes the buffer: the descriptor now belongs to a read-only file, writing fails and closing succeeds
    auto d2 = (int(__cdecl *)(int, int))g("_dup2"); FILE *ro = fo(p, "r"); char p2[MAX_PATH]; strcpy_s(p2, p); strcat_s(p2, "2");
    x = fo(p2, "w"); n = (int)fw("abc", 1, 3, x); d2(fn(ro), fn(x)); int c1 = fc(x); out(f(L"%s: buffered data cannot be written inside fclose", dll), f(L"fwrite %d, fclose %d", n, c1)); fc(ro);
    if (wcscmp(dll, L"msvcrt.dll") == 0)      // the invalid descriptor would stop a ucrt program
    {
        x = fo(p, "w"); fw("abc", 1, 3, x); cl(fn(x)); n = ff(x); out(f(L"%s: descriptor closed, fflush fails", dll), f(L"fflush %d, fclose %d", n, fc(x)));
    }
}

// ---- keyboard
static void keys()
{
    section = "GetKeyNameTextW";
    for (int v : {VK_ADD, VK_SUBTRACT, VK_MULTIPLY, VK_DIVIDE, VK_NUMPAD5, VK_F5, VK_DELETE, VK_RETURN, VK_LEFT}) out(f(L"MapVirtualKey(0x%02x, VK_TO_VSC)", v), f(L"0x%x", MapVirtualKeyW(v, MAPVK_VK_TO_VSC)));
    for (int s = 1; s < 0x200; s++) { if ((s & 0xff) > 0x58) continue; wchar_t b[100] = L""; int r = GetKeyNameTextW(s << 16, b, 100); out(f(L"scan code 0x%03x", s), f(L"%d \"%s\"", r, b)); }
}

// ---- shell32: drop target
struct Data : IDataObject
{
    CLIPFORMAT cf; Data(const wchar_t *n) : cf(n ? (CLIPFORMAT)RegisterClipboardFormatW(n) : CF_HDROP) {}
    HRESULT __stdcall QueryInterface(REFIID r, void **p) override { if (r == IID_IUnknown || r == IID_IDataObject) { *p = this; return S_OK; } *p = 0; return E_NOINTERFACE; }
    ULONG __stdcall AddRef() override { return 2; }
    ULONG __stdcall Release() override { return 1; }
    bool has(FORMATETC *x) { return x->cfFormat == cf && (x->tymed & TYMED_HGLOBAL); }
    HRESULT __stdcall GetData(FORMATETC *x, STGMEDIUM *m) override
    {
        if (!has(x)) return DV_E_FORMATETC;
        size_t size = 4096; *m = {}; m->tymed = TYMED_HGLOBAL; m->hGlobal = GlobalAlloc(GHND, size); BYTE *p = (BYTE *)GlobalLock(m->hGlobal);
        if (cf == CF_HDROP) { auto *d = (DROPFILES *)p; d->pFiles = sizeof *d; d->fWide = TRUE; wcscpy_s((wchar_t *)(d + 1), 200, (work + L"\\a_big").c_str()); }
        else { auto *g = (FILEGROUPDESCRIPTORW *)p; g->cItems = 1; wcscpy_s(g->fgd[0].cFileName, L"virtual.txt"); }
        GlobalUnlock(m->hGlobal); return S_OK;
    }
    HRESULT __stdcall GetDataHere(FORMATETC *, STGMEDIUM *) override { return E_NOTIMPL; }
    HRESULT __stdcall QueryGetData(FORMATETC *x) override { return has(x) ? S_OK : DV_E_FORMATETC; }
    HRESULT __stdcall GetCanonicalFormatEtc(FORMATETC *, FORMATETC *o) override { o->ptd = 0; return DATA_S_SAMEFORMATETC; }
    HRESULT __stdcall SetData(FORMATETC *, STGMEDIUM *, BOOL) override { return E_NOTIMPL; }
    HRESULT __stdcall EnumFormatEtc(DWORD, IEnumFORMATETC **e) override { FORMATETC x{cf, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL}; return SHCreateStdEnumFmtEtc(1, &x, e); }
    HRESULT __stdcall DAdvise(FORMATETC *, DWORD, IAdviseSink *, DWORD *) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT __stdcall DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT __stdcall EnumDAdvise(IEnumSTATDATA **) override { return OLE_E_ADVISENOTSUPPORTED; }
};
static void drop()
{
    section = "IDropTarget"; PIDLIST_ABSOLUTE p = real(work.c_str()); IShellFolder *sf = 0; IDropTarget *t = 0;
    HRESULT h = SHBindToObject(0, p, 0, IID_PPV_ARGS(&sf)); if (SUCCEEDED(h)) h = sf->CreateViewObject(0, IID_PPV_ARGS(&t));
    if (FAILED(h)) { out(L"drop target of a folder", f(L"0x%08x", h)); return; }
    for (auto c : {std::pair<const wchar_t *, const wchar_t *>{L"FileGroupDescriptorW", CFSTR_FILEDESCRIPTORW}, {L"CF_HDROP", nullptr}, {L"unknown format", L"probe-format"}})
    {
        Data d(c.second); DWORD e = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK; h = t->DragEnter(&d, MK_LBUTTON, {0, 0}, &e); t->DragLeave();
        out(f(L"DragEnter with %s", c.first), f(L"0x%x, effect %s", h, e ? L"allowed" : L"none"));
    }
}
static void registry()
{
    section = "registry";
    for (const wchar_t *k : {L".exe", L"exefile", L"exefile\\DefaultIcon", L"exefile\\shell\\open\\command", L".txt"}) { wchar_t b[300] = L""; DWORD n = sizeof b; LSTATUS r = RegGetValueW(HKEY_CLASSES_ROOT, k, 0, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, 0, b, &n); out(f(L"HKCR\\%s", k), f(L"%d %s", r, b)); }
}
int wmain(int c, wchar_t **v)
{
    wchar_t full[MAX_PATH]; GetFullPathNameW(v[1], MAX_PATH, full, 0); work = full; CreateDirectoryW(full, 0);
    OleInitialize(0); INITCOMMONCONTROLSEX i{sizeof i, ICC_WIN95_CLASSES}; InitCommonControlsEx(&i);
    tab(); listview(); treeview(); second(); redraw(); compareIds(); paths(); messages(); fileTimes(); crt(L"msvcrt.dll"); crt(L"ucrtbase.dll"); keys(); drop(); registry(); notifications();
    return 0;
}
