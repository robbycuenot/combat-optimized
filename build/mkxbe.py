# Merge out/halo.exe (recompiled game) with the library sections of the player's own default.xbe
import struct,hashlib,json,re,sys
D=open('retail/default.xbe','rb').read(); B=0x10000
u=lambda o:struct.unpack_from('<I',D,o)[0]
nsec,tab=u(0x11c),u(0x120)-B; S=[]
for i in range(nsec):
    f=list(struct.unpack_from('<9I',D,tab+i*0x38)); dg=D[tab+i*0x38+0x24:tab+i*0x38+0x38]; nm=D[f[5]-B:].split(b'\0')[0].decode()
    raw=D[f[3]:f[3]+f[4]]; assert hashlib.sha1(struct.pack('<I',len(raw))+raw).digest()==dg,('digest formula',nm); S.append((nm,f,raw))
print('retail digests verified:',nsec)
E=open(sys.argv[1] if len(sys.argv)>1 else 'out/halo.exe','rb').read(); pe=struct.unpack_from('<I',E,0x3c)[0]; opt=pe+24
npe,szo=struct.unpack_from('<H',E,pe+6)[0],struct.unpack_from('<H',E,pe+20)[0]; entry,base=struct.unpack_from('<I',E,opt+16)[0],struct.unpack_from('<I',E,opt+28)[0]
entry+=base; new=[]
for i in range(npe):
    nm,vs,rva,rs,ro=struct.unpack_from('<8sIIII',E,opt+szo+i*40); nm=nm.rstrip(b'\0').decode(); raw=E[ro:ro+min(rs,vs)]
    if nm in('.reloc',): continue
    new.append(('H'+nm[1:],base+rva,vs,raw,{'.film'+k:v for k,v in(('c',0x14),('r',4),('d',5),('z',5))}[nm] if nm[:5]=='.film' else 0x16 if nm=='.text' else 6 if nm=='.rdata' else 7))
R=lambda nm:next((f,raw) for n,f,raw in S if n==nm)
def cut(nm,a,b):
    f,raw=R(nm); o=a-f[1]; r=raw[o:o+(b-a)]; return bytearray(r) if r else bytearray(16)
out=[]   # name, flags, va, vsize, raw
def add(nm,fl,a,b,raw): out.append((nm,fl,a,b-a,bytes(raw)))
t1=cut('.text',0x12000,0x25000); CALL=0x15cb1-0x12000
assert t1[CALL]==0xE8 and struct.unpack_from('<i',t1,CALL+1)[0]+0x15cb6==0x56960
struct.pack_into('<i',t1,CALL+1,entry-0x15cb6)
add('.text',0x16,0x12000,0x25000,t1); add('.textb',0x16,0x180000,0x180e40,cut('.text',0x180000,0x180e40))
for n,f,raw in S:
    if n=='.rdata': add('.rdata',6,0x1d6610,0x1dd000,struct.pack('<4I',0x80000000|174,0x80000000|326,0x80000000|45,0x80000000|50)+cut(n,0x1d6620,0x1dd000));   # four more kernel imports before the game's list: MmIsAddressValid, XeImageFileName, HalReadSMBusValue, HalWriteSMBusValue
    if n=='.rdata': add('.rdatab',6,0x1f0000,0x1f1250,cut(n,0x1f0000,0x1f1248))
    elif n=='.data':
        add('.data',7,0x1f1260,0x1f4000,cut(n,0x1f1260,0x1f4000)); add('.datab',7,0x25f000,0x271000,cut(n,0x25f000,0x271000)); add('.datac',7,0x2f9000,0x2fe000,cut(n,0x2f9000,0x2fe000))
    elif n!='.text': out.append((n,f[0],f[1],f[2],raw))
# receive hook of the debug link: the interrupt's call to CXnEnet::EnetRecv goes to port_enet_recv first
import re as _re
hook=_re.search(r'port_enet_recv@16\s+([0-9a-f]{8,16})',open('out/halo.map').read()); hook=hook and int(hook[1],16)      # not there in the build for players
for i,(n_,f_,va_,vs_,raw_) in enumerate(out):
    if not hook: break
    if va_<=0x1b366b<va_+vs_:
        b_=bytearray(raw_); o_=0x1b366b-va_; assert b_[o_]==0xE8 and struct.unpack_from('<i',b_,o_+1)[0]+0x1b3670==0x1b404b; struct.pack_into('<i',b_,o_+1,hook-0x1b3670); out[i]=(n_,f_,va_,vs_,bytes(b_)); print('receive hook',hex(hook)); break
else: raise SystemExit('network code not found')
# LoadHRTFFilter asked the sound chip for room before each of 16 words, a slow read every time: ask once for 24 free words (of 32), then send them all
for i,(n_,f_,va_,vs_,raw_) in enumerate(out):
    if va_<=0x19704a<va_+vs_:
        b_=bytearray(raw_); o_=0x19704a-va_; assert b_[o_:o_+7]==bytes.fromhex('833d100082fe04') and b_[o_+0x4d:o_+0x56]==bytes.fromhex('833d100082fe0472f7'),b_[o_:o_+0x56].hex()
        b_[o_+6]=0x60; b_[o_+0x4d:o_+0x56]=b'\x90'*9; out[i]=(n_,f_,va_,vs_,bytes(b_)); print('sound filter patched'); break
else: raise SystemExit('sound library not found')
# Direct3D asks where the chip reads. When that is outside its own stream it is in a kept list (port/chip/corner_lists.c): four places
where=int(_re.search(r'_port_where\s+([0-9a-f]{8,16})',open('out/halo.map').read())[1],16); done_=0
for i,(n_,f_,va_,vs_,raw_) in enumerate(out):
    b_=bytearray(raw_)
    for a_,old_ in((0x18804a,'8b89040400008b814c320000'),(0x18807b,'8b81040400008b804c320000'),(0x18847f,'8b86040400008b804c320000'),(0x188539,'8b86040400008b804c320000')):
        if va_<=a_<va_+vs_:
            o_=a_-va_; assert b_[o_:o_+20]==bytes.fromhex(old_+'83e0fe0d00000080'),(hex(a_),b_[o_:o_+20].hex()); b_[o_:o_+20]=b'\xe8'+struct.pack('<i',where-a_-5)+b'\x90'*15; done_+=1
    out[i]=(n_,f_,va_,vs_,bytes(b_))
assert done_==4; print('read position patched',hex(where))
# faster versions of Direct3D functions: a jump over the start of the old one (table in port/chip/d3d_fast.c)
hooks=int(_re.search(r'_port_xdk_hooks\s+([0-9a-f]{8,16})',open('out/halo.map').read())[1],16); at_=lambda a:next(raw[a-va:] for nm,va,vs,raw,fl in new if va<=a<va+len(raw)); T_=at_(hooks); k_=0
while struct.unpack_from('<I',T_,k_*12)[0]:
    old_,to_,by_=struct.unpack_from('<3I',T_,k_*12); k_+=1
    for i,(n_,f_,va_,vs_,raw_) in enumerate(out):
        if va_<=old_<va_+len(raw_):
            b_=bytearray(raw_); o_=old_-va_; assert struct.unpack_from('<I',b_,o_)[0]==by_,hex(old_); b_[o_:o_+5]=b'\xe9'+struct.pack('<i',to_-old_-5); out[i]=(n_,f_,va_,vs_,bytes(b_)); break
    else: raise SystemExit('Direct3D function not found '+hex(old_))
print('Direct3D functions replaced:',k_)
# MakeSpace starts the chip twice in a row at the same place (SetFence has just done it): once is enough
for i,(n_,f_,va_,vs_,raw_) in enumerate(out):
    if va_<=0x1885a1<va_+len(raw_):
        b_=bytearray(raw_); o_=0x1885a1-va_; assert b_[o_]==0xe8 and struct.unpack_from('<i',b_,o_+1)[0]+0x1885a6==0x188180; b_[o_:o_+5]=b'\x90'*5; out[i]=(n_,f_,va_,vs_,bytes(b_)); print('second start removed'); break
else: raise SystemExit('MakeSpace not found')
for nm,va,vs,raw,fl in new: out.append((nm,fl,va,vs,raw))
table=open('port/film/film_motion.tab','rb').read(); va=max(va+vs for _,va,vs,_,_ in new)+0xfff&~0xfff; out.append(('FILMTAB',4,va,len(table),table))      # the intro film's motion, read from the file by port/menu/first_start.c, never loaded
out.sort(key=lambda s:s[2])
for a,b in zip(out,out[1:]): assert a[2]+a[3]<=b[2],(a[0],b[0])
kept=lambda v:any(s[2]<=v<s[2]+s[3] for s in out)
for n,v in json.load(open('out/bound.json')).items(): assert kept(v),('borrowed symbol outside kept sections',n,hex(v))
for a in range(0x1f1260,0x1f1290,4):
    v=u(R('.data')[0][3]+a-0x1f1260); assert v in(0,0xffffffff) or kept(v),('init table',hex(a),hex(v))
    if v: print('init',hex(a),hex(v))
h=bytearray(D[:u(0x108)]); h+=bytes(-len(h)%16); tabn=len(h); h+=bytes(len(out)*0x38); refs=len(h); h+=bytes(2*(len(out)+1)); names=len(h)
assert struct.unpack_from('<I',h,0x158)[0]^0x5B6D40B6==0x1d6620; struct.pack_into('<I',h,0x158,0x1d6610^0x5B6D40B6)
no=[]; 
for s in out: no.append(len(h)); h+=s[0].encode()+b'\0'
h+=bytes(-len(h)%16); hs=len(h); assert hs<=0x2000
f=bytearray(h)+bytes(0x2000-hs); idx=0; ptr=[]
for k,s in enumerate(out):              # one shared-page counter per boundary; neighbours on the same page share it
    if k and (out[k-1][2]+out[k-1][3]-1)>>12!=s[2]>>12 : idx+=1
    head=idx
    if (s[2]>>12)!=((s[2]+s[3]-1)>>12): idx+=1
    ptr.append((B+refs+2*head,B+refs+2*idx))
for k,(nm,fl,va,vs,raw) in enumerate(out):
    ro=len(f); f+=raw; f+=bytes(-len(f)%0x1000)
    struct.pack_into('<9I',f,tabn+k*0x38,fl,va,vs,ro,len(raw),B+no[k],0,*ptr[k]); f[tabn+k*0x38+0x24:tabn+k*0x38+0x38]=hashlib.sha1(struct.pack('<I',len(raw))+raw).digest()
end=max(s[2]+s[3] for s in out)
for o,v in((0x108,hs),(0x10c,(end+31&~31)-B),(0x11c,len(out)),(0x120,B+tabn)): struct.pack_into('<I',f,o,v)
name=(sys.argv[2] if len(sys.argv)>2 else 'out/recomp.xbe'); open(name,'wb').write(f)
print('entry',hex(entry),'sections',len(out),'header %#x'%hs,'image end %#x'%end,'loaded %.2f MB (retail %.2f MB)'%(sum(s[3] for s in out)/1e6,sum(x[1][2] for x in S)/1e6),'file',len(f))
for s,p in zip(out,ptr): print('%-9s %06x-%06x fl %02x %x %x'%(s[0],s[2],s[2]+s[3],s[1],*p))
