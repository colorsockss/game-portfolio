"""채석장 철로. 광차의 앞뒤 네 바퀴가 닿는 높이와 간격으로 4m 단위를 맞춘다."""
import math
import random
import numpy as np

# 광차의 FBX에서 바닥 1cm 이내 차륜의 횡단 좌표 절댓값은 63~79cm다.
HALF_GAUGE = .71
HEAD = .19
HALF_LENGTH = 2.
SLEEPERS = 7


def chamfer(width, bottom, top, r):
    w = width*.5
    return [(-w+r,bottom), (w-r,bottom), (w,bottom+r), (w,top-r),
            (w-r,top), (-w+r,top), (-w,top-r), (-w,bottom+r)]


def profile():
    edge = [(.065,.084),(.071,.089),(.071,.099),(.024,.111),(.016,.119),
            (.016,.144),(.041,.155),(.041,.181),(.033,HEAD)]
    return edge + [(-u,z) for u,z in reversed(edge)]


def build(mesh):
    seed = random.Random(309)
    vertices, polygons, coords = [], [], []

    def beam(x, y, yaw, reach, section, band, *, crown=False):
        # 각 단면의 장축을 U로 맞춘다. 접지 레일 윗면만 닦인 철, 옆과 아랫면은 산화철이다.
        c, s = math.cos(yaw), math.sin(yaw)
        first = len(vertices)
        n = len(section)
        for w in (-reach, reach):
            vertices.extend((x+c*w-s*d, y+s*w+c*d, z) for d,z in section)
        full = min(.992, reach/(2. if crown else .965))
        start = seed.uniform(.004, .996-full) if band >= 6 else (1-full)*.5
        for j, (d,h) in enumerate(section):
            k = (j+1)%n
            side = first+j, first+k, first+n+k, first+n+j
            metal = crown and j in (7,8,9)
            row = 7 if metal else band
            # 각 밴드 가장자리 6%를 비워 밉을 내려도 인접 재료가 새어 들어오지 않게 한다.
            height = math.dist((d,h), section[k])
            span = min(.88, height*(4.5 if row < 6 else 13.))
            mid = (seed.uniform(.06+span*.5, .94-span*.5) if row >= 6 and not metal else .5)
            bottom, top = 1.-(row+mid+span*.5)/8, 1.-(row+mid-span*.5)/8
            polygons.append(side)
            coords.extend(((start,bottom), (start,top), (start+full,top), (start+full,bottom)))
        for offset, order in ((0,reversed(range(n))), (n,range(n))):
            cap = list(order)
            polygons.append(tuple(first+offset+j for j in cap))
            zmid = (max(h for _,h in section)+min(h for _,h in section))*.5
            coords.extend((.5+section[j][0]*.43, 1.-(band+.5)/8+(section[j][1]-zmid)*.55) for j in cap)

    for i in range(SLEEPERS):
        x = (i-(SLEEPERS-1)*.5)*(4./SLEEPERS) + seed.uniform(-.013,.013)
        y = seed.uniform(-.016,.016)
        beam(x,y,math.pi*.5+seed.uniform(-.017,.017),seed.uniform(.927,.977),
             chamfer(seed.uniform(.177,.217),.0,.073,seed.uniform(.009,.016)),i%6)
        for side in (-1,1):
            mid = HALF_GAUGE*side
            beam(x,mid,0.,.079,chamfer(.262,.07,.087,.005),6)
            for direction in (-1,1):
                # 두 갈래의 못 머리가 레일 아랫날을 물며 서로 반대쪽으로 비껴 선다.
                beam(x+direction*.029,mid+direction*.081,.07*direction,.023,chamfer(.039,.085,.124,.006),6)
    for side in (-1,1):
        mid = HALF_GAUGE*side
        beam(0.,mid,0.,HALF_LENGTH-.002,profile(),6,crown=True)
        for end in (-1,1):
            # 이음판은 모듈 가장자리를 넘어가지 않게 정확히 반쪽만 만든다.
            beam(end*1.872,mid+side*.024,0.,.128,chamfer(.023,.115,.146,.004),6)
            for off in (1.805,1.933):
                beam(end*off,mid+side*.04,math.pi*.5,.011,chamfer(.025,.117,.143,.006),7)
    mesh.clear_geometry()
    mesh.from_pydata(vertices, [], polygons)
    mesh.update()
    layer = mesh.uv_layers.active or mesh.uv_layers.new(name="UVMap")
    layer.data.foreach_set('uv',np.asarray(coords,dtype=np.float32).ravel())
    mesh.update()
    assert len(coords)==len(mesh.loops) and not mesh.validate()
    # FBX가 접선까지 내보낼 수 있게 양쪽 마개 다각형을 삼각형으로 나눈다.
    import bmesh
    model = bmesh.new()
    model.from_mesh(mesh)
    bmesh.ops.triangulate(model,faces=[face for face in model.faces if len(face.verts)>4])
    assert all(f.calc_area()>1e-10 for f in model.faces)
    model.to_mesh(mesh)
    model.free()
    mesh.update()
    mesh.calc_tangents()
    assert all(abs(loop.tangent.length-1)<1e-4 for loop in mesh.loops)
    mesh.free_tangents()
    size = np.ptp(np.asarray(vertices),axis=0)
    assert size[0] <= 4 and size[1] <= 2 and size[2] == HEAD
    print("Cart track bounds",size, "rail centers", 2*HALF_GAUGE)
    return size


def channels():
    """앞 여섯 줄은 서로 다른 통나무, 끝 두 줄은 부식된 면과 차륜에 닦인 면이다."""
    from PIL import Image
    rng = np.random.default_rng(1203)
    def noise(w,h):
        a = rng.standard_normal((h,w)).astype('f')
        return np.asarray(Image.fromarray(a).resize((1024,128),Image.Resampling.BICUBIC))
    def unit(x):
        return np.clip(x,0.,1.)
    v,u = np.mgrid[0:128,0:1024].astype('f')/np.array([127.,1023.],np.float32)[:,None,None]
    maps = []
    timbers = [(155,104,67),(168,115,74),(153,91,53),(151,101,70),(138,87,53),(174,108,64)]
    for row in range(8):
        grain = noise(640,91)
        pit = noise(144,25)
        if row < 6:
            # 나뭇결이 옹이를 감돌고 못과 접하는 두 자리에 산화 자국이 남는다.
            wave = v + .023*noise(6,3)
            knot = np.hypot((u-rng.uniform(.25,.72))*18, v-rng.uniform(.15,.85))
            grainline = 178*(wave + .07*np.exp(-knot*knot*6)) + noise(14,27)
            stripe = .56*np.sin(grainline) + .37*np.sin(2.3*grainline) + .52*noise(18,121)
            split = unit((noise(7,82)-1.18)*2)
            rust = unit((.108-np.abs(np.abs(u-.5)-HALF_GAUGE/1.93)+pit*.009)*14)
            tint = 1 + .103*grain + .126*stripe + .09*noise(5,24) - .4*split - .25*rust
            tint += .11*pit - .31*np.exp(-knot*9)
            pigment = np.array(timbers[row])*tint[...,None]
            relief = .028*grain + .082*stripe - .28*split + .036*pit
            ao,rough,metal = .95-.43*rust-.32*split, .77 + .064*pit - .061*stripe, rust*0
        else:
            scuff = noise(7,105)
            corrosion = noise(31,6)*.51 + .36*pit + .20*grain
            # 답면의 미세한 주행 자국과 가장자리에 남은 산화철을 구분한다.
            worn = unit((.52-np.abs(v-.5)+.052*scuff)*4.) if row == 7 else 0.
            rust = unit((.64 + .72*corrosion)*(1-worn))
            pigment = (np.array([162,161,154]) + 27*worn[...,None] if row == 7 else np.array([112,108,102]))
            pigment = pigment*(1.-rust[...,None]) + np.array([130,69,34])*rust[...,None]
            pigment *= (1+.22*corrosion+.062*grain+.056*scuff)[...,None]
            relief = (.078*grain+.09*pit+.071*scuff)*(1.-.75*worn)
            ao,rough,metal = .986-.20*rust, .462+.31*rust-.148*worn+.04*scuff, .94-.83*rust
        dy,dx = np.gradient(relief)
        n = np.stack((-dx,dy,np.ones_like(dy)),axis=-1)
        n /= np.linalg.norm(n,axis=-1,keepdims=True)
        maps.append((pigment,(n+1)*127.5,np.stack([ao,rough,metal],axis=-1)*255))
    images = [Image.fromarray(np.clip(np.vstack(parts)+.5,0,255).astype('uint8')) for parts in zip(*maps)]
    return images


def layout():
    """모든 치수는 서버 지도에서 읽되 충돌 칸을 바꾸지 않는다."""
    from layout import ground, zones
    cx,cz = zones[3]
    types, track, cars, portals = {}, [], [], []
    for text in (ground.parents[1]/"shared/data/files/Map.tsv").read_text().splitlines():
        row = text.split()
        if row and row[0]=="kind":
            types[row[1]] = (row[6],int(row[2]),int(row[3]))
        if not row or row[0]!="object":
            continue
        key,w,d = types[row[1]]
        if key not in ("SM_BattleOreCart","SM_BattleRails","SM_BattleMinePortal"):
            continue
        x,z,yaw = map(int,row[2:])
        if yaw%180:
            w,d = d,w
        x,z = x-cx+w*.5,z-cz+d*.5
        if key=="SM_BattleRails":
            track.append((x,z))
        elif key=="SM_BattleMinePortal":
            portals.append((x,z,d))
        else:
            cars.append((x,z,yaw))
    track.sort()
    if not track or any(x!=track[0][0] or z!=track[0][1]+i*4 for i,(x,z) in enumerate(track)):
        raise ValueError("Expected contiguous 4 metre modules")
    center, start, end = track[0][0],track[0][1]-HALF_LENGTH,track[-1][1]+HALF_LENGTH
    portal, = portals
    if abs(portal[0]-center)>1 or portal[1]-portal[2]*.5!=end:
        raise ValueError("Mine gate no longer meets the end of the track")
    return center,start,end,[(x,z,yaw) for x,z,yaw in cars if abs(x-center)>1 or not start<=z<=end],portal


def roadbed(x,z,color,height,rough,grain,lumps):
    """잘게 부순 광석의 모서리와 명암을 지면 맵에 굽고 외곽에서 흙으로 녹인다."""
    mid,start,end,_,(px,pz,depth) = layout()
    wheel_marks(x,z,color,height,rough,grain)
    limit = pz+depth*.39
    strip = (abs(x-mid)<2.25) & (z>=start-.9) & (z<=limit+.9)
    u,v = x[strip]-bend(z[strip],mid,px,end),z[strip]-start
    g = grain[strip]
    def unit(t):
        return np.clip(t,0.,1.)
    # 가까운 두 개의 핵까지의 거리 차이를 써서 자갈의 틈과 납작한 면을 구분한다.
    gx,gz = (u+.035*g)*8.6+25,(v-.02*g)*9.3+14
    i,j = gx.astype('i'),gz.astype('i')
    seeds = np.random.default_rng(357).random((int(j.max())+3,56,4),dtype='f')
    nearest = np.full_like(u,10)
    second, base, tilt = nearest.copy(),np.zeros_like(u),np.zeros_like(u)
    for a in (-1,0,1):
        for b in (-1,0,1):
            dx,dz,tone,slope = seeds[j+b,i+a].T
            du,dv = gx-i-a-.08-.84*dx, gz-j-b-.08-.84*dz
            sq = (du*du+dv*dv).astype('f')
            second = np.minimum(second,np.maximum(sq,nearest))
            take = sq<nearest
            base = np.where(take,tone,base)
            tilt = np.where(take,(slope-.5)*du,tilt)
            nearest = np.minimum(nearest,sq)
    crest = unit((np.sqrt(second)-np.sqrt(nearest))*4.1)
    shoulder = abs(u)+.32*lumps[strip]+.17*g
    width = unit((1.62-shoulder)*1.95) * unit((np.minimum(v,limit-start-v)+.62+.32*g)*2.)
    colorrock = np.array([97.,86.,81.])+np.array([88.,50.,24.])*base[:,None]
    stone = colorrock*(.58+.49*crest+.1*g+.32*tilt)[:,None]
    # 침목의 자국과 양쪽 레일 아래에만 녹물이 배인 흔적을 남긴다.
    pitch = 4./SLEEPERS
    sleeper = unit((.165-abs(v%pitch-pitch*.5))*16.)*unit((1.06-abs(u))*8)
    rust = unit((.26-abs(abs(u)-HALF_GAUGE))*4.)
    stone += rust[:,None]*np.array([13.,-6.,-8.])
    stone *= (1.-.29*sleeper)[:,None]
    color[strip] += (stone-color[strip])*width[:,None]
    height[strip] += width*(.11*crest+.128*tilt-.025*sleeper+.025*base)
    rough[strip] += width*(.765+.13*base-.085*crest-rough[strip])


def chips(stone):
    """가장자리는 굵고 드문드문, 침목 사이는 낮고 작게 흩는다."""
    mid,start,end,_,_ = layout()
    rng = random.Random(358)
    palette = ['534033','765544','695448','857363','472e29','916340','a37353','995224']
    for side in (-1,1):
        for _ in range(166):
            z = rng.uniform(start,end)
            d = rng.triangular(.98,1.79,1.12)
            for _ in range(rng.randint(2,5)):
                r = rng.uniform(.039,.136)
                x = mid+side*max(1.0,d+rng.uniform(-.23,.23))
                stone(x,z+rng.uniform(-.28,.28),.026+r*rng.uniform(.42,.91),r,rng.choice(palette))
    pitch = 4./SLEEPERS
    for row in range(1,round((end-start)/pitch)):
        for _ in range(rng.randint(6,13)):
            r = rng.uniform(.032,.083)
            x,z = mid+rng.uniform(-.98,.98),start+row*pitch+rng.uniform(-.092,.092)
            stone(x,z,.025+r*.72,r,rng.choice(palette))


def talus(stone):
    """암벽 밑면의 꺾이는 곳에 풍화된 큰 덩어리와 떨어져 나온 부스러기를 모은다."""
    from layout import placements_with_yaw
    # FBX 하단 28cm의 단면에서 잰 양쪽 벽의 가장자리다. (길이 방향, 깊이 방향) 단위는 m.
    ledges = ((-2.86,-.46),(-2.06,-1.06),(-.93,-1.39),(.01,-1.66),(.92,-1.72),
              (1.91,-1.62),(2.89,-1.42),(-2.55,1.74),(-1.28,1.76),(-.18,1.29),
              (.86,1.06),(1.94,1.69),(2.81,1.65))
    terrain = list(placements_with_yaw(3))
    rng = random.Random(91376)
    for key,x,z,w,d,_,yaw in terrain:
        if key != "SM_BattleOutcrop":
            continue
        angle = math.radians(yaw)
        c,s = round(math.cos(angle)),round(math.sin(angle))
        for lo,hi in ((0,3),(4,6),(7,9),(10,12)):
            u,v = ledges[rng.randint(lo,hi)]
            # 블렌더의 -Y가 지도의 x이며, 지도의 방향은 정면에서 시계 방향이다.
            side = 1. if v > 0. else -1.
            main = rng.uniform(.27,.48)
            color = rng.choice(('85412a','82452e','9d5132','773c2a'))
            for j in range(4):
                if j == 0:
                    a,b,r = u,v+side*.083,main
                    dye = color
                else:
                    a = u+main*(1 if j%2 else -1)*rng.uniform(.68,1.13)
                    b = v+side*rng.uniform(.19,.36)
                    if j == 3:
                        a = u+main*rng.uniform(-.54,.51)
                        b = v+side*main*rng.uniform(.98,1.44)
                    r = rng.uniform(.096,.143) if j == 1 else rng.uniform(.052,.089)
                    dye = rng.choice(('88462a','a56339','b06536','633623'))
                dx,dz = -a*c+b*s, a*s+b*c
                if abs(dx)+r*1.22>w*.5 or abs(dz)+r*1.22>d*.5:
                    continue
                px,pz=x+dx,z+dz
                if any(k!="SM_BattleOutcrop" and abs(px-tx)<tw*.5+r and abs(pz-tz)<td*.5+r
                       for k,tx,tz,tw,td,_,_ in terrain):
                    continue
                h = r*rng.uniform(.53,.86) if j == 0 else r*rng.uniform(.69,1.01)
                stone(px,pz,h,r,dye,slab=angle if j==0 else None)


def bend(z, mid, portal, end):
    # 앞부분의 바퀴가 선로를 벗어나지 않도록 직선 모듈 끝에 접하고, 갱도 안에서는 다시 나란해진다.
    t = np.clip((z-end)/3.75,0.,1.)
    return mid+(portal-mid)*(3.-2.*t)*t*t


def extension(face, stone):
    mid,start,end,cars,(px, pz, depth) = layout()
    rng = random.Random(593)
    def timbers(x,z,angle,w,d,foot,h,dye,iron=False):
        forward, right = math.cos(angle), math.sin(angle)
        def loop(r,y):
            return [(x+u*forward-v*right,z+v*forward+u*right,y)
                    for u,v in ((-w+r,-d+r),(w-r,-d+r),(w-r,d-r),(-w+r,d-r))]
        bevel = min(.012,w*.25,d*.25,(h-foot)*.34)
        purpose = 5 if iron else 0
        a,b,c = loop(0.,foot),loop(0.,h-bevel),loop(bevel,h)
        for j in range(4):
            face([a[j-1],a[j],b[j],b[j-1]],dye,purpose,0,.39)
            face([b[j-1],b[j],c[j],c[j-1]],dye,purpose,0,.88)
        face(c,dye,purpose)

    # 역광에서도 레일 윗면만 하얗게 반사하도록 금속 부위는 철제 고정물과 같은 표식을 준다.
    pitch = 4./SLEEPERS
    ties = math.ceil((pz+depth*.39-end)/pitch)
    length = ties*pitch
    n = ties*3
    for side in (-1,1):
        def section(z):
            center = float(bend(z,mid,px,end))+side*HALF_GAUGE
            return [(center+u,z,h) for u,h in profile()]
        low = section(end)
        for i in range(1,n+1):
            high = section(end+length*i/n)
            for j in range(len(high)):
                k = (j+1)%len(high)
                # 지도 좌표에서 횡단 단면은 x, 높이는 y, 진행 방향은 z다.
                dye = 'b3afaa' if j in (7,8,9) else '76462e'
                face([low[j],high[j],high[k],low[k]],dye,5)
            low = high
        for j in range(len(low)//2-1):
            face([low[j],low[-j-1],low[-j-2],low[j+1]],'673d2d',5)
    for j in range(ties):
        z = end+(j+.5)*pitch
        x = float(bend(z,mid,px,end))
        timbers(x,z,0.,.916,.103,-.008,.074,rng.choice(['845639','67452d','7e4e2a','633f27']))
        for side in (-1,1):
            y = x+side*HALF_GAUGE
            timbers(y,z,0.,.135,.081,.071,.088,'79472b',True)
            for direction in (-1,1):
                timbers(y+.082*direction,z+.023*direction,0.,.021,.024,.085,.12,'704936',True)
        for _ in range(12):
            stone(x+rng.uniform(-1.,1.),z+pitch*.5+rng.uniform(-.08,.08),rng.uniform(.06,.081),
                  rng.uniform(.04,.09),rng.choice(['64442f','936343','5b4941']))
    # 반대편 막다른 쪽에는 버려진 가로목과 철제 띠가 반쯤 흙에 묻혀 있다.
    timbers(mid,start+.06,.011,1.035,.127,.184,.367,'694024')
    for side in (-1,1):
        x = mid+side*HALF_GAUGE
        timbers(x,start+.06,.011,.047,.139,.166,.379,'755032',True)
        for _ in range(26):
            stone(x+rng.uniform(-.51,.43),start+rng.uniform(-.44,.15),rng.uniform(.062,.197),
                  rng.uniform(.069,.243),rng.choice(['6a4738','945330','583023','68301b']))


    for x,z,yaw in cars:
        a = math.radians(yaw)
        c,s = round(math.cos(a)),round(math.sin(a))
        def point(u,v,h):
            return x+c*u-s*v,z+s*u+c*v,h
        for side in (-1,1):
            for axle in (-1,1):
                # 바퀴 고정 쐐기의 안쪽이 차륜의 곡률을 따라 올라간다.
                def wedge(shift,lo,hi,light):
                    def ring(extent):
                        return [point(axle*(.753+along),side*HALF_GAUGE+shift+t,h)
                                for t in (-extent,extent) for along,h in ((.079,-.016),(.365,-.016),(.365,hi),(.27,lo),(.139,.017))]
                    r = ring(.012 if light else .126)
                    lhs,rhs = r[:5],r[5:]
                    dye,mode = ('987153',5) if light else ('92613c',0)
                    for j in range(1,5):
                        face([lhs[j-1],lhs[j],rhs[j],rhs[j-1]],dye,mode,0,.71)
                    if not light:
                        face(lhs,'63381d',0,0,.36)
                        face(rhs[::-1],'754523',0,0,.51)
                wedge(0,.116,.157,False)
                for shift in (-.082,.082):
                    wedge(shift,.123,.165,True)
        side = rng.choice([-1,1])
        # 한쪽 가장자리에 쏟아진 동광석은 굵은 조각 주변으로 파편을 흩는다.
        u = rng.uniform(-.91,.86)
        for _ in range(rng.randint(11,28)):
            distance = rng.uniform(.0,.98)
            angle = rng.uniform(-math.pi,math.pi)
            px,pz,_ = point(u+math.sin(angle)*distance,side*(1.19+math.cos(angle)*distance*.43),0.)
            r = (.178-.119*distance)*rng.uniform(.68,1.23)
            dye = rng.choice(['8c4724','b4501b','ce702f','766057','653f31','b56b2e'])
            stone(px,pz,r*rng.uniform(.76,1.38)+.032,r,dye)
            if rng.random()<.42:
                stone(px-.07,pz+.092,.069,.051,'e49b5d',-.023,5)


def wheel_marks(x,z,color,height,rough,grain):
    """지면에 세운 광차의 차륜이 각각 다른 길이의 자국을 남긴다."""
    rng = random.Random(559)
    for cx,cz,yaw in layout()[3]:
        a = math.radians(yaw)
        c,s = round(math.cos(a)),round(math.sin(a))
        patch = (abs(x-cx)<4.8)&(abs(z-cz)<4.8)
        dx,dz = x[patch]-cx,z[patch]-cz
        along = dx*c+dz*s
        side = dz*c-dx*s
        g = grain[patch]
        d = abs(abs(side+rng.uniform(-.021,.021)*along**2)-HALF_GAUGE+.04*g)
        reach = np.clip((rng.uniform(2.51,4.44)+along+.54*g)*.9,0.,1.)*np.clip((2.13-along+.37*g)*.99,0.,1.)
        trough = np.clip((.134-d+.07*g)*13,0,1)*reach*np.clip(.86+.63*g,0.,1.)
        rim = np.clip((.061-abs(d-.174))*16,0,1)*reach
        color[patch] *= (1.-.29*trough+.09*rim)[:,None]
        height[patch] += .035*rim-.098*trough
        rough[patch] -= .18*trough



def bedrock(x, z, col, height, rough, shade, lumps, clouds):
    """흙이 벗겨져 드러난 사암 층과 그 틈, 수레가 다닌 바퀴 자국. 높이 1은 약 10 cm다."""
    from rime import blur, smooth, wave
    rng = np.random.default_rng(3307)
    s, t = x*.921+z*.389, z*.921-x*.389
    clear = smooth(1.9,3.2,np.abs(x-layout()[0]))*smooth(28.5,24.,np.maximum(np.abs(x),np.abs(z)))
    field = 1.15*wave(rng,s,t,(6.1,3.0)) + .50*wave(rng,s,t,(1.9,1.0)) + .15*wave(rng,s,t,(.55,.32))
    # 층은 물결 결을 따라 두세 단으로 얇게 벗겨지고, 단마다 가장자리가 끊긴다.
    ledge = np.zeros_like(x)
    for level, depth in ((.10,.30),(.40,.34),(.70,.30)):
        ledge += depth*smooth(level-.028,level+.028,field)
    bare = smooth(.10,.16,field)*clear
    # 틈: 줄마다 어긋난 덩이로 갈라지고 덩이마다 색이 조금씩 다르다.
    p, q = s + .34*wave(rng,s,t,(1.3,1.1)), t + .36*wave(rng,s,t,(1.3,1.2))
    row = np.floor(q/.95)
    lane = p/1.55 + .5*(row%2) + .27*np.sin(row*4.7)
    cell = np.floor(lane)
    gap = np.minimum(np.abs(q/.95-row-.5)*-1.+.5, (np.abs(lane-cell-.5)*-1.+.5)*1.63)
    crack = smooth(.042,.010,gap)*bare*smooth(-.55,.05,wave(rng,s,t,(1.6,1.6)))
    tone = np.sin(cell*12.99+row*78.2)*43758.5453
    tone -= np.floor(tone)
    wheel = np.zeros_like(x)
    for start, slope, sway, phase in ((-13.,.42,1.9,.3),(9.5,-.30,1.5,2.1),(15.,.12,2.2,4.0)):
        across = (z - start - slope*x - sway*np.sin(x*.21+phase))/math.sqrt(1.+slope*slope)
        for side in (-.44,.44):
            wheel = np.maximum(wheel, smooth(.125,.045,np.abs(across-side+.05*lumps)))
    wheel *= clear*(1.-.85*bare)*smooth(-.75,.60,wave(rng,x,z,(2.9,2.9)))
    height += clear*ledge - .42*crack - .34*wheel
    lee = np.clip((blur(height,7)-height)/.26,-1.,1.)*clear
    col += (np.array((176,112,70),dtype='f')-col)*(bare*(.30+.26*tone))[:,:,None]
    shade *= (1.-.50*np.clip(lee,0.,1.))*(1.+.20*np.clip(-lee,0.,1.))*(1.-.55*crack)*(1.-.30*wheel)
    rough -= .10*bare
    print(f"Quarry bare={bare.mean():.3f} crack={(crack>.4).mean():.3f} wheel={(wheel>.4).mean():.3f}", flush=True)
    return bare
