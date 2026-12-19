"""늪의 수련과 갈대. 지면을 구운 물가 지도에서 물과 구조물을 먼저 구분한다."""
from math import cos, sin, tau
from random import Random

from layout import placements

import json
import numpy as np


def scatter(field):
    # 갈대가 수련 끝에 걸리지 않게 서로 반경을 확인한다. 높이와 색 분포가 바뀌어도 배치 난수는 독립적이다.
    rng = Random(4216)
    rand = rng.uniform
    def surface(x,z):
        h,w,_ = field.shape
        return field[int((.5-z/60)*h), int((.5+x/60)*w),2:]

    centers = []
    pads = []
    roots = []
    for _ in range(2700):
        if len(centers) >= 253:
            break
        d = 13.5 if rng.random()<.48 else 25.6
        x,z = rand(-d,d),rand(-d,d)
        depth,rock = surface(x,z)
        if depth < .36 or rock > .63 or (depth>.88 and rng.random()<.54):
            continue
        if any((x-u)**2+(z-v)**2 < 1.79 for u,v in centers):
            continue
        centers.append((x,z))
        height = rand(.32,.69)
        if depth<.65 or rng.random()<.70:
            for _ in range(4):
                u,v = x+rand(-.43,.43),z+rand(-.43,.43)
                shore,blocked = surface(u,v)
                if shore>.42 and blocked<.85:
                    if any((a-u)**2+(b-v)**2<(w+.14)**2 for a,b,w,*_ in pads):
                        continue
                    roots.append((u,v,height*rand(.82,1.2)))
        if depth < .53:
            continue
        bloom = rng.random()<.64
        for j in range(8):
            t = rand(.0,tau)
            span = rand(.1,.83)
            u,v = x+cos(t)*span,z+sin(t)*span
            r = rand(.12,.283) if j<5 else rand(.058,.112)
            wet,contact = surface(u,v)
            if wet<.534 or contact>.76 or any((a-u)**2+(b-v)**2<(r+w+.012)**2 for a,b,w,*_ in pads):
                continue
            if any((a-u)**2+(b-v)**2<(r+.15)**2 for a,b,_ in roots):
                continue
            flower = bloom and r>.182
            pads.append((u,v,r,flower))
            if flower:
                bloom = False
    # 물가 거리장에서는 판자 사이가 수면이다. 나루의 통행 폭 안쪽은 뿌리와 바람에 기우는 잎 끝까지 비운다.
    # 배치 난수를 모두 소모한 다음 제외해 국소적인 통행 폭 변경이 다른 군락의 위치까지 바꾸지 않게 한다.
    for key, cx, cz, w, d, _ in placements(6):
        if key != "SM_BattleFenJetty":
            continue

        def clear(x, z, radius):
            dx, dz = max(0., abs(x-cx)-w*.5), max(0., abs(z-cz)-d*.5)
            return dx*dx+dz*dz > radius*radius

        roots = [(x,z,h) for x,z,h in roots if clear(x,z,1.55*h+.08)]
        pads = [(x,z,r,f) for x,z,r,f in pads if clear(x,z,r+.05)]
    flowers = sum(f for _,_,_,f in pads)
    print("Marsh groups, pads, flowers:",len(centers),len(pads),flowers,flush=True)
    if len(pads)<100 or flowers<35:
        raise ValueError("Not enough open water for the marsh")
    return pads,roots


def shade(target, field, pigment):
    # 수련이 뜬 수면과 갈대 뿌리가 닿은 진흙에 각기 다른 크기의 그늘을 드리운다.
    pads,roots = scatter(field)
    edge = len(field)
    shadow = np.zeros((edge,edge),dtype="f")
    def stamp(x,z,r,weight):
        cx,cy = (.5+x/60)*edge-.5,(.5-z/60)*edge-.5
        span = int(2.1*r*edge/60)+2
        i,j = int(cx),int(cy)
        a,b = np.ogrid[j-span:j+span+1,i-span:i+span+1]
        dist = np.hypot(a-cy,b-cx)*(60./(edge*r))
        region = shadow[j-span:j+span+1,i-span:i+span+1]
        occlusion = weight*np.clip(1.-np.maximum(0.,dist-.76)*1.16,0.,1.)**1.62
        np.maximum(region,occlusion,out=region)
    for x,z,r,_ in pads:
        stamp(x,z,r*1.14,.88)
    for x,z,h in roots:
        stamp(x,z,h*.39,.77)
    field[:,:,0] *= 1.-.69*shadow
    pigment *= 1.-.51*shadow[:,:,None]
    # 3D 메시와 가림 지도가 같은 배치와 범위를 공유한다.
    tmp = target / 'marsh.tmp'
    tmp.write_text(json.dumps(dict(pads=pads,roots=roots)))
    tmp.replace(target / 'marsh.json')


def grow(terrain, verts, faces, colors, attrs, tint):
    rng = Random(4216)
    rand, pick = rng.uniform, rng.choice
    layout = json.loads((terrain / "06/marsh.json").read_text())
    phase = 0.

    def point(x,z,h,c,gain,weight=1.87):
        verts.append((z,-x,h))
        colors.append(tint(c,gain))
        attrs.append((weight,phase))
        return len(verts)-1

    def pad(x,z,y,r):
        # 갈라진 홈을 비워 두고 바깥 가장자리를 살짝 말아 올린다.
        a = rand(0,tau)
        base = pick(['37544d','496d52','3b6758','596b43','434e55','56683d'])
        count = 20 if r>.185 else 14 if r>.112 else 9
        def disk(px,pz,height,gain):
            j = point(px,pz,height,base,gain)
            # 다른 입자 태그 사이의 빈 구간에 잎맥용 원판 좌표만 넣는다.
            ox,oz = (px-x)/r, (pz-z)/(r*.86)
            attrs[j] = (1.66+.116*(ox*cos(a)+oz*sin(a)),.5+.46*(-ox*sin(a)+oz*cos(a)))
            return j
        center = disk(x,z,y,.36)
        arc = []
        gap = rand(.058,.272)
        tear = rng.randrange(2,count-1) if rng.random()<.39 else -1
        for n in range(count+1):
            t = a+gap+n*(tau-gap*2.)/count
            u,v = cos(t),sin(t)
            w = r*rand(.945,1.037)*(1.-.25*(n==tear)-.12*cos(t-a))
            height = r*(.039*sin(3*t+a)+.059*sin(5*t)-.043*cos(t-a))
            near = disk(x+u*w*.53,z+v*w*.46,y+.004+height*.18,rand(.69,1.19))
            far = disk(x+u*w,z+v*w*.86,y+.007+height*.26,rand(.88,1.25))
            if arc:
                p,q = arc[-1]
                faces.extend(((center,p,near),(p,q,far),(p,far,near)))
            arc.append((near,far))

    def lotus(x,z,y,r):
        # 바깥 꽃잎은 물가 쪽으로 펼치고 안쪽 꽃잎은 수술을 감싼다. 접힌 능선에서 반사가 갈린다.
        turn = rand(0,tau)
        hue = pick(['f698cb','cea6ff','f5c5f8','af99ea'])
        for count,span,lift,sweep in ((9,1.,.32,.0),(7,.71,.62,.44),(5,.43,.68,.65)):
            for j in range(count):
                t = turn + j*tau/count + sweep + rand(-.09,.09)
                u,v = cos(t),sin(t)
                w = r*span*rand(.93,1.05)
                high = (lift+rand(-.066,.12))*r
                def bud(dist,side,height,k):
                    return point(x+w*(u*dist-v*side),z+w*(v*dist+u*side),y+height*high,hue,k)
                root = bud(.03,0.,.0,.24)
                l,m,h = bud(.46,-.19,.32,.63),bud(.52,.0,.23,.94),bud(.46,.19,.34,.61)
                p,q = bud(.86,-.159,.82,1.15),bud(.86,.159,.82,.88)
                tip = bud(1.,.0,1.14,1.09)
                faces.extend(((root,l,m),(root,m,h),(l,p,m),(m,p,q),(m,q,h),(p,tip,q)))
        center = point(x,z,y+r*.52,'ffdc77',1.11)
        for j in range(7):
            t = turn+j*tau/7
            px,pz = x+r*.118*cos(t), z+r*.118*sin(t)
            tip = point(px,pz,y+r*(.61+.08*cos(t*3.)),'ffe8ac',1.42)
            base = [point(px+r*.047*cos(b),pz+r*.047*sin(b),y+.37*r,'ffc555',.83) for b in (t,t+tau/3,t-tau/3)]
            faces.extend((tip,base[k-1],base[k]) for k in range(3))
        ring = [point(x+r*.23*cos(t),z+r*.23*sin(t),y+r*.25,'d78e48',1.) for t in (j*tau/6 for j in range(6))]
        faces.extend((center,ring[j-1],ring[j]) for j in range(6))

    def rushes(x,z,h,leaves):
        for _ in range(leaves):
            t = rand(.0,tau)
            u,v = cos(t), sin(t)
            distance, length = h*rand(.0,.28), h*rand(.27,.94)
            px,pz = x+distance*u,z+distance*v
            tall = h*rand(.43,1.05)
            width = h*rand(.023,.052)
            twist = rand(-.67,.67)
            drop = rand(.14,.58)
            color = pick(['836198','6b3359','503953','3a5245','807090','626c47'])
            # 끝으로 갈수록 잎을 휘고 각도를 바꿔 양면에 다른 빛을 받게 한다.
            prev = None
            for k,spread,glow in ((0.,.48,.15),(.23,.93,.37),(.48,.97,.72),(.77,.57,1.03)):
                d = length*k*k
                s = width*spread
                ox = px+u*d-v*twist*d*k
                oz = pz+v*d+u*twist*d*k
                y = -.018+tall*(1.72*k-k*k*(drop+.11))
                a = point(ox+s*v,oz-s*u,y,color,glow,k)
                b = point(ox-s*v,oz+s*u,y+s*twist,color,glow*.72,k)
                if prev:
                    faces.extend(((prev[0],a,b),(prev[0],b,prev[1])))
                prev = (a,b)
            tip = point(px+length*(u-v*twist),pz+length*(v+u*twist),tall*(1.57-1.18*drop),color,1.18,1.)
            faces.append((a,tip,b))

    for x,z,height in layout["roots"]:
        phase = rand(0.,1.)
        rushes(x,z,height,9)
    for x,z,r,flower in layout["pads"]:
        phase = rand(0.,1.)
        y = rand(.012,.018)
        pad(x,z,y,r)
        if flower:
            lotus(x,z,y+.006,r*.79)
