"""Maps drcov basic-block logs to exported functions of Windows system DLLs.

An exported function counts as called in a process when a basic block starts at its entry address (its RVA). Each
drcov log is one process; its role (test / test-child / tool) comes from processes.csv (Sysmon) by process id.
Forwarded exports have no code of their own; calls through them show up at the DLL that implements them (e.g. most of
kernel32's file functions as kernelbase.dll!CreateFileW).
Writes into OUT:
  functions.csv       role, process image, DLL, function, number of processes of that role and image that called it
  summary_calls.json  per DLL the number of called functions, and every DLL!function with the number of test processes
usage: python summarize_calls.py OUT DRCOV_LOG_DIR   (needs pefile)
"""
import csv, glob, json, ntpath, os, re, shutil, sys
from collections import defaultdict
import pefile

out, logdir = sys.argv[1], sys.argv[2]
os.makedirs(os.path.join(out, 'drcov_sample'), exist_ok=True)
for f in sorted(glob.glob(os.path.join(logdir, 'drcov.*.log')), key=os.path.getsize)[:2]:
    shutil.copy(f, os.path.join(out, 'drcov_sample'))       # raw logs for checking the parser

pid_role = defaultdict(list)                      # pid -> [(image name, role)]
pc = os.path.join(out, 'processes.csv')
if os.path.exists(pc):
    for r in csv.DictReader(open(pc, encoding='utf-8')):
        pid_role[r['pid']].append((ntpath.basename(r['image']).lower(), r['role']))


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


rows = defaultdict(int)                            # (role, process image, dll, function) -> processes
test_funcs = defaultdict(int)                      # dll!function -> test processes
n_logs, roles = 0, defaultdict(int)
for f in sorted(glob.glob(os.path.join(logdir, 'drcov.*.log'))):
    m = re.match(r'drcov\.(.+)\.(\d+)\.\d+\.proc\.log$', os.path.basename(f))
    if not m:
        continue
    image, pid = m.group(1).lower(), m.group(2)
    r = role_of(pid, image)
    n_logs += 1
    roles[r] += 1
    for path, offs in parse_log(f):
        if not path.lower().startswith('c:\\windows\\'):
            continue                               # Windows system DLLs only
        dll = ntpath.basename(path).lower()
        if not dll.endswith('.dll'):
            continue
        ex = exports(path)
        for rva in offs & ex.keys():
            for name in ex[rva]:
                rows[(r, image, dll, name)] += 1
                if r in ('test', 'test-child'):
                    test_funcs[f'{dll}!{name}'] += 1

with open(os.path.join(out, 'functions.csv'), 'w', newline='', encoding='utf-8') as fh:
    w = csv.writer(fh)
    w.writerow(['role', 'process_image', 'dll', 'function', 'n_processes'])
    for k in sorted(rows):
        w.writerow(list(k) + [rows[k]])
per_dll = defaultdict(int)
for k in test_funcs:
    per_dll[k.split('!')[0]] += 1
summary = {'n_drcov_logs': n_logs, 'logs_by_role': dict(roles),
           'n_functions_called_by_tests': len(test_funcs),
           'functions_per_dll': dict(sorted(per_dll.items(), key=lambda x: -x[1])),
           'functions': dict(sorted(test_funcs.items()))}
with open(os.path.join(out, 'summary_calls.json'), 'w', encoding='utf-8') as fh:
    json.dump(summary, fh, indent=1)
print(json.dumps({k: v for k, v in summary.items() if k != 'functions'}, indent=1)[:3000])
