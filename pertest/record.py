"""Runs the tests of one bundled test program one per process under Frida and records, per test, the Windows functions
the program itself calls (agent.js), the DLLs loaded and the COM classes created, plus exit code and duration.

usage: python record.py KIND(ctest|gtest) TARGET_DIR OUT_JSONL SHARD(k/n) [LIMIT] [TIMEOUT]
The tests run in a worker process; when it makes no progress (Frida stuck in spawn or attach) it is killed and the next
one continues after the stuck test. Tests that timed out or got stuck are tried twice more at the end.
"""
import ctypes, json, os, re, subprocess, sys, tempfile, threading, time
from ctypes import wintypes
import frida

kind, target, out, shard = sys.argv[1:5]
limit = int(sys.argv[5]) if len(sys.argv) > 5 else 0
timeout = int(sys.argv[6]) if len(sys.argv) > 6 else 60
k, n = map(int, shard.split('/'))
agent = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'agent.js'), encoding='utf-8').read()

tests = []                                                     # (name, argv, cwd)
if kind == 'ctest':
    for t in json.load(open(os.path.join(target, 'ctest_tests.json'), encoding='utf-8-sig'))['tests']:
        if 'command' in t:
            props = {p['name']: p['value'] for p in t.get('properties', [])}
            cmd = [t['command'][0].replace('/', '\\')] + t['command'][1:]
            tests.append((t['name'], cmd, props.get('WORKING_DIRECTORY', os.path.dirname(cmd[0])).replace('/', '\\')))
else:
    exe = os.path.join(target, open(os.path.join(target, 'gtest_exe.txt'), encoding='utf-8-sig').read().strip())
    suite = None
    for line in subprocess.run([exe, '--gtest_list_tests'], cwd=os.path.dirname(exe), capture_output=True, text=True,
                               encoding='utf-8', errors='replace').stdout.splitlines():
        if line and not line.startswith(' '):
            suite = line.split('#')[0].strip()
        elif suite and line.strip():
            name = suite + line.split('#')[0].strip()
            tests.append((name, [exe, '--gtest_filter=' + name], os.path.dirname(exe)))
ONLY = os.environ.get('RECORD_ONLY')                      # worker: file with the names to run
tests = tests[k::n]
if limit:
    tests = tests[:limit]
print(f'{len(tests)} tests in shard {shard}', flush=True)

K = ctypes.WinDLL('kernel32', use_last_error=True)
K.OpenProcess.restype = wintypes.HANDLE
K.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
for f in ('WaitForSingleObject', 'TerminateProcess', 'GetExitCodeProcess', 'CloseHandle'):
    getattr(K, f).argtypes = {'WaitForSingleObject': [wintypes.HANDLE, wintypes.DWORD],
                              'TerminateProcess': [wintypes.HANDLE, wintypes.UINT],
                              'GetExitCodeProcess': [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)],
                              'CloseHandle': [wintypes.HANDLE]}[f]
dev = frida.get_local_device()
tmp = tempfile.mkdtemp()


def run(name, argv, cwd, i):
    flagfile = os.path.join(tmp, f'{i}.bin')
    msgs, lock = [], threading.Lock()
    rec = {'test': name}
    t0 = time.time()
    pid = dev.spawn(argv, cwd=cwd)
    h = K.OpenProcess(0x100000 | 0x1000 | 1, False, pid)       # SYNCHRONIZE | QUERY_LIMITED_INFORMATION | TERMINATE
    try:
        s = dev.attach(pid)
        sc = s.create_script(agent.replace('%FLAGS_PATH%', json.dumps(flagfile)))
        sc.on('message', lambda m, d: msgs.append(m))
        sc.load()
        dev.resume(pid)
        if K.WaitForSingleObject(h, timeout * 1000) != 0:
            rec['timeout'] = True
            K.TerminateProcess(h, 999)
            K.WaitForSingleObject(h, 5000)
    except Exception as e:
        rec['error'] = repr(e)[:300]
        K.TerminateProcess(h, 998)
    code = wintypes.DWORD()
    K.GetExitCodeProcess(h, ctypes.byref(code))
    K.CloseHandle(h)
    time.sleep(0.05)
    rec['exit'], rec['seconds'] = code.value, round(time.time() - t0, 2)
    flags = open(flagfile, 'rb').read() if os.path.exists(flagfile) else b''
    calls, mods, coms, nulls, errs, table = set(), [], set(), set(), [], 0
    for m in list(msgs):
        if m.get('type') != 'send':
            errs.append(m.get('description', str(m))[:200])
            continue
        p = m['payload']
        if p['t'] == 'imp':
            table += 1
            if p['id'] < len(flags) and flags[p['id']]:
                calls.add((p['dll'], p['name'], p['owner'] or '', p['via']))
        elif p['t'] == 'mod' and p['system']:
            mods.append(os.path.basename(p['path']).lower())
        elif p['t'] == 'com':
            coms.add((p['cls'], p['hr']))
        elif p['t'] == 'gpa_null':
            nulls.add((p['dll'] or '', p['name']))
        elif p['t'] == 'err':
            errs.append(p['m'][:200])
    rec.update(n_imports=table, calls=sorted(calls), loaded=sorted(set(mods)), com=sorted(coms), gpa_null=sorted(nulls))
    if errs:
        rec['errors'] = errs[:5]
    try:
        os.remove(flagfile)
    except OSError:
        pass
    return rec


def worker():
    names = json.load(open(ONLY, encoding='utf-8'))
    by = {t[0]: t for t in tests}
    with open(out, 'a', encoding='utf-8') as fh:
        for i, name in enumerate(names):
            r = run(*by[name], f'{os.getpid()}_{i}')
            fh.write(json.dumps(r) + '\n')
            fh.flush()
            if i < 3 or i % 25 == 0 or r.get('error') or r.get('timeout'):
                print(i, name, 'exit', r['exit'], r['seconds'], 's calls', len(r['calls']), 'of', r['n_imports'], r.get('error', ''),
                      r.get('errors', ''), 'TIMEOUT' if r.get('timeout') else '', flush=True)
        os._exit(0)


def records():
    d = {}
    if os.path.exists(out):
        for l in open(out, encoding='utf-8'):
            r = json.loads(l)
            if r['test'] not in d or not (r.get('timeout') or r.get('error')):
                d[r['test']] = r
    return d


if ONLY:
    worker()
order = [t[0] for t in tests]
todo = list(order)
for attempt in range(3):
    while todo:
        lst = os.path.join(tmp, 'todo.json')
        json.dump(todo, open(lst, 'w', encoding='utf-8'))
        p = subprocess.Popen([sys.executable, '-u', *sys.argv], env={**os.environ, 'RECORD_ONLY': lst})
        size, t0 = -1, time.time()
        while p.poll() is None:
            time.sleep(0.5)
            s = os.path.getsize(out) if os.path.exists(out) else 0
            if s != size:
                size, t0 = s, time.time()
            elif time.time() - t0 > timeout + 25:
                break
        n0 = len(todo)
        done = {json.loads(l)['test'] for l in open(out, encoding='utf-8')} if os.path.exists(out) else set()
        if p.poll() is None or p.returncode:
            subprocess.run(['taskkill', '/F', '/T', '/PID', str(p.pid)], capture_output=True)
            for exe in {os.path.basename(t[1][0]) for t in tests}:
                subprocess.run(['taskkill', '/F', '/IM', exe], capture_output=True)
            left = [t for t in todo if t not in done] if attempt == 0 else todo
            if attempt == 0 and left:
                print('stuck in', left[0], flush=True)
                with open(out, 'a', encoding='utf-8') as fh:
                    fh.write(json.dumps({'test': left[0], 'error': 'recorder stuck', 'exit': None, 'calls': [], 'com': [], 'loaded': [], 'gpa_null': [], 'n_imports': 0, 'seconds': 0}) + '\n')
                todo = left[1:]
                continue
        todo = []
    todo = [t for t in order if (lambda r: r is None or r.get('timeout') or r.get('error'))(records().get(t))]
    if not todo:
        break
    print('retry', todo, flush=True)
rec = records()
with open(out, 'w', encoding='utf-8') as fh:
    for t in order:
        if t in rec:
            fh.write(json.dumps(rec[t]) + '\n')
print(f'{len(rec)} of {len(order)} recorded, bad:', [t for t in order if t not in rec or rec[t].get('timeout') or rec[t].get('error')], flush=True)
