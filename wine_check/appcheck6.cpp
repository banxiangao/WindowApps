// Sixth set: how addresses and port numbers in text form are read (difference found by fuzzing the split tests of Kyty). Each line: id <TAB> answer.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <cstdio>
#include <string>
#pragma comment(lib, "ws2_32")
using std::string; using std::wstring;
static void out(const string &id, const string &s) { string t; for (char c : id) t += c < 32 ? '~' : c; printf("%s\t%s\n", t.c_str(), s.c_str()); fflush(stdout); }
static string N(long long v) { return std::to_string(v); }
static string show(const sockaddr *a) {
    char b[80] = "", r[140]; if (!a) return "null";
    if (a->sa_family == AF_INET) { auto s = (const sockaddr_in *)a; inet_ntop(AF_INET, &s->sin_addr, b, sizeof b); sprintf_s(r, "%s port %d", b, ntohs(s->sin_port)); }
    else if (a->sa_family == AF_INET6) { auto s = (const sockaddr_in6 *)a; inet_ntop(AF_INET6, &s->sin6_addr, b, sizeof b); sprintf_s(r, "%s scope %lu port %d", b, s->sin6_scope_id, ntohs(s->sin6_port)); }
    else sprintf_s(r, "family %d", a->sa_family);
    return r;
}
static string ask(const char *n, const char *srv, int fam, int flags, bool wide) {
    string r;
    if (wide) { ADDRINFOW h{}, *i = 0; h.ai_family = fam; h.ai_socktype = SOCK_STREAM; h.ai_flags = flags; wstring wn, ws; if (n) wn.assign(n, n + strlen(n)); if (srv) ws.assign(srv, srv + strlen(srv)); int e = GetAddrInfoW(n ? wn.c_str() : 0, srv ? ws.c_str() : 0, &h, &i); if (e) return "error " + N(e); for (auto p = i; p; p = p->ai_next) r += (r.empty() ? "" : " | ") + show(p->ai_addr); FreeAddrInfoW(i); }
    else { addrinfo h{}, *i = 0; h.ai_family = fam; h.ai_socktype = SOCK_STREAM; h.ai_flags = flags; int e = getaddrinfo(n, srv, &h, &i); if (e) return "error " + N(e); for (auto p = i; p; p = p->ai_next) r += (r.empty() ? "" : " | ") + show(p->ai_addr); freeaddrinfo(i); }
    return r;
}
int main() {
    WSADATA d; WSAStartup(0x202, &d);
    const char *four[] = {"10.1.2.3", "10.1.2", "10.1", "10", "1000", "0", "127.1", "4294967295", "4294967296", "10.1.02.3", "010.1.2.3", "10.1.2.08", "0x0a.1.2.3", "0x7f000001", "0x7f.1", "10.1.256", "10.65536", "10.1.2.256", "10.1.2.3.", "10.1.2.3 ", " 10.1.2.3", "10.1.2.3 x", "10.1.2.3x", "10.1.2.3.4", "10..2.3", ".10.1.2.3", "1.2.3.-4", "+1.2.3.4", "255.255.255.255", "0.0.0.0", "00.00.00.00", "127.0.0.1:80"};
    for (const char *t : four) {
        for (int fam : {AF_INET, AF_UNSPEC}) for (int fl : {0, (int)AI_NUMERICHOST}) out(string("v4.") + t + (fam ? ".inet" : ".any") + (fl ? ".numeric" : ""), ask(t, 0, fam, fl, false));
        out(string("v4w.") + t, ask(t, 0, AF_INET, 0, true)); out(string("v4w.") + t + ".numeric", ask(t, 0, AF_INET, AI_NUMERICHOST, true));
        in_addr a{}; int r = inet_pton(AF_INET, t, &a); char b[60]; sprintf_s(b, "%d %08lx, inet_addr %08lx", r, r == 1 ? ntohl(a.s_addr) : 0, ntohl(inet_addr(t))); out(string("pton.") + t, b);
        sockaddr_storage st{}; int len = sizeof st; r = WSAStringToAddressA((char *)t, AF_INET, 0, (sockaddr *)&st, &len); out(string("s2a.") + t, r ? "error " + N(WSAGetLastError()) : show((sockaddr *)&st));
        hostent *h = gethostbyname(t); out(string("ghbn.") + t, h ? N(h->h_length) + " " + inet_ntoa(*(in_addr *)h->h_addr_list[0]) : "error " + N(WSAGetLastError()));
    }
    const char *six[] = {"::1", "::", "1::2", "[::1]", "[::1]:80", "::1%1", "fe80::1%1", "fe80::1%77", "fe80::1%lo", "fe80::1%x", "fe80::1%", "fe80::1%01", "fe80::1%0", "::1%0", "::ffff:1.2.3.4", "::1.2.3.4", "::1.2.3", "::ffff:1.2.3.04", "1:2:3:4:5:6:7:8", "1:2:3:4:5:6:7:8:9", "1:2:3:4:5:6:7::", "::2:3:4:5:6:7:8", "1:2:3::4:5:6:7:8", "00001::1", "0001::1", "12345::1", "1:::2", ":1::2", "::1 ", " ::1", "::1/64", "ABCD::ef", "::g"};
    for (const char *t : six) {
        for (int fam : {AF_INET6, AF_UNSPEC}) out(string("v6.") + t + (fam ? ".inet6" : ".any"), ask(t, 0, fam, AI_NUMERICHOST, false));
        out(string("v6.") + t + ".inet", ask(t, 0, AF_INET, AI_NUMERICHOST, false)); out(string("v6w.") + t, ask(t, 0, AF_INET6, AI_NUMERICHOST, true));
        in6_addr a{}; int r = inet_pton(AF_INET6, t, &a); char b[60] = ""; if (r == 1) inet_ntop(AF_INET6, &a, b, sizeof b); out(string("pton6.") + t, N(r) + " " + b);
        sockaddr_storage st{}; int len = sizeof st; r = WSAStringToAddressA((char *)t, AF_INET6, 0, (sockaddr *)&st, &len); out(string("s2a6.") + t, r ? "error " + N(WSAGetLastError()) : show((sockaddr *)&st));
    }
    const char *srv[] = {"80", "0", "65535", "65536", "65616", "-1", "+80", " 80", "80 ", "080", "0x50", "80x", "", "http", "HTTP", "no-such-service", "99999999999"};
    for (const char *t : srv) { out(string("srv.") + t, ask("127.0.0.1", t, AF_INET, 0, false)); out(string("srv.") + t + ".numeric", ask("127.0.0.1", t, AF_INET, AI_NUMERICSERV, false)); out(string("srv.") + t + ".passive", ask(0, t, AF_INET, AI_PASSIVE, false)); }
    for (int fl : {0, (int)AI_NUMERICHOST}) { string x = fl ? ".numeric" : "";
        for (const char *t : {"::1", "1::2", "::ffff:1.2.3.4", "::ffff:1.2.3.04", "fe80::1%lo"}) { out(string("fam.") + t + ".inet" + x, ask(t, 0, AF_INET, fl, false)); out(string("famw.") + t + ".inet" + x, ask(t, 0, AF_INET, fl, true)); out(string("fam.") + t + ".inet6" + x, ask(t, 0, AF_INET6, fl, false)); }
        for (const char *t : {"10.1.2.3", "127.0.0.1", "10.1"}) { out(string("fam.") + t + ".inet6" + x, ask(t, 0, AF_INET6, fl, false)); out(string("famw.") + t + ".inet6" + x, ask(t, 0, AF_INET6, fl, true)); out(string("fam.") + t + ".inet6.v4mapped" + x, ask(t, 0, AF_INET6, fl | AI_V4MAPPED, false)); } }
    for (const char *t : {"http", "HTTP", "Http", "https", "HTTPS", "ftp", "FTP", "smtp", "domain", "DOMAIN", "www", "WWW", "www-http"}) { servent *s = getservbyname(t, "tcp"); out(string("name.") + t, (s ? "getservbyname " + N(ntohs(s->s_port)) : string("getservbyname null")) + ", getaddrinfo " + ask("127.0.0.1", t, AF_INET, 0, false) + ", GetAddrInfoW " + ask("127.0.0.1", t, AF_INET, 0, true)); }
    return 0;
}
