"""Shared parts of the slicers (slice_wx.py: MinGW + gcov, slice_epp.py: clang-cl + llvm-cov): C++ lexer, edits, trap file."""
import bisect, hashlib, re


def slice_id(test):
    s = re.sub(r'[^\w.-]+', '_', test)
    return s if len(s) <= 60 else s[:52] + '_' + hashlib.md5(test.encode()).hexdigest()[:7]

# ---------------------------------------------------------------- a small C++ lexer: tokens with offsets
LEX = re.compile(r'''(?P<cmt>//(?:\\\n|[^\n])*|/\*.*?\*/)|(?P<pp>^[ \t]*\#(?:\\\r?\n|/\*.*?\*/|[^\n])*)|(?P<raw>R"(?P<d>[^(\s]*)\(.*?\)(?P=d)")
|(?P<str>(?:u8|[LuU])?"(?:[^"\\\n]|\\.)*"|(?:u8|[LuU])?'(?:[^'\\\n]|\\.)*')|(?P<id>[A-Za-z_]\w*)|(?P<num>\.?\d(?:[eEpP][+-]|'(?=\w)|[\w.])*)|(?P<op>[^\s\w])''', re.S | re.M | re.X)


class Text:
    def __init__(self, s):
        self.s = s
        self.toks = [(m.lastgroup if m.lastgroup != 'd' else 'raw', m.start(), m.end()) for m in LEX.finditer(s) if m.group('cmt') is None]
        self.line = [0]
        for m in re.finditer('\n', s):
            self.line.append(m.end())
        self.match, st = {}, []
        for k, a, b in self.toks:
            c = s[a:b] if k == 'op' else ''
            if c in ('{', '('):
                st.append((c, a))
            elif c in ('}', ')'):
                while st:
                    o, oa = st.pop()
                    if o == {'}': '{', ')': '('}[c]:
                        self.match[oa] = a
                        break
        self.close = {v: k for k, v in self.match.items()}

    def pos(self, line, col):
        # gcov columns count bytes
        a = self.line[line - 1]
        l = self.s[a:self.line[line] if line < len(self.line) else len(self.s)]
        return a + len(l.encode('utf-8', 'surrogateescape')[:col - 1].decode('utf-8', 'surrogateescape'))

    def gap(self, begin):
        """end of the last token before `begin` (only comments and spaces in between)"""
        i = bisect.bisect_left(self.toks, begin, key=lambda t: t[1])
        return self.toks[i - 1][2] if i else 0

    def macro_call(self, i):
        """token i is the ')' of a macro used as a statement without semicolon, e.g. WX_DEFINE_LIST(x) before the next definition"""
        o = self.close.get(self.toks[i][1])
        if o is None or i + 1 >= len(self.toks) or '\n' not in self.s[self.toks[i][2]:self.toks[i + 1][1]] or self.toks[i + 1][0] != 'id':
            return False
        n = self.toks[bisect.bisect_left(self.toks, o, key=lambda t: t[1]) - 1]
        return n[0] == 'id' and bool(re.fullmatch(r'(?:wx)?[A-Z][A-Z0-9_]{3,}', self.s[n[1]:n[2]]))

    def body(self, f):
        """(start of the declaration, '{', '}') of a gcov function record, or None (macro-generated, #if-split bodies)"""
        end = self.pos(f['end_line'], f['end_column'])
        if self.s[end:end + 1] != '}' or end not in self.close or self.s[self.close[end]] != '{':
            return None
        start = self.pos(f['start_line'], f['start_column'])
        if self.close[end] < start:
            return None
        i = bisect.bisect_left(self.toks, start, key=lambda t: t[1]) - 1
        while i >= 0:
            k, a, b = self.toks[i]
            t = self.s[a:b]
            if k == 'pp' or t in (';', '}', '{') or (t == ':' and i and self.s[self.toks[i - 1][1]:self.toks[i - 1][2]] in ('public', 'private', 'protected')):
                break
            if t == ')' and self.macro_call(i):
                break
            i -= 1
        begin = self.toks[i + 1][1] if i + 1 < len(self.toks) else start
        if i < 0:
            begin = self.toks[0][1]
        cm = re.search(r'(?:^[ \t]*//[^\n]*\n\s*)+\Z|/\*(?:(?!\*/).)*\*/\s*\Z', self.s[self.gap(begin):begin], re.S | re.M)
        return begin - (len(cm.group(0)) if cm else 0), self.close[end], end


def apply(s, edits):
    out, at = [], 0
    for a, b, r in sorted(edits):
        if a < at:
            continue
        out += [s[at:a], r]
        at = b
    return ''.join(out + [s[at:]])


def trap_asm(names):
    """functions the slice refers to but does not contain: reaching one reports its name and ends the program"""
    out = ['# functions that are referenced but never reached by the sliced test', '\t.text']
    for i, n in enumerate(sorted(names)):
        out += [f'\t.section .text$trap{i},"xr"', '\t.linkonce discard', f'\t.globl "{n}"', f'"{n}":', f'\tleaq .Ln{i}(%rip), %rcx', '\tandq $-16, %rsp', '\tsubq $32, %rsp', '\tcall slice_unreached']
    out.append('\t.section .rdata,"dr"')
    out += [f'.Ln{i}:\t.asciz "{n}"' for i, n in enumerate(sorted(names))]
    return '\n'.join(out) + '\n'


def branches(text):
    """adds a numbered #pragma after every #if / #elif / #else, to learn from the preprocessor which branches are active"""
    lines, out, conds, i, n = text.split('\n'), [], [], 0, 0
    while i < len(lines):
        j = i
        m = re.match(r'\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b', lines[i])
        while m and lines[j].rstrip('\r').endswith('\\') and j + 1 < len(lines):
            j += 1
        if m:
            conds.append((i, j, m.group(1), n))
        out += lines[i:j + 1]
        if m and m.group(1) != 'endif':
            out.append(f'#pragma slice_branch {n}')
        n += bool(m)
        i = j + 1
    return '\n'.join(out), conds


def blank_inactive(text, conds, preprocessed):
    """blanks the preprocessor branches that this build does not compile, and the conditional directives themselves
    (offsets by line and column stay valid for the coverage tool's positions)"""
    on = {int(x) for x in re.findall(r'#\s*pragma slice_branch (\d+)', preprocessed)}
    stack, drop, prev = [], set(), 0
    for a, b, kind, k in conds:
        if stack and not stack[-1]:
            drop.update(range(prev, a))
        if kind == 'endif':
            stack.pop()
        elif kind in ('elif', 'else'):
            stack[-1] = k in on
        else:
            stack.append(k in on)
        drop.update(range(a, b + 1))
        prev = b + 1
    return '\n'.join('' if i in drop else l for i, l in enumerate(text.split('\n')))
