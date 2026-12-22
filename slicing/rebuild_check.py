"""Builds the first N slices again with only their own folder, common/ and build.cmd, and runs them. usage: rebuild_check.py OUT N"""
import glob, json, os, re, shutil, subprocess, sys
out, n = os.path.abspath(sys.argv[1]), int(sys.argv[2])
for p in sorted(glob.glob(out + '\\*\\slice.json'), key=os.path.getmtime)[-n:]:
    d, rec = os.path.dirname(p), json.load(open(p))
    w = d + '_rebuild'                       # same depth: ..\common stays valid
    shutil.copytree(d, w)
    exe = glob.glob(w + '\\*.exe')[0]
    os.remove(exe)
    b = subprocess.run(['cmd', '/c', w + '\\build.cmd'], cwd=w, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    r = subprocess.run([exe, '--gtest_filter=' + rec['test']], cwd=w, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace') if os.path.exists(exe) else None
    print('REBUILD', rec['test'], 'build', b.returncode, 'run', r and r.returncode, 'expected', rec['reference']['exit'], '' if r else b.stdout[-900:], flush=True)
    shutil.rmtree(w)
