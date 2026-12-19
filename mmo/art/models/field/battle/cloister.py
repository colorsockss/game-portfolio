"""수도원 식재대. 벚나무 밑동의 회전과 위치를 석재와 바닥의 접지 그림자에 함께 사용한다."""
from math import cos, radians, sin, tau
from random import Random

from layout import placements_with_yaw


def sites():
    # FBX의 밑동 중심은 액터 원점에서 로컬 X 14 cm, Y -33 cm에 있다.
    for name, x, z, w, h, _, yaw in placements_with_yaw(5):
        if name != "SM_BattleCherry":
            continue
        a = radians(yaw)
        cx = x + .14*sin(a) - .33*cos(a)
        cz = z + .14*cos(a) + .33*sin(a)
        if abs(cx-x)+2.12 > w/2 or abs(cz-z)+2.12 > h/2:
            raise ValueError("Tree bed exceeds blocked footprint")
        yield cx, cz


def surround(face, marks, colors, attrs, tint):
    for x, z in sites():
        rng = Random(round((x+32)*100)*10000+round((z+32)*100))
        rand = rng.uniform

        def point(a, radius, height):
            return x+radius*cos(a), z+radius*sin(a), height

        if marks is not None:
            for j in range(48):
                px, pz, _ = point(j*tau/48, 1.96, 0.)
                marks.append((px,pz,.219,.219,.035))
            continue

        def panel(points, dye, level=1., tag=10.):
            face(points, dye, tag)
            # 재질 구간 안에서 모서리마다 UV를 달리해 접선과 종법선이 사라지지 않게 한다.
            for index in range(-len(points),0):
                phi = tau*index/len(points)
                attrs[index] = (tag+.067*cos(phi),.5+.42*sin(phi))
                colors[index] = tint(dye,level)

        # 한 단의 받침돌과 깎인 두 겹의 모서리. 줄눈 사이로 밝은 바닥이 비치지 않게 흙을 밀어 넣는다.
        count = 16
        profile = ((1.706,.117),(1.706,.207),(1.739,.256),(1.937,.256),(1.979,.22),
                   (1.979,.186),(1.937,.154),(1.937,.046),(1.981,.007),(1.981,-.036))
        for j in range(count):
            dye = rng.choice(('b29283','a18175','b3968b','97776c','af8c7b','ae8f81'))
            rise = rand(-.019,.014)
            ends = []
            for k in (0,1):
                tip = rise+rand(-.006,.006)
                slip = rand(-.009,.009)
                ends.append([point((j+k)*tau/count+(.0028 if not k else -.0028),
                                   r+slip, h+tip) for r,h in profile])
            a, b = ends
            for k, gain in enumerate((.53,.88,1.1,1.25,.8,.48,.65,.46,.35)):
                panel((a[k],a[k+1],b[k+1],b[k]),dye,gain)
            panel(list(reversed(a)),dye,.47)
            panel(b,dye,.47)

            def inset(along, across, lift):
                # 돌 양끝이 서로 다른 높이라도 띠가 표면을 따른다.
                lo = [u+(v-u)*across for u,v in zip(a[2],a[3])]
                hi = [u+(v-u)*across for u,v in zip(b[2],b[3])]
                x0,z0,y0 = [u+(v-u)*along for u,v in zip(lo,hi)]
                return x0,z0,y0+lift

            panel([inset(u,v,.0028) for u,v in ((.01,.42),(.01,.58),(.99,.58),(.99,.42))],
                  '674044',1.)
            if j%2==0:
                for size, lift, color, tag in ((1.,.0054,'b59854',5.),(.67,.008,'6b1e36',10.)):
                    panel([inset(.5+u*size,.5+v*size,lift) for u,v in
                           ((-.135,0.),(0.,.42),(.135,0.),(0.,-.42))],color,1.,tag)

        # 흙은 중앙이 솟고 가장자리에서 돌의 안쪽 면과 만난다. 방사형 구획을 어긋나게 둔다.
        center = (x,z,.322)
        inner = None
        last_tint = None
        for band,(radius,height) in enumerate(((.58,.281),(1.02,.244),(1.42,.191),(1.765,.159),(1.966,-.028))):
            ring = [point(j*tau/32+(.032 if band%2 else 0.), radius+rand(-.026,.026),
                          height+rand(-.018,.018)) for j in range(32)]
            tones = [tint(rng.choice(('684132','624435','55352b','51432d','695736','646434')),
                          rand(.81,1.18) if band==2 else .54) for _ in ring]
            for j in range(32):
                shape = (center,ring[j-1],ring[j]) if inner is None else (inner[j-1],ring[j-1],ring[j],inner[j])
                panel(shape,'55352b')
                colors[-len(shape):] = ([tint('362821'),tones[j-1],tones[j]] if inner is None
                                      else [last_tint[j-1],tones[j-1],tones[j],last_tint[j]])
            inner, last_tint = ring, tones

        # 그늘에서 올라오는 풀과 잎 사이에 떨어진 꽃잎.
        for _ in range(59):
            a = rand(0.,tau)
            r = rand(1.01,1.57)
            height = .243-.116*(r-1.)
            ox,oz,_ = point(a,r,0.)
            for j in range(5):
                angle = a+.47+j*1.235+rand(-.25,.25)
                reach, lift = rand(.062,.166),rand(.079,.233)
                u,v = reach*cos(angle),reach*sin(angle)
                blade = ((ox,oz,height-.045),(ox+.51*u+.194*v,oz+.51*v-.194*u,height+.64*lift),
                         (ox+u,oz+v,height+lift),(ox+.51*u-.194*v,oz+.51*v+.194*u,height+.64*lift))
                leaf = rng.choice(('737929','7b823c','475831','596432','555d28'))
                panel(blade,leaf,1.,0.)
                colors[-4],colors[-2] = tint(leaf,.22),tint(leaf,1.6)
        for _ in range(36):
            a = rand(0.,tau)
            r = rand(1.22,1.64)
            px,pz,_ = point(a,r,0.)
            height = .27-.116*(r-1.)
            side = rand(.012,.031)
            panel([(px+side*cos(a+j*tau/3),pz+side*sin(a+j*tau/3),height) for j in range(3)],
                  rng.choice(('ffe2e0','f18ba1','ffb3c0')),1.,0.)

