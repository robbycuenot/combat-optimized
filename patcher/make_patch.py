#!/usr/bin/env python3
"""Makes the patch the web page applies:  make_patch.py original.xbe new.xbe version [patch-data.js]

What the new file shares with the original is only referred to (copy from here, so many bytes), never contained. Format, all numbers LEB128:
"COP1", then operations until the new file is complete: literal length, those bytes, copy length, copy place as signed distance from the end
of the last copy. Then gzip."""
import base64
import gzip
import hashlib
import json
import sys

KEY = 8  # bytes that are looked up
CANDIDATES = 24  # places kept for each key
SHORTEST = 12  # a shorter copy is not worth its numbers


def leb128(v):
    out = bytearray()
    while v > 127:
        out.append(v & 127 | 128)
        v >>= 7
    out.append(v)
    return bytes(out)


def places(data):
    """where each run of KEY bytes stands, the first ones"""
    index = {}
    for i in range(len(data) - KEY, -1, -1):
        found = index.setdefault(data[i:i + KEY], [])
        if len(found) < CANDIDATES:
            found.append(i)
    return index


def same(a, i, b, k):
    """how far a from i and b from k agree"""
    n, most, step = 0, min(len(a) - i, len(b) - k), 4096
    while step:
        while n + step <= most and a[i + n:i + n + step] == b[k + n:k + n + step]:
            n += step
        step >>= 1
    return n


def operations(old, new):
    """the operations, and how many bytes are copied"""
    index = places(old)
    out = bytearray(b'COP1')
    literal = 0  # where the bytes begin that are not written yet
    last = 0  # the end of the last copy, in old
    i = copied = 0
    while i < len(new):
        best = at = 0
        key = new[i:i + KEY]
        if key != bytes(KEY) or i == literal:  # inside zeros one look is enough
            go_on = last + i - literal
            for place in ([go_on] if go_on < len(old) else []) + index.get(key, []):
                n = same(old, place, new, i)
                if n > best:
                    best, at = n, place
        if best < SHORTEST:
            i += 1
            continue
        distance = at - last
        out += leb128(i - literal) + new[literal:i] + leb128(best)
        out += leb128(distance << 1 if distance >= 0 else (-distance << 1) - 1)
        last = at + best
        copied += best
        i += best
        literal = i
    if literal < len(new):
        out += leb128(len(new) - literal) + new[literal:] + leb128(0)
    return bytes(out), copied


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    old, new = (open(p, 'rb').read() for p in sys.argv[1:3])
    for x in (b'/home/', b'/Users/', b'port_enet_recv'):
        if x in new:
            sys.exit('%s contains %s: a test build, or one with the names of your folders. '
                     'Release only what build.sh makes without TEST and NXDK' % (sys.argv[2], x.decode()))
    steps, copied = operations(old, new)
    packed = gzip.compress(steps, 9, mtime=0)
    info = dict(version=sys.argv[3], from_sha256=hashlib.sha256(old).hexdigest(), from_size=len(old),
                to_sha256=hashlib.sha256(new).hexdigest(), to_size=len(new), data=base64.b64encode(packed).decode())
    with open(sys.argv[4] if len(sys.argv) > 4 else 'patch-data.js', 'w', newline='\n') as f:
        f.write('window.PATCH=' + json.dumps(info) + ';\n')
    print('new file %d bytes: %d copied from the original, %d new; patch %d bytes' % (len(new), copied, len(new) - copied, len(packed)))


main()
