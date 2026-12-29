"""mkxbe.py out/halo.exe NEW.xbe: puts the compiled game and the library sections of the player's own default.xbe together.
Called by build.sh in the work folder; reads retail/default.xbe, out/halo.map and out/bound.json"""
import hashlib
import json
import re
import struct
import sys
from collections import namedtuple

HEAD = 0x10000  # where the head of an XBE lies in memory
LIST_ENTRY = 0x38  # bytes of a section in the head's list: nine numbers, then the SHA-1 of the content
KERNEL_KEY = 0x5B6D40B6  # the address of the list of kernel functions is stored XOR this

# raw: what the file holds; size: in memory
Section = namedtuple('Section', 'name flags address size raw')

old = open('retail/default.xbe', 'rb').read()
program = open(sys.argv[1], 'rb').read()
link_map = open('out/halo.map').read()


def number(data, at):
    return struct.unpack_from('<I', data, at)[0]


def digest(raw):
    return hashlib.sha1(struct.pack('<I', len(raw)) + raw).digest()


def in_map(symbol):
    """the address of one of our own symbols, None if the program does not have it"""
    m = re.search(re.escape(symbol) + r'\s+([0-9a-f]{8,16})', link_map)
    return m and int(m[1], 16)


# ---- the sections of the player's file
original = {}
section_count, section_list = number(old, 0x11c), number(old, 0x120) - HEAD
for at in range(section_list, section_list + section_count * LIST_ENTRY, LIST_ENTRY):
    flags, address, size, file_at, file_size, name_at = struct.unpack_from('<6I', old, at)
    name = old[name_at - HEAD:].split(b'\0')[0].decode()
    raw = old[file_at:file_at + file_size]
    assert digest(raw) == old[at + 0x24:at + LIST_ENTRY], ('digest', name)
    original[name] = Section(name, flags, address, size, raw)
print('digests of the original verified:', section_count)

# ---- the sections of our program, their names with an H in front. Flags: 1 may be written, 2 loaded at the start, 4 code
PROGRAM_FLAGS = {'.text': 0x16, '.rdata': 6, '.filmc': 0x14, '.filmr': 4, '.filmd': 5, '.filmz': 5,  # .film*: loaded when needed
                 '.updc': 0x14, '.updr': 4, '.updd': 5, '.updz': 5}  # .upd*: the updater, the same
pe = number(program, 0x3c)
pe_count, optional_size = struct.unpack_from('<H', program, pe + 6)[0], struct.unpack_from('<H', program, pe + 20)[0]
base = number(program, pe + 24 + 28)
entry = base + number(program, pe + 24 + 16)
ours = []
for i in range(pe_count):
    name, size, address, file_size, file_at = struct.unpack_from('<8sIIII', program, pe + 24 + optional_size + i * 40)
    name = name.rstrip(b'\0').decode()
    if name != '.reloc':
        ours.append(Section('H' + name[1:], PROGRAM_FLAGS.get(name, 7), base + address, size,
                            program[file_at:file_at + min(file_size, size)]))

# ---- what is kept of the original: the libraries, not the old game
kept = []


def keep(name, start, end, source, before=b'', zeros=0):
    """a part of an old section as one of its own; before: new bytes in front, inside start..end; zeros: bytes more in memory"""
    s = original[source]
    at = start + len(before) - s.address
    raw = before + s.raw[at:at + end - start - len(before)]
    kept.append(Section(name, {'.text': 0x16, '.rdata': 6, '.data': 7}[source], start,
                        end - start + zeros, raw or bytes(16)))


# four more kernel functions in front of the original's list: MmIsAddressValid, XeImageFileName, HalReadSMBusValue, HalWriteSMBusValue
KERNEL_LIST, NEW_KERNEL_LIST = 0x1d6620, 0x1d6610
MORE_KERNEL = struct.pack('<4I', *(0x80000000 | n for n in (174, 326, 45, 50)))

keep('.text', 0x12000, 0x25000, '.text')
keep('.textb', 0x180000, 0x180e40, '.text')
for section in original.values():
    if section.name == '.rdata':
        keep('.rdata', NEW_KERNEL_LIST, 0x1dd000, '.rdata', MORE_KERNEL)
        keep('.rdatab', 0x1f0000, 0x1f1248, '.rdata', zeros=8)
    elif section.name == '.data':
        keep('.data', 0x1f1260, 0x1f4000, '.data')
        keep('.datab', 0x25f000, 0x271000, '.data')
        keep('.datac', 0x2f9000, 0x2fe000, '.data')
    elif section.name != '.text':
        kept.append(section)


# ---- changes in the libraries
def patch(address, expected, new, what):
    """puts new in place of the bytes expected at address, which must be there"""
    for i, s in enumerate(kept):
        if s.address <= address < s.address + len(s.raw):
            at = address - s.address
            found = s.raw[at:at + len(expected)]
            assert found == expected, (what, hex(address), found.hex())
            kept[i] = s._replace(raw=s.raw[:at] + new + s.raw[at + len(new):])
            return
    sys.exit('error: %s: nothing at %#x' % (what, address))


def branch(opcode, address, target):
    return bytes([opcode]) + struct.pack('<i', target - address - 5)


CALL, JUMP, NOTHING = 0xe8, 0xe9, b'\x90'

# the start of the program calls ours instead of the old main
patch(0x15cb1, branch(CALL, 0x15cb1, 0x56960), branch(CALL, 0x15cb1, entry), 'start')

# the interrupt's call to CXnEnet::EnetRecv goes to port/system/frame.c first, for the updater (and the test build's debug link)
patch(0x1b366b, branch(CALL, 0x1b366b, 0x1b404b), branch(CALL, 0x1b366b, in_map('port_enet_recv@16')), 'network')

# LoadHRTFFilter asked the sound chip for room before each of 16 words, a slow read every time: ask once for 24 free words (of 32), then
# send them all
patch(0x19704a, bytes.fromhex('833d100082fe04'), bytes.fromhex('833d100082fe60'), 'sound filter')
patch(0x197097, bytes.fromhex('833d100082fe0472f7'), NOTHING * 9, 'sound filter')

# Direct3D asks where the chip reads. When that is outside its own stream it is in a kept list (port/chip/corner_lists.c): four places
where = in_map('_port_where')
for address, expected in ((0x18804a, '8b89040400008b814c320000'), (0x18807b, '8b81040400008b804c320000'),
                          (0x18847f, '8b86040400008b804c320000'), (0x188539, '8b86040400008b804c320000')):
    patch(address, bytes.fromhex(expected + '83e0fe0d00000080'), branch(CALL, address, where) + NOTHING * 15, 'read position')

# faster versions of library functions: a jump over the start of the old one. The table is port_xdk_hooks in port/chip/d3d_fast.c: old
# address, ours, the first four bytes that are expected; it ends with a 0
hooks = in_map('_port_xdk_hooks')
table = next(s.raw[hooks - s.address:] for s in ours if s.address <= hooks < s.address + len(s.raw))
count = 0
while number(table, count * 12):
    address, target, expected = struct.unpack_from('<3I', table, count * 12)
    patch(address, struct.pack('<I', expected), branch(JUMP, address, target), 'function')
    count += 1
print('library functions replaced:', count)

# MakeSpace starts the chip twice in a row at the same place (SetFence has just done it): once is enough
patch(0x1885a1, branch(CALL, 0x1885a1, 0x188180), NOTHING * 5, 'MakeSpace')

# ---- all sections by address; the intro film's motion comes last. It is read from the file by port/menu/first_start.c, never loaded
motion = open('port/film/film_motion.tab', 'rb').read()
last = max(s.address + s.size for s in ours)
out = sorted(kept + ours + [Section('FILMTAB', 4, last + 0xfff & ~0xfff, len(motion), motion)], key=lambda s: s.address)
for a, b in zip(out, out[1:]):
    assert a.address + a.size <= b.address, ('sections overlap', a.name, b.name)


def is_there(address):
    return any(s.address <= address < s.address + s.size for s in out)


for symbol, address in json.load(open('out/bound.json')).items():
    assert is_there(address), ('used, but not in a section that is kept', symbol, hex(address))
data = original['.data']
for address in range(0x1f1260, 0x1f1290, 4):  # functions the C library calls at the start
    function = number(data.raw, address - data.address)
    assert function in (0, 0xffffffff) or is_there(function), ('start table', hex(address), hex(function))

# ---- the head: the original's up to its list of sections, then a new list, counters of shared pages, names
head = bytearray(old[:number(old, 0x108)])
# Only here do the printings of the disc differ: signature of the head; date, version and alternate keys of the certificate. The new program
# needs none of them (its signature could not be right anyway). Empty, it is the same whichever of them it is made from
certificate = number(old, 0x118) - HEAD
for at, size in ((4, 256), (certificate + 4, 4), (certificate + 0xac, 4), (certificate + 0xd0, 256)):
    head[at:at + size] = bytes(size)
head += bytes(-len(head) % 16)
list_at = len(head)
head += bytes(len(out) * LIST_ENTRY)
counters_at = len(head)
head += bytes(2 * (len(out) + 1))
assert number(head, 0x158) ^ KERNEL_KEY == KERNEL_LIST
struct.pack_into('<I', head, 0x158, NEW_KERNEL_LIST ^ KERNEL_KEY)
names_at = []
for s in out:
    names_at.append(len(head))
    head += s.name.encode() + b'\0'
head += bytes(-len(head) % 16)
head_size = len(head)
assert head_size <= 0x2000

new = head + bytes(0x2000 - head_size)
counter = 0  # one per boundary between sections; neighbours on the same page share it
page = None
for i, s in enumerate(out):
    first_page, last_page = s.address >> 12, s.address + s.size - 1 >> 12
    if page is not None and page != first_page:
        counter += 1
    first_counter = counter
    if first_page != last_page:
        counter += 1
    page = last_page
    at = list_at + i * LIST_ENTRY
    struct.pack_into('<9I', new, at, s.flags, s.address, s.size, len(new), len(s.raw), HEAD + names_at[i], 0,
                     HEAD + counters_at + 2 * first_counter, HEAD + counters_at + 2 * counter)
    new[at + 0x24:at + LIST_ENTRY] = digest(s.raw)
    new += s.raw
    new += bytes(-len(new) % 0x1000)
end = max(s.address + s.size for s in out)
struct.pack_into('<2I', new, 0x108, head_size, (end + 31 & ~31) - HEAD)
struct.pack_into('<2I', new, 0x11c, len(out), HEAD + list_at)
open(sys.argv[2], 'wb').write(new)

print('entry %#x sections %d header %#x image end %#x loaded %.2f MB (retail %.2f MB) file %d' % (
    entry, len(out), head_size, end, sum(s.size for s in out) / 1e6, sum(s.size for s in original.values()) / 1e6, len(new)))
for s in out:
    print('%-9s %06x-%06x flags %02x' % (s.name, s.address, s.address + s.size, s.flags))
