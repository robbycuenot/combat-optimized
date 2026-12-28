#!/usr/bin/env python3
"""Update files for the updater in the game, see docs/updates.md.
  make_update.py key KEY.pem                               a new private key, and src/port/update/key.h with its public half
  make_update.py make KEY.pem patch-data.js BUILD update.bin   BUILD: PORT_BUILD in src/port/system/version.h
The private key never goes into the repository."""
import base64, gzip, hashlib, json, os, re, struct, sys
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import padding, rsa

here = os.path.dirname(os.path.abspath(__file__))
if sys.argv[1] == 'key':
    assert not os.path.exists(sys.argv[2]), 'there is a key already'
    k = rsa.generate_private_key(65537, 3072)
    open(sys.argv[2], 'wb').write(k.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    n = k.public_key().public_numbers().n
    words = lambda v: ', '.join('0x%08x' % (v >> 32 * i & 0xffffffff) for i in range(96))
    open(os.path.join(here, '../src/port/update/key.h'), 'w').write('/* the public key, made by make_update.py */\nstatic const uint32_t KEY_N[96] = {%s};\nstatic const uint32_t KEY_R2[96] = {%s};\n#define KEY_INV 0x%08xu\n' % (words(n), words(pow(2, 6144, n)), -pow(n, -1, 2**32) % 2**32))
else:
    key = serialization.load_pem_private_key(open(sys.argv[2], 'rb').read(), None)
    s = open(sys.argv[3], encoding='utf-8').read(); p = json.loads(s[s.index('{'):s.rindex('}') + 1])
    data = base64.b64decode(p['data']); ops = gzip.decompress(data); build = int(sys.argv[4])
    facts = b'COU1' + struct.pack('<II20s4I', 1, build, p['version'].encode()[:19], p['from_size'], p['to_size'], len(data), len(ops)) + bytes.fromhex(p['from_sha256']) + bytes.fromhex(p['to_sha256']) + hashlib.sha256(data).digest()
    facts = facts.ljust(256, b'\0')
    open(sys.argv[5], 'wb').write(facts + key.sign(facts, padding.PKCS1v15(), hashes.SHA256()) + data)
    print(p['version'], 'build', build, 256 + 384 + len(data), 'bytes')
