"""Runs the wxWidgets slices (built with MinGW, checked under Wine) on Windows. usage: python run_wx_slices.py DIR OUT_JSONL
DIR/<slice>/{<slice>.exe, slice.json}, DIR/run/{test_base.exe, data files}
one record per slice: exit code, number of assertions, failed expressions, and the same of the complete program for this test"""
import glob, json, os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
ROOT, OUT = os.path.abspath(sys.argv[1]), sys.argv[2]
shard, shards = int(os.environ.get('SHARD', 0)), int(os.environ.get('SHARDS', 1))


def one(p):
    d, rec = os.path.dirname(p), json.load(open(p))
    ref, s = run(REF, rec['test']), run(glob.glob(d + '/*.exe')[0], rec['test'])
    keys = ('exit', 'failed') if rec.get('count_varies') else ('exit', 'assertions', 'failed')
    return {**s, 'reference': {k: ref[k] for k in ('exit', 'assertions', 'failed', 'log')}, 'same': all(s[k] == ref[k] for k in keys), 'wine': {k: rec['slice'][k] for k in ('exit', 'assertions', 'failed')}}


def run(exe, test):
    t0 = time.time()
    esc = test.replace('\\', '\\\\').replace(',', '\\,').replace('[', '\\[')
    try:
        r = subprocess.run([exe, esc], cwd=RUN, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60, env={**os.environ, 'GITHUB_ACTIONS': 'true'})
        c, t = r.returncode, r.stdout.decode('utf-8', 'replace').replace('\r', '')
    except subprocess.TimeoutExpired as e:
        c, t = 'timeout', (e.stdout or b'').decode('utf-8', 'replace')
    m, f = re.search(r'All tests passed \((\d+) assertions?', t), re.search(r'^assertions: *(?:(\d+) \| *(\d+) passed \| *(\d+) failed|(\d+) \| *(\d+) failed)', t, re.M)
    n = int(m.group(1)) if m else int(f.group(1) or f.group(4)) if f else None
    return {'test': test, 'exit': c, 'assertions': n, 'failed': sorted(' '.join(x.split()) for x in re.findall(r'FAILED:\n(.*)', t)) if f else [],
            'unreached': re.findall(r'slice_unreached: (\S+)', t)[:3], 'seconds': round(time.time() - t0, 2), 'log': '' if c == 0 else t[-1200:]}


RUN = ROOT + '/run'       # data files of the tests, and the complete test program for comparison
REF = RUN + '/test_base.exe'
ps = sorted(glob.glob(ROOT + '/*/slice.json'))[shard::shards]
# one at a time: some tests use fixed ports, file names or the clipboard
with open(OUT, 'w') as fh:
    for p in ps:
        fh.write(json.dumps(one(p)) + '\n')
rs = [json.loads(l) for l in open(OUT)]
print(len(rs), 'slices,', sum(r['exit'] == 0 for r in rs), 'exit 0,', sum(r['same'] for r in rs), 'same as the complete program,', sum(bool(r['unreached']) for r in rs), 'reached a removed function')
