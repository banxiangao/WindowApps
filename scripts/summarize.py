"""Summarizes the Sysmon events of one traced test run.

Keeps the process tree rooted at the cmd.exe that ran dlltrace_root.cmd (the test command) and, for these processes,
every image load. Writes, into OUT:
  processes.csv  one line per traced process (guid, parent guid, image, command line)
  dll_loads.csv  one line per (process image, loaded module), with the module's category, company and signature
  summary.json   counts per category, the Windows system DLLs with the number of traced processes that loaded each,
                 and the test result counters found in TRX / JUnit files
usage: python summarize.py OUT
"""
import csv, glob, io, json, os, re, sys
import xml.etree.ElementTree as ET
from collections import defaultdict

NS = '{http://schemas.microsoft.com/win/2004/08/events/event}'
out = sys.argv[1]
events_file = os.path.join(out, 'sysmon_events.xml')


def events():
    """yields (event id, {field: value}) from wevtutil's XML output (a sequence of <Event> elements, no root)."""
    with open(events_file, 'rb') as fh:
        raw = fh.read()
    utf16 = raw[:2] in (b'\xff\xfe', b'\xfe\xff') or b'\x00' in raw[:200]
    text = raw.decode('utf-16' if utf16 else 'utf-8-sig', errors='replace')
    text = re.sub(r'<\?xml[^>]*\?>', '', text)
    stream = io.StringIO('<Events>' + text + '</Events>')
    for _, el in ET.iterparse(stream, events=('end',)):
        if el.tag != NS + 'Event':
            continue
        eid = int(el.find(f'{NS}System/{NS}EventID').text)
        data = {d.get('Name'): (d.text or '') for d in el.iter(NS + 'Data')}
        yield eid, data
        el.clear()


def category(path):
    p = path.lower()
    ws = os.environ.get('GITHUB_WORKSPACE', '').lower()
    if ws and p.startswith(ws):
        return 'target'                       # built by or shipped with the target repository
    if p.startswith(r'c:\windows\microsoft.net'):
        return 'dotnet-framework'
    if p.startswith(r'c:\windows\assembly') or '\\nativeimages_' in p:
        return 'dotnet-framework'
    if p.startswith(r'c:\windows'):
        return 'windows-system'
    if p.startswith(r'c:\program files\dotnet') or p.startswith(r'c:\program files (x86)\dotnet') or '\\.nuget\\packages\\' in p:
        return 'dotnet-runtime-or-package'
    if p.startswith(r'c:\program files'):
        return 'program-files'
    return 'other'


def test_counts():
    res = {}
    for f in glob.glob(os.path.join(out, 'testresults', '**', '*.trx'), recursive=True):
        m = re.search(r'<Counters\s[^>]*', open(f, encoding='utf-8', errors='replace').read())
        if m:
            for k in ('total', 'executed', 'passed', 'failed'):
                v = re.search(fr'\b{k}="(\d+)"', m.group(0))
                if v:
                    res['trx_' + k] = res.get('trx_' + k, 0) + int(v.group(1))
    for f in glob.glob(os.path.join(out, 'testresults', '**', '*.xml'), recursive=True):
        t = open(f, encoding='utf-8', errors='replace').read()
        m = re.search(r'<testsuites?\b[^>]*', t)
        if m:
            for k in ('tests', 'failures', 'errors', 'skipped', 'disabled'):
                v = re.search(fr'\b{k}="(\d+)"', m.group(0))
                if v:
                    res['junit_' + k] = res.get('junit_' + k, 0) + int(v.group(1))
    log = os.path.join(out, 'test.log')
    if os.path.exists(log):
        t = re.sub(r'\x1b\[[0-9;]*m', '', open(log, encoding='utf-8', errors='replace').read())
        # VSTest: "Passed!  - Failed: 6, Passed: 548, Skipped: 0, Total: 554"  (one line per test assembly)
        for m in re.finditer(r'Failed:\s*(\d+),\s*Passed:\s*(\d+),\s*Skipped:\s*(\d+),\s*Total:\s*(\d+)', t):
            for k, v in zip(('failed', 'passed', 'skipped', 'total'), m.groups()):
                res['log_' + k] = res.get('log_' + k, 0) + int(v)
        # Microsoft.Testing.Platform run summary: "total: N" / "failed: N" / "succeeded: N" / "skipped: N"
        if 'log_total' not in res:
            for k, key in (('total', 'total'), ('failed', 'failed'), ('passed', 'succeeded'), ('skipped', 'skipped')):
                vals = re.findall(fr'^\s*{key}:\s*(\d+)\s*$', t, re.M)
                if vals:
                    res['log_' + k] = sum(int(v) for v in vals)
    return res


summary = {'repo': os.environ.get('TARGET_REPO', ''), 'kind': os.environ.get('KIND', '')}
for ph in ('build', 'test'):
    f = os.path.join(out, ph + '.exitcode')
    summary[ph + '_exit_code'] = int(open(f).read().strip()) if os.path.exists(f) else None
summary.update(test_counts())

if not os.path.exists(events_file):
    summary['error'] = 'no Sysmon events'
else:
    procs, loads = {}, defaultdict(list)
    for eid, d in events():
        if eid == 1:
            procs[d.get('ProcessGuid')] = {'guid': d.get('ProcessGuid'), 'parent': d.get('ParentProcessGuid'),
                                          'image': d.get('Image', ''), 'cmdline': d.get('CommandLine', '')}
        elif eid == 7:
            loads[d.get('ProcessGuid')].append(d)
    roots = [g for g, p in procs.items() if 'dlltrace_root.cmd' in p['cmdline'].lower()
             and os.path.basename(p['image']).lower() == 'cmd.exe']
    children = defaultdict(list)
    for g, p in procs.items():
        children[p['parent']].append(g)
    tree, todo = set(), list(roots)
    while todo:
        g = todo.pop()
        if g not in tree:
            tree.add(g)
            todo.extend(children[g])
    with open(os.path.join(out, 'processes.csv'), 'w', newline='', encoding='utf-8') as fh:
        w = csv.writer(fh)
        w.writerow(['guid', 'parent', 'image', 'cmdline'])
        for g in sorted(tree):
            p = procs[g]
            w.writerow([g, p['parent'], p['image'], p['cmdline'][:2000]])
    rows = {}
    procs_per_sysdll = defaultdict(set)
    for g in tree:
        pimg = os.path.basename(procs[g]['image']).lower()
        for d in loads.get(g, []):
            mod = d.get('ImageLoaded', '')
            key = (pimg, mod.lower())
            if key not in rows:
                rows[key] = [pimg, mod, category(mod), d.get('Company', ''), d.get('OriginalFileName', ''),
                             d.get('Signed', ''), d.get('Signature', ''), 0]
            rows[key][-1] += 1                # number of traced processes with this image that loaded the module
            if category(mod) == 'windows-system':
                procs_per_sysdll[os.path.basename(mod).lower()].add(g)
    with open(os.path.join(out, 'dll_loads.csv'), 'w', newline='', encoding='utf-8') as fh:
        w = csv.writer(fh)
        w.writerow(['process_image', 'module', 'category', 'company', 'original_file_name', 'signed', 'signature', 'n_processes'])
        w.writerows(sorted(rows.values()))
    by_cat = defaultdict(set)
    for (_, mod), r in rows.items():
        by_cat[r[2]].add(mod)
    summary.update({
        'n_root_processes': len(roots),
        'n_traced_processes': len(tree),
        'process_images': sorted({os.path.basename(procs[g]['image']).lower() for g in tree}),
        'n_modules_by_category': {k: len(v) for k, v in sorted(by_cat.items())},
        'windows_system_dlls': {k: len(v) for k, v in sorted(procs_per_sysdll.items())},
    })
    if not roots:
        summary['error'] = 'root process (dlltrace_root.cmd) not found in the Sysmon events'

with open(os.path.join(out, 'summary.json'), 'w', encoding='utf-8') as fh:
    json.dump(summary, fh, indent=1)
print(json.dumps({k: v for k, v in summary.items() if k != 'windows_system_dlls'}, indent=1))
print('windows system DLLs:', len(summary.get('windows_system_dlls', {})))
