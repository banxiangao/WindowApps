"""Turns slices into fuzz programs. usage: prepare.py SLICES_DIR TARGETS_DIR     SLICES_DIR/{common,<slice>}: makes SLICES_DIR/fuzz_<target>/ with its own build.cmd
The test file of the slice is replaced by the fuzz program; the sliced source files stay as they are, except for the include of the call notes."""
import os, re, shutil, sys
D, T = sys.argv[1:3]
TARGETS = {'transform': ('TransformPathTest.Normalization', 'TestExplorer++/ShellHelperTest.cpp', ['Helper/ShellHelper.cpp']),
           'wildcard': ('StringHelperTest.CheckWildcardMatchUnicodeMatches', 'TestExplorer++/StringHelperTest.cpp', ['Helper/StringHelper.cpp']),
           'displayname': ('GetDisplayName.ParsingName', 'TestExplorer++/ShellHelperTest.cpp', ['Helper/ShellHelper.cpp', 'Helper/PidlHelper.cpp']),
           'accelerator': ('AcceleratorHelperTest.BuildAcceleratorString', 'TestExplorer++/AcceleratorHelperTest.cpp', ['Explorer++/AcceleratorHelper.cpp'])}
# functions the original test does not reach but its variations do (found by the first run: exit code 86), from the original source
RESTORE = {'transform': ('Helper/ShellHelper.cpp', '''
std::optional<std::wstring> PathStripToRootWrapper(const std::wstring &path)
{
	if (path.size() >= MAX_PATH)
	{
		return std::nullopt;
	}

	TCHAR root[MAX_PATH];
	StringCchCopy(root, std::size(root), path.c_str());
	BOOL res = PathStripToRoot(root);

	if (!res)
	{
		return std::nullopt;
	}

	return root;
}
''')} if '--restore' in sys.argv else {}
for t, (s, test, sources) in TARGETS.items():
    d = f'{D}/fuzz_{t}'
    shutil.rmtree(d, ignore_errors=True)
    shutil.copytree(f'{D}/{s}', d)
    for f in os.listdir(d):
        if f.endswith('.exe'):
            os.remove(f'{d}/{f}')
    shutil.copy(f'{T}/{t}.cpp', f'{d}/{test}')
    for h in ('fuzz_main.h', 'fuzz_trace.h'):
        shutil.copy(f'{T}/{h}', f'{d}/{h}')
        shutil.copy(f'{T}/{h}', os.path.dirname(f'{d}/{test}'))
    for f in sources:
        shutil.copy(f'{T}/fuzz_trace.h', os.path.dirname(f'{d}/{f}'))
        x = open(f'{d}/{f}', encoding='utf-8-sig', newline='').read()
        last = [m.end() for m in re.finditer(r'^#include[^\n]*\n', x, re.M)][-1]
        x = x[:last] + '#include "fuzz_trace.h"\n' + x[last:]
        if t in RESTORE and RESTORE[t][0] == f:
            x += RESTORE[t][1]
        open(f'{d}/{f}', 'w', encoding='utf-8', newline='').write(x)
    if t in RESTORE:
        open(f'{d}/traps.s', 'w').write('\t.text\n')
    b = open(f'{d}/build.cmd', newline='').read()
    b = '\n'.join(l for l in b.splitlines() if 'gtest_main.cpp' not in l)
    b, n = re.subn(re.escape('/OUT:') + r'"?[^\s"]+\.exe"?', f'/OUT:fuzz_{t}.exe', b)
    assert n == 1, (t, n)
    open(f'{d}/build.cmd', 'w', newline='\r\n').write(b)
    print(t, 'from', s)
