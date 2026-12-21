"""Runs a command under Frida and records, for every process of its process tree that looks like a test process, the
exported functions of Windows system DLLs it calls (frida_agent.js). Other processes (cmd, conhost, the dotnet test
driver, MSBuild, ctest) are only followed, so that their children are caught, and not hooked.

usage: python frida_trace.py OUT_JSON -- command [args...]
OUT_JSON: {pid: {"path", "argv", "parent", "hooked", "ready", "functions": {"dll!name": [caller classes]}}}
The exit code of the command is not available through Frida; the batch file writes it itself.
"""
import json, ntpath, os, queue, shutil, sys, threading, time
import frida

out_json = sys.argv[1]
cmd = sys.argv[sys.argv.index('--') + 1:]
cmd[0] = shutil.which(cmd[0]) or cmd[0]          # Frida does not search PATH
agent = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'frida_agent.js'), encoding='utf-8').read()
ws = os.environ.get('GITHUB_WORKSPACE', '').lower()
TOOLS = {'cmd.exe', 'conhost.exe', 'ctest.exe', 'tar.exe', 'msbuild.exe', 'vbcscompiler.exe', 'git.exe', 'cmake.exe',
         'werfault.exe', 'csc.exe'}

device = frida.get_local_device()
procs, lock = {}, threading.Lock()
events = queue.Queue()
sessions = {}


def is_test(path, argv):
    p = (path or '').replace('/', '\\').lower()          # ctest starts programs with forward slashes
    img = ntpath.basename(p)
    a = ' '.join(argv or []).lower()
    if img in TOOLS:
        return False
    if img.startswith('testhost'):
        return True
    if img == 'dotnet.exe':
        return 'testhost' in a or (' exec ' in f' {a} ' and 'msbuild' not in a and 'test' in a)
    return bool(ws) and p.startswith(ws)


def on_message(pid, msg, data):
    if msg.get('type') != 'send':
        if msg.get('type') == 'error':
            with lock:
                procs[pid].setdefault('errors', []).append(msg.get('description', '')[:300])
        return
    p = msg['payload']
    with lock:
        rec = procs[pid]
        if p['t'] == 'call':
            for n in p['names']:
                s = rec['functions'].setdefault(f"{p['dll']}!{n}", [])
                if p['caller'] not in s:
                    s.append(p['caller'])
        elif p['t'] in ('ready', 'stats'):
            rec['ready'] = {k: v for k, v in p.items() if k != 't'}


def instrument(pid, path, argv, parent):
    """attach, follow children, hook if it is a test process, resume."""
    hook = is_test(path, argv)
    with lock:
        procs[pid] = {'path': path, 'argv': argv, 'parent': parent, 'hooked': hook, 'ready': None, 'functions': {}}
    try:
        s = device.attach(pid)
        sessions[pid] = s
        s.on('detached', lambda reason, crash, pid=pid: events.put(('detached', pid, reason)))
        s.enable_child_gating()
        if hook:
            sc = s.create_script(agent)
            sc.on('message', lambda m, d, pid=pid: on_message(pid, m, d))
            sc.load()
    except Exception as e:
        with lock:
            procs[pid]['attach_error'] = str(e)[:300]
    finally:
        try:
            device.resume(pid)
        except Exception:
            pass


device.on('child-added', lambda child: events.put(('child', child)))
root = device.spawn(cmd, cwd=os.environ.get('GITHUB_WORKSPACE'))
instrument(root, cmd[0], cmd, None)
alive = {root}
while alive:
    try:
        ev = events.get(timeout=5)
    except queue.Empty:
        alive = {p for p in alive if p in sessions and not sessions[p].is_detached}
        continue
    if ev[0] == 'child':
        c = ev[1]
        alive.add(c.pid)
        instrument(c.pid, c.path, list(c.argv or []), c.parent_pid)
    elif ev[0] == 'detached':
        alive.discard(ev[1])

time.sleep(1)
with lock:
    json.dump(procs, open(out_json, 'w', encoding='utf-8'), indent=1)
n_hooked = sum(1 for p in procs.values() if p['hooked'])
print(f'frida: {len(procs)} processes followed, {n_hooked} hooked, '
      f'{sum(len(p["functions"]) for p in procs.values())} (process, function) records', flush=True)
