#!/usr/bin/env python3
"""The release notes for the web page and for the update page in the game, from the releases themselves.
  notes.py SITE RELEASE.json...    writes SITE/notes.js and SITE/notes.bin
RELEASE.json: gh api -H "Accept: application/vnd.github.full+json" repos/OWNER/REPO/releases/tags/TAG
GitHub turns the Markdown into HTML (body_html). Only words and a few kinds of formatting are taken from it, never the HTML itself.
notes.js: window.NOTES = [{version, date, blocks: [[kind, depth, [span...]]...]}], newest first. kind: h p li pre, n (an item that begins with its number); span: words, or [kinds, words, address]: b i c s a
notes.bin: for each version 2048 bytes: PORT_BUILD, then plain ASCII ending in 0, lines ending in a line feed. No console can show more than its game's letters."""
import html.parser, json, re, struct, sys, unicodedata

RECORD, MOST = 2048, 16
END = re.compile(r'to get it\b|get it$', re.I)  # from here on every release says how to install it and lists checksums
GONE = {'table', 'script', 'style', 'svg', 'video', 'audio', 'iframe', 'details-menu'}
BLOCK = {'p', 'div', 'section', 'blockquote', 'ul', 'ol', 'li', 'pre', 'hr', 'h1', 'h2', 'h3', 'h4', 'h5', 'h6', 'details', 'summary', 'dl', 'dt', 'dd'}
MARK = {'strong': 'b', 'b': 'b', 'em': 'i', 'i': 'i', 'code': 'c', 'tt': 'c', 'del': 's', 's': 's', 'a': 'a'}

class Reader(html.parser.HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.blocks, self.now, self.marks, self.links, self.lists, self.gone, self.pre, self.head, self.item = [], None, [], [], [], [], 0, 0, None
    def close_block(self):
        b, self.now = self.now, None
        if not b: return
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

def text_of(block): return ''.join(s if isinstance(s, str) else s[1] for s in block[2])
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

def main(site, files):
    all = []
    for f in files:
        d = json.load(open(f, encoding='utf-8')); m = re.fullmatch(r'v(0)\.(\d+)\.(\d+)', d['tag_name']); assert m and int(m[3]) < 100, d['tag_name']
        all.append((int(m[2]) * 100 + int(m[3]), d['tag_name'][1:], (d.get('published_at') or '')[:10], blocks_of(d.get('body_html'))))
    all.sort(reverse=True)
    words = json.dumps([{'version': v, 'date': day, 'blocks': b} for _, v, day, b in all if b]).replace('<', '\\u003c')
    open(site + '/notes.js', 'w', encoding='ascii').write('window.NOTES=%s;\n' % words)
    with open(site + '/notes.bin', 'wb') as o:
        for build, v, _, b in all[:MOST]:
            t = console_text(b).encode('ascii'); assert len(t) < RECORD - 4; o.write(struct.pack('<I', build) + t.ljust(RECORD - 4, b'\0')); print('notes', v, len(b), 'blocks,', len(t), 'letters for the game')
if __name__ == '__main__': main(sys.argv[1], sys.argv[2:])
