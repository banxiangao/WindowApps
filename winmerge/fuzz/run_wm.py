"""Runs the fuzz programs over their inputs, each target in its own process; after a crash, hang or memory error it goes on with the next case.
usage: run_wm.py DIR TAG [LAUNCHER...]     DIR: fuzz_<target>.exe, <target>.txt; writes DIR/<target>.<TAG>.tsv and, for memory errors, DIR/reports_<TAG>/<target>-<case>.txt (one per place)
Prints only that it is done: the results are not for the public log."""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
D, TAG, RUN = os.path.abspath(sys.argv[1]), sys.argv[2], sys.argv[3:]
P = lambda p: 'Z:' + p.replace('/', '\\') if RUN else p


def one(t):
    exe, inp, out = (f'{D}{os.sep}{x}' for x in (f'fuzz_{t}.exe', f'{t}.txt', f'{t}.{TAG}.tsv'))
    if not os.path.exists(exe):
        return f'{t} no program'
    total = sum(1 for _ in open(inp))
    if os.path.exists(out):
        os.remove(out)
    first = bad = 0
    seen = {}
    while first < total and bad < 1500:
        r = subprocess.run([*RUN, exe, P(inp), P(out), str(first)], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        lines = open(out, 'rb').read().split(b'\n') if os.path.exists(out) else [b'']
        done = int(lines[-2].split(b'\t')[0]) + 1 if len(lines) > 1 else 0
        if done >= total and r.returncode == 0:
            break
        err = r.stderr.decode('utf-8', 'replace')
        s = re.search(r'SUMMARY: AddressSanitizer: (.*)', err)
        kind = 'memory-error' if s else {86: 'missing-function', 87: 'crash', 88: 'hang'}.get(r.returncode, f'exit-{r.returncode}')
        msg = s[1].strip() if s else (err.strip().splitlines() or [''])[-1][:200]
        if s and msg not in seen:
            os.makedirs(f'{D}/reports_{TAG}', exist_ok=True)
            open(f'{D}/reports_{TAG}/{t}-{done}.txt', 'w', encoding='utf-8').write(err)
        seen[msg] = seen.get(msg, 0) + 1
        if len(lines) > 1 and lines[-1]:        # an unfinished line
            with open(out, 'rb+') as fh:
                fh.truncate(sum(len(x) + 1 for x in lines[:-1]))
        with open(out, 'ab') as fh:
            fh.write(f'{done}\t!{kind} {msg}\n'.encode())
        bad += 1
        first = done + 1
    return f'{t} done'


targets = [t for t in ('paths', 'codepage', 'textmap', 'stringdiffs', 'options', 'version', 'guess')]
with ThreadPoolExecutor(int(os.environ.get('JOBS', 4))) as ex:
    for x in ex.map(one, targets):
        print(x, flush=True)
