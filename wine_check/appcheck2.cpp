// Second set of questions behind the project tests that fail only under Wine. Each line: id <TAB> answer.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mswsock.h>
#include <windows.h>
#include <psapi.h>
#include <shlwapi.h>
#include <pathcch.h>
#include <winioctl.h>
#include <cstdio>
#include <io.h>
#include <cstdarg>
#include <string>
#include <thread>
#include <vector>
#pragma comment(lib, "ws2_32")
#pragma comment(lib, "mswsock")
#pragma comment(lib, "shlwapi")
#pragma comment(lib, "pathcch")
#pragma comment(lib, "advapi32")
#pragma comment(lib, "user32")
using std::wstring; using std::string;
static wstring D; static FILE *O;
static void out(const char *id, const char *f, ...) { va_list a; va_start(a, f); fprintf(O, "%s\t", id); vfprintf(O, f, a); fprintf(O, "\n"); fflush(O); va_end(a); }
static string er(BOOL ok, DWORD e) { return ok ? "ok" : "error " + std::to_string(e); }
static string show(const wchar_t *s) { string r; for (; *s; s++) { char b[12]; if (*s < 32 || *s > 126) sprintf_s(b, "<%04x>", *s); else sprintf_s(b, "%c", *s); r += b; } return r; }

// --- console: a cancelled read, then another read ---
static void keys(HANDLE in, const wchar_t *s) { for (; *s; s++) for (int d : {1, 0}) { INPUT_RECORD r = {}; DWORD n; r.EventType = KEY_EVENT; r.Event.KeyEvent.bKeyDown = d; r.Event.KeyEvent.wRepeatCount = 1; r.Event.KeyEvent.wVirtualKeyCode = *s == '\r' ? VK_RETURN : *s - 32; r.Event.KeyEvent.uChar.UnicodeChar = *s; WriteConsoleInputW(in, &r, 1, &n); } }
struct Read { HANDLE h; bool file; BOOL ok = 0; DWORD err = 0, n = 0; wchar_t w[32] = {}; std::thread t; HANDLE th = 0;
    void go() { t = std::thread([this] { SetLastError(0); if (file) { char b[32] = {}; ok = ReadFile(h, b, 31, &n, 0); for (int i = 0; i < 32; i++) w[i] = (unsigned char)b[i]; } else ok = ReadConsoleW(h, w, 31, &n, 0); err = GetLastError(); }); th = t.native_handle(); }
    bool wait(DWORD ms) { return WaitForSingleObject(th, ms) == WAIT_OBJECT_0; }
    string res() { return er(ok, err) + ", " + std::to_string(n) + " characters \"" + show(w) + "\""; } };
static void cancel(const char *id, HANDLE in, DWORD mode, bool file, int how, bool do_cancel, const wchar_t *k1, const wchar_t *k2) {
    SetConsoleMode(in, mode); FlushConsoleInputBuffer(in); Read *a = new Read{in, file}, *b = new Read{in, file}; string s;
    if (do_cancel) { a->go(); Sleep(300); SetLastError(0); BOOL c = how ? CancelSynchronousIo(a->th) : CancelIoEx(in, 0); s = string(how ? "CancelSynchronousIo " : "CancelIoEx ") + er(c, GetLastError());
        if (!a->wait(2000)) { out(id, "%s; the first read did not end", s.c_str()); keys(in, L"z\r"); a->wait(2000); a->t.detach(); FlushConsoleInputBuffer(in); return; } a->t.join(); s += "; first read: " + a->res(); }
    b->go(); Sleep(200); keys(in, k1); if (b->wait(2000)) { b->t.join(); s += "; second read after \"" + show(k1) + "\": " + b->res(); }
    else { s += "; second read after \"" + show(k1) + "\": nothing within 2 s"; keys(in, k2); if (b->wait(2000)) { b->t.join(); s += ", after \"" + show(k2) + "\": " + b->res(); } else { s += ", still nothing after \"" + show(k2) + "\""; b->t.detach(); } }
    DWORD left = 0; GetNumberOfConsoleInputEvents(in, &left); out(id, "%s", s.c_str());
}
static void console() {
    FreeConsole(); if (!AllocConsole()) { out("console", "AllocConsole error %lu", GetLastError()); return; }
    HANDLE in = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, 0, 0); DWORD m = 0; if (in == INVALID_HANDLE_VALUE || !GetConsoleMode(in, &m)) { out("console", "no CONIN$, error %lu", GetLastError()); return; }
    DWORD line = ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT, chr = 0;
    cancel("console.line.readconsole.no_cancel", in, line, false, 0, false, L"q\r", L"r\r"); cancel("console.line.readconsole.cancelioex", in, line, false, 0, true, L"q\r", L"r\r");
    cancel("console.line.readconsole.cancelsync", in, line, false, 1, true, L"q\r", L"r\r"); cancel("console.line.readfile.cancelioex", in, line, true, 0, true, L"q\r", L"r\r");
    cancel("console.line.readfile.cancelsync", in, line, true, 1, true, L"q\r", L"r\r"); cancel("console.char.readconsole.no_cancel", in, chr, false, 0, false, L"q", L"r");
    cancel("console.char.readconsole.cancelioex", in, chr, false, 0, true, L"q", L"r"); cancel("console.char.readfile.cancelsync", in, chr, true, 1, true, L"q", L"r");
    // the key arrives while no read is pending
    SetConsoleMode(in, line); FlushConsoleInputBuffer(in); Read *a = new Read{in, false}; a->go(); Sleep(300); CancelIoEx(in, 0); if (a->wait(2000)) { a->t.join(); keys(in, L"q\r"); Sleep(300); DWORD n = 0; GetNumberOfConsoleInputEvents(in, &n); out("console.key_after_cancel", "%lu events in the buffer (4 were written)", n); } else a->t.detach();
    FreeConsole();
}
// --- memory counters ---
static void memory() {
    for (DWORD cb : {(DWORD)sizeof(PROCESS_MEMORY_COUNTERS), (DWORD)sizeof(PROCESS_MEMORY_COUNTERS_EX), (DWORD)sizeof(PROCESS_MEMORY_COUNTERS_EX) - 1, (DWORD)sizeof(PROCESS_MEMORY_COUNTERS_EX) + 16, (DWORD)sizeof(PROCESS_MEMORY_COUNTERS) - 1}) for (int k : {0, 1}) {
        struct { PROCESS_MEMORY_COUNTERS_EX p; BYTE more[64]; } u; memset(&u, 0xcc, sizeof u); SetLastError(0); BOOL r = (k ? K32GetProcessMemoryInfo : GetProcessMemoryInfo)(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&u, cb); DWORD e = GetLastError();
        char id[80]; sprintf_s(id, "memoryinfo.%s.size%lu", k ? "K32" : "psapi", cb); out(id, "%s, cb %lu, PagefileUsage %s, PrivateUsage %s", er(r, e).c_str(), r ? u.p.cb : 0, !r ? "-" : u.p.PagefileUsage ? "set" : "0", u.p.PrivateUsage == (SIZE_T)0xccccccccccccccccull ? "NOT TOUCHED" : !u.p.PrivateUsage ? "0" : u.p.PrivateUsage == u.p.PagefileUsage ? "equal to PagefileUsage" : "other value"); }
    for (void *p : {(void *)~(ULONG_PTR)0, (void *)0x7fffffff0000, (void *)0x800000000000, (void *)0xffff800000000000, (void *)0x10000, (void *)0}) { char id[80]; sprintf_s(id, "badpointer.%p", p); BOOL a, b, c; DWORD x, y, z, w; SetLastError(0); a = VirtualFree(p, 0, MEM_RELEASE); x = GetLastError(); SetLastError(0); b = VirtualLock(p, 4096); y = GetLastError(); SetLastError(0); c = VirtualProtect(p, 4096, PAGE_READONLY, &w); z = GetLastError();
        MEMORY_BASIC_INFORMATION m; SetLastError(0); SIZE_T q = VirtualQuery(p, &m, sizeof m); DWORD qe = GetLastError(); SetLastError(0); BOOL d = VirtualFree(p, 4096, MEM_DECOMMIT); DWORD de = GetLastError(); out(id, "VirtualFree %s, decommit %s, VirtualLock %s, VirtualProtect %s, VirtualQuery %s", er(a, x).c_str(), er(d, de).c_str(), er(b, y).c_str(), er(c, z).c_str(), er(q != 0, qe).c_str()); }
}
// --- paths ---
static void paths() {
    for (const wchar_t *p : {L"\\\\?\\UNC\\server\\share\\dir", L"\\\\?\\UNC\\server\\share", L"\\\\?\\unc\\server\\share\\dir", L"\\\\?\\UNC\\server", L"\\\\?\\C:\\dir", L"\\\\?\\C:", L"\\\\?\\C:dir", L"\\\\.\\C:\\dir", L"\\\\?\\Volume{01234567-89ab-cdef-0123-456789abcdef}\\dir", L"\\\\server\\share\\dir", L"\\\\server\\share", L"\\\\server\\", L"\\\\server", L"\\\\", L"C:\\dir", L"C:dir", L"C:", L"\\dir", L"dir", L""}) {
        const wchar_t *r = PathSkipRootW(p), *e = 0; HRESULT h = PathCchSkipRoot(p, &e); char a[200]; WideCharToMultiByte(CP_ACP, 0, p, -1, a, 200, 0, 0); const char *ra = PathSkipRootA(a);
        out(("skiproot." + show(p)).c_str(), "PathSkipRootW %s, A %s, PathCchSkipRoot %08lx %s", r ? ("\"" + show(r) + "\"").c_str() : "NULL", ra ? (string("\"") + ra + "\"").c_str() : "NULL", h, h == S_OK ? show(e).c_str() : "-"); }
}
// --- symbolic links ---
static void links() {
    SetCurrentDirectoryW(D.c_str());
    for (const wchar_t *t : {L"C:missing", L"missing", L"dir/missing", L"\\missing", L"/missing", L"C:\\missing", L"C:/missing", L"..\\missing", L".\\missing", L"C:", L"missing.", L"a\\..\\missing"}) for (DWORD fl : {0u, 1u}) {
        wstring l = D + L"\\link"; SetLastError(0); BOOL r = CreateSymbolicLinkW(l.c_str(), t, fl | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE); DWORD e = GetLastError(); string s = er(r, e);
        if (r) { HANDLE h = CreateFileW(l.c_str(), FILE_READ_ATTRIBUTES, 7, 0, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, 0); static BYTE b[16384]; DWORD n = 0; SetLastError(0); BOOL q = DeviceIoControl(h, FSCTL_GET_REPARSE_POINT, 0, 0, b, sizeof b, &n, 0); if (!q) s += ", read " + er(q, GetLastError());
            else { WORD *w = (WORD *)(b + 8); ULONG f = *(ULONG *)(b + 16); wchar_t *pb = (wchar_t *)(b + 20); s += ", flags " + std::to_string(f) + ", substitute \"" + show(wstring(pb + w[0] / 2, w[1] / 2).c_str()) + "\", print \"" + show(wstring(pb + w[2] / 2, w[3] / 2).c_str()) + "\""; } CloseHandle(h); }
        out(("symlink." + string(fl ? "dir." : "file.") + show(t)).c_str(), "%s", s.c_str()); fl ? RemoveDirectoryW(l.c_str()) : DeleteFileW(l.c_str()); }
    // rename a directory while something below it is open
    wstring a = D + L"\\anc", p = a + L"\\par", f = p + L"\\f.txt", to = D + L"\\anc2"; CreateDirectoryW(a.c_str(), 0); CreateDirectoryW(p.c_str(), 0); CloseHandle(CreateFileW(f.c_str(), GENERIC_WRITE, 7, 0, CREATE_ALWAYS, 0, 0));
    for (int k = 0; k < 3; k++) { HANDLE h = k == 2 ? 0 : CreateFileW(k ? f.c_str() : p.c_str(), GENERIC_READ, 7, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, 0); SetLastError(0); BOOL r = MoveFileW(a.c_str(), to.c_str()); DWORD e = GetLastError(); out(k == 2 ? "rename_directory.nothing_open" : k ? "rename_directory.file_below_open" : "rename_directory.directory_below_open", "%s", er(r, e).c_str()); if (h) CloseHandle(h); if (r) MoveFileW(to.c_str(), a.c_str()); }
}
// --- TransmitFile to a peer that goes away ---
static void transmit(const char *id, DWORD size, bool reset, bool port_used) {
    wstring f = D + L"\\big.bin"; HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 7, 0, CREATE_ALWAYS, 0, 0); std::vector<char> v(1 << 20, 'x'); DWORD n; for (DWORD i = 0; i < size; i += n) WriteFile(h, v.data(), min((DWORD)v.size(), size - i), &n, 0); CloseHandle(h);
    h = CreateFileW(f.c_str(), GENERIC_READ, 7, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0);
    SOCKET l = socket(AF_INET, SOCK_STREAM, 0), c = socket(AF_INET, SOCK_STREAM, 0), s; sockaddr_in a = {}; int z = sizeof a; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); bind(l, (sockaddr *)&a, z); listen(l, 1); getsockname(l, (sockaddr *)&a, &z); connect(c, (sockaddr *)&a, z); s = accept(l, 0, 0);
    HANDLE port = port_used ? CreateIoCompletionPort((HANDLE)s, 0, 5, 1) : 0; OVERLAPPED o = {}; if (!port) o.hEvent = CreateEventW(0, 1, 0, 0);
    WSASetLastError(0); BOOL r = TransmitFile(s, h, 0, 0, &o, 0, 0); int e = WSAGetLastError(); string t = r ? "at once" : e == WSA_IO_PENDING ? "pending" : "error " + std::to_string(e); char b[10]; recv(c, b, 10, 0); if (reset) { linger g = {1, 0}; setsockopt(c, SOL_SOCKET, SO_LINGER, (char *)&g, sizeof g); } closesocket(c);
    if (port) { ULONG_PTR k; OVERLAPPED *q = 0; DWORD m = 0; SetLastError(0); BOOL w = GetQueuedCompletionStatus(port, &m, &k, &q, 5000); DWORD x = GetLastError(); t += q ? (w ? ", packet ok" : ", packet error " + std::to_string(x)) : ", NO packet within 5 s"; }
    else { DWORD w = WaitForSingleObject(o.hEvent, 5000); DWORD m = 0, fl = 0; if (w) t += ", event not set within 5 s"; else { BOOL g = WSAGetOverlappedResult(s, &o, &m, 0, &fl); t += g ? ", ok" : ", error " + std::to_string(WSAGetLastError()); } }
    out(id, "%s", t.c_str()); closesocket(s); closesocket(l); CloseHandle(h);
}
int wmain(int c, wchar_t **v) {
    O = _fdopen(_dup(1), "w"); D = c > 1 ? v[1] : L"C:\\appcheck"; CreateDirectoryW(D.c_str(), 0); WSADATA w; WSAStartup(0x202, &w);
    memory(); paths(); links();
    transmit("transmitfile.small.close", 1000, false, true); transmit("transmitfile.32M.close", 32 << 20, false, true); transmit("transmitfile.32M.reset", 32 << 20, true, true); transmit("transmitfile.32M.close.event", 32 << 20, false, false); transmit("transmitfile.32M.reset.event", 32 << 20, true, false);
    console(); out("end", "1"); fflush(O); TerminateProcess(GetCurrentProcess(), 0);
}
