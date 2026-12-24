"""Runs every test of UnitTests.exe in a process of its own and all of them once in one process; keeps going after AddressSanitizer reports.
usage: run_each.py OUT_DIR   (current directory: the folder of UnitTests.exe)"""
import json, os, re, subprocess, sys, time

out = sys.argv[1]
env = dict(os.environ, ASAN_OPTIONS="continue_on_error=1:symbolize=1")


def run(args, limit):
    t = time.time()
    try:
        p = subprocess.run(["UnitTests.exe"] + args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, timeout=limit)
        return p.returncode, p.stdout.decode("utf-8", "replace"), time.time() - t
    except subprocess.TimeoutExpired as e:
        return "timeout", (e.stdout or b"").decode("utf-8", "replace"), time.time() - t


names, suite = [], ""
for l in subprocess.run(["UnitTests.exe", "--gtest_list_tests"], stdout=subprocess.PIPE).stdout.decode("utf-8", "replace").splitlines():
    l = l.split("#")[0].rstrip()
    if l.endswith(".") and not l.startswith(" "):
        suite = l
    elif l.startswith("  ") and suite:
        names.append(suite + l.strip())
rc, text, sec = run([], 600)
open(os.path.join(out, "all.txt"), "w", encoding="utf-8").write(text)
rows = [{"test": "(all in one process)", "exit": rc, "seconds": round(sec, 1), "reports": len(re.findall("ERROR: AddressSanitizer", text))}]
for n in names:
    rc, text, sec = run(["--gtest_filter=" + n], 120)
    rep = re.findall(r"SUMMARY: AddressSanitizer: (.*)", text)
    ok = "[  PASSED  ] 1 test" in text
    rows.append({"test": n, "exit": rc, "passed": ok, "seconds": round(sec, 2), "reports": rep})
    if rep or not ok or rc != 0:
        open(os.path.join(out, re.sub(r"[^\w.]", "_", n) + ".txt"), "w", encoding="utf-8").write(text)
json.dump(rows, open(os.path.join(out, "tests.json"), "w"), indent=0)
print(len(names), "tests,", sum(bool(r.get("passed")) for r in rows), "passed")
