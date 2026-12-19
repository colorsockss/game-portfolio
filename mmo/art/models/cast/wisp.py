"""빛이 스며드는 너덜너덜한 망토와 구리 장식, 그늘 안의 두 눈을 가진 정령."""
from math import sin, cos, tau, pi

import numpy as np
from mathutils import Quaternion, Vector

from forms import add, parts, roundel, section, shell, sides, span, sweep

durations={"Idle":96,"Walk":24,"Attack":27,"Hit":14,"Death":36}
bones={
    "Root":(None,(0,0,0),(0,0,16)),
    "Drift":("Root",(0,0,72),(0,0,87)),
    "Abdomen":("Drift",(0,0,87),(0,-1,110)),
    "Head":("Abdomen",(0,-1,110),(0,-2,131)),
    "Jewel":("Abdomen",(0,-21,104),(0,-24,91)),
    "Veil":("Drift",(0,0,70),(0,3,41)),
    "Vapor":("Veil",(0,3,41),(0,5,17))
}
for s in sides:
    side="_L" if s==1 else "_R"
    bones["Upper"+side]=("Abdomen",(s*18,0,102),(s*34,0,81))
    bones["Lower"+side]=("Upper"+side,(s*34,0,81),(s*39,-11,63))
    bones["Hand"+side]=("Lower"+side,(s*39,-11,63),(s*42,-17,53))
    bones["Cape"+side]=("Abdomen",(s*14,11,104),(s*25,21,81))
    bones["End"+side]=("Cape"+side,(s*25,21,81),(s*35,31,56))
for i in range(8):
    angle=i*pi*.25
    bones["Rag"+str(i)]=("Drift",(14*sin(angle),-14*cos(angle),79),
                        (22*sin(angle),-22*cos(angle),43))


def smooth(a):
    v=np.clip(a,0,1)
    return v*v*(3-2*v)


def shroud(area,seed=0):
    def paint(g,u,v,rgb,relief,rough,shine,strength):
        x,y,z=np.moveaxis(g,2,0)
        angle=u*11+np.cos(3*u+v*9)+.45*np.sin(17*v+7*u)
        slub=np.cos(angle)+.52*np.sin(23*u+v*7+1.29*np.cos(7*u-v*5))
        patch=.34*np.cos(z*.27+u*6+seed)+.42*np.cos(x*.57-y*.48)+.22*np.sin(z*.67-u*5)+.18*slub
        nap=.27*np.sin(u*42+105*v)*np.cos(u*46-93*v)
        deep=np.array([.042,.068,.113])
        cloth=np.array([.196,.275,.303])
        cyan=np.array([.238,.713,.697])
        sea=np.array([.489,.954,.889])
        if area=="void":
            rgb[:]=[.015,.024,.038]
            rough[:]=.96
            relief[:]=.001*patch
            return
        if area=="hood":
            distance=np.abs(v-.778)
            wear=.13+.37*smooth((v-.3)*1.9)
            glow=np.zeros_like(v)
        elif area=="cowl":
            distance=np.abs(v-.222)
            wear=.38+.38*(1-v)
            glow=.26*smooth((1-v)*2)
        else:
            distance=np.abs(v-.91)
            wear=.61+.19*np.cos(u*2)
            down=smooth((87-z+4*patch)*.014)
            glow=.71*down+.5*smooth((v-.66+.126*patch)*3.3)
            if area=="lining":glow=.24+.81*down+.29*v
            if area=="finger":glow=.68+.33*v
            if area=="sleeve":glow=.28*smooth((95-z)/27)+.12*v
        grain=.63*np.sin(u*51-15*v+.37*slub)+.47*np.cos(u*63+41*v+np.cos(angle))
        wear+=.04*grain
        shade=smooth(wear+.224*patch+.071*slub)
        rgb[:]=deep+(cloth-deep)*shade[...,None]
        light=smooth(glow+.11*patch+.037*slub+.032*grain)
        rgb[:]+=(cyan-rgb)*light[...,None]
        rgb[:]+=(sea-rgb)*smooth((glow+.11*patch-.86)*2.43)[...,None]
        relief[:]=.005*slub+.01*patch+.006*nap+.003*grain
        rough[:]=.745+.041*slub-.29*light
        shine[:]=.022
        strength[:]=.886+.16*patch+.053*slub+.17*nap+.073*grain
        if area in ("hood","cowl"):
            # 두 줄의 금실 사이에 마름모를 수놓고 가장자리는 닳게 한다.
            dist=distance+.0014*slub
            piping=np.exp(-((dist-.009)/.009)**2)+np.exp(-((dist-.054)/.008)**2)
            leaf=np.exp(-((dist-.032-.015*np.cos(u*18))/.0096)**2)
            brass=np.array([.621,.514,.347])
            braid=np.clip(piping+.83*leaf,0,1)*(.9+.09*patch)
            rgb[:]+=(brass-rgb)*braid[...,None]
            shine[:]=np.maximum(.022,braid*.83)
            relief[:]+=.011*braid
            rough[:]-=.32*braid
    parts[-1].paint=paint

def hood():
    def arch(u,v):
        # 후두부에서 시작해 개구부를 감싼 뒤 안쪽으로 접힌다.
        y,w,h=[section(v,a) for a in [(17,15,12,7,1,-5,-11,-16.8,-20.7,-23,-21,-16),
                (1.4,7.2,12.7,15.7,17,17.61,18,17.2,15.1,13.77,12.74,12.32),
                (1.1,7.2,12.6,16.3,17.84,18.31,18.26,17.96,17.2,16.71,16.18,15.9)]]
        base=np.cos(u)
        folds=1+.038*np.cos(7*u-1.71*v)+.016*np.cos(u*13+v*4)
        peak=np.maximum(-base,0)**11
        x=w*np.sin(u)*folds*(1+.12*base)
        z=125.6-h*base*folds+6.16*peak-.96*np.cos(u*4)*v
        return np.stack((x,y+.49*v*base*9-3*peak*v,z),2)
    add("Head","smoke",arch,16,30,weight=18,fine=3.74)
    shroud("hood")
    roundel("Head","black",(0,-10.76,124.76),(14.61,9.83,16.16),20,r=10,weight=9)
    shroud("void")
    for s in sides:
        def narrow(g,u,v,s=s):
            g[:,:,2]+=.21*(s*g[:,:,0]-5.)
        roundel("Head","gem",(s*5.12,-20.03,125.89),(1.86,1.21,1.82),10,cut=narrow,weight=5)
        roundel("Head","snow",(s*5.1,-21.12,125.83),(.32,.26,.94),7,cut=narrow)
    # 마름모 브로치 안의 결정을 별도 조각으로 두어 빛나는 부분과 금속의 경계를 남긴다.
    for mat,k,depth in [("brass",1.,-27.54),("gold",.91,-28.25),("black",.76,-28.96),("gem",.684,-29.59)]:
        shell("Jewel",mat,[(94-11*k,.49,.56),(94-1.6*k,7.87*k,2.1),(94+1.15*k,8.1*k,2.13),
              (94+11*k,.63,.68)],0,depth,8,weight=4,box=.72)
    span("Jewel","gold",(0,-28.33,84.73),(0,-28.61,79.97),1.18,.32,7)
    for s in sides:
        for j in range(2):
            sweep("Abdomen","gold" if j==0 else "brass",[(s*5,-27.43,95.86),(s*13.9,-24.31,96.57-j*2.86),
                  (s*22.7,-18.23,101.31-j*1.42),(s*28.71,-7.37,103-j)],
                  [.59,.68,.65,.32],6,r=7)
        roundel("Abdomen","gold",(s*15.61,-23.54,98),(1.17,1.42,1.64),7)


def stole():
    for j in range(3):
        def hem(g,u,v,j=j):
            front=np.maximum(0,np.cos(u))
            rag=np.sin(4*u+.92*j)+.8*np.sin(7*u+.64*j)+.37*np.cos(13*u)
            g[:,:,2]-=(1-v)**1.65*(13.*front**5+9.6*(1-front)**2+3.63*rag)
        z=96.2+j*6.86
        a=39-5.8*j
        shell("Abdomen","smoke",[(z+4.8,a*.79,18.6-j*1.85),(z,a,23.1-j*1.68),(z+4.51,a-.61,23.17-j*1.85),
              (z+9.23,a*.83,21.1-j*1.65),(z+12.76,a*.61,17.8-j*.66),
              (z+13.12,a*.47,15.71-j*.51)],0,-.41,35,r=12,cut=hem,weight=10,fine=2.77,fold=.159,flutes=11)
        shroud("cowl",j)
    shell("Abdomen","smoke",[(58,9.5,8.1,1.27),(70,16.26,13.1),(86,20.19,15.7),
          (97,23.2,17.46),(104,18,14.72),(112,11.76,11.91)],0,0,19,r=11,weight=6,fine=2.1,fold=.28)
    shroud("sleeve")


def strand(key,path,widths,seed,area="fray",fold=.28):
    # 너비와 두께가 다른 원단이 바람에 한 바퀴 미만으로 말린다.
    sweep(key,"fog",path,widths,7,r=8,aspect=fold,twist=1.31*cos(2.13*seed+.4),weight=2.2,fine=1.31)
    shroud(area,seed)


def train():
    for i in range(8):
        angle=i*pi/4
        x,y=sin(angle),-cos(angle)
        height=40+14*sin(i*2.43)
        for j in range(2):
            def point(r,z,skew):
                return (x*r-y*skew,y*r+x*skew+(86-z)*.23,z)
            long=j==0
            end=height-4+11*j
            r=21.1+4*j
            strand("Rag"+str(i),[point(13,95,0),point(19.7,83-j*2,2+j*3),point(r+3,71,3.5+j),
                point(r+2,min(67,end+14),4+cos(i*3)*3),point(r+5,min(69,end+7),6.7),point(r+4,end,3.6)],
                [7.46,10.81,9.21,6.72,3.51,.19],i+.73*j,"lining" if long and i%2 else "fray",.38)
    shell("Veil","fog",[(17,1.1,1.24,14),(29,7.1,7.13,10),(49,12.61,13.6,7),
          (65,14.74,13.71,4),(83,17.,13.1)],0,0,16,r=11,fold=.4,weight=6,fine=1.87)
    shroud("lining")
    for i in range(5):
        x,y=sin(i*tau/5),-cos(i*tau/5)
        strand("Vapor",[(10*x,11*y+5,64),(13*x,14*y+7,49),(10*x,9*y+13,37),(7*x-6,8*y+16,21),
               (2*x+2,3*y+11,9+4*cos(i*3))],[8.,7.84,6.73,4.72,.24],i,"lining",.5)

def limbs():
    for s in sides:
        side="_L" if s==1 else "_R"
        upper,lower,hand=("Upper"+side,"Lower"+side,"Hand"+side)
        sweep(upper,"smoke",[(17*s,0,103),(24*s,0,97),(32*s,0,85),(35*s,0,79)],
              [6.,10.27,7.51,5.96],12,r=7,weight=5,fine=1.58)
        shroud("sleeve")
        sweep(lower,"smoke",[(32*s,0,86),(34*s,0,81),(37*s,-5,72),(39*s,-11,62)],
              [4.11,7.61,6.96,5.51],12,r=7,weight=5,fine=1.58)
        shroud("sleeve")
        for j in range(2):
            strand(lower,[(s*34.9,.1,83),(s*(40+j*2),2.87,73),(s*(47+j),6.73,65),
                     (s*(43+j*4),13.8,48+j*7)],[4.52,6.16,3.83,.25],j+4)
        sweep(hand,"fog",[(39*s,-10,66),(40*s,-14,59),(42*s,-17,55)],
              [3.73,4.56,3.21],10,r=5,aspect=.75,weight=3)
        shroud("finger")
        for j in range(4):
            x=39.21+j*1.77
            end=45+abs(j-1.4)*1.8
            sweep(hand,"fog",[(x*s,-16,57),((x+.98)*s,-18,52),((x+1.23)*s,-21,end+2),
                  ((x+1.31)*s,-23,end)],[1.29,1.08,.72,.11],6,r=5,fine=.7)
            shroud("finger",j)
        sweep(hand,"fog",[(38.74*s,-14.89,60),(35*s,-18,55),(35.81*s,-22,51)],
              [1.73,1.51,.23],6)
        shroud("finger")
        for j in range(3):
            strand("Cape"+side,[(s*(11+j*5),8.1,105),(s*(18+j*5),16,98),(s*(21+j*4),21,86),
                  (s*(24+j*7),26,76),(s*(31+j*5),29,65+j*5)],
                  [6.27,9.75,7.14,5.2,.22],j+8)
            strand("End"+side,[(s*(19+j*4),18,92),(s*(24+j*4),23,79),(s*(28+j*6),28,69),
                  (s*(35+j*6),33,61),(s*(36+j*5),39,46+j*6)],
                  [4.3,6.82,6.16,3.71,.18],j+11)


def shape():
    hood()
    stole()
    train()
    limbs()


def skin(game):
    for key in bones:
        if not game.vertex_groups.get(key):
            game.vertex_groups.new(name=key)
    for vertex in game.data.vertices:
        x,y,z=vertex.co
        key=game.vertex_groups[vertex.groups[0].group].name
        if key.startswith(("Rag","End","Lower")) or key in ("Veil","Vapor","Abdomen"):
            start=bones[key][1][2]
            blend=smooth((z-start+9.6)/16.5) if key!="Abdomen" else smooth((start-z)/17)
            parent=bones[key][0]
            if blend>0:
                game.vertex_groups[key].add([vertex.index],float(1-blend),"REPLACE")
                game.vertex_groups[parent].add([vertex.index],float(blend),"REPLACE")

def pose(clip,f):
    def rx(x):return Quaternion((1,0,0),x)
    def ry(y):return Quaternion((0,1,0),y)
    def rz(z):return Quaternion((0,0,1),z)
    phase=tau*f
    run=float(clip=="Walk")
    hit=(sin(pi*f)**2 if clip=="Hit" else 0.)
    fall=float(smooth((f-.16)/.71)) if clip=="Death" else 0.
    # 서버의 300 ms 타점에 손과 상체가 가장 멀리 나간다. 끝에서는 바인드 위치로 돌아온다.
    wind=strike=0.
    if clip=="Attack":
        frame=f*durations[clip]
        wind=float(smooth(frame/4)*smooth((8-frame)/4))
        strike=float(smooth((frame-4)/5)*smooth((24-frame)/15))
    drift=Vector((2.67*sin(phase),.96*cos(phase)-62*strike+8*wind+7*hit,
                  74.+3.37*sin(phase*2)+3*wind-5*strike-36*fall))
    rot={"Drift":rx(.12*run+.23*strike-.24*hit-.37*fall),
         "Abdomen":rz(.06*sin(phase)-.48*wind+.38*strike)@rx(.37*run+.59*strike-.41*hit-1.21*fall),
         "Head":rz(.14*sin(phase)+.2*wind)@rx(.1*run+.07*cos(phase*2)+.19*strike-.32*hit-1.18*fall),
         "Jewel":rz(.06*sin(phase)-.48*wind+.38*strike)@rx(.29*run+.048*cos(phase*2)+.48*strike-.31*hit-1.12*fall),
         "Veil":ry(.14*cos(phase))@rx(.29+.44*run+.37*strike+1.2*fall),
         "Vapor":ry(.18*cos(phase-.6))@rx(.17+.71*run+.53*strike+1.5*fall)}
    for i in range(8):
        p=phase-i*.61
        rot["Rag"+str(i)]=rz(.13*sin(p))@ry(.14*cos(p))@rx(.08+.73*run+.39*strike+.14*sin(2*p)+1.34*fall)
    for s in sides:
        side="_L" if s==1 else "_R"
        sway=.12*cos(phase*2+s*.8)
        reach=strike if s==-1 else .46*strike
        rot["Upper"+side]=rz(-s*.38*wind-s*reach*.17)@ry(-s*(.059+sway+.57*wind-.24*reach))@rx(
            .23*run-.09+.48*wind-1.52*reach-.44*hit+.96*fall)
        rot["Lower"+side]=rz(-s*.23*reach)@ry(-s*(sway+.29*wind))@rx(
            .31*run-.13-.35*wind-1.13*reach-.67*hit+1.18*fall)
        rot["Hand"+side]=rz(-s*.17)@rx(.29*run-.08+.12*sin(phase*2+s)-.72*reach-.54*wind+1.32*fall)
        rot["Cape"+side]=ry(-s*(.12*sway+.23*wind))@rx(.18+.26*run+sway+.19*strike+.41*fall)
        rot["End"+side]=ry(-s*.11*sin(phase-.9))@rx(.18+.25*run+.21*sin(phase*2-.91)+.31*strike+.61*fall)
    return rot,{"Drift":drift}

