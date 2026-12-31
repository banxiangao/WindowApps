"""Cuts a program into its smallest units: for every GoogleTest test, the functions that can be reached from it through the relocations of the object files
(what a linker keeps with /Gy /OPT:REF), without running or linking anything.
usage: units.py BUILD_DIR SDK_LIB_DIR OUT_PREFIX     -> OUT_PREFIX.tsv: test, functions of the project, their bytes, Win32 functions;  OUT_PREFIX.json: the function lists"""
import collections, glob, json, mmap, os, re, struct, sys
u16 = lambda b, o: struct.unpack_from('<H', b, o)[0]; u32 = lambda b, o: struct.unpack_from('<I', b, o)[0]
def implib(f):
    b = open(f, 'rb').read(); p = 8
    while p + 60 <= len(b):
        n = int(b[p + 48:p + 58]); q = p + 60
        if n > 20 and b[q:q + 4] == b'\0\0\xff\xff' and u16(b, q + 4) == 0: a = b[q + 20:q + n].split(b'\0'); yield a[0].decode('latin-1'), a[1].decode('latin-1').lower()
        p = q + n + (n & 1)
def members(f):
    b = open(f, 'rb').read()
    if f.lower().endswith('.obj'): yield f, b; return
    p = 8
    while p + 60 <= len(b):
        n = int(b[p + 48:p + 58]); nm = b[p:p + 16].rstrip()
        if nm not in (b'/', b'//', b'/<HYBRIDMAP>/'): yield f + ':' + str(p), b[p + 60:p + 60 + n]
        p += 60 + n + (n & 1)
SEC = []        # (size, is code, [names of referenced symbols], [sections in the same object])
DEF = {}; GL = [0]
def load(b):
    if len(b) < 20: return
    big = b[:4] == b'\0\0\xff\xff'
    if big:
        if u16(b, 4) < 2 or len(b) < 56: return
        if b[12:28] == bytes.fromhex('38feb30ca5d9ab4dac9bd6b6222653c2'): GL[0] += 1; return
        ns, ps, n = u32(b, 44), u32(b, 48), u32(b, 52); so, ss = 56, 20
    else:
        if u16(b, 0) != 0x8664: return
        ns, ps, n = u16(b, 2), u32(b, 8), u32(b, 12); so, ss = 20 + u16(b, 16), 18
    if not ps: return
    st = ps + n * ss; base = len(SEC); names = {}; local = {}
    def nm(o): return (b[st + u32(b, o + 4):b.index(0, st + u32(b, o + 4))] if u32(b, o) == 0 else b[o:o + 8].rstrip(b'\0')).decode('latin-1')
    for i in range(ns):
        o = so + 40 * i; SEC.append([u32(b, o + 16), bool(u32(b, o + 36) & 0x20), [], b[o:o + 8].rstrip(b'\0')])
    i = 0
    while i < n:
        o = ps + i * ss; s = struct.unpack_from('<i', b, o + 12)[0] if big else struct.unpack_from('<h', b, o + 12)[0]; cl, aux = b[o + ss - 2], b[o + ss - 1]; m = nm(o)
        if s > 0:
            if cl == 2: DEF.setdefault(m, base + s - 1); names[i] = m
            else:
                names[i] = base + s - 1
                if '_Test@' in m: DEF.setdefault(m, base + s - 1)      # clang: tests in an unnamed namespace are local symbols
        else:
            names[i] = m
            if cl == 105 and aux: weak = u32(b, o + ss); names[i] = ('weak', m, weak)
        i += 1 + aux
    for i in range(ns):
        o = so + 40 * i; r, k = u32(b, o + 24), u16(b, o + 32); fl = u32(b, o + 36)
        if fl & 0x01000000 and k == 0xffff: k = u32(b, r) - 1; r += 10
        if SEC[base + i][3].startswith((b'.debug', b'.xdata', b'.pdata', b'.drectve', b'.CRT', b'.chks')): continue
        SEC[base + i][2] = [names.get(x) for x in {u32(b, r + 10 * j + 4) for j in range(k)}]
D, SDK, O = sys.argv[1:4]
api = {}
for f in glob.glob(SDK + '/*.lib') + glob.glob(SDK + '/*.Lib'):
    for n, d in implib(f):
        if not re.match(r'(ucrt|api-ms-win-crt|vcruntime|msvc)', d): api.setdefault(n, d)
files = [f for f in glob.glob(D + '/**/*', recursive=True) if f.lower().endswith('.obj')]
libs = [f for f in glob.glob(D + '/**/*.lib', recursive=True) if not re.search(r'g(test|mock)|benchmark', os.path.basename(f), re.I) and os.path.getsize(f) < 300 << 20]
seen = set()
for f in files + libs:
    try:
        for n, b in members(f): load(b)
    except Exception as x: print('skip', f, x)
print(f'{len(files)} objects, {len(libs)} libraries, {len(SEC)} sections, {len(DEF)} symbols, {GL[0]} objects without machine code, {len(api)} Win32 names', flush=True)
STOP = re.compile(r'@testing@@|@fz@@')
own = {v: k for k, v in DEF.items()}
NOT_OWN = re.compile(r'@std@@|@testing@|@fz@@|@ATL@@|^__|^\?\?_C|@__ExceptionPtr|_Test@|@stdext@@|@fmt@@|@nlohmann')
NOISE = set('''GetLastError SetLastError GetProcessHeap HeapAlloc HeapFree HeapReAlloc EnterCriticalSection LeaveCriticalSection InitializeCriticalSection InitializeCriticalSectionEx InitializeCriticalSectionAndSpinCount DeleteCriticalSection AcquireSRWLockExclusive ReleaseSRWLockExclusive
AcquireSRWLockShared ReleaseSRWLockShared TryAcquireSRWLockExclusive SleepConditionVariableSRW WakeAllConditionVariable WakeConditionVariable QueryPerformanceCounter QueryPerformanceFrequency GetCurrentThreadId GetCurrentProcessId GetSystemTimeAsFileTime GetSystemTimePreciseAsFileTime IsDebuggerPresent OutputDebugStringA OutputDebugStringW
IsProcessorFeaturePresent GetModuleHandleW GetModuleHandleA GetProcAddress RtlCaptureContext RtlLookupFunctionEntry RtlVirtualUnwind UnhandledExceptionFilter SetUnhandledExceptionFilter TerminateProcess GetCurrentProcess InitializeSListHead RaiseException LocalFree LocalAlloc FormatMessageA FormatMessageW CloseHandle LoadLibraryExW LoadLibraryW FreeLibrary EncodePointer DecodePointer DebugBreak GetTickCount GetTickCount64 Sleep __C_specific_handler'''.split())
tests = collections.defaultdict(list)
for n in DEF:
    m = re.match(r'\?TestBody@(\w+)_Test@', n)
    if m: tests[m.group(1)].append(n)
byclass = collections.defaultdict(list)
for n in DEF:
    for c in set(re.findall(r'[@V?](\w+)_Test@', n)):
        if c in tests: byclass[c].append(n)
res = {}
with open(O + '.tsv', 'w', encoding='utf-8') as fh:
    fh.write('unit\tfunctions\tbytes\twin32\twin32 functions\n')
    for t in sorted(tests):
        todo = [DEF[n] for n in tests[t] + byclass[t]]; done = set(todo); w = set(); fn = []; size = 0
        while todo:
            s = todo.pop(); z = SEC[s]; nm = own.get(s, '')
            if STOP.search(nm) and not re.search(re.escape(t) + '_Test@', nm): continue
            if z[1] and nm and not NOT_OWN.search(nm): fn.append(nm); size += z[0]
            for r in z[2]:
                if isinstance(r, tuple): r = r[1] if r[1] in DEF else None
                if r is None: continue
                if isinstance(r, str):
                    x = r[6:] if r.startswith('__imp_') else r
                    if r in DEF: r = DEF[r]
                    elif x in api:
                        if x not in NOISE: w.add(x)
                        continue
                    else: continue
                if r not in done: done.add(r); todo.append(r)
        res[t] = {'functions': sorted(fn), 'bytes': size, 'win32': sorted(w)}
        fh.write(f'{t}\t{len(fn)}\t{size}\t{len(w)}\t{" ".join(sorted(w))}\n')
json.dump(res, open(O + '.json', 'w'))
print(len(res), 'units,', sum(1 for r in res.values() if r['win32']), 'of them can reach Win32 functions')
