"""Adds the notes of the Win32 calls to the WinMerge files under test (one #include line after their own #include lines, nothing else changes). usage: prepare_wm.py WINMERGE_DIR FUZZ_DIR"""
import re, shutil, sys
D, F = sys.argv[1:3]
for f in ('Src/Common/paths.cpp', 'Src/Common/unicoder.cpp', 'Src/Common/RegOptionsMgr.cpp', 'Src/Common/OptionsMgr.cpp', 'Src/Common/VersionInfo.cpp', 'Src/stringdiffs.cpp'):
    x = open(f'{D}/{f}', encoding='utf-8-sig', newline='').read()
    last = [m.end() for m in re.finditer(r'^#include[^\n]*\n', x, re.M)][-1]
    open(f'{D}/{f}', 'w', encoding='utf-8-sig', newline='').write(x[:last] + '#include "wm_trace.h"\r\n' + x[last:])
for h in (f'{F}/../../fuzz/targets/fuzz_trace.h', f'{F}/../../fuzz/targets/fuzz_main.h', f'{F}/targets/wm_trace.h', f'{F}/targets/wm_common.h'):
    shutil.copy(h, f'{D}/Src/Common/')
