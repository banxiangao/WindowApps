"""Inputs of the fuzz programs: the inputs of the original tests, and random changes of them. usage: gen_inputs.py OUT_DIR N [SEED]   (same arguments: same files)"""
import os, random, sys
OUT, N, SEED = sys.argv[1], int(sys.argv[2]), sys.argv[3] if len(sys.argv) > 3 else '1'
GUID = '::{031E4825-7B94-4DC3-B131-E946B44C8DD5}'
PATHS = ['c:\\path\\..\\', 'c:\\nested\\..\\path\\', 'c:\\path\\.\\', '.', '..', 'file:///c:/users/..', '%FilePath%', '%CustomDir%', '%CustomVar%', '%CustomFileName%', 'c:\\%CustomFileName%', '%ShellFolderPath%', 'shell:%CustomFileName%',
         'shell:public\\subfolder\\..', 'ftp://127.0.0.1/directory/..', 'search-ms:displayname=Search%20Results&crumb=fileextension%3A~<*.txt', '        c:\\        ', '    ..    ', '  system32  ', '../users/default', '..\\users\\public',
         './system32/drivers', '.\\path\\to\\nested\\directory', GUID, '\\', '\\\\?\\UNC\\DESKTOP-ABCD\\shared-folder', '\\\\?\\c:\\users\\public', '\\\\DESKTOP-ABCD\\shared-folder', '\\nested/directory', 'c:/users/public', 'c:\\users\\public',
         'c:\\users\\public\\file-with-trailing-whitespace\u2002', 'file.txt', 'file:///c:/users/default/%CustomFileName%', 'file:///d:/path/to/file']
CWD = ['c:\\windows', 'c:\\windows', 'd:\\path\\to\\item', 'c:\\users\\public', 'c:\\', 'c:\\windows\\', '\\\\server\\share\\dir', 'c:']
TOK = ['\\', '\\', '/', '.', '.', '..', '\\..', '\\.', '\\..\\', '\\.\\', '...', ' ', 'c:', 'C:\\', 'd:', 'z:\\', '\\\\', '\\\\?\\', '\\\\.\\', '\\\\?\\UNC\\', 'file:', 'file://', 'file:///', 'file://localhost/', 'file:c|/', 'shell:', 'http://', 'ftp://', 'search-ms:', 'mailto:',
       '%CustomVar%', '%a%', '%', '%%', '%20', '%5C', '%2F', '%00', '%zz', '%e4%bd%a0', '#x', '?q=1', ':', '::', ':stream', '*', '?', '|', '"', '<', '\t', '\n', '\u00e9', '\u3000', '\u00a0', '\u4f60', 'e\u0301', 'con', 'NUL', 'a.', 'b ', '.txt', 'PROGRA~1', 'x' * 60, 'y' * 260]
WILD = [('*.h: *.cpp', 'test.cpp'), ('Test?1*txt', 'Test11Test.txt'), ('\u043f\u0440\u0438\u0432\u0435\u0442', '\u041f\u0440\u0438\u0432\u0435\u0442'), ('\u0442\u0435\u0441\u0442 2', '\u0422\u0415\u0421\u0422 2'), ('*', 'abc'), ('a*c', 'ABC'), ('*.txt', 'file.TXT')]
WTOK = ['*', '?', ':', ' ', '\t', '.', 'a', 'A', '\u00df', '\u0130', '\u0131', 'I', 'i', '\u01c5', '\u03a3', '\u03c2', '\u1e9e', '\u212a', '\uff21', '\ua7ae', '\u10a0', '\u13a0', '\u1c90', '\u2c2f']


def rnd_char(r):
    while True:
        c = chr(r.choice([r.randrange(1, 0x80), r.randrange(0x80, 0x600), r.randrange(1, 0xfffe)]))
        if not 0xd800 <= ord(c) < 0xe000:
            return c


def mutate(r, s, tok, others):
    for _ in range(r.choice([1, 1, 2, 2, 3, 5])):
        k, i = r.randrange(8), r.randrange(len(s) + 1)
        j = min(len(s), i + r.choice([1, 1, 2, 4, 8]))
        if k <= 2:
            s = s[:i] + r.choice(tok) + s[i:]
        elif k == 3:
            s = s[:i] + s[j:]
        elif k == 4:
            s = s[:i] + r.choice(tok) + s[j:]
        elif k == 5:
            s = s[:j] + s[i:j] * r.choice([1, 2, 3]) + s[j:]
        elif k == 6:
            o = r.choice(others)
            s = s[:i] + o[r.randrange(len(o) + 1):]
        else:
            s = s[:i] + (rnd_char(r) if r.random() < .5 else s[i:j].swapcase()) + s[j:]
    return s


def write(name, rows):
    seen, n = set(), 0
    with open(f'{OUT}/{name}.txt', 'w', newline='\n') as fh:
        for row in rows:
            l = '\t'.join(''.join(f'{b[0] | b[1] << 8:04x}' for b in zip(*[iter(f.encode('utf-16-le', 'surrogatepass'))] * 2)) for f in row)
            if l not in seen:
                seen.add(l)
                fh.write(l + '\n')
                n += 1
                if n >= N:
                    break
    print(name, n)


def transform(r):
    for p in PATHS:
        yield p, 'c:\\windows', '1'
        yield p, 'd:\\path\\to\\item', '0'
    while True:
        yield mutate(r, r.choice(PATHS), TOK, PATHS)[:900], r.choice(CWD), r.choice('1110')


def display(r):
    base = [p for p in PATHS if '%' not in p and not p.startswith(('\\\\', 'shell', 'ftp', 'search'))] + ['c:\\path\\to\\file.txt', 'c:\\Fake1', 'c:\\', 'c:\\windows', 'c:\\path\\to\\folder', 'c:\\dropped-folder']
    tok = [t for t in TOK if '\\\\' not in t and not t.startswith(('%', 'http', 'ftp', 'shell', 'search', 'mailto'))]
    bad = set('\\/:*?"<>|')

    def well_formed():      # most random changes are rejected as invalid; half of the inputs are names that a file can have
        c = []
        for _ in range(r.choice([1, 1, 2, 3, 5])):
            s = ''.join(r.choice([r.choice('abcXYZ019._- ~$[]+,;=&%'), rnd_char(r)]) for _ in range(r.choice([1, 3, 8, 8, 20])))
            s = ''.join(ch for ch in s if ch not in bad and ord(ch) >= 32)
            c.append(r.choice([s, s, s, s + '.txt', s + '.', s + ' ', ' ' + s, 'PROGRA~1', 'con', 'y' * 200]) or 'a')
        return 'c:\\' + '\\'.join(c)
    first = True
    while True:
        for p in base if first else [well_formed() if r.random() < .5 else mutate(r, r.choice(base), tok, base)[:600]]:
            q = p.replace('/', '\\')
            # drive c: only (exists on both systems); no network names, no named shell folders: they depend on the machine
            if '\\\\' in q[:2] or 'shell:' in q.lower() or (q[1:2] == ':' and q[0].lower() != 'c') or q.lower().startswith(('http', 'ftp', 'search')):
                continue
            yield p, r.choice('01')
        first = False


def wildcard(r):
    for a, b in WILD:
        yield a, b, '0'
        yield a, b, '1'
    for c in range(1, 0x10000):         # every character against its own upper and lower case form, as Python knows them
        if not 0xd800 <= c < 0xe000 and chr(c).lower() != chr(c) and len(chr(c).lower()) == 1 and ord(chr(c).lower()) < 0x10000:
            yield chr(c), chr(c).lower(), '0'
    while True:
        a, b = r.choice(WILD)
        a = mutate(r, a, WTOK, [x for x, _ in WILD])[:24]
        b = r.choice([a.swapcase(), mutate(r, b, WTOK[5:], [y for _, y in WILD]), mutate(r, a.replace('*', 'xy').replace('?', 'z'), WTOK[5:], [b])])[:24]
        if a.count('*') <= 3 and '\0' not in a + b:
            yield a, b, r.choice('0001')


def accelerator(r):
    for v in (1, 1 | 8, 1 | 4 | 16):
        for k in range(1, 256):
            yield chr(k), chr(v)


os.makedirs(OUT, exist_ok=True)
for f, name in ((transform, 'transform'), (wildcard, 'wildcard'), (display, 'displayname'), (accelerator, 'accelerator')):
    write(name, f(random.Random(f'{SEED}-{name}')))
