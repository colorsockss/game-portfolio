# 생성 원본(1536×1024, 한 칸 10px)을 144×122의 원경과 근경으로 만든다. 색은 그림마다 많이 쓰인 것 COLORS개로 줄인다.
# raw/에 있는 층만 만든다. 없는 층은 이전 그림(../stage32)을 쓴다. idle/에서 실행: python3 art/source/dark-fantasy/stage40/build.py
import os
from collections import Counter
from multiprocessing import Pool
from PIL import Image
D=os.path.dirname(os.path.abspath(__file__))+"/"
W,H,T=153,102,144; OUT=(144,122); KEY=(224,0,160); COLORS=28
TOP=4 # 하늘을 위로 늘린 칸 수. 나머지는 세로가 긴 화면을 채우도록 땅을 아래로 늘린다.
NAMES=("meadow","forest","camp","fortress","snow","lava")
def fit(im,ax):
    """색 경계가 가장 많이 겹치는 칸 크기와 시작점을 찾는다."""
    n=im.size[ax]; m=im.size[1-ax]; p=im.load(); e=[0]*n
    for i in range(1,n):
        for j in range(0,m,7):
            a,b=(p[i-1,j],p[i,j]) if ax==0 else (p[j,i-1],p[j,i])
            if sum(abs(x-y) for x,y in zip(a,b))>30: e[i]+=1
    s=[sum(e[max(0,i-1):i+2]) for i in range(n)]; best=(-1,)
    for z in range(980,1021,2):
        z/=100
        for o in range(0,20):
            o=o/2; t=0; q=o
            while q<n: t+=s[int(q)]; q+=z
            best=max(best,(t*z,z,o))
    return best[1],best[2]
def iskey(c): return c[0]>150 and c[1]<70 and c[2]>95
def read(path,near):
    """칸마다 가운데의 중간 색을 고르고 전체를 COLORS색으로 줄인다."""
    im=Image.open(path).convert("RGB"); zx,ox=fit(im,0); zy,oy=fit(im,1); p=im.load()
    ox-=round(ox/zx-.3)*zx; oy-=round(oy/zy-.2)*zy; o=Image.new("RGB",(W,H)); hole=set()
    for y in range(H):
        for x in range(W):
            s=[p[min(im.width-1,max(0,int(ox+(x+.25+.125*u)*zx))),min(im.height-1,max(0,int(oy+(y+.25+.125*v)*zy)))] for u in range(5) for v in range(5)]
            if near and sum(map(iskey,s))>12: hole.add((x,y)); continue
            s=[c for c in s if not(near and iskey(c))]; s.sort(key=sum); o.putpixel((x,y),s[len(s)//2])
    seen=[o.getpixel((x,y)) for y in range(H) for x in range(W) if (x,y) not in hole]
    q=Image.new("RGB",(len(seen),1)); q.putdata(seen); pal=q.quantize(COLORS,Image.Quantize.MEDIANCUT,kmeans=3); o=o.quantize(palette=pal,dither=Image.Dither.NONE).convert("RGB")
    for a in hole: o.putpixel(a,KEY)
    return o,(zx,ox,zy,oy)
def specks(o,k=2):
    """한 칸짜리 얼룩은 둘레의 색으로 읽는다(생성 그림의 번짐)."""
    p=o.load(); n=o.copy().load()
    for y in range(o.height):
        for x in range(o.width):
            r=[n[a,b] for a,b in((x+1,y),(x-1,y),(x,y+1),(x,y-1)) if 0<=a<o.width and 0<=b<o.height]
            c,m=Counter(r).most_common(1)[0]
            if n[x,y] not in r and m>=3 and sum(abs(a-b) for a,b in zip(c,n[x,y]))<150: p[x,y]=c
    return o
def seam(o):
    """겹치는 9칸(144~152 = 0~8)에서 두 끝의 차이가 가장 적은 세로선으로 잇는다."""
    p=o.load(); n=W-T; d=lambda x,y:sum(abs(a-b) for a,b in zip(p[x,y],p[x+T,y])); c=[[d(x,0) for x in range(n)]]
    for y in range(1,H): c.append([d(x,y)+min(c[-1][max(0,x-1):x+2]) for x in range(n)])
    x=min(range(n),key=lambda i:c[-1][i]); cut=[x]
    for y in range(H-2,-1,-1): x=min(range(max(0,x-1),min(n,x+2)),key=lambda i:c[y][i]); cut.append(x)
    cut.reverse(); r=o.crop((0,0,T,H)); q=r.load()
    for y in range(H):
        for i in range(cut[y]): q[i,y]=p[i+T,y]
    return r,min(c[-1])/H
def layer(path,near):
    o,g=read(path,near); o,e=seam(specks(o)); r=Image.new("RGBA",OUT); m=o.convert("RGBA"); q=m.load()
    if near:
        for y in range(H):
            for x in range(T):
                if q[x,y][:3]==KEY: q[x,y]=(0,0,0,0)
    r.paste(m,(0,TOP))
    if not near:
        for y in range(TOP): r.paste(m.crop((0,0,T,1)),(0,y))
    # 화면이 더 길면 맨 아래 줄에서 가장 많은 색이 이어진다
    r.paste(Counter(m.crop((0,H-1,T,H)).getdata()).most_common(1)[0][0],(0,TOP+H,T,OUT[1]))
    return r,g,e
def make(a):
    n,l=a; raw=f"{D}raw/{n}-{l}.png"
    if not os.path.exists(raw): return n,l,"stage32"
    r,_,e=layer(raw,l=="near"); idle=D+"../../../../"
    for p in(f"art/backgrounds/{n}_{l}.png",f"client/Assets/Battle/Backgrounds/{l.capitalize()}/{n}.png"): r.save(idle+p,optimize=True)
    return n,l,round(e,1)
if __name__=="__main__":
    with Pool(6) as p:
        for r in p.map(make,[(n,l) for n in NAMES for l in("far","near")]): print(*r)
