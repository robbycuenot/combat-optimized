#!/usr/bin/env python3
"""Moves src/port into folders and gives files, options and symbols the names in rename_map.json. Purely mechanical; never writes into its input.
  reorganize.py MAP WORK check        does everything in memory, proves that the code is the same but for names, lists what is left to do
  reorganize.py MAP WORK write OUT    the same, then writes OUT/port, OUT/halo (changed game files), OUT/build.py, OUT/mkxbe.py, OUT/halo.profdata
  reorganize.py MAP WORK undo         prints a header that gives every new name its old one again (see docs/build-and-patcher.md, "Same program")
  reorganize.py MAP WORK tables       prints the tables of files and options as Markdown
  reorganize.py MAP compare OLD NEW   compares two programs byte by byte, then without addresses
WORK is a folder build.sh has prepared: port/, halo/ (a git checkout of the decompilation with halo.patch applied), build.py, mkxbe.py, halo.profdata"""
import sys, os, re, io, json, glob, struct, subprocess, tarfile, collections
TOK = re.compile(r'(/\*.*?\*/|//[^\n]*)|("(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\')|(\d\w*)|([A-Za-z_]\w*)', re.S)
WORD = re.compile(r'\\.|[A-Za-z_]\w*'); ASM = re.compile(r'\b(?:__asm__|asm)\s*(?:volatile\s*)?\(')
OLD = re.compile(r'[a-z]{2,}\d{1,2}', re.I)
DATA = ('.tab',)                                    # moved as they are
def read(p): return open(p, 'rb').read().decode('latin1')      # one byte, one character: nothing is lost
def git(d, *a): return subprocess.run(['git', '-C', d] + list(a), capture_output=True, check=True).stdout
def asm_spans(t):
    """where the arguments of asm statements are: names in their strings are symbols"""
    out = []
    for m in ASM.finditer(t):
        i, depth = m.end(), 1
        while depth and i < len(t):
            if t[i] == '"':
                i += 1
                while t[i] != '"': i += 2 if t[i] == '\\' else 1
            depth += (t[i] == '(') - (t[i] == ')'); i += 1
        out.append((m.end(), i))
    return out
class Plan:
    def __init__(s, rm, work):
        s.rm, s.work, s.errors, s.notes = rm, work, [], []
        s.files = {o: v[0] for o, v in rm['files'].items()}; s.options = {o: v[0] for o, v in rm['options'].items()}
        s.old = {'port/' + f: read(work + '/port/' + f) for f in sorted(os.listdir(work + '/port')) if os.path.isfile(work + '/port/' + f)}
        s.halo = work + '/halo'
        names = git(s.halo, 'diff', '-z', '--name-only', '--diff-filter=d', rm['base'], '--', 'source') + git(s.halo, 'ls-files', '-z', '-o', '--exclude-standard', '--', 'source')
        for f in names.decode().split('\0'):
            if f: s.old['halo/' + f] = read(s.halo + '/' + f)
        s.original = set()                          # every word of the decompilation without our changes: never renamed, never taken for a new name
        for m in (tar := tarfile.open(fileobj=io.BytesIO(git(s.halo, 'archive', rm['base'], 'source')))):
            if m.isfile() and m.name.endswith(('.c', '.h', '.cpp', '.inl')): s.original |= set(re.findall(r'[A-Za-z_]\w*', tar.extractfile(m).read().decode('latin1')))
        s.name_all(); s.new = {s.place(f): s.change(f, t) for f, t in s.old.items()}; s.prove()
        s.build = {f: s.change_build(f, read(work + '/' + f)) for f in ('build.py', 'mkxbe.py') if os.path.exists(work + '/' + f)}
    def place(s, f):
        if not f.startswith('port/'): return f
        if f[5:] not in s.files: s.errors.append('no place in the map for ' + f); return f
        return 'port/' + s.files[f[5:]]
    def derive(s, w):
        if w in s.rm['names']: return s.rm['names'][w]
        if w in s.options: return s.options[w]
        if w in s.original or w in s.rm['never'] or w.startswith('O_'): return w
        W = s.rm['words']; return '_'.join((W[p.lower()].upper() if p.isupper() else W[p.lower()]) if p.lower() in W else p for p in w.split('_'))
    def name_all(s):
        s.used = collections.defaultdict(set); macros = set(); s.R = {}
        for f, t in s.old.items():
            if f.endswith(DATA): continue
            for m in TOK.finditer(t):
                if m[4]: s.used[m[4]].add(f)
            macros |= set(re.findall(r'#[ \t]*(?:define|undef|ifdef|ifndef)[ \t]+(\w+)', t)) | set(re.findall(r'\bdefined[ \t]*\(?[ \t]*(\w+)', t))
        for w in s.used:
            n = s.derive(w)
            for f, (end, start) in s.rm['suffix'].items():
                if n == w and s.used[w] == {'port/' + f} and re.fullmatch('[a-z]+' + end, w): n = start + w[:-len(end)]
            if n != w: s.R[w] = n
        s.macros = macros; back = collections.defaultdict(list)
        for a, b in s.R.items(): back[b].append(a)
        for b, a in back.items():
            if len(a) > 1: s.errors.append('%s would all be %s' % (' '.join(a), b))
            if b in s.original or b in s.used: s.errors.append('%s -> %s: that name is taken' % (a[0], b))
        for o in s.options:
            if o not in s.used: s.notes.append('option %s is in the map but not in the code' % o)
        for w in s.used:
            if w.startswith('O_') and w not in s.options and w not in s.original and re.search(r'\b%s\b' % w, s.old['port/prof.h'] if 'port/prof.h' in s.old else ''): s.errors.append('option %s is not in the map' % w)
        theirs = {os.path.basename(p) for d in ('halo/source', 'gen', 'xdk') for p in glob.glob(s.work + '/' + d + '/**/*.h', recursive=True)}
        for o, n in s.files.items():
            if os.path.basename(n) in theirs: s.errors.append('%s: a header of the game has that name, an include could find the wrong one' % n)
            if 'port/' + o not in s.old: s.notes.append('%s is in the map but not in port/' % o)
        s.tails = {o[2:]: n[2:] for o, n in s.options.items() if OLD.match(o[2:])}
    def comment(s, t):
        def file(m): return ('port/' + s.files[m[2]] if m[1] else os.path.basename(s.files[m[2]])) if m[2] in s.files else m[0]
        t = re.sub(r'(?<![\w/])(port/)?([A-Za-z_][\w.]*\.(?:c\.h|c|h|tab))\b(?!\.)', lambda m: file(m).replace('_', '\1'), t)     # \1: done, leave alone
        def word(m):
            w = m[0]
            if '\1' in w: return w
            return s.R.get(w) or s.tails.get(w) or s.derive(w)
        return re.sub(r'(?<!\\)[A-Za-z_\1][\w\1]*(?:\.[\w\1]+)?', lambda m: m[0] if '\1' in m[0] else WORD.sub(word, m[0]), t).replace('\1', '_')
    def change(s, f, t):
        if f.endswith(DATA): return t
        spans = asm_spans(t)
        def one(m):
            if m[1]: return s.comment(m[1])
            if m[2]:
                if re.search(r'#[ \t]*include[ \t]*$', t[max(0, m.start() - 40):m.start()]):
                    p = m[2][1:-1]; b = p.split('/')[-1]
                    return '"port/%s"' % s.files[b] if b in s.files and ('port/' in p or (f.startswith('port/') and '/' not in p)) else m[2]
                if any(a <= m.start() < b for a, b in spans): return s.symbols(m[2])
                return m[2]
            return s.R.get(m[4], m[4]) if m[4] else m[0]
        return TOK.sub(one, t)
    def symbols(s, t):
        def one(m):
            w = m[0]
            if w in s.R: return s.R[w]
            return '_' + s.R[w[1:]] if w[0] == '_' and w[1:] in s.R else w
        return WORD.sub(one, t)
    def prove(s):
        """undo the names in the new code: word for word, sign for sign and line for line it must be the old one; only comments may differ"""
        inverse = {b: a for a, b in s.R.items()}; places = {'port/' + n: o for o, n in s.files.items()}; s.left = collections.Counter(); s.texts = []; s.in_asm = set()
        def bare(t, names):
            spans = asm_spans(t); out = []; at = 0
            for m in TOK.finditer(t):
                out.append(t[at:m.start()]); at = m.end(); w = m[0]
                if m[1]: w = '\n' * w.count('\n')
                elif m[4]: w = names.get(w, w)
                elif m[2]:
                    if re.search(r'#[ \t]*include[ \t]*$', t[max(0, m.start() - 40):m.start()]):
                        p = w[1:-1]; w = '"%s"' % (places[p] if p in places else p.split('/')[-1] if '/port/' in '/' + p else p)
                    elif names and any(a <= m.start() < b for a, b in spans):
                        w = WORD.sub(lambda x: names.get(x[0]) or ('_' + names[x[0][1:]] if x[0][0] == '_' and x[0][1:] in names else x[0]), w)
                out.append(w)
            return ''.join(out) + t[at:]
        for f, t in s.old.items():
            n = s.new[s.place(f)]
            if f.endswith(DATA):
                if t != n: s.errors.append(f + ' changed')
                continue
            if bare(t, {}) != bare(n, inverse): s.errors.append('NOT THE SAME CODE: ' + f)
            spans = asm_spans(n)
            for m in TOK.finditer(n):
                if m[2] and any(a <= m.start() < b for a, b in spans): s.in_asm |= {w.lstrip('_') for w in WORD.findall(m[2])}
                if m[2] and not m[2].endswith('.h"') and any(p.lower() in s.rm['words'] for w in WORD.findall(m[2]) for p in w.split('_')): s.texts.append((s.place(f), n.count('\n', 0, m.start()) + 1, m[2][:70]))
                if m[4] and m[4] not in s.original:
                    for p in m[4].split('_'):
                        if re.fullmatch(r'[A-Za-z]{3,}\d{1,2}', p) and not m[4].startswith('_'): s.left[m[4]] += 1
            if t.count('\n') != n.count('\n'): s.errors.append('lines moved: ' + f)
        for f, t in s.new.items():
            if f.endswith(DATA): continue
            for p in re.findall(r'#[ \t]*include[ \t]*"(port/[^"]+)"', t):
                if p not in s.new: s.errors.append('%s includes %s, which is not there' % (f, p))
    def change_build(s, f, t):
        t = re.sub(r'port/([\w.]+\.(?:c|h|tab))\b', lambda m: 'port/' + s.files.get(m[1], m[1]), t)
        t = re.sub(r'(?<=[\'"_@])[A-Za-z]\w*', lambda m: s.R.get(m[0], m[0]), t)          # symbols looked up in the map file
        if f != 'build.py': return t
        def cut(a, b):
            nonlocal t
            n = len(re.findall(a, t))
            if n != 1: s.errors.append('build.py: %d places like %s, 1 expected; change it by hand' % (n, a))
            t = re.sub(a, lambda m: b, t)
        F = s.files; own = 'glue.c report.c prof.c libc.c lists.c xdk_fast.c settings.c setup13.c film17.c film14.c'.split()
        cut(r"\[\] if 'port/glue' in f or .*? else \['-include','headers\.h'\]", "[] if f in ALONE else ['-include','headers.h']")
        cut(r"if 'port/xdk' in f or 'port/libc' in f:", "if f in (%r,%r):" % tuple('port/' + F[x] for x in ('xdk_fast.c', 'libc.c')))
        cut(r"if 'port/film14' in f:", "if f==%r:" % ('port/' + F['film14.c']))
        cut(r"def cc\(f\):", "inc+=['-I','.']      # #include \"port/...\"\nALONE=%r      # our files that see none of the game's headers\ndef cc(f):" % ['port/' + F[x] for x in own])
        return t
    def undo(s):
        """for a build of the new code that must give the old program to the last byte. Macros need nothing: they are gone after the preprocessor"""
        return ''.join('#define %s %s\n' % (b, a) for a, b in sorted(s.R.items()) if a not in s.macros and b not in s.in_asm)
    def profile(s, out):
        """the compiler finds a function's counts by its name, for a static one 'file;name'"""
        tool = sorted(glob.glob('/usr/lib/llvm-*/bin/llvm-profdata'))[-1]
        t = subprocess.run([tool, 'merge', '-text', s.work + '/halo.profdata', '-o', '-'], capture_output=True, check=True).stdout.decode('latin1')
        def line(m):
            head, name, tail = m[1] or '', m[2], m[3] or ''
            return head + re.sub(r'[A-Za-z_]\w*', lambda w: s.R.get(w[0], '_' + s.R[w[0][1:]] if w[0][1:] in s.R and w[0][0] == '_' else w[0]), name) + tail
        t = re.sub(r'^([^\n;#:]*;)?([\x01]?[A-Za-z_?@][^\n;:#]*)(:\d+)?$', line, t, flags=re.M)
        if out:
            open(out + '.txt', 'wb').write(t.encode('latin1')); subprocess.run([tool, 'merge', out + '.txt', '-o', out], check=True); os.remove(out + '.txt')
            n = [len(re.findall(r':$', subprocess.run([tool, 'show', '--all-functions', '--counts', p], capture_output=True, check=True).stdout.decode('latin1'), re.M)) for p in (s.work + '/halo.profdata', out)]
            if n[0] != n[1]: sys.exit('ERROR: %d functions in the profile, %d after renaming' % tuple(n))
        return t
    def report(s):
        for x in s.notes: print('note:', x)
        print('%d files, %d names changed' % (len(s.new), len(s.R)))
        print('texts that still have an old name (they are part of the program, so change them in a commit of their own):'); [print('  %s:%d %s' % x) for x in s.texts]
        print('words that still look like a working name:', ', '.join('%s (%d)' % x for x in s.left.most_common()))
        for x in s.errors: print('ERROR:', x)
        return bool(s.errors)
def image(folder):
    e = open(folder + '/halo.exe', 'rb').read(); pe = struct.unpack_from('<I', e, 60)[0]; n, size = struct.unpack_from('<H', e, pe + 6)[0], struct.unpack_from('<H', e, pe + 20)[0]
    base, whole = struct.unpack_from('<I', e, pe + 24 + 28)[0], struct.unpack_from('<I', e, pe + 24 + 56)[0]; out = {}
    for i in range(n):
        name, vs, rva, rs, at = struct.unpack_from('<8sIIII', e, pe + 24 + size + 40 * i); out[name.rstrip(b'\0').decode()] = (base + rva, e[at:at + min(rs, vs)])
    return base, base + whole, out
def functions(folder, text):
    at = sorted({(int(m[2], 16), m[1]) for m in re.finditer(r'^\s*\d+:[0-9a-fA-F]+\s+(\S+)\s+([0-9a-fA-F]{8,16})\s', open(folder + '/halo.map', errors='replace').read(), re.M)}); va, raw = text; out = {}
    at = [x for x in at if va <= x[0] < va + len(raw)]
    for (a, n), (b, _) in zip(at, at[1:] + [(va + len(raw), '')]): out.setdefault(n, []).append(raw[a - va:b - va].rstrip(b'\xcc\x90'))
    return out
def alike(a, b, ra, rb):
    """the same bytes, apart from addresses inside the program and distances of calls and jumps"""
    if len(a) != len(b): return False
    i = 0
    while i < len(a):
        if a[i] == b[i]: i += 1; continue
        for k in range(i, max(-1, i - 4), -1):
            if k + 4 > len(a): continue
            x, y = struct.unpack_from('<I', a, k)[0], struct.unpack_from('<I', b, k)[0]
            if (ra[0] <= x < ra[1] and rb[0] <= y < rb[1]) or (k and a[k - 1] in (0xe8, 0xe9)) or (k > 1 and a[k - 2] == 0x0f and a[k - 1] >> 4 == 8): i = k + 4; break
        else: return False
    return True
def compare(rm, old, new):
    a, b = image(old), image(new); same = True
    for n in sorted(set(a[2]) | set(b[2])):
        x, y = a[2].get(n), b[2].get(n); ok = x == y; same &= ok; print('%-8s %s' % (n, 'the same' if ok else 'DIFFERENT %s %s' % (x and (hex(x[0]), len(x[1])), y and (hex(y[0]), len(y[1])))))
    if same: print('the same program'); return 0
    W = rm['words']; names = {**rm['names']}
    def key(n):
        def one(m):
            w = m[0]; u = w[:len(w) - len(w.lstrip('_'))]; w = w.lstrip('_'); return u + names.get(w, '_'.join(W.get(p, p) for p in w.split('_')))
        return re.sub(r'\w+', one, re.sub(r'\.llvm\.\d+', '', n))
    f, g = functions(old, a[2]['.text']), functions(new, b[2]['.text']); F = collections.defaultdict(list); G = collections.defaultdict(list)
    for n, v in f.items(): F[key(n)] += v
    for n, v in g.items(): G[re.sub(r'\.llvm\.\d+', '', n)] += v
    bad = [n for n in F if n in G and not (len(F[n]) == len(G[n]) and all(alike(x, y, a, b) for x, y in zip(F[n], G[n])))]
    print('functions: %d alike, %d different, only old %d, only new %d' % (len(set(F) & set(G)) - len(bad), len(bad), len(set(F) - set(G)), len(set(G) - set(F))))
    for n in bad[:60] + sorted(set(F) ^ set(G))[:60]: print('  ', n)
    return 1
def tables(rm):
    print('| Old name | File | What it does |\n|---|---|---|'); [print('| `%s` | `port/%s` | %s |' % (o, v[0], v[1] if len(v) > 1 else '')) for o, v in sorted(rm['files'].items(), key=lambda x: x[1][0])]
    print('\n| Old name | Option | Default | For | Meaning |\n|---|---|---|---|---|'); [print('| `%s` | `%s` | %s |' % (o, v[0], ' | '.join(v[1:]))) for o, v in rm['options'].items()]
def main(a):
    if len(a) < 3: print(__doc__); return 2
    rm = json.load(open(a[0]))
    if a[1] == 'compare': return compare(rm, a[2], a[3])
    if a[2] == 'tables': return tables(rm)
    p = Plan(rm, a[1].rstrip('/'))
    if a[2] == 'undo': print(p.undo(), end=''); return bool(p.errors)
    bad = p.report()
    if a[2] != 'write' or bad: return bad
    if os.path.exists(a[3]): print('ERROR: %s is there already' % a[3]); return 1
    for f, t in list(p.new.items()) + list(p.build.items()):
        os.makedirs(os.path.dirname(a[3] + '/' + f), exist_ok=True); open(a[3] + '/' + f, 'wb').write(t.encode('latin1'))
    open(a[3] + '/undo.h', 'w').write(p.undo()); p.profile(a[3] + '/halo.profdata'); return 0
if __name__ == '__main__': sys.exit(main(sys.argv[1:]))
