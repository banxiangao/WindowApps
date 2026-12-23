// The loop of a fuzz program: <program> INPUTS OUTPUTS FIRST. Input: one line per case, fields separated by tabs, each field UTF-16 units in hex.
// Output: number, result, notes of the Win32 calls. A crash ends the program with 87, a hang with 88, a function missing in the slice with 86;
// run_fuzz.py then notes the case and goes on with the next one.
#pragma once
#include "fuzz_trace.h"
#include <atomic>
#include <fstream>
#include <sstream>
#include <thread>
#include <vector>
std::string Target(const std::vector<std::wstring> &in);
void Setup();
static std::atomic<long> g_case;
static LONG WINAPI Crash(EXCEPTION_POINTERS *e)
{
    if (e->ExceptionRecord->ExceptionCode == 0xE06D7363) return EXCEPTION_CONTINUE_SEARCH;
    fprintf(stderr, "crash 0x%lx\n", e->ExceptionRecord->ExceptionCode); fflush(stderr); TerminateProcess(GetCurrentProcess(), 87); return 0;
}
int main(int argc, char **argv)
{
    if (argc < 4) return 2;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    SetUnhandledExceptionFilter(Crash);
    std::ifstream f(argv[1], std::ios::binary);
    FILE *o = nullptr;
    if (fopen_s(&o, argv[2], "ab")) return 3;
    long first = atol(argv[3]);
    Setup();
    std::thread([] { for (long last = -1, same = 0;; Sleep(1000)) { long c = g_case; same = c == last ? same + 1 : 0; last = c; if (same > 10) { fprintf(stderr, "hang\n"); fflush(stderr); TerminateProcess(GetCurrentProcess(), 88); } } }).detach();
    std::string line;
    for (long i = 0; std::getline(f, line); i++)
    {
        if (i < first) continue;
        g_case = i;
        std::vector<std::wstring> in(1);
        for (size_t p = 0; p < line.size(); )
        {
            if (line[p] == '\t') { in.emplace_back(); p++; continue; }
            if (line[p] == '\r') break;
            in.back() += (wchar_t)std::stoul(line.substr(p, 4), nullptr, 16); p += 4;
        }
        g_trace.clear();
        std::string r;
        try { r = Target(in); } catch (const std::exception &e) { r = std::string("exception ") + e.what(); }
        fprintf(o, "%ld\t%s%s\n", i, r.c_str(), g_trace.c_str());
        fflush(o);
    }
    fclose(o);
    fprintf(stderr, "done\n"); fflush(stderr);
    TerminateProcess(GetCurrentProcess(), 0);
}
