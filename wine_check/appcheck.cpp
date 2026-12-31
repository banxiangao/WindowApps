// Small questions behind the project tests that fail only under Wine. Each line: id <TAB> answer. The same program runs on Windows and under Wine.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mswsock.h>
#include <windows.h>
#include <winternl.h>
#include <sddl.h>
#include <aclapi.h>
#include <wincrypt.h>
#include <winioctl.h>
#include <cstdio>
#include <cstdarg>
#include <string>
#include <vector>
#pragma comment(lib, "ws2_32") 
#pragma comment(lib, "advapi32")
#pragma comment(lib, "crypt32")
#pragma comment(lib, "user32")
using std::wstring;
static wstring D;
static void out(const char *id, const char *f, ...) { va_list a; va_start(a, f); printf("%s\t", id); vprintf(f, a); printf("\n"); fflush(stdout); va_end(a); }
static wstring P(const wchar_t *n) { return D + L"\\" + n; }
static void put(const wstring &p, DWORD attr = 0, const char *t = "0123456789") { HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 7, 0, CREATE_ALWAYS, attr ? attr : FILE_ATTRIBUTE_NORMAL, 0); DWORD n; if (h != INVALID_HANDLE_VALUE) { WriteFile(h, t, (DWORD)strlen(t), &n, 0); CloseHandle(h); } }
static const char *rs(int r) { static char b[40]; DWORD e = GetLastError(); if (r) return "ok"; sprintf_s(b, "error %lu", e); return b; }
#define R(call) rs((SetLastError(0), (call)) ? 1 : 0)
static HANDLE op(const wstring &p, DWORD acc, DWORD share, DWORD disp, DWORD fl = 0) { SetLastError(0); return CreateFileW(p.c_str(), acc, share, 0, disp, fl, 0); }
static void opr(const char *id, const wstring &p, DWORD acc, DWORD share, DWORD disp, DWORD fl = 0) { HANDLE h = op(p, acc, share, disp, fl); DWORD e = GetLastError(); out(id, "%d err %lu", h != INVALID_HANDLE_VALUE, e); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }

typedef NTSTATUS (NTAPI *PSet)(HANDLE, IO_STATUS_BLOCK *, void *, ULONG, int);
typedef NTSTATUS (NTAPI *PDir)(HANDLE, HANDLE, void *, void *, IO_STATUS_BLOCK *, void *, ULONG, int, BOOLEAN, UNICODE_STRING *, BOOLEAN);
template <class T> static T nt(const char *n) { return (T)(void *)GetProcAddress(GetModuleHandleW(L"ntdll"), n); }

// --- network ---
static void disconnect(const char *id, bool skip, bool peer_first) {
    SOCKET l = socket(AF_INET, SOCK_STREAM, 0), c = WSASocketW(AF_INET, SOCK_STREAM, 0, 0, 0, WSA_FLAG_OVERLAPPED), s; sockaddr_in a = {}; int n = sizeof a;
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); bind(l, (sockaddr *)&a, n); listen(l, 1); getsockname(l, (sockaddr *)&a, &n);
    connect(c, (sockaddr *)&a, n); s = accept(l, 0, 0);
    HANDLE port = CreateIoCompletionPort((HANDLE)c, 0, 42, 1); if (skip) SetFileCompletionNotificationModes((HANDLE)c, FILE_SKIP_COMPLETION_PORT_ON_SUCCESS);
    if (peer_first) { shutdown(s, SD_SEND); Sleep(100); }
    GUID g = WSAID_DISCONNECTEX; LPFN_DISCONNECTEX f; DWORD b; WSAIoctl(c, SIO_GET_EXTENSION_FUNCTION_POINTER, &g, sizeof g, &f, sizeof f, &b, 0, 0);
    OVERLAPPED o = {}, *po = 0; WSASetLastError(0); BOOL r = f(c, &o, 0, 0); int e = WSAGetLastError(); if (r) e = 0;
    if (!peer_first) shutdown(s, SD_SEND);
    ULONG_PTR k = 0; BOOL q = GetQueuedCompletionStatus(port, &b, &k, &po, 1500);
    bool packet = q && po == &o; out(id, "%s", r ? (packet ? "success, packet" : "success, no packet") : e == WSA_IO_PENDING ? (packet ? "pending, packet" : "pending, NO packet within 1.5 s") : "error");
    closesocket(s); closesocket(c); closesocket(l); CloseHandle(port);
}
static void v6only() {
    SOCKET s = socket(AF_INET6, SOCK_STREAM, 0); for (int on : {1, 0, 1}) { DWORD v = on, w = 77; int n = sizeof w; int r = setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (char *)&v, sizeof v), e = r ? WSAGetLastError() : 0; int r2 = getsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (char *)&w, &n); out("sock.v6only", "set %d: %d err %d; get %d value %lu len %d", on, r, e, r2, w, n); } closesocket(s);
    s = socket(AF_INET, SOCK_STREAM, 0); for (int on : {1, 0}) { DWORD v = on, w = 77; int n = sizeof w; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (char *)&v, sizeof v); getsockopt(s, SOL_SOCKET, SO_REUSEADDR, (char *)&w, &n); out("sock.reuseaddr", "set %d get %lu len %d", on, w, n); } closesocket(s);
}
// --- security ---
static void sddl(const wchar_t *s) {
    PSECURITY_DESCRIPTOR sd = 0; BOOL pr = 9, df = 9; ACL *acl = (ACL *)1; char id[200]; sprintf_s(id, "sddl.%ls", s);
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(s, SDDL_REVISION_1, &sd, 0)) { out(id, "error %lu", GetLastError()); return; }
    GetSecurityDescriptorDacl(sd, &pr, &acl, &df); SECURITY_DESCRIPTOR_CONTROL c; DWORD rev; GetSecurityDescriptorControl(sd, &c, &rev);
    wchar_t *t = 0; ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, SDDL_REVISION_1, DACL_SECURITY_INFORMATION, &t, 0);
    out(id, "present %d, %s, control %04x, back to text: %ls", pr, !pr ? "-" : !acl ? "NULL DACL" : acl->AceCount ? "ACEs" : "empty DACL", c, t ? t : L"(error)"); LocalFree(t); LocalFree(sd);
}
static void secinfo() {
    wstring p = P(L"sec.txt"); put(p); HANDLE h = op(p, READ_CONTROL | WRITE_DAC | WRITE_OWNER, 7, OPEN_EXISTING); BYTE b[4096]; DWORD n; BOOL pr = 9, df; ACL *acl = 0;
    GetKernelObjectSecurity(h, OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION, b, sizeof b, &n); GetSecurityDescriptorDacl(b, &pr, &acl, &df); out("sec.owner_group_only.dacl_present", "%d", pr);
    for (const wchar_t *s : {L"D:P(A;;GA;;;SY)(A;;GA;;;BA)", L"D:P(A;;FR;;;WD)(A;;FA;;;BA)"}) { PSECURITY_DESCRIPTOR sd; ConvertStringSecurityDescriptorToSecurityDescriptorW(s, 1, &sd, 0); BOOL r = SetKernelObjectSecurity(h, DACL_SECURITY_INFORMATION, sd); GetKernelObjectSecurity(h, DACL_SECURITY_INFORMATION, b, sizeof b, &n); wchar_t *t = 0; ConvertSecurityDescriptorToStringSecurityDescriptorW(b, 1, DACL_SECURITY_INFORMATION, &t, 0); out("sec.set_dacl", "%ls -> %d %ls", s, r, t); }
    CloseHandle(h); DeleteFileW(p.c_str());
}
static void protect() {
    char msg[] = "the bytes under the seal"; DATA_BLOB in = {sizeof msg, (BYTE *)msg}, o, d; if (!CryptProtectData(&in, L"note", 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &o)) { out("dpapi", "protect error %lu", GetLastError()); return; }
    std::string ok; int acc = 0, start = -1; for (DWORD i = 0; i <= o.cbData; i++) { bool g = false; if (i < o.cbData) { o.pbData[i] ^= 0xff; d = {}; if (CryptUnprotectData(&o, 0, 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &d)) { g = true; acc++; LocalFree(d.pbData); } o.pbData[i] ^= 0xff; } if (g && start < 0) start = i; if (!g && start >= 0) { ok += " " + std::to_string(start) + "-" + std::to_string(i - 1); start = -1; } }
    out("dpapi.changed_byte_accepted", "%d of %lu bytes:%s", acc, o.cbData, ok.c_str());
}
static void job() {
    HANDLE a = CreateJobObjectW(0, 0), b = CreateJobObjectW(0, 0); STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; wchar_t c[] = L"cmd.exe /c exit"; if (!CreateProcessW(0, c, 0, 0, 0, CREATE_SUSPENDED, 0, 0, &si, &pi)) { out("job", "no process"); return; }
    BOOL r1 = AssignProcessToJobObject(a, pi.hProcess), r2 = AssignProcessToJobObject(b, pi.hProcess); JOBOBJECT_BASIC_ACCOUNTING_INFORMATION i = {}, j = {}; QueryInformationJobObject(a, JobObjectBasicAccountingInformation, &i, sizeof i, 0); QueryInformationJobObject(b, JobObjectBasicAccountingInformation, &j, sizeof j, 0);
    struct { JOBOBJECT_BASIC_PROCESS_ID_LIST l; ULONG_PTR x[8]; } l = {}, m = {}; QueryInformationJobObject(a, JobObjectBasicProcessIdList, &l, sizeof l, 0); QueryInformationJobObject(b, JobObjectBasicProcessIdList, &m, sizeof m, 0);
    out("job.nested", "assign %d %d, active outer %lu inner %lu, ids outer %lu inner %lu", r1, r2, i.ActiveProcesses, j.ActiveProcesses, l.l.NumberOfAssignedProcesses, m.l.NumberOfAssignedProcesses);
    struct { JOBOBJECT_BASIC_PROCESS_ID_LIST l; } one = {}; PROCESS_INFORMATION p2; wchar_t c2[] = L"cmd.exe /c exit"; CreateProcessW(0, c2, 0, 0, 0, CREATE_SUSPENDED, 0, 0, &si, &p2); AssignProcessToJobObject(a, p2.hProcess); SetLastError(0); BOOL q = QueryInformationJobObject(a, JobObjectBasicProcessIdList, &one, sizeof one, 0);
    out("job.short_id_list", "%d err %lu, assigned %lu, in list %lu", q, q ? 0 : GetLastError(), one.l.NumberOfAssignedProcesses, one.l.NumberOfProcessIdsInList);
    TerminateProcess(pi.hProcess, 0); TerminateProcess(p2.hProcess, 0);
}
// --- files ---
static void files() {
    wstring d = P(L"d"), d2 = P(L"d2"), f = P(L"f"), g = P(L"g"); DWORD n, a; char buf[8192];
    CreateDirectoryW(d.c_str(), 0); SetFileAttributesW(d.c_str(), FILE_ATTRIBUTE_READONLY); out("dir.readonly.attributes", "%08lx", GetFileAttributesW(d.c_str())); out("dir.readonly.remove", "%s", R(RemoveDirectoryW(d.c_str()))); SetFileAttributesW(d.c_str(), FILE_ATTRIBUTE_NORMAL); RemoveDirectoryW(d.c_str());
    CreateDirectoryW(d.c_str(), 0); out("dir.set_temporary", "%s", R(SetFileAttributesW(d.c_str(), FILE_ATTRIBUTE_TEMPORARY)));
    out("dir.set_hidden", "%s", R(SetFileAttributesW(d.c_str(), FILE_ATTRIBUTE_HIDDEN))); out("dir.hidden.attributes", "%08lx", GetFileAttributesW(d.c_str())); SetFileAttributesW(d.c_str(), FILE_ATTRIBUTE_NORMAL);
    out("move.dir_into_itself", "%s", R(MoveFileExW(d.c_str(), (d + L"\\sub").c_str(), 0)));
    put(d + L"\\x"); HANDLE h = op(d + L"\\x", GENERIC_READ, 7, OPEN_EXISTING); out("move.dir_with_open_file", "%s", R(MoveFileExW(d.c_str(), d2.c_str(), 0))); CloseHandle(h); MoveFileExW(d2.c_str(), d.c_str(), 0);
    put(f); out("move.file_to_name_with_backslash", "%s", R(MoveFileExW(f.c_str(), (g + L"\\").c_str(), 0))); out("move.file_to_name_with_backslash.exists", "%d", GetFileAttributesW(g.c_str()) != INVALID_FILE_ATTRIBUTES); DeleteFileW(g.c_str()); put(f);
    for (DWORD at : {FILE_ATTRIBUTE_READONLY, FILE_ATTRIBUTE_HIDDEN}) { DeleteFileW(f.c_str()); put(f); HANDLE q = op(f, GENERIC_WRITE, 7, CREATE_ALWAYS, at); DWORD e = GetLastError(); if (q != INVALID_HANDLE_VALUE) CloseHandle(q); out("create_always.existing_file.new_attributes", "asked %lx: %d err %lu, attributes %08lx", at, q != INVALID_HANDLE_VALUE, e, GetFileAttributesW(f.c_str())); SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_NORMAL); }
    for (DWORD at : {FILE_ATTRIBUTE_HIDDEN, FILE_ATTRIBUTE_SYSTEM}) { SetFileAttributesW(f.c_str(), at); char id[80]; sprintf_s(id, "create_always.on_file_with_attribute_%lx", at); opr(id, f, GENERIC_WRITE, 7, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL); SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_NORMAL); }
    put(f); h = op(f, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING); opr("share.create_always_read_only_access", f, GENERIC_READ, FILE_SHARE_READ, CREATE_ALWAYS); opr("share.truncate", f, GENERIC_WRITE, FILE_SHARE_READ, TRUNCATE_EXISTING); LARGE_INTEGER sz; GetFileSizeEx(h, &sz); out("share.size_afterwards", "%lld", sz.QuadPart); CloseHandle(h); put(f);
    // delete pending
    h = op(f, DELETE | GENERIC_READ, 7, OPEN_EXISTING); FILE_DISPOSITION_INFO di = {TRUE}; out("delete.disposition", "%s", R(SetFileInformationByHandle(h, FileDispositionInfo, &di, sizeof di))); FILE_STANDARD_INFO si = {}; GetFileInformationByHandleEx(h, FileStandardInfo, &si, sizeof si); out("delete.pending_flag", "%d links %lu", si.DeletePending, si.NumberOfLinks); opr("delete.open_while_pending", f, FILE_READ_ATTRIBUTES, 7, OPEN_EXISTING); opr("delete.create_new_while_pending", f, GENERIC_WRITE, 7, CREATE_NEW); out("delete.move_while_pending", "%s", R(MoveFileExW(f.c_str(), g.c_str(), 0))); CloseHandle(h); out("delete.exists_after_close", "%d %d", GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES, GetFileAttributesW(g.c_str()) != INVALID_FILE_ATTRIBUTES); DeleteFileW(g.c_str());
    put(f); SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_READONLY); h = op(f, DELETE, 7, OPEN_EXISTING); out("delete.disposition_of_readonly_file", "%s", R(SetFileInformationByHandle(h, FileDispositionInfo, &di, sizeof di))); CloseHandle(h); out("delete.readonly_file_exists", "%d", GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES); SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_NORMAL); opr("delete.on_close_of_readonly_file", f, DELETE, 7, OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE); put(f);
    SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_READONLY); opr("delete.on_close_flag_readonly", f, DELETE, 7, OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE); out("delete.on_close_flag_readonly.exists", "%d", GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES); SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_NORMAL); put(f);
    // rename to a bare name through the native call
    struct { FILE_RENAME_INFO i; wchar_t more[40]; } ri = {}; wcscpy_s(ri.i.FileName, 20, L"bare"); ri.i.FileNameLength = 8; IO_STATUS_BLOCK io; h = op(f, DELETE | SYNCHRONIZE, 7, OPEN_EXISTING); NTSTATUS st = nt<PSet>("NtSetInformationFile")(h, &io, &ri, FIELD_OFFSET(FILE_RENAME_INFO, FileName) + 8, 10); out("rename.bare_name", "%08lx exists %d", st, GetFileAttributesW(P(L"bare").c_str()) != INVALID_FILE_ATTRIBUTES);
    wchar_t fp[600] = {}; out("final_path_after_rename", "%d %ls", GetFinalPathNameByHandleW(h, fp, 600, 0) != 0, wcsrchr(fp, '\\')); CloseHandle(h); DeleteFileW(P(L"bare").c_str()); put(f);
    h = op(f, GENERIC_READ, 7, OPEN_EXISTING); MoveFileExW(f.c_str(), g.c_str(), 0); fp[0] = 0; GetFinalPathNameByHandleW(h, fp, 600, 0); out("final_path_after_other_rename", "%ls", wcsrchr(fp, '\\')); CloseHandle(h); DeleteFileW(g.c_str()); put(P(L"CaSe"));
    h = op(P(L"case"), GENERIC_READ, 7, OPEN_EXISTING); for (DWORD fl : {FILE_NAME_NORMALIZED, FILE_NAME_OPENED}) { fp[0] = 0; GetFinalPathNameByHandleW(h, fp, 600, fl); out("final_path_letter_case", "flag %lx: %ls", fl, wcsrchr(fp, '\\')); } CloseHandle(h);
    // names
    wstring l255(255, L'a'), l256(256, L'a'); opr("name.255", L"\\\\?\\" + P(l255.c_str()), GENERIC_WRITE, 7, CREATE_ALWAYS); DeleteFileW((L"\\\\?\\" + P(l255.c_str())).c_str()); opr("name.256.create", L"\\\\?\\" + P(l256.c_str()), GENERIC_WRITE, 7, CREATE_ALWAYS); opr("name.256.open", L"\\\\?\\" + P(l256.c_str()), GENERIC_READ, 7, OPEN_EXISTING); out("name.256.attributes", "%s", R(GetFileAttributesW((L"\\\\?\\" + P(l256.c_str())).c_str()) != INVALID_FILE_ATTRIBUTES)); out("name.256.mkdir", "%s", R(CreateDirectoryW((L"\\\\?\\" + P(l256.c_str())).c_str(), 0)));
    put(f); opr("name.file_with_backslash.open", f + L"\\", GENERIC_READ, 7, OPEN_EXISTING); opr("name.file_with_backslash.create_new", f + L"\\", GENERIC_WRITE, 7, CREATE_NEW); opr("name.new_with_backslash.create_new", P(L"nn") + L"\\", GENERIC_WRITE, 7, CREATE_NEW); out("name.file_with_backslash.attributes", "%s", R(GetFileAttributesW((f + L"\\").c_str()) != INVALID_FILE_ATTRIBUTES)); out("name.file_with_backslash.delete", "%s", R(DeleteFileW((f + L"\\").c_str()))); put(f);
    wstring sur = P(L"s\xd800x"); opr("name.lone_surrogate.create", sur, GENERIC_WRITE, 7, CREATE_ALWAYS); opr("name.lone_surrogate.open", sur, GENERIC_READ, 7, OPEN_EXISTING); WIN32_FIND_DATAW fd; h = FindFirstFileW(P(L"s*x").c_str(), &fd); out("name.lone_surrogate.found", "%d %04x", h != INVALID_HANDLE_VALUE, h != INVALID_HANDLE_VALUE ? fd.cFileName[1] : 0); FindClose(h); DeleteFileW(sur.c_str());
    // reading and writing
    put(f, 0, std::string(8192, 'x').c_str()); h = op(f, GENERIC_READ, 7, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING); BYTE *al = (BYTE *)VirtualAlloc(0, 65536, MEM_COMMIT, PAGE_READWRITE); out("nobuffer.length_100", "%s", R(ReadFile(h, al, 100, &n, 0))); out("nobuffer.seek_100", "%s", R(SetFilePointerEx(h, LARGE_INTEGER{100}, 0, FILE_BEGIN))); OVERLAPPED o = {}; o.Offset = 100; out("nobuffer.offset_100", "%s", R(ReadFile(h, al, 4096, &n, &o))); CloseHandle(h);
    h = op(d, GENERIC_READ | GENERIC_WRITE, 7, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS); out("dir.write", "%s", R(WriteFile(h, "a", 1, &n, 0))); out("dir.read", "%s", R(ReadFile(h, buf, 1, &n, 0))); out("dir.set_end", "%s", R(SetEndOfFile(h))); CloseHandle(h);
    h = op(f, GENERIC_READ | GENERIC_WRITE, 7, OPEN_EXISTING); HANDLE h2 = op(f, GENERIC_READ | GENERIC_WRITE, 7, OPEN_EXISTING); o = {}; out("lock.shared", "%s", R(LockFileEx(h, 0, 0, 512, 0, &o))); o = {}; out("lock.write_same_handle_on_shared_lock", "%s", R(WriteFile(h, "abc", 3, &n, &o))); o = {}; out("lock.write_other_handle_on_shared_lock", "%s", R(WriteFile(h2, "abc", 3, &n, &o))); o = {}; out("lock.read_other_handle_on_shared_lock", "%s", R(ReadFile(h2, buf, 3, &n, &o))); UnlockFile(h, 0, 0, 512, 0); LockFile(h, 0, 0, 512, 0); o = {}; out("lock.read_other_handle_on_exclusive_lock", "%s", R(ReadFile(h2, buf, 3, &n, &o))); o = {}; out("lock.exclusive_again_same_handle", "%s", R(LockFileEx(h, 3, 0, 512, 0, &o))); out("lock.unlock_not_locked", "%s", R(UnlockFile(h, 5000, 0, 5, 0))); o = {}; out("lock.exclusive_other_handle", "%s", R(LockFileEx(h2, 3, 0, 512, 0, &o))); CloseHandle(h); CloseHandle(h2);
    static int calls; calls = 0; out("copyfileex", "%s", R(CopyFileExW(f.c_str(), g.c_str(), [](LARGE_INTEGER, LARGE_INTEGER, LARGE_INTEGER, LARGE_INTEGER, DWORD, DWORD, HANDLE, HANDLE, LPVOID) -> DWORD { calls++; return PROGRESS_CONTINUE; }, 0, 0, 0))); out("copyfileex.progress_calls", "%d", calls); DeleteFileW(g.c_str());
    h = op(f, GENERIC_READ | GENERIC_WRITE, 7, OPEN_EXISTING); FILE_ALLOCATION_INFO ai; ai.AllocationSize.QuadPart = 100000; out("allocation.grow", "%s", R(SetFileInformationByHandle(h, FileAllocationInfo, &ai, sizeof ai))); GetFileInformationByHandleEx(h, FileStandardInfo, &si, sizeof si); out("allocation.grow.sizes", "end %lld", si.EndOfFile.QuadPart); ai.AllocationSize.QuadPart = 4096; out("allocation.shrink", "%s", R(SetFileInformationByHandle(h, FileAllocationInfo, &ai, sizeof ai))); GetFileInformationByHandleEx(h, FileStandardInfo, &si, sizeof si); out("allocation.shrink.sizes", "end %lld", si.EndOfFile.QuadPart); FILE_END_OF_FILE_INFO ei; ei.EndOfFile.QuadPart = -5; out("end_of_file.negative", "%s", R(SetFileInformationByHandle(h, FileEndOfFileInfo, &ei, sizeof ei))); CloseHandle(h);
    // time stamps
    h = op(f, GENERIC_READ | GENERIC_WRITE, 7, OPEN_EXISTING); FILE_BASIC_INFO bi = {}, bj = {}; LONGLONG T0 = 132000000000000000LL; bi.LastWriteTime.QuadPart = T0 + 1234567; bi.LastAccessTime.QuadPart = T0 + 7; SetFileInformationByHandle(h, FileBasicInfo, &bi, sizeof bi); GetFileInformationByHandleEx(h, FileBasicInfo, &bj, sizeof bj); out("time.100ns", "write +%lld access +%lld", bj.LastWriteTime.QuadPart - T0, bj.LastAccessTime.QuadPart - T0); bi = {}; bi.LastWriteTime.QuadPart = -3; out("time.minus3", "%s", R(SetFileInformationByHandle(h, FileBasicInfo, &bi, sizeof bi))); bi.LastWriteTime.QuadPart = -1; SetFileInformationByHandle(h, FileBasicInfo, &bi, sizeof bi); WriteFile(h, "a", 1, &n, 0); GetFileInformationByHandleEx(h, FileBasicInfo, &bj, sizeof bj); out("time.minus1_then_write", "write time kept %d", bj.LastWriteTime.QuadPart == T0 + 1234567); CloseHandle(h);
    h = op(f, GENERIC_READ | GENERIC_WRITE, 7, OPEN_EXISTING); FILETIME ft; ULARGE_INTEGER u; u.QuadPart = T0; ft = {u.LowPart, u.HighPart}; SetFileTime(h, 0, 0, &ft); WriteFile(h, "a", 1, &n, 0); GetFileTime(h, 0, 0, &ft); out("time.set_then_write_same_handle", "write time kept %d", ft.dwLowDateTime == u.LowPart && ft.dwHighDateTime == u.HighPart); CloseHandle(h);
    // archive attribute
    SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_NORMAL); out("archive.cleared", "%08lx", GetFileAttributesW(f.c_str())); h = op(f, GENERIC_WRITE, 7, OPEN_EXISTING); WriteFile(h, "a", 1, &n, 0); CloseHandle(h); out("archive.after_write", "%08lx", GetFileAttributesW(f.c_str())); SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_TEMPORARY); out("attributes.temporary", "%08lx", GetFileAttributesW(f.c_str())); SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_NOT_CONTENT_INDEXED); out("attributes.not_indexed", "%08lx", GetFileAttributesW(f.c_str())); SetFileAttributesW(f.c_str(), FILE_ATTRIBUTE_NORMAL);
    // directory lists
    DeleteFileW((d + L"\\x").c_str()); put(d + L"\\a_long_name.txt"); h = op(d, GENERIC_READ, 7, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS); PDir q = nt<PDir>("NtQueryDirectoryFile"); UNICODE_STRING pat; wchar_t pt[] = L"a*"; pat = {4, 4, pt}; io = {}; st = q(h, 0, 0, 0, &io, buf, 72, 1, TRUE, &pat, TRUE); out("ntquerydir.buffer_too_short_for_name", "%08lx information %llu name length %lu", st, (unsigned long long)io.Information, st == (NTSTATUS)0x80000005 ? *(DWORD *)(buf + 60) : 0); CloseHandle(h);
    h = op(d, GENERIC_READ, 7, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS); int c1 = 0, c2 = 0; for (BOOLEAN rs = TRUE; q(h, 0, 0, 0, &io, buf, sizeof buf, 1, TRUE, 0, rs) >= 0; rs = FALSE) c1++; put(d + L"\\later"); for (BOOLEAN rs = TRUE; q(h, 0, 0, 0, &io, buf, sizeof buf, 1, TRUE, 0, rs) >= 0; rs = FALSE) c2++; out("ntquerydir.restart_sees_new_file", "%d then %d", c1, c2); CloseHandle(h);
    // volume information with a short buffer
    typedef NTSTATUS (NTAPI *PV)(HANDLE, IO_STATUS_BLOCK *, void *, ULONG, int); PV qv = nt<PV>("NtQueryVolumeInformationFile"); h = op(d, GENERIC_READ, 7, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS); io = {}; st = qv(h, &io, buf, 14, 5); out("volume.attribute_info_14_bytes", "%08lx information %llu", st, (unsigned long long)io.Information); io = {}; st = qv(h, &io, buf, 4, 5); out("volume.attribute_info_4_bytes", "%08lx", st); io = {}; st = qv(h, &io, buf, 16, 1); out("volume.volume_info_16_bytes", "%08lx", st); CloseHandle(h);
    // notifications
    h = op(f, GENERIC_READ, 7, OPEN_EXISTING); wchar_t root[8] = {f[0], ':', '\\', 0}; (void)root; out("cancelioex.nothing_pending", "%s", R(CancelIoEx(h, 0))); out("cancelio.nothing_pending", "%s", R(CancelIo(h))); CloseHandle(h);
    // reparse point with a private tag
    wstring rp = P(L"rp"); CreateDirectoryW(rp.c_str(), 0); h = op(rp, GENERIC_READ | GENERIC_WRITE, 7, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT); struct { DWORD tag; WORD len, res; GUID g; char data[8]; } rd = {0x00001234, 8, 0, {1, 2, 3, {4}}, "1234567"}; out("reparse.set", "%s", R(DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, &rd, 32, 0, 0, &n, 0))); auto r2 = rd; r2.g.Data1 = 9; out("reparse.set_other_guid", "%s", R(DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, &r2, 32, 0, 0, &n, 0))); r2 = rd; r2.tag = 0x00001235; out("reparse.set_other_tag", "%s", R(DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, &r2, 32, 0, 0, &n, 0))); r2.len = 0; out("reparse.delete_other_tag", "%s", R(DeviceIoControl(h, FSCTL_DELETE_REPARSE_POINT, &r2, 24, 0, 0, &n, 0))); rd.len = 0; out("reparse.delete", "%s", R(DeviceIoControl(h, FSCTL_DELETE_REPARSE_POINT, &rd, 24, 0, 0, &n, 0))); CloseHandle(h); RemoveDirectoryW(rp.c_str());
    // links
    CreateHardLinkW(g.c_str(), f.c_str(), 0); out("move.link_onto_its_other_name", "%s", R(MoveFileExW(f.c_str(), g.c_str(), MOVEFILE_REPLACE_EXISTING))); out("move.link_onto_its_other_name.exists", "%d %d", GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES, GetFileAttributesW(g.c_str()) != INVALID_FILE_ATTRIBUTES); DeleteFileW(g.c_str()); put(f);
    // mapped file
    h = op(f, GENERIC_READ | GENERIC_WRITE, 7, OPEN_EXISTING); HANDLE m = CreateFileMappingW(h, 0, PAGE_READWRITE, 0, 0, 0); void *v = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); SetFilePointer(h, 0, 0, 0); out("mapped.truncate", "%s", R(SetEndOfFile(h))); UnmapViewOfFile(v); CloseHandle(m); CloseHandle(h);
    a = 0; (void)a; DeleteFileW(f.c_str());
}
static void misc() {
    wchar_t b[200]; SYSTEMTIME t = {2026, 12, 4, 31}; for (LCID l : {0x0411u, 0x0412u, 0x0804u, 0x0409u, 0x0407u}) { GetDateFormatW(l, DATE_LONGDATE, &t, 0, b, 200); char u[600]; WideCharToMultiByte(CP_UTF8, 0, b, -1, u, 600, 0, 0); char id[40]; sprintf_s(id, "date.long.%04lx", l); out(id, "%s", u); }
    wchar_t v[300]; for (const wchar_t *p : {L"\\\\?\\UNC\\localhost\\C$\\dir\\x", L"\\\\?\\C:\\dir\\x", L"\\\\?\\unc\\server\\share\\d\\x"}) { v[0] = 0; SetLastError(0); BOOL r = GetVolumePathNameW(p, v, 300); char id[100]; sprintf_s(id, "volume_path.%ls", p); out(id, "%d err %lu %ls", r, r ? 0 : GetLastError(), v); }
}
static void more() {
    // IPV6_V6ONLY: which bytes of the buffer are written
    SOCKET s = socket(AF_INET6, SOCK_STREAM, 0); for (int len : {1, 2, 3, 4, 8}) for (int on : {0, 1}) { DWORD v = on; setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (char *)&v, sizeof v); unsigned char b[8]; memset(b, 0xcc, 8); int n = len, r = getsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, (char *)b, &n), e = r ? WSAGetLastError() : 0; out("v6only.get", "value %d, buffer %d: %d err %d, length %d, bytes %02x %02x %02x %02x %02x", on, len, r, e, n, b[0], b[1], b[2], b[3], b[4]); } closesocket(s);
    for (const wchar_t *t : {L"S:NO_ACCESS_CONTROL", L"D:ARNO_ACCESS_CONTROL", L"D:NO_ACCESS_CONTROL(A;;GA;;;WD)", L"D:XYZ", L"D:no_access_control"}) sddl(t);
    { SECURITY_DESCRIPTOR sd; InitializeSecurityDescriptor(&sd, 1); SetSecurityDescriptorDacl(&sd, TRUE, 0, FALSE); wchar_t *t = 0; BOOL r = ConvertSecurityDescriptorToStringSecurityDescriptorW(&sd, 1, DACL_SECURITY_INFORMATION, &t, 0); out("sddl.null_dacl_to_text", "%d %ls", r, t ? t : L"-"); }
    // DACL that everyone may use, in effect: event with a security descriptor made from text
    for (const wchar_t *t : {L"D:NO_ACCESS_CONTROL", L"D:"}) { SECURITY_ATTRIBUTES sa = {sizeof sa}; ConvertStringSecurityDescriptorToSecurityDescriptorW(t, 1, &sa.lpSecurityDescriptor, 0); HANDLE e = CreateEventW(&sa, 0, 0, L"appcheck_event"), e2 = 0; SetLastError(0); e2 = OpenEventW(EVENT_MODIFY_STATE, 0, L"appcheck_event"); DWORD x = GetLastError(); char id[80]; sprintf_s(id, "sddl.open_event_with.%ls", t); out(id, "%s %lu", e2 ? "opened" : "refused, error", e2 ? 0 : x); if (e2) CloseHandle(e2); CloseHandle(e); }
    // hard links
    wstring a = P(L"l1"), b = P(L"l2"), d = P(L"ld"), c = d + L"\\l3"; CreateDirectoryW(d.c_str(), 0); auto ex = [](const wstring &p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; };
    for (int k = 0; k < 4; k++) { put(a); wstring to = k == 3 ? c : b; CreateHardLinkW(to.c_str(), a.c_str(), 0); BY_HANDLE_FILE_INFORMATION bi = {}; const char *names[] = {"MOVEFILE_REPLACE_EXISTING", "no flag", "MoveFileW", "replace, other directory"}; const char *r = k == 2 ? R(MoveFileW(a.c_str(), to.c_str())) : R(MoveFileExW(a.c_str(), to.c_str(), k == 1 ? 0 : MOVEFILE_REPLACE_EXISTING)); std::string rr = r; HANDLE h = op(to, GENERIC_READ, 7, OPEN_EXISTING); GetFileInformationByHandle(h, &bi); CloseHandle(h); out("hardlink.move_onto_other_name", "%s: %s, old name exists %d, new name exists %d, links %lu", names[k], rr.c_str(), ex(a), ex(to), bi.nNumberOfLinks); DeleteFileW(a.c_str()); DeleteFileW(to.c_str()); }
    // overwriting hidden and system files
    for (DWORD at : {FILE_ATTRIBUTE_HIDDEN, FILE_ATTRIBUTE_SYSTEM, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM}) for (DWORD fl : {0, FILE_ATTRIBUTE_HIDDEN, FILE_ATTRIBUTE_SYSTEM, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM}) { put(a); SetFileAttributesW(a.c_str(), at); HANDLE h = op(a, GENERIC_WRITE, 7, CREATE_ALWAYS, fl); std::string r = h != INVALID_HANDLE_VALUE ? "opened" : rs(0); LARGE_INTEGER z = {}; if (h != INVALID_HANDLE_VALUE) CloseHandle(h); h = op(a, GENERIC_READ, 7, OPEN_EXISTING); GetFileSizeEx(h, &z); CloseHandle(h); out("create_always.hidden_system", "file %lx, asked %lx: %s, size afterwards %lld", at, fl, r.c_str(), z.QuadPart); SetFileAttributesW(a.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(a.c_str()); }
    put(a); SetFileAttributesW(a.c_str(), FILE_ATTRIBUTE_HIDDEN); opr("truncate_existing.hidden", a, GENERIC_WRITE, 7, TRUNCATE_EXISTING); put(b); SetFileAttributesW(b.c_str(), FILE_ATTRIBUTE_NORMAL); out("copyfile.onto_hidden", "%s", R(CopyFileW(b.c_str(), a.c_str(), 0))); SetFileAttributesW(a.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(a.c_str()); DeleteFileW(b.c_str());
    // sharing: a reader that forbids writing, then CREATE_ALWAYS with read access only
    for (DWORD acc : {(DWORD)GENERIC_READ, (DWORD)FILE_READ_ATTRIBUTES, (DWORD)GENERIC_WRITE}) { put(a); HANDLE h = op(a, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING); HANDLE g = op(a, acc, 7, CREATE_ALWAYS); std::string r = g != INVALID_HANDLE_VALUE ? "opened" : rs(0); LARGE_INTEGER z = {}; GetFileSizeEx(h, &z); out("share.create_always", "access %08lx: %s, size seen by the first handle %lld", acc, r.c_str(), z.QuadPart); if (g != INVALID_HANDLE_VALUE) CloseHandle(g); CloseHandle(h); DeleteFileW(a.c_str()); }
    // volume of a path
    wchar_t v[300]; for (const wchar_t *p : {L"\\\\?\\UNC\\localhost\\C$\\windows\\x", L"\\\\?\\UNC\\localhost\\C$", L"\\\\localhost\\C$\\windows\\x", L"\\\\localhost\\C$\\", L"\\\\?\\C:\\windows\\x", L"\\\\.\\C:\\windows\\x", L"C:\\windows\\x"}) { v[0] = 0; const char *r = R(GetVolumePathNameW(p, v, 300)); char id[100]; sprintf_s(id, "volume_path.%ls", p); out(id, "%s %ls", r, v); }
    // directory listing after changes, same handle, restart
    PDir q = nt<PDir>("NtQueryDirectoryFile"); static char buf[8192]; IO_STATUS_BLOCK io; HANDLE h = op(d, GENERIC_READ, 7, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS); auto count = [&](bool ex2) { int n = 0; if (ex2) { for (int cl = FileIdBothDirectoryRestartInfo; GetFileInformationByHandleEx(h, (FILE_INFO_BY_HANDLE_CLASS)cl, buf, sizeof buf); cl = FileIdBothDirectoryInfo) for (char *x = buf;; x += *(DWORD *)x) { n++; if (!*(DWORD *)x) break; } } else for (BOOLEAN r = TRUE; q(h, 0, 0, 0, &io, buf, sizeof buf, 1, TRUE, 0, r) >= 0; r = FALSE) n++; return n; };
    for (bool e2 : {false, true}) { int n0 = count(e2); put(d + L"\\new1"); int n1 = count(e2); put(d + L"\\new2"); int n2 = count(e2); DeleteFileW((d + L"\\new1").c_str()); DeleteFileW((d + L"\\new2").c_str()); int n3 = count(e2); out("dirscan.restart", "%s: %d, one file added %d, two added %d, both deleted %d", e2 ? "GetFileInformationByHandleEx" : "NtQueryDirectoryFile", n0, n1, n2, n3); } CloseHandle(h);
    // too long names
    wstring L256(256, L'a'), base = L"\\\\?\\" + D + L"\\"; WIN32_FIND_DATAW fd; out("name256.middle", "%s", R(GetFileAttributesW((base + L256 + L"\\x").c_str()) != INVALID_FILE_ATTRIBUTES)); out("name256.findfirst", "%s", R(FindFirstFileW((base + L256).c_str(), &fd) != INVALID_HANDLE_VALUE)); put(a); out("name256.move_to", "%s", R(MoveFileW(a.c_str(), (base + L256).c_str()))); out("name256.delete", "%s", R(DeleteFileW((base + L256).c_str()))); out("name256.copy_to", "%s", R(CopyFileW(a.c_str(), (base + L256).c_str(), 0)));
    // renaming to a name with a backslash at the end
    CreateDirectoryW(P(L"dd").c_str(), 0); out("move.directory_to_name_with_backslash", "%s", R(MoveFileW(P(L"dd").c_str(), (P(L"de") + L"\\").c_str()))); out("move.directory_to_name_with_backslash.exists", "%d", ex(P(L"de"))); RemoveDirectoryW(P(L"dd").c_str()); RemoveDirectoryW(P(L"de").c_str());
    out("move.file_to_name_with_backslash.again", "%s exists %d", R(MoveFileW(a.c_str(), (b + L"\\").c_str())), ex(b)); DeleteFileW(a.c_str()); DeleteFileW(b.c_str());
    // protected data: which changes come back to the caller
    char msg[] = "secret"; DATA_BLOB in = {sizeof msg, (BYTE *)msg}, o, r; CryptProtectData(&in, L"note", 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &o); for (DWORD i = 0; i + 8 < o.cbData; i++) if (!memcmp(o.pbData + i, L"note", 8)) { o.pbData[i] = 'N'; LPWSTR ds = 0; BOOL k = CryptUnprotectData(&o, &ds, 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &r); out("dpapi.changed_description", "%d %ls", k, ds ? ds : L"-"); break; }
    // directory attributes
    CreateDirectoryW(P(L"da").c_str(), 0); for (DWORD at : {FILE_ATTRIBUTE_TEMPORARY, FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_HIDDEN, FILE_ATTRIBUTE_READONLY, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_READONLY}) { std::string z = R(SetFileAttributesW(P(L"da").c_str(), at)); out("dir.set_attributes", "%lx: %s, now %lx", at, z.c_str(), GetFileAttributesW(P(L"da").c_str())); } SetFileAttributesW(P(L"da").c_str(), FILE_ATTRIBUTE_NORMAL); RemoveDirectoryW(P(L"da").c_str());
}
int wmain(int c, wchar_t **v) {
    D = c > 1 ? v[1] : L"C:\\appcheck"; CreateDirectoryW(D.c_str(), 0); WSADATA w; WSAStartup(0x202, &w);
    disconnect("disconnectex.plain", false, false); disconnect("disconnectex.skip", true, false); disconnect("disconnectex.skip_peer_closed_first", true, true); disconnect("disconnectex.plain_peer_closed_first", false, true); v6only();
    for (const wchar_t *s : {L"D:NO_ACCESS_CONTROL", L"D:PNO_ACCESS_CONTROL", L"D:", L"D:P", L"O:BAD:NO_ACCESS_CONTROL", L"D:(A;;GA;;;WD)"}) sddl(s);
    secinfo(); protect(); job(); files(); misc(); more(); out("end", "1");
}
