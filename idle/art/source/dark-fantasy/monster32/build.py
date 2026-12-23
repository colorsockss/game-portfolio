# 이전 동작에 새 디자인(approved.png)을 입힌 몬스터의 배우 시트를 만든다. idle/에서 실행: python3 art/source/dark-fantasy/monster32/build.py
# 생성 원본(frames/)이 있는 프레임만 지금 시트에 덮어쓰므로, 먼저 goblin32·beast32·boss32의 build.py로 이전 시트를 만들어 둔다.
# 남은 프레임은 `build.py jobs <폴더>`로 밑그림·기준·지시문을 만들어 Codex로 생성하고 frames/<프레임>.png에 넣은 뒤 READY에 배우를 더한다.
import json,os,sys
from PIL import Image
D=os.path.dirname(os.path.abspath(__file__))+"/"; I=D+"../../../../"
sys.path.insert(0,D+"../hero32"); import grid
INFO=json.load(open(D+"prompts.json"))
READY=["goblin_scout"] # green_slime은 프레임이 다 있지만 눈이 과해 점 눈으로 다시 생성할 때까지 뺐다
CELL={40:(25,12),56:(18,8)} # 격자 칸 수: (1024 캔버스에서 칸의 픽셀 수, 여백)
CLIPS=("idle","walk","attack","special","hit","die")
def approved(who):
    n=INFO["actors"][who]["grid"]; s=Image.open(f"{D}{who}/approved.png").convert("RGBA"); o=Image.new("RGBA",(n,n)); o.paste(s,((n-s.width)//2,n-3-s.height)); return o
def frame(who,k):
    """격자로 읽은 프레임. 원본이 없으면 None."""
    a=INFO["actors"][who]; raw=f"{D}{who}/frames/{k}.png"
    if k=="idle-0": return approved(who)
    if not os.path.exists(raw): return None
    grid.palette(a["palette"]); return grid.clean(grid.read(raw,n=a["grid"],cell=CELL[a["grid"]][0],margin=CELL[a["grid"]][1])[0])
def sheet(who,clip):
    w=Image.open(f"{I}art/actors/{who}/{clip}.png").convert("RGBA"); h=w.height
    for i in range(w.width//h):
        s=frame(who,f"{clip}-{i}")
        if s is None: continue
        x,y=INFO["places"][who][f"{clip}-{i}"]; c=Image.new("RGBA",(h,h)); c.paste(s,(x,y)); w.paste(c,(i*h,0))
    return w
def save(im,who,clip):
    for root in("art/actors","client/Assets/Battle/Actors"): im.save(f"{I}{root}/{who}/{clip}.png")
def board(s,n):
    c,m=CELL[n]; b=Image.new("RGBA",(n,n),(224,0,160,255)); b.alpha_composite(s); o=Image.new("RGB",(1024,1024),(224,0,160)); o.paste(b.resize((n*c,n*c),0).convert("RGB"),(m,m)); return o
def jobs(out):
    """frames/에 없는 프레임마다 guide.png, ref.png, prompt.txt를 만든다."""
    for who,a in INFO["actors"].items():
        n=a["grid"]; ref=board(approved(who),n); faces={**INFO["faces"],**INFO.get("faces_"+who,{})}
        for k,(x,y) in INFO["places"][who].items():
            clip,i=k.split("-"); d=f"{out}/{who}/{k}"
            if k=="idle-0" or os.path.exists(f"{D}{who}/frames/{k}.png"): continue
            s=Image.open(f"{I}art/actors/{who}/{clip}.png").convert("RGBA"); h=s.height; i=int(i); g=Image.new("RGBA",(n,n)); g.paste(s.crop((i*h,0,i*h+h,h)),(-x,-y))
            os.makedirs(d,exist_ok=True); board(g,n).save(d+"/guide.png"); ref.save(d+"/ref.png"); open(d+"/prompt.txt","w").write(INFO["frame_prompt"].format(name=a["name"],n=n,c=CELL[n][0],face=faces[clip])); print(d)
if __name__=="__main__":
    if sys.argv[1:2]==["jobs"]: jobs(sys.argv[2]); sys.exit()
    for who in READY:
        for clip in CLIPS:
            if os.path.exists(f"{I}art/actors/{who}/{clip}.png"): save(sheet(who,clip),who,clip)
        w=Image.open(f"{I}art/actors/{who}/walk.png"); save(w.crop((0,0,w.height*2,w.height)),who,"enter")
