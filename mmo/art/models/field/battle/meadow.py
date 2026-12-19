"""바람결 구릉의 초지. 수레바퀴 자국 옆으로 풀과 꽃이 띠를 이루되 농가 안은 비워 둔다."""
from math import cos, floor, sin, tau
from random import Random


def road(u,v,sine=sin,cosine=cos):
    return u-v*.6+2.5+1.3*sine(.46*v), u+.8*v-1.2+1.6*cosine(.32*v)


def plants():
    from layout import placements
    rng = Random(100551)
    rand = rng.uniform
    fields = [(x,z,.5*w,.5*h) for _,x,z,w,h,solid in placements(1) if solid]
    cells = {}
    grass,flowers = [],[]
    for n in range(445):
        radius = 16 if n<245 else 26
        cx,cz = rand(-radius,radius),rand(-radius,radius)
        tone = rng.choice(('fff1ce','fff9df','ed3b1e','ff5027','ffba23','8195ff'))
        size = rand(.71,1.18)
        chance = rand(.16,.48) if n%3 else 0.
        spread = rand(.31,1.25)
        # 경사면의 패치가 똑같은 원으로 반복되지 않도록 바람과 같은 쪽으로 길게 퍼뜨린다.
        for _ in range(rng.randint(4,13)):
            along,across = rand(-spread,spread),rand(-.59,.59)
            x,z = cx+.62*along-.79*across,cz+.79*along+.62*across
            distance = min(map(abs,road((x-z)*.7071,(x+z)*.7071)))
            if distance<1.81 or any(abs(x-i)<w+.08 and abs(z-j)<h+.08 for i,j,w,h in fields):
                continue
            k,l = floor(3*x),floor(3*z)
            if any((x-p)**2+(z-q)**2 < .222**2 for i in (-1,0,1) for j in (-1,0,1)
                   for p,q in cells.get((k+i,l+j),())):
                continue
            cells.setdefault((k,l),[]).append((x,z))
            scale = size*min(1.,.62+.39*(distance-1.81))*rand(.86,1.26)
            if rng.random()<chance:
                flowers.append((x,z,scale*1.19,tone))
            else:
                grass.append((x,z,scale))
    return grass,flowers


def grow(verts,faces,colors,attrs,tint,anchors,contacts):
    from wildflowers import grow as bloom
    grass,flowers = plants()
    if contacts is not None:
        contacts.extend((x,z,.102*s,.097*s,.027) for x,z,s in grass)
        contacts.extend((x,z,.123*s,.123*s,.034) for x,z,s,_ in flowers)
        return
    rng = Random(7101)
    rand = rng.uniform
    for x,z,size in grass:
        phase = rand(0.,tau)
        count = rng.randint(5,9)
        spread = rand(.71,1.26)
        for j in range(count):
            angle = phase+tau*j/count+rand(-.36,.36)
            dx,dz = cos(angle),sin(angle)
            lift = size*rand(.148,.425)/spread
            width = size*rand(.009,.019)
            reach = size*rand(.153,.391)*spread
            fold = rand(.018,.318)
            roll = rand(-.29,.29)
            dye = rng.choice(('7e943d','98ae43','7b9835','d0cc56','93a948'))
            first = len(verts)
            # 긴 잎의 폭을 줄여 가며 끝을 숙인다. 뿌리와 잎끝의 바람 세기를 따로 저장한다.
            for t,w,sides in ((0.,.49,(-1,1)),(.36,.98,(-1,1)),(.68,.62,(-1,1)),(1.,0.,(0,))):
                h = -.016+lift*t*(1.52-(.52+fold)*t)
                span = reach*(.109+t*(.49+.51*t))
                for side in sides:
                    cross = side*width*w+roll*t*span
                    y = h+side*t*width*.55
                    anchors[len(verts)] = (x,z,0.)
                    verts.append((z+dz*span-dx*cross,-x-dx*span-dz*cross,y))
                    attrs.append((2.5+side*.247,t))
                    colors.append(tint(dye,.34+.73*t+side*.07))
            a,b,c,d,e,f,g = range(first,first+7)
            faces.extend([(a,b,c),(b,d,c),(c,d,e),(d,f,e),(e,f,g)])
    bloom(flowers,verts,faces,colors,attrs,tint,anchors,1100)
