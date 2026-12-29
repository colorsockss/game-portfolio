"""서리늑대 관문으로 향하는 얼음길과 바람이 쌓은 눈."""
from functools import lru_cache
import math
import random

import numpy as np

from layout import placements


def smooth(a, b, t):
    k = np.clip((t-a)/(b-a), 0., 1.)
    return k*k*(3.-2.*k)


def approach(z):
    # 남서쪽의 숲길을 문 가운데로 잇고 성벽 뒤를 따라 갈라 놓는다.
    return .57*np.minimum(z, 0.) + 1.06*np.sin(z*.42)*smooth(4., -2., z)


def floor_masks(x, z):
    # 열기와 나무 아래의 가림은 실제 화로와 전나무 자리에서 구한다.
    axis = x[0]
    thaw = np.zeros_like(x)
    shade = np.zeros_like(x)
    for key, px, pz, w, h, solid in placements(7):
        fire = key == "SM_BattleFireBowl"
        if not fire and key != "SM_BattleFir":
            continue
        radius = 1.63 if fire else 3.65
        ix = slice(*axis.searchsorted([px-radius, px+radius]))
        iz = slice(*axis.searchsorted([-pz-radius, -pz+radius]))
        d = np.hypot(x[iz,ix]-px, z[iz,ix]-pz)
        field = thaw if fire else shade
        field[iz,ix] = np.maximum(field[iz,ix], smooth(radius, .3*radius, d))
    return thaw, shade


def cracks(x, z):
    # 얼음판의 짧은 균열을 두께 경사가 있는 선분으로 굽는다. 길과 겹치는 부분만 쓴다.
    rng = random.Random(9033)
    axis = x[0]
    lines = np.zeros_like(x)

    def jag(px, pz, direction, length, width):
        for index in range(6):
            angle = direction + rng.uniform(-.54, .54)
            dx = math.cos(angle) * length * rng.uniform(.09,.27)
            dz = math.sin(angle) * length * rng.uniform(.09,.27)
            reach = max(abs(dx),abs(dz))+.085
            ix = slice(*axis.searchsorted([px-reach, px+reach]))
            iz = slice(*axis.searchsorted([-pz-reach, -pz+reach]))
            u, v = x[iz,ix]-px, z[iz,ix]-pz
            t = np.clip((u*dx+v*dz)/(dx*dx+dz*dz), 0., 1.)
            d = np.hypot(u-t*dx, v-t*dz)
            lines[iz,ix] = np.maximum(lines[iz,ix],smooth(width+.021,.003,d)*(1.-.11*index))
            px, pz = px+dx, pz+dz
            if index==1 and length>.8:
                jag(px,pz,direction+rng.choice((-1.,1.)),length*.34,width*.45)
    for _ in range(96):
        pz = rng.uniform(-21., 5.)
        px = float(approach(pz))+rng.uniform(-2.45,2.45)
        jag(px,pz,rng.random()*math.tau,rng.uniform(.5,2.4),rng.uniform(.009,.027))
    return lines

def wave(rng, a, b, pitch):
    """a, b(m) 좌표에서 칸이 pitch(m)인 부드러운 노이즈(-1~1). 바람에 맞춰 돌리거나 늘인 좌표로도 읽는다."""
    grid = rng.random((64, 64), dtype='f')*2.-1.
    a, b = a/pitch[0]+97.3, b/pitch[1]+61.7
    i, j = np.floor(a).astype(int), np.floor(b).astype(int)
    s, t = a-i, b-j
    s, t = s*s*s*(s*(s*6.-15.)+10.), t*t*t*(t*(t*6.-15.)+10.)
    at = lambda di, dj: grid[(j+dj)%64, (i+di)%64]
    return (at(0,0)*(1.-s)+at(1,0)*s)*(1.-t) + (at(0,1)*(1.-s)+at(1,1)*s)*t


def blur(field, radius):
    """가장자리를 되풀이하는 상자 평균을 두 번 한다."""
    for axis in (0, 1, 0, 1):
        pad = [(0,0),(0,0)]
        pad[axis] = (radius+1,radius)
        total = np.cumsum(np.pad(field,pad,mode="edge"),axis=axis,dtype="f8")
        ahead, behind = [slice(None)]*2, [slice(None)]*2
        ahead[axis], behind[axis] = slice(2*radius+1,None), slice(None,-2*radius-1)
        field = ((total[tuple(ahead)]-total[tuple(behind)])/(2*radius+1)).astype("f")
    return field


def tracks(x, z):
    """성문으로 오간 사람의 발자국과 그 곁을 지나간 늑대의 발자국. (패인 곳, 밀려난 테두리)를 돌려준다."""
    rng = random.Random(2207)
    axis = x[0]
    dent, rim = np.zeros_like(x), np.zeros_like(x)

    def press(px, pz, angle, long, wide):
        reach = long*2.1
        ix = slice(*axis.searchsorted([px-reach, px+reach]))
        iz = slice(*axis.searchsorted([-pz-reach, -pz+reach]))
        u, v = x[iz,ix]-px, z[iz,ix]-pz
        a, b = u*math.sin(angle)+v*math.cos(angle), u*math.cos(angle)-v*math.sin(angle)
        d = np.hypot(a/long, b/wide)
        dent[iz,ix] = np.maximum(dent[iz,ix], smooth(1.25,.35,d))
        rim[iz,ix] = np.maximum(rim[iz,ix], smooth(.8,1.3,d)*smooth(2.1,1.3,d))

    def trail(px, pz, angle, count, step, spread, long, wide, turn):
        for index in range(count):
            angle += rng.uniform(-turn, turn)
            px, pz = px+step*math.sin(angle), pz+step*math.cos(angle)
            if max(abs(px),abs(pz)) > 28.:
                return
            side = spread*(1. if index%2 else -1.)
            press(px+side*math.cos(angle)+rng.uniform(-.03,.03), pz-side*math.sin(angle)+rng.uniform(-.03,.03), angle+side*.6, long, wide)

    for _ in range(5):
        trail(rng.uniform(-26.,26.), rng.uniform(-26.,18.), rng.uniform(-.9,.9)+(math.pi if rng.random() < .3 else 0.), rng.randint(22,54), .62, .15, .20, .095, .10)
    for _ in range(6):
        trail(rng.uniform(-26.,26.), rng.uniform(-26.,26.), rng.random()*math.tau, rng.randint(30,80), .38, .085, .085, .07, .16)
    return dent, rim


def snow(x, z, detail, clouds, lumps, grain):
    """바람이 쌓은 새눈. 색은 거의 흰색으로 두고, 눈답게 보이는 둔덕과 결은 높이(m)에서 나온 법선이 만든다."""
    thaw, trees = floor_masks(x,z)
    # 눌린 얼음 사이로 새눈이 남고 보행이 잦은 중심에서만 얼음 결이 비친다.
    cross = x - approach(z)
    d = np.abs(cross + .61*clouds + .23*lumps)
    walk = smooth(3.5, .73, d+.16*grain)*smooth(8.,4.6,z)
    packed = walk*smooth(-.53,.12,.85*lumps+clouds+.14*grain+.26*walk)
    ice = smooth(.13,.57,.52*clouds+.33*lumps+.085*grain+.34*packed)*walk
    dark = smooth(.36,.94,thaw+.48*lumps+.12*detail)*smooth(0.,.32,thaw)
    fissure = cracks(x,z)*ice

    # 바람을 따라 s, 가로질러 t. 물결은 바람받이가 길고 완만하며 반대편이 짧다.
    rng = np.random.default_rng(8412)
    s, t = x*math.cos(.52)+z*math.sin(.52), z*math.cos(.52)-x*math.sin(.52)
    bend = wave(rng,s,t,(5.5,3.6))
    def crest(length, wander, sharp):
        f = s/length + wander*bend + .35*wave(rng,s,t,(length*2.1,length*3.4))
        f -= np.floor(f)
        up = np.where(f < sharp, f/sharp, (1.-f)/(1.-sharp))
        return up*up*(3.-2.*up)
    swell = .62*wave(rng,s,t,(7.4,5.2)) + .38*wave(rng,s,t,(3.1,2.3))
    dune = crest(4.6,.6,.64)*smooth(-.45,.40,wave(rng,s,t,(5.3,3.1)))
    ripple = crest(1.12,1.7,.66)*smooth(.0,.55,wave(rng,s,t,(2.6,1.7)))*smooth(.75,.2,walk)
    soft = wave(rng,s,t,(.72,.46))
    # 바람이 깎은 눈 껍질: 바람받이의 턱은 가파르게 끊기고 뒤로는 길게 사라지는 혀 모양이다. 자리마다 높이가 달라 띠로 이어지지 않는다.
    open_snow = smooth(.55,.12,walk)*smooth(.6,.15,thaw)
    def tongue(length, width, wander, edge):
        f = s/length + wander*wave(rng,s,t,(length*1.3,width)) + .30*wander*wave(rng,s,t,(length*.45,width*.36))
        f -= np.floor(f)
        return smooth(0.,edge,f)*(1.-f)**1.4*smooth(-.10,.55,wave(rng,s,t,(length*1.2,width*1.5)))
    slab = (.076*tongue(3.1,1.7,.84,.17) + .032*tongue(1.3,.80,.75,.23))*open_snow
    # 껍질이 없는 자리에는 손가락 폭의 가는 물결이 드문드문 남는다.
    comb = crest(.40,2.9,.68)*smooth(.15,.60,wave(rng,s,t,(2.9,1.6)))*open_snow
    prints, rim = tracks(x,z)
    height = .34*swell + .21*dune + .042*ripple + .020*soft + slab + .010*comb
    # 길은 밟혀 낮고 고르다. 화로 옆은 녹아 가라앉고, 전나무 밑동에는 눈이 덜 쌓여 우묵하다.
    height = height*(1.-.72*walk)*(1.-.5*ice) - .055*walk - .05*dark - .06*trees - .012*fissure
    height += (.009*rim - .040*prints)*(1.-ice)
    hollow = smooth(.04,-.22,.34*swell + .17*(dune-.5))

    color = np.empty((*x.shape,3),dtype='f')
    color[:] = (240,244,250)

    def wash(rgb, amount):
        color[:] += (np.array(rgb,dtype='f')-color)*amount[:,:,None]

    wash((222,232,245),.75*hollow)
    # 판의 턱 밑과 발자국 안은 하늘빛 그늘이 고이고, 바람에 닳은 등은 희게 남는다.
    lee = np.clip((blur(height,9)-height)/.034,-1.,1.)
    wash((176,199,228),.62*np.clip(lee,0.,1.)*(1.-ice))
    wash((255,255,255),.55*np.clip(-lee,0.,1.)*(1.-ice))
    wash((206,220,236),.55*walk+.25*packed)
    wash((168,190,220),.45*prints*(1.-ice))
    wash((214,226,241),.35*trees)
    wash((65,131,163),.87*ice)
    wash((104,101,104),.62*dark)
    wash((211,242,255),.92*fissure)
    shade = 1. + .012*grain
    rough = .80 + .05*grain - .14*walk - .40*ice + .15*fissure - .26*dark
    print(f"Snow compacted={(packed>.45).mean():.3f} ice={(ice>.33).mean():.3f} thaw={(dark>.4).mean():.3f}", flush=True)
    return color, height, shade, np.clip(rough,.236,.99)


@lru_cache(maxsize=1)
def banks():
    """성문 앞과 나무 밑에 쌓인 눈. 돌과 식물의 중심은 통행을 막는 영역에만 둔다."""
    rng = random.Random(5633)
    out = []
    for key, cx, cz, w, h, solid in placements(7):
        if not solid or key == "SM_BattleFireBowl":
            continue
        if key in ("SM_BattleWolfGate", "SM_BattleFrostRampart"):
            for j in range(int(w)):
                dx = j-w*.5+.5
                if key=="SM_BattleWolfGate" and abs(dx)<1.8:
                    continue
                out.append((cx+dx,cz-h*.5+.35,1.07+rng.random()*.55,"wall"))
        elif key == "SM_BattleFir":
            # 같은 반경에 원을 두르지 않고 바람 아래에 큰 덩어리를 놓는다.
            for j in range(rng.randint(3,5)):
                angle = .52 + (j-1)*1.59 + rng.uniform(-.48,.48)
                r = rng.uniform(1.36,2.18)
                size = rng.uniform(.78,1.43)*(1.22 if j==1 else 1.)
                out.append((cx+math.cos(angle)*r,cz+math.sin(angle)*r,size,"fir"))
        else:
            for side in (-1,1):
                out.append((cx+side*w*.35,cz-h*.37,rng.uniform(.77,1.29),"rock"))
    return out


def grow(verts,faces,colors,attrs,tint):
    """눈이 쌓인 관목과 작은 전나무를 만든다. 매끈한 눈 부분만 법선을 공유한다."""
    rng = random.Random(853)
    rand = rng.uniform
    cos, sin, tau = math.cos, math.sin, math.tau

    def point(x,z,h,col,k,uv):
        verts.append((z,-x,h))
        colors.append(tint(col,k))
        attrs.append(uv)
        return len(verts)-1

    def drift(x,z,r,a,length,height):
        start = rand(-.7,.7)
        ring = []
        n = 13
        rim = []
        for j in range(n):
            t = start+j*tau/n
            bump = 1.+.09*sin(3*t+.63)+.06*cos(t*5.)+rand(-.04,.04)
            rim.append((cos(t)*bump,sin(t)*bump))
        for radius,lift,drift,shade in [(1.,-.013,0.,.68),(.78,.095,-.03,.85),(.49,.66,-.19,.97),(.26,.92,-.26,1.03)]:
            row=[]
            for u,v in rim:
                width = v*radius*(.61-.19*u)*r
                extent = (drift+u*radius)*length*r
                level = lift*height*r*(1.+.19*v-.14*u) if lift>0 else lift
                row.append(point(x+extent*cos(a)-width*sin(a),z+extent*sin(a)+width*cos(a),level,
                                 'e3f0fd',shade+.044*v,(-2.+u*radius*.13,.5+v*radius*.35)))
            if ring:
                for j in range(n):
                    faces.append((ring[j-1],ring[j],row[j],row[j-1]))
            ring=row
        peak = point(x-.28*cos(a)*length*r,z-.28*sin(a)*length*r,height*r,'f2faff',.964,(-2.,.5))
        for j in range(n):
            faces.append((ring[j-1],ring[j],peak))

    for x,z,size,kind in banks():
        a=rand(.14,.82)
        drift(x,z,size,a,rand(1.26,1.93),rand(.116,.201))
        for _ in range(rng.randint(1,3)):
            drift(x+rand(-.73,.73)*size,z+rand(-.65,.08)*size,size*rand(.38,.81),a+rand(-.66,.66),
                  rand(.93,1.59),rand(.13,.23))
    # 바닥과 장식의 피벗을 일치시키고 평면의 접선 방향으로 잔결이 이어지게 한다.
    for j,(z,neg_x,_) in enumerate(verts):
        attrs[j] = (.5+z/20.,.5+neg_x/20.)
    smooth_count = len(faces)

    def sprig(x,z,base,a,length,width,dip,snow):
        # 가지 중심을 따라 휘게 만들고 작은 곁잎은 끝 쪽으로 갈수록 짧게 한다.
        dx,dz=cos(a),sin(a)
        def leaf(t,side,h,light,kind):
            return point(x+length*t*dx-width*side*dz,z+length*t*dz+width*side*dx,
                         base+length*(dip*t+.245*t*t)+width*h,kind,light,
                         (-1.4+side*.129,t))
        for side in (-1,1):
            for j in range(5):
                t = j*.158
                span=(1.-t*.82)*rand(.67,1.11)*side
                dye = rng.choice(('193844','31535c','284c54','29444f'))
                k = .79+.35*t
                faces.append((leaf(t,0,0,k*.68,dye),leaf(t+.22,span*.72,-.04,k,dye),
                              leaf(t+.32,span,-.38,k*1.34,dye),leaf(t+.19,0,0,k,dye)))
        if snow:
            for side in (-1,1):
                row=[]
                stop=rand(.59,.96)
                for t in (0.,.28,.66,1.):
                    width_at=(.45+.31*sin(math.pi*t)-.22*t)*side
                    rim=(leaf(t*stop,0.,.42-.26*t,1.,'f0f8ff'),leaf(t*stop,width_at,.051,.92,'cadce9'))
                    if row:
                        faces.append((*row,rim[1],rim[0]))
                    row=rim

    def fir(x,z,size):
        branch=rand(0.,tau)
        trunk=[]
        for n in range(6):
            ring=[]
            a=n*tau/6
            for h,r in ((-.041,.045),(.82,.016)):
                ring.append(point(x+r*size*cos(a),z+r*size*sin(a),h*size,'524a43',.7,(-.74+.08*cos(a),h+.044*sin(a))))
            if trunk:
                faces.append((trunk[-1][0],*ring,trunk[-1][1]))
            trunk.append(ring)
        faces.append((trunk[-1][0],*trunk[0],trunk[-1][1]))
        for layer,count in enumerate([7,6,5,4]):
            branch+=1.3
            for n in range(count):
                angle=branch+tau*(n+rand(-.25,.25))/count
                h=size*(.28+layer*.169+rand(-.041,.043))
                r=size*(.38-layer*.062)*rand(.85,1.28)
                sprig(x,z,h,angle,r,r*.48,-.54+layer*.154,rng.random()<.68)
        for j in range(3):
            sprig(x,z,size*.77,tau*j/3,.131*size,.077*size,1.24,True)

    def tuft(x,z,span):
        for _ in range(rng.randint(12,21)):
            ang=rand(0.,tau)
            h=rand(.21,.53)*span
            r=rand(.11,.43)*span
            dx,dz=cos(ang),sin(ang)
            a=x+dx*r*.35
            b=z+dz*r*.35
            width=rand(.013,.028)
            color=rng.choice(('745f4a','a9926c','a9a887','677276','98a3a4'))
            def tip(t,w,gain,dye):
                return point(a+r*dx*t*t-dz*w,b+r*dz*t*t+dx*w,-.018+h*t,
                             dye,gain,(.065+.26*t+.02*w,.5+w))
            faces.append((tip(0.,-width,.44,color),tip(0.,width,.44,color),
                          tip(.65,width*.81,.96,color),tip(.65,-width*.81,.96,color)))
            edge='c6cfd0' if rng.random()<.65 else color
            faces.append((tip(.65,width*.81,.96,color),tip(1.,0.,1.02,edge),tip(.65,-width*.81,.96,color)))

    def crystal(x,z,length,rad):
        # 얼음 조각은 기둥과 기울어진 단면이 한 면을 공유해 밑에서 위로 투명해 보이게 한다.
        a=rand(0.,tau)
        dx,dz=rand(-.22,.22),rand(-.18,.18)
        n=rng.choice((4,5,6))
        def edge(k,h,w,dye,shade):
            angle=a+tau*k/n
            r=rad*w
            return point(x+cos(angle)*r+dx*h*length,z+sin(angle)*r+dz*h*length,
                         length*h,dye,shade,(-3.36+.18*w*cos(angle),h+.06*w*sin(angle)))
        for j in range(n):
            shade=rand(.61,1.06)
            foot=(edge(j,-.06,.92,'395d76',.41),edge(j+1,-.06,.92,'395d76',.49))
            u=edge(j,.72+.094*cos(tau*j/n),.83,'7dcce8',shade)
            v=edge(j+1,.72+.094*cos(tau*(j+1)/n),.83,'96d9f6',shade)
            faces.append((*foot,v,u))
            faces.append((u,v,edge(0,1.,0.,'edfcff',1.)))
    trees=0
    for x,z,size,kind in banks():
        if kind=="fir" and rng.random()<.39:
            fir(x,z,size*rand(.92,1.45))
            trees+=1
        elif kind=="rock" or rng.random()<.22:
            for j in range(rng.randint(2,6)):
                crystal(x+rand(-.26,.26),z+rand(-.26,.26),size*rand(.34,.76),rand(.043,.123))
        for _ in range(rng.randint(1,3)):
            tuft(x+rand(-.97,.97),z+rand(-.93,.21),rand(.47,1.17))
    print("Snow banks",len(banks()),"saplings",trees,flush=True)
    return smooth_count
