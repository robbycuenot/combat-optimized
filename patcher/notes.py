#!/usr/bin/env python3
"""The release notes for the web page and for the update page in the game, from the releases themselves.
  notes.py SITE RELEASE.json...    writes SITE/notes.js, SITE/notes.bin and SITE/notes2.bin
  notes.py check NOTES.md          before publishing: says what is not in our form (docs/build-and-patcher.md) or would not fit on a television
RELEASE.json: gh api -H "Accept: application/vnd.github.full+json" repos/OWNER/REPO/releases/tags/TAG
GitHub turns the Markdown into HTML (body_html). Only words and a few kinds of formatting are taken from it, never the HTML itself.
notes.js: window.NOTES = [{version, date, blocks: [[kind, depth, [span...]]...]}], newest first. kind: h p li pre, n (an item that begins with its number); span: words, or [kinds, words, address]: b i c s a
  a row of a table is ['t', 1 when it is the head, [cell...]], each cell a list of spans
notes.bin: for each version 2048 bytes: PORT_BUILD, then plain ASCII ending in 0, lines ending in a line feed. No console can show more than its game's letters.
  This is what 0.90.0 shows; later versions take notes2.bin.
notes2.bin: for each version 4096 bytes: PORT_BUILD, then blocks, ending in 0. A block: its kind (h p l n c t T), its depth as a digit, its words
  in ASCII, a line feed. A byte 0x10 to 0x1f changes the kinds of the words after it: 1 bold, 2 italic, 4 code, 8 link, added to 0x10.
  c is one line of code, t a row of a table and T its head, the cells separated by tabs."""
import html.parser, json, re, struct, sys, unicodedata

RECORD, STYLED, MOST = 2048, 4096, 16
WIDTH = 46  # letters a table may be wide, with 2 between columns: what fits at 640x480
SECTIONS = ['New', 'Improved', 'Fixed', 'Good to know', 'Get it', 'Checksums']
END = re.compile(r'to get it\b|get it$', re.I)  # from here on every release says how to install it and lists checksums
GONE = {'script', 'style', 'svg', 'video', 'audio', 'iframe', 'details-menu'}
BLOCK = {'p', 'div', 'section', 'blockquote', 'ul', 'ol', 'li', 'pre', 'hr', 'h1', 'h2', 'h3', 'h4', 'h5', 'h6', 'details', 'summary', 'dl', 'dt', 'dd'}
MARK = {'strong': 'b', 'b': 'b', 'em': 'i', 'i': 'i', 'code': 'c', 'tt': 'c', 'del': 's', 's': 's', 'a': 'a'}

class Reader(html.parser.HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.blocks, self.now, self.marks, self.links, self.lists, self.gone, self.pre, self.head, self.item = [], None, [], [], [], [], 0, 0, None
        self.row = None
    def close_block(self):
        b, self.now = self.now, None
        if not b or not b[2]: return
        if b[0] != 'pre':
            for s in b[2]: s[1] = re.sub(r'[ \t\r\n]+', ' ', s[1])
            for x, y in zip(b[2], b[2][1:]):
                if x[1].endswith((' ', '\n')): y[1] = y[1].lstrip(' ')
            b[2][0][1] = b[2][0][1].lstrip(' '); b[2][-1][1] = b[2][-1][1].rstrip(' ')
        b[2] = [s if s[0] else s[1] for s in b[2] if s[1]]
        if any((s if isinstance(s, str) else s[1]).strip() for s in b[2]): self.blocks.append(b)
    def open_block(self):
        if self.pre: kind, depth = 'pre', 0
        elif self.head: kind, depth = 'h', 0
        elif self.item is not None: kind, depth = 'n' if self.item else 'li', len(self.lists) - 1
        else: kind, depth = 'p', len(self.lists)  # a second paragraph of an item keeps its depth
        self.now = [kind, max(0, min(depth, 3)), [['', '%d. ' % self.item]] if kind == 'n' else []]
        if kind in ('li', 'n'): self.item = None
    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        if tag in GONE: self.gone.append(tag); return
        if self.gone: return
        if tag == 'table': self.close_block(); self.item = None; return
        if tag == 'tr': self.row = [0, []]; return
        if tag in ('td', 'th') and self.row: self.row[0] |= tag == 'th'; self.now = ['p', 0, []]; return
        if tag == 'br': self.words('\n' if self.pre else ' '); return
        if tag in ('img', 'g-emoji'):
            if tag == 'img' and a.get('alt'): self.words(a['alt'])
            return
        if tag in BLOCK:
            self.close_block()
            if tag in ('ul', 'ol'): self.lists.append(int(a.get('start') or 1) if tag == 'ol' else 0)
            elif tag == 'li':
                n = self.lists[-1] if self.lists else 0; self.item = n
                if n: self.lists[-1] += 1
            elif tag == 'pre': self.pre += 1
            elif tag[0] == 'h' and tag[1:].isdigit() or tag == 'summary': self.head += 1
        elif tag in MARK:
            self.marks.append(MARK[tag])
            if tag == 'a': self.links.append(a.get('href') or '')
    def handle_endtag(self, tag):
        if self.gone:
            if tag == self.gone[-1]: self.gone.pop()
            return
        if tag in ('td', 'th') and self.row:
            n = len(self.blocks); self.close_block(); self.row[1].append(self.blocks.pop()[2] if len(self.blocks) > n else []); return
        if tag == 'tr' and self.row: self.blocks.append(['t', self.row[0], self.row[1]]); self.row = None; return
        if tag in BLOCK:
            self.close_block()
            if tag in ('ul', 'ol') and self.lists: self.lists.pop()
            elif tag == 'li': self.item = None
            elif tag == 'pre': self.pre = max(0, self.pre - 1)
            elif tag[0] == 'h' and tag[1:].isdigit() or tag == 'summary': self.head = max(0, self.head - 1)
        elif tag in MARK and MARK[tag] in self.marks:
            del self.marks[len(self.marks) - 1 - self.marks[::-1].index(MARK[tag])]
            if tag == 'a' and self.links: self.links.pop()
    def handle_data(self, text):
        if not self.gone: self.words(text)
    def words(self, text):
        if not self.now:
            if not text.strip(): return
            self.open_block()
        link = self.links[-1] if 'a' in self.marks and self.links and re.match(r'https://[^\s"<>]+$', self.links[-1]) else ''
        kinds = ''.join(k for k in 'bicsa' if k in self.marks and (k != 'a' or link)); spans = self.now[2]
        if spans and spans[-1][0] == kinds and spans[-1][2:] == ([link] if link else []): spans[-1][1] += text
        else: spans.append([kinds, text] + ([link] if link else []))

def words(spans): return ''.join(s if isinstance(s, str) else s[1] for s in spans)
def text_of(block): return ' '.join(map(words, block[2])) if block[0] == 't' else words(block[2])
def blocks_of(source):
    r = Reader(); r.feed(source or ''); r.close(); r.close_block(); out = []
    for b in r.blocks:
        if END.match(text_of(b).strip()): break
        out.append(b)
    return out

SAME = {'\u2018': "'", '\u2019': "'", '\u201a': "'", '\u201c': '"', '\u201d': '"', '\u201e': '"', '\u00ab': '"', '\u00bb': '"', '\u2032': "'", '\u2033': '"', '\u2010': '-', '\u2011': '-', '\u2012': '-', '\u2013': '-',
    '\u2014': '-', '\u2015': '-', '\u2212': '-', '\u2022': '-', '\u00b7': '-', '\u00d7': 'x', '\u00f7': '/', '\u2192': '->', '\u21d2': '->', '\u2190': '<-', '\u2264': '<=', '\u2265': '>=', '\u2260': '!=', '\u2248': '~', '\u00b1': '+/-',
    '\u00b0': ' degrees', '\u00a9': '(c)', '\u00ae': '(R)', '\u00df': 'ss', '\u00e6': 'ae', '\u00c6': 'AE', '\u00f8': 'o', '\u00d8': 'O', '\u00b5': 'u', '\u03bc': 'u', '\u20ac': 'EUR', '\u00a3': 'GBP', '|': '/', '`': "'", '\u26a0': '!'}
def plain(text):
    """what the game's letters can show: others are written another way, or left out, as emojis are"""
    out = []
    for c in text:
        if c in SAME: out.append(SAME[c]); continue
        for d in unicodedata.normalize('NFKD', c): out.append(d if d == '\n' or ' ' <= d <= '~' and d not in '|`' else SAME.get(d, ' ' if d.isspace() else ''))
    return ''.join(out)
def console_text(blocks, size=RECORD - 5):
    lines, last = [], None
    for kind, depth, spans in blocks:
        if kind == 't':
            if depth or not spans: continue
            kind, depth, spans = 'li', 0, [words(spans[0]) + ': ' + ', '.join(map(words, spans[1:]))]
        t = plain(text_of([kind, depth, [s for s in spans if isinstance(s, str) or 's' not in s[0]]]))  # struck out words would look valid
        if kind == 'pre': part = [l.rstrip() for l in t.strip('\n').split('\n')]
        else:
            t = re.sub(r' +([,.;:!?)])', r'\1', re.sub(r'\s+', ' ', t).strip())
            t = re.sub(r'([,;])(?: ?[,;])+', r'\1', t)  # what stood between them is gone
            part = [t.upper() if kind == 'h' else '  ' * depth + '- ' + t if kind == 'li' else '  ' * depth + t if kind == 'n' else t]
        if not any(re.search('[A-Za-z0-9]', l) for l in part): continue  # it was only an emoji, or a line
        if lines and not (kind in ('li', 'n') and last in ('li', 'n')) and last != 'h': lines.append('')
        lines += part; last = kind
    text = '\n'.join(lines)
    if len(text) <= size: return text
    more = '\n\nMore on the web page.'; text = text[:size - len(more)]
    return text[:max(text.rfind('\n'), text.rfind(' '))].rstrip() + more

def styled(blocks, size=STYLED - 5):
    out, more = b'', b'p0More on the web page.\n'
    def line(spans, code=False):
        t = ''
        for s in spans:
            k, w = ('', s) if isinstance(s, str) else s[:2]
            if 's' not in k: t += chr(16 + ('b' in k) + 2 * ('i' in k) + 4 * ('c' in k and not code) + 8 * ('a' in k)) + plain(w)
        if code: return t
        t = re.sub(r'[ \n]+((?:[\x10-\x1f]| )*[,.;:!?)])', r'\1', re.sub(r'[ \n]+', ' ', t))
        t = re.sub(r'([,;])(?:[ \x10-\x1f]*[,;])+', r'\1', t)
        return re.sub(r'^([\x10-\x1f]*) +', r'\1', t).rstrip()
    for kind, depth, spans in blocks:
        if kind == 't': part = [('T' if depth else 't') + '0' + '\t'.join(line(c) for c in spans)]
        elif kind == 'pre': part = ['c0' + re.sub('[\x10-\x1f]', '', l).rstrip() for l in line(spans, True).strip('\n').split('\n')]
        else: t = line(spans); part = [{'li': 'l'}.get(kind, kind) + str(depth) + (t.upper() if kind == 'h' else t)]
        if kind != 'pre' and not re.search('[A-Za-z0-9]', part[0][2:]): continue
        b = ('\n'.join(part) + '\n').encode('ascii')
        if len(out) + len(b) + len(more) > size: return out + more
        out += b
    return out

def check(text):
    """what is wrong with the text of a release, as a list of sentences"""
    bad = []; text = text.replace('\r', ''); heads = re.findall(r'^### (.*?) *$', text, re.M)
    odd = sorted({c for c in text if c not in '\n|`' and not plain(c).strip(' ') and c != ' '})
    if odd: bad.append('no emojis, and nothing else the game has no letter for: ' + ' '.join(odd))
    if not text.strip() or not re.match(r'[A-Z0-9]', text.lstrip()): bad.append('it does not begin with a sentence')
    if [h for h in heads if h not in SECTIONS] or heads != sorted(heads, key=lambda h: SECTIONS.index(h) if h in SECTIONS else 99) or len(set(heads)) < len(heads) or 'Get it' not in heads:
        bad.append('the sections are ' + ', '.join(heads) + '; they should be some of ' + ', '.join(SECTIONS) + ', in this order')
    shown = re.split(r'^### Get it', text, flags=re.M)[0]
    for table in re.findall(r'(?:^\|.*\n?)+', shown, re.M):
        rows = [[len(re.sub(r'\]\([^)]*\)|[*`\[]', '', c).strip()) for c in l.strip().strip('|').split('|')] for l in table.strip().split('\n') if not re.fullmatch(r'[|:\- ]+', l)]
        wide = sum(max(r[i] if i < len(r) else 0 for r in rows) + 2 for i in range(max(map(len, rows)))) - 2
        if wide > WIDTH: bad.append('a table is %d letters wide, %d fit: %s' % (wide, WIDTH, table.split('\n')[0]))
    if len(shown) > RECORD - 100: bad.append('the part the game shows has %d letters; %d fit' % (len(shown), RECORD - 100))
    return bad

def main(site, files):
    all = []
    for f in files:
        d = json.load(open(f, encoding='utf-8')); m = re.fullmatch(r'v(0)\.(\d+)\.(\d+)', d['tag_name']); assert m and int(m[3]) < 100, d['tag_name']
        all.append((int(m[2]) * 100 + int(m[3]), d['tag_name'][1:], (d.get('published_at') or '')[:10], blocks_of(d.get('body_html'))))
        for b in check(d.get('body') or ''): print('::warning::%s: %s' % (d['tag_name'], b))
    all.sort(reverse=True)
    words = json.dumps([{'version': v, 'date': day, 'blocks': b} for _, v, day, b in all if b]).replace('<', '\\u003c')
    open(site + '/notes.js', 'w', encoding='ascii').write('window.NOTES=%s;\n' % words)
    with open(site + '/notes.bin', 'wb') as o:
        for build, v, _, b in all[:MOST]:
            t = console_text(b).encode('ascii'); assert len(t) < RECORD - 4; o.write(struct.pack('<I', build) + t.ljust(RECORD - 4, b'\0')); print('notes', v, len(b), 'blocks,', len(t), 'letters for the game')
    open(site + '/notes2.bin', 'wb').write(b''.join(struct.pack('<I', build) + styled(b).ljust(STYLED - 4, b'\0') for build, _, _, b in all[:MOST]))
if __name__ == '__main__':
    if sys.argv[1] == 'check':
        bad = check(open(sys.argv[2], encoding='utf-8').read()); print('\n'.join(bad) or 'the text is in our form'); sys.exit(bool(bad))
    main(sys.argv[1], sys.argv[2:])
