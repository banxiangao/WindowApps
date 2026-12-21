"""Exported functions of Windows system DLLs called by the test processes, from drcov logs or from Frida.

drcov (mode calls):
An exported function counts as called in a process when a basic block starts at its entry address (its RVA). Each
drcov log is one process; its role (test / test-child / tool) comes from processes.csv (Sysmon) by process id.
Forwarded exports have no code of their own; calls through them show up at the DLL that implements them (e.g. most of
kernel32's file functions as kernelbase.dll!CreateFileW).
Writes into OUT:
  functions.csv       role, process image, DLL, function, number of processes of that role and image that called it
  summary_calls.json  per DLL the number of called functions, and every DLL!function with the number of test processes
Frida (mode frida, frida_calls.json of frida_trace.py): the functions each hooked process called, with the classes
of callers seen in the first calls (system, module, nomodule); callers outside Windows = module or nomodule.
usage: python summarize_calls.py OUT DRCOV_LOG_DIR|FRIDA_JSON   (drcov: needs pefile)
"""
import csv, glob, json, ntpath, os, re, shutil, sys
from collections import defaultdict
import pefile

out, logdir = sys.argv[1], sys.argv[2]
if logdir.lower().endswith('.json') and not os.path.exists(logdir):
    json.dump({'error': f'no Frida output ({logdir})'}, open(os.path.join(out, 'summary_calls.json'), 'w'))
    print('no Frida output')
    sys.exit(0)
os.makedirs(os.path.join(out, 'drcov_sample'), exist_ok=True)
for f in sorted(glob.glob(os.path.join(logdir, 'drcov.*.log')), key=os.path.getsize)[:2]:
    shutil.copy(f, os.path.join(out, 'drcov_sample'))       # raw logs for checking the parser

pid_role = defaultdict(list)                      # pid -> [(image name, role)]
pc = os.path.join(out, 'processes.csv')
if os.path.exists(pc):
    for r in csv.DictReader(open(pc, encoding='utf-8')):
        pid_role[str(int(r['pid'] or -1))].append((ntpath.basename(r['image']).lower(), r['role']))


def role_of(pid, image):
    cands = pid_role.get(pid, [])
    for img, r in cands:
        if img == image:
            return r
    return cands[0][1] if cands else 'unknown'


_exports = {}


def exports(path):
    """RVA -> [names] of the non-forwarded exports of a DLL (cached by path)."""
    if path not in _exports:
        m = defaultdict(list)
        try:
            pe = pefile.PE(path, fast_load=True)
            pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT']])
            for s in getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None).symbols if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT') else []:
                if s.forwarder:
                    continue
                m[s.address].append(s.name.decode() if s.name else f'#{s.ordinal}')
            pe.close()
        except Exception as e:                    # unreadable file: no exports
            print('exports failed:', path, e, file=sys.stderr)
        _exports[path] = dict(m)
    return _exports[path]


def parse_log(f):
    """yields (module path, set of block offsets relative to the module base)."""
    lines = open(f, encoding='utf-8', errors='replace').read().splitlines()
    cols, mods, i = None, {}, 0
    while i < len(lines):
        ln = lines[i]
        if ln.startswith('Columns:'):
            cols = [c.strip() for c in ln[len('Columns:'):].split(',')]
        elif ln.startswith('BB Table:'):
            break
        elif cols and re.match(r'^\s*\d+\s*,', ln):
            parts = [p.strip() for p in ln.split(',', len(cols) - 1)]
            row = dict(zip(cols, parts))
            mods[int(row['id'])] = row
        i += 1
    blocks = defaultdict(set)
    for ln in lines[i + 1:]:
        m = re.match(r'^module\[\s*(\d+)\]:\s*0x([0-9a-fA-F]+)', ln)
        if m:
            blocks[int(m.group(1))].add(int(m.group(2), 16))
    by_path = defaultdict(set)
    for mid, offs in blocks.items():
        row = mods.get(mid)
        if not row:
            continue
        # a module may be listed in several segments; offsets are relative to the segment's start
        cont = mods.get(int(row.get('containing_id', mid)), row)
        delta = int(row['start'], 16) - int(cont['start'], 16)
        by_path[cont['path']].update(o + delta for o in offs)
    return by_path.items()


def records():
    """yields (pid, process image, {dll!function: set of caller classes}); caller classes only from Frida."""
    if logdir.lower().endswith('.json'):                       # Frida: frida_calls.json of frida_trace.py
        for pid, p in json.load(open(logdir, encoding='utf-8')).items():
            if p.get('hooked'):
                yield str(int(pid)), ntpath.basename(p.get('path') or '').lower(), \
                    {k: set(v) for k, v in p.get('functions', {}).items()}
        return
    for f in sorted(glob.glob(os.path.join(logdir, 'drcov.*.log'))):
        m = re.match(r'drcov\.(.+)\.(\d+)\.\d+\.proc\.log$', os.path.basename(f))
        if not m:
            continue
        funcs = {}
        for path, offs in parse_log(f):
            dll = ntpath.basename(path).lower()
            if not path.lower().startswith('c:\\windows\\') or not dll.endswith('.dll'):
                continue                               # Windows system DLLs only
            ex = exports(path)
            for rva in offs & ex.keys():
                for name in ex[rva]:
                    funcs[f'{dll}!{name}'] = set()
        yield str(int(m.group(2))), m.group(1).lower(), funcs   # drcov pads the pid with zeros


rows = defaultdict(int)                            # (role, process image, dll, function, callers) -> processes
test_funcs = defaultdict(int)                      # dll!function -> test processes
test_callers = defaultdict(set)                    # dll!function -> caller classes seen in test processes
n_logs, roles = 0, defaultdict(int)
for pid, image, funcs in records():
    r = role_of(pid, image)
    n_logs += 1
    roles[r] += 1
    for k, callers in funcs.items():
        dll, name = k.split('!', 1)
        rows[(r, image, dll, name, '+'.join(sorted(callers)))] += 1
        if r in ('test', 'test-child'):
            test_funcs[k] += 1
            test_callers[k] |= callers

with open(os.path.join(out, 'functions.csv'), 'w', newline='', encoding='utf-8') as fh:
    w = csv.writer(fh)
    w.writerow(['role', 'process_image', 'dll', 'function', 'callers', 'n_processes'])
    for k in sorted(rows):
        w.writerow(list(k) + [rows[k]])
per_dll = defaultdict(int)
for k in test_funcs:
    per_dll[k.split('!')[0]] += 1
# called from outside Windows: some sampled call came from a non-system module or from code outside any module (JIT)
direct = sorted(k for k, c in test_callers.items() if c - {'system'})
summary = {'source': 'frida' if logdir.lower().endswith('.json') else 'drcov',
           'n_processes': n_logs, 'processes_by_role': dict(roles),
           'n_functions_called_by_tests': len(test_funcs),
           'n_functions_called_from_outside_windows': len(direct) if test_callers and any(test_callers.values()) else None,
           'functions_per_dll': dict(sorted(per_dll.items(), key=lambda x: -x[1])),
           'functions': dict(sorted(test_funcs.items())),
           'callers': {k: sorted(v) for k, v in sorted(test_callers.items()) if v}}
with open(os.path.join(out, 'summary_calls.json'), 'w', encoding='utf-8') as fh:
    json.dump(summary, fh, indent=1)
print(json.dumps({k: v for k, v in summary.items() if k not in ('functions', 'callers')}, indent=1)[:3000])
