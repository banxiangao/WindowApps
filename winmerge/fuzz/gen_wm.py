"""Inputs of the WinMerge fuzz programs: inputs of the original tests, systematic ones, and random changes of them. usage: gen_wm.py OUT_DIR N SEED   (same arguments: same files)
One line per case, fields separated by tabs, UTF-16 units in hex; a field that holds bytes has one unit per byte."""
import os, random, struct, sys
OUT, N, SEED = sys.argv[1], int(sys.argv[2]), sys.argv[3]


def rnd_char(r):
    while True:
        c = r.choice([r.randrange(1, 0x80), r.randrange(0x80, 0x600), r.randrange(0x3000, 0x3100), r.randrange(0x4e00, 0x9fff), r.randrange(0xff00, 0xfff0), r.randrange(1, 0xfffe)])
        if not 0xd800 <= c < 0xe000:
            return chr(c)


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


def units(f):
    return ''.join(f'{c:04x}' for c in f) if isinstance(f, bytes) else ''.join(f'{b[0] | b[1] << 8:04x}' for b in zip(*[iter(f.encode('utf-16-le', 'surrogatepass'))] * 2))


def write(name, gen, n):
    seen, done = set(), 0
    with open(f'{OUT}/{name}.txt', 'w', newline='\n') as fh:
        for row in gen(random.Random(f'{SEED}-{name}')):
            if isinstance(row, int):        # end of the systematic inputs: n random ones follow
                n += done
                continue
            l = '\t'.join(map(units, row))
            if l not in seen:
                seen.add(l); fh.write(l + '\n'); done += 1
                if done >= n and n > 0 and row_random[0]:
                    break
            if done >= 200000:
                break
    print(name, done, flush=True)


row_random = [False]


def start_random():
    row_random[0] = True
    return 0


PATHS = ['', '.', '..', '../README.md', '..\\', '..\\Paths\\paths_test.cpp', '.\\..\\Paths\\x.cpp', 'C:', 'C:\\', 'C:\\file.txt', 'C:\\gack\\', 'C:\\windows\\notepad.exe', '\\Temp\\wm_test', '\\\\?\\C:\\file.txt', '\\\\server\\file.txt', '\\cde\\abd\\', 'abc\\temp\\dce',
         'c:\\Temp\\wm_test\\abc\\dce', 'c:\\abc.txt', 'https://server/', 'notfound.txt', 'file:///c:/abc%20d/e.txt', 'file://server/share/a.txt', '::{031E4825-7B94-4DC3-B131-E946B44C8DD5}', '%Var%', '100% of %Var%', 'c:\\a\\b.tar.gz', 'c:\\a.b\\c', 'x.lnk']
PTOK = ['\\', '\\', '/', '.', '.', '..', '\\..', '\\.', '\\..\\', '\\.\\', '...', ' ', 'c:', 'C:\\', '\\\\?\\', '\\\\.\\', 'file:', 'file://', 'file:///', 'file:c|/', 'http://', '%Var%', '%a%', '%', '%%', '%20', '%5C', '%2F', '%zz', '%e4%bd%a0', '%25', '#x', '?q=1', ':', '::', ':stream',
        '*', '?', '|', '"', '<', '\t', '\n', '\u00e9', '\u3000', '\u00a0', '\u4f60', 'con', 'NUL', 'a.', 'b ', '.txt', '.LNK', 'com1.txt', 'x' * 60, 'y' * 250]


def paths(r):
    for p in PATHS:
        yield p, 'c:\\Temp'
    yield start_random()
    while True:
        p, q = (mutate(r, r.choice(PATHS), PTOK, PATHS)[:800] for _ in 'pq')
        if '~' in p or (p[1:2] == ':' and p[0].lower() != 'c') or '\0' in p + q:      # other drives and short names depend on the machine
            continue
        yield p, q


CPS = [437, 850, 866, 874, 932, 936, 949, 950, 1250, 1251, 1252, 1253, 1254, 1255, 1256, 1257, 1258, 10000, 20127, 20866, 20932, 21866, 28591, 28592, 28595, 28597, 28605, 54936, 65000, 65001, 50220, 50221, 50222, 50225, 50227, 51949, 52936, 20949, 20936, 1361, 37, 500]
DBCS = [932, 936, 949, 950, 20932, 1361]


def codepage(r):
    for c in CPS:
        for b in range(256):
            yield str(c), '65001', bytes([b])
    for c in DBCS:
        for lead in range(0x81, 0xff):
            for t in range(0x30, 0x100, 16):
                yield str(c), '65001', b''.join(bytes([lead, x, 0x20]) for x in range(t, t + 16))
    for c in [932, 936, 949, 950, 1252, 1251, 1256, 874, 54936, 28591, 437, 20127]:
        for u in range(0x80, 0xfffe, 64):
            t = ''.join(chr(x) for x in range(u, min(u + 64, 0xfffe)) if not 0xd800 <= x < 0xe000)
            if t:
                yield '65001', str(c), t.encode()
    yield start_random()
    while True:
        c = r.choice(CPS + DBCS + [65001] * 4 + [54936] * 3 + [65000] * 3 + [50220, 50221, 50222, 50225] * 2)
        s = ''.join(rnd_char(r) for _ in range(r.choice([1, 2, 4, 8])))
        py = {932: 'cp932', 936: 'gbk', 949: 'cp949', 950: 'cp950', 54936: 'gb18030', 65000: 'utf-7', 65001: 'utf-8', 50220: 'iso2022_jp', 50221: 'iso2022_jp_ext', 50222: 'iso2022_jp_ext', 50225: 'iso2022_kr', 20932: 'euc_jp'}.get(c)
        b = bytearray(s.encode(py, 'ignore') if py and r.random() < .8 else bytes(r.randrange(256) for _ in range(r.choice([1, 2, 3, 6, 12]))))
        for _ in range(r.choice([0, 0, 1, 1, 2, 4])):       # damaged sequences
            i = r.randrange(len(b) + 1)
            k = r.randrange(4)
            if k == 0:
                b[i:i] = bytes([r.choice([0, 0x0d, 0x0a, 0x1b, 0x20, 0x2b, 0x2d, 0x80, 0xa0, 0xc0, 0xe0, 0xed, 0xf0, 0xf4, 0xf8, 0xfe, 0xff, r.randrange(256)])])
            elif k == 1:
                del b[i:i + 1]
            elif k == 2 and i < len(b):
                b[i] = r.randrange(256)
            else:
                b[i:i] = r.choice([b'\x1b$B', b'\x1b(B', b'\x1b(J', b'\x1b(I', b'\x1b$)C', b'\x0e', b'\x0f', b'+-', b'+AGE-', b'+2AHcAA-', b'\xed\xa0\x80', b'\xf0\x9f\x98\x80', b'\x81\x30\x81\x30', b'\xef\xbb\xbf'])
        yield str(c), str(r.choice([65001, 65001, 1252, 936, 54936, 932, c])), bytes(b)


OPS = 'CDcdULhfKHST'
MTOK = ['\u0301', '\u0308', '\u0323', '\u3099', '\u309a', '\uff9e', '\uff9f', '\u30cf', '\uff8a', '\uff76', '\u304b', '\uac00', '\u1100', '\u1161', '\u11a8', '\ufb01', '\u00c5', '\u212b', '\u1e9b', '\u0344', '\u4f53', '\u9ad4', '\u5f8c', '\u00df', '\u0130', '\u0131', '\u03a3', '\u01c5',
        '\ud835\udc00', '\ud842\udfb7', '\ud83d\ude00', '\ud800', '\udc00', '\u0378', '\ufffe', '\ufdd0', '\u200d', '\ufeff', '\u30fc', '\u3000', ' ', 'a', 'A', '\u0f73', '\u0f75', '\u2126', '\u1f71', '\uf900', '\u2f00', '\uffe5', '\u00a5']


def textmap(r):
    for o in OPS:
        for u in range(0x80, 0xffff, 16):       # every character, with spaces between them so that they do not combine
            yield o, ' '.join(chr(x) for x in range(u, u + 16))
        for u in list(range(0x10400, 0x10450, 16)) + list(range(0x1d400, 0x1d800, 16)) + list(range(0x1e900, 0x1e950, 16)) + list(range(0x2f800, 0x2fa20, 16)) + list(range(0x1f100, 0x1f270, 16)):
            yield o, ' '.join(chr(x) for x in range(u, u + 16))
    yield start_random()
    while True:
        s = ''.join(r.choice(MTOK) if r.random() < .6 else rnd_char(r) for _ in range(r.choice([1, 2, 2, 3, 3, 4, 6, 10])))
        yield r.choice(OPS), s


DIFFS = ['', 'abc', 'abcdef', 'Hello, my name is Tim Gerundt.', 'I use C++ and C.', 'aBcde', '  hello  world', 'x.xxx.x', '1234, 5678', '\u65e5\u672c\u8a9e\u306e\u6587\u7ae0', 'a\r\n', 'a\n', 'red, green', 'print "a"', 'if (a == 10) return;', '\u041f\u0440\u0438\u0432\u0435\u0442 \u043c\u0438\u0440', 'uno.dos.tres']
DTOK = [' ', '\t', '\r', '\n', '\r\n', ',', '.', ';', ':', '(', ')', '0', '9', '12', 'a', 'A', 'B', 'z', '\u3000', '\u00a0', '\uff0c', '\u3002', '\u00e9', '\u00c9', '\u0130', '\u4e00', '\u3042', '\u30a2', '\u0660', '\u0967', '\uff11', '\u2028', '\u0301', '\ud83d\ude00', 'word ', ' word']


def stringdiffs(r):
    for u in range(0x100, 0xffff, 1):        # every character between two words: is it a word break?
        if u % 8 == 0:
            yield ''.join('ab' + chr(x) + 'cd ' for x in range(u, u + 8)), ''.join('ab' + chr(x) + 'ce ' for x in range(u, u + 8)), chr(1 | 4)
    yield start_random()
    while True:
        a = mutate(r, r.choice(DIFFS), DTOK, DIFFS)[:120]
        yield a, (mutate(r, a, DTOK, DIFFS) if r.random() < .8 else mutate(r, r.choice(DIFFS), DTOK, DIFFS))[:120], chr(r.randrange(1, 128))


INI = ['[WinMerge]\r\nText=abc\r\nSettings/Number=7\r\nSettings/Flag=0\r\n[WinMerge.TypeInfo]\r\nText=string\r\nSettings/Number=int\r\nSettings/Flag=bool\r\n', '[WinMerge]\r\nOther=1\r\nText= a b \r\n\r\n[WinMerge.TypeInfo]\r\nOther=string\r\n', '[WinMerge]\nText=x\n', '', '; comment\r\n[WinMerge]\r\n Text = q ; r\r\n']
ITOK = ['\r\n', '\r\n', '\n', '\r', '\r\n\r\n', '=', '=', ' ', '  ', '\t', '[', ']', '[WinMerge]\r\n', '[winmerge]\r\n', '[Other]\r\n', '[]\r\n', '[WinMerge.TypeInfo]\r\n', 'Text=', 'text=T', 'Text', 'Settings/Number=0x10', ';', '#', '"', "'", '""', '"a b"', 'Extra=5', 'Extra=string', '\x1bM', '\x1bJ', '\x1b', '\0', '\x1a',
        '\u00e9', 'x' * 100, 'Text=1\r\nText=2\r\n']


def options(r):
    for s in INI:
        yield 'i', s.encode('cp1252')
    for s in ('  abc\r\ndef\tghi  ', '', ' ', '"a"', "'a'", 'a', '=', ';x', '[x]', 'a=b', '\x1b', '\t', 'a  ', '  a', '"', '"a', '\u00e9', '\u4f60'):
        yield 's', s
    yield start_random()
    while True:
        if r.random() < .6:
            s = mutate(r, r.choice(INI), ITOK, INI)[:3000]
            k = r.random()
            b = s.encode('cp1252', 'replace') if k < .85 else b'\xff\xfe' + s.encode('utf-16-le', 'surrogatepass') if k < .9 else b'\xef\xbb\xbf' + s.encode('utf-8', 'surrogatepass') if k < .95 else b'\xfe\xff' + s.encode('utf-16-be', 'surrogatepass')
            yield 'i', b
        else:
            yield 's', mutate(r, r.choice(['  abc\r\ndef\tghi  ', 'a b', '"q"', 'x=y']), ITOK, ['abc', ' x '])[:500].replace('\0', '')


def block(r, key, value, kids, text, bad):
    """one block of a version resource; bad: probability of a wrong length, type or padding"""
    k = key.encode('utf-16-le', 'surrogatepass') + b'\0\0'
    pad = lambda n: b'\0' * (-n % 4)
    b = k + pad(6 + len(k))
    v = value.encode('utf-16-le', 'surrogatepass') if text else value
    b += v
    n = len(v) // 2 if text else len(v)
    for x in kids:
        b += pad(6 + len(b)) + x
    size, typ = 6 + len(b), int(text)
    if r.random() < bad:
        size = r.choice([0, 1, 5, 6, 7, size - 1, size - 2, size + 1, size + 2, size + 4, size * 2, 0x7fff, 0xffff, r.randrange(0x10000)]) & 0xffff
    if r.random() < bad:
        n = r.choice([0, 1, n - 1, n + 1, n * 2, n + 100, 0x7fff, 0xffff, r.randrange(0x10000)]) & 0xffff
    if r.random() < bad:
        typ = r.choice([0, 1, 2, 0xffff])
    return struct.pack('<HHH', size & 0xffff, n, typ) + b


NAMES = ['CompanyName', 'FileDescription', 'FileVersion', 'InternalName', 'LegalCopyright', 'OriginalFilename', 'ProductName', 'ProductVersion', 'Comments', 'SpecialBuild', 'PrivateBuild']


def version(r):
    def one(bad):
        fixed = struct.pack('<13I', 0xfeef04bd, 0x10000, *[r.randrange(1 << 32) for _ in range(4)], 0x3f, 0, 4, 2, 0, 0, 0)
        if r.random() < bad:
            fixed = r.choice([b'', fixed[:r.randrange(52)], fixed + b'xxxx', bytes(52), b'\0' * 4 + fixed[4:]])
        strings = []
        for n in r.sample(NAMES, r.choice([1, 3, 6, 11])):
            v = r.choice(['1.2.3', 'Some text', ' x ', '', '\u4f60\u597d', 'a' * r.choice([5, 100, 300]), 'a\0b']) + r.choice(['\0', '\0', '\0', '', '\0\0'])
            if r.random() < bad:
                n = r.choice([n.lower(), n + ' ', '', 'X' * 300, n[:-1]])
            strings.append(block(r, n, v, [], True, bad))
        lang, cp = r.choice([(0x409, 1200), (0x409, 1252), (0, 1200), (0x804, 936), (0xabcd, 0xefab)])
        table = f'{lang:04X}{cp:04X}' if r.random() > bad else r.choice([f'{lang:04x}{cp:04x}', '040904B0', '', '0409', 'zzzzzzzz'])
        tr = struct.pack('<HH', lang, cp)
        if r.random() < bad:
            tr = r.choice([b'', tr[:2], tr[:3], tr * 3, tr + b'\0'])
        kids = [block(r, 'StringFileInfo', '', [block(r, table, '', strings, True, bad)], True, bad), block(r, 'VarFileInfo', '', [block(r, 'Translation', tr, [], False, bad)], True, bad)]
        if r.random() < .3 or bad and r.random() < .3:
            kids.reverse()
        if r.random() < bad:
            kids = kids[:r.randrange(3)] * r.choice([1, 2])
        b = bytearray(block(r, 'VS_VERSION_INFO' if r.random() > bad else r.choice(['', 'VS_VERSION_INF', 'vs_version_info', 'X']), fixed, kids, False, bad))
        if bad and r.random() < .3:
            for _ in range(r.choice([1, 2, 4])):
                b[r.randrange(len(b))] = r.choice([0, 1, 0xff, r.randrange(256)])
        if bad and r.random() < .25:
            b = b[:r.randrange(len(b) + 1)]
        return bytes(b)
    for _ in range(300):
        yield one(0),
    yield start_random()
    while True:
        yield one(r.choice([.02, .05, .1, .3])),


DOCS = [('.html', '<!DOCTYPE html>\r\n<html>\r\n<head>\r\n<meta charset="UTF-8">\r\n<title>HTML5</title></head><body></body></html>'), ('.htm', '<html><head><meta http-equiv="Content-Type" content="text/html; charset=shift_jis"></head></html>'),
        ('.xml', '<?xml version="1.0" encoding="EUC-JP"?>\r\n<a b="c&amp;d">t</a>'), ('.rc', '// x\r\n#pragma code_page(936)\r\nSTRINGTABLE\r\n'), ('.xsl', "<?xml version='1.0' encoding='windows-1251' ?><!-- c --><x/>"), ('.txt', 'plain text')]
GTOK = ['<', '>', '<!--', '-->', '<![CDATA[', ']]>', '<?', '?>', '/', '/>', '"', "'", '=', ' ', '\0', '\r\n', '\n', '<meta ', 'charset=', 'charset="', 'http-equiv', 'content=', 'encoding=', 'encoding="', '<head>', '</head>', '<HTML', '&', ';', '#pragma code_page(', '#pragma code_page(99999)', '(', ')', '\xe9', '\xff', 'utf-8', 'gb2312', 'x' * 90, '\\']


def guess(r):
    ds = [d for _, d in DOCS]
    for e, d in DOCS:
        yield e, d.encode('latin-1')
        yield e, d.encode('utf-16-le')
        yield e, d.encode('utf-16-be')
        for i in range(len(d)):         # cut at every place
            yield e, d[:i].encode('latin-1')
    yield start_random()
    while True:
        e, d = r.choice(DOCS)
        d = mutate(r, d, GTOK, ds)[:1500]
        yield e if r.random() < .9 else r.choice(['.HTML', '.xml', '.rc', '']), d.encode('latin-1', 'replace') if r.random() < .85 else d.encode(r.choice(['utf-16-le', 'utf-16-be', 'utf-8']), 'surrogatepass')


os.makedirs(OUT, exist_ok=True)
for name, gen, n in (('paths', paths, N), ('codepage', codepage, N), ('textmap', textmap, N), ('stringdiffs', stringdiffs, N), ('options', options, N // 2), ('version', version, N), ('guess', guess, N)):
    row_random[0] = False
    write(name, gen, n)
