#!/usr/bin/env python3
"""Update files for the updater in the game, see docs/updates.md.
  make_update.py key KEY.pub                               src/port/update/key.h from the public half (ssh-rsa, 3072 bits)
  make_update.py make KEY.pem patch-data.js update.bin   the version comes from patch-data.js
  make_update.py site SITE update.bin...                    for the page: SITE/update-VERSION.bin of each, SITE/versions.bin, their heads, and SITE/versions.js
KEY.pem - reads the private key from standard input, so that it is never a file:
  op read "op://VAULT/ITEM/private key" | make_update.py make - patch-data.js update.bin
windows:NAME instead of KEY.pem signs with the key of that name in the key store of the Windows user, which does not give it out again.
The private key never goes into the repository."""
import base64, gzip, hashlib, json, os, re, struct, sys

here = os.path.dirname(os.path.abspath(__file__))
if sys.argv[1] == 'site': # needs no key: each head is signed already
    all = sorted((open(f, 'rb').read() for f in sys.argv[3:]), key=lambda b: -struct.unpack_from('<I', b, 8)[0])
    for b in all:
        version = b[12:32].rstrip(b'\0').decode(); assert b[:4] == b'COU1' and re.fullmatch(r'\d+\.\d+\.\d+', version)
        open(os.path.join(sys.argv[2], 'update-%s.bin' % version), 'wb').write(b); print('update', version, len(b), 'bytes')
    if all: open(os.path.join(sys.argv[2], 'versions.bin'), 'wb').write(b''.join(b[:640] for b in all))
    open(os.path.join(sys.argv[2], 'versions.js'), 'w').write('window.VERSIONS=%s;\n' % json.dumps([b[12:32].rstrip(b'\0').decode() for b in all])) # for the choice on the page
    sys.exit()
from cryptography.hazmat.primitives import hashes, serialization
class WindowsKey:
    def __init__(self, name): self.name = name
    def sign(self, data, padding, digest):
        import subprocess
        script = """$k = [Security.Cryptography.CngKey]::Open($env:KEY_NAME, [Security.Cryptography.CngProvider]::MicrosoftSoftwareKeyStorageProvider)
$r = [Security.Cryptography.RSACng]::new($k)
[Convert]::ToBase64String($r.SignHash([Convert]::FromHexString($env:KEY_HASH), 'SHA256', [Security.Cryptography.RSASignaturePadding]::Pkcs1))"""
        out = subprocess.run(['pwsh', '-NoProfile', '-NonInteractive', '-Command', script], check=True, capture_output=True, text=True,
            env={**os.environ, 'KEY_NAME': self.name, 'KEY_HASH': hashlib.sha256(data).hexdigest()}).stdout
        return base64.b64decode(out.strip())
from cryptography.hazmat.primitives.asymmetric import padding
if sys.argv[1] == 'key':
    k = serialization.load_ssh_public_key(open(sys.argv[2], 'rb').read()); assert k.key_size == 3072
    n = k.public_numbers().n
    words = lambda v: ', '.join('0x%08x' % (v >> 32 * i & 0xffffffff) for i in range(96))
    open(os.path.join(here, '../src/port/update/key.h'), 'w').write('/* the public key, made by make_update.py */\nstatic const uint32_t KEY_N[96] = {%s};\nstatic const uint32_t KEY_R2[96] = {%s};\n#define KEY_INV 0x%08xu\n' % (words(n), words(pow(2, 6144, n)), -pow(n, -1, 2**32) % 2**32))
else:
    key = WindowsKey(sys.argv[2][8:]) if sys.argv[2].startswith('windows:') else serialization.load_pem_private_key(sys.stdin.buffer.read() if sys.argv[2] == '-' else open(sys.argv[2], 'rb').read(), None)
    s = open(sys.argv[3], encoding='utf-8').read(); p = json.loads(s[s.index('{'):s.rindex('}') + 1])
    data = base64.b64decode(p['data']); ops = gzip.decompress(data); major, minor, repair = map(int, p['version'].split('.')); build = minor * 100 + repair # PORT_BUILD in src/port/system/version.h
    assert major == 0 and repair < 100
    facts = b'COU1' + struct.pack('<II20s4I', 1, build, p['version'].encode()[:19], p['from_size'], p['to_size'], len(data), len(ops)) + bytes.fromhex(p['from_sha256']) + bytes.fromhex(p['to_sha256']) + hashlib.sha256(data).digest()
    also = p.get('from_also', []); assert len(also) <= 3; facts += b''.join(map(bytes.fromhex, also)) # other printings that give the same file
    facts = facts.ljust(256, b'\0')
    open(sys.argv[4], 'wb').write(facts + key.sign(facts, padding.PKCS1v15(), hashes.SHA256()) + data)
    print(p['version'], 'build', build, 256 + 384 + len(data), 'bytes')
