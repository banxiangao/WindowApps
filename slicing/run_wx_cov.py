"""Runs the complete wxWidgets test program with coverage once per test on Windows and packs the gcda files.
usage: python run_wx_cov.py DIR OUT_ZIP     DIR/run/{test_base_cov.exe, data files}, DIR/tests.txt; in the zip: <line number>/<file>.gcda"""
import os, shutil, subprocess, sys, zipfile
ROOT, OUT = os.path.abspath(sys.argv[1]), sys.argv[2]
shard, shards = int(os.environ.get('SHARD', 0)), int(os.environ.get('SHARDS', 1))
RUN = ROOT + '/run'
tests = [l.rstrip('\n') for l in open(ROOT + '/tests.txt') if l.strip()]
bad = 0
with zipfile.ZipFile(OUT, 'w', zipfile.ZIP_DEFLATED) as z:
    for i in range(shard, len(tests), shards):
        g = f'C:/g/{i}'
        esc = tests[i].replace('\\', '\\\\').replace(',', '\\,').replace('[', '\\[')
        try:
            c = subprocess.run([RUN + '/test_base_cov.exe', esc], cwd=RUN, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120,
                               env={**os.environ, 'GITHUB_ACTIONS': 'true', 'GCOV_PREFIX': g}).returncode
        except subprocess.TimeoutExpired:
            c = 'timeout'
        n = 0
        for d, _, fs in os.walk(g):
            for f in fs:
                p = os.path.join(d, f)
                z.write(p, f'{i}/' + os.path.relpath(p, g).replace('\\', '/'))
                n += 1
        z.writestr(f'{i}/exit', str(c))
        bad += not n
        shutil.rmtree(g, ignore_errors=True)
print(len(range(shard, len(tests), shards)), 'tests,', bad, 'without coverage data')
