#include "pch.h"
#include "paths.h"
#include "wm_common.h"
void Setup() { FixedPlace(); SetEnvironmentVariableW(L"Var", L"c:\\some dir\\x.txt"); SetEnvironmentVariableW(L"a", L"%Var%"); }
std::string Target(const std::vector<std::wstring> &in)
{
    const String &p = in.at(0), &q = in.at(1);
    std::string r; auto add = [&r](const char *n, const std::string &v) { r += std::string(r.empty() ? "" : "; ") + n + " " + v; };
    add("name", Esc(paths::FindFileName(p))); add("ext", Esc(paths::FindExtension(p))); add("noext", Esc(paths::RemoveExtension(p)));
    String n = p; paths::normalize(n); add("norm", Esc(n)); add("long", Esc(paths::GetLongPath(p, true))); add("concat", Esc(paths::ConcatPath(p, q))); add("parent", Esc(paths::GetParentPath(p)));
    if (!p.empty()) add("last", Esc(paths::GetLastSubdir(p)));
    String a, b, c; paths::SplitFilename(p, &a, &b, &c); add("split", Esc(a) + Esc(b) + Esc(c)); add("only", Esc(paths::GetPathOnly(p)));
    add("flags", Num(paths::IsPathAbsolute(p)) + Num(paths::IsURL(p)) + Num(paths::IsURLorCLSID(p)) + Num(paths::isFileURL(p)) + Num(paths::IsValidName(p)) + Num(paths::IsShortcut(p)) + Num(paths::IsDecendant(p, q)) + Num(paths::EndsWithSlash(p)));
    add("fromurl", Esc(paths::FromURL(p)));
    return r;
}
