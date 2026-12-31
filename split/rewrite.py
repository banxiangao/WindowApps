"""Rewrites GoogleTest sources for fz.h: literals inside test bodies become FZ(literal), checked values are recorded with fz::v().
usage: rewrite.py apply FZ_H FILE...            rewrites the files, keeps FILE.orig
       rewrite.py revert LOG LEVEL FILE...      puts back what the compiler refused (level 1: the line, 2: the test, 3: the file); prints how many places
The number of lines never changes, so the compiler's line numbers fit the original."""
import re, sys, os, json
TOK = re.compile(rb'''(?P<com>//[^\n]*|/\*.*?\*/)|(?P<raw>(?:u8|[uUL])?R"(?P<d>[^\s()\\]{0,16})\(.*?\)(?P=d)"\w*)|(?P<str>(?:u8|[uUL])?"(?:[^"\\\n]|\\.)*"\w*)|(?P<chr>(?:u8|[uUL])?'(?:[^'\\\n]|\\.)+'\w*)|(?P<num>\.?\d(?:[\w.']|[eEpP][+-])*)|(?P<id>[A-Za-z_]\w*)|(?P<ws>\s+)|(?P<op><<|>>|::|->|.)''', re.S)
ASSERT = re.compile(rb'(EXPECT|ASSERT)_(EQ|NE|LT|LE|GT|GE|TRUE|FALSE|STREQ|STRNE|STRCASEEQ|STRCASENE|THAT|NEAR|FLOAT_EQ|DOUBLE_EQ)$')
MATCH = set(b'StrEq StrNe StrCaseEq Eq Ne Lt Le Gt Ge HasSubstr StartsWith EndsWith MatchesRegex ContainsRegex ElementsAre ElementsAreArray Contains Pointee Field Property AllOf AnyOf Not IsNull NotNull SCOPED_TRACE FAIL ADD_FAILURE GTEST_SKIP static_assert sizeof decltype alignas _T TEXT _W Return SetArgPointee DoAll Invoke WillOnce WillRepeatedly EXPECT_CALL ON_CALL Times Sleep sleep_for seconds milliseconds microseconds minutes hours wait_for WaitForSingleObject resize reserve printf wprintf fprintf'.split())
KEEP = {b'if', b'while', b'for', b'switch', b'return', b'case', b'catch'}

def tokens(b):
    p = 0; r = []
    while p < len(b):
        m = TOK.match(b, p); r.append((m.lastgroup if m.lastgroup != 'd' else 'raw', m.start(), m.end())); p = m.end()
    return r

def bodies(b, T):
    """(first token, last token) of the body of each TEST"""
    i = 0; n = len(T); W = lambda k: b[T[k][1]:T[k][2]]
    while i < n:
        if T[i][0] == 'id' and W(i) in (b'TEST', b'TEST_F', b'TEST_P', b'TYPED_TEST'):
            j = i + 1
            while j < n and T[j][0] in ('ws', 'com'): j += 1
            if j < n and W(j) == b'(':
                d = 0
                while j < n:
                    if T[j][0] == 'op': d += (W(j) == b'(') - (W(j) == b')')
                    if d == 0: break
                    j += 1
                j += 1
                while j < n and T[j][0] in ('ws', 'com'): j += 1
                if j < n and W(j) == b'{':
                    s = j; d = 0
                    while j < n:
                        if T[j][0] == 'op': d += (W(j) == b'{') - (W(j) == b'}')
                        if d == 0: break
                        j += 1
                    yield i, s, j; i = j
        i += 1

def rewrite(b, fz):
    T = tokens(b); W = lambda k: b[T[k][1]:T[k][2]]; ins = []; nl = nv = 0; B = list(bodies(b, T))
    if not B: return None
    for _, s, e in B:
        S = [k for k in range(s, e + 1) if T[k][0] not in ('ws', 'com')]; stack = []; stmt = 0; args = {}
        for x, k in enumerate(S):
            g, w = T[k][0], W(k); prev = W(S[x - 1]) if x else b''; nxt = W(S[x + 1]) if x + 1 < len(S) else b''
            line = b.rfind(b'\n', 0, T[k][1]) + 1
            if b[line:T[k][1]].lstrip().startswith(b'#'): continue
            if g == 'op':
                if w in (b'(', b'[', b'{'):
                    callee = prev if w == b'(' and x and T[S[x - 1]][0] == 'id' else b''
                    stack.append((w, callee))
                    m = ASSERT.match(callee)
                    if m:       # split the arguments
                        d = 0; a = [S[x + 1]]; ends = []; y = x
                        while y < len(S):
                            z = W(S[y]) if T[S[y]][0] == 'op' else b''
                            d += (z in (b'(', b'[', b'{')) - (z in (b')', b']', b'}'))
                            if d == 0: ends.append(S[y - 1]); break
                            if d == 1 and z == b',': ends.append(S[y - 1]); a.append(S[y + 1])
                            y += 1
                        one = m.group(2) in (b'TRUE', b'FALSE', b'THAT')
                        for q, (p0, p1) in enumerate(zip(a, ends)):
                            txt = b[T[p0][1]:T[p1][2]]
                            if (one and q) or q > 1 or not re.search(rb'[A-Za-z_]\w*', re.sub(rb'(?:u8|[LuU])?"(?:[^"\\]|\\.)*"', b'', txt)) or re.fullmatch(rb'(nullptr|NULL|true|false|TRUE|FALSE|[A-Z][A-Z0-9_]*|[\w:]*::k?[A-Z]\w*|0x[0-9a-fA-F]+\w*|\d+\w*)', txt) or txt.lstrip().startswith((b'{', b'<')) or b'nullptr' == txt: continue
                            ins += [(T[p0][1], 1, b'::fz::v('), (T[p1][2], 0, b')')]; nv += 1
                elif w in (b')', b']', b'}') and stack: stack.pop()
                if w in (b';', b'{', b'}'): stmt = x + 1
                continue
            if g not in ('str', 'num'): continue
            head = [W(q) for q in S[stmt:x]]
            inner = next((c for o, c in reversed(stack) if o == b'('), b'')
            chain = {c for o, c in stack}
            if chain & MATCH - {b'_T', b'TEXT', b'_W'} or ASSERT.match(inner) or prev in (b'<<', b'case', b'[', b'operator') or b'constexpr' in head or b'enum' in head or (prev == b'=' and x > 1 and W(S[x - 2]) == b']') or (prev == b'{' and x > 1 and W(S[x - 2]) in (b']', b'=') and b']' in head): continue
            if g == 'str':
                if not re.fullmatch(rb'(?:u8|[LuU])?"(?:[^"\\]|\\.)+"', w) or b'\\0' in w or T[S[x - 1]][0] in ('str', 'raw') or T[S[x + 1]][0] in ('str', 'raw'): continue
                if inner in (b'_T', b'TEXT', b'_W') and prev == b'(':
                    if nxt != b')': continue
                    ins += [(T[S[x - 2]][1], 2, b'FZ('), (T[S[x + 1]][2], 0, b')')]
                else: ins += [(T[k][1], 2, b'FZ('), (T[k][2], 0, b')')]
                nl += 1
            elif inner and inner not in KEEP and re.fullmatch(rb'(\d+|0x[0-9a-fA-F]+)[uUlL]*', w) and int(re.sub(rb'[uUlL]+$', b'', w), 0) > 1:
                ins += [(T[k][1], 2, b'FZ('), (T[k][2], 0, b')')]; nl += 1
    # the include goes after the last top-level #include in front of the first test
    first = T[B[0][0]][1]; depth = 0; at = 0
    for m in re.finditer(rb'^[ \t]*#[ \t]*(\w+)[^\n]*$', b[:first], re.M):
        d = m.group(1)
        if d in (b'if', b'ifdef', b'ifndef'): depth += 1
        elif d == b'endif': depth -= 1
        elif d == b'include' and depth == 0: at = m.end()
    if not at: return None
    if b[at - 1:at] == b'\r': at -= 1
    # no new line: the header is pulled in with a pragma-free trick, #include must stay on a line of its own, so #line repairs the numbering
    ln = b.count(b'\n', 0, at) + 1; ins.append((at, -1, b'\n#include <gtest/gtest.h>\n#include "' + fz.encode() + b'"\n#line ' + str(ln + 1).encode()))
    o = []; p = 0
    for q, _, t in sorted(ins, key=lambda z: (z[0], z[1])): o += [b[p:q], t]; p = q
    return b''.join(o + [b[p:]]), len(B), nl, nv, at

def meta(f): return json.load(open(f + '.fz'))
def build(f, off):
    """writes FILE from FILE.orig with the lines in `off` left as they were"""
    b = open(f + '.orig', 'rb').read(); r = rewrite(b, FZH)
    if not r: return None
    new, nt, nl, nv, at = r; k = 3; head = b.count(b'\n', 0, at)
    A, N = b.split(b'\n'), new.split(b'\n')         # N has 3 more lines after line `head`
    for i in off:
        if i - 1 < len(A): N[i - 1 if i - 1 <= head else i - 1 + k] = A[i - 1]
    if off == 'all' : N = A
    open(f, 'wb').write(b'\n'.join(N)); return nt, nl, nv

if sys.argv[1] == 'apply':
    FZH = sys.argv[2].replace('\\', '/'); tot = [0, 0, 0]
    for f in sys.argv[3:]:
        b = open(f, 'rb').read(); open(f + '.orig', 'wb').write(b); r = build(f, [])
        if r: json.dump({'fz': FZH, 'off': []}, open(f + '.fz', 'w')); tot = [x + y for x, y in zip(tot, r)]
        else: os.remove(f + '.orig')
    print('tests %d, literals %d, values %d' % tuple(tot))
else:
    log = open(sys.argv[2], encoding='utf-8', errors='replace').read(); level = int(sys.argv[3]); F = [f for f in sys.argv[4:] if os.path.isfile(f + '.fz')]; n = 0
    names = {}
    for f in F: names.setdefault(os.path.basename(f).lower(), []).append(f)
    bad = {}; pend = set()
    for m in re.finditer(r'([^\s\\/:*?"<>|]+\.(?:cpp|cc|cxx))[(:](\d+)[^\n]*', log, re.I):
        l = m.group(0)
        for f in names.get(m.group(1).lower(), []):
            p = f.replace('/', '\\').lower(); q = log[max(0, m.start() - 200):m.start(1)].replace('/', '\\').lower().split('\n')[-1]
            if len(names[m.group(1).lower()]) > 1 and q.split()[-1:] and not p.endswith((q.split()[-1] + m.group(1).lower())[-len(os.path.basename(os.path.dirname(f))) - 1 - len(m.group(1)):]): continue
            if re.search(r'error|see reference|note', l): bad.setdefault(f, set()).add(int(m.group(2)))
    for f, L in bad.items():
        o = meta(f); FZH = o['fz']; off = set(o['off']); b = open(f + '.orig', 'rb').read(); T = tokens(b); at = lambda p: b.count(b'\n', 0, p) + 1
        add = set()
        for i, s, e in bodies(b, T):
            a, z = at(T[i][1]), at(T[e][2])
            if level == 2 and any(a <= l <= z for l in L): add |= set(range(a, z + 1))
            if level == 1: add |= {x for l in L if a <= l <= z for x in range(max(a, l - 1), min(z, l + 1) + 1)}
        if level == 3: open(f, 'wb').write(b); os.remove(f + '.fz'); n += 1; print('file', f, sorted(L)[:5]); continue
        if add - off: off |= add; build(f, sorted(off)); o['off'] = sorted(off); json.dump(o, open(f + '.fz', 'w')); n += len(add)
    print('REVERTED', n)
