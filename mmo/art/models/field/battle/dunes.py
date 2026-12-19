"""난파선의 여울에 자라는 해안 풀. 돌과 난파선을 피한 모래 위에 잎과 이삭을 함께 심는다."""
from math import cos, sin, pi, hypot
from random import Random


class Dunes:
    def __init__(self, placements):
        self.obstacles = [(x, z, .5*w+.08, .5*d+.08) for _,x,z,w,d,solid in placements if solid]
        self.stones = []
        self.plants = []
        self.roots = []

    def avoid(self, x, z, layers):
        # 돌 표면과 잎의 간격을 잡는다. 줄기뿐 아니라 굽기 시작한 잎이 지나갈 자리도 남긴다.
        points = [p for layer in layers for p in layer]
        r = max(hypot(px-x,pz-z) for px,pz,_ in points)
        h = max(y for _,_,y in points)
        self.stones.append((x,z,r+.054+min(.17,max(0.,h)*.86)))

    def clear(self, x, z):
        u,v=(x-z)*.7071,(x+z)*.7071
        if u + 1.55 + 1.65*sin(v*.37) > -1.06:
            return False
        if any(abs(px-x)<w and abs(pz-z)<d for px,pz,w,d in self.obstacles):
            return False
        if any((px-x)**2+(pz-z)**2 < .18**2 for px,pz in self.roots):
            return False
        return not any((px-x)**2+(pz-z)**2 < r*r for px,pz,r in self.stones)

    def grow(self, verts, faces, colors, attrs, tint, anchors):
        rng = Random(1404)
        rand = rng.uniform

        def vertex(px, pz, h, side, t, dye, value):
            n = len(verts)
            verts.append((pz,-px,h))
            colors.append(tint(dye,value))
            attrs.append((2.5+.26*side,t))
            anchors[n] = (cx,cz,0.)
            return n

        def blade(data, size):
            angle, reach, lean, width, height, bend, dye = data
            dx,dz = cos(angle),sin(angle)
            radius = (.53*reach+.51*lean)*size
            lift = (height+.14)*size
            fold = rand(.11,.55)
            sway = rand(.13,.41)
            half = width*rand(.93,1.55)
            ox,oz = cx+.021*dx,cz+.021*dz
            last = []
            for t in (0.,.23,.408,.561,.697,.842,1.):
                along = radius*t**1.29
                roll = angle+bend*t*1.2
                y = -.02+lift*t*(1.92-(1.+fold)*t)
                w = half*(.041+sin(pi*(.119+.881*t))**.74)
                row = []
                for side in (-1,0,1):
                    lane = w*side + bend*along*t
                    edge = .49*w*side*sin(t*4.71+angle) if side else .36*w
                    gain = (.152+.934*t**.79)*(.87 if side else 1.11)
                    px = ox+along*dx+lift*sway*t*t - sin(roll)*lane
                    pz = oz+along*dz+lift*sway*.38*t*t + cos(roll)*lane
                    row.append(vertex(px,pz,y+edge,side,t,dye,gain))
                if last:
                    for i in (0,1):
                        faces.append((last[i],row[i],row[i+1],last[i+1]))
                last=row

        def stalk(height):
            # 서로 교차하는 좁은 줄기 끝에서 납작한 이삭이 양옆으로 고개를 숙인다.
            dx,dz = rand(.16,.34),rand(-.12,.27)

            def point(t, u, v, lift, side, color, gain):
                return vertex(cx+height*dx*t**2+u,cz+height*dz*t**2+v,
                              height*(1.45*t-.45*t*t)-.012+lift,side,t,color,gain)

            for ax,az in ((.0042,0.),(0.,.0042)):
                last=[]
                for t in (0.,.36,.61,.72,.79,.86,.93,1.):
                    row=[point(t,ax*s,az*s,0.,s,'c3ac59',.27+t*.74) for s in (-1,1)]
                    if last:
                        faces.append((last[0],row[0],row[1],last[1]))
                    last=row
            yaw = rand(0.,pi)
            for j,t in enumerate((.72,.79,.86,.93,1.)):
                a = yaw+pi*j+.31*sin(j)
                rx,rz = cos(a),sin(a)
                w = rand(.013,.019)
                h = rand(.037,.067)
                dye = rng.choice(('e9c783','d4a154','fee6a1'))
                base = point(t,0.,0.,0.,0,dye,.79)
                tip = point(t,rx*h,rz*h,-.63*h,0,dye,1.08)
                ridge = point(t,.43*rx*h,.43*rz*h,.045*h,0,dye,1.19)
                for s in (-1,1):
                    q = point(t,.46*h*rx+s*w*rz,.46*h*rz-s*w*rx,-.22*h,s,dye,.72)
                    faces.extend([(base,ridge,q),(q,ridge,tip)] if s>0 else [(base,q,ridge),(q,tip,ridge)])

        for x,z,samples in self.plants:
            for start,count in ((0,10),(10,6)):
                for j in range(24):
                    t = rand(0.,2*pi)
                    r = .093 + .034*j
                    cx,cz = x+r*cos(t),z+r*sin(t)
                    if not self.clear(cx,cz):
                        continue
                    self.roots.append((cx,cz))
                    size = rand(.83,1.13) if not start else rand(.57,.83)
                    for sample in samples[start:start+count]:
                        blade(sample,size)
                    if not start and rng.random() < .76:
                        stalk(size*rand(.47,.72))
                        if rng.random() < .46:
                            stalk(size*rand(.42,.6))
                    break
        if len(self.roots) < len(self.plants):
            raise ValueError("Insufficient dune cover")

