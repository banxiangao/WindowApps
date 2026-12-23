"""Runs a fuzz program over its inputs; after a crash, hang or missing function it goes on with the next case.
usage: run_fuzz.py EXE INPUTS OUTPUTS [LAUNCHER]     adds '<case>\t!<kind> <message>' for such cases"""
import os, subprocess, sys
exe, inp, out, run = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:]
total = sum(1 for _ in open(inp))
if os.path.exists(out):
    os.remove(out)
path = lambda p: 'Z:' + os.path.abspath(p) if run else os.path.abspath(p)
first = bad = 0
while first < total and bad < 3000:
    r = subprocess.run([*run, os.path.abspath(exe), path(inp), path(out), str(first)], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    lines = open(out, 'rb').read().split(b'\n') if os.path.exists(out) else [b'']
    done = int(lines[-2].split(b'\t')[0]) + 1 if len(lines) > 1 else 0
    if done >= total and r.returncode == 0:
        break
    kind = {86: 'missing-function', 87: 'crash', 88: 'hang'}.get(r.returncode, f'exit-{r.returncode}')
    msg = r.stderr.decode('utf-8', 'replace').strip().splitlines()
    with open(out, 'ab') as fh:
        fh.write(f'{done}\t!{kind} {msg[-1] if msg else ""}\n'.encode())
    bad += 1
    first = done + 1
print(os.path.basename(exe), 'cases', total, 'crash / hang / missing', bad, flush=True)
