// Seventh set: error codes for a missing drive (from the split tests of sakura) and socket options (from Kyty). Each line: id <TAB> answer.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <windows.h>
#include <cstdio>
#include <string>
#pragma comment(lib, "ws2_32")
using std::string; using std::wstring;
static void out(const string &id, const string &s) { printf("%s\t%s\n", id.c_str(), s.c_str()); fflush(stdout); }
static string N(long long v) { return std::to_string(v); }
static string E(BOOL ok) { DWORD e = GetLastError(); return ok ? "ok" : N(e); }
static void paths() {
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp); wstring good = wstring(tmp) + L"ac7.txt"; CloseHandle(CreateFileW(good.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0));
    out("drive.Q", N(GetDriveTypeW(L"Q:\\")));
    const wchar_t *T[] = {L"Q:\\", L"Q:", L"Q:x", L"Q:\\x", L"Q:\\x\\y", L"Q:\\x\\y\\z", L"Q:x\\y", L"Q:\\x|y", L"Q:\\.", L"\\\\?\\Q:\\", L"\\\\?\\Q:\\x", L"\\\\?\\Q:\\x\\y", L"\\\\.\\Q:\\x", L"\\\\.\\Q:", L"\\\\?\\Q:", L"\\\\.\\nosuch", L"\\\\.\\nosuch\\x", L"\\\\.\\?x", L"\\\\.\\a?b", L"\\\\?\\nosuch", L"\\\\?\\nosuch\\x", L"C:\\nosuch\\x", L"C:\\nosuch"};
    for (const wchar_t *p : T) { string id = "path."; for (const wchar_t *q = p; *q; q++) id += (char)*q; WIN32_FIND_DATAW fd; WIN32_FILE_ATTRIBUTE_DATA ad; HANDLE h; string r;
        h = CreateFileW(p, GENERIC_READ, 7, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, 0); r = "open " + E(h != INVALID_HANDLE_VALUE); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        if (wcsncmp(p, L"C:", 2)) { h = CreateFileW(p, GENERIC_WRITE, 7, 0, CREATE_NEW, 0, 0); r += ", new " + E(h != INVALID_HANDLE_VALUE); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
            r += ", mkdir " + E(CreateDirectoryW(p, 0)); }
        r += ", attr " + E(GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES); r += ", attrex " + E(GetFileAttributesExW(p, GetFileExInfoStandard, &ad)); r += ", setattr " + E(SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL));
        r += ", del " + E(DeleteFileW(p)); r += ", rmdir " + E(RemoveDirectoryW(p)); r += ", movefrom " + E(MoveFileW(p, (good + L"2").c_str()));
        if (wcsncmp(p, L"C:", 2)) { r += ", moveto " + E(MoveFileW(good.c_str(), p)); r += ", copyto " + E(CopyFileW(good.c_str(), p, FALSE)); }
        h = FindFirstFileW(p, &fd); r += ", find " + E(h != INVALID_HANDLE_VALUE); if (h != INVALID_HANDLE_VALUE) FindClose(h);
        r += ", findall "; h = FindFirstFileW((wstring(p) + L"\\*").c_str(), &fd); r += E(h != INVALID_HANDLE_VALUE); if (h != INVALID_HANDLE_VALUE) FindClose(h);
        r += ", cd " + E(SetCurrentDirectoryW(p)); ULARGE_INTEGER u; r += ", free " + E(GetDiskFreeSpaceExW(p, &u, 0, 0)); out(id, r); }
    DeleteFileW(good.c_str());
}
struct Opt { int level, opt; const char *name; };
static string get(SOCKET s, const Opt &o, int cap) { unsigned char b[64]; memset(b, 0xcc, sizeof b); int len = cap; int r = getsockopt(s, o.level, o.opt, (char *)b, &len); if (r) return "error " + N(WSAGetLastError()) + " len " + N(len); string t = N(len) + ":"; char h[4]; for (int i = 0; i < 8; i++) { sprintf_s(h, "%02x", b[i]); t += h; } return t; }
static void options() {
    WSADATA d; WSAStartup(0x202, &d);
    #define O(l, o) {l, o, #o}
    static const Opt T[] = {O(SOL_SOCKET, SO_DEBUG), O(SOL_SOCKET, SO_ACCEPTCONN), O(SOL_SOCKET, SO_REUSEADDR), O(SOL_SOCKET, SO_KEEPALIVE), O(SOL_SOCKET, SO_DONTROUTE), O(SOL_SOCKET, SO_BROADCAST), O(SOL_SOCKET, SO_USELOOPBACK), O(SOL_SOCKET, SO_DONTLINGER), O(SOL_SOCKET, SO_OOBINLINE), O(SOL_SOCKET, SO_SNDBUF), O(SOL_SOCKET, SO_RCVBUF), O(SOL_SOCKET, SO_SNDLOWAT), O(SOL_SOCKET, SO_RCVLOWAT), O(SOL_SOCKET, SO_SNDTIMEO), O(SOL_SOCKET, SO_RCVTIMEO), O(SOL_SOCKET, SO_ERROR), O(SOL_SOCKET, SO_TYPE), O(SOL_SOCKET, SO_EXCLUSIVEADDRUSE), O(SOL_SOCKET, SO_MAX_MSG_SIZE), O(SOL_SOCKET, SO_CONDITIONAL_ACCEPT), O(SOL_SOCKET, SO_RANDOMIZE_PORT), O(SOL_SOCKET, SO_PORT_SCALABILITY),
        O(IPPROTO_IP, IP_HDRINCL), O(IPPROTO_IP, IP_TOS), O(IPPROTO_IP, IP_TTL), O(IPPROTO_IP, IP_MULTICAST_IF), O(IPPROTO_IP, IP_MULTICAST_TTL), O(IPPROTO_IP, IP_MULTICAST_LOOP), O(IPPROTO_IP, IP_DONTFRAGMENT), O(IPPROTO_IP, IP_PKTINFO), O(IPPROTO_IP, IP_RECVTTL), O(IPPROTO_IP, IP_RECEIVE_BROADCAST), O(IPPROTO_IP, IP_RECVDSTADDR), O(IPPROTO_IP, IP_UNICAST_IF), O(IPPROTO_IP, IP_RECVTOS), O(IPPROTO_IP, IP_MTU_DISCOVER),
        O(IPPROTO_IPV6, IPV6_UNICAST_HOPS), O(IPPROTO_IPV6, IPV6_MULTICAST_IF), O(IPPROTO_IPV6, IPV6_MULTICAST_HOPS), O(IPPROTO_IPV6, IPV6_MULTICAST_LOOP), O(IPPROTO_IPV6, IPV6_DONTFRAG), O(IPPROTO_IPV6, IPV6_PKTINFO), O(IPPROTO_IPV6, IPV6_HOPLIMIT), O(IPPROTO_IPV6, IPV6_PROTECTION_LEVEL), O(IPPROTO_IPV6, IPV6_V6ONLY), O(IPPROTO_IPV6, IPV6_UNICAST_IF), O(IPPROTO_IPV6, IPV6_RECVTCLASS), O(IPPROTO_IPV6, IPV6_MTU_DISCOVER),
        O(IPPROTO_TCP, TCP_NODELAY), O(IPPROTO_TCP, TCP_KEEPALIVE), O(IPPROTO_TCP, TCP_MAXSEG), O(IPPROTO_TCP, TCP_KEEPCNT), O(IPPROTO_TCP, TCP_KEEPINTVL), O(IPPROTO_UDP, UDP_NOCHECKSUM)};
    struct { const char *n; int f, t; } K[] = {{"tcp4", AF_INET, SOCK_STREAM}, {"udp4", AF_INET, SOCK_DGRAM}, {"tcp6", AF_INET6, SOCK_STREAM}, {"udp6", AF_INET6, SOCK_DGRAM}};
    for (auto &k : K) for (const Opt &o : T) {
        string id = string("opt.") + k.n + "." + o.name; SOCKET s = socket(k.f, k.t, 0); if (s == INVALID_SOCKET) { out(id, "no socket"); continue; }
        out(id + ".default", get(s, o, 8)); for (int c : {4, 2, 1, 0}) out(id + ".cap" + N(c), get(s, o, c)); closesocket(s);
        for (int v : {1, 0, 2, 64, 255, 256, 65536, -1}) { s = socket(k.f, k.t, 0); int r = setsockopt(s, o.level, o.opt, (char *)&v, 4); out(id + ".set" + N(v), (r ? "error " + N(WSAGetLastError()) : string("ok")) + ", then " + get(s, o, 8)); closesocket(s); }
        for (int c : {1, 2, 0, 8}) { s = socket(k.f, k.t, 0); int v[2] = {1, 0}; int r = setsockopt(s, o.level, o.opt, (char *)v, c); out(id + ".setlen" + N(c), (r ? "error " + N(WSAGetLastError()) : string("ok")) + ", then " + get(s, o, 8)); closesocket(s); }
    }
}
int main() { paths(); options(); return 0; }
