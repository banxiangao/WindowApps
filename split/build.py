"""Rewrites the tests of a project for fz.h and builds it; places the compiler refuses are put back until it builds.
usage: build.py HARNESS_DIR ID TARGET OUT"""
import glob, json, os, re, subprocess, sys, time
H, I, T, OUT = sys.argv[1], sys.argv[2], os.path.abspath(sys.argv[3]), os.path.abspath(sys.argv[4]); H = os.path.abspath(H); os.makedirs(OUT, exist_ok=True)
c = next(x for x in json.load(open(H + '/split/split.json')) if x['id'] == I); app = next(x for x in json.load(open(H + '/apps/apps.json', encoding='utf-8')) if x['id'] == I)
F = sorted({f for g in c['files'] for f in glob.glob(os.path.join(T, g), recursive=True) if re.search(rb'^\s*TEST(_F|_P)?\s*\(', open(f, 'rb').read(), re.M)})
FL = os.path.join(OUT, 'files.txt'); open(FL, 'w').write('\n'.join(F))
def rw(*a):
    n = 0; p = None
    for i in range(0, len(F), 60):
        p = subprocess.run([sys.executable, H + '/split/rewrite.py', *a, *F[i:i + 60]], capture_output=True, text=True); print(p.stdout.strip(), p.stderr[-1500:], flush=True); n += sum(map(int, re.findall(r'REVERTED (\d+)', p.stdout)))
    return n
exes = lambda: [e for g in c.get('exes') or [t['glob'] for t in app['tests'] if t['kind'] in ('gtest', 'auto')] for e in glob.glob(os.path.join(T, g), recursive=True)]
rw('apply', H + '/split/fz.h')
e = dict(os.environ)
if not c.get('clang'): e['_CL_'] = '/GL- /Gy /bigobj ' + c.get('flags', '') + ' ' + e.get('_CL_', '')
if c.get('cxxflags'): e['CXXFLAGS'] = c['cxxflags']   # read by CMake, for C++ files only
e.pop('PSMODULEPATH', None)   # Windows PowerShell must not see the modules of PowerShell 7
for k, level in enumerate((1, 1, 1, 2, 2, 3, 3, 0)):
    for x in exes(): os.remove(x)
    log = os.path.join(OUT, f'build{k}.log'); t0 = time.time()
    with open(log, 'wb') as fh: r = subprocess.run(['cmd', '/c', 'call', os.path.join(H, 'apps', 'build', I + '.cmd')], cwd=T, env=e, stdout=fh, stderr=subprocess.STDOUT)
    s = open(log, 'rb').read().decode('utf-8', 'replace'); E = sorted(set(re.findall(r'[^\\/\n]*\(\d+[^\n]*?error[^\n]*', s))); print(f'round {k}: exit {r.returncode}, {time.time() - t0:.0f} s, {len(E)} different errors, programs {len(exes())}', flush=True)
    print('\n'.join(x[:260] for x in E[:12]), flush=True)
    if exes() and not E: break
    if not level or not rw('revert', log, str(level)):
        if exes(): break
        if level and rw('revert', log, '3'): continue
        print(s[-3000:]); sys.exit(1)
sys.exit(0 if exes() else 1)
