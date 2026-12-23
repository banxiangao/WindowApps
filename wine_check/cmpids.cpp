// When does Windows treat a folder item and a file item with the same path as equal? Usage: cmpids.exe WORK_DIR
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <string>
#pragma comment(lib, "shell32")
#pragma comment(lib, "ole32")
using std::wstring;
struct Fsb : IFileSystemBindData
{
    WIN32_FIND_DATAW d{};
    HRESULT __stdcall QueryInterface(REFIID r, void **p) override { if (r == IID_IUnknown || r == __uuidof(IFileSystemBindData)) { *p = this; return S_OK; } *p = 0; return E_NOINTERFACE; }
    ULONG __stdcall AddRef() override { return 2; } ULONG __stdcall Release() override { return 1; }
    HRESULT __stdcall SetFindData(const WIN32_FIND_DATAW *x) override { d = *x; return S_OK; } HRESULT __stdcall GetFindData(WIN32_FIND_DATAW *x) override { *x = d; return S_OK; }
};
static PIDLIST_ABSOLUTE made(const wstring &p, WIN32_FIND_DATAW d)
{
    Fsb *b = new Fsb; b->d = d; IBindCtx *c; CreateBindCtx(0, &c); BIND_OPTS o{sizeof o, 0, STGM_CREATE, 0}; c->SetBindOptions(&o); c->RegisterObjectParam((LPOLESTR)STR_FILE_SYS_BIND_DATA, b);
    PIDLIST_ABSOLUTE q = 0; SHParseDisplayName(p.c_str(), c, &q, 0, 0); c->Release(); return q;
}
static PIDLIST_ABSOLUTE real(const wstring &p) { PIDLIST_ABSOLUTE q = 0; SHParseDisplayName(p.c_str(), 0, &q, 0, 0); return q; }
static WIN32_FIND_DATAW attr(DWORD a, bool filled) { WIN32_FIND_DATAW d{}; d.dwFileAttributes = a; if (filled) { SYSTEMTIME s{2020, 5, 0, 6, 7, 8, 10, 0}; SystemTimeToFileTime(&s, &d.ftLastWriteTime); d.ftCreationTime = d.ftLastAccessTime = d.ftLastWriteTime; if (!(a & 16)) d.nFileSizeLow = 1234; } return d; }
static void show(const char *n, PIDLIST_ABSOLUTE p) { if (!p) { printf("item\t%s\tnone\n", n); return; } BYTE *b = (BYTE *)ILFindLastID(p); int k = *(USHORT *)b; printf("item\t%s\t", n); for (int i = 0; i < k; i++) printf("%02x", b[i]); printf("\n"); }
static void cmp(const char *n, PIDLIST_ABSOLUTE a, PIDLIST_ABSOLUTE b)
{
    if (!a || !b) { printf("compare\t%s\tno pidl\n", n); return; } IShellFolder *d; SHGetDesktopFolder(&d); IShellFolder *f = 0; SHBindToParent(a, IID_PPV_ARGS(&f), 0);
    auto c = [](HRESULT h) { short r = (short)HRESULT_CODE(h); return r < 0 ? "<" : r > 0 ? ">" : "equal"; };
    printf("compare\t%s\tdesktop %s, canonical %s, parent %s, reversed %s\n", n, c(d->CompareIDs(0, a, b)), c(d->CompareIDs(SHCIDS_CANONICALONLY, a, b)), f ? c(f->CompareIDs(0, ILFindLastID(a), ILFindLastID(b))) : "-", c(d->CompareIDs(0, b, a))); fflush(stdout);
}
static void mk(const wstring &p, bool folder, const char *text = "") { if (folder) { CreateDirectoryW(p.c_str(), 0); return; } HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); DWORD k; WriteFile(h, text, (DWORD)strlen(text), &k, 0); CloseHandle(h); }
static void rm(const wstring &p) { DeleteFileW(p.c_str()); RemoveDirectoryW(p.c_str()); }
int wmain(int, wchar_t **v)
{
    OleInitialize(0); wchar_t full[MAX_PATH]; GetFullPathNameW(v[1], MAX_PATH, full, 0); CreateDirectoryW(full, 0); wstring d = wstring(full) + L"\\", t = d + L"t", a = d + L"a", b = d + L"b";
    mk(t, true); auto dir1 = real(t), dir1b = real(t); rm(t); Sleep(2100); mk(t, true); auto dir2 = real(t); rm(t); mk(t, false, "abc"); auto file1 = real(t); Sleep(2100); mk(t, false, "abcdefgh"); auto file2 = real(t); rm(t); mk(t, false, "abc"); auto file3 = real(t); rm(t);
    auto sd = made(t, attr(16, false)), sf = made(t, attr(128, false)), sdf = made(t, attr(16, true)), sff = made(t, attr(128, true)), s0 = made(t, attr(0, false)); auto simple = SHSimpleIDListFromPath(t.c_str());
    show("real folder", dir1); show("real file", file1); show("made folder, no times", sd); show("made file, no times", sf); show("made folder, times", sdf); show("made file, times and size", sff); show("made, attributes 0", s0); show("SHSimpleIDListFromPath", simple);
    cmp("real folder / the same folder parsed again", dir1, dir1b); cmp("real folder / folder deleted and created again", dir1, dir2); cmp("real folder / real file", dir1, file1); cmp("real file / same file, other size and time", file1, file2); cmp("real file / file deleted and created again", file1, file3);
    cmp("made folder / made file, no times", sd, sf); cmp("made folder / made file, times", sdf, sff); cmp("made folder no times / made folder times", sd, sdf); cmp("made file no times / made file times", sf, sff);
    cmp("real folder / made file, no times", dir1, sf); cmp("real folder / made file, times", dir1, sff); cmp("real folder / made folder, times", dir1, sdf); cmp("real file / made folder, no times", file1, sd); cmp("real file / made folder, times", file1, sdf); cmp("real file / made file, times", file1, sff);
    cmp("real folder / SHSimpleIDListFromPath", dir1, simple); cmp("real file / SHSimpleIDListFromPath", file1, simple);
    mk(b, true); mk(a, false); auto rb = real(b), ra = real(a); auto mb = made(b, attr(16, false)), ma = made(a, attr(128, false)); auto mbt = made(b, attr(16, true)), mat = made(a, attr(128, true)); rm(a); rm(b);
    cmp("order: real folder b / real file a", rb, ra); cmp("order: made folder b / made file a, no times", mb, ma); cmp("order: made folder b / made file a, times", mbt, mat); cmp("order: real folder b / made file a", rb, ma); cmp("order: made folder b / real file a", mb, ra);
    auto drive = real(L"C:\\"); show("C drive", drive); return 0;
}
