# 생성한 아이콘 시트(1536×1024, 한 칸 12px)를 정해 둔 색으로 읽어 이름별 PNG(24×24, 소형 16×16)로 나눈다.
# 아직 생성하지 않은 아이콘은 이전 그림(old/, 12×12·8×8)을 그대로 두 배로 키운다. idle/에서 실행: python3 art/source/icons/fine24/build.py
import os
from collections import Counter
from PIL import Image
from lay import PAL,KEY,SHEETS,at,W,H
def rgb(h): return tuple(int(h[i:i+2],16) for i in(0,2,4))
COLS=[rgb(v) for v in PAL]; K=rgb(KEY); INK=COLS[0]
def edges(im,ax):
    n=im.size[ax]; m=im.size[1-ax]; p=im.load(); e=[0]*n
    for i in range(1,n):
        for j in range(0,m,5):
            a,b=(p[i-1,j],p[i,j]) if ax==0 else (p[j,i-1],p[j,i])
            if sum(abs(x-y) for x,y in zip(a,b))>60: e[i]+=1
    return e
def fit(e):
    """색 경계가 가장 많이 겹치는 칸 크기와 시작점."""
    n=len(e); s=[sum(e[max(0,i-1):i+2]) for i in range(n)]; best=(-1,)
    for z in range(1180,1221,2):
        z/=100
        for o in range(0,24):
            o/=2; t=0; q=o
            while q<n: t+=s[int(q)]; q+=z
            best=max(best,(t*z,z,o))
    return best[1],best[2]
def read(path):
    im=Image.open(path).convert("RGB"); zx,ox=fit(edges(im,0)); zy,oy=fit(edges(im,1)); p=im.load(); memo={}
    ox-=round(ox/zx)*zx; oy-=round((oy-8)/zy)*zy
    def near(c):
        if c not in memo: memo[c]=min(COLS,key=lambda q:sum((a-b)**2 for a,b in zip(c,q)))
        return memo[c]
    o=Image.new("RGB",(W,H))
    for y in range(H):
        for x in range(W):
            o.putpixel((x,y),Counter(near(p[min(im.width-1,max(0,int(ox+(x+.25+.125*u)*zx))),min(im.height-1,max(0,int(oy+(y+.25+.125*v)*zy)))]) for u in range(5) for v in range(5)).most_common(1)[0][0])
    return o,(zx,ox,zy,oy)
def icon(o,k,i):
    """상자와 둘레 두 칸 안의 그림을 상자에 맞춰 옮긴다. 상자를 조금 벗어나 그려진 그림도 잘리지 않는다."""
    x,y,z=at(k,i); r=Image.new("RGBA",(z+4,z+4)); q=r.load(); p=o.load()
    for a in range(z+4):
        for b in range(z+4):
            c=p[max(0,x-2+a),max(0,y-2+b)]
            if c!=K: q[a,b]=c+(255,)
    l,t,e,f=r.getbbox(); dx=min(max(2,e-z),l) if e-l<=z else (l+e-z)//2; dy=min(max(2,f-z),t) if f-t<=z else (t+f-z)//2
    return r.crop((dx,dy,dx+z,dy+z)),max(0,e-l-z)+max(0,f-t-z)
# 시트에서 이름마다 쓰는 후보. 적지 않으면 2번이다.
PICK=dict(main_upgrade=1,main_skills=1,main_equipment=1,main_logout=1,skill_fireball=1,skill_volley=1,skill_wolf=1,slot_weapon=1,ui_close=1)
# 빈 장비 칸의 표시: 그림의 윤곽만 남도록 어두운 남색 두 단계로 바꿔 칠한다. 장비를 찬 칸과 헷갈리지 않는다.
EMPTY={"slot_weapon","slot_armor","slot_accessory"}
def ghost(r):
    p=r.load()
    for a in range(r.width):
        for b in range(r.height):
            if p[a,b][3]: v=sum(p[a,b][:3]); p[a,b]=rgb("1a1c30" if v<120 else "4b5480" if v>520 else "3a4166")+(255,)
if __name__=="__main__":
    here=os.path.dirname(os.path.abspath(__file__)); idle=os.path.abspath(here+"/../../../.."); memo={}; new=0; names=[]
    for k,ns in SHEETS.items():
        for i,name in enumerate(ns):
            names.append(name); raw=f"{here}/raw/{k}.{PICK.get(name,2)}.png"
            if os.path.exists(raw):
                if raw not in memo: memo[raw]=read(raw)[0]
                r,cut=icon(memo[raw],k,i); new+=1
                if name in EMPTY: ghost(r)
                if cut: print("cut",name,cut)
            else: r=Image.open(f"{here}/old/{name}.png").convert("RGBA"); r=r.resize((r.width*2,r.height*2),0)
            for p in(f"{idle}/art/icons/{name}.png",f"{idle}/client/Assets/UI/Sprites/Icons/{name}.png"): r.save(p,optimize=True)
    left={f[:-4] for f in os.listdir(here+"/old")}-set(names); print(len(names),"icons,",new,"new; not listed:",sorted(left))
