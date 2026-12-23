# 쓰지 않는 영웅 시안(25×34칸)의 배우 시트를 만든다. 눈이 과하다는 의견으로 2026-12-23에 게임에서 뺐고 지금 영웅은 ../hero32다.
# 점 눈으로 다시 생성할 때 밑그림과 기준으로 쓴다. 실행하면 게임의 영웅 시트를 덮어쓴다. idle/에서 실행: python3 art/source/dark-fantasy/hero34/build.py
import os
from PIL import Image
import grid
D=os.path.dirname(os.path.abspath(__file__))+"/"; I=D+"../../../../"
CLIPS={"idle":4,"walk":6,"attack":5,"cast":5,"hit":2,"die":4}
# 40칸 밑그림의 왼쪽 끝이 48칸 프레임에서 놓이는 칸
LEFT={"idle-0":7,"idle-1":7,"idle-2":7,"idle-3":7,"walk-0":3,"walk-1":5,"walk-2":7,"walk-3":7,"walk-4":7,"walk-5":5,"attack-0":2,"attack-1":5,"attack-2":2,"attack-3":5,"attack-4":7,"cast-0":7,"cast-1":4,"cast-2":3,"cast-3":3,"cast-4":7,"hit-0":0,"hit-1":3,"die-0":8,"die-1":8,"die-2":2,"die-3":3}
def sheets():
    """배우 시트: 프레임 48×48, 접지 경계는 위에서 44행. 걷기 첫 프레임은 벌린 다리만큼 한 칸 낮다."""
    grid.palette(grid.HERO)
    for clip,n in CLIPS.items():
        w=Image.new("RGBA",(48*n,48))
        for i in range(n):
            k=f"{clip}-{i}"; s=Image.open(D+"approved.png") if k=="idle-0" else grid.clean(grid.read(f"{D}frames/{k}.png")[0]); b=s.getbbox()
            w.paste(s.crop(b),(48*i+LEFT[k]+(4 if k=="idle-0" else b[0]),44-(b[3]-b[1])+(k=="walk-0")))
        yield f"actors/hero/{clip}.png",f"Actors/hero/{clip}.png",w
if __name__=="__main__":
    for art,unity,im in sheets():
        im.save(I+"art/"+art); im.save(I+"client/Assets/Battle/"+unity)
