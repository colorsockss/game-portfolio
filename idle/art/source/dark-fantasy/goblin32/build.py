# 승인한 대기 그림(approved.png)과 생성 원본(frames/)을 격자로 읽어 고블린 셋의 배우 시트를 다시 만든다. idle/에서 실행: python3 art/source/dark-fantasy/goblin32/build.py [시트를 쓸 폴더]
import os,sys
from PIL import Image
D=os.path.dirname(os.path.abspath(__file__))+"/"; I=D+"../../../../"
sys.path.insert(0,D+"../hero32"); import grid
CLIPS={"idle":2,"walk":6,"attack":4,"hit":2,"die":3}
SKIN="0f0e24,8db545,5c8233,"
PALETTE={"scout":SKIN+"9a4632,6b2c2a,5a3a2e,dee6f0,fff0d0,e000a0",
 "archer":SKIN+"2f7566,1e4a48,5a3a2e,c9853f,fff0d0,e000a0",
 "shaman":SKIN+"7b4fa3,4e2f73,5a3a2e,8a5a3c,fff0d0,d8b98a,5fe3a1,2f9e78,e000a0"}
FAR="3a2422,"  # 걷기에서만 쓰는 먼 쪽 장화의 색. 두 다리가 번갈아 나가는 것이 보이게 한다
MOVE={("scout","attack-1"):(0,-2)}  # 뛰어오른 만큼 올린다
MOVE.update({("shaman",k):(-1,0) for k in("idle-1","attack-3","hit-0","hit-1","die-0")})  # 팔을 줄인 뒤 다시 만든 자세는 밑그림이 한 칸 오른쪽이다
def sheets():
    """배우 시트: 프레임 48×48, 접지 경계는 위에서 44행. 등장은 걷기의 앞 두 프레임이다."""
    for who,colors in PALETTE.items():
        made={}
        for clip,n in CLIPS.items():
            grid.palette(FAR+colors if clip=="walk" else colors)
            w=made[clip]=Image.new("RGBA",(48*n,48))
            for i in range(n):
                k=f"{clip}-{i}"; raw=f"{D}{who}/frames/{k}.png"; own=not os.path.exists(raw)
                s=Image.open(f"{D}{who}/approved.png").convert("RGBA") if own else grid.clean(grid.read(raw)[0]); b=s.getbbox(); dx,dy=MOVE.get((who,k),(0,0))
                w.paste(s.crop(b),(48*i+(9 if own else 4+b[0])+dx,44-(b[3]-b[1])+dy))
        made["enter"]=made["walk"].crop((0,0,96,48))
        for clip,w in made.items(): yield f"goblin_{who}/{clip}.png",w
if __name__=="__main__":
    for path,im in sheets():
        for root in(sys.argv[1:] or [I+"art/actors",I+"client/Assets/Battle/Actors"]):
            os.makedirs(os.path.dirname(f"{root}/{path}"),exist_ok=True); im.save(f"{root}/{path}")
