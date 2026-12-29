"""모래에 묻힌 왕릉의 석회암 제단과 바람 자국."""
import numpy as np

from layout import placements


def ease(a, b, x):
    t = np.clip((x-a)/(b-a), 0., 1.)
    return t*t*(3.-2.*t)


def courses(x, z, detail, lumps, grain):
    # 단 너비와 가로줄의 간격, 모서리 마모 정도가 돌마다 다르다.
    rng = np.random.default_rng(9371)
    cross = (-z[:,0]).searchsorted
    tone = np.zeros_like(x)
    edge = np.zeros_like(x)
    cut = np.full_like(x, 1.)
    base = -31.
    while base < 30:
        depth = rng.uniform(.84,1.5)
        end = base + depth
        part = slice(*cross([base,end]))
        sizes = rng.uniform(1.08,2.45,67).cumsum()-35.
        xx = x[part]
        k = sizes.searchsorted(xx)
        dx = np.minimum(xx-sizes[k-1],sizes[k]-xx).astype('f')
        dz = np.minimum(-z[part]-base,end+z[part])
        corner = rng.uniform(.038,.222,len(sizes)).astype('f')[k]
        split = rng.uniform(-.365,.113,len(sizes)).astype('f')[k]
        tilt = rng.uniform(-.83,.83,len(sizes)).astype('f')[k]
        chipped = np.maximum(0.,.47*lumps[part]+grain[part]+.1*detail[part]-.18)
        slip = .008*detail[part]+.022*grain[part]-.088*chipped
        dist = np.minimum(np.minimum(dx,dz), (dx+dz-corner)*.7071)
        edge[part] = dist+slip
        tone[part] = rng.uniform(-.148,.108,len(sizes)).astype('f')[k] + tilt*dz*.049
        # 균열은 돌 한 장을 가로지르는 길이로 제한한다.
        line = (xx-sizes[k-1]).astype('f')+(-z[part]-base)*tilt+.11*lumps[part]+.035*grain[part]
        cut[part] = np.where(split>0.,abs(line-.69),1.)
        base = end
    joint = ease(.056,.002,edge)
    lip = ease(.051,.003,abs(edge-.077)) * ease(-.44,.4,lumps+.11*detail)
    crack = ease(.042,.003,cut)*ease(-.42,.4,grain*.47+lumps+.085*detail)
    return joint, lip, tone, crack


def emblem(x, z, r, a, stripe, grid):
    # 태양과 양쪽 날개. 세 단의 깃털을 서로 다른 길이로 펼치고 끝을 둥글게 한다.
    u = abs(x)
    disk = stripe(r,.805)
    sun = stripe(r-.756,.093)+stripe(r-.545,.044)
    rays = stripe(np.sin(12.*a)*r,.049)*stripe(r-.398,.095)
    wing = np.zeros_like(x)
    band = np.zeros_like(x)
    jade = np.zeros_like(x)
    for tier in range(3):
        span = 3.38-tier*.55
        t = np.clip((u-.58)/(span-.58),0.,1.)
        top = .493+.225*np.sin(t*2.18)+.48*t**3 - tier*(.48+.35*t)
        quill = np.clip((top-z)/(.39+.32*(1.-t)),0.,1.)
        step = .222 + .054*tier
        sweep = u-.54 - quill*(.078+.28*t) + .25*step*tier
        blade = grid(sweep,step)
        end = (top-.41-.31*(1.-t)) + .156*(blade/step*2)**2
        d = np.minimum(np.minimum(span-u+quill*.27,u-.535),np.minimum(top-z,z-end))
        feather = ease(-.023,.021,d)
        wing = np.maximum(wing,feather)
        jade = np.maximum(jade,feather*(.81 if tier==1 else .17))
        band = np.maximum(band* (1.-feather),feather*stripe(blade,.021)+stripe(d,.026))
    blue = wing*(1.-disk) + disk
    gold = np.maximum(band*(1.-disk),sun+rays+stripe(r,.289))
    # 중앙 원판은 빗금으로 두른다. 입구와 이어지는 길에는 연꽃이 양옆에서 번갈아 핀다.
    tablet = stripe(r-3.986,.234)
    feather = np.abs(np.abs(np.sin(a*24.))*.28 - abs(r-3.986))
    gold += stripe(r-3.7,.035)+stripe(r-4.216,.048)+stripe(feather,.022)*tablet
    blue += tablet
    jade += tablet*ease(.31,.76,np.cos(48.*a))
    road = ease(-19.,-16.,z)*ease(-2.91,-3.62,z)
    width = abs(u-2.96)
    along = (z+np.where(x<0.,.73,0.).astype('f'))%1.46-.73
    petal = ease(.41,-.12,along)
    lotus = np.minimum(.39-width,.61-abs(along))
    vein = stripe(width-.29*petal,.037) + stripe(width-.15*petal,.028)
    petals = ease(-.05,.0,lotus)*ease(1.,.84,petal)*ease(0.,.13,petal)
    blue += stripe(width,.427)*road
    jade += petals*road
    gold += road*(stripe(width-.395,.035)+stripe(width-.514,.029)+
                  vein*petals + stripe(width,.031)*ease(-.33,-.16,along)*ease(.65,.42,along))
    return tuple(np.clip(k,0.,1.) for k in (blue,jade,gold))

def deposits(x, z):
    # 성문과 기둥 밑에서 차폐된 쪽으로 모래가 길게 쌓인다.
    axis = x[0]
    depth = np.zeros_like(x)
    for key,cx,cz,w,h,solid in placements(8):
        if not solid:
            continue
        radius = max(w,h)+6.
        ix = slice(*axis.searchsorted([cx-radius,cx+radius]))
        iz = slice(*axis.searchsorted([-cz-radius,-cz+radius]))
        dx, dz = x[iz,ix]-cx, z[iz,ix]-cz
        along = .884*dx+.468*dz
        across = -.468*dx+.884*dz
        tail = np.maximum(0.,along)
        fx = dx-.884*tail*.67
        fz = dz-.468*tail*.67
        d = np.hypot(np.maximum(abs(fx)-w*.43,0.),np.maximum(abs(fz)-h*.43,0.))
        drift = ease(1.85,.0,d) * ease(7.4,1.3,tail)
        drift *= .77+.23*np.sin(along*2.3+across*2.7)
        depth[iz,ix] = np.maximum(depth[iz,ix],drift)
    return depth


def paving(x, z, r, a, detail, clouds, lumps, grain, mix, rgb, grid, stripe):
    joint, lip, tone, cut = courses(x,z,detail,lumps,grain)
    blue, jade, gold = emblem(x,z,r,a,stripe,grid)
    basin = ease(5.,24.,r+.39*lumps)
    near = deposits(x,z)
    density = .92*clouds+.27*lumps+.07*grain+.012*detail + near*.71 + .49*basin
    density -= .17*ease(6.3,2.9,r) + .08*ease(5.,2.,abs(x))
    sand = ease(.10,.40,density+.13*joint-.21*ease(5.,2.5,r))
    loss = ease(.14,.55,lumps+.42*grain+.57*clouds+.073*detail) * .79 + .62*joint
    show = (1.-np.clip(loss,0.,1.))*(1.-.69*cut)
    blue *= show
    jade *= show
    gold *= show
    # 불규칙한 퇴적층이 깎여 드러나는 방향은 석재마다 다르다.
    strata = np.sin((z+tone*1.39)*40.+4.7*clouds+2.1*lumps+.69*grain+x*5.)
    pits = ease(.32,.89,grain+.13*detail+lumps*.36)
    age = .46+.48*clouds+.24*lumps+.19*detail+tone*1.35
    col = mix(rgb("be8758"), "f6da9c", age)
    col = mix(col, "714831", .52*joint+.37*cut+.37*pits)
    col = mix(col, "33496b", blue)
    col = mix(col, "318897", jade)
    col = mix(col, "ffcb66", gold)
    shade = .96+tone*.72+.093*clouds+.06*lumps+.037*grain+.023*strata+.035*detail
    shade += .126*lip-.31*joint-.23*cut-.129*pits
    height = .041*lumps+.029*grain+.019*detail+.043*tone-.146*joint+.034*lip-.094*cut-.048*pits
    height += .007*strata+.041*gold-.035*blue
    rough = .674+.14*grain+.26*tone+.069*pits-.21*blue-.29*gold
    # 가까운 물결은 결 타일(ground/sand)이 맡는다. 60 m 지도에는 넓은 명암만 옅게 둔다.
    along = .884*x+.468*z
    across = -.468*x+.884*z
    # 결이 등고선처럼 꼬이지 않게 휘는 폭을 물결 하나의 길이보다 작게 둔다.
    phase = along*13.4 + 3.1*clouds + .55*lumps + .12*grain + 1.15*np.sin(.74*across+clouds*1.6)
    tilt = .64*np.sin(phase) + .21*np.sin(phase*2. + .66)
    ripple = tilt * (.34+.66*ease(-.30,.46,.21*basin+.66*clouds-.30*lumps-.14*near))
    ripple += .46*np.cos(9.7*along+3.21*clouds+1.8*lumps)*ease(.11,-.56,clouds+.64*lumps)
    sand_tone = .64+.24*clouds-.09*lumps+.07*grain+.03*ripple
    col = mix(col, mix(rgb("cf934b"),"ffdc89",sand_tone),sand)
    shade += sand*(.99+.02*ripple+.024*lumps+.040*detail+.030*grain-.081*near-shade)
    height += sand*(.071*near+.012*ripple+.024*detail+.012*grain+.036*lumps-height)
    rough += sand*(.853+.103*grain-rough)
    metal = gold*(1.-sand)*.74
    print(f"Tomb sand={(sand>.5).mean():.3f} lapis={(blue*(1.-sand)>.45).mean():.3f} gold={(metal>.28).mean():.3f}",flush=True)
    return col, height, shade, np.clip(rough,.23,.99), metal, sand


def furnishings(verts, faces, colors, attrs, tint, anchors):
    """낮은 모래언덕, 와해된 기단, 야자 군락을 석조 구조물 밑에 모은다."""
    from math import cos, sin, tau
    import random
    rng = random.Random(38067)
    rand = rng.uniform
    pick = rng.choice

    def point(x,z,y,dye,gain,uv):
        verts.append((z,-x,y))
        colors.append(tint(dye,gain))
        attrs.append(uv)
        return len(verts)-1

    def mound(x,z,span,width,height,angle):
        # 풍상면은 짧고 모래 꼬리는 길다. 능선이 한쪽으로 굽고 바람에 침식되어 갈라진다.
        dx, dz = cos(angle), sin(angle)
        start = rand(-.33,.33)
        profile = [(0.,-.019),(.16,.057),(.32,.343),(.48,.68),(.62,.91),(.75,.992),(.88,.51),(1.,-.018)]
        prev = []
        side = rand(-.16,.16)
        for j in range(19):
            t = (j-9)/9
            chord = 1.-.56*t*t
            sweep = t*side + .24*t*t+.024*sin(7.8*t+start)
            fade = (1.-t*t)**1.48
            row=[]
            for v,h in profile:
                along = span * (sweep+.74-(v+rand(-.016,.016))*chord)
                across = width * (t + .19*sin(v*3.6+start)*chord)
                px = x+along*dx-across*dz
                pz = z+along*dz+across*dx
                relief = h*fade*(1.+.113*cos(8.*t+v+start)+rand(-.039,.039))
                lift = height*relief-.012 if h>0. else h
                row.append(point(px,pz,lift,"e7b660",.85+.23*relief,(.5+pz/20.,.5-px/20.)))
            if prev:
                for k in range(1,len(row)):
                    faces.append((prev[k-1],row[k-1],row[k],prev[k]))
            prev=row

    # 같은 위치에서 지면 무늬와 쌓인 모래가 이어지도록 첫 재질 구간을 따로 둔다.
    groups=[]
    for key,cx,cz,w,h,solid in placements(8):
        if not solid:
            continue
        large = w>4
        for j in range(3 if large else (1 if key=="rock_large" else 2)):
            x = cx + (j-1)*w*.33 if large else cx + rand(.15,.4)*w
            z = cz-h*.4 if large else cz + (j-.5)*h*.53
            size = rand(.69,1.24)*(1.39 if large else 1.)
            mound(x,z,size*rand(2.6,3.75),size*rand(.85,1.56),size*rand(.23,.44),rand(.29,.59))
            if rng.random()<.6:
                mound(x+size*.82,z+size*.28,rand(1.38,2.8),rand(.38,.91),rand(.1,.25),rand(.23,.68))
            groups.append((x,z,size))
    bank_faces = len(faces)

    # 평면에 뿌리를 고정하면 모래 아래에 가라앉는다. 겹친 언덕의 실제 최상단을 찾는다.
    from mathutils.bvhtree import BVHTree
    surface = BVHTree.FromPolygons(verts,faces)

    def ground(x,z):
        p,_,_,_ = surface.ray_cast((z,-x,2.),(0.,0.,-1.),2.)
        return p.z if p else 0.

    terrain = list(placements(8))
    obstacles = []
    moving = 0

    def locate(x,z,radius):
        # 씨앗마다 경로를 다시 뽑지 않고 한정된 거리에서 기단과 큰 잔해를 비킨다.
        nonlocal moving
        for i in range(36):
            d = .264*(i**.56)
            px,pz = x+cos(i*2.4)*d,z+sin(i*2.4)*d
            if any(abs(px-cx)<w*.49+radius and abs(pz-cz)<h*.49+radius
                   for _,cx,cz,w,h,solid in terrain if solid):
                continue
            if any((px-cx)**2+(pz-cz)**2<(r+radius)**2 for cx,cz,r in obstacles):
                continue
            moving += int(i>0)
            obstacles.append((px,pz,radius))
            return px,pz
        return None

    def slab(x,z,span,width,h,angle,dye):
        if span>.097:
            obstacles.append((x,z,1.21*span))
        dx,dz=cos(angle),sin(angle)
        lean=rand(-.49,.51)
        # 밑면 일부가 노출되지 않게 경사면에서는 아랫단을 실제 모래 속까지 내린다.
        base = ground(x,z) - h*.13
        outline = [(1.,-rand(.38,.84)),(1.,.64),(rand(.17,.78),1.),(-.69,1.),
                   (-1.,rand(-.1,.72)),(-1.,-.71),(-rand(.37,.82),-1.),(.55,-1.)]
        # 바닥·중간·윗면의 표본 수를 유지해 이웃 군락의 위치가 바뀌지 않게 한다.
        # 잘려 나간 모서리와 경사진 단면은 돌 크기에 따라 다르게 만든다.
        wide = span > .17
        top = rand(.58,.89)
        offset = .126*sin(angle*13.18)
        layers = []
        for row_id in range(3):
            row = []
            for i,(u,v) in enumerate(outline):
                chop = .125*sin(i*2.13+angle*8.36)+.089*cos(i*4.71-angle*2.6)
                relief = rand(-.095,.095)
                k = .84+.132*sin(i*1.57+angle*3.77)+.61*chop
                scale = (1.+.38*chop, k, top*k)[row_id]
                along = u*scale+offset*row_id*.65
                across = v*scale+chop*.45+.17*lean*row_id
                px = x+span*along*dx-width*across*dz
                pz = z+span*along*dz+width*across*dx
                roof = .925+lean*u+.17*v+relief+.42*chop
                if row_id == 0:
                    py = min(base-.24*h-.13*span,ground(px,pz)-.016)
                else:
                    py = base+h*roof*(.53 if row_id==1 else 1.)
                gain = (.22,.69,1.08)[row_id]*rand(.91,1.07)
                row.append((px,pz,py,gain))
            layers.append(row)

        # 큰 조각은 모래 바람이 깎은 어깨를 한 단 더 만든다.
        if wide:
            shoulder=[]
            for i,(lo,hi) in enumerate(zip(layers[1],layers[-1])):
                t = .35+.21*sin(i*3.757+angle)
                shoulder.append((lo[0]+(hi[0]-lo[0])*t,lo[1]+(hi[1]-lo[1])*t,
                                 lo[2]+(hi[2]-lo[2])*.78,.82+.08*cos(i*1.7+angle)))
            layers.insert(2,shoulder)
        prev=[]
        for j,layer in enumerate(layers):
            row=[]
            for i,(px,pz,py,gain) in enumerate(layer):
                u,v = outline[i]
                # UV의 첫 성분 11은 사암이다. 옆면에서도 접선이 생기도록 단마다 간격을 둔다.
                idx = point(px,pz,py,dye,gain,(11.+.087*u+.067*v,.10+.18*j+.089*v-.04*u))
                row.append(idx)
            if prev:
                for k in range(len(row)):
                    faces.append((prev[k-1],prev[k],row[k],row[k-1]))
            prev=row
        # 평평한 뚜껑 대신 살짝 기운 쐐기 모양으로 닫는다.
        peak=point(x+span*offset*dx,z+span*offset*dz,base+h*1.01,dye,1.,(11.,.935))
        for k in range(len(prev)):
            faces.append((prev[k-1],prev[k],peak))

    sway = random.Random(9385).uniform

    dry_colors = random.Random(4611)
    def leaf(x,z,base,dx,dz,rise,length,width,dip,color,split):
        # 줄기를 따라 휘어지는 소엽을 붙인다. 가지를 흔들 때는 뿌리와의 거리를 사용한다.
        curl = sway(-.41,.41)
        lean = sway(-.19,.23)
        dry = not split and sway(0.,1.) < .24
        if dry:
            rise *= .77
            dip = rise*sway(.74,1.13)
            color = dry_colors.choice(('aa7636','8d5e31','b5995b'))

        def knot(t,w,depth,shade,stem=False):
            along = length*t
            # 소엽 시작점은 이차곡선의 표본 사이를 잇는 실제 줄기 위에 놓는다.
            curve = t*t
            if stem:
                a = int(7*t)/7
                curve = a*a + (t-a)*(2.*a+1./7)
            across = width*(w+(.46*(dx+dz)+curl)*curve)
            py = base + rise*t - dip*curve - depth
            index = point(x+along*dx-across*dz,z+along*dz+across*dx,py,color,shade,
                          (2.5+w*.227,t))
            anchors[index] = (x,z,base)
            return index

        if split:
            # 잎자루 끝은 가늘게 한다. 양쪽 소엽을 비껴 붙이고, 안쪽은 솟고 끝은 처지게 한다.
            prev=[]
            for j in range(8):
                t = j/7
                w = .053-.039*t
                row = [knot(t,s*w,0.,.41+.66*t) for s in (-1,1)]
                if prev:
                    faces.append((prev[0],row[0],row[1],prev[1]))
                prev=row
            for j in range(13):
                for side in (-1,1):
                    t = .108+.058*j+sway(-.014,.014)+side*.012
                    span = side*(.32+.66*sin(t*3.79))*sway(.65,1.11)
                    pitch = width*abs(span)
                    fall = pitch*sway(.34,1.12)
                    fold = pitch*(sway(.16,.42)+lean*side)
                    reach = min(.995-t,sway(.137,.237))
                    w = sway(.014,.023)
                    gain = sway(.79,1.1)
                    blade=[]
                    for f,scale in ((0.,.74),(.36,1.),(.72,.61)):
                        mid = t+reach*(f*.65+f*f*.35)
                        bend = fall*f*f-fold*4.*f*(1.-f)
                        spread = span*f*(1.32-.32*f)
                        gain_t = gain*(.45+.27*t+.31*f)
                        row = [knot(mid+s*scale*w,spread,bend+pitch*s*.04*f,
                                    gain_t*(1.+s*side*.09),stem=f==0.) for s in (-1,1)]
                        if blade:
                            faces.append((blade[0],blade[1],row[1],row[0])[::side])
                        blade=row
                    tip = knot(t+reach,span,fall,gain*1.087)
                    faces.append((blade[0],blade[1],tip)[::side])
            return

        # 중심을 접은 잎은 아래에서 밖으로 벌어진다. 마른 겉잎은 더 낮고 가늘다.
        base_tip = knot(0.,0.,0.,.16)
        prev=[]
        for t,w in ((.21,.54),(.52,1.),(.807,.48)):
            twist = sin(t*3.86+curl*6.2)*.54
            row=[knot(t,w*side,width*w*(.45*abs(side)+twist*side),
                      (.21+.97*t)*(1.08 if not side else .82+side*lean)) for side in (-1,0,1)]
            if prev:
                for k in range(2):
                    faces.append((prev[k],row[k],row[k+1],prev[k+1]))
            else:
                faces.extend(((base_tip,row[0],row[1]),(base_tip,row[1],row[2])))
            prev=row
        tip = knot(1.,0.,0.,1.12)
        faces.extend(((prev[0],tip,prev[1]),(prev[1],tip,prev[2])))

    big = 0
    for x,z,size in groups:
        for j in range(rng.randint(4,12)):
            span = rand(.053,.14) if j else rand(.19,.44)
            d = pick(('e0ac68','ac7545','cc9953','996139','d99855','ca8f4a','cc965e'))
            if j==0 and rng.random()<.076:
                d=pick(('305a72','6d9290','274c62'))
            slab(x+rand(-.64,1.65)*size,z+rand(-1.28,.63)*size,span,
                 span*rand(.41,.87),span*rand(.37,.91),rand(0,tau),d)
        crown = rng.random()<.28
        for n in range(rng.randint(1,3)):
            px=x+rand(-.66,1.03)
            pz=z+rand(-1.38,-.56)
            palm=crown and n==0
            s=rand(.78,1.13) if palm else rand(.26,.62)
            center = locate(px,pz,.36 if palm else .17)
            if center:
                big += palm
                px,pz = center
            base = ground(px,pz)-.011
            for j in range(9 if palm else 16):
                a=j*2.4+rand(-.19,.19)
                length=s*rand(.61,1.17)
                h=s*rand(1.39,2.3) if palm else s*rand(.72,1.7)
                dip=h*rand(.41,.79) if palm else h*rand(.11,.77)
                if palm:
                    dye=pick(('647744','809054','71804d','425d40','4d673c','76864f'))
                else:
                    dye=pick(('d8ac6b','978a3f','a08649','817241','867734','c0ad6c'))
                if center:
                    leaf(px,pz,base,cos(a),sin(a),h,length,s*(.29 if palm else .055),dip,dye,palm)
    print("Dune groups",len(groups),"palms",big,"adjusted",moving,flush=True)
    return bank_faces
