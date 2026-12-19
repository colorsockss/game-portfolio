"""흰사슴의 고목림. 길의 빈자리와 이끼·꽃·낙엽의 위치를 지면과 입체 식생이 공유한다."""
from functools import lru_cache
import math
import random

import numpy as np


def gap(x, z):
    u, v = (x-z)*.7071, (x+z)*.7071
    # 고목 사이로 휘어진 길과 성소 앞의 공터를 하나로 잇는다.
    return min(abs(u-2*math.sin(v*.23))-1.37, math.hypot(x,z)-2.4)


@lru_cache(maxsize=1)
def thickets():
    from layout import ground, zones
    cx,cz = zones[2]
    kinds, cores, trees = {}, [], []
    for line in (ground.parents[1]/'shared/data/files/Map.tsv').read_text().splitlines():
        row = line.split()
        if not row:
            continue
        if row[0]=='kind':
            kinds[row[1]] = (int(row[2]),int(row[3]),int(row[4]),row[6])
        elif row[0]=='object':
            w,h,solid,key = kinds[row[1]]
            x,z,a = map(int,row[2:])
            if a%180:
                w,h = h,w
            x,z = x+w*.5-cx,z+h*.5-cz
            if not solid or max(abs(x),abs(z))>29:
                continue
            if key=='SM_BattleElderOak':
                trees.append((x,z))
                cores.append((x,z,1.74))
            else:
                cores.append((x,z,.48*min(w,h)))
    rng = random.Random(6120)
    items = []

    def add(x,z,size,shade):
        if max(abs(x),abs(z))>27 or gap(x,z) < .35*size:
            return
        if any(math.hypot(x-u,z-v)<r for u,v,r in cores):
            return
        if any(math.hypot(x-u,z-v)<.66*(r+size) for u,v,r,_ in items):
            return
        items.append((x,z,size,shade))

    # 대형 고목의 드리운 그늘에는 더 크고 짙은 잎을 두고, 빈 숲길에는 낮은 군락을 둔다.
    for x,z in trees:
        for n in range(8):
            a = math.tau*(n+rng.random()*.68)/8
            r = rng.uniform(2.4,4.4)
            add(x+r*math.cos(a),z+r*math.sin(a),rng.uniform(.85,1.54),True)
    for distance,target in ((12,91),(25,143)):
        for _ in range(310):
            if len(items)>=target:
                break
            x,z = rng.uniform(-distance,distance),rng.uniform(-distance,distance)
            add(x,z,rng.uniform(.67,1.38),False)
    return items


def flora():
    """한 포기씩 고르게 흩어지지 않도록 큰 군락과 작은 군락의 간격을 달리한다."""
    rng = random.Random(171)
    for i,(cx,cz,size,woodland) in enumerate(thickets()):
        a = rng.uniform(0.,math.tau)
        kinds = ('fern','fan','fan','spike') if woodland else ('fern','fan','spike','fan','spike')
        count = rng.randint(2,5)
        for n in range(count):
            ang = a + n*math.tau/count + rng.uniform(-.37,.37)
            r = 0. if n==0 else size*rng.uniform(.42,1.09)
            x,z = cx+r*math.cos(ang),cz+r*math.sin(ang)
            if gap(x,z)<.03:
                continue
            kind = kinds[i%len(kinds)] if n==0 else rng.choice(('fan','grass','grass','spike'))
            yield x,z,(1. if n==0 else rng.uniform(.52,.79))*size,kind,woodland


def floor(x,z,base,height,rough,glow,grain,lumps,clouds):
    axis = x[0,:]
    def place(u,v,r):
        ii = slice(*axis.searchsorted((u-r,u+r)))
        jj = slice(*axis.searchsorted((-v-r,-v+r)))
        return jj,ii
    def unit(t):
        return np.clip(t,0.,1.)
    def wash(color,weight):
        base[:] += (np.asarray(color)-base)*weight[...,None]

    u,v = (x-z)*.7071,(x+z)*.7071
    winding = u-2*np.sin(v*.23)+lumps*.41+clouds*.71
    trail = unit((1.57-abs(winding)+.28*np.sin(v*.56)+.38*grain)*1.4)
    open_area = unit((3.6-np.hypot(x,z)+lumps*.55)*.72)
    ground = np.maximum(trail,open_area*.72)
    trunks = np.zeros_like(x)
    roots = np.zeros_like(x)
    for cx,cz,r,woodland in thickets():
        p = place(cx,cz,r*2.5)
        d = np.hypot(x[p]-cx,z[p]-cz)/r
        mound = unit(1.6-d*.82+.33*lumps[p]+.16*grain[p])
        trunks[p] = np.maximum(trunks[p],mound)
    for cx,cz,r,kind,shade in flora():
        scale = (.42 if kind=='fern' else .26)*r
        p = place(cx,cz,scale*2.5)
        d = ((x[p]-cx)**2+(z[p]-cz)**2)/scale**2
        roots[p] = np.maximum(roots[p],np.exp(-d))
        if kind=='spike':
            glow[p] = np.maximum(glow[p],.045*np.exp(-d*.48))
    moss = unit(.23 + trunks*.67 + .64*clouds + .37*lumps + .14*grain)*(1.-ground)
    wash((51.,89.,47.),moss*.82)
    wash((56.,77.,67.),ground*.73)
    puddle = ground*unit((lumps*.76+.28*clouds-.115+grain*.12)*6.)
    wash((25.,56.,54.),puddle*.71)
    # 습기가 고이는 낮은 곳은 매끄럽게, 푹신한 이끼 아래는 어둡게 한다.
    height *= 1.-.55*puddle
    height += .046*moss + .04*trunks - .084*ground - .018*puddle
    rough[:] = rough-.33*puddle-.072*ground+.067*moss
    base *= (1.-.54*roots-.12*trunks)[:,:,None]
    litter(x,z,base,height,rough,place)


def litter(x,z,base,height,rough,place):
    # 축축한 낙엽은 길 가장자리와 나무 아래에 쌓이고 잎맥을 따라 두 면의 밝기가 달라진다.
    rng = random.Random(972)
    saved = 0
    for _ in range(225):
        cx,cz = rng.uniform(-25.,25.),rng.uniform(-25.,25.)
        if gap(cx,cz)<-.6:
            continue
        angle = rng.uniform(0.,math.tau)
        count = rng.randint(3,19)
        for n in range(count):
            u,v = cx+rng.gauss(0,.63),cz+rng.gauss(0,.55)
            a = angle+rng.uniform(-1.48,1.48)
            c,s = math.cos(a),math.sin(a)
            length = rng.uniform(.072,.171)
            span = length*rng.uniform(.31,.52)
            p = place(u,v,length*1.22)
            dx,dz = x[p]-u,z[p]-v
            t,h = (dx*c+dz*s)/length,(dz*c-dx*s)/span
            h += .23*t*t
            alpha = np.clip((1.-t*t-abs(h))*2.1,0.,1.)
            color = np.array(rng.choice([(113,76,41),(143,112,53),(96,68,32),(94,104,46),(73,79,44)]))
            tint = color*(1.+.14*h-.3*abs(t))[:,:,None]
            base[p] += (tint-base[p])*alpha[:,:,None]*rng.uniform(.49,.86)
            height[p] += alpha*.035
            rough[p] -= alpha*.13
            saved += 1
    print("Grove layers",len(thickets()),saved,flush=True)


def grow(verts, faces, colors, attrs, tint, anchors):
    """고사리, 통잎, 꽃대를 접어 만든다. 바람의 세기는 줄기와 잎이 만나는 곳에서 같다."""
    rng = random.Random(299)
    sin,cos,tau = math.sin,math.cos,math.tau

    def point(x,z,h,dye,light,k):
        verts.append((z,-x,h))
        colors.append(tint(dye,light))
        attrs.append((k,phase))
        anchors[len(verts)-1] = (cx,cz,0.)
        return len(verts)-1

    def blade(angle,radius,lift,width,dye,softness):
        dx,dz = cos(angle),sin(angle)
        y0 = -.014
        old = []
        # 통잎의 굽힘에는 두 단을 더 쓰고 풀잎에서는 한 단을 뺀다.
        steps = 6 if kind=="fan" else 3 if kind=="grass" else 4
        twist = sin(phase*3.3+angle*3.7)
        tinting = .82+.14*cos(2.37*angle+phase)
        for i in range(steps+1):
            t = i/steps
            a = radius*t**1.22
            half = width*(.045+sin(math.pi*t**(1.08+.23*twist))**.76)
            h = y0+lift*t*(1.94-(1.09+.33*sin(angle*1.94+phase))*t)
            row = []
            for side in (-1,0,1):
                lateral = side*half*(1+.09*side*twist)+.36*width*sin(1.5*math.pi*t)*twist
                ridge = half*.23 if side==0 else side*.48*half*sin(angle+4.7*t)
                v = point(cx+a*dx-dz*lateral,cz+a*dz+dx*lateral,h+ridge,
                          dye,(.15+.78*t**.74)*tinting*(1.11 if not side else .81),softness*t)
                # 잎 너비와 길이를 펴서 잎맥과 바람 모두에 쓴다. 뿌리의 길이 좌표는 0이다.
                attrs[v] = (2.5+.26*side,t)
                row.append(v)
            if i:
                for k in range(2):
                    faces.append((old[k],row[k],row[k+1],old[k+1]))
            old = row

    def frond(angle,dye):
        radius = size*rng.uniform(.44,.88)
        height = size*rng.uniform(.36,.72)
        dx,dz = cos(angle),sin(angle)
        def curve(t,side,offset,h,gain):
            reach = radius*t**1.42 + offset
            depth = height*t*(2.-1.37*t)+h-.014
            return point(cx+reach*dx-side*dz,cz+reach*dz+side*dx,depth,dye,
                         (.19+t**.6*.86)*gain,.58*t)
        old = None
        for j in range(10):
            t = j/9
            w = (.011-.007*t)*size
            stem = (curve(t,-w,0.,0.,1.04),curve(t,w,0.,0.,1.04))
            if old:
                faces.append((old[0],stem[0],stem[1],old[1]))
            if 0 < j < 9:
                for k in (-1,1):
                    reach = size*(.05+.095*sin(math.pi*t))*(1.07-.4*t)*rng.uniform(.83,1.13)
                    # 한 장을 두 겹으로 접어 날개 가장자리와 가운데에서 다른 명암을 낸다.
                    root = stem[int(k>0)]
                    a = curve(t,k*reach*.51, .024*size,.042*size,1.14)
                    b = curve(t,k*reach*.39,-.013*size,.015*size,.74)
                    c = curve(t,k*reach*.52, .055*size,.018*size,.82)
                    tip = curve(t,k*reach, .069*size,.009*size,1.05)
                    for tri in ((root,c,a),(root,a,b),(a,c,tip),(b,a,tip)):
                        faces.append(tri if k>0 else tri[::-1])
            old = stem

    def flowers(angle):
        dx,dz = cos(angle),sin(angle)
        height = rng.uniform(.38,.61)*size
        radius = rng.uniform(.18,.34)*size
        stalk = []
        petal = rng.choice(['7bafda','6ecaba','83cdd1','afddd2'])
        for j in range(6):
            t = j/5
            reach = radius*t**2
            x,z,h = cx+dx*reach,cz+dz*reach,(1.5-.55*t)*t*height-.015
            w = size*(.008-.004*t)
            pair = (point(x+w*dz,z-w*dx,h,'779554',.44+.51*t,.55*t),
                    point(x-w*dz,z+w*dx,h,'779554',.44+.51*t,.55*t))
            if stalk:
                faces.append((stalk[0],pair[0],pair[1],stalk[1]))
            stalk=pair
            if j<3:
                continue
            tilt = angle+(j%2-.5)*2.9
            spread = size*(8-j)*.017
            for n in range(5):
                a = tilt+n*tau/5
                def petal_vertex(rotation,span,slope,gain):
                    return point(x+cos(rotation)*span*spread,z+sin(rotation)*span*spread,
                                 h+slope*spread,petal,gain,.55*t)
                l = petal_vertex(a-.63,.63,.51,.55)
                r = petal_vertex(a+.63,.63,.51,.61)
                left = petal_vertex(a-.39,.895,.73,.89)
                right = petal_vertex(a+.39,.895,.73,.89)
                tip = petal_vertex(a,1.,.79,1.)
                faces.extend([(stalk[0],l,r),(l,tip,r),(l,left,tip),(r,tip,right)])
            bud = [point(x+.34*spread*cos(tau*k/5),z+.34*spread*sin(tau*k/5),
                         h+.46*spread,'e8b950',.93,.55*t) for k in range(5)]
            faces.append(tuple(bud))

    for cx,cz,size,kind,dark in flora():
        phase = rng.uniform(0.,tau)
        color = rng.choice(['266148','347644','47803e','547e4b'] if dark else
                           ['347a51','548943','739949','317e55','6c9849','287656'])
        if kind=='fern':
            for k in range(8):
                frond(phase+k*tau/8+rng.uniform(-.17,.17),color)
        elif kind in ('fan','spike'):
            count = 8 if kind=='fan' else 5
            reach = size*(1. if kind=='fan' else .63)
            for k in range(count):
                a = phase + k*tau/count + rng.uniform(-.25,.25)
                blade(a,reach*rng.uniform(.27,.52),reach*rng.uniform(.24,.6),reach*rng.uniform(.056,.109),color,.55)
            if kind=='spike':
                for k in range(rng.randint(1,3)):
                    flowers(phase+2.36*k)
        else:
            for k in range(9):
                a = phase+k*tau/9+rng.uniform(-.24,.24)
                blade(a,size*rng.uniform(.20,.39),size*rng.uniform(.32,.65),size*.029,color,.87)
    print('Grove plants',len(list(flora())),sum(len(f)-2 for f in faces),flush=True)

