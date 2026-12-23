# 생성한 아이콘 시트(1536×1024, 한 칸 24px)를 정해 둔 색으로 읽어 이름별 PNG로 나눈다.
import os
from collections import Counter
from PIL import Image
from lay import PAL,SHEETS,at,rgb,W,H,C
KEY=rgb(PAL["k"]); COLS=[rgb(v) for v in PAL.values()]
def fit(im,ax):
    n=im.size[ax]; m=im.size[1-ax]; p=im.load(); e=[0]*n
    for i in range(1,n):
        for j in range(0,m,5):
            a,b=(p[i-1,j],p[i,j]) if ax==0 else (p[j,i-1],p[j,i])
            if sum(abs(x-y) for x,y in zip(a,b))>60: e[i]+=1
    s=[sum(e[max(0,i-1):i+2]) for i in range(n)]; best=(-1,)
    for z in range(2370,2431,5):
        z/=100
        for o in range(0,48):
            o/=2; t=0; q=o
            while q<n: t+=s[int(q)]; q+=z
            best=max(best,(t,z,o))
    return best[1],best[2]
def read(path):
    im=Image.open(path).convert("RGB"); zx,ox=fit(im,0); zy,oy=fit(im,1); p=im.load(); memo={}
    ox-=round(ox/zx)*zx; oy-=round((oy-8)/zy)*zy
    def near(c):
        if c not in memo: memo[c]=min(COLS,key=lambda q:sum((a-b)**2 for a,b in zip(c,q)))
        return memo[c]
    o=Image.new("RGB",(W,H))
    for y in range(H):
        for x in range(W):
            o.putpixel((x,y),Counter(near(p[min(im.width-1,max(0,int(ox+(x+.2+.1*u)*zx))),min(im.height-1,max(0,int(oy+(y+.2+.1*v)*zy)))]) for u in range(7) for v in range(7)).most_common(1)[0][0])
    return o,(zx,ox,zy,oy)
def icon(o,k,i):
    x,y,z=at(k,i); c=o.crop((x,y,x+z,y+z)); r=Image.new("RGBA",(z,z)); q=r.load(); s=c.load(); n=0
    for a in range(z):
        for b in range(z):
            if s[a,b]!=KEY: q[a,b]=s[a,b]+(255,)
    # 상자 바로 바깥으로 넘친 칸을 센다
    p=o.load(); over=sum(p[a,b]!=KEY for a in range(x-1,x+z+1) for b in range(y-1,y+z+1) if 0<=a<W and 0<=b<H and not(x<=a<x+z and y<=b<y+z))
    return r,over
# 시트마다 쓰는 후보. 이름이 PICK에 있으면 그 후보에서 가져온다.
USE=dict(a=1,b=1,c=4,s=3,e=1,i=2,v=2,w=2)
PICK=dict(main_settings=2,slot_accessory=2,slot_armor=2,skill_wolf=2,currency_gold=2,skill_fireball_s=1,main_settings_s=1,item_ogreGreatsword=2,item_glacierArmor=2,item_frostArmor_s=1)
# 뒤의 시트(e, i, v, w)에 있는 이름은 앞 시트의 그림을 대신한다.
LATER={n.split(":")[-1] for n in SHEETS["e"]+SHEETS["i"]+SHEETS["v"]+SHEETS["w"]}
# 빈 장비 칸의 표시: 그림의 윤곽만 남도록 어두운 남색 두 단계로 바꿔 칠한다. 장비를 찬 칸과 헷갈리지 않는다.
EMPTY={"slot_weapon","slot_armor","slot_accessory"}
def ghost(r):
    p=r.load()
    for a in range(r.width):
        for b in range(r.height):
            if p[a,b][3]: v=sum(p[a,b][:3]); p[a,b]=rgb("1a1c30" if v<120 else "4b5480" if v>520 else "3a4166")+(255,)
if __name__=="__main__":
    here=os.path.dirname(os.path.abspath(__file__)); idle=os.path.abspath(here+"/../../../.."); memo={}
    for k,names in SHEETS.items():
        for i,name in enumerate(names):
            name=name.split(":")[-1]
            if name in LATER and k not in "eivw": continue
            c=PICK.get(name,USE[k])
            if (k,c) not in memo: memo[k,c]=read(f"{here}/raw/{k}.{c}.png")[0]
            r,_=icon(memo[k,c],k,i)
            if name in EMPTY: ghost(r)
            to="Battle/EffectIcons" if name.startswith("effect") else "UI/Sprites/Icons"
            for p in(f"{idle}/art/icons/{name}.png",f"{idle}/client/Assets/{to}/{name}.png"):
                r.save(p,optimize=True)
        print(k,len(names))
