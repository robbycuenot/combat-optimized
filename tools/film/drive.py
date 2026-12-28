# plays the finished film from drives of different speeds, with the reading order of src/port/film/film_play.c, and
# says when it goes on with 30 pictures a second and how long the film's own pictures had to wait:
#   python3 drive.py intro.film
import struct,sys
f=open(sys.argv[1],'rb'); h=struct.unpack('<9I',f.read(36)); fr,done,end=h[3:5],h[5:7],h[7:9]; T=[]
for k in (0,1):
    at=fr[k]; L=[]
    for i in range(481):
        f.seek(at); n=struct.unpack('<I',f.read(4))[0]; L.append(4+n); at+=4+n
    T.append(L); assert abs(at-end[k])<=1<<18,(at,end)
C=1<<18; ROOM=7680<<10; SLOW=20
def run(mb):
    size=[sum(t) for t in T]; read=[0,0]; used=[0,0]; at=[-1,-1]; tracks=2; late=[0,0]; full=0; sw=None; cur=None; left=0; stall=0; worst=0; w=0; now=0
    for tick in range(0,962*16):       # 1/960 s
        b=mb*1e6/960
        while b>0:
            if cur is None:
                st=[read[k]-used[k] for k in (0,1)]
                if not full and min(st)>=ROOM//2:
                    full=1
                    if mb<SLOW: tracks=1; sw='start'
                c=[k for k in range(tracks) if read[k]<size[k] and st[k]+C<=ROOM]
                if not c: break
                cur=min(c,key=lambda k:st[k])
                if full and tracks==2 and 0 in c and st[0]<ROOM//2: cur=0
                left=C
            d=min(b,left); left-=d; b-=d
            if left<=0: read[cur]+=C; cur=None
        if tick%16==0:
            pic=tick//32; odd=tick//16&1
            for k in (0,1) if odd and tracks==2 else (0,):
                while at[k]<pic:
                    n=T[k][at[k]+1]
                    if used[k]+n>read[k]:
                        late[k]+=1
                        if k==1 and late[1]==3: tracks=1; sw=pic
                        break
                    used[k]+=n; at[k]+=1
            if at[0]<pic: w+=1; stall+=1; worst=max(worst,w)
            else: w=0
    return '30 a second from picture %-5s refreshes waited %3d, at most %3d in a row'%(sw,stall,worst)
for mb in (8,9,10,11,12,13,14,15,17,19,20,21,22,24,26,28,40,90): print('%2d MB/s '%mb,run(mb))
