"""검은쇠 용광로. 지면과 격자가 같은 수로의 폭과 양 끝을 따른다."""
from math import floor
from random import Random

# 수로의 가로 위치, 위아래 끝의 중심, 안쪽 반폭. 양 끝의 원형 배수구를 포함해 바깥 흙 안에 둔다.
CHANNELS = ((-18., -12.7, 13.75, .48), (-6., -22.9, 23.6, .746),
            (6., -23.7, 22.4, .746), (18., -14., 12.9, .48))


def crossings(c, begin, end):
    """폭이 다른 횡단 격자를 쏟아지는 쇳물과 배수구 사이에 놓는다."""
    rng = Random(f'crossings/{c}')
    start = begin + rng.uniform(2.35,4.21)
    while start < end-3.1:
        length = min(rng.uniform(1.27,2.78),end-1.65-start)
        yield start, length, 1+floor(length/.21)
        start += length+rng.uniform(2.29,4.12)


def bake(directory):
    """움직이는 흑피의 가장자리, 속열, 두 방향 기울기를 한 장에 굽는다."""
    import numpy as np
    from PIL import Image

    n = 512
    rng = np.random.default_rng(23148)
    y,x = np.indices((n,n),dtype='f') / n

    def grain(size):
        # 타일의 양 끝에서도 기울기가 이어지도록 주기 경계를 택한다.
        values = rng.random((size,size),dtype='f')-.5
        field = np.zeros_like(y)
        tx,ty = x*size,y*size
        for a in (0,1):
            for b in (0,1):
                weight = (1.-abs(tx%1.-a))*(1.-abs(ty%1.-b))
                field += weight*values[(ty.astype(int)+b)%size,(tx.astype(int)+a)%size]
        return field

    ripple,slip,chips,ash = grain(7),grain(11),grain(62),grain(171)
    def plates(count,dx,dy):
        # 휜 좌표에서 두 번째로 가까운 결정까지의 거리 차이로 금 간 틈을 구한다.
        ux,uy = (x+dx)*count,(y+dy)*count
        seed = rng.uniform(.07,.93,(count,count,2)).astype('f')
        ix,iy = np.floor(ux).astype(int),np.floor(uy).astype(int)
        first = np.full_like(x,8.)
        second = first.copy()
        for a in (-1,0,1):
            for b in (-1,0,1):
                px,py = ix+a,iy+b
                centers = seed[py%count,px%count]
                d = np.hypot(centers[:,:,0]+px-ux,centers[:,:,1]+py-uy)
                second = np.minimum(second,np.maximum(first,d))
                first = np.minimum(first,d)
        return np.clip(1.-(second-first)*4.,0.,1.)

    primary = plates(10,.043*ripple+.008*chips,.026*slip+.004*ash)
    hair = plates(25,.024*slip+.007*ash,.051*ripple+.009*chips)
    cracks = np.maximum(primary**1.48,hair*np.clip(.32+.94*slip+.37*ripple,0.,.78))
    cracks = np.clip(cracks*(.74+.8*slip+.33*chips)+.08*ash,0.,1.)
    veins = np.sin((x*7.+y*2.+.72*ripple+.65*slip+.049*chips)*6.28318)
    heat = np.clip(.46+.49*ripple+.58*slip+.11*veins+.32*chips+.18*ash,0.,1.)
    height = .64-.31*cracks-.26*heat+.08*chips+.031*ash
    slopes = [.5+1.31*(np.roll(height,-1,i)-np.roll(height,1,i)) for i in (1,0)]
    data = np.stack([cracks,heat,*slopes],axis=2)
    path = directory/'T_FurnaceFlow.png'
    path.parent.mkdir(parents=True,exist_ok=True)
    temp = path.with_suffix('.tmp.png')
    Image.fromarray(np.rint(np.clip(data,0.,1.)*255.).astype('uint8')).save(temp)
    temp.replace(path)


def machine_beds(x, z, wall, detail, lumps, grain, pigment, height, shade, rough, metal, mix, clip):
    """설비 점유 중심에 철판과 내화석을 깐다. 수로의 높이와 발광은 그대로 둔다."""
    import numpy as np
    from layout import placements_with_yaw

    sizes = {'SM_BattleCrucible': (3.08, 12), 'SM_BattleAnvil': (1.91, 8),
             'SM_BattleSmelterWheel': (2.52, 10), 'SM_BattleFireBowl': (.67, 6)}
    axis = x[0]
    for key, px, pz, _, _, _, yaw in placements_with_yaw(9):
        if key not in sizes:
            continue
        radius, teeth = sizes[key]
        reach = radius + 1.81
        area = (slice(*axis.searchsorted((-pz-reach, -pz+reach))),
                slice(*axis.searchsorted((px-reach, px+reach))))
        a, b = x[area]-px, z[area]-pz
        coarse, fine, pit = lumps[area], grain[area], detail[area]
        field = clip((wall[area]-.55)*8.)
        sector = np.pi/teeth
        angle = np.arctan2(b, a) + np.deg2rad(yaw)
        turn = (angle+sector) % (2*sector) - sector
        r = np.hypot(a, b)
        edge = r*np.cos(turn) - radius
        # 불똥이 튄 외곽은 소결된 재가 뭉치고 멀어지며 드문드문 끊긴다.
        fleck = clip((fine+.105*pit+.21*coarse-.29)*5.)
        stain = field * clip(1.-edge*.74+coarse*.94+fine*.66+.14*pit)
        shade[area] *= 1.-stain*(.39+.11*coarse)
        pigment[area] = mix(pigment[area], '27191b', stain*.41)
        scale = stain * fleck
        pigment[area] = mix(pigment[area], 'a2542a', .92*scale)
        rough[area] += stain*.07-scale*.31
        metal[area] += scale*.56
        height[area] += .057*scale
        # 마디마다 황동 띠가 끊기고 각 끝에는 홈을 판 납작한 리벳이 있다.
        joint = r*np.sin(sector-np.abs(turn))
        inset = .195 if teeth == 6 else .374
        seam = clip(1.-joint*22.)*clip((edge+inset+.11)*24.)
        fit = clip(.5-edge*23.+pit*.16) * field
        apron = clip((edge+inset)*21.+.5) * (1.-seam)
        lip = clip(1.-np.abs(edge+.044)*23.)+clip(1.-np.abs(edge+inset-.026)*24.)
        bolt = np.hypot(edge+inset*.51, joint - (.15 if teeth == 6 else .194))
        ring = clip(1.-np.abs(bolt-.086)*27.)
        head = clip((.067-bolt)*32.)
        scuff = clip(.705+coarse*.6+fine*.31+pit*.11)
        trim = clip((lip*(1.-seam)+head)*scuff)
        # 가마 주변의 시커먼 내화석과 빛이 닿는 돌출 테두리를 분리한다.
        base = mix(np.array([55.,46.,43.], dtype='f'), '323641', apron)
        base = mix(base, '8b6951', apron*(.35+coarse*.62+fine*.2))
        base = mix(base, '120f15', clip(seam+ring))
        base = mix(base, 'e5a964', trim)
        pigment[area] = mix(pigment[area], base, fit)
        def bed(channel, value):
            channel[area] += (value-channel[area])*fit

        bed(shade, .98+.23*coarse+.19*pit-.2*seam)
        bed(height, .022*pit+.037*coarse+.076*apron-.071*seam-.044*ring+.057*head+.03*lip)
        bed(rough, .75-.24*apron-.21*trim+.092*fine+.075*pit)
        bed(metal, clip(.08+.56*apron+.32*trim-.14*pit-.24*ring))


def paving(x, z, u, v, detail, spread, lumps, grain, mix, rgb, grid, stripe, clip):
    import numpy as np

    wall = np.full_like(u,90.)
    drain = wall.copy()
    for c,begin,end,width in CHANNELS:
        cross = np.abs(u-c)
        along = np.maximum(begin-v,v-end)
        flow = np.maximum(cross-width,along)
        sump = np.hypot(cross,np.minimum(abs(v-begin),abs(v-end)))-(width+.23)
        wall = np.minimum(wall,np.minimum(sump,flow))
        drain = np.minimum(drain,np.abs(sump))
    scale = clip((spread+.24*grain+.029*detail-.22)*2.)
    bend = .034*lumps+.01*grain+.023*scale
    row = np.floor((v+bend)/1.06)
    px = u+row*.851+bend
    col = np.floor(px/1.71)
    stone = .5+.5*np.sin(17.91*col+row*731.21)
    du,dv = grid(px,1.71),grid(v+bend,1.06)
    joint = np.minimum(np.minimum(du,dv),.71*(du+dv-.135))-.012*detail-.095*scale
    ash = clip(.71*scale+1.76*spread+.49*lumps+.23*detail-.197)
    gap = stripe(np.maximum(0.,joint),.028,.046)*(1.-ash*.66)
    lip = stripe(joint-.078,.026,.045)
    room = clip((wall+.016)*3.)
    gap *= room
    lip *= room*(1.-ash*.72)
    soot = clip(.32+1.22*spread+.13*detail+.36*grain)
    pigment = mix(rgb('23242a'),'514442',.39*stone+.54*soot)
    pigment = mix(pigment,'1e1b1d',scale*.72+gap*.77)
    pigment = mix(pigment,'5f4937',ash*(.74+.18*detail))
    pigment = mix(pigment,'251910',clip(.5+.53*spread+.14*grain-.76*wall))
    # 양쪽을 내화 벽돌과 녹슨 띠로 구분한다. 흙으로 스며들던 밝은 선은 끝의 둥근 홈에서 끝난다.
    brick = stripe(wall-.279,.25,.12)
    band = stripe(wall-.496,.039,.042)+stripe(drain-.348,.021,.05)*brick
    pigment = mix(pigment,'623227',brick*(.72+.32*spread))
    pigment = mix(pigment,'b77544',band)
    cavity = clip(.5-(wall+.068*lumps+.024*grain)*10.)
    pigment = mix(pigment,'1c1111',cavity)
    height = .024*grain+.029*detail+.046*lumps - gap*.118 + lip*.027
    height = height*(1.-cavity)+.054*band+.09*brick-.253*cavity
    shade = .94+.25*spread+.134*detail-.33*gap+.16*lip
    rough = .72+.16*grain+.079*scale-.28*clip(band)-.27*cavity
    metal = clip(band*.88+.047*(1.-soot))*(1.-cavity)
    machine_beds(x, z, wall, detail, lumps, grain, pigment, height, shade, rough, metal, mix, clip)
    # 알파 채널에서 수로 내부는 .4~1, 가장자리 반사광은 .0~.26이다.
    hot = clip(.38+(-wall-.112*lumps-.072*grain)*1.75)
    glow = np.maximum(hot,.254*np.exp(-np.maximum(.0,wall)*2.35))
    return pigment,height,shade,rough,metal,glow

def ironwork(face, stone, fleck):
    """반복 배치한 황동 마개, 모따기한 둑과 어두운 무쇠 살을 하나의 장식 메시로 만든다."""
    from math import cos, sin, tau, sqrt, ceil
    rng = Random(43162)
    rand = rng.uniform
    scale = 1./sqrt(2.)

    def point(u,v,y):
        return (v+u)*scale,(v-u)*scale,y

    def cap(loop, upper, shade, material=4, light=.38):
        for j in range(len(loop)):
            face([loop[j-1],loop[j],upper[j],upper[j-1]],shade,material,0.,light)

    def bar(c,v,w,d,h,shade,foot=-.012,bevel=.016):
        section = [(-w,-d),(w,-d),(w,d),(-w,d)]
        base = [point(c+x,v+z,foot) for x,z in section]
        edge = [point(c+x,v+z,h-bevel) for x,z in section]
        top = [point(c+x*(1.-bevel/w),v+z*(1.-bevel/d),h) for x,z in section]
        cap(base,edge,shade)
        cap(edge,top,'826b56' if w<.05 or d<.051 else '70615b',4,.52)
        face(top,shade,4)

    def bolt(x,v,h):
        ring = [(cos(tau*i/6),sin(tau*i/6)) for i in range(6)]
        top = [point(x+.045*u,v+.045*t,h+.026) for u,t in ring]
        base = [point(x+.054*u,v+.054*t,h-.002) for u,t in ring]
        cap(base,top,'c38a48',4,.48)
        face(top,'d89a59',4)

    for c,begin,end,width in CHANNELS:
        r = width+.23
        count = ceil((end-begin-1.7)/1.44)
        stride = (end-begin-1.7)/count
        for sign in (-1.,1.):
            side = c+sign*(width+.104)
            for j in range(count):
                v = begin+.85+(j+.5)*stride
                h = rand(.092,.122)
                bar(side,v,.134,.5*stride-.009,h,rng.choice(['54423a','433b3b','67504b','473e38']),bevel=.027)
                bar(side+.119*sign,v,.033,.5*stride-.006,h+.003,'845f3c',bevel=.01)
                if j%2==0:
                    bolt(side,v-.33*stride,h)
                    bolt(side,v+.33*stride,h)
                # 파손된 가장자리에는 울퉁불퉁한 광재가 남는다.
                if rand(0.,1.) < .44:
                    for _ in range(4):
                        x,z,_ = point(side+sign*rand(.21,.46),v+rand(-.5,.5),0.)
                        stone(x,z,rand(.055,.138),rand(.038,.134),rng.choice(['292930','572f22','3e3337']))
        spans = list(crossings(c,begin,end))
        # 횡단로 사이에는 길게 뻗은 쇠살을 받쳐 발이 들어갈 만큼 넓은 틈이 없게 한다.
        rail_start = begin+r-.023
        for stop,length,_ in [*spans,(end-r+.023,0.,0)]:
            if stop-rail_start > .19:
                center = .5*(stop+rail_start)
                reach = .5*(stop-rail_start)
                pieces = 5 if width > .6 else 3
                for j in range(pieces):
                    off = width*((j+.5)*2./pieces-1.)
                    bar(c+off,center,.026,reach,.057,rng.choice(['423530','614640','393538']),bevel=.009)
                count = max(1,ceil(2.*reach/.889))
                for j in range(count):
                    v = rail_start+(j+.5)*2.*reach/count
                    bar(c,v,width-.024,.033,.079,'57443b',foot=.029,bevel=.012)
            rail_start = stop+length
        for start,length,steps in spans:
            # 횡단로는 석판보다 7 cm 높게 놓아 발끝을 지나치게 가리지 않는다.
            for j in range(steps+1):
                v = start+length*j/steps
                end_bar = j in (0,steps)
                bar(c,v,width-.017,.072 if end_bar else .039,.083 if end_bar else .067,
                    '6e5545' if end_bar else '423c39',bevel=.012)
            for sign in (-1.,1.):
                bar(c+sign*width*.496,start+length*.5,.035,length*.5,.086,'695446',foot=.048,bevel=.01)
                for v in (start-.018,start+length+.018):
                    bar(c+sign*(width+.098),v,.18,.096,.137,'754e36',foot=.063)
                    bolt(c+sign*(width+.098),v,.137)
        # 금속 테를 두른 배수구. 바닥에 구운 원형 홈과 같은 중심 및 폭을 쓴다.
        for center in (begin,end):
            for k in range(16):
                a,b = tau*(k+.014)/16.,tau*(k+.986)/16.
                def arc(inner,outer,h,trim):
                    return [point(c+cos(t)*reach,center+sin(t)*reach,h)
                            for reach,t in [(inner,a+trim),(outer,a+trim),(outer,b-trim),(inner,b-trim)]]
                base = arc(r-.066,r+.253,-.014,.0)
                edge = arc(r-.066,r+.253,.118,.0)
                top = arc(r-.04,r+.226,.148,.015)
                cap(base,edge,'533d34')
                cap(edge,top,'937057')
                face(top,'664a38',4)
                if k%2==0:
                    bolt(c+(r+.11)*cos((a+b)*.5),center+(r+.11)*sin((a+b)*.5),.148)
            for j in range(-4,5):
                off = .189*r*j
                bar(c+off,center,.033,sqrt(r*r-off*off),.092,'433633',bevel=.009)
            bar(c,center,r,.065,.119,'765039',foot=.05)
        for _ in range(count*2):
            x,z,h = point(c+rand(-width,width),rand(begin,end),rand(.12,.88))
            fleck(x,z,h,rand(.009,.023),'ff9828',4)
