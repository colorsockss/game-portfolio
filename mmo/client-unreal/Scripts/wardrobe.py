"""직업 원본의 내장 텍스처와 기본 자세로부터 직물과 금속 장식을 굽는다. 블렌더 배치 모드용."""
import sys
from pathlib import Path

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "art/models"))
from surface_bake import SIZE, fill, relief, smooth, surface


def ornament(kind, x, y, z):
    # 옆면으로 넘어가는 겹에 완만한 굴곡을 준다. 중심선에서는 좌우가 거울상이다.
    u = (abs(x) + .32 * y + .004 * np.sin(56. * y)) / .073
    v = z / .091
    if kind == 'archer':
        # 가죽에 눌린 잎맥과 잎 가장자리
        u = (u + .12 * np.sin(6.283 * v) + .5) % 1. - .5
        vein = 1. - smooth(.012, .06, abs(u))
        leaf = 1. - smooth(.009, .062, abs(abs(u) - .26 * np.sin(np.pi * (v % 1.))))
        return .54 * leaf + .46 * vein - .22
    # 반 칸 엇갈린 방패꼴과 별자리
    u, v = (u + v + .5) % 1. - .5, (u - v + .5) % 1. - .5
    if kind == 'knight':
        r = np.hypot(u, v)
        sun = np.cos(8. * np.arctan2(v, u))
        ray = 1. - smooth(.11, .235 + .115 * sun, r)
        fillet = 1. - smooth(.009, .054, abs(r - .365))
        return .82 * ray + .63 * fillet - .25
    cross = abs(u + v) * abs(u - v)
    return (1. - smooth(.001, .027, cross)) * (1. - smooth(.13, .46, np.hypot(u, v))) - .17


def comb(kind, x, y, z, r, g, b, metal):
    """본체와 떨어진 긴 머리, 정수리, 귀 뒤만 골라 큰 다발과 가는 결을 잇는다."""
    if kind == 'archer':
        back = smooth(1.01, 1.1, z) * smooth(.083, .103, y) * smooth(.091, .061, abs(x))
        scalp = smooth(1.604, 1.646, z) * smooth(-.032, .007, y)
        crown = smooth(1.718, 1.75, z)
        area = np.maximum(back, np.maximum(scalp, crown))
        silver = smooth(65., 125., b) * smooth(41., 20., r - b) * smooth(19., 11., r - g)
        strength = area * silver * smooth(.33, .09, metal)
        # 매듭에서 내려오는 머리를 몇 개의 큰 물결로 나누고 곡선 사이에 가는 결을 넣는다.
        path = x + .14 * (y - .135) + .0065 * np.sin(27. * z + 34. * x)
        path += .0028 * np.sin(44. * z - 52. * x + 4.) + .006 * np.sin(12. * z - 17. * x + 1.)
        tie = smooth(.054, .094, y)
        sweep = .032 * np.sin(16. * x - 2.8 * y) + .024 * x * np.sin(12. * z + 9.1 * y)
        path = path + .25 * sweep * smooth(1.62, 1.76, z)
        side = .76 * abs(x) + .46 * y - .018 * np.sin(17. * y + .23) - .32 * z
        part = tie
        root = smooth(1.64, 1.76, z)
    else:
        # 마법사의 앞 이마, 눈썹과 목깃을 피해 뒤통수에서 위로 빗어 올린 부분을 다룬다.
        area = np.maximum(smooth(1.61, 1.67, z) * smooth(-.046, -.008, y), smooth(1.722, 1.77, z))
        strength = area * smooth(64., 34., r) * smooth(10., 2., r - b) * smooth(.24, .07, metal)
        path = x + .17 * y + .013 * np.sin(24. * z + 19. * y) + .005 * np.sin(47. * x + 24. * z)
        side = z - .29 * y + .012 * np.sin(y * 55. + 22. * x) + .18 * abs(x)
        part = smooth(.061, .025, abs(x))
        root = smooth(1.69, 1.58, z)

    def flow(u):
        wave = np.sin(354. * u + 1.38 * np.cos(160. * u + 1.2))
        strand = np.sin(863. * u + 2.19 * np.sin(269. * u)) + .55 * np.cos(1253. * u)
        groove = smooth(.29, .98, np.cos(u * 296. + np.sin(134. * u + 2.25)))
        return .31 * wave + .48 * strand - .54 * groove

    pattern = part * flow(path) + (1. - part) * flow(side)
    return strength, pattern, root


def visor(x, y, z, color, normal, orm, rise, j, i):
    """투구 안쪽의 빈 공간에는 금속 반사를 빼고 위아래 강철판 사이에 가는 금테를 둔다."""
    mask = (abs(x) < .12) & (y < -.055) & (z > 1.538)
    u = abs(x[mask]) * 1000.
    height = z[mask] * 1000.
    front = smooth(-.063, -.103, y[mask]) * smooth(89., 69., u)
    plane = color[mask]
    cavity, rough, metal = orm[mask].T.copy()
    seam = height - (1677.8 + .0031*u*u)
    # 원본 세로 통풍구의 끝은 뺨 쪽으로 갈수록 높아진다.
    under = height - 1615. - .475*u
    lower = smooth(-5., 5., under)
    slit = smooth(.403, .20, plane[:, 1]) * lower * smooth(-5., -11., seam)
    inlet = np.maximum(slit, smooth(4.6, 1., abs(seam))*smooth(.412, .168, plane[:, 1]))
    black = inlet * front
    alloy = smooth(.047, .185, plane[:, 0]-plane[:, 2])
    plate = front * smooth(1567., 1597., height) * smooth(1758., 1708., height) * (1.-alloy)
    chin = height - (1572. + .53*u)
    brass = np.maximum(smooth(2.7, .33, abs(seam-6.1)), smooth(2.4, .44, abs(chin-4.7)))
    spine = smooth(3.9, 1.2, abs(u-.047*(1672.-height))) * smooth(-3., -9., seam)
    trim = front * smooth(65., 49., u) * np.maximum(brass, .66*spine*smooth(4., 11., chin))
    plane += plate[:, None] * (np.array([.218, .274, .344], dtype='f') - .68*plane)
    plane += (.89*trim)[:, None] * (np.array([.899, .649, .29], dtype='f') - plane)
    metal += plate*(.83-metal)
    metal += trim*(.91-metal)
    rough += plate*(.375-rough) - .082*trim
    plane += (.96*black)[:, None] * (np.array([.022,.028,.043], dtype='f') - plane)
    metal *= 1.-black
    rough += black * (.872-rough)
    cavity *= 1.-.78*black
    # 8개 세로 통풍구의 중심선과 높이를 바이저 곡률에 맞춘다.
    cut = np.full_like(height, 100.)
    for center, tilt, start, end, radius in (
        (12., .031, 1625., 1661., 3.47), (25., .074, 1631., 1663., 3.31),
        (38., .132, 1638., 1666., 3.11), (51., .17, 1647., 1671., 2.86),
    ):
        offset = u - center - tilt*(height-1645.)
        d = np.hypot(offset, height-np.clip(height, start, end)) - radius
        cut = np.minimum(cut, d)
    # 경사진 연마면과 어두운 홈이 양쪽 조명에서 분리되도록 금속성과 표면 기울기도 함께 바꾼다.
    grille = front * smooth(8., 4.1, cut)
    rim = grille * smooth(2.15, .4, abs(cut-.87))
    pit = grille * smooth(.96, -.25, cut)
    base = np.array([.372, .391, .433], dtype='f')
    gold = np.array([.856, .706, .462], dtype='f')
    plane += (.81*grille)[:, None] * (base-plane)
    plane += (.75*rim)[:, None] * (gold-plane)
    plane += pit[:, None] * (np.array([.019, .022, .026], dtype='f')-plane)
    metal += grille * (.93-metal)
    metal *= 1.-pit
    rough += grille*(.38-rough) - .08*rim + .48*pit
    cavity += grille*(.91-cavity) - .78*pit
    normal[mask] += (.87*grille)[:, None]*(np.array([.5, .5, 1.], dtype='f')-normal[mask])
    rise[j[mask], i[mask]] += .54*rim - 1.36*pit

    color[mask] = plane
    orm[mask] = np.column_stack((cavity, rough, metal))
    normal[mask] += (.58 * black)[:, None] * (np.array([.5, .5, 1.], dtype='f') - normal[mask])
    rise[j[mask], i[mask]] += .65*trim - 1.42*black


def portrait(kind, x, y, z, color, normal, rough, metal, grain, rise, j, i, images):
    """게임용 본체와 같은 좌표에서 눈매를 복원한다. 고개의 방향이 달라져도 무늬가 따라간다."""
    elf = kind == 'archer'
    chin, brow, front = (1.55, 1.668, -.06) if elf else (1.59, 1.699, -.092)
    mask = (abs(x) < .076) & (y < front) & (z > chin) & (z < brow + .045)
    # 기본 자세의 눈 높이와 양쪽 중심을 mm로 재고 눈꼬리를 기준으로 안쪽과 바깥쪽을 구별한다.
    eye, center, span = (1.6535, 32., 15.6) if elf else (1.6855, 29.6, 14.9)
    across = abs(x[mask]) * 1000.
    u = (across - center) / span
    height = (z[mask] - eye) * 1000.
    v = height - (1.48 if elf else 1.12) * u
    cut = np.maximum(0., 1. - u*u)
    upper = cut * (4.95 if elf else 4.15)
    lower = -cut * (4.1 if elf else 3.35)
    taper = smooth(1.08, .86, abs(u))
    # 두 알파 채널에는 눈꺼풀이 움직이는 범위와 위에서부터의 높이를 저장한다.
    # 외곽을 넓혀 속눈썹을 포함한다. UV 경계 바깥은 움직임이 없는 값으로 둔다.
    band = taper * smooth(-1.4, .08, np.minimum(upper+1.24-v, v-lower+.28))
    images[0][j[mask], i[mask], 3] = 1.-.96*band
    images[2][j[mask], i[mask], 3] = np.clip((upper + 1.24 - v) / (upper - lower + 1.52), .012, .988)
    wet = taper * smooth(-.55, .65, np.minimum(upper-v, v-lower))
    lash = smooth(1.16, .8, abs(u)) * smooth(2.15, .52, abs(v - upper - .66))
    rim = taper * smooth(1.93, .3, abs(v - lower + .65))
    p = color[mask]
    r, _, b = p.T.copy()
    skin = smooth(.04, .126, r-b) * smooth(.20, .47, r) * smooth(.095, .025, metal[mask])
    skin *= smooth(chin, chin+.019, z[mask]) * smooth(brow+.045, brow+.01, z[mask])
    nose = smooth(19., 5., across) * smooth(38., 16., abs(height+17.))
    lip = smooth(1.17, .61, np.hypot(across/25., (height + (57. if elf else 52.))/11.))
    cheek = smooth(1.26, .26, np.hypot((across-41.)/26., (height+23.)/19.))
    p += (skin * ((.038 if elf else .023)*cheek + .019*nose + .031*lip))[:, None] * np.array([1., -.25, -.11], dtype='f')
    p += (skin * grain[mask] * .009)[:, None]
    # 귀 밑에서 턱선으로 이어지는 그늘과 광대, 눈두덩, 아랫입술의 넓은 색면을 먼저 조정한다.
    jaw = smooth(-26., -61., height)*smooth(21., 52., across)
    malar = smooth(1.26, .13, np.hypot((across-42.)/31., (height+18.)/11.))
    temple = smooth(28., 68., across) * smooth(31., 8., abs(height-4.))
    socket = smooth(1.44, .65, np.hypot(u, (height-1.)/10.))
    warmth = np.array([.055, .011, .003] if elf else [.051, .013, -.006], dtype='f')
    p += skin[:, None] * (warmth*(.69+.59*jaw[:, None]) + (.038*malar-.077*temple-.04*socket)[:, None])
    lipcut = np.exp(-.5*((height+(56. if elf else 51.)+.98*u)/2.3)**2) * smooth(25., 11., across)
    p += (skin*lip)[:, None] * np.array([.038,-.043,-.018] if elf else [.012,-.027,-.018], dtype='f')
    p *= 1. - (.22 * lipcut * skin)[:, None]
    if not elf:
        # 턱 수염은 먼 곳에서 잡음으로 보이지 않게 넓은 그늘 속에 흩어 놓는다.
        beard = smooth(-37., -72., height + .48*across) * (1.-lip) * skin
        p += beard[:, None] * np.array([-.069,-.05,-.036], dtype='f')
        p -= (beard*np.maximum(grain[mask]-.25, 0.)*.047)[:, None]
    low = smooth(1.01, .23, np.hypot(u*.94, (v-lower+3.1)/3.8))
    p += (.038*skin*low)[:, None]
    # 2K 본체에서 한쪽 눈의 세로 폭은 수 픽셀이다. 위쪽 눈꺼풀에 그늘을 두고 동공과 홍채를 분리한다.
    iris_x = across - center + .64
    iris_z = height - .62
    radius = np.hypot(iris_x, iris_z)
    iris = smooth(6.61, 5.26, radius)
    pupil = smooth(3.1, 2.02, radius)
    bright = smooth(5.86, 4.56, radius) * (1. - pupil) * smooth(4.82, -3.07, iris_z)
    dye = np.array([.18, .424, .329] if elf else [.173, .321, .43], dtype='f')
    shade = .19*smooth(3., .2, upper-v) + .072*abs(u)
    sclera = np.array([.682, .637, .606], dtype='f') - shade[:, None]
    base = np.array([.077, .079, .082], dtype='f') + bright[:, None]*dye
    paint = sclera + iris[:, None] * (base - sclera)
    # 상안검의 경계는 진하고 아랫눈꺼풀은 원본의 살구색을 남긴다.
    p += (.88*lash)[:, None]*(np.array([.127,.086,.068], dtype='f')-p)
    p += (.55*rim)[:, None]*(np.array([.38,.24,.195], dtype='f')-p)
    p += wet[:, None]*(paint-p)
    color[mask] = p
    rough[mask] += skin*(.039 + .025*grain[mask] - .092*nose - .119*lip)
    rough[mask] += skin*(.062*jaw - .03*malar - .033*low)
    rough[mask] += wet * (.149 - rough[mask])
    metal[mask] *= 1.-np.maximum(skin, wet)
    # 원래 홍채에 새겨진 국소 노멀이 흰자에 번지지 않게 한다.
    normal[mask] += (.85*wet)[:, None]*(np.array([.5,.5,1.], dtype='f')-normal[mask])
    # 동공에 흰 점을 칠하지 않고 둥근 표면이 조명 방향에 따라 반사하게 한다.
    rise[j[mask], i[mask]] += 1.86 * smooth(8.6, 0., radius) * smooth(1.3, .24, abs(v) / 6.)


def heraldry(kind, x, y, z, cloth, plate, gold, color, rough, metal, rise, j, i):
    """먼 카메라에서 남는 큰 배색을 먼저 정하고, 자수와 그 옆의 눌린 솔기만 높인다."""
    zone = (cloth > .015) & (z < 1.54) & (abs(x) < .4)
    u, v, back = abs(x[zone]), z[zone], y[zone]
    base = cloth[zone]
    if kind == "knight":
        # 망토의 기존 태양 아래로 내려오는 의장검과 겹날개. 접힌 골짜기의 명암은 남긴다.
        outer = smooth(.028, .083, back) * smooth(1.31, 1.266, v)
        h = 1.252 - v
        wing = u - (.053 + .18*h)
        field = smooth(.024, -.004, wing) * smooth(.418, .227, h)
        hem = smooth(.71, .39, v)
        fade = .35 * field * outer + .41 * hem
        ground = (.16, .098, .14)
        arc = h - .142 + 1.21*u - 2.83*u*u
        feather = np.maximum.reduce([smooth(.0108, .0037, abs(arc - gap)) * smooth(end, end-.018, u)
                                     for gap, end in ((0., .171), (.045, .136), (.086, .102))])
        tip = smooth(.0085, .0019, abs(u - .018 + .039*h)) * smooth(.482, .426, h)
        pommel = smooth(.011, .003, abs(u + .51 * abs(h-.161) - .035))
        socket = smooth(.008, .002, abs(u + .43 * abs(h-.015) - .021))
        stitch = outer * np.maximum.reduce([feather, .82*tip, pommel, socket])
        bright = (.996, .746, .346)
        strength = .92
    elif kind == "mage":
        # 짧은 망토의 두 겹 초승달과 외투의 남청색 안단. 등 중앙에 달린 금장과 겹치지 않는다.
        hem = smooth(.91, .49, v)
        yoke = smooth(.008, .049, back) * smooth(1.155, 1.197, v) * smooth(1.54, 1.473, v)
        h = (v - 1.376) * 1.06
        radius = np.hypot(u, h)
        orbit = np.hypot(u * .64, h + .014)
        crescent = smooth(.139, .129, radius) * smooth(.118, .128, np.hypot(u, h-.023))
        orbit_line = smooth(.009, .0025, abs(orbit-.115))
        star = smooth(.0095, .003, abs(abs(u-.159)+.66*abs(h+.067)-.018))
        stitch = yoke * np.maximum.reduce([crescent, orbit_line, star])
        fade = .16 + .56*hem + .39*smooth(.048, .19, u)*yoke
        ground = (.023, .064, .264)
        bright = (.573, .893, 1.)
        strength = .85
    else:
        # 허리 아래의 가죽에 서로 물리는 두 겹의 잎을 압인한다. 금속 테두리에는 무늬를 넣지 않는다.
        skirt = smooth(1.079, .981, v) * smooth(.556, .664, v)
        hem = smooth(.91, .63, v)
        seam = u - (.063+.261*(1.02-v))
        leaflet = np.sin(9.35 * (1.024-v))
        field = smooth(.01, -.005, abs(seam) - .039 * leaflet)
        fade = (.44 * hem + .21 * field)*skirt + .32 * smooth(1.315, 1.064, v)
        ground = (.005, .202, .154)
        edge = smooth(.012, .0034, abs(abs(seam) - .039*leaflet))
        spine = smooth(.0068, .0016, abs(seam)) * smooth(.71, .76, v)
        stitch = skirt * np.maximum(edge, .64*spine)
        bright = (.706, .963, .731)
        strength = .94
    pigment = color[zone]
    # 원단의 밝기에 비례해서 주름을 유지한다. 알베도 상수로 덮으면 그늘에서도 뜬다.
    tone = np.clip(pigment.max(axis=1) / .32, .29, 1.16)
    pigment += (base * fade)[:, None] * (np.array(ground, dtype='f')*tone[:, None] - pigment)
    # 축소된 밉에서는 촘촘한 금실이 한 줄로 합쳐진다. 넓힌 실의 경계만 살짝 눌러 큰 색면과 나눈다.
    fabric = np.minimum(1., base*1.42)
    thread = strength * stitch * fabric
    seam_shadow = smooth(.012, .22, stitch) * smooth(.54, .17, stitch) * fabric
    pigment *= (1. - .24 * seam_shadow)[:, None]
    pigment += thread[:, None] * (np.array(bright, dtype='f') * (.35+.65*tone[:, None]) - pigment)
    color[zone] = pigment
    rough[zone] += thread * (.418-rough[zone]) + .044 * seam_shadow
    metal[zone] += thread * (.44-metal[zone])
    rise[j[zone], i[zone]] += .68*thread - .15*seam_shadow
    # 잿빛으로 뜨는 강철은 금테와 분리하고, 옷감의 밝은 실과 금속의 반사를 구분한다.
    steel = np.maximum(0., plate-gold)
    color += steel[:, None] * np.array([-.034, -.006, .031], dtype='f')
    rough -= .043 * steel + .024 * gold
    print(f"[wardrobe] {kind} embroidery {(thread > .2).sum()} pixels")


def enrich(kind, points, images):
    j, i = np.where(points[:, :, 2] >= 0.)
    x, y, z = points[j, i].T
    color, normal, orm = [image[j, i, :3] for image in images]
    r, g, b = color.T.copy() * 255.
    _, rough, metal = orm.T
    # 옷 작업에서는 얼굴과 손을 제외한다. 황동 자수와 바탕 원단은 색과 금속성으로 나눈다.
    safe = smooth(1.53, 1.45, z) * smooth(.44, .32, abs(x))
    if kind == 'knight':
        fabric = smooth(23., 58., r - g) * smooth(73., 31., g)
        dye = (1., .92, 1.07)
        safe = smooth(.405, .32, abs(x)) + smooth(1.4, 1.52, z) * smooth(.16, .09, abs(x))
        safe = np.minimum(1., safe)
    elif kind == 'archer':
        fabric = smooth(3., 16., g - b) * smooth(-6., 4., g - r)
        dye = (.87, 1.18, 1.14)
    else:
        fabric = smooth(3., 13., b - r) * smooth(1., 8., b - g)
        dye = (.97, 1.055, 1.19)
    cloth = safe * fabric * smooth(.29, .06, metal)
    plate = safe * smooth(.32, .68, metal)
    gold = plate * smooth(5., 24., r - b) * smooth(55., 103., g)
    hide = safe * smooth(.11, .01, metal) * (1. - fabric) * smooth(86., 57., r) * smooth(4., 12., r - b)
    pattern = ornament(kind, x, y, z)
    fibers = np.sin(1348. * z + 860. * x + 487. * y) * np.sin(925. * z - 1124. * x + 503. * y)
    grain = np.random.default_rng(531).uniform(-1., 1., len(z)).astype('f')
    tool = np.sin(157. * x + 32. * y + 291. * z + 1.6 * np.sin(57. * x - 104. * y))
    scuff = smooth(.83, .997, np.sin(1319. * z - 788. * x + 225. * y + tool)) * smooth(.23, .97, tool)
    # 염색한 실과 눌러 찍은 가죽 부분을 다르게 처리한다.
    color *= 1. + cloth[:, None] * (np.array(dye, dtype='f') - 1.)
    color *= 1. + (cloth * (.21 * pattern + .043 * fibers) + hide * .042 * grain
                   + plate * (.016 * tool + .062 * scuff))[:, None]
    color += gold[:, None] * np.array([.059, .032, -.017], dtype='f')
    rough += cloth * (-.118 * pattern + .06 * fibers - .058) + hide * (.059 + .087 * grain)
    rough += plate * (.018 * tool + .063 * scuff + .012 * grain + .019) - .012 * gold
    metal += (.89 - metal) * plate * .43
    # 원래 노멀의 국소 좌표계에서 기울기를 회전시킨다. 섬 밖과 UV가 멀리 뛴 곳은 미분하지 않는다.
    rise = np.zeros(points.shape[:2], dtype='f')
    rise[j, i] = cloth * (.22 * pattern + .085 * fibers) + hide * .084 * grain - .072 * plate * scuff
    heraldry(kind, x, y, z, cloth, plate, gold, color, rough, metal, rise, j, i)
    hair = 0.
    if kind in ('archer', 'mage'):
        hair, fibers, root = comb(kind, x, y, z, r, g, b, metal)
        amount = (.135 + .078 * smooth(1.67, 1.42, z)) if kind == 'archer' else .40
        color *= 1. + (hair * (amount * fibers - .12 * root))[:, None]
        if kind == 'archer':
            color += hair[:, None] * np.array([-.026, -.006, .018], dtype='f')
        else:
            color += hair[:, None] * np.array([.004, .012, .021], dtype='f')
        rough += hair * (.047 * root - .061 * fibers - (.036 if kind == 'archer' else .077))
        rise[j, i] += .177 * hair * fibers
    if kind == "knight":
        visor(x, y, z, color, normal, orm, rise, j, i)
    target = (safe > 0.) | (hair > 0.)
    if kind in ("archer", "mage"):
        portrait(kind, x, y, z, color, normal, rough, metal, grain, rise, j, i, images)
        target |= rise[j, i] != 0.
    changed = relief(points, j, i, rise, normal, target)
    fill(points, j, i, images, (color, normal, orm))
    print(f"[wardrobe] {kind} pixels {len(j)} fabric {(cloth>.3).sum()} metal {(plate>.3).sum()} "
          f"leather {(hide>.3).sum()} changed normals {changed}")


def locks(kind, images):
    """얼굴 가장자리의 머리카락 두께와 관계없이 머릿결과 광택을 가닥을 따라 유지한다."""
    # 같은 메시의 비어 있던 42×106px 안에 세로로 편 UV다. 양쪽 8픽셀 이상 여백을 둔다.
    left = 96 if kind == "archer" else 5
    rows = np.s_[5:111, left:left+42, :3]
    across = (np.arange(42, dtype='f')[None, :] - 9.5) / 22.
    along = (np.arange(106, dtype='f')[:, None] - 9.5) / 86.
    phase = (across + .027*np.sin(9.*along + 5.*across)) * 2.*np.pi
    hair = .28*np.sin(4.*phase) + .44*np.cos(7.*phase+.51) + .24*np.sin(3.*phase-.76)
    groove = (.5 + .5*np.cos(3.*phase+1.1))**4
    sheen = .91 + .155*np.sin(along*6.1-1.) + .135*hair - .12*groove
    color = (.855, .807, .711) if kind == "archer" else (.238, .207, .191)
    images[0][rows] = np.clip(np.array(color, dtype='f') * sheen[:, :, None], 0., 1.)
    images[1][rows] = np.stack([.5 + .122*hair, .5 + .016*groove, 1.-.018*hair**2], axis=2)
    images[2][rows] = np.stack([.84-.21*groove, .391+.062*hair+.033*groove, .0*hair], axis=2)



def glove(images):
    """활을 쥔 왼손의 새 UV에 닳은 가죽과 손가락 마디의 겹주름을 굽는다."""
    # 원본의 빈 영역에 손가락마다 같은 크기의 무늬를 쓴다.
    rows = np.s_[291:406, 273:351, :3]
    u = (np.arange(78, dtype='f')[None, :] - 8.5) / 60.
    v = (np.arange(115, dtype='f')[:, None] - 10.5) / 93.
    tau = 2. * np.pi
    grain = .52*np.sin(314.*u + 93.*v) * np.cos(117.*u - 226.*v) + .48*np.sin(153.*v + 183.*u)
    along = v + .019 * np.sin(tau*u)
    fold = np.minimum(abs(along - .312), abs(along - .664))
    turn = .4 * np.cos(tau * u) + .6
    rise = .22 * grain - 1.4 * turn * np.exp(-.5 * (fold / .014)**2)
    seam = np.exp(-.5*(np.sin(tau*u)**2)/.024)
    spec = .9 + .047 * grain + .09 * np.cos(29.*along) + .165*rise
    trim = np.exp(-.5*((v - .115)/.021)**2) + .44*seam
    pigment = np.array([.302, .231, .201], dtype='f') * spec[:, :, None]
    images[0][rows] = pigment + trim[:, :, None] * np.array([.172, .122, .072], dtype='f')
    dy, dx = np.gradient(rise - seam*.55)
    normal = np.stack([-.25*dx, -.38*dy, np.ones_like(dy)], axis=2)
    images[1][rows] = .5 + .5 * normal / np.linalg.norm(normal, axis=2, keepdims=True)
    images[2][rows] = np.stack([.89+.063*rise, .521+.066*grain-.078*trim, .04*trim], axis=2)



def gauntlet(images):
    """기사의 손등과 다섯 손가락에 강철 판, 황동 테, 안쪽의 가죽을 함께 굽는다."""
    for palm, start, height in ((True, 1612, 72), (False, 1707, 64)):
        rows = np.s_[start-11:start+height+11, 1083:1267, :3]
        u = (np.arange(184, dtype='f')[None, :] - 12.5) / 158.
        v = (np.arange(height+22, dtype='f')[:, None] - 10.5) / height
        angle = u * 2. * np.pi
        grain = .29*np.sin(52.*angle + 11.*v) + .49*np.sin(80.*v - 4.*angle + 1.6*np.sin(12.*angle))
        grain += .43*np.sin(22.*v - 9.*angle + 3.3*np.cos(21.*v + 5.*angle))
        if palm:
            # 새끼손가락에서 검지로 이어지는 사선이 판의 경계를 따라 꺾인다.
            back = .5 + .5 * np.cos(angle + .41)
            cover = smooth(.22, .41, back)
            ridge = v - .14 * back**3
            line = np.minimum(abs(ridge - .26), abs(ridge - .61))
            brass = (np.exp(-((line-.055)/.019)**2) + .7*np.exp(-((v-.91)/.018)**2))*cover
            # 손등 중앙의 작은 해 문장은 가슴갑옷의 형상을 따른다.
            dx = ((u + .571) % 1. - .5)*2.17
            dy = v-.60
            distance = np.sqrt(dx*dx + dy*dy)
            flare = .078+.086*(.5+.5*np.cos(8.*np.arctan2(dy, dx)))**2
            rays = smooth(flare+.021, flare-.011, distance)
            circle = np.exp(-((distance-.188)/.013)**2)
            brass = np.maximum(brass, np.maximum(.88*circle, .99*rays))
            fluting = .55*np.sin(4.*angle)**2*cover + .73*rays
        else:
            back = .5 + .5 * np.cos(angle - .785)
            cover = smooth(.14, .32, back)
            line = abs(((v - .059*back) * 3. + .53) % 1. - .5) / 3.
            brass = .78 * np.exp(-((v-.23-.05*back)/.024)**2)*cover
            fluting = .32 * np.sin(3.*angle)**2 * cover
        join = np.exp(-((line/.023)**2))
        side = np.exp(-((line-.035)/.015)**2)
        top = cover*(1.-.93*join)
        height_map = .8*top + .45*brass + .23*side + .12*grain + .24*fluting
        plate = np.array([.561, .549, .551], dtype='f') * (.88 + .22*back + .115*grain + .26*side)[:, :, None]
        leather = np.array([.221, .173, .159], dtype='f') * (1. + .095*grain)[:, :, None]
        base = leather + (plate - leather)*top[:, :, None]
        images[0][rows] = base + (np.array([.901, .681, .361], dtype='f') - base)*brass[:, :, None]
        dy, dx = np.gradient(height_map)
        n = np.stack([-.65*dx, -.69*dy, np.ones_like(dx)], axis=2)
        images[1][rows] = .5 + .5*n/np.linalg.norm(n, axis=2, keepdims=True)
        images[2][rows] = np.stack([.91 - .19*join + .01*grain, .607 - .243*top + .065*grain, .75*top+.092*brass], axis=2)


def bake(slug, body, directory):
    images = []
    labels = ("BaseColor", "Normal", "ORM")
    for label in labels:
        source = bpy.data.images[label + ".png"]
        if not source.packed_file or tuple(source.size) != (SIZE, SIZE):
            raise RuntimeError("Missing packed 2K map: " + label)
        before = source.colorspace_settings.name
        source.colorspace_settings.name = 'Non-Color'
        data = np.empty((SIZE, SIZE, 4), dtype='f')
        source.pixels.foreach_get(data.ravel())
        source.colorspace_settings.name = before
        images.append(data)
    eyelids = slug in ("mage", "archer")
    if eyelids:
        images[0][:, :, 3] = 1.
        images[2][:, :, 3] = 1.
    enrich(slug, surface(body.data), images)
    if eyelids:
        locks(slug, images)
    if slug == "archer":
        glove(images)
    if slug == "knight":
        gauntlet(images)
    output = bpy.data.images.new("WardrobeBake", width=SIZE, height=SIZE, alpha=False, is_data=True)
    output.file_format = 'PNG'
    if eyelids:
        packed = bpy.data.images.new("Lids", width=SIZE, height=SIZE, alpha=True, is_data=True)
        packed.alpha_mode = 'CHANNEL_PACKED'
        packed.file_format = 'PNG'
    for label, pixels in zip(labels, images):
        path = directory / f"{slug}_{label.lower()}.png"
        temp = path.with_suffix(".tmp.png")
        target = packed if eyelids and label != "Normal" else output
        target.pixels.foreach_set(pixels.ravel())
        target.save(filepath=str(temp))
        temp.replace(path)
    bpy.data.images.remove(output)
    if eyelids:
        bpy.data.images.remove(packed)


if __name__ == "__main__":
    # 단독 실행은 블렌더 원본을 읽어 텍스처만 내보낸다. 스킨과 모션은 건드리지 않는다.
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    art = Path(__file__).resolve().parents[2] / "art"
    directory = Path(args[0]).resolve() if args else art / "characters/textures"
    directory.mkdir(parents=True, exist_ok=True)
    for name in args[1:] or ("Knight", "Archer", "Mage"):
        if name not in {"Knight", "Archer", "Mage"}:
            raise ValueError("Unknown class " + name)
        slug = name.lower()
        file = "SolarKnight_Animated.blend" if name == "Knight" else f"{name}_Game.blend"
        source = art / "models" / (slug + "_tripo") / "game" / file
        bpy.ops.wm.open_mainfile(filepath=str(source))
        bake(slug, bpy.data.objects[slug], directory)

