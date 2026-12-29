#!/usr/bin/env python3
"""Shows a log of the game (E:\\halodbg.txt, docs/log.md) with the names of functions behind its addresses.
  read_log.py halodbg.txt halo.map     halo.map: from out/ of the build that wrote the log
A log is only text that somebody sent: nothing in it is run, and control characters are not shown."""
import bisect, re, sys

sys.stdout.reconfigure(encoding='utf-8')
names = {}
for line in open(sys.argv[2], encoding='latin-1'):
    m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8,16})\b', line)
    if m: names.setdefault(int(m[2], 16), m[1])
places = sorted(names)
def name(a):
    i = bisect.bisect_right(places, a) - 1
    if a >= 0x80000000: return 'kernel'
    return '%s+%x' % (names[places[i]].split('@')[0], a - places[i]) if i >= 0 and a - places[i] < 0x8000 else '?'
for line in open(sys.argv[1], encoding='latin-1'):
    line = ''.join(c for c in line.rstrip('\r\n') if ' ' <= c <= '~')
    m = re.search(r' (?:addrs|at)=([0-9A-F,]+)', line)
    if m and re.search(r' [EF] (freeze\.stack|crash\.returns|crash) ', line):
        head, *_ = line.split(' addrs=') if ' addrs=' in line else [line]
        print(head)
        for a in m[1].split(','): print('      %s  %s' % (a, name(int(a, 16))))
    else: print(line)
