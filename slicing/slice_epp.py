"""Source slice of one Explorer++ test (Windows, clang-cl): the smallest set of files and functions that still builds and runs it.

Same method as slice_wx.py; the coverage data comes from clang (llvm-profdata / llvm-cov) instead of gcov.
1 run only that test in the coverage build with the smallest harness that reproduces its result: executed functions
2 delete every function of the .cpp files that was not executed, every other test and every file without executed code
3 link; functions that are referenced but were deleted come from a generated file traps.s: reaching one ends the program
4 check: same exit code, same result and same failure messages as the original test program

Harnesses, smallest first: plain (gtest main only), res (+ the program's resources and manifest), main (the project's Main.cpp + resources).
usage: python slice_epp.py TARGET_DIR TESTS_FILE OUT_DIR [workers]      TARGET_DIR: unpacked artifact of epp-clang.yml, at the path it was built in
"""
import bisect, ctypes, glob, hashlib, json, os, re, shutil, subprocess, sys, tempfile, time, traceback
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from slicelib import Text, apply, blank_inactive, branches, slice_id, trap_asm

ROOT = os.path.abspath(sys.argv[1])
SLN = f'{ROOT}\\Explorer++'
PROJ = ('Explorer++', 'Helper', 'TestExplorer++')
TMP = os.environ.get('RUNNER_TEMP', tempfile.gettempdir()) + '\\slice'
CFG = 'x64\\Release-Clang'
HARN = f'{HERE}\\harness'


def sh(cmd, **kw):
    return subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding='utf-8', errors='replace', **kw)


def argv(line):
    n = ctypes.c_int()
    f = ctypes.windll.shell32.CommandLineToArgvW
    f.restype = ctypes.POINTER(ctypes.c_wchar_p)
    p = f('x ' + line, ctypes.byref(n))
    return [p[i] for i in range(1, n.value)]


def tool(name):
    vs = [p for d in ('Enterprise', 'Professional', 'Community', 'BuildTools') for y in ('2022', '18', '2026')
          for p in glob.glob(f'C:\\Program Files\\Microsoft Visual Studio\\{y}\\{d}\\VC\\Tools\\Llvm\\x64\\bin\\{name}.exe')]
    return (vs + glob.glob(f'C:\\Program Files\\LLVM\\bin\\{name}.exe') + [name])[0]


CL, LLD, LIB, NM, PROFDATA, COV, CLANG = map(tool, ('clang-cl', 'lld-link', 'llvm-lib', 'llvm-nm', 'llvm-profdata', 'llvm-cov', 'clang'))
key = lambda p: os.path.normcase(os.path.abspath(p))

# ---------------------------------------------------------------- compile database from MSBuild's command logs
DB, PCH = {}, {}
real = {key(p): p for d in PROJ for p in glob.glob(f'{SLN}\\{d}\\**\\*.cpp', recursive=True)}


def read_tlogs(pat):
    out = []
    for d in PROJ:
        for f in glob.glob(f'{SLN}\\{d}\\{CFG}\\**\\{pat}', recursive=True) + glob.glob(f'{SLN}\\{CFG}\\**\\{pat}', recursive=True):
            t = open(f, encoding='utf-16').read().lstrip('\ufeff').splitlines()
            out += [(d, a, b, os.path.dirname(f)) for a, b in zip(t[::2], t[1::2]) if a.startswith('^')]
    return out


def is_src(x):
    return not x.startswith(('/', '-')) and x.lower().endswith(('.cpp', '.c', '.cc'))


for d, head, line, _ in read_tlogs('clang-cl.command.1.tlog'):
    a, fl, i, fo, pch = argv(line), [], 0, None, None
    cwd = f'{SLN}\\{d}'
    while i < len(a):
        x = a[i]
        if x[:3] in ('/Fo', '-Fo'):
            fo = x[3:]
        elif x[:3] in ('/Yu', '/Yc'):
            pch = x[3:]
        elif x[:3] in ('/Fp', '/Fd', '/FS', '/MP') or x in ('/c', '/GL', '/showIncludes', '/Gm-') or is_src(x) or x.startswith(('/O', '/Zi', '/ZI', '/Z7', '-fprofile', '-fcoverage', '/errorReport', '/W', '/nologo', '/FC', '/diagnostics')):
            pass
        elif x in ('/D', '/I', '/U', '/FI') and i + 1 < len(a):
            fl += [x + a[i + 1]] if x != '/I' else ['/I' + os.path.join(cwd, a[i + 1])]
            i += 1
        elif x.startswith('/I'):
            fl.append('/I' + os.path.join(cwd, x[2:]))
        else:
            fl.append(x)
        i += 1
    for s in head[1:].split('|'):
        s = real.get(key(s))
        if s:
            o = os.path.join(cwd, fo or CFG + '\\')
            if o.endswith(('\\', '/')):
                o += os.path.splitext(os.path.basename(s))[0] + '.obj'
            DB[s] = {'flags': fl, 'obj': o, 'cwd': cwd, 'proj': d, 'pch': pch}
rel = lambda s: os.path.relpath(s, SLN)
IS_TEST = lambda s: DB[s]['proj'] == 'TestExplorer++'
MAIN = next(s for s in DB if IS_TEST(s) and os.path.basename(s).lower() == 'main.cpp')
SKIP = {s for s in DB if os.path.basename(s).lower() in ('pch.cpp', 'clangcllibs.cpp')}

# link command of the test program: libraries, resources, manifest options
_l = next(x[2] for x in read_tlogs('lld-link.command.1.tlog') if x[0] == 'TestExplorer++')
LINKOPT, RES, LIBPATH, LIBS = [], [], [], []
for x in argv(_l):
    u = x.upper()
    p = lambda y: os.path.join(f'{SLN}\\TestExplorer++', y)
    if u.startswith('/LIBPATH:'):
        LIBPATH.append('/LIBPATH:' + p(x[9:]))
    elif u.endswith('.LIB') and not x.startswith('/'):
        if os.path.basename(u) not in ('HELPER.LIB', 'EXPLORER++.LIB', 'EXPLORER++.EXE.LIB', 'TESTEXPLORER++.LIB'):
            LIBS.append(p(x) if ('\\' in x) else x)
    elif u.startswith(('/SUBSYSTEM', '/MACHINE', '/NODEFAULTLIB', '/DELAYLOAD', '/DYNAMICBASE', '/NXCOMPAT')):
        LINKOPT.append(x)
# the test program takes the rest from the link of Explorer++.exe and from #pragma comment(lib) in ClangCLLibs.cpp: system libraries by name, vcpkg's by folder
LIBS += [x for d, f in (('Explorer++', 'lld-link'), ('Helper', 'llvm-lib')) for x in argv(next(y[2] for y in read_tlogs(f + '.command.1.tlog') if y[0] == d))
         if x.upper().endswith('.LIB') and '\\' not in x and not x.startswith('/') and x.upper() not in ('HELPER.LIB', 'EXPLORER++.LIB')]
LIBS += ['wbemuuid.lib', 'comsuppw.lib'] + glob.glob(f'{ROOT}\\vcpkg_installed\\x64-windows-static\\x64-windows-static\\lib\\*.lib')
LIBS = list(dict.fromkeys(x if '\\' in x else x.upper() for x in LIBS))
RES = glob.glob(f'{SLN}\\TestExplorer++\\{CFG}\\*.res')
MANIFESTS = [f'{SLN}\\TestExplorer++\\{m}' for m in ('common-controls.manifest', 'compatibility.manifest')]
CWD = f'{SLN}\\TestExplorer++\\{CFG}'
REF = f'{TMP}\\ref\\reference.exe'
DATA = f'{SLN}\\TestExplorer++\\Resources'            # files the tests read, next to the program


def profile_lib():
    """the coverage runtime of the compiler that is used (other versions on the machine write another file format)"""
    return sh([CLANG, '-print-resource-dir']).stdout.strip() + '\\lib\\windows\\clang_rt.profile-x86_64.lib'


# ---------------------------------------------------------------- tests: gtest macros
MAC = ('TEST', 'TEST_F', 'TEST_P', 'TYPED_TEST', 'TYPED_TEST_P')


def gtest_defs(tx):
    """(suite, name, begin, end) of the test bodies; name None: INSTANTIATE_TEST_SUITE_P(...)"""
    out = []
    for i, (k, a, b) in enumerate(tx.toks[:-2]):
        w = tx.s[a:b]
        if k != 'id' or (w not in MAC and w != 'INSTANTIATE_TEST_SUITE_P') or tx.toks[i + 1][1] not in tx.match:
            continue
        cp = tx.match[tx.toks[i + 1][1]]
        args = [x.strip() for x in tx.s[tx.toks[i + 1][2]:cp].split(',', 2)]
        nxt = tx.toks[bisect.bisect_right(tx.toks, cp, key=lambda t: t[1])]
        if w == 'INSTANTIATE_TEST_SUITE_P':
            out.append((args[1], None, a, nxt[2] if tx.s[nxt[1]] == ';' else cp + 1))
        elif tx.s[nxt[1]] == '{' and nxt[1] in tx.match:
            out.append((args[0], args[1], a, tx.match[nxt[1]] + 1))
    return out


TEXT = {}


def text_of(s):
    """source with the inactive preprocessor branches blanked, and its tokens"""
    if s not in TEXT:
        raw = open(s, encoding='utf-8-sig', errors='surrogateescape', newline='').read()
        marked, conds = branches(raw)
        t = f'{TMP}\\pp_{hashlib.md5(s.encode()).hexdigest()}.cpp'
        open(t, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(marked)
        body = raw
        if conds:
            r = subprocess.run([CL, *DB[s]['flags'], '-w', '/clang:-iquote' + os.path.dirname(s), '/E', t], capture_output=True, text=True, encoding='utf-8', errors='replace', cwd=DB[s]['cwd'])
            if r.returncode == 0:
                body = blank_inactive(raw, conds, r.stdout)
        os.remove(t)
        TEXT[s] = Text(body)
        TEXT[s].raw = raw
    return TEXT[s]


TEST_AT = {}
for s in DB:
    if IS_TEST(s):
        for m in re.finditer(r'\b(?:%s)\s*\(\s*(\w+)\s*,\s*(\w+)\s*\)' % '|'.join(MAC), open(s, encoding='utf-8', errors='replace').read()):
            TEST_AT[(m.group(1), m.group(2))] = s


def split_name(t):
    """Inst/Suite.Name/3 -> (Suite, Name)"""
    a, b = t.split('.', 1)
    p, n = a.split('/'), b.split('/')[0]
    return next((x for x in p if (x, n) in TEST_AT), p[0]), n


# ---------------------------------------------------------------- function records of the coverage build (once per job)
FUN = {}             # source -> [(name, [line, col, line, col])]
ANON = {}            # the same for members of anonymous namespaces, without the hash
DEF = {}             # symbol -> ('code'|'data', source)
INLINED = {}         # functions known from the coverage record only: always inlined, so no object has a symbol for them


def load_map():
    r = subprocess.run([PROFDATA, 'merge', '--sparse', *glob.glob(f'{TMP}\\ref0*.profraw'), '-o', f'{TMP}\\ref0.profdata'], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
    with open(f'{TMP}\\map.json', 'wb') as fh:
        r = subprocess.run([COV, 'export', REF, f'-instr-profile={TMP}\\ref0.profdata', '--skip-expansions', '--skip-branches'], stdout=fh, stderr=subprocess.PIPE)
    assert r.returncode == 0, r.stderr[-1000:]
    j = json.load(open(f'{TMP}\\map.json', encoding='utf-8'))
    for f in j['data'][0]['functions']:
        s = real.get(key(f['filenames'][0]))
        reg = next((g for g in f['regions'] if g[5] == 0), None)
        if s and reg:
            FUN.setdefault(s, {})[f['name'].replace(';', ':')] = reg[:4]
            INLINED[canon(f['name'])] = ('code', s)


def load_symbols(workers):
    objs = [(s, v['obj']) for s, v in DB.items() if os.path.exists(v['obj'])]
    with ThreadPoolExecutor(workers) as ex:
        for (s, _), out in zip(objs, ex.map(lambda x: sh([NM, x[1]]).stdout, objs)):
            for l in out.splitlines():
                p = l.split()
                if len(p) == 3 and p[1] in 'TtDdBbRrVvWwC' and not p[2].startswith('.'):
                    if p[2] not in DEF:
                        if '?A0x' in p[2]:
                            ANON[canon(p[2])] = ('code' if p[1] in 'TtWw' else 'data', s)
                        DEF[p[2]] = ('code' if p[1] in 'TtWw' and not p[2].startswith('??_') else 'data', s)


def canon(n):
    """clang prefixes functions with internal linkage by their file: 'Foo.cpp:name'"""
    return re.sub(r'\?A0x[0-9A-Fa-f]+', '?A0x', re.split('[:;]', n)[-1])      # and names anonymous namespaces by a hash of the path


# ---------------------------------------------------------------- running
def run(exe, test, env=None, timeout=60, cwd=None):
    js = f'{TMP}\\{os.path.basename(exe)}.json'
    if os.path.exists(js):
        os.remove(js)
    try:
        p = subprocess.run([exe, f'--gtest_filter={test}', f'--gtest_output=json:{js}'], cwd=cwd or CWD, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=timeout, env={**os.environ, **(env or {})})
        c, t = p.returncode, p.stdout.decode('utf-8', 'replace')
    except subprocess.TimeoutExpired:
        c, t = 'timeout', ''
    res, fails = None, []
    if os.path.exists(js):
        for su in json.load(open(js, encoding='utf-8', errors='replace')).get('testsuites', []):
            for x in su.get('testsuite', []):
                res = x.get('result')
                # the first line is file:line, which differs in a slice
                fails += [re.sub(r'<[0-9A-F]{2}[- ][0-9A-F .-]*>|0x[0-9A-Fa-f]+|\b[0-9A-F]{16}\b', '*', ' '.join(f['failure'].split('\n', 1)[-1].split())) for f in x.get('failures', [])]
    return {'exit': c, 'result': res, 'failed': sorted(fails), 'ok': res is not None and c in (0, 1), 'unreached': re.findall(r'slice_unreached: (\S+)', t)[:3], 'log': t[-1500:]}


def base_flags(s):
    return [*DB[s]['flags'], '/nologo', '/Od', '/Gy', '/Gw', '-w', '/EHsc' if not any(x.startswith('/EH') for x in DB[s]['flags']) else '/nologo']


def build_pch():
    """the projects' precompiled headers, without coverage; their include lists are the headers every slice needs"""
    def one(d):
        s = next((x for x in SKIP if DB[x]['proj'] == d and x.lower().endswith('pch.cpp')), None)
        if not s:
            return d, None
        out = f'{TMP}\\{d}.pch'
        r = sh([CL, *base_flags(s), '/Ycpch.h', '/FI' + f'{HARN}\\slice_unreached.h', '/Fp' + out, '/clang:-MD', '/clang:-MF' + out + '.d', '/c', s, '/Fo' + out + '.obj'], cwd=DB[s]['cwd'])
        assert r.returncode == 0, r.stdout[-2000:]
        return d, out
    with ThreadPoolExecutor(3) as ex:
        PCH.update(ex.map(one, PROJ))


def harness(workers):
    os.makedirs(f'{TMP}\\harness', exist_ok=True)
    fl = [x for x in base_flags(MAIN)]
    for n in ('gtest_main', 'slice_unreached'):
        r = sh([CL, *fl, '/c', f'{HARN}\\{n}.cpp', f'/Fo{TMP}\\harness\\{n}.obj'], cwd=DB[MAIN]['cwd'])
        assert r.returncode == 0, r.stdout[-2000:]
    # all objects of the coverage build except the program entry points: the harness runs of step 1 link against it
    names = {}
    for s in DB:
        if s != MAIN and os.path.exists(DB[s]['obj']):
            n = rel(s).replace('\\', '__') + '.obj'
            shutil.copy(DB[s]['obj'], f'{TMP}\\harness\\{n}')
            names[s] = f'{TMP}\\harness\\{n}'
    shutil.copytree(DATA, os.path.dirname(REF) + '\\Resources', dirs_exist_ok=True)
    r = link([DB[MAIN]['obj'], *names.values()], REF, '/nologo', True, COVLINK())
    assert r.returncode == 0, r.stdout[-2000:]
    open(f'{TMP}\\cov.rsp', 'w').write('\n'.join(f'"{x}"' for x in names.values()))
    r = sh([LIB, '/nologo', f'/OUT:{TMP}\\cov.lib', f'@{TMP}\\cov.rsp'])
    assert r.returncode == 0, r.stdout[-2000:]


def COVLINK():
    return ['/LIBPATH:' + os.path.dirname(profile_lib()), profile_lib(), '/INCLUDE:__llvm_profile_runtime']


def link(objs, exe, archive, res, extra=()):
    cmd = ['/nologo', '/demangle:no', '/errorlimit:0', '/OPT:REF', '/OPT:NOICF', '/INCREMENTAL:NO', *LINKOPT, *LIBPATH, *extra, '/OUT:' + exe, *objs, archive, *LIBS]
    if res:
        cmd += RES + ['/MANIFEST:EMBED', *['/MANIFESTINPUT:' + m for m in MANIFESTS]]
    rsp = exe + '.rsp'
    open(rsp, 'w', encoding='utf-8').write('\n'.join(f'"{x}"' if ' ' in x else x for x in cmd))
    return sh([LLD, '@' + rsp], cwd=f'{SLN}\\TestExplorer++')


NOEDIT, EXITF = {}, set()


def limit(s, name):
    return 'keep' if name in EXITF else NOEDIT.get(s, {}).get(name, 'drop')


def decl_start(tx, brace):
    """start of the definition whose body opens at `brace` (goes back over parameter lists and member initialisers)"""
    at = lambda pos: bisect.bisect_left(tx.toks, pos, key=lambda t: t[1])
    w = lambda i: tx.s[tx.toks[i][1]:tx.toks[i][2]] if 0 <= i < len(tx.toks) else ''
    j = at(brace) - 1
    while j >= 0:
        k, a, b = tx.toks[j]
        t = tx.s[a:b]
        if k == 'pp' or t in (';', '{'):
            break
        if t == ')' and tx.macro_call(j):
            break
        if k == 'op' and t == ')' and a in tx.close:
            j = at(tx.close[a]) - 1
            continue
        if k == 'op' and t == '}':
            o = at(tx.close[a]) if a in tx.close else -1
            n = o - 1
            while n > 0 and (w(n) in ('::', '>', '<') or tx.toks[n][0] == 'id') and w(n - 1) not in (',', ':'):
                n -= 1
            if o > 0 and tx.toks[o - 1][0] in ('id',) and w(n - 1) in (',', ':') and w(n - 2) not in ('public', 'private', 'protected'):
                j = n - 1
                continue
            break
        if t == ':' and w(j - 1) in ('public', 'private', 'protected'):
            break
        j -= 1
    begin = tx.toks[j + 1][1]
    cm = re.search(r'(?:^[ \t]*//[^\n]*\n\s*)+\Z|/\*(?:(?!\*/).)*\*/\s*\Z', tx.s[tx.gap(begin):begin], re.S | re.M)
    return begin - (len(cm.group(0)) if cm else 0)


def slice_test(name, outdir, workers):
    name, _, extra = name.partition('\t')         # extra: functions that the other system (Wine) reached in an earlier slice
    extra = {canon(x) for x in extra.split(',') if x}
    t0, suite_name = time.time(), split_name(name)
    src = TEST_AT.get(suite_name)
    rec = {'test': name, 'source': rel(src) if src else None}
    if not src:
        return {**rec, 'status': 'source-not-found'}
    sid = slice_id(name)
    w = tempfile.mkdtemp(dir=TMP, prefix='s_')
    shutil.copytree(DATA, f'{w}\\Resources')
    ref = run(REF, name, {'LLVM_PROFILE_FILE': f'{w}\\ref.profraw'})
    rec['reference'] = {k: ref[k] for k in ('exit', 'result', 'failed')}
    if not ref['ok']:
        return {**rec, 'status': 'reference-fails', 'log': ref['log'][-600:]}
    same = lambda r: r['ok'] and all(r[k] == ref[k] for k in ('exit', 'result', 'failed'))
    for v in ('plain', 'res', 'main'):
        exe, raw = f'{w}\\{v}.exe', f'{w}\\{v}.profraw'
        r = link([DB[src]['obj'], DB[MAIN]['obj'] if v == 'main' else f'{TMP}\\harness\\gtest_main.obj'], exe, f'{TMP}\\cov.lib', v != 'plain', COVLINK())
        if r.returncode:
            rec.setdefault('harness_notes', {})[v] = 'link: ' + r.stdout[:300]
            continue
        r = run(exe, name, {'LLVM_PROFILE_FILE': raw})
        if same(r) and os.path.exists(raw):
            break
        rec.setdefault('harness_notes', {})[v] = f"exit {r['exit']}, result {r['result']}, failed {[x[:120] for x in r['failed'][:2]]}"
    else:
        return {**rec, 'status': 'no-harness'}
    rec['harness'], res = v, v != 'plain'
    sh([PROFDATA, 'merge', '--sparse', raw, '-o', f'{w}\\p.profdata'])
    r = subprocess.run([PROFDATA, 'show', '--covered', f'{w}\\p.profdata'], capture_output=True, text=True, encoding='utf-8', errors='replace')
    executed = {l.strip().replace(';', ':') for l in r.stdout.splitlines() if l.strip()} | EXITF
    executed |= {n for f in FUN.values() for n in f if canon(n) in extra}
    root, state = f'{w}\\slice', {}

    def st(s):
        if s in state:
            return state[s]
        tx, fns = text_of(s), FUN.get(s, {})
        cand, exe_r = [], set()
        for n, g in fns.items():
            a, b = tx.pos(g[0], g[1]), tx.pos(g[2], g[3]) - 1
            if tx.s[a:a + 1] != '{' or tx.match.get(a) != b:
                continue
            if n in executed:
                exe_r.add((a, b))
            if not re.search(r'<lambda|\$_\d|lambda_\d', n):
                cand.append({'name': n, 'a': a, 'b': b})
        cand = [c for c in cand if (c['a'], c['b']) not in exe_r]
        for c in cand:
            c['s'] = decl_start(tx, c['a'])
        cut = [(a, b) for su, n, a, b in gtest_defs(tx) if (su, n) != suite_name and not (n is None and su == suite_name[0])] if IS_TEST(s) else []
        state[s] = {'tx': tx, 'cand': cand, 'cut': cut, 'mode': {c['name']: limit(s, c['name']) for c in cand}, 'n_fn': len({tuple(g) for g in fns.values()}), 'n_exec': len(exe_r)}
        return state[s]

    def render(s):
        x = st(s)
        ed = [(a, b, '') for a, b in x['cut']]
        for c in x['cand']:
            m = x['mode'][c['name']]
            if m == 'keep' or any(a <= c['a'] < b for a, b in x['cut']):
                continue
            ed.append((c['a'], c['b'] + 1, f'{{ slice_unreached("{canon(c["name"])}"); }}') if m == 'stub' else (c['s'], c['b'] + 1, ''))
        ed.sort(key=lambda e: (e[0], -e[1]))
        keep, end = [], -1
        for e in ed:
            if e[0] >= end:
                keep.append(e)
                end = e[1]
        t = apply(x['tx'].s, keep)
        # keep the line structure when mapping errors back; squeezing happens on the text that is written
        return re.sub(r'\n[ \t\r]*(?:\n[ \t\r]*)+\n', '\n\n', t), keep

    objname = lambda s: f'{w}\\obj\\' + rel(s).replace('\\', '__') + '.obj'

    def build(s):
        x, dst, obj = st(s), f'{root}\\{rel(s)}', objname(s)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        os.makedirs(os.path.dirname(obj), exist_ok=True)
        for step in range(12):
            text, edits = render(s)
            h = hashlib.md5((s + text).encode('utf-8', 'surrogateescape')).hexdigest()
            if x.get('hash') == h == x.get('disk'):
                return True
            open(dst, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(text)
            x['disk'] = h             # differs from 'hash' after an edit that did not compile
            ck = f'{TMP}\\cache\\{h}'
            if not os.path.exists(ck + '.obj'):
                d = DB[s]
                use = ['/Yupch.h', '/Fp' + PCH[d['proj']]] if PCH.get(d['proj']) and d['pch'] else []
                r = sh([CL, *base_flags(s), *use, '/FI' + f'{HARN}\\slice_unreached.h', '/clang:-iquote' + os.path.dirname(s), '/clang:-ferror-limit=0', '/clang:-MD', f'/clang:-MF{ck}.d', '/c', dst, f'/Fo{ck}.obj'], cwd=d['cwd'])
                if r.returncode:
                    x['error'] = r.stdout[-1500:]
                    errs = re.findall(r'^(.*?)\((\d+),\d+\):\s*(?:fatal )?(?:error|note): (.*)$', r.stdout, re.M)
                    bad = {int(n) for p, n, _ in errs if key(p) == key(dst)}
                    names = {q.split('::')[-1].split('(')[0].lstrip('~') for _, _, m in errs for q in re.findall(r"'([^']+)'", m) if not q.startswith(('class ', 'struct ', 'const class ', 'const struct '))}
                    hit = 0
                    nl = [m.end() for m in re.finditer('\n', text)]
                    for c in x['cand']:
                        m = x['mode'][c['name']]
                        if m == 'keep':
                            continue
                        by_name = m == 'drop' and any(len(n) > 2 and re.match(r'\?(?:\?[01])?%s@' % re.escape(n), canon(c['name'])) for n in names)
                        at = text.find(f'slice_unreached("{canon(c["name"])}")') if m == 'stub' else -1
                        if by_name or (at >= 0 and bisect.bisect_right(nl, at) + 1 in bad):
                            x['mode'][c['name']] = 'stub' if m == 'drop' else 'keep'
                            NOEDIT.setdefault(s, {})[c['name']] = x['mode'][c['name']]
                            hit += 1
                    if not hit:
                        lvl = 'drop' if 'drop' in x['mode'].values() else 'stub'
                        rec.setdefault('fallback', []).append(f"{rel(s)}: {lvl}: " + next((m for _, _, m in errs), r.stdout[-200:])[:160])
                        for n, m in x['mode'].items():
                            if m == lvl:
                                x['mode'][n] = 'stub' if lvl == 'drop' else 'keep'
                                NOEDIT.setdefault(s, {})[n] = x['mode'][n]
                    continue
            shutil.copy(ck + '.obj', obj)
            x.update(hash=h, text=text, dep=ck + '.d')
            return True
        return False

    roots = {src} | ({MAIN} if v == 'main' else set())
    live = roots | {s for s, fns in FUN.items() if s in DB and s not in SKIP and (s != MAIN or v == 'main') and any(n in executed for n in fns)}
    hobj = [f'{TMP}\\harness\\slice_unreached.obj'] + ([] if v == 'main' else [f'{TMP}\\harness\\gtest_main.obj'])
    traps, no_trap, rec['restored'], pruned = set(), set(), 0, False
    put_back = set()          # functions restored because the slice reached them; the last pruning leaves them
    exe = f'{w}\\{sid}.exe'
    for it in range(60):
        todo = sorted(live)
        with ThreadPoolExecutor(workers) as ex:
            ok = list(ex.map(build, todo))
        if not all(ok):
            bad = [s for s, k in zip(todo, ok) if not k]
            return {**rec, 'status': 'compile-failed', 'files': [rel(b) for b in bad], 'log': state[bad[0]]['error']}
        open(f'{w}\\traps.s', 'w').write(trap_asm(traps))
        r = sh([CLANG, '--target=x86_64-pc-windows-msvc', '-c', f'{w}\\traps.s', '-o', f'{w}\\traps.obj'])
        assert r.returncode == 0, r.stdout[-1500:]
        ar, rsp = f'{w}\\l{it}.lib', f'{w}\\l.rsp'
        rest = sorted(live - roots)
        open(rsp, 'w').write('\n'.join(f'"{objname(s)}"' for s in rest))
        if rest:
            r = sh([LIB, '/nologo', f'/OUT:{ar}', '@' + rsp])
            assert r.returncode == 0, r.stdout[-1500:]
        else:
            ar = '/nologo'
        r = link([objname(s) for s in sorted(roots)] + hobj + [f'{w}\\traps.obj'], exe, ar, res, [f'/lldmap:{w}\\map'])
        if r.returncode:
            und, twice = set(re.findall(r'undefined symbol: (\S+)', r.stdout)), set(re.findall(r'duplicate symbol: (\S+)', r.stdout))
            progress = bool(traps & twice)
            traps -= twice
            for u in und:
                kind, home = DEF.get(u) or ANON.get(canon(u)) or INLINED.get(canon(u), (None, None))
                own = [c for c in st(home)['cand'] if canon(c['name']) == canon(u)] if home and '?A0x' in u and home in live else []
                if own and u not in no_trap:
                    # the name of a member of an anonymous namespace depends on the folder the file is compiled in: a body in the file instead
                    for c in state[home]['cand']:
                        if any((c['a'], c['b']) == (o['a'], o['b']) for o in own) and state[home]['mode'][c['name']] == 'drop':
                            state[home]['mode'][c['name']], progress = 'stub', True
                elif kind == 'code' and u not in no_trap:
                    progress |= u not in traps
                    traps.add(u)
                elif home and home not in live and home != MAIN:
                    live.add(home)
                    progress = True
            if not progress:
                return {**rec, 'status': 'link-failed', 'log': r.stdout[-1500:]}
            continue
        fin = run(exe, name)
        back = [n for n in fin['unreached'] if n not in no_trap]
        if not back and same(fin) and not pruned:
            # what earlier steps or other tests made necessary may not be: try once more without every function that does nothing
            pruned, n, names = True, 0, {canon(x) for x in re.findall(r'\S+', open(f'{w}\\map', encoding='utf-8', errors='replace').read())}
            for s in live:
                used_r = {(c['a'], c['b']) for c in state[s]['cand'] if canon(c['name']) in names}
                for c in state[s]['cand']:
                    m = state[s]['mode'][c['name']]
                    if (s, c['a'], c['b']) not in put_back and (m == 'stub' or (m == 'keep' and (c['a'], c['b']) not in used_r)):
                        state[s]['mode'][c['name']], n = 'drop', n + 1
            if n:
                continue
        if not back:
            break
        for n in back:
            no_trap |= {n, canon(n)}
            traps -= {n, canon(n)}
            rec['restored'] += 1
            homes = [s for s in FUN if s in DB and any(canon(k) == canon(n) for k in FUN[s])]
            if not homes and n in DEF and DEF[n][1] != MAIN:
                live.add(DEF[n][1])
            for s in homes:
                if s not in live and len(homes) > 1:
                    continue
                live.add(s)
                hit = {(c['a'], c['b']) for c in st(s)['cand'] if canon(c['name']) == canon(n)}
                put_back |= {(s, *h) for h in hit}
                for c in state[s]['cand']:
                    if (c['a'], c['b']) in hit:
                        state[s]['mode'][c['name']] = 'keep'
                        EXITF.add(c['name'])
    mp = open(f'{w}\\map', encoding='utf-8', errors='replace').read()
    used = {re.split(r'[\\/(]', x)[-1] for x in re.findall(r'(\S+\.obj)\)?:\(', mp)}       # object files that contribute a section
    assert os.path.basename(objname(src)) in used, 'link map not understood: ' + mp[:600]
    live = roots | {s for s in live if os.path.basename(objname(s)) in used}
    # lld-link wants a definition for every symbol of the objects, also where /OPT:REF removes the reference afterwards
    traps &= {l.split()[-1] for s in live for l in sh([NM, '--undefined-only', objname(s)]).stdout.splitlines() if l.split()}
    open(f'{w}\\traps.s', 'w').write(trap_asm(traps))
    for s in state:
        if s not in live and os.path.exists(f'{root}\\{rel(s)}'):
            os.remove(f'{root}\\{rel(s)}')
    good = same(fin)
    code = lambda t: sum(1 for l in re.sub(r'/\*.*?\*/|//[^\n]*', '', t, flags=re.S).splitlines() if l.strip())
    rec.update(slice={k: fin[k] for k in ('exit', 'result', 'failed', 'unreached')}, traps=len(traps), n_files_executed=sum(any(n in executed for n in f) for f in FUN.values()))
    rec['files'] = [{'file': rel(s), 'functions': state[s]['n_fn'], 'executed': state[s]['n_exec'], 'stubbed': state[s]['text'].count('{ slice_unreached('),
                     'deleted': len({(c['a'], c['b']) for c in state[s]['cand'] if state[s]['mode'][c['name']] == 'drop'}), 'lines_before': code(state[s]['tx'].raw), 'lines_after': code(state[s]['text'])} for s in sorted(live)]
    if good:
        assert all(state[s]['hash'] == state[s]['disk'] for s in live), 'source on disk is not the compiled one'
        d, common, heads = f'{outdir}\\{sid}', f'{outdir}\\common', set()
        shutil.copytree(root, d, dirs_exist_ok=True)
        shutil.copy(exe, f'{d}\\{sid}.exe')
        shutil.copy(f'{w}\\traps.s', f'{d}\\traps.s')
        deps = [state[s]['dep'] for s in live] + [PCH[p] + '.d' for p in {DB[s]['proj'] for s in live} if PCH.get(p)]
        for f in deps:
            for p in re.findall(r'(?:\\ |[^\s])+', re.sub(r'\\\r?\n', ' ', open(f, encoding='utf-8', errors='replace').read())):
                p = os.path.abspath(p.replace('\\ ', ' '))
                if key(p).startswith(key(ROOT) + '\\') and os.path.isfile(p) and not p.lower().endswith(('.cpp', '.pch')):
                    heads.add(p)
        for p in heads:
            q = f'{common}\\{os.path.relpath(p, ROOT)}'
            if not os.path.exists(q):
                os.makedirs(os.path.dirname(q), exist_ok=True)
                shutil.copy(p, q)
        rec['n_headers'] = sum(key(p).startswith(tuple(key(f'{SLN}\\{x}') + '\\' for x in PROJ)) for p in heads)
        rec['n_headers_third_party'] = len(heads) - rec['n_headers']
        # build script: paths of the original tree are replaced by the shared folder ..\common
        fix = lambda x: re.sub(re.escape(ROOT + '\\'), lambda m: '%~dp0..\\common\\', x, flags=re.I)
        L = ['@echo off', 'rem Builds this slice: run in an "x64 Native Tools" prompt with the LLVM tools (clang-cl, lld-link)', 'cd /d %~dp0', 'mkdir obj 2>nul']
        q = lambda x: f'"{x}"' if re.search(r'[\s;&=]', x) else x
        for s in sorted(live):
            L.append(' '.join(q(fix(x)) for x in ['clang-cl', *base_flags(s), '/FI' + '%~dp0..\\common\\harness\\slice_unreached.h', '/clang:-iquote' + os.path.dirname(s), '/c', rel(s), '/Foobj\\' + rel(s).replace('\\', '__') + '.obj']) + ' || exit /b 1')
        for h in ['slice_unreached'] + ([] if v == 'main' else ['gtest_main']):
            L.append(' '.join(q(fix(x)) for x in ['clang-cl', *base_flags(MAIN), '/c', f'..\\common\\harness\\{h}.cpp', f'/Foobj\\{h}.obj']) + ' || exit /b 1')
        L.append('clang --target=x86_64-pc-windows-msvc -c traps.s -o obj\\traps.obj || exit /b 1')
        L.append(' '.join(q(fix(x)) for x in ['lld-link', '/nologo', '/OPT:REF', *LINKOPT, *LIBPATH, f'/OUT:{sid}.exe', 'obj\\*.obj', *LIBS, *([*RES, '/MANIFEST:EMBED', *['/MANIFESTINPUT:' + m for m in MANIFESTS]] if res else [])]))
        open(f'{d}\\build.cmd', 'w').write('\r\n'.join(L) + '\r\n')
        for p in [x for x in LIBS if '\\' in x] + (RES + MANIFESTS if res else []):
            t = f'{common}\\{os.path.relpath(p, ROOT)}'
            if key(p).startswith(key(ROOT)) and not os.path.exists(t):
                os.makedirs(os.path.dirname(t), exist_ok=True)
                shutil.copy(p, t)
        shutil.copytree(HARN, f'{common}\\harness', dirs_exist_ok=True)
        used_data = [f for f in os.listdir(DATA) if any(f in state[s]['text'] for s in live)]
        for f in used_data:
            os.makedirs(f'{d}\\Resources', exist_ok=True)
            (shutil.copytree if os.path.isdir(f'{DATA}\\{f}') else shutil.copy)(f'{DATA}\\{f}', f'{d}\\Resources\\{f}')
        rec['resources'] = used_data
        if any('GetResourcesDirectoryPath' in state[s]['text'] for s in live):
            os.makedirs(f'{d}\\Resources', exist_ok=True)
        fin = run(f'{d}\\{sid}.exe', name, cwd=d)          # once more in its own folder, with only the files that belong to it
        if not same(fin):
            shutil.copytree(DATA, f'{d}\\Resources', dirs_exist_ok=True)
            rec['resources'], fin = ['all'], run(f'{d}\\{sid}.exe', name, cwd=d)
        good = same(fin)
        if not good:
            shutil.rmtree(d)
    rec['status'] = 'ok' if good else 'result-differs'
    if not good:
        rec['log'] = fin['log'][-800:]
        rec['test_source'] = state[src]['text'][-2500:]
        rec['test_modes'] = [(c['name'][:120], state[src]['mode'][c['name']]) for c in state[src]['cand']][:40]
        rec['n_covered'] = len(executed)
    rec['seconds'] = round(time.time() - t0, 1)
    if good:
        json.dump(rec, open(f'{d}\\slice.json', 'w'), indent=1)
    shutil.rmtree(w, ignore_errors=True)
    return rec


if __name__ == '__main__':
    tests, outdir = [l.rstrip('\n') for l in open(sys.argv[2], encoding='utf-8') if l.strip()], os.path.abspath(sys.argv[3])
    workers = int(sys.argv[4]) if len(sys.argv) > 4 else os.cpu_count()
    for d in (outdir, f'{TMP}\\cache'):
        os.makedirs(d, exist_ok=True)
    t0 = time.time()
    lap = lambda what: print(f'{time.time() - t0:6.0f}s {what}', flush=True)
    print(CL, COV, NM, len(DB), 'files,', len(LIBS), 'libraries,', RES, REF, flush=True)
    print('flags', DB[MAIN]['flags'], 'link', LINKOPT, LIBPATH, LIBS[:60], flush=True)
    build_pch()
    lap('precompiled headers')
    harness(workers)
    lap('harness, reference program ' + profile_lib())
    r = run(REF, tests[0].split('\t')[0], {'LLVM_PROFILE_FILE': f'{TMP}\\ref0.profraw'})
    lap(f"reference run: {r['exit']} {r['result']}")
    load_map()
    lap(f'function map: {sum(map(len, FUN.values()))} functions in {len(FUN)} files')
    load_symbols(workers)
    lap(f'{len(DEF)} symbols')
    with open(f'{outdir}\\results_{os.environ.get("SHARD", "0")}.jsonl', 'w') as fh:
        for t in tests:
            try:
                r = slice_test(t, outdir, workers)
            except Exception:
                r = {'test': t.split('\t')[0], 'status': 'exception', 'log': traceback.format_exc()[-1500:]}
            fh.write(json.dumps(r) + '\n')
            fh.flush()
            fs = [f for f in r.get('files') or [] if isinstance(f, dict)]
            lap(' '.join(map(str, (r['status'], r['test'], r.get('harness', ''), r.get('harness_notes', ''), 'restored', r.get('restored', ''), 'traps', r.get('traps', ''), r.get('fallback', ''), r.get('seconds', ''),
                                   f"files {len(fs)}/{r.get('n_files_executed', '')} lines {sum(f['lines_after'] for f in fs)}/{sum(f['lines_before'] for f in fs)}", r.get('slice', ''), (r.get('log') or '')[-900:] if r['status'] != 'ok' else ''))))
