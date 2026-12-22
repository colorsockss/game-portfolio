# 승인한 대기 그림(approved.png)과 생성 원본(frames/)을 56×56칸 격자로 읽어 오우거 족장과 화염 드래곤의 배우 시트를 다시 만든다. idle/에서 실행: python3 art/source/dark-fantasy/boss32/build.py [시트를 쓸 폴더]
import os,sys
from PIL import Image
D=os.path.dirname(os.path.abspath(__file__))+"/"; I=D+"../../../../"
sys.path.insert(0,D+"../hero32"); import grid
CLIPS={"idle":2,"walk":6,"attack":4,"hit":2,"die":3,"special":5}
WALK={"ogre_chief":8}  # 걷기 프레임이 6이 아닌 배우
# 이름: (승인한 그림의 왼쪽 칸, 팔레트. 마지막 색이 배경)
WHO={"ogre_chief":(9,"0f0e24,8fb05a,5f7f3f,98a1b4,5d6580,fff0d0,a5673f,6e3f30,c8483c,e000a0"),
     "fire_dragon":(7,"0f0e24,b8323a,6e1f33,ee9440,b0562c,fff0d0,e000a0")}
def sheets():
    """배우 시트: 프레임 64×64, 접지 경계는 위에서 60행. 모든 프레임을 땅에 놓고, 등장은 걷기의 앞 두 프레임이다."""
    for who,(left,colors) in WHO.items():
        grid.palette(colors); made={}
        for clip,n in {**CLIPS,"walk":WALK.get(who,CLIPS["walk"])}.items():
            w=made[clip]=Image.new("RGBA",(64*n,64))
            for i in range(n):
                raw=f"{D}{who}/frames/{clip}-{i}.png"; own=not os.path.exists(raw)
                s=Image.open(f"{D}{who}/approved.png").convert("RGBA") if own else grid.clean(grid.read(raw,n=56,cell=18,margin=8)[0]); b=s.getbbox()
                w.paste(s.crop(b),(64*i+(left if own else 4+b[0]),60-(b[3]-b[1])))
        made["enter"]=made["walk"].crop((0,0,128,64))
        for clip,w in made.items(): yield f"{who}/{clip}.png",w
if __name__=="__main__":
    for path,im in sheets():
        for root in(sys.argv[1:] or [I+"art/actors",I+"client/Assets/Battle/Actors"]):
            os.makedirs(os.path.dirname(f"{root}/{path}"),exist_ok=True); im.save(f"{root}/{path}")
