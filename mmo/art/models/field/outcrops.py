"""공용 바위. 큰 파단면과 절리를 먼저 세우고 같은 지층을 따라 깨진 돌을 붙인다."""
from math import cos, sin, tau

ROCKS = ('rock', 'rock_2', 'rock_3', 'rock_4', 'rock_5', 'rock_large', 'rock_large_3')


def fault(key, rng, quad, patches):
    rand = rng.uniform
    variant = ROCKS.index(key)
    large = key.startswith('rock_large')
    # 주 절리의 방향, 옆으로 밀린 길이, 지층의 기울기를 바위마다 달리한다.
    axis = (.16,-.21,.61,.27,-.28,.21,-.12)[variant]
    skew = (-.21,.04,.34,-.33,.14,-.23,.145)[variant]
    dip = (.23,-.21,-.038,.19,.13,.23,-.27)[variant]

    def slab(dx,dy,w,d,h,angle,pale,grade):
        c,s = cos(axis+angle),sin(axis+angle)
        stone = ('shale','gneiss','granite','basalt')[pale]
        # 직육면체의 각 모서리를 서로 다른 각으로 깨서 긴 면과 좁은 절단면을 만든다.
        a,b,e,f = (rand(.16,.66) for _ in range(4))
        shape = [(-1.+a,-1.),(1.-b,-1.),(1.,-1.+b*.77),(1.,1.-e),
                 (1.-e*.72,1.),(-1.+f,1.),(-1.,1.-f*.85),(-1.,-1.+a)]
        if grade>=2:
            shape[1:1] = [(-.28,-1.02),(-.105,-.89),(.076,-1.01)]
        if grade>=3:
            shape[8:8] = [(.32,.99),(.126,.82),(-.098,.96)]
        size = len(shape)
        chip = [rand(-.073,.076) for _ in shape]
        lean = [rand(-.08,.082) for _ in shape]
        top = [rand(-.094,.081) for _ in shape]
        shelf = rand(.29,.54)
        shoulder = rand(.827,.876)
        teeth = [rand(.13,1.44) for _ in shape]
        split = [rand(-.043,.043) for _ in shape]
        crest = [rand(.57,.68) for _ in shape]
        wear = [rand(-.007,.01) for _ in shape]
        # 위아래 두 겹의 너비를 독립시켜 틈 위가 살짝 내밀거나 내려앉게 한다.
        rings = [(0.,.96),(.162,1.)] if grade>0 else [(0.,1.)]
        if grade>=1:
            rings.extend(((shelf-.038,.949),(shelf,.85),(shelf+.071,.961)))
        if grade>=3:
            rings.extend(((.674,.882),(.698,.831),(.737,.873)))
        rings.extend(((shoulder,.84),(.945,.743),(1.,.61)) if grade>=1 else ((.72,.875),(1.,.58)))
        # 꼭대기는 한쪽으로 쪼개진 판을 남긴다. 중심을 향해 뾰족하게 모이지 않도록 절단면에서 높이를 읽는다.
        def plane(u,v):
            return h*(1.+dip*.52*u+.123*v-.081*max(.0,.87*u-v-.06))
        carry = 0.
        previous = None
        for ix,(level,radius) in enumerate(rings):
            cur=[]
            for i,(x,y) in enumerate(shape):
                t = level + split[i]*min(1.,level*4.3)*max(0.,min(1.,(1.-level)*3.3))
                if radius in (.85,.831):
                    t += .006*teeth[i]
                bevel = 1.+chip[i]+lean[i]*level + .026*sin(8.*level+3.*i)
                if grade and radius == .85:
                    bevel *= 1.055-.09*teeth[i]
                elif grade and radius == .831:
                    bevel *= 1.041-.071*teeth[(i+2)%size]
                elif grade and radius == .61:
                    bevel *= crest[i]/.61
                loss = rand(.0,.012) if ix and ix<len(rings)-1 else 0.
                run = w*x*(radius*bevel-loss)+min(w,h)*skew*level
                rise = d*y*(radius*bevel-loss)
                # 길게 이어지는 절단면을 따라 부분적으로 깨진 모서리와 지층의 어긋남을 더한다.
                rise += d*(.047*sin(8.*t+2.*x)+.07*x*t)
                run += w*(.061*cos(7.*t+y*4.)+.06*t*y)
                # 각 층의 모서리가 서로 뒤집히지 않도록 상단 경사를 먼저 계산한다.
                cap = plane((run-min(w,h)*skew*level)/w,rise/d)
                z = t*(cap + h*(wear[i]+top[i]*min(1.,(1.-level)*3.)))
                cur.append((dx+run*c-rise*s,dy+rise*c+run*s,z))
            if previous:
                for i in range(size):
                    u = ((i-1)%4)*.25
                    quad(stone,previous[i-1],previous[i],cur[i],cur[i-1],(u,carry,u+.25,level))
            carry,previous=level,cur
        crown = (dx+c*min(w,h)*skew,dy+s*min(w,h)*skew,plane(0.,0.))
        def uv(i):
            x,y = shape[i]
            return .5+.43*x,.5+.43*y
        for i in range(size):
            quad(stone,previous[i-1],previous[i],crown,crown,(uv(i-1),uv(i),(.5,.5),(.5,.5)))

    # 같은 절단면에서 떨어져 나온 부위끼리는 기울기를 유지한다.
    groups = [
        [(-.18,.06,.61,.59,1.21,-.06,2),(.49,.08,.28,.46,.79,.14,1),(-.21,-.46,.48,.21,.39,-.14,0)],
        [(-.39,-.09,.33,.37,1.44,.08,0),(.21,.0,.27,.58,.97,-.04,1),(.66,.11,.21,.34,.61,.06,1)],
        [(.04,.14,.75,.46,.87,-.13,1),(-.17,-.33,.64,.22,.54,-.06,2),(-.28,-.61,.31,.18,.32,.04,1)],
        [(.19,.06,.47,.57,1.23,-.28,1),(-.49,.14,.22,.43,.83,-.14,3),(.49,-.27,.36,.28,.51,.27,3)],
        [(-.21,-.21,.57,.29,1.42,.12,3),(.24,.25,.5,.26,1.02,.26,0),(-.59,.19,.26,.21,.65,-.41,3)],
        [(-.27,.03,.48,.57,1.14,.05,2),(.35,.09,.28,.45,.78,.16,1),(.64,.08,.19,.29,.59,-.01,2),(-.16,-.47,.51,.18,.31,-.06,0)],
        [(.02,.12,.73,.39,.84,.06,1),(-.12,-.25,.62,.25,.54,-.029,2),(-.13,-.53,.52,.153,.32,-.1,0),(.62,-.27,.19,.25,.37,-.09,2)],
    ]
    for i,params in enumerate(groups[variant]):
        slab(*params,(3 if large else 2) if not i else (2 if large and i<3 else 1))
    for j in range(12 if large else 8):
        a = (j+rand(-.32,.32))*tau/(12 if large else 8)
        r = rand(.097,.214)
        slab(.793*cos(a),.544*sin(a),r,r*rand(.52,.95),r*rand(.68,1.81),rand(-.6,.6),rng.choice([0,1,2]),0)

    # FBX는 작은 바위의 높이를 1.4 m, 큰 바위의 긴 폭을 4 m에 맞춘다. 짧은 폭이 통행 칸을 덮지 않게 한다.
    points = [pt for _,vertices,_ in patches for pt in vertices]
    x,y,h = [max(pt[k] for pt in points)-min(pt[k] for pt in points) for k in range(3)]
    if large:
        sx,sy,sz = 1.,min(1.,x*.741/y),x*(.631 if variant==5 else .592)/h
    else:
        reach = (1.92,1.65,1.99,1.89,1.84)[variant]
        sx = sy = h*reach/(1.4*max(x,y))
        sz = 1.
    for pt in points:
        pt.x *= sx
        pt.y *= sy
        pt.z *= sz

    # 사각형이 어느 대각선으로 분할되어도 절리의 면이 뒤집히지 않아야 한다.
    def n(i,j,k):
        return (j-i).cross(k-i)
    for index, (_, (a,b,c,d), _) in enumerate(patches):
        if c == d:
            if n(a,b,c).z <= 0.:
                raise RuntimeError(f"Inverted crown on {key} at {index}")
        elif (c.z <= b.z or d.z <= a.z or n(a,b,c).dot(n(a,c,d)) <= 0.
              or n(a,b,d).dot(n(b,c,d)) <= 0.):
            raise RuntimeError(f"Folded rock edge on {key} at {index}")
