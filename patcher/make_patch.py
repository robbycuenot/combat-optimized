#!/usr/bin/env python3
"""Makes the patch the web page applies:  make_patch.py original.xbe new.xbe version [patch-data.js]
What the new file shares with the original is only referred to (copy from here, so many bytes), never contained. Format, all numbers LEB128:
"COP1", then operations: literal length, those bytes, copy length, copy place as signed distance from the end of the last copy; until the new file is complete. Then gzip."""
import sys,gzip,hashlib,base64,json
A,B=(open(p,'rb').read() for p in sys.argv[1:3]); version=sys.argv[3]; out=sys.argv[4] if len(sys.argv)>4 else 'patch-data.js'
for x in (b'/home/',b'/Users/',b'port_enet_recv'):
    if x in B: sys.exit('%s contains %s: a test build, or one with the names of your folders. Release only what build.sh makes without TEST and NXDK'%(sys.argv[2],x.decode()))
K=8; index={}
for i in range(len(A)-K,-1,-1):
    k=A[i:i+K]; l=index.get(k)
    if l is None: index[k]=[i]
    elif len(l)<24: l.append(i)
def num(v):
    r=bytearray()
    while v>127: r.append(v&127|128); v>>=7
    r.append(v); return bytes(r)
def same(a,b):              # how far A from a and B from b agree
    n=0; m=min(len(A)-a,len(B)-b); s=4096
    while s:
        while n+s<=m and A[a+n:a+n+s]==B[b+n:b+n+s]: n+=s
        s>>=1
    return n
ops=bytearray(); lit=0; i=0; last=0; copied=0; literal=0
def put(copy,at):
    global last
    ops.extend(num(i-lit)); ops.extend(B[lit:i]); ops.extend(num(copy))
    if copy: d=at-last; ops.extend(num(d<<1 if d>=0 else (-d<<1)-1)); last=at+copy
while i<len(B):
    best=0; at=0; k=B[i:i+K]
    if k!=bytes(K) or i==lit:
        for a in ([last+i-lit] if last+i-lit<len(A) else [])+index.get(k,[]):
            n=same(a,i)
            if n>best: best,at=n,a
    if best>=12: put(best,at); literal+=i-lit; copied+=best; i+=best; lit=i
    else: i+=1
if lit<len(B): literal+=i-lit; put(0,0)
z=gzip.compress(b'COP1'+bytes(ops),9,mtime=0); sha=lambda x:hashlib.sha256(x).hexdigest()
info=dict(version=version,from_sha256=sha(A),from_size=len(A),to_sha256=sha(B),to_size=len(B))
open(out,'w',newline='\n').write('window.PATCH='+json.dumps(info)[:-1]+', "data": "'+base64.b64encode(z).decode()+'"};\n')
print('new file %d bytes: %d copied from the original, %d new; patch %d bytes'%(len(B),copied,literal,len(z)))
