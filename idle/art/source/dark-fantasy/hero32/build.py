# 승인한 대기 그림(approved.png)과 생성 원본(frames/, sword/)을 격자로 읽어 배우 시트와 검 그림을 다시 만든다. idle/에서 실행: python3 art/source/dark-fantasy/hero32/build.py
import os
from PIL import Image
import grid
D=os.path.dirname(os.path.abspath(__file__))+"/"; I=D+"../../../../"
CLIPS={"idle":4,"walk":6,"attack":5,"cast":5,"hit":2,"die":4}
EYELIDS={"hit-0","die-0","die-1","die-2"}  # 눈을 감은 프레임
GRIP={0:(11,20),27:(12,25),45:(13,27)}      # 생성 캔버스에서 자루를 쥐는 칸
def sheets():
    """배우 시트: 프레임 48×48, 접지 경계는 위에서 44행. 걷기 첫 프레임은 벌린 다리만큼 한 칸 낮다."""
    for clip,n in CLIPS.items():
        w=Image.new("RGBA",(48*n,48))
        for i in range(n):
            k=f"{clip}-{i}"; s=Image.open(D+"approved.png") if k=="idle-0" else grid.clean(grid.read(f"{D}frames/{k}.png",k in EYELIDS)[0]); b=s.getbbox()
            w.paste(s.crop(b),(48*i+(12 if k=="idle-0" else 4+b[0]),44-(b[3]-b[1])+(k=="walk-0")))
        yield f"actors/hero/{clip}.png",f"Actors/hero/{clip}.png",w
def swords():
    """검 그림: 자루를 쥐는 칸이 41×41의 정가운데라 피벗이 (0.5, 0.5)이고 뒤집어도 격자가 맞는다."""
    grid.palette(grid.SWORD)
    for a,(x,y) in GRIP.items():
        s=grid.clean(grid.read(f"{D}sword/{a}.png")[0]); b=s.getbbox(); o=Image.new("RGBA",(41,41)); o.paste(s.crop(b),(20+b[0]-x,20+b[1]-y))
        yield f"weapons/sword/{a}.png",f"Weapons/sword/{a}.png",o
if __name__=="__main__":
    for make in(sheets,swords):
        for art,unity,im in make():
            im.save(I+"art/"+art); im.save(I+"client/Assets/Battle/"+unity)
