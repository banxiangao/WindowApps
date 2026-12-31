// Fourth set: a console program with a UTF-8 manifest started without a console window, with pipes. Each line: id <TAB> answer.
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <cstdio>
#include <string>
using std::string; using std::wstring;
static string hex(const void *p, size_t n) { string r; char b[4]; for (size_t i = 0; i < n; i++) { sprintf_s(b, "%02x", ((const unsigned char *)p)[i]); r += b; } return r; }
static string cp() { return "acp " + std::to_string(GetACP()) + " oem " + std::to_string(GetOEMCP()) + " in " + std::to_string(GetConsoleCP()) + " out " + std::to_string(GetConsoleOutputCP()); }
#define E(call) (SetLastError(0), (call) ? string("ok") : "error " + std::to_string(GetLastError()))
static int child() {
    string r = "start: " + cp(); HWND w = GetConsoleWindow(); r += string("\nwindow: ") + (w ? "yes" : "no");
    r += "\nSetConsoleCP(acp): " + E(SetConsoleCP(GetACP())); r += "\nSetConsoleOutputCP(acp): " + E(SetConsoleOutputCP(GetACP())); r += "\nSetConsoleOutputCP(65001): " + E(SetConsoleOutputCP(CP_UTF8)); r += "\nafter: " + cp();
    DWORD m = 0; HANDLE in = GetStdHandle(STD_INPUT_HANDLE); r += "\nGetConsoleMode(pipe): " + E(GetConsoleMode(in, &m)); r += "\nSetConsoleMode(pipe): " + E(SetConsoleMode(in, m)); r += "\nGetFileType: " + std::to_string(GetFileType(in));
    LPWSTR c = GetCommandLineW(); const wchar_t *a = wcsstr(c, L"child "); r += "\ncommand line: " + (a ? hex(a + 6, 2 * wcslen(a + 6)) : "?"); const char *n = strstr(GetCommandLineA(), "child "); r += "\ncommand line A: " + (n ? hex(n + 6, strlen(n + 6)) : "?");
    char b[100]; r += "\nfgets: "; r += fgets(b, 100, stdin) ? hex(b, strlen(b)) : "none"; r += "\nsecond fgets: "; r += fgets(b, 100, stdin) ? "text" : feof(stdin) ? "end" : "error";
    wchar_t u[20]; for (DWORD f : {0u, 8u, 1u}) { int k = MultiByteToWideChar(CP_ACP, f, "\xf0\x9f\x9a\x97\xce", 5, u, 20); r += "\nMultiByteToWideChar flags " + std::to_string(f) + ": " + std::to_string(k) + " " + hex(u, 2 * (k > 0 ? k : 0)) + " " + std::to_string(k ? 0 : GetLastError()); }
    fprintf(stderr, "prompt: "); fflush(stderr); fprintf(stderr, "\n"); fflush(stderr); fputs("\xf0\x9f\x9a\x97\n", stdout); fflush(stdout); printf("%s\n", r.c_str()); return 0;
}
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "child")) return child();
    _setmode(1, _O_BINARY); printf("parent\t%s\n", cp().c_str()); wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH);
    struct { const char *n; DWORD f; } K[] = {{"inherit", 0}, {"no_window", CREATE_NO_WINDOW}, {"detached", DETACHED_PROCESS}, {"new_console", CREATE_NEW_CONSOLE}};
    for (auto &k : K) {
        SECURITY_ATTRIBUTES sa = {sizeof sa, 0, TRUE}; HANDLE ir, iw, or_, ow; CreatePipe(&ir, &iw, &sa, 0); CreatePipe(&or_, &ow, &sa, 0); SetHandleInformation(iw, HANDLE_FLAG_INHERIT, 0); SetHandleInformation(or_, HANDLE_FLAG_INHERIT, 0);
        STARTUPINFOW si = {sizeof si}; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = ir; si.hStdOutput = si.hStdError = ow; PROCESS_INFORMATION pi; wstring c = L"\"" + wstring(me) + L"\" child \x79d8\x5bc6 \xd83d\xde97";
        if (!CreateProcessW(0, &c[0], 0, 0, TRUE, k.f, 0, 0, &si, &pi)) { printf("%s\tCreateProcess error %lu\n", k.n, GetLastError()); continue; }
        CloseHandle(ir); CloseHandle(ow); DWORD n; WriteFile(iw, "\xce\x94\xc3\xb6\xd8\xb6\n", 7, &n, 0); CloseHandle(iw); string s; char b[4096]; while (ReadFile(or_, b, sizeof b, &n, 0) && n) s.append(b, n);
        WaitForSingleObject(pi.hProcess, 10000); size_t p = 0; int i = 0; while (p < s.size()) { size_t q = s.find('\n', p); if (q == string::npos) q = s.size(); string l = s.substr(p, q - p); printf("%s.%02d\t%s\n", k.n, i, i < 2 ? hex(l.data(), l.size()).c_str() : l.substr(0, l.find('\r')).c_str()); i++; p = q + 1; }
    }
}
