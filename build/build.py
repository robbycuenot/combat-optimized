# Compiles the game into out/halo.exe, a PE that mkxbe.py merges into the player's own default.xbe. Called by build.sh, in the work folder it prepares
import json,subprocess,os,re,glob,collections,sys,struct
from concurrent.futures import ThreadPoolExecutor
H=os.environ['HALO_WORK']; NX=os.environ['NXDK']; os.chdir(H); LL=os.path.dirname(sorted(glob.glob('/usr/lib/llvm-*/bin/llvm-nm'))[-1])
sys.path.insert(0,'halo/tools'); import baserom; from pathlib import Path
BASE=0x3C0000; OUT='out'; os.makedirs(OUT,exist_ok=True); os.makedirs('obj',exist_ok=True)
X=Path('retail/default.xbe')
for h,decl,a,n in(('sound_dsound_xbox_effects_image','static const byte dsound_effects_image[]',0x1dca38,0x3a5c),('progress_bar_new_logo','byte new_logo[]',0x210990,0x67e4),('progress_bar_monk_tone','byte compressed_monk_tone[]',0x217178,0x47dc)):
    d=baserom.read(X,a,n); t=decl+'={'+','.join(map(str,d))+'};\n'; p='gen/'+h+'.h'
    if not os.path.exists(p) or open(p).read()!=t: open(p,'w').write(t)
def flags():
    c=[x for d in('lib/xboxrt/libc_extensions','lib/pdclib/include','lib/pdclib/platform/xbox/include','lib/xboxrt/vcruntime') for x in('-isystem',NX+'/'+d)]
    inc=subprocess.run(['clang','-print-resource-dir'],capture_output=True,text=True,check=True).stdout.strip()+'/include'
    return ['-D__STDC__=1']+c+['-isystem',inc]+['-Wno-'+w for w in('error','implicit-function-declaration','int-conversion','incompatible-function-pointer-types','incompatible-pointer-types','implicit-int','return-type')]
d=json.load(open('halo/config/config.json')); p=d['projects'][0]
inc=[x for i in p['options']['include_dirs'] if not i.startswith('xbox/') for x in('-I','halo/'+i)]
F=['clang','--target=i386-pc-windows-msvc','-march=pentium3','-Os','-std=gnu11','-fms-extensions','-fms-compatibility','-fms-compatibility-version=19.00','-fcommon','-fno-strict-aliasing','-fwrapv','-fno-delete-null-pointer-checks','-fno-omit-frame-pointer','-ffp-contract=off','-fno-math-errno','-Xclang','-disable-lifetime-markers','-ffunction-sections','-fdata-sections','-w','-ferror-limit=20','-nostdinc','-isystem','xdk','-isystem','gen']
F+=flags()+['-DCONFIG_VERSION=2276','-DVERSION_2276_cache','-Dxbox','-D_XBOX','-DPORT_IP='+os.environ.get('PORT_IP','0,0,0,0')]+[a for a in sys.argv[1:] if not a.startswith(('-LINK=','-SMALL='))]; SMALL=[os.path.abspath(a[7:]) for a in sys.argv[1:] if a.startswith('-SMALL=')]; LINK=[a[6:] for a in sys.argv[1:] if a.startswith('-LINK=')]     # -LINK=/mllvm:...: the optimiser runs in the linker (thin LTO)
if '-SMALL' in F:       # code that hardly ever runs, by the profile, is made small instead of fast (180 KB less). The busy functions stay as they are
    F.remove('-SMALL'); prof=next(a[14:] for a in F if a.startswith('-fprofile-use=')); most={}; n=None
    for l in subprocess.run([LL+'/llvm-profdata','show','--all-functions','--counts',prof],capture_output=True,text=True,check=True).stdout.splitlines():
        m=re.match(r'  (\S.*):$',l)
        if m: n=m[1].split(';')[-1].split(':')[-1]; n=n.split('@')[1] if n.startswith('@') else n
        m=re.match(r'    (?:Block counts: \[(.*)\]|Function count: (\d+))',l)
        if m and n: most[n]=max([most.get(n,0)]+[int(x) for x in (m[1] or m[2] or '').split(',') if x.strip()])      # the busiest block; of functions with the same name the busiest one
    most.pop('ai_handle_spatial_effect',0)      # compiled without the optimiser on purpose (#pragma optimize): the two do not go together
    pics=most['render_frame']; once=pics*1.016; os.makedirs('obj',exist_ok=True); row=lambda f,*a: ''.join('%s,%s\n'%(f,x) for x in a)
    open('obj/never.csv','w').write(''.join(row(f,'optsize','minsize') for f in sorted(most) if not most[f]))      # before the profile is read: only functions without any count, others could lose their profile
    open('obj/small.csv','w').write(''.join(row(f,'cold') if not most[f] else row(f,'optsize','minsize') if most[f]<=pics//40 else row(f,'optsize') for f in sorted(most) if most[f]<=once))      # after it: no block of these ran more than once per picture
    F+=['-mllvm','-forceattrs-csv-path='+os.path.abspath('obj/never.csv')]; SMALL=[os.path.abspath('obj/small.csv')]; print('small:',sum(not c for c in most.values()),'never run,',sum(0<c<=once for c in most.values()),'at most once per picture')
skip=re.compile(r'libtiff|ai_debug\.c|tiff_file|linker_common')
fs=['halo/'+o['name'] for o in p['objects'] if o['status']!='MISSING' and not skip.search(o['name'])]+['port/system/common_symbols.c','port/system/kernel_glue.c','port/system/log_and_crash.c','port/system/frame.c','port/system/fast_libc.c','port/chip/corner_lists.c','port/chip/d3d_fast.c','port/menu/display_settings.c','port/menu/first_start.c','port/film/film_play.c','port/film/film_make.c']
inc+=['-I','.']      # #include "port/..."
ALONE=['port/system/kernel_glue.c', 'port/system/log_and_crash.c', 'port/system/frame.c', 'port/system/fast_libc.c', 'port/chip/corner_lists.c', 'port/chip/d3d_fast.c', 'port/menu/display_settings.c', 'port/menu/first_start.c', 'port/film/film_play.c', 'port/film/film_make.c']      # our files that see none of the game's headers
def cc(f):
    o='obj/'+re.sub(r'[/ ]','_',f).rsplit('.',1)[0]+'.obj'; g=list(F)
    if f.endswith('pp'): g.remove('-std=gnu11')
    pre=['-include','pre.h','-include','port/display/widescreen.h']+([] if f in ALONE else ['-include','headers.h'])
    if f.startswith('port/'): pre.append('-ffreestanding'); g=[x for x in g if not x.startswith(('-flto','-fprofile'))]      # glue.c is where memcpy and memset are made; never optimised together with the game
    if f in ('port/chip/d3d_fast.c','port/system/fast_libc.c'): pre.append('-fomit-frame-pointer'); g=[x for x in g if x!='-Os' and x!='-fno-omit-frame-pointer']
    if f=='port/film/film_make.c': pre+=['-O3','-ffast-math']
    if re.search(r'memory/zlib/(inf|adler)',f): pre+=['-O2','-fomit-frame-pointer']; g=[x for x in g if x!='-fno-omit-frame-pointer' and not x.startswith(('-flto','-fprofile'))]      # the profile never saw a level copied and had these made small instead of fast
    if 'sound_dsound_xbox' in f and '-DSIM' in F: g=[x for x in g if not x.startswith('-flto')]
    if 'shell_xbox' in f: pre.append('-Dmain=halo_main')
    r=subprocess.run(g+inc+pre+['-c',f,'-o',o],capture_output=True,text=True)
    if SMALL and not r.returncode and '-flto=thin' in g: r=subprocess.run([LL+'/opt','-passes=forceattrs','-forceattrs-csv-path='+SMALL[0],'-module-summary','-module-hash',o,'-o',o],capture_output=True,text=True)
    return f,r.returncode,r.stderr,o
res=list(ThreadPoolExecutor(12).map(cc,fs)); bad=[r for r in res if r[1]]
print('compiled',len(res)-len(bad),'/',len(res))
for f,_,e,_ in bad: print(f,'\n'.join(l for l in e.splitlines() if 'error:' in l)[:900])
if bad: sys.exit(1)
objs=[r[3] for r in res]
nm=subprocess.run([LL+'/llvm-nm','-g','--no-sort','-A']+objs,capture_output=True,text=True).stdout
D=set();U=set()
for l in nm.splitlines():
    m=re.match(r'\S+?:\s+(?:[0-9a-f]+)?\s*([A-Za-z])\s+(\S+)',l)
    if m: (U if m[1] in'Uw' else D).add(m[2])
L=json.load(open('libsyms.json'))
hand={'__imp__MmIsAddressValid@4':0x1d6610,'__imp__XeImageFileName':0x1d6614,'__imp__HalReadSMBusValue@16':0x1d6618,'__imp__HalWriteSMBusValue@16':0x1d661c,'_D3DDevice_CreateTexture@28':0x180e60,'_D3DDevice_GetDeviceCaps@4':0x180e40,'_XInitDevices@8':0x1cfd15,'_DirectSoundGetStreamVoiceStatus@4':0x19c5e7,'_DirectSoundStopStream@4':0x19c5ff,'_XPhysicalFree@4':0x156ad,'_XFindNextSaveGame@8':0x145b5,'_XFindClose@4':0x145fc,
 '_XNetCreateKey@8':0x1af3e0,'_XNetRegisterKey@8':0x1af420,'_XNetUnregisterKey@4':0x1af437,'_XNetRandom@8':0x1af44e,'_XNetXnAddrToInAddr@12':0x1af471,'_XNetGetTitleXnAddr@4':0x1af488,'_WSAGetLastError@0':0x1af688,'___WSAFDIsSet@8':0x1af68d}
L.update(hand)
S={s:L[s] for s in U-D if s in L}
S.update({s:a for s,a in L.items() if s.startswith('__imp__')})
for s in U-D:                       # kernel imports go through the retail thunk table
    if s not in S and '__imp_'+s in L: print('note: direct kernel call',s)
for s in('__except_handler3','__chkstk','__ftol2','__aulldiv','__allmul','__alldiv','__aullrem','__allrem','__allshl','__aullshr','__allshr','__fltused'):
    if s in L and s not in D: S[s]=L[s]
open(OUT+'/abs.s','w').write(''.join('.globl "%s"\n.set "%s", %#x\n'%(n,n,a) for n,a in sorted(S.items())))
subprocess.run(['clang','--target=i386-pc-windows-msvc','-c',OUT+'/abs.s','-o',OUT+'/abs.obj'],check=True)
json.dump(S,open(OUT+'/bound.json','w'),indent=0)
open(OUT+'/rsp','w').write('\n'.join(objs+[OUT+'/abs.obj']))
if os.path.exists(OUT+'/halo.exe'): os.remove(OUT+'/halo.exe')      # a failed link must not leave the old program
r=subprocess.run(['lld-link','/nologo','/entry:port_main','/subsystem:console','/base:%#x'%BASE,'/fixed','/safeseh:no','/alternatename:?error@@YAXFPBDZZ=_error',*([] if '-DPORT_PLAYER' in F else ['/include:@port_enet_recv@16']),'/include:_port_xdk_hooks','/opt:ref','/opt:noicf','/nodefaultlib','/out:'+OUT+'/halo.exe','/map:'+OUT+'/halo.map','/errorlimit:0',*LINK,'@'+OUT+'/rsp',NX+'/lib/libpdclib.lib',NX+'/lib/libxboxrt.lib'],capture_output=True,text=True)
un=re.findall(r'undefined symbol: (.*)',r.stderr); print('bound to retail:',len(S),'| undefined:',len(un)); print('  '+'\n  '.join(un[:70]))
o=[l for l in r.stderr.splitlines() if 'error' in l and 'undefined symbol' not in l]; print('\n'.join(o[:15]))
if r.returncode: print('error: linking failed'); sys.exit(1)
if not r.returncode: print(subprocess.run([LL+'/llvm-readobj','--sections',OUT+'/halo.exe'],capture_output=True,text=True).stdout and subprocess.run(['objdump','-h',OUT+'/halo.exe'],capture_output=True,text=True).stdout)
