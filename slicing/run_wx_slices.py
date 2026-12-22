"""Runs the wxWidgets slices (built with MinGW, checked under Wine) on Windows. usage: python run_wx_slices.py DIR OUT_JSONL
DIR/<slice>/{<slice>.exe, slice.json}; one record per slice: exit code, number of assertions, failed expressions"""
import glob, json, os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
ROOT, OUT = os.path.abspath(sys.argv[1]), sys.argv[2]
shard, shards = int(os.environ.get('SHARD', 0)), int(os.environ.get('SHARDS', 1))


def one(p):
    d, rec = os.path.dirname(p), json.load(open(p))
    exe, t0 = glob.glob(d + '/*.exe')[0], time.time()
    esc = rec['test'].replace('\\', '\\\\').replace(',', '\\,').replace('[', '\\[')
    try:
        r = subprocess.run([exe, esc], cwd=RUN, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60, env={**os.environ, 'GITHUB_ACTIONS': 'true'})
        c, t = r.returncode, r.stdout.decode('utf-8', 'replace').replace('\r', '')
    except subprocess.TimeoutExpired as e:
        c, t = 'timeout', (e.stdout or b'').decode('utf-8', 'replace')
    m, f = re.search(r'All tests passed \((\d+) assertions?', t), re.search(r'^assertions: *(?:(\d+) \| *(\d+) passed \| *(\d+) failed|(\d+) \| *(\d+) failed)', t, re.M)
    n = int(m.group(1)) if m else int(f.group(1) or f.group(4)) if f else None
    return {'test': rec['test'], 'exit': c, 'assertions': n, 'failed': sorted(' '.join(x.split()) for x in re.findall(r'FAILED:\n(.*)', t)) if f else [],
            'unreached': re.findall(r'slice_unreached: (\S+)', t)[:3], 'seconds': round(time.time() - t0, 2), 'log': '' if c == 0 else t[-1200:]}


RUN = ROOT + '/run' if os.path.isdir(ROOT + '/run') else ROOT       # data files of the tests
ps = sorted(glob.glob(ROOT + '/*/slice.json'))[shard::shards]
# one at a time: some tests use fixed ports, file names or the clipboard
with open(OUT, 'w') as fh:
    for p in ps:
        fh.write(json.dumps(one(p)) + '\n')
rs = [json.loads(l) for l in open(OUT)]
print(len(rs), 'slices,', sum(r['exit'] == 0 for r in rs), 'exit 0,', sum(bool(r['unreached']) for r in rs), 'reached a removed function')
