# 승인한 대기 그림(approved.png)과 생성 원본(frames/)을 격자로 읽어 슬라임과 멧돼지의 배우 시트를 다시 만든다. idle/에서 실행: python3 art/source/dark-fantasy/beast32/build.py [시트를 쓸 폴더]
import os,sys
from PIL import Image
D=os.path.dirname(os.path.abspath(__file__))+"/"; I=D+"../../../../"
sys.path.insert(0,D+"../hero32"); import grid
CLIPS={"idle":2,"walk":6,"attack":4,"hit":2,"die":3}
# 이름: (승인한 그림의 왼쪽 칸, 팔레트. 마지막 색이 배경)
WHO={"green_slime":(11,"0f0e24,4fb98a,2f7f6b,c9f2d0,8db545,5c8233,e000a0"),
     "forest_boar":(9,"0f0e24,a5673f,6e3f30,3d2a33,d99a7a,a86a55,fff0d0,e000a0")}
# 땅에서 떠 있는 칸 수. 나머지 프레임은 땅에 놓는다
LIFT={"green_slime":{"walk-2":4,"walk-3":5,"attack-1":3,"attack-2":4,"hit-0":1},"forest_boar":{"walk-4":2,"walk-5":2}}
def sheets():
    """배우 시트: 프레임 48×48, 접지 경계는 위에서 44행. 등장은 걷기의 앞 두 프레임이다."""
    for who,(left,colors) in WHO.items():
        grid.palette(colors); made={}
        for clip,n in CLIPS.items():
            w=made[clip]=Image.new("RGBA",(48*n,48))
            for i in range(n):
                k=f"{clip}-{i}"; raw=f"{D}{who}/frames/{k}.png"; own=not os.path.exists(raw)
                s=Image.open(f"{D}{who}/approved.png").convert("RGBA") if own else grid.clean(grid.read(raw)[0]); b=s.getbbox()
                w.paste(s.crop(b),(48*i+(left if own else 4+b[0]),44-(b[3]-b[1])-LIFT[who].get(k,0)))
        made["enter"]=made["walk"].crop((0,0,96,48))
        for clip,w in made.items(): yield f"{who}/{clip}.png",w
if __name__=="__main__":
    for path,im in sheets():
        for root in(sys.argv[1:] or [I+"art/actors",I+"client/Assets/Battle/Actors"]):
            os.makedirs(os.path.dirname(f"{root}/{path}"),exist_ok=True); im.save(f"{root}/{path}")
