#!/usr/bin/env python3
"""Shows whether two builds are the same program:  compare_programs.py OLD NEW
Both are folders with a halo.exe and its halo.map, as build.sh leaves them in WORK/out. First byte by byte; if that differs, function by
function without the addresses inside the program, so that code which only moved counts as alike."""
import collections
import re
import struct
import sys


def sections(folder):
    """first and last address of the program, and {name: (address, content)}"""
    exe = open(folder + '/halo.exe', 'rb').read()
    pe = struct.unpack_from('<I', exe, 0x3c)[0]
    count, optional = struct.unpack_from('<H', exe, pe + 6)[0], struct.unpack_from('<H', exe, pe + 20)[0]
    base, size = struct.unpack_from('<I', exe, pe + 24 + 28)[0], struct.unpack_from('<I', exe, pe + 24 + 56)[0]
    found = {}
    for i in range(count):
        name, in_memory, address, in_file, at = struct.unpack_from('<8sIIII', exe, pe + 24 + optional + 40 * i)
        found[name.rstrip(b'\0').decode()] = (base + address, exe[at:at + min(in_file, in_memory)])
    return (base, base + size), found


def functions(folder, address, code):
    """{name: [code of each function with that name]}, without the filling behind it"""
    symbols = re.finditer(r'^\s*\d+:[0-9a-fA-F]+\s+(\S+)\s+([0-9a-fA-F]{8,16})\s', open(folder + '/halo.map', errors='replace').read(), re.M)
    starts = sorted({(int(m[2], 16) - address, re.sub(r'\.llvm\.\d+', '', m[1])) for m in symbols})
    starts = [s for s in starts if 0 <= s[0] < len(code)]
    found = collections.defaultdict(list)
    for (start, name), (end, _) in zip(starts, starts[1:] + [(len(code), '')]):
        found[name].append(code[start:end].rstrip(b'\xcc\x90'))
    return found


def alike(a, b, range_a, range_b):
    """the same bytes, apart from addresses inside the program and distances of calls and jumps"""
    if len(a) != len(b):
        return False
    i = 0
    while i < len(a):
        if a[i] == b[i]:
            i += 1
            continue
        for k in range(i, max(-1, i - 4), -1):  # the number that differs may begin up to 3 bytes earlier
            if k + 4 > len(a):
                continue
            x, y = struct.unpack_from('<I', a, k)[0], struct.unpack_from('<I', b, k)[0]
            address = range_a[0] <= x < range_a[1] and range_b[0] <= y < range_b[1]
            call = k > 0 and a[k - 1] in (0xe8, 0xe9)
            jump = k > 1 and a[k - 2] == 0x0f and a[k - 1] >> 4 == 8
            if address or call or jump:
                i = k + 4
                break
        else:
            return False
    return True


def main(old, new):
    range_a, a = sections(old)
    range_b, b = sections(new)
    for name in sorted(set(a) | set(b)):
        print('%-8s %s' % (name, 'the same' if a.get(name) == b.get(name) else 'DIFFERENT'))
    if a == b:
        print('the same program')
        return 0
    f, g = functions(old, *a['.text']), functions(new, *b['.text'])
    both = sorted(set(f) & set(g))
    different = [n for n in both if len(f[n]) != len(g[n]) or not all(alike(x, y, range_a, range_b) for x, y in zip(f[n], g[n]))]
    print('functions: %d alike, %d different, only old %d, only new %d' % (
        len(both) - len(different), len(different), len(set(f) - set(g)), len(set(g) - set(f))))
    for n in different[:60]:
        print('   different:', n)
    for n in sorted(set(f) ^ set(g))[:60]:
        print('   only %s:' % ('old' if n in f else 'new'), n)
    return 1


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
