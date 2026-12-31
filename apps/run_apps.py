"""Runs the tests of one project, every test in its own process, on Windows or under Wine, from the same list of tests.

  on Windows:  python run_apps.py windows APPS_JSON ID TARGET_DIR OUT_DIR     finds the tests, runs them, packs what they need (OUT_DIR/bundle.zip)
  under Wine:  python run_apps.py wine BUNDLE_DIR DRIVE_D OUT_DIR [K/N]       runs the tests of BUNDLE_DIR/_tests.json (BUNDLE_DIR is where the Windows path leads)

results.jsonl: one line per test: n, name, kind, result (pass, fail, timeout, skip, missing), exit, sec, tries, out (end of the output).
Tests that don't pass are run a second time, alone; the second result counts."""
import concurrent.futures as cf, fnmatch, glob, json, os, re, shutil, signal, subprocess, sys, threading, time, zipfile

WINE = sys.argv[1] == 'wine'
WT = 'D:\\a\\WindowApps\\WindowApps\\target'      # the target directory, as the programs see it
if WINE: T, DROOT, OUT = (os.path.abspath(x) for x in sys.argv[2:5])
else: T, OUT = os.path.abspath(sys.argv[4]), os.path.abspath(sys.argv[5]); WT = T
os.makedirs(OUT, exist_ok=True)
if not WINE:
    import ctypes
    ctypes.windll.kernel32.SetErrorMode(0x8003)    # no error dialogs in the tests

def host(p):
    """path of the programs -> path here"""
    return os.path.join(DROOT, *p.replace('\\', '/').split('/')[1:]) if WINE and re.match('[dD]:', p) else p

def run(cmd, cwd, env, timeout, log):
    e = dict(os.environ)
    for k, v in (env or {}).items():
        if k == 'PATH+':
            if WINE: e['WINEPATH'] = v
            else: e['PATH'] = v + ';' + e['PATH']
        else: e[k] = v
    t0 = time.time()
    with open(log, 'wb') as fh:                    # a file, not a pipe: background processes would keep a pipe open
        kw = {'start_new_session': True} if WINE else {'creationflags': 0x200}
        try: p = subprocess.Popen((['wine'] if WINE else []) + cmd, cwd=host(cwd), env=e, stdin=subprocess.DEVNULL, stdout=fh, stderr=subprocess.STDOUT, **kw)
        except OSError as x: return 'cannot start: %s' % x, 0
        try: code = p.wait(timeout)
        except subprocess.TimeoutExpired:
            code = 'timeout'
            if WINE:
                try: os.killpg(p.pid, signal.SIGKILL)
                except ProcessLookupError: pass
            else: subprocess.run(['taskkill', '/F', '/T', '/PID', str(p.pid)], capture_output=True)
            p.wait()
    return code, round(time.time() - t0, 2)

def text(f, tail=None):
    b = open(f, 'rb').read()
    if tail and len(b) > tail: b = b[-tail:]
    if b[:200].count(0) > 50: b = b.decode('utf-16-le', 'replace').encode()
    return b.decode('utf-8', 'replace').replace('\r', '')

def judge(kind, code, out):
    if isinstance(code, str): return 'timeout' if code == 'timeout' else 'fail'
    if kind == 'gtest':
        if '[  FAILED  ]' in out: return 'fail'
        if '[  SKIPPED ]' in out: return 'skip' if code == 0 else 'fail'
        if re.search(r'Running 0 tests|\b0 tests? from 0 test', out) and '[       OK ]' not in out: return 'missing'
    if kind in ('catch', 'catch3'):
        if code == 4 and kind == 'catch3': return 'skip'
        if re.search(r'No test cases matched|No tests ran', out): return 'missing'
    if kind == 'doctest' and re.search(r'test cases:\s+0 \|', out): return 'missing'
    if kind == 'winfsp' and not re.search(r'\bOK\b', out): return 'fail'
    if kind == 'taef' and re.search(r'Skipped=[1-9]', out): return 'skip'
    if kind == 'qtest' and re.search(r'\b0 passed, 0 failed, [1-9]', out): return 'skip'
    if kind == 'x64dbg' and not re.search(r'^PASS', out, re.M): return 'fail'
    return 'pass' if code == 0 else 'fail'

# ---- finding the tests (Windows only) ----
def ask(cmd, cwd, env, timeout=120):
    f = os.path.join(OUT, 'list.tmp'); code, _ = run([x.replace('{tmp}', T + '\\_t\\list').replace('{python}', sys.executable) for x in cmd], cwd.replace('{tmp}', T + '\\_t\\list'), env, timeout, f); return code, text(f)

def detect(base, cwd, env):
    _, h = ask(base + ['--help'], cwd, env, 60)
    if 'gtest_list_tests' in h: return 'gtest'
    if 'doctest' in h: return 'doctest'
    if 'Catch' in h or '--list-test' in h: return 'catch3' if re.search(r'Catch2? v3|--list-listeners', h) else 'catch'
    if '-functions' in h and '-datatags' in h: return 'qtest'
    return 'exe'

def cases(kind, base, cwd, env):
    """[(name, arguments that run only this test)]"""
    if kind == 'gtest':
        _, o = ask(base + ['--gtest_list_tests'], cwd, env); r, s = [], None
        for l in o.split('\n'):
            if re.match(r'^[^\s].*\.(\s+#.*)?$', l): s = l.split('#')[0].strip()
            elif s and re.match(r'^  \S', l): r.append(s + l.split('#')[0].strip())
        return [(n, ['--gtest_filter=' + n, '--gtest_also_run_disabled_tests=0', '--gtest_color=no']) for n in r if '.DISABLED_' not in n and not n.startswith('DISABLED_') and '/DISABLED_' not in n]
    if kind in ('catch', 'catch3'):
        _, o = ask(base + (['--list-tests', '--verbosity', 'quiet'] if kind == 'catch3' else ['--list-test-names-only']), cwd, env)
        r = [l.strip() for l in o.split('\n') if l.strip() and not re.match(r'^(All available|Matching|\d+ (matching )?test case)', l)]
        return [(n, [re.sub(r'([\\,\[\]"*])', r'\\\1', n)]) for n in dict.fromkeys(r)]
    if kind == 'doctest':
        _, o = ask(base + ['--list-test-cases', '--no-colors'], cwd, env); r = [l.strip() for l in o.split('\n') if l.strip() and not l.startswith(('[doctest]', '====='))]
        return [(n, ['--no-colors', '--test-case=' + n.replace('\\', '\\\\').replace(',', '\\,')]) for n in dict.fromkeys(r)]
    if kind == 'qtest':
        _, o = ask(base + ['-functions'], cwd, env); return [(m, [m]) for m in re.findall(r'^(\w+)\(\)\s*$', o, re.M)]
    if kind == 'winfsp':
        _, o = ask(base + ['--list'], cwd, env); return [(m, [m]) for m in dict.fromkeys(re.findall(r'^\s*(\w+_test)\b', o, re.M))]
    if kind == 'taef':
        _, o = ask(base + ['/list'], cwd, env, 300); L = [l for l in o.split('\n') if '::' in l and re.match(r'^\s+\S+$', l)]; ind = lambda l: len(l) - len(l.lstrip())
        return [(l.strip(), ['/name:' + l.strip()]) for i, l in enumerate(L) if i + 1 == len(L) or ind(L[i + 1]) <= ind(l)]
    if kind == 'x64dbg':
        _, o = ask(base + ['--list'], cwd, env); return [(l.split()[0], [l.split()[0]]) for l in o.split('\n') if l.strip()]
    return [('', [])]

def collect(app):
    tests, dirs, ready = [], set(), set()
    W = lambda s: s.replace('{T}', T)
    for g in app['tests']:
        env = {k: W(v) for k, v in g.get('env', {}).items()}; pre, args = g.get('pre', []), [W(a) for a in g.get('args', [])]; found = []
        if g['kind'] == 'ctest':
            p = subprocess.run(['ctest', '--test-dir', os.path.join(T, g['dir']), '-C', g.get('config', 'Release'), '--show-only=json-v1'], capture_output=True, text=True, encoding='utf-8', errors='replace')
            for t in json.loads(p.stdout or '{"tests":[]}')['tests']:
                pr = {x['name']: x['value'] for x in t.get('properties', [])}
                if not t.get('command') or pr.get('DISABLED') or (g.get('match') and not re.search(g['match'], t['name'])): continue
                ev = dict(x.split('=', 1) for x in pr.get('ENVIRONMENT', []) if '=' in x)
                found.append((t['name'], t['command'], pr.get('WORKING_DIRECTORY') or os.path.join(T, g['dir']), {**env, **ev}, bool(pr.get('WILL_FAIL')), g.get('expand') and len(t['command']) == 1))
        else:
            for e in sorted(glob.glob(os.path.join(T, g['glob']), recursive=True)):
                c = {'exe': os.path.dirname(e), 'target': T}.get(g.get('cwd', 'exe')) or W(g['cwd'])
                found.append((os.path.splitext(os.path.basename(e))[0], [W(x) for x in g['runner']] + [e] if g.get('runner') else [e], c, env, False, True))
        for name, cmd, cwd, ev, wf, exp in found:
            ex = shutil.which(cmd[0]) or cmd[0]; cmd = [ex] + cmd[1:]
            for x in [os.path.normpath(y) for y in cmd]:
                if x.lower().startswith(T.lower()) and os.path.isfile(x):
                    dirs.add(os.path.dirname(x))
                    if x.lower().endswith('.exe') and x.lower() not in ready: ready.add(x.lower()); add_dlls(x)
            base = cmd + pre + args; kind = g['kind'] if g['kind'] not in ('auto', 'ctest') else (detect(cmd + pre, cwd, ev) if exp else 'exe')
            cs = cases(kind, base, cwd, ev) if exp and kind != 'exe' else [('', [])]
            print(f'{name}: {kind}, {len(cs)} tests', flush=True)
            if not cs: print(ask(base, cwd, ev)[0], text(os.path.join(OUT, 'list.tmp'), 1500), flush=True)
            for n, a in cs: tests.append({'name': name + (' ' + n if n else ''), 'kind': kind, 'cmd': base + a, 'cwd': cwd, 'env': ev, 'will_fail': wf, 'timeout': g.get('timeout', 60), 'alone': bool(g.get('alone'))})
    for i, t in enumerate(tests): t['n'] = i
    s = json.dumps(tests).replace(json.dumps(T)[1:-1], '{T}')
    s = re.sub(re.escape(json.dumps(T.replace('\\', '/'))[1:-1]), '{TS}', s, flags=re.I)
    return json.loads(s), dirs

def imports(f):
    """names of the DLLs a PE file imports (normal and delay-loaded)"""
    try:
        b = open(f, 'rb').read(); u = lambda o, n=4: int.from_bytes(b[o:o + n], 'little')
        pe = u(60); ns, oh = u(pe + 6, 2), pe + 24; dd = oh + (112 if u(oh, 2) == 0x20b else 96); sec = oh + u(pe + 20, 2)
        S = [(u(sec + 40 * i + 12), max(u(sec + 40 * i + 8), u(sec + 40 * i + 16)), u(sec + 40 * i + 20)) for i in range(ns)]
        off = lambda r: next((r - v + p for v, n, p in S if v <= r < v + n), None); r = set()
        for k, size, at in ((1, 20, 12), (13, 32, 4)):
            o = off(u(dd + 8 * k)) if u(dd + 8 * k) else None
            while o and u(o + at):
                q = off(u(o + at)); r.add(b[q:b.index(0, q)].decode('ascii', 'replace').lower()); o += size
        return r
    except Exception as x: print('imports', f, x); return set()

def add_dlls(exe):
    """copies the DLLs that Windows finds through PATH, and the MFC ones from System32, next to the program, so that it also starts elsewhere"""
    d = os.path.dirname(exe); todo, seen, win = [exe], set(), os.environ['SystemRoot'].lower()
    path = [p for p in os.environ['PATH'].split(';') if p and not p.lower().startswith(win)]
    while todo:
        for n in imports(todo.pop()) - seen:
            seen.add(n); here = os.path.join(d, n)
            if os.path.isfile(here): todo.append(here); continue
            sysf = os.path.join(win, 'system32', n)
            src = sysf if re.match(r'(mfc|vcomp|vcamp)\d', n) and os.path.isfile(sysf) else None if os.path.isfile(sysf) else next((os.path.join(p, n) for p in path if os.path.isfile(os.path.join(p, n))), None)
            if not src: continue
            print('copied', src, '->', d); shutil.copy(src, here); todo.append(here)
            if n == 'qt6core.dll':
                for x in ('platforms', 'tls', 'styles', 'imageformats', 'iconengines', 'sqldrivers'):
                    q = os.path.join(os.path.dirname(os.path.dirname(src)), 'plugins', x)
                    if os.path.isdir(q): shutil.copytree(q, os.path.join(d, x), dirs_exist_ok=True)

def pack(app, dirs):
    skip = ('.obj', '.pdb', '.ilk', '.lib', '.exp', '.iobj', '.ipdb', '.tlog', '.pch', '.idb', '.a', '.o', '.lastbuildstate', '.recipe', '.ninja', '.ninja_deps', '.ninja_log')
    files = set()
    for p in list(dirs) + [os.path.join(T, x) for x in app.get('bundle', [])]:
        for q in glob.glob(p, recursive=True):
            if os.path.isfile(q): files.add(q); continue
            for a, ds, fs in os.walk(q):
                ds[:] = [d for d in ds if d not in ('.git', '_t', 'CMakeFiles') and not d.endswith('.dir')]
                files |= {os.path.join(a, f) for f in fs if not f.lower().endswith(skip)}
    files = {os.path.normcase(os.path.normpath(f)): os.path.normpath(f) for f in files}.values()      # one entry for each file
    files = {f for f in files if not any(fnmatch.fnmatch(os.path.relpath(f, T).replace('\\', '/').lower(), x.lower()) for x in app.get('exclude', []))}
    with zipfile.ZipFile(os.path.join(OUT, 'bundle.zip'), 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for f in sorted(files): z.write(f, os.path.relpath(f, T))
        z.write(os.path.join(T, '_tests.json'), '_tests.json')
    print(f'bundle: {len(files)} files, {sum(map(os.path.getsize, files)) >> 20} MB, zip {os.path.getsize(os.path.join(OUT, "bundle.zip")) >> 20} MB')

# ---- running ----
lock = threading.Lock(); done = 0
def one(t, tries=1):
    global done
    d = f'{WT}\\_t\\{t["n"]}_{tries}'; os.makedirs(host(d), exist_ok=True)
    S = lambda s: s.replace('{T}', WT).replace('{TS}', WT.replace('\\', '/')).replace('{tmp}', d).replace('{python}', os.environ.get('WINE_PYTHON', 'python') if WINE else sys.executable)
    log = os.path.join(OUT, f'log_{t["n"]}.tmp')
    if WINE: os.makedirs(host(S(t['cwd'])), exist_ok=True)      # empty directories are not in the bundle
    if WINE and t['kind'] == 'taef': t = {**t, 'cmd': t['cmd'] + ['/inproc']}      # the separate test host needs RPC functions that Wine does not have
    code, sec = run([S(x) for x in t['cmd']], S(t['cwd']), {k: S(v) for k, v in t['env'].items()}, t['timeout'], log)
    out = text(log, 200000); r = judge(t['kind'], code, out)
    if t['will_fail'] and r in ('pass', 'fail'): r = {'pass': 'fail', 'fail': 'pass'}[r]
    try: os.remove(log)
    except OSError: pass          # a process that is still running has it open
    shutil.rmtree(host(d), ignore_errors=True)
    with lock:
        done += 1
        if done % 200 == 0: print(done, flush=True)
    return {'n': t['n'], 'name': t['name'], 'kind': t['kind'], 'result': r, 'exit': code, 'sec': sec, 'tries': tries, 'out': out[-6000:] if r not in ('pass',) else out[-300:]}

def run_all(tests, workers):
    t0 = time.time(); res = {}
    with cf.ThreadPoolExecutor(workers) as ex:
        for r in ex.map(one, [t for t in tests if not t['alone']]): res[r['n']] = r
    for t in tests:
        if t['alone']: res[t['n']] = one(t)
    again = [t for t in tests if res[t['n']]['result'] in ('fail', 'timeout')]
    for i, t in enumerate(again):
        if time.time() - t0 > float(os.environ.get('MAX_SECONDS', 5400)) or i >= 300: print('not repeated:', len(again) - i); break
        first = res[t['n']]['result']; res[t['n']] = one(t, 2); res[t['n']]['first'] = first
    with open(os.path.join(OUT, 'results.jsonl'), 'w', encoding='utf-8') as fh:
        for n in sorted(res): fh.write(json.dumps(res[n], ensure_ascii=False) + '\n')
    c = {}
    for r in res.values(): c[r['result']] = c.get(r['result'], 0) + 1
    print(f'RESULT {len(res)} tests:', ', '.join(f'{k} {v}' for k, v in sorted(c.items())), f'({time.time() - t0:.0f} s)', flush=True)

# ---- fuzzing (tests rewritten for split/fz.h): FUZZ = seconds per test ----
def fuzz_one(t):
    """runs one test again and again with changed literals; seeds are the same everywhere -> lines "seed, what was changed, recorded values" """
    limit, N, t0 = float(os.environ['FUZZ']), int(os.environ.get('FUZZ_SEEDS', 1500)), time.time(); d = f'{WT}\\_t\\f{t["n"]}'; shutil.rmtree(host(d), ignore_errors=True); os.makedirs(host(d), exist_ok=True)
    S = lambda s: s.replace('{T}', WT).replace('{TS}', WT.replace('\\', '/')).replace('{tmp}', d); o = os.path.join(OUT, 'fuzz', f'{t["n"]}{os.environ.get("FUZZ_TAG", "")}.tsv'); os.makedirs(os.path.dirname(o), exist_ok=True); open(o, 'wb').close()
    e = dict(os.environ); env = {k: S(v) for k, v in t['env'].items()}; env.update({'FZ_OUT': ('Z:' + o.replace('/', '\\')) if WINE else o, 'TEMP': WT + '\\_tmp', 'TMP': WT + '\\_tmp'}); os.makedirs(host(WT + '\\_tmp'), exist_ok=True)      # under Wine the registry decides, see split.yml
    for k, v in env.items():
        if k == 'PATH+':
            if WINE: e['WINEPATH'] = v
            else: e['PATH'] = v + ';' + e['PATH']
        else: e[k] = v
    os.makedirs(host(S(t['cwd'])), exist_ok=True); nxt = bad = 0
    def last():
        b = open(o, 'rb').read().split(b'\n'); b = [x for x in b if x[:1].isdigit()]; return int(b[-1].split(b'\t')[0]) if b else -1
    while nxt < N and bad < 40 and time.time() - t0 < limit:
        e['FZ_FROM'] = str(nxt); kw = {'start_new_session': True} if WINE else {'creationflags': 0x200}
        try: p = subprocess.Popen((['wine'] if WINE else []) + [S(x) for x in t['cmd']] + [f'--gtest_repeat={N - nxt}'], cwd=host(S(t['cwd'])), env=e, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, **kw)
        except OSError as x: print('START', t['name'], x, flush=True); bad += 1; time.sleep(5); continue      # not enough memory for another program (Kyty reserves a lot)
        size, since, code = os.path.getsize(o), time.time(), None
        while code is None:
            try: code = p.wait(0.5)
            except subprocess.TimeoutExpired:
                z = os.path.getsize(o)
                if z != size: size, since = z, time.time()
                full = time.time() - t0 > limit; hang = time.time() - since > 15
                if full or hang:
                    if WINE:
                        try: os.killpg(p.pid, signal.SIGKILL)
                        except ProcessLookupError: pass
                    else: subprocess.run(['taskkill', '/F', '/T', '/PID', str(p.pid)], capture_output=True)
                    p.wait(); code = 'hang' if hang else 'time'
        l = max(last(), nxt - 1)
        if code == 'time' or l >= N - 1: break
        with open(o, 'ab') as fh: fh.write(f'\n{l + 1}\t\t{"HANG" if code == "hang" else "CRASH %s" % (code & 0xffffffff)}\n'.encode())
        nxt = l + 2; bad += 1
    shutil.rmtree(host(d), ignore_errors=True); return t['n'], last() + 1, bad, round(time.time() - t0, 1)

def fuzz_all(tests, workers):
    t0 = time.time()
    with cf.ThreadPoolExecutor(workers) as ex, open(os.path.join(OUT, 'fuzz.tsv'), 'w') as fh:
        for (n, k, bad, sec), t in zip(ex.map(fuzz_one, tests), tests): fh.write(f'{n}\t{t["name"]}\t{k}\t{bad}\t{sec}\n'); fh.flush()
    print(f'FUZZ {len(tests)} tests, {time.time() - t0:.0f} s', flush=True)

if WINE:
    tests = json.load(open(os.path.join(T, '_tests.json'), encoding='utf-8'))
    if len(sys.argv) > 5: k, n = map(int, sys.argv[5].split('/')); tests = tests[k::n]
    (fuzz_all if os.environ.get('FUZZ') else run_all)(tests, int(os.environ.get('WORKERS', 6)))
else:
    app = next(a for a in json.load(open(sys.argv[2], encoding='utf-8')) if a['id'] == sys.argv[3])
    os.makedirs(T + '\\_t\\list', exist_ok=True)
    if os.environ.get('UNITS'):       # projects that start their GoogleTest programs through ctest
        x = next((x.get('exes') for x in json.load(open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[2])), '..', 'split', 'split.json'), encoding='utf-8')) if x['id'] == app['id']), None)
        if x: app['tests'] = [{'kind': 'gtest', 'glob': g, 'cwd': 'target'} for g in x]
    tests, dirs = collect(app); json.dump(tests, open(os.path.join(T, '_tests.json'), 'w', encoding='utf-8'), ensure_ascii=False)
    if not tests: sys.exit('no tests found')
    if os.environ.get('UNITS'):       # only the tests that can reach Win32 functions
        U = {l.split('\t')[0]: int(l.split('\t')[3]) for l in open(os.environ['UNITS'], encoding='utf-8').read().split('\n')[1:] if l}; key = lambda t: re.sub(r'^(?:\w+/)*(\w+)(?:/\w+)?\.(\w+).*$', r'\1_\2', t['name'].split(' ')[-1])
        full = json.load(open(os.path.join(T, '_tests.json'), encoding='utf-8')); tests = [t for t in tests if t['kind'] == 'gtest' and U.get(key(t), 0)]; print(len(full), 'tests,', len(tests), 'can reach Win32 functions')
        m = int(os.environ.get('MAX_UNITS', 0)); tests = tests[::-(-len(tests) // m)] if m and len(tests) > m else tests; json.dump(tests, open(os.path.join(T, '_tests.json'), 'w', encoding='utf-8'), ensure_ascii=False)
    pack(app, dirs)       # before the run: the tests may change files
    if os.environ.get('FUZZ'):
        k = int(os.environ.get('WORKERS') or 4); fuzz_all(tests, k); os.environ['FUZZ_TAG'] = 'b'; fuzz_all(tests, k)      # twice: what differs here is not Wine's fault
    else: run_all(tests, 4)
