"""Compiles the game into out/halo.exe, a PE that mkxbe.py merges into the player's own default.xbe.
Called by build.sh, in the work folder it prepares. Arguments go to the compiler, but for
  -LINK=...   to the linker; the optimiser of -flto=thin runs there
  -SMALL      code that hardly ever runs, by the profile, is made small instead of fast (180 KB less)
  -SMALLSTEP  the files of the game step are made small too
  -HOT=n      only code that runs more than n times per picture is built into its callers without regard to size (1.1)
  -BELOW=n    functions that run at most n times per picture are made small (1.016)
  -TINY=n     and these as small as possible (1/40)"""
import collections
import glob
import json
import os
import re
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

os.chdir(os.environ['HALO_WORK'])
NXDK = os.environ['NXDK']
LLVM = os.path.dirname(sorted(glob.glob('/usr/lib/llvm-*/bin/llvm-nm'))[-1])
sys.path.insert(0, 'halo/tools')
import baserom  # noqa: E402  the decompiled game's own reader

BASE = 0x3C0000  # where our program begins, behind the library sections that are kept
os.makedirs('out', exist_ok=True)
os.makedirs('obj', exist_ok=True)


def run(*command, **more):
    return subprocess.run(command, capture_output=True, text=True, **more)


# ---- three pieces of data the source includes, from the player's file
for name, declaration, address, size in (
        ('sound_dsound_xbox_effects_image', 'static const byte dsound_effects_image[]', 0x1dca38, 0x3a5c),
        ('progress_bar_new_logo', 'byte new_logo[]', 0x210990, 0x67e4),
        ('progress_bar_monk_tone', 'byte compressed_monk_tone[]', 0x217178, 0x47dc)):
    data = baserom.read(Path('retail/default.xbe'), address, size)
    text = declaration + '={' + ','.join(map(str, data)) + '};\n'
    path = 'gen/' + name + '.h'
    if not os.path.exists(path) or open(path).read() != text:
        open(path, 'w').write(text)

# ---- what is compiled, and how
SKIP = re.compile(r'libtiff|ai_debug\.c|tiff_file|linker_common')
# our files that see none of the game's headers
ALONE = ['port/system/kernel_glue.c', 'port/system/log_and_crash.c', 'port/system/frame.c', 'port/system/fast_libc.c',
         'port/chip/corner_lists.c', 'port/chip/d3d_fast.c', 'port/menu/display_settings.c', 'port/menu/first_start.c',
         'port/film/film_play.c', 'port/film/film_make.c', 'port/update/update.c']
project = json.load(open('halo/config/config.json'))['projects'][0]
sources = ['halo/' + o['name'] for o in project['objects'] if o['status'] != 'MISSING' and not SKIP.search(o['name'])]
sources += ['port/system/common_symbols.c'] + ALONE

INCLUDE = []
for folder in project['options']['include_dirs']:
    if not folder.startswith('xbox/'):
        INCLUDE += ['-I', 'halo/' + folder]
INCLUDE += ['-I', '.']  # #include "port/..."

nxdk_folders = [NXDK + '/' + folder for folder in ('lib/xboxrt/libc_extensions', 'lib/pdclib/include',
                                                   'lib/pdclib/platform/xbox/include', 'lib/xboxrt/vcruntime')]
nxdk_folders.append(run('clang', '-print-resource-dir', check=True).stdout.strip() + '/include')


def isystem(folders):
    return [part for folder in folders for part in ('-isystem', folder)]


FLAGS = [
    'clang', '--target=i386-pc-windows-msvc', '-march=pentium3', '-Os', '-std=gnu11',
    '-fms-extensions', '-fms-compatibility', '-fms-compatibility-version=19.00', '-fcommon',
    '-fno-strict-aliasing', '-fwrapv', '-fno-delete-null-pointer-checks', '-fno-omit-frame-pointer',
    '-ffp-contract=off', '-fno-math-errno', '-Xclang', '-disable-lifetime-markers',
    '-ffunction-sections', '-fdata-sections', '-Wno-everything', '-Wbackend-plugin', '-ferror-limit=20', '-nostdinc',
    *isystem(['xdk', 'gen']), '-D__STDC__=1', *isystem(nxdk_folders),
    '-Wno-error', '-Wno-implicit-function-declaration', '-Wno-int-conversion', '-Wno-incompatible-function-pointer-types',
    '-Wno-incompatible-pointer-types', '-Wno-implicit-int', '-Wno-return-type',
    '-DCONFIG_VERSION=2276', '-DVERSION_2276_cache', '-Dxbox', '-D_XBOX',
    '-DPORT_IP=' + os.environ.get('PORT_IP', '0,0,0,0'),
]
OWN = ('-LINK=', '-BELOW=', '-TINY=', '-HOT=')
FLAGS += [a for a in sys.argv[1:] if a not in ('-SMALL', '-SMALLSTEP') and not a.startswith(OWN)]
LINK = [a[len('-LINK='):] for a in sys.argv[1:] if a.startswith('-LINK=')]


def option(name, normal):
    return next((a[len(name) + 2:] for a in sys.argv[1:] if a.startswith('-%s=' % name)), normal)


# ---- code that hardly ever runs is made small. The busy functions stay as they are
def busiest_blocks(profile):
    """how often the busiest block of each function ran; of functions with the same name the busiest one"""
    most = {}
    name = None
    shown = run(LLVM + '/llvm-profdata', 'show', '--all-functions', '--counts', profile, check=True).stdout
    for line in shown.splitlines():
        m = re.match(r'  (\S.*):$', line)
        if m:
            name = m[1].split(';')[-1].split(':')[-1]
            if name.startswith('@'):
                name = name.split('@')[1]
        m = re.match(r'    (?:Block counts: \[(.*)\]|Function count: (\d+))', line)
        if m and name:
            counts = [int(x) for x in (m[1] or m[2] or '').split(',') if x.strip()]
            most[name] = max([most.get(name, 0)] + counts)
    return most


def write_attributes(path, attributes):
    with open(path, 'w') as f:
        for name, words in attributes:
            f.writelines('%s,%s\n' % (name, word) for word in words)


SMALL = HOT = None
if '-SMALL' in sys.argv:
    most = busiest_blocks(next(f[len('-fprofile-use='):] for f in FLAGS if f.startswith('-fprofile-use=')))
    # compiled without the optimiser on purpose (#pragma optimize): the two do not go together
    most.pop('ai_handle_spatial_effect', 0)
    pictures = most['render_frame']
    once = pictures * float(option('BELOW', 1.016))
    tiny = pictures * float(option('TINY', 1 / 40))
    # before the profile is read: only functions without any count, others could lose their profile
    write_attributes('obj/never.csv', [(f, ('optsize', 'minsize')) for f in sorted(most) if not most[f]])
    # after it: no block of these ran more than BELOW times per picture (once, if not given)
    write_attributes('obj/small.csv', [
        (f, ('cold',) if not most[f] else ('optsize', 'minsize') if most[f] <= int(tiny) else ('optsize',))
        for f in sorted(most) if most[f] <= once])
    FLAGS += ['-mllvm', '-forceattrs-csv-path=' + os.path.abspath('obj/never.csv')]
    # The compiler takes as hot what makes up 99 % of all counts. That can reach down to code that runs once per picture, and then
    # nearly all of a picture is built into one function. So hot is only what runs more often
    HOT = '-profile-summary-hot-count=%d' % (pictures * float(option('HOT', 1.1)))
    FLAGS += ['-mllvm', HOT]
    LINK.append('/mllvm:' + HOT)
    SMALL = os.path.abspath('obj/small.csv')
    print('small:', sum(not c for c in most.values()), 'never run,',
          sum(0 < c <= once for c in most.values()), 'at most', option('BELOW', 1.016), 'times per picture')


# ---- compile
# One step of the game runs through so much code that the processor waits for the code itself: small is faster there. Not in the loops
# of the level's collision
STEP = re.compile(r'halo/source/(ai|units|objects|items|game|physics|effects|hs|structures|devices|scenario|camera)/(?!collision_bsp)')


# a function whose branches changed loses its counts in the profile, and the compiler then guesses. Named after the build: time for a new profile
changed = {}


def without(flags, *words):
    return [f for f in flags if not f.startswith(words)]


def compile_file(source):
    object_file = 'obj/' + re.sub(r'[/ ]', '_', source).rsplit('.', 1)[0] + '.obj'
    flags = list(FLAGS)
    more = ['-include', 'pre.h', '-include', 'port/display/widescreen.h']
    if source not in ALONE:
        more += ['-include', 'headers.h']
    if source.endswith('pp'):
        flags.remove('-std=gnu11')
    if '-SMALLSTEP' in sys.argv and STEP.match(source):
        more.append('-Os')
    if source.startswith('port/'):  # kernel_glue.c is where memcpy and memset are made; never optimised together with the game
        more.append('-ffreestanding')
        flags = without(flags, '-flto', '-fprofile')
    if source in ('port/chip/d3d_fast.c', 'port/system/fast_libc.c'):
        more.append('-fomit-frame-pointer')
        flags = without(flags, '-Os', '-fno-omit-frame-pointer')
    if source == 'port/film/film_make.c':
        more += ['-O3', '-ffast-math']
    if re.search(r'memory/zlib/(inf|adler)', source):  # the profile never saw a level copied and had these made small instead of fast
        more += ['-O2', '-fomit-frame-pointer']
        flags = without(flags, '-fno-omit-frame-pointer', '-flto', '-fprofile')
    if 'sound_dsound_xbox' in source and '-DSIM' in flags:  # a test build whose sound code can be replaced
        flags = without(flags, '-flto')
    if 'shell_xbox' in source:
        more.append('-Dmain=halo_main')
    done = run(*flags, *INCLUDE, *more, '-c', source, '-o', object_file)
    for name, count in re.findall(r'hash mismatch\) (\S+) Hash = \d+ up to (\d+) count', done.stderr):
        if int(count):
            changed[name] = int(count)
    if SMALL and not done.returncode and '-flto=thin' in flags:
        done = run(LLVM + '/opt', '-passes=forceattrs', '-forceattrs-csv-path=' + SMALL, HOT, '-module-summary', '-module-hash',
                   object_file, '-o', object_file)
    return source, done.returncode, done.stderr, object_file


results = list(ThreadPoolExecutor(12).map(compile_file, sources))
failed = [r for r in results if r[1]]
print('compiled', len(results) - len(failed), '/', len(results))
for source, _, errors, _ in failed:
    print(source, '\n'.join(line for line in errors.splitlines() if 'error:' in line)[:900])
if failed:
    sys.exit('error: %d files do not compile' % len(failed))
objects = [r[3] for r in results]
if changed:
    print('%d busy functions changed since the profile was recorded and lost their counts:' % len(changed),
          ', '.join(sorted(changed, key=lambda name: -changed[name])[:12]))

# ---- the updater and its libraries: in sections of their own, .upd*, which are in memory only while its page is open
UPDATER = ['port/update/' + f for f in ('work.c', 'network.c', 'patch.c')]
LWIP, TLS, ZLIB = NXDK + '/lib/net/lwip/src', 'opence/port/third_party/mbedtls', 'opence/port/third_party/zlib'
UPDATER += [LWIP + '/core/%s.c' % f for f in ('init', 'def', 'dns', 'inet_chksum', 'ip', 'mem', 'memp', 'netif', 'pbuf', 'tcp', 'tcp_in',
                                              'tcp_out', 'timeouts', 'udp', 'ipv4/dhcp', 'ipv4/etharp', 'ipv4/icmp', 'ipv4/ip4',
                                              'ipv4/ip4_addr', 'ipv4/ip4_frag')]
UPDATER += [LWIP + '/netif/ethernet.c', *(ZLIB + '/%s.c' % f for f in ('inflate', 'inffast', 'inftrees', 'adler32', 'crc32', 'zutil'))]
UPDATER += sorted(glob.glob(TLS + '/library/*.c'))
# the target "gnu" keeps strings and constants private to each file. With "msvc" the game could be given the updater's copy of one
UPDATER_FLAGS = ['clang', '--target=i386-pc-windows-gnu', '-march=pentium3', '-Os', '-std=gnu11', '-ffreestanding', '-fno-common',
                 '-ffunction-sections', '-fdata-sections', '-fno-asynchronous-unwind-tables', '-fno-strict-aliasing', '-fwrapv',
                 '-fomit-frame-pointer', '-mno-stack-arg-probe', '-fms-extensions', '-w', '-nostdinc', '-U_WIN32', '-U__MINGW32__', '-DZ_SOLO', '-DZ_PREFIX', '-Dz_errmsg=update_z_errmsg',
                 '-DMBEDTLS_CONFIG_FILE="tls_config.h"', '-Iport/update', '-I.', '-I' + LWIP + '/include', '-I' + TLS + '/include',
                 '-I' + TLS + '/library', '-I' + ZLIB, *isystem(nxdk_folders), *os.environ.get('UPDATE_TEST', '').split()]
SECTIONS = {'.text': '.updc', '.rdata': '.updr', '.data': '.updd', '.bss': '.updz'}


def rename_sections(path):
    data = bytearray(open(path, 'rb').read())
    count, symbols_at, symbols = struct.unpack_from('<H', data, 2)[0], *struct.unpack_from('<II', data, 8)
    for at in range(20, 20 + 40 * count, 40):
        name = bytes(data[at:at + 8]).rstrip(b'\0').decode()
        if name[0] == '/':
            name = data[symbols_at + 18 * symbols + int(name[1:]):].split(b'\0')[0].decode()
        name = SECTIONS.get(name.split('$')[0])
        if name:
            data[at:at + 8] = name.encode().ljust(8, b'\0')
    open(path, 'wb').write(data)


def compile_updater(source):
    object_file = 'obj/upd_' + os.path.basename(source)[:-2] + '.obj'
    more = ['-O2'] if source.endswith(('patch.c', 'inffast.c', 'bignum_core.c', 'chacha20.c', 'poly1305.c')) else []
    done = run(*UPDATER_FLAGS, *more, '-c', source, '-o', object_file)
    if not done.returncode:
        rename_sections(object_file)
    return source, done.returncode, done.stderr, object_file


results = list(ThreadPoolExecutor(12).map(compile_updater, UPDATER))
for source, _, errors, _ in [r for r in results if r[1]]:
    print(source, '\n'.join(line for line in errors.splitlines() if 'error:' in line)[:600])
if any(r[1] for r in results):
    sys.exit('error: the updater does not compile')
objects += [r[3] for r in results]

# ---- what our program uses and does not have, it finds in the libraries of the player's file, at a fixed address
LIBRARY = json.load(open('libsyms.json'))
LIBRARY.update({
    # these four are new in the list of kernel functions, see mkxbe.py
    '__imp__MmIsAddressValid@4': 0x1d6610,
    '__imp__XeImageFileName': 0x1d6614,
    '__imp__HalReadSMBusValue@16': 0x1d6618,
    '__imp__HalWriteSMBusValue@16': 0x1d661c,
    # found by hand
    '_D3DDevice_CreateTexture@28': 0x180e60,
    '_D3DDevice_GetDeviceCaps@4': 0x180e40,
    '_XInitDevices@8': 0x1cfd15,
    '_DirectSoundGetStreamVoiceStatus@4': 0x19c5e7,
    '_DirectSoundStopStream@4': 0x19c5ff,
    '_XPhysicalFree@4': 0x156ad,
    '_XFindNextSaveGame@8': 0x145b5,
    '_XFindClose@4': 0x145fc,
    '_XNetCreateKey@8': 0x1af3e0,
    '_XNetRegisterKey@8': 0x1af420,
    '_XNetUnregisterKey@4': 0x1af437,
    '_XNetRandom@8': 0x1af44e,
    '_XNetXnAddrToInAddr@12': 0x1af471,
    '_XNetGetTitleXnAddr@4': 0x1af488,
    '_WSAGetLastError@0': 0x1af688,
    '___WSAFDIsSet@8': 0x1af68d,
})
# the linker asks for these itself, after the optimiser
COMPILER_HELPERS = ('__except_handler3', '__chkstk', '__ftol2', '__aulldiv', '__allmul', '__alldiv', '__aullrem', '__allrem',
                    '__allshl', '__aullshr', '__allshr', '__fltused')

symbols = collections.defaultdict(set)
for line in run(LLVM + '/llvm-nm', '-g', '--no-sort', '-A', *objects).stdout.splitlines():
    m = re.match(r'\S+?:\s+(?:[0-9a-f]+)?\s*([A-Za-z])\s+(\S+)', line)
    if m:
        symbols['wanted' if m[1] in 'Uw' else 'ours'].add(m[2])
missing = symbols['wanted'] - symbols['ours']
bound = {s: a for s, a in LIBRARY.items() if s in missing or s.startswith('__imp__')}
bound.update({s: LIBRARY[s] for s in COMPILER_HELPERS if s in LIBRARY and s not in symbols['ours']})
for s in missing:  # kernel functions go through the original's list of them
    if s not in bound and '__imp_' + s in LIBRARY:
        print('note: direct kernel call', s)
with open('out/abs.s', 'w') as f:
    f.writelines('.globl "%s"\n.set "%s", %#x\n' % (s, s, a) for s, a in sorted(bound.items()))
run('clang', '--target=i386-pc-windows-msvc', '-c', 'out/abs.s', '-o', 'out/abs.obj', check=True)
json.dump(bound, open('out/bound.json', 'w'), indent=0)

# ---- link
open('out/rsp', 'w').write('\n'.join(objects + ['out/abs.obj']))
if os.path.exists('out/halo.exe'):
    os.remove('out/halo.exe')  # a failed link must not leave the old program
linked = run('lld-link', '/nologo', '/entry:port_main', '/subsystem:console', '/base:%#x' % BASE, '/fixed', '/safeseh:no',
             '/alternatename:?error@@YAXFPBDZZ=_error', '/include:@port_enet_recv@16', '/include:_port_xdk_hooks', '/opt:ref', '/opt:noicf',
             '/nodefaultlib', '/out:out/halo.exe', '/map:out/halo.map', '/errorlimit:0', *LINK, '@out/rsp',
             NXDK + '/lib/libpdclib.lib', NXDK + '/lib/libxboxrt.lib')
undefined = re.findall(r'undefined symbol: (.*)', linked.stderr)
print('taken from the libraries:', len(bound), '| undefined:', len(undefined))
for s in undefined[:70]:
    print('  undefined symbol:', s)
others = [line for line in linked.stderr.splitlines() if 'error' in line and 'undefined symbol' not in line]
print('\n'.join(others[:15]))
if linked.returncode:
    sys.exit('error: linking failed')
