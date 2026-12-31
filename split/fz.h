// Turns a GoogleTest test into a fuzz unit: FZ(literal) gives a changed literal, fz::v(x) records a value that the test checks.
// Run: program --gtest_filter=Suite.Name --gtest_repeat=N with FZ_OUT=file and FZ_FROM=first seed. Seed 0 changes nothing. Without FZ_OUT the tests behave as before.
#pragma once
#pragma warning(push, 1)
#pragma warning(disable : 4996 4702 4127 4244 4800 4018 4146)
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <type_traits>
#include <utility>
namespace fz {
struct State { FILE *f = nullptr; uint32_t from = 0, seed = 0; bool on = false; std::string log, changed; std::recursive_mutex m; std::map<uint64_t, void *> cache; };
inline State &st() { static State *s = new State; return *s; }
struct KeepError { DWORD e = GetLastError(); int w = errno; ~KeepError() { errno = w; SetLastError(e); } };
struct Rnd { uint64_t x; uint32_t operator()(uint32_t n) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; return (uint32_t)((x * 0x2545F4914F6CDD1Dull) >> 33) % n; } };
inline uint64_t hash(const void *p, size_t n, uint64_t h = 1469598103934665603ull) { for (auto b = (const unsigned char *)p; n--; b++) h = (h ^ *b) * 1099511628211ull; return h; }
template <class C> void esc(std::string &o, const C *s, size_t n) { char b[12]; for (size_t i = 0; i < n; i++) { uint32_t c = (uint32_t)(typename std::make_unsigned<C>::type)s[i]; if (c >= 32 && c < 127 && c != '\\') o += (char)c; else { snprintf(b, 12, c > 255 ? "\\u%04x" : "\\x%02x", c); o += b; } } }
template <class C> std::basic_string<C> change(const C *t, size_t n, Rnd &r) {
    static const char *A[] = {"\\", "/", ".", "..", ":", " ", "\t", "*", "?", "\"", "'", "\\\\?\\", "\\\\.\\", "\\\\localhost\\C$\\", "\\\\?\\UNC\\localhost\\C$\\", "C:", "C:\\", "%", "%%", "%TEMP%", "$", "\r\n", "\n", "\r", "0", "-1", "99999999999", "NUL", "CON", "~1", ",", ";", "=", "&", "|", "<", ">", "(", ")", "[", "]", "{", "}", "#", "+", "\x01", "\x7f", "a", "A", "Z"};
    static const uint16_t W[][3] = {{0xe9}, {0xdf}, {0x130}, {0x131}, {0xfb00}, {0x3042}, {0xff71}, {0xff9e}, {0x30fc}, {0xd83d, 0xde00}, {0xd800}, {0xdc00}, {0x301}, {0x65, 0x301}, {0x200d}, {0x200f}, {0x3000}, {0xa0}, {0xad}, {0xfeff}, {0xffff}, {0x5c71}, {0x391}, {0x3c2}, {0x1c5}, {0x2028}, {0xff0f}, {0x20ac}, {0x81}, {0x9f}};
    std::basic_string<C> s(t, n);
    for (uint32_t k = 1 + r(3); k--;) {
        size_t p = s.empty() ? 0 : r((uint32_t)s.size() + 1), l = s.empty() ? 0 : 1 + r((uint32_t)(s.size() < 8 ? s.size() : 8)); std::basic_string<C> d;
        if (r(4) || sizeof(C) == 1 && r(3)) for (const char *a = A[r(sizeof A / sizeof *A)]; *a; a++) d += (C)*a; else if (sizeof(C) == 1) d += (C)(0x80 + r(0x80)); else for (int i = 0, j = r(sizeof W / sizeof *W); i < 3 && W[j][i]; i++) d += (C)W[j][i];
        switch (r(9)) {
        case 0: case 1: case 2: s.insert(p, d); break;
        case 3: if (p < s.size()) s.replace(p, 1, d); break;
        case 4: if (p < s.size()) s.erase(p, l); break;
        case 5: if (p < s.size()) s.insert(p, s.substr(p, l)); break;
        case 6: if (p < s.size()) { C &c = s[p]; if (c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z') c ^= 32; } break;
        case 7: s += d; break;
        case 8: if (!r(6)) { static const uint32_t L[] = {255, 256, 259, 260, 261, 1024}; uint32_t w = L[r(6)]; if (s.size() < w) s.append(w - s.size(), (C)'a'); } else s.insert(0, d); break;
        }
    }
    return s;
}
inline bool pick(uint64_t h, uint32_t one_in, Rnd &r) { State &z = st(); r.x = (h ^ (z.seed * 0x9E3779B97F4A7C15ull)) | 1; for (int i = 0; i < 4; i++) r(2); return z.on && z.seed && !r(one_in); }
template <class C, size_t N> const C *lit(const C (&t)[N]) {
    KeepError k; State &z = st(); if (!z.on || !z.seed) return t; std::lock_guard<std::recursive_mutex> g(z.m); uint64_t h = hash(t, sizeof t); auto &c = z.cache[h]; if (c) return (const C *)c; Rnd r; if (!pick(h, 3, r)) { c = (void *)t; return t; }
    auto s = change(t, N - 1, r); C *q = (C *)malloc((s.size() + 1) * sizeof(C)); memcpy(q, s.c_str(), (s.size() + 1) * sizeof(C)); c = q; if (z.changed.size() < 3000) { z.changed += " \""; esc(z.changed, t, N - 1); z.changed += "\"->\""; esc(z.changed, q, s.size() < 300 ? s.size() : 300); z.changed += '"'; } return q;
}
template <class T, std::enable_if_t<std::is_integral<T>::value, int> = 0> T lit(T t) {
    KeepError k; State &z = st(); if (!z.on || !z.seed) return t; std::lock_guard<std::recursive_mutex> g(z.m); Rnd r; if (!pick(hash(&t, sizeof t, 77), 8, r)) return t; T o; switch (r(9)) { case 0: o = 0; break; case 1: o = 1; break; case 2: o = (T)(t + 1); break; case 3: o = (T)(t - 1); break; case 4: o = (T)(t * 2); break; case 5: o = (T)-1; break; case 6: o = (T)127; break; case 7: o = (T)256; break; default: o = (T)(t ^ (T)(1u << r(8))); }
    if (z.changed.size() < 3000) { char b[64]; snprintf(b, 64, " %lld->%lld", (long long)t, (long long)o); z.changed += b; } return o;
}
template <class T, class = void> struct has_size : std::false_type {}; template <class T> struct has_size<T, std::void_t<decltype(std::declval<const T &>().size())>> : std::true_type {};
template <class T, class = void> struct has_data : std::false_type {}; template <class T> struct has_data<T, std::void_t<decltype(std::declval<const T &>().data()[0] + 1), decltype(std::declval<const T &>().size())>> : std::true_type {};
template <class T> void show(std::string &o, const T &x) {
    using U = std::remove_cv_t<T>; char b[40];
    if constexpr (std::is_same_v<U, bool>) o += x ? "true" : "false";
    else if constexpr (std::is_enum_v<U>) { snprintf(b, 40, "%lld", (long long)x); o += b; }
    else if constexpr (std::is_integral_v<U>) { snprintf(b, 40, "%lld", (long long)x); o += b; }
    else if constexpr (std::is_floating_point_v<U>) { snprintf(b, 40, "%.12g", (double)x); o += b; }
    else if constexpr (std::is_convertible_v<const T &, const wchar_t *>) { const wchar_t *p = x; if (!p) o += "null"; else { o += 'L'; esc(o, p, wcsnlen(p, 2000)); } }
    else if constexpr (std::is_convertible_v<const T &, const char *>) { const char *p = x; if (!p) o += "null"; else { o += 'A'; esc(o, p, strnlen(p, 2000)); } }
    else if constexpr (std::is_pointer_v<U> || std::is_null_pointer_v<U>) o += x ? "pointer" : "null";
    else if constexpr (has_data<U>::value) { using C = std::remove_cv_t<std::remove_reference_t<decltype(x.data()[0])>>; if constexpr (std::is_integral_v<C> && !std::is_same_v<C, bool>) { o += 'S'; esc(o, x.data(), x.size() < 2000 ? x.size() : 2000); } else o += '?'; }
    else if constexpr (has_size<U>::value) { snprintf(b, 40, "size %lld", (long long)x.size()); o += b; }
    else o += '?';
}
template <class T> decltype(auto) v(T &&x) { { KeepError k; State &z = st(); if (z.on) { std::lock_guard<std::recursive_mutex> g(z.m); if (z.log.size() < 6000) { show(z.log, x); z.log += " | "; } } } return std::forward<T>(x); }
}
#ifdef GTEST_API_
namespace fz {
class Listener : public testing::EmptyTestEventListener {
    void OnTestIterationStart(const testing::UnitTest &, int i) override { State &z = st(); std::lock_guard<std::recursive_mutex> g(z.m); z.seed = z.from + (uint32_t)i; z.cache.clear(); z.log.clear(); z.changed.clear(); z.on = true; }
    void OnTestPartResult(const testing::TestPartResult &r) override { State &z = st(); std::lock_guard<std::recursive_mutex> g(z.m); if (!r.failed() || z.log.size() > 8000) return; char b[60]; const char *m = r.message(); bool x = m && strstr(m, "exception"); snprintf(b, 60, "%s line %d | ", x ? "EXCEPTION" : "FAIL", r.line_number()); z.log += b; if (x) { esc(z.log, m, strnlen(m, 160)); z.log += " | "; } }
    void OnTestEnd(const testing::TestInfo &) override { State &z = st(); std::lock_guard<std::recursive_mutex> g(z.m); fprintf(z.f, "%u\t%s\t%s\n", z.seed, z.changed.c_str(), z.log.c_str()); fflush(z.f); z.on = false; }
};
inline bool start() { const char *o = getenv("FZ_OUT"); if (!o) return false; State &z = st(); if (z.f) return true; z.f = fopen(o, "ab"); if (!z.f) return false; if (const char *s = getenv("FZ_FROM")) z.from = (uint32_t)atoi(s); auto &l = testing::UnitTest::GetInstance()->listeners(); l.Append(new Listener); return true; }
inline bool started = start();
}
#endif
#pragma warning(pop)
#define FZ(x) (::fz::lit(x))
