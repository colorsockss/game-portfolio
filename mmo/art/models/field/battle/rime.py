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

def snow(x, z, detail, clouds, lumps, grain):
    thaw, trees = floor_masks(x,z)
    # 눌린 얼음 사이로 새눈이 남고 보행이 잦은 중심에서만 얼음 결이 비친다.
    cross = x - approach(z)
    d = np.abs(cross + .61*clouds + .23*lumps)
    walk = smooth(3.5, .73, d+.16*grain)*smooth(8.,4.6,z)
    packed = walk*smooth(-.53,.12,.85*lumps+clouds+.14*grain+.26*walk)
    ice = smooth(.13,.57,.52*clouds+.33*lumps+.085*grain+.34*packed)*walk
    dark = smooth(.36,.94,thaw+.48*lumps+.12*detail)*smooth(0.,.32,thaw)
    fissure = cracks(x,z)*ice
    # 넓게 쌓인 새눈 사이에 바람이 드러낸 단단한 층과 짧은 초승달 모양의 턱을 남긴다.
    lee = np.zeros_like(x)
    scour = np.zeros_like(x)
    axis = x[0]
    rng = random.Random(8412)
    exposure = smooth(-.30, .34, -.69*clouds + .38*lumps + .16*grain)
    for _ in range(535):
        cx, cz = rng.uniform(-31,31), rng.uniform(-31,31)
        angle = .52 + .44*math.sin(cz*.36+cx*.18) + rng.uniform(-.43,.43)
        nx, nz = math.cos(angle), math.sin(angle)
        span = rng.uniform(.63,2.46)
        width = span*rng.uniform(.19,.58)
        bend = rng.uniform(.24,1.83)
        lean = rng.uniform(-.53,.53)
        reach = span + width*(1.48+bend+abs(lean)) + .18
        ix = slice(*axis.searchsorted([cx-reach,cx+reach]))
        iz = slice(*axis.searchsorted([-cz-reach,-cz+reach]))
        px, pz = x[iz,ix]-cx, z[iz,ix]-cz
        t = (px*nx+pz*nz)/span
        q = (pz*nx-px*nz + .16*lumps[iz,ix] + .022*grain[iz,ix])/width - bend*t*t - lean*t
        cap = smooth(1.,.21,abs(t)) * (1.-.96*walk[iz,ix]) * rng.uniform(.39,1.)
        cap *= .24 + .76*exposure[iz,ix]
        # 1차 미분이 이어지는 완만한 바람받이와 반대편의 작은 그늘을 따로 굽는다.
        ridge = smooth(-1.53,-.18,q) * smooth(.21,-.12,q)
        edge = smooth(-.06,.22,q) * smooth(.93,.21,q)
        lee[iz,ix] = np.maximum(lee[iz,ix], cap*ridge)
        scour[iz,ix] = np.maximum(scour[iz,ix], cap*edge)
    crust = smooth(.04,.29, exposure*.34 - .41*lumps + .11*grain - .14) * (1.-walk)
    fleck = smooth(.34,.64, grain*.73 + detail*.105 + .22*lumps) * crust

    # 길가의 거친 서리와 매끈한 속얼음은 작은 법선과 거칠기까지 다르게 굽는다.
    color = np.empty((*x.shape,3),dtype='f')
    color[:] = (201,222,246)

    def wash(rgb, amount):
        color[:] += (np.array(rgb,dtype='f')-color)*amount[:,:,None]

    wash((245,249,255),smooth(-.45,.34,.63*clouds+.43*lumps+.59*lee))
    wash((175,203,231),.34*crust)
    wash((151,187,222),np.maximum(.52*scour,.43*trees))
    wash((244,251,255),.85*fleck)
    wash((127,162,194),.53*walk + .27*packed)
    wash((65,131,163),.87*ice)
    wash((97,99,112),.41*dark)
    wash((211,242,255),.92*fissure)
    # 빙판 주변의 미세한 얼음 조각과 흩어진 자갈.
    grit = smooth(.19,.94,detail*.31+grain+.32*lumps)*smooth(.2,.57,walk+.73*thaw+.36*trees)
    chips = smooth(.44,.96,grain-.39*detail)*walk
    wash((71,83,100),grit*.67)
    wash((222,238,244),chips*.87)
    height = .035*lumps + .017*grain + .011*detail + .134*lee - .042*scour + .048*fleck - .063*crust
    height = height*(1.-.69*ice) - .078*walk - .054*fissure + .068*grit + .074*chips
    shade = .941 + clouds*.068 + lumps*.054 + detail*.037 + .085*lee - .079*scour - .081*trees + .058*fleck
    rough = .816 + grain*.107 - .123*crust + .082*lee - walk*.118 - ice*.402 + .154*fissure - dark*.259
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
        attrs[j] = (.5+z/20.,.5-neg_x/20.)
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
