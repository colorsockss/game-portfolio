# 일정한 격자로 읽는다: 칸 크기와 시작점을 색 경계에 맞춰 찾고, 칸마다 가운데에서 가장 많은 팔레트 색을 고른다.
from collections import Counter
from PIL import Image, ImageChops
HERO="0f0e24,c3c4d7,ebeef6,8a8a9e,fed4ad,374689,965c3d,28306c,dda680,00c040"
SWORD="0f0e24,3fc8c4,1f7f92,eaf6f8,c9973f,965c3d,e000a0"
memo={}
def palette(hexes):
    """읽을 그림의 팔레트를 정한다. 마지막 색이 배경이다."""
    global PAL,BG
    PAL=[tuple(int(h[i:i+2],16) for i in(0,2,4)) for h in hexes.split(",")]; BG=PAL[-1]; memo.clear()
palette(HERO)
def near(c):
    if c not in memo: memo[c]=min(PAL,key=lambda p:sum((a-b)**2 for a,b in zip(c,p)))
    return memo[c]
def profile(g,ax):
    s=(g.width-1,g.height) if ax==0 else (g.width,g.height-1)
    a=g.crop((0,0)+s); b=g.crop((1,0,g.width,g.height) if ax==0 else (0,1,g.width,g.height))
    d=ImageChops.difference(a,b).point(lambda v:v if v>24 else 0)
    px=d.load(); return [sum(px[(i,j) if ax==0 else (j,i)] for j in range(0,s[1-ax],5)) for i in range(s[ax])]
def fit(pr,lo=3000,hi=3121):
    n=len(pr); sm=[sum(pr[max(0,i-1):i+2]) for i in range(n)]; tot=sum(pr) or 1; best=(0,0,0)
    for z in range(lo,hi,5):
        z/=100; o=-z/2
        for o in [k/2 for k in range(0,int(z*2))]:
            t=0; q=o
            while q<n: t+=sm[int(q)]; q+=z
            if t>best[0]: best=(t,z,o)
    return best[0]/tot,best[1],best[2]
def small(im,ox,oy,zx,zy):
    # 살색에 둘러싸인 작은 어두운 덩어리(감은 눈): 반 칸 걸쳐 있어도 통째로 가까운 칸에 맞추려고 상자를 돌려준다
    p=im.load(); w,h=im.size; dark=lambda x,y:sum(p[x,y])<170; seen=set(); out=[]
    for sy in range(0,h,8):
        for sx in range(0,w,8):
            if (sx,sy) in seen or not dark(sx,sy): continue
            st=[(sx,sy)]; g=set()
            while st:
                q=st.pop()
                if q in g or not(0<=q[0]<w and 0<=q[1]<h) or not dark(*q): continue
                g.add(q); x,y=q; st+=[(x+1,y),(x-1,y),(x,y+1),(x,y-1)]
            seen|=g
            if not .8*zx*zy<len(g)<6*zx*zy: continue
            l,r=min(q[0] for q in g),max(q[0] for q in g)+1; t,b=min(q[1] for q in g),max(q[1] for q in g)+1
            rim=[near(p[x,y]) for x in range(l-6,r+6,3) for y in(t-8,b+8)]+[near(p[x,y]) for y in range(t,b,3) for x in(l-8,)]
            if sum(c in(PAL[4],PAL[8]) for c in rim)<.6*len(rim): continue
            pts=[(x,y) for x in range(l-4,r+4) for y in range(t-4,b+4)]; out.append(((l,t,r,b),pts,p[l-8,(t+b)//2]))
    return out
def read(path,eyelids=False,n=40,cell=25,margin=12):
    """n×n칸 격자를 읽는다. cell과 margin은 1024 캔버스에서의 칸과 여백의 픽셀 수다."""
    size=n
    im=Image.open(path).convert("RGB"); g=im.convert("L"); z0=cell*im.width/1024*100; lim=(3000,3121) if n==40 else (int(z0*.985),int(z0*1.015)); fx,zx,ox=fit(profile(g,0),*lim); fy,zy,oy=fit(profile(g,1),*lim); p=im.load()
    # 원래 캔버스에서 칸이 시작하는 자리(12/1024)에 가장 가까운 선을 0번으로 삼는다
    s0=margin*im.width/1024; ox+=round((s0-ox)/zx)*zx; oy+=round((s0-oy)/zy)*zy
    eyes=small(im,ox,oy,zx,zy) if eyelids else []
    for bx,pts,sk in eyes:
        for q in pts: p[q]=sk
    o=Image.new("RGBA",(size,size)); mix=0; n=0
    for x in range(size):
        for y in range(size):
            c=Counter(near(p[min(im.width-1,max(0,int(ox+(x+.2+.12*u)*zx))),min(im.height-1,max(0,int(oy+(y+.2+.12*v)*zy)))]) for u in range(6) for v in range(6))
            k,m=c.most_common(1)[0]
            if k!=BG: o.putpixel((x,y),k+(255,)); n+=1; mix+=36-m
    for (l,t,r,b),_,_ in eyes:
        x0,y0=round((l-ox)/zx),round((t-oy)/zy)
        for x in range(x0,x0+max(1,round((r-l)/zx))):
            for y in range(y0,y0+max(1,round((b-t)/zy))): o.putpixel((x,y),PAL[0]+(255,))
    return o,min(fx,fy),mix/(36*max(1,n)),(zx,zy)
def clean(o):
    p=o.load(); left={(x,y) for x in range(o.width) for y in range(o.height) if p[x,y][3]}; gs=[]
    while left:
        st=[next(iter(left))]; g=set()
        while st:
            q=st.pop()
            if q in left: left.discard(q); g.add(q); st+=[(q[0]+a,q[1]+b) for a in(-1,0,1) for b in(-1,0,1)]
        gs.append(g)
    for g in sorted(gs,key=len)[:-1]:
        for q in g: p[q]=(0,0,0,0)
    return o
