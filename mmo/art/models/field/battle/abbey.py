"""꽃비의 수도원. 회랑에서 내려오는 행렬 길과 장미 상감을 같은 석판 위에 굽는다."""
import numpy as np


# 장식 메시를 만들 때도 석판의 시작점과 크기를 함께 쓴다.
CENTER = .5
ROW = 1.047
SLAB = 1.461
SHIFT = .715


def beds():
    """중정과 행렬 길 밖에서 줄눈을 따라 모여 자라는 꽃의 뿌리를 정한다."""
    from layout import placements
    from random import Random
    from math import floor, hypot

    rng = Random(5188)
    rand = rng.uniform
    exclude = [(x,z,.5*w,.5*d) for _,x,z,w,d,solid in placements(5) if solid]
    palette = ('e63867','ff85a7','ffeee9','ffbfc1','e64276')
    taken = {}
    result = []
    for step in range(520):
        radius = 12 if step < 184 else 26
        # 세 석판이 만나는 모서리의 두 줄눈을 타고 퍼진다. 틈이 큰 곳에만 긴 가지를 낸다.
        r = rng.randrange(-int(radius/ROW),int(radius/ROW))
        x0 = CENTER+round((rand(-radius,radius)-CENTER+r*SHIFT)/SLAB)*SLAB-r*SHIFT
        heading = rng.choice((-1,1))
        z0 = ROW*(r+int(heading<0))
        tone = rng.choice(palette)
        spread = rand(.18,.59)
        for _ in range(rng.randint(3,10)):
            if rng.random() < .54:
                x,z = x0+rand(-spread,spread),z0
            else:
                x,z = x0,z0+heading*rand(.018,spread)
            if min(abs(x-CENTER),abs(z))<2.83 or hypot(x-CENTER,z)<4.3:
                continue
            if any(abs(x-px)<w+.16 and abs(z-pz)<h+.16 for px,pz,w,h in exclude):
                continue
            cell = floor(x*4),floor(z*4)
            if any((x-px)**2+(z-pz)**2 < .132**2 for i in (-1,0,1) for j in (-1,0,1)
                   for px,pz in taken.get((cell[0]+i,cell[1]+j),())):
                continue
            taken.setdefault(cell,[]).append((x,z))
            size = rand(.59,1.25)
            result.append((x,z,size,tone))
    return result


def ease(a, b, x):
    w = np.clip((x-a)/(b-a), 0., 1.)
    return w*w*(3.-2.*w)


def window(x, z, grid, stripe):
    # 큰 잎 사이로 작은 잎이 뻗어나가는 두 겹의 장미와 돌아가는 가느다란 놋쇠 선.
    r = np.hypot(x,z)
    angle = np.arctan2(z,x)
    width = np.pi/4.
    sector = np.remainder(angle+width*.5,width)-width*.5
    across = abs(r*np.sin(sector))
    along = r*np.cos(sector)
    tip = across + .69*(abs(along-1.65)**1.46) - .481
    lace = np.hypot(across,along-1.927) - .376
    lobe = np.hypot(across-.249,along-1.454) - .217
    slit = (np.hypot(across,along-1.502) - .132)
    small = .775+.223*np.cos(angle*8.+np.pi)
    edge = r - (2.696+.287*np.cos(8.*angle))
    core = r - (.418 + .122*np.cos(6.*angle))
    center = stripe(r-.183,.052)
    tracing = np.maximum.reduce([stripe(tip,.049), stripe(edge,.049), stripe(edge-.14,.033),
                                 stripe(r-3.264,.051), stripe(core,.047), center])
    lens = np.maximum.reduce([stripe(lace,.033),stripe(lobe,.029),stripe(slit,.021)])
    tracing = np.maximum(tracing, lens*ease(.052,-.022,tip))
    tracing = np.maximum(tracing,stripe(r-small,.032)*ease(0.,.089,tip))
    leaves = ease(.035,-.031,tip)
    leaflets = ease(.042,-.055,lobe)*leaves
    pearl = ease(.138,.064,r) + leaves*ease(-.172,-.238,lace)
    # 외곽 삼각 돌이 어긋나지 않게 같은 방사각에서 이음새와 색을 정한다.
    ring = ease(.069,-.018,abs(r-3.493)-.119)
    step = grid(angle, np.pi/32.)*3.493
    inset = ease(.024,-.021,abs(r-3.493)+step*.69-.113)
    stripework = stripe(r-3.708,.033)
    garnet = np.maximum.reduce([leaves*.92, ring*inset, ease(.021,-.015,core),ease(.02,-.011,r-small)*.68])
    light = np.maximum.reduce([leaflets,ring*(1.-inset),pearl])
    trim = np.maximum(stripework, tracing)
    shadow = ease(3.78,3.68,r)
    # 꽃 사이의 큰 판을 쐐기돌로 나눈다. 꽃잎과 얇은 금속 선 위로는 금이 이어지지 않는다.
    angle_seam = (.5*width-abs(sector))*r
    joint = np.minimum(angle_seam,abs(r-2.529))
    mosaic = stripe(joint,.019,.04)*ease(.729,.977,r)*ease(3.334,3.214,r)
    mosaic *= 1.-np.maximum(leaves,trim)
    wedge = .5+.5*np.sin(np.floor((angle+width*.5)/width)*14.65)
    return shadow, trim, garnet, light, mosaic, wedge


def paving(x,z,detail,clouds,lumps,grain,mix,rgb,grid,stripe,bloom):
    # 회랑의 중심선을 따른다. 줄눈은 장식 안쪽으로 이어지지 않는다.
    x = x-CENTER
    r = np.hypot(x,z)
    rng = np.random.default_rng(1585)
    row = np.floor(z/ROW)
    run = x+SHIFT*row
    cell = np.floor(run/SLAB)
    hue = rng.uniform(-1,1,(78,72)).astype('f')[row.astype(int)%78,cell.astype(int)%72]
    seam = np.minimum(grid(z,ROW),grid(run,SLAB))
    # 자주 밟히는 통로 중앙은 밝게 닳고 가장자리에는 자주색 돌과 땋은 띠가 남아 있다.
    width = np.minimum(abs(x),abs(z))
    length = np.maximum(abs(x),abs(z))
    path = ease(2.392,1.71,width+.14*lumps)
    worn = path*ease(.16,.82,.55+.78*clouds+.41*grain)
    walk = abs(width-2.12)
    border = ease(.43,.38,walk)*ease(25.3,23.,length)
    bud = grid(length,.923)
    knot = walk + .686*bud
    knotwork = np.maximum.reduce([stripe(walk-.342,.039), stripe(walk-.257,.017),
                                  stripe(knot-.213,.031),stripe(bud-.461,.023)*ease(.133,.036,walk)])
    motif = ease(.137,.056,knot) + .64*ease(.089,.033,abs(knot-.39))
    trim = knotwork*border
    dark = border
    red = border*ease(.21,.18,knot)
    ivory = motif*border

    # 원형 상감은 중앙 한 곳에만 놓아 전투 중 길의 방향을 읽을 수 있게 한다.
    center = r < 3.91
    medallion,brass,glass,opal,mosaic,wedge = window(x[center],z[center],grid,stripe)
    for layer,new in ((trim,brass),(red,glass),(ivory,opal),(dark,medallion)):
        layer[center] += medallion*(new-layer[center])
    edge = .017*lumps+.026*grain
    chip = ease(.417,.72,.59*lumps+.37*grain+.168*detail)
    split = seam+edge-.055*chip
    joint = stripe(split,.027,.054)*(1.-dark)
    bevel = stripe(split-.049,.018,.04)*(1.-dark)
    joint[center] = np.maximum(joint[center],.921*mosaic)
    wear = ease(.52,.294,abs((.42*lumps+.21*detail)-.232))*chip
    trim *= 1.-.57*wear
    # 석판마다 결의 방향과 농담을 달리한다. 반사 재질은 벗겨진 부분에서 끊긴다.
    wave = .93*x+z*.47+clouds*2.9+.69*lumps+.22*hue
    vein = ease(.048,.009,grid(wave+.068*grain,.812))
    breakage = ease(.56,.871,chip+.137*grain+.27*lumps+.069*detail)
    gold = trim*(1.-.87*breakage)
    mortar = np.maximum(joint, .66*breakage*dark)
    base = .427+.241*hue+.512*clouds+.181*path-.135*chip
    col = mix(rgb('a06e74'), 'f9d9c6', base)
    col = mix(col, '574755', dark*.824)
    col = mix(col, '493d4e', dark*ease(.71,.06,red)*.33)
    col = mix(col, '8c253c', red*(.882+.28*lumps))
    col = mix(col, 'dac7a7', ivory*.818)
    col[center] *= 1.+(.196*(wedge-.5)*medallion*(1.-brass))[:,None]
    col = mix(col, '49353e', mortar*.801)
    col = mix(col, 'f1c675', gold)
    col = mix(col, '72513c', wear*dark*.413)
    # 낙화는 줄눈 쪽으로 모이고 거친 바깥바닥에서 더 많이 남는다.
    fallen = bloom*ease(3.44,4.12,r)*(.57+.43*ease(.28,.031,split))*(1.-.84*path)
    col = mix(col, 'f55896', fallen)
    col = mix(col, 'ffe3ee', fallen*ease(-.22,.34,lumps))
    shade = 1.009+.105*clouds+.108*detail+.26*bevel-.253*joint+.053*worn
    shade *= 1.-.139*vein*(1.-gold)-.144*chip+.069*gold
    height = .052*lumps+.033*grain+.017*detail+.033*hue*(1.-dark)-.178*mortar
    height += .098*gold+.055*ivory+.036*bevel-.078*chip+.032*fallen
    rough = .653+.126*grain+.059*hue-.162*worn-.198*dark+.16*chip+.113*mortar
    rough = rough*(1.-gold)+(.318+.129*grain+.134*lumps)*gold
    metal = .858*gold
    glow = .163*fallen
    return col,height,shade,rough,metal,glow

