# 생성 원본(1536×1024, 한 칸 10px)을 정해 둔 색으로 읽어 144×122의 원경과 근경으로 만든다. 색은 guides.py의 팔레트만 쓴다.
import os
from collections import Counter
from PIL import Image
from guides import FRONT,PAL,W,H,T
OUT=(144,122)
TOP=4 # 하늘을 위로 늘린 칸 수. 나머지는 세로가 긴 화면을 채우도록 땅을 아래로 늘린다.
def rgb(h): return tuple(int(h[i:i+2],16) for i in(0,2,4))
def fit(im,ax):
    """색 경계가 가장 많이 겹치는 칸 크기와 시작점을 찾는다."""
    n=im.size[ax]; m=im.size[1-ax]; p=im.load(); e=[0]*n
    for i in range(1,n):
        for j in range(0,m,7):
            a,b=(p[i-1,j],p[i,j]) if ax==0 else (p[j,i-1],p[j,i])
            if sum(abs(x-y) for x,y in zip(a,b))>36: e[i]+=1
    s=[sum(e[max(0,i-1):i+2]) for i in range(n)]; best=(-1,)
    for z in range(980,1021,2):
        z/=100
        for o in range(0,20):
            o=o/2; t=0; q=o
            while q<n: t+=s[int(q)]; q+=z
            best=max(best,(t*z,z,o))
    return best[1],best[2]
def read(path,cols):
    im=Image.open(path).convert("RGB"); zx,ox=fit(im,0); zy,oy=fit(im,1); p=im.load(); memo={}
    ox-=round(ox/zx-.3)*zx; oy-=round(oy/zy-.2)*zy
    def near(c):
        if c not in memo: memo[c]=min(cols,key=lambda q:sum((a-b)**2 for a,b in zip(c,q)))
        return memo[c]
    o=Image.new("RGB",(W,H))
    for y in range(H):
        for x in range(W):
            o.putpixel((x,y),Counter(near(p[min(im.width-1,max(0,int(ox+(x+.2+.15*u)*zx))),min(im.height-1,max(0,int(oy+(y+.2+.15*v)*zy)))]) for u in range(5) for v in range(5)).most_common(1)[0][0])
    return o,(zx,ox,zy,oy)
def specks(o,k=3):
    """한두 칸짜리 얼룩은 둘레의 색으로 읽는다(생성 그림의 번짐)."""
    p=o.load(); seen=set()
    for y in range(o.height):
        for x in range(o.width):
            if (x,y) in seen: continue
            c=p[x,y]; st=[(x,y)]; g=set(); rim=Counter()
            while st:
                q=st.pop()
                if q in g: continue
                g.add(q)
                for a,b in((1,0),(-1,0),(0,1),(0,-1)):
                    r=(q[0]+a,q[1]+b)
                    if 0<=r[0]<o.width and 0<=r[1]<o.height:
                        if p[r]==c: st.append(r)
                        else: rim[p[r]]+=1
            seen|=g
            if len(g)<k and rim:
                m=rim.most_common(1)[0][0]
                for q in g: p[q]=m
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
    return r,c[-1][min(range(n),key=lambda i:c[-1][i])]/H
def layer(path,palette,near):
    key=(224,0,160); cols=[rgb(h) for h in palette.split(",")]+([key] if near else [])
    o,g=read(path,cols); o=specks(o); o,e=seam(o); r=Image.new("RGBA",OUT)
    if near:
        m=Image.new("RGBA",o.size); q=m.load(); s=o.load()
        for y in range(H):
            for x in range(T):
                if s[x,y]!=key: q[x,y]=s[x,y]+(255,)
        o=m
    else: o=o.convert("RGBA")
    r.paste(o,(0,TOP))
    if not near:
        for y in range(TOP): r.paste(o.crop((0,0,T,1)),(0,y))
    # 땅의 바탕색(근경 팔레트의 첫 색)으로 채운다. 원경의 아래는 근경이 가린다.
    base=rgb(palette.split(",")[0]) if near else Counter(o.crop((0,H-1,T,H)).convert("RGB").getdata()).most_common(1)[0][0]
    r.paste(base+(255,),(0,TOP+H,T,OUT[1]))
    return r,g,e
if __name__=="__main__":
    here=os.path.dirname(os.path.abspath(__file__)); idle=os.path.abspath(here+"/../../../..")
    for n in PAL:
        for l in("far","near"):
            r,_,_=layer(f"{here}/raw/{n}-{l}.png",PAL[n][l],l=="near")
            r.save(f"{idle}/art/backgrounds/{n}_{l}.png",optimize=True); r.save(f"{idle}/client/Assets/Battle/Backgrounds/{l.capitalize()}/{n}.png",optimize=True); print(n,l,r.size,len(set(r.getdata())))
    # 로그인 수풀은 비어 있는 위쪽을 잘라 낸다.
    r,_,_=layer(f"{here}/raw/login-front.png",FRONT,True); r=r.crop((0,r.getbbox()[1],r.width,TOP+H))
    r.save(f"{idle}/art/backgrounds/login_front.png",optimize=True); r.save(f"{idle}/client/Assets/Battle/Backgrounds/Front/login.png",optimize=True); print("login front",r.size)
