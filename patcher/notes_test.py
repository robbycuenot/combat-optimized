#!/usr/bin/env python3
"""notes_test.py: checks of notes.py that need no release"""
from notes import blocks_of, console_text, plain, text_of, RECORD
def game(source): return console_text(blocks_of(source))
def same(a, b): assert a == b, '\n%r\n%r' % (a, b)
same(game('<p><strong>Fixed.</strong> One\nline &amp; a <a href="https://x.y">link</a>.</p>'), 'Fixed. One line & a link.')
same(game('<h3>New \U0001F680</h3><ul><li>one</li><li>two<ul><li>inner</li></ul></li></ul><p>End</p>'), 'NEW\n- one\n- two\n  - inner\n\nEnd')
same(game('<ol start="3"><li>c</li><li><p>d</p><p>more</p></li></ol>'), '3. c\n4. d\n\nmore')
same(game('<p>\U0001F389\U0001F389</p><p>Done \u2705!</p><hr><p>\U0001F468\u200d\U0001F469\u200d\U0001F467 \U0001F1FA\U0001F1F8 1\ufe0f\u20e3</p>'), 'Done!\n\n1')
same(plain('\u201cCaf\u00e9\u201d \u2013 it\u2019s 640\u00d7480\u2026 \u2265 5\u00a0ms | `x`'), '"Cafe" - it\'s 640x480... >= 5 ms / \'x\'')
same(plain('\u65e5\u672c \u041f\u0440'), ' ')
same(game('<p>A</p><table><tr><td>no</td></tr></table><script>bad()</script><p>B</p><p><strong>To get it from 0.84.0:</strong> x</p><p>never</p>'), 'A\n\nB')
same(game('<p>\u26a0\ufe0f Careful <img src="x" alt="picture"> <del>old</del></p><pre><code>a  b\n  c</code></pre>'), '! Careful picture\n\na  b\n  c')
same(blocks_of('<p><a href="javascript:x">j</a> <a href="http://x">h</a> <a href="https://ok/a?b=1&amp;c">k</a></p>'), [['p', 0, ['j h ', ['a', 'k', 'https://ok/a?b=1&c']]]])
same(blocks_of('<p>a <strong>b</strong> c <em><strong>d</strong></em></p>'), [['p', 0, ['a ', ['b', 'b'], ' c ', ['bi', 'd']]]])
same(game(None), ''); same(game('<p>unclosed <b>bold'), 'unclosed bold')
long = game('<p>%s</p>' % ('word ' * 1000)); assert len(long) < RECORD - 4 and long.endswith('word\n\nMore on the web page.')
assert game('<p>' + 'x' * 5000 + '</p>').isascii()
print('notes: all right')
