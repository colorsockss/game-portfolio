"""전투 구역의 60m 정사각 지표. 서버의 x가 오른쪽, z가 위쪽이다. 노멀은 OpenGL로 저장한다."""
from pathlib import Path
import sys
sys.dont_write_bytecode = True
from layout import zones, ground
from waves import bake as bake_waves
from marsh import shade as shade_marsh
import foundry

import numpy as np
from PIL import Image

size = 2048
axis = ((np.arange(size, dtype='f') + .5) / size - .5) * 60
x, z = np.meshgrid(axis, -axis)
u, v = (x-z)*.7071, (x+z)*.7071
r, a = np.hypot(x, z), np.arctan2(x, z)


def clip(t):
    return np.clip(t, 0, 1)


def rgb(s):
    return np.frombuffer(bytes.fromhex(s), np.uint8).astype('f')


def mix(base, color, mask):
    if isinstance(color, str):
        color = rgb(color)
    return base + (color - base) * clip(mask)[:, :, None]


def stripe(dist, radius, falloff=.04):
    return clip((radius - np.abs(dist)) / falloff + .5)


def grid(t, period):
    return np.abs((t + period*.5) % period - period*.5)


def noise(rng, n):
    values = rng.random((n, n), dtype='f')
    return np.asarray(Image.fromarray(values).resize((size, size), Image.Resampling.BICUBIC)) - .5


def contact(i):
    # 서버 점유 사각형의 중심을 기준으로 바닥에 퍼지는 접지 그림자와 때를 계산한다.
    from layout import placements
    result = np.zeros_like(x)
    for _, px, pz, w, h, solid in placements(i):
        radius = max(w, h)*1.15 + 2
        ix = slice(*axis.searchsorted((px-radius, px+radius)))
        iz = slice(*axis.searchsorted((-pz-radius, -pz+radius)))
        dist = ((x[iz, ix]-px)/(.42*w+.3))**2 + ((z[iz, ix]-pz)/(.42*h+.3))**2
        result[iz, ix] = np.maximum(result[iz, ix], np.exp(-dist)*(.67 if solid else .37))
    return result


def detail_shade(i):
    # 60m 지면에서 한 픽셀은 약 3cm다. 작은 돌의 그림자가 점으로 뭉치지 않게 최소 폭을 둔다.
    from details import ground_contacts
    marks = ground_contacts(i)
    if not marks:
        raise ValueError(f"Missing ground debris: {i}")
    mask = np.zeros_like(x)
    for px, pz, wx, wz, h in marks:
        a, b = wx+.038, wz+.038
        ix = slice(*axis.searchsorted((px-2.2*a, px+2.2*a)))
        iz = slice(*axis.searchsorted((-pz-2.2*b, -pz+2.2*b)))
        d = ((x[iz, ix]-px)/a)**2 + ((z[iz, ix]-pz)/b)**2
        cast = np.exp(-1.28*d)*min(1., h*12.)
        mask[iz, ix] = np.maximum(mask[iz, ix], cast)
    return mask


def water_distance(path):
    # 실제 배치에서 얻은 밑면을 6 cm 간격으로 채우고 물결이 닿는 범위에서만 거리를 구한다.
    # 지형 높이 전체를 다시 읽거나 게임 중 거리장을 만들 필요가 없다.
    from PIL import ImageDraw
    side = size // 2
    mask = Image.new('L', (side, side))
    paint = ImageDraw.Draw(mask)
    points = (np.fromfile(path, dtype="<f4").reshape(-1, 3, 2) / 60. + .5) * side
    for tri in points.reshape(-1, 6):
        paint.polygon(tri.tolist(), fill=1)
    occupied = np.asarray(mask) > 0
    extent = 28
    cost = np.full(occupied.shape, extent, dtype='f')
    cost[occupied] = 0.
    # 8방향 최단 거리의 근사값이다. 맞은편 구역으로 되감지 않는다.
    for _ in range(extent):
        extended = np.pad(cost, 1, constant_values=extent)
        for iz in range(3):
            for ix in range(3):
                if ix != 1 or iz != 1:
                    step = 1.4142 if ix != 1 and iz != 1 else 1.
                    np.minimum(cost, extended[iz:iz+side, ix:ix+side]+step, out=cost)
    field = Image.fromarray(1. - cost / extent)
    return np.asarray(field.resize((size, size), Image.Resampling.BILINEAR))


def make(i):
    dst = Path(sys.argv[1]) / f'{i:02}'
    dst.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(1373 + i)
    clouds, lumps, grain = [noise(rng, n) for n in (14, 97, 750)]
    spread = clouds + .4*lumps + .17*grain
    # 기존 지표의 세부 결을 다른 방향과 크기로 두 번 읽는다.
    source = ['grass', 'forest', 'dirt', 'dirt', 'cobble', 'forest', 'dirt', 'dirt', 'scorched', 'cobble'][i-1]
    base = np.array(Image.open(ground / f'{source}.png').convert('L'), dtype='f')
    h, w = base.shape
    detail = (base[(z*103).astype(int)%h, (x*103).astype(int)%w]*.65
              + base[(u*79).astype(int)%h, (v*79).astype(int)%w]*.35 - base.mean()) / max(8, base.std())
    shade = 1.04 + .26*spread + .09*grain + detail*.096
    height = .034*lumps + .046*grain + .036*detail
    rough = .82 + .13*grain
    metal, glow = np.zeros_like(x), np.zeros_like(x)
    if i == 7:
        from rime import snow
        col, height, shade, rough = snow(x, z, detail, clouds, lumps, grain)
        glow = .21+.065*spread
    elif i in (1, 2, 3):
        colors = {1: ('5d9b2b', 'b2de4c', 'f2ce94'), 2: ('062635', '276740', '163737'),
                  3: ('b4511d', 'f79930', '9a451c')}
        lo, hi, track = colors[i]
        col = mix(rgb(lo), hi, .45 + spread)
        d = np.abs(u - 2*np.sin(v*.23))
        if i == 1:
            from meadow import road
            main, fork = road(u,v,np.sin,np.cos)
            d = np.minimum(np.abs(main), np.abs(fork))
        if i == 3:
            from railway import bedrock, layout, roadbed
            d = np.abs(x-layout()[0])
        trail = stripe(d + spread*.9, 1.65, 1.1)
        rut = stripe(d - 1 + grain*.1, .115, .14)
        if i in (2,3):
            rut *= 0.
        col = mix(col, track, trail*.88 + rut)
        shade -= .24*rut
        height -= .12*rut
        if i == 1:
            petals = (noise(rng, 980) > .415) * clip((lumps + .2)*3) * (1-trail)
            col = mix(col, 'fff3a4', petals)
            glow = petals*.26
        if i == 2:
            import grove
            grove.floor(x,z,col,height,rough,glow,grain,lumps,clouds)
        if i == 3:
            glow = .085+.025*spread
            roadbed(x,z,col,height,rough,grain,lumps)
            # 빛을 내는 것이 없는 구역이라 발광 채널에 드러난 바위를 적는다. ZoneGround.ush가 읽는다.
            glow = bedrock(x,z,col,height,rough,shade,lumps,clouds)
    elif i in (4, 6):
        shore = u + 1.55 + 1.65*np.sin(v*.37) + .74*clouds + .25*lumps
        if i == 6:
            shore = np.abs(u - 1.84*np.sin(v*.42)) - 2.45 + spread*1.8
        # 물가의 전투 지면이 옅어지는 26.1 m 전에 물을 마무리한다. 모서리를 둥글려 작은 만을 남긴다.
        ax, az = np.abs(x), np.abs(z)
        radius = np.minimum(1., np.maximum(0., np.minimum(ax, az)-12.)*.1)
        distance = np.maximum(ax, az) + 2.6 * radius**2
        bank = 24.1 - distance
        coves = .79*np.sin(.62*u + 2*clouds) + .58*np.sin(.97*v + .55*np.cos(.6*u))
        bank += 1.73*clouds + .46*lumps + coves * (1. if i == 4 else 1.42)
        # 물결이 가장 멀리 밀려와도 바깥은 마른 땅이다.
        bank = np.minimum(bank, 25.27 - np.maximum(ax, az) + .21*np.sin(v*1.4-u*.25))
        # 두 물가가 가까워지는 곳에 뾰족한 끝이 생기지 않게 한다.
        shore = np.minimum(shore, bank) - .35*clip(1. - np.abs(shore-bank)/1.4)**2
        water = clip(shore*2)
        foam = stripe(shore, .15, .4)
        # 여러 크기의 흐름을 섞어 굴절선이 격자처럼 보이지 않게 한다.
        flow = noise(rng, 48)
        warp = noise(rng, 133)
        wave = .056*warp + .048*grain
        caustic = np.sin(v*5.1 + flow*3 + warp*1.4) + np.cos(u*3.9 + lumps*1.8 + clouds*4)
        ripple = stripe(caustic + warp + wave, .075, .12) * clip(.8 + flow)
        if i == 4:
            col = mix(rgb('60f5e7'), '046797', shore*.083 + spread*.35)
            col = mix(rgb('eed4a2'), col, water)
            col = mix(col, 'faffff', foam*.22 + ripple*water*.07)
        else:
            joints = np.minimum(grid(v+.11*warp, .85), grid(u + .61*np.floor(v/.85)+.2*warp, 1.2))
            col = mix(rgb('745775'), '312339', stripe(joints, .045, .08))
            col = mix(col, mix(rgb('190e32'), '66319b', .36 + spread*.78 + .09*ripple), water)
            silt = mix(rgb('39293b'), '76645b', .42 + spread + .21*detail)
            moss = clip(.34 - bank*.28 + .8*clouds + .19*grain + .11*detail)
            silt = mix(silt, '3e4a27', moss)
            col = mix(col, silt, clip(.4-bank*2))
            height -= stripe(joints, .06)*.22*clip(bank+.2)
        # 물이 빠진 뒤 젖은 모래와 자갈 띠. 얕은 곳의 수면 높이는 바꾸지 않는다.
        damp = clip(1. + (shore + .18*flow)*.78) * (1.-water)
        wrack = stripe(shore+1.17+.18*flow+.083*warp, .18, .28)*clip(.26 + .92*lumps + .27*detail)
        col = mix(col, '805737' if i == 4 else '302631', wrack*.68)
        shade *= 1. - .32*damp
        rough -= .36*damp
        height += wrack*.085
        height = height*(1-water) + (.06*wave + .005*ripple)*water
        # 여울과 늪지는 금속성·발광 대신 물가와 구조물까지의 거리를 저장한다.
        metal = clip(.50 + .075*shore)
        glow = water_distance(dst/'water.bin')
        rough -= .58*water
        shade = shade*(1-water) + (1. + wave)*water
    elif i == 8:
        from tomb import paving
        # 왕릉은 ORM 알파에 모래의 피복률, 파랑에 금박을 저장한다.
        col,height,shade,rough,metal,glow = paving(
            x,z,r,a,detail,clouds,lumps,grain,mix,rgb,grid,stripe)
    elif i == 9:
        col,height,shade,rough,metal,glow = foundry.paving(
            x, z, u, v, detail, spread, lumps, grain, mix, rgb, grid, stripe, clip)
    elif i == 5:
        from abbey import paving
        bloom = clip((noise(rng, 930) + .44*spread - .22)*5)*clip(np.abs(u)*.32)
        col,height,shade,rough,metal,glow = paving(
            x,z,detail,clouds,lumps,grain,mix,rgb,grid,stripe,bloom)
    elif i == 10:
        from astrolabe import paving
        col,height,shade,rough,metal,glow = paving(
            x,z,r,a,detail,clouds,lumps,grain,mix,rgb,grid,stripe)
    else:
        raise ValueError(f"Unknown battle zone {i}")
    dirt = contact(i)
    if i == 7:
        dirt *= .22
    shade *= 1 - dirt*(.76 + grain*.3)
    if i == 2:
        shade *= .86 + .31*noise(rng, 25)
    if i == 5:
        shade *= .94 + .16*noise(rng, 33)
        glow += .085
    dy, dx = np.gradient(height)
    if i == 7:
        # 결이 겹쳐 가팔라진 턱은 낮은 해를 등져 먹선처럼 검어진다. 눈은 그늘도 밝으므로 기울기를 완만하게 누른다.
        steep = np.sqrt(1. + (np.hypot(dx, dy)*size/60/.30)**2)
        dx, dy = dx/steep, dy/steep
    # 눈은 높이가 실제 치수라 한 픽셀의 폭으로 나눈다.
    normal = np.stack((-dx, dy, np.full_like(dx, 60/size if i == 7 else .28)), axis=-1)
    normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
    orm = np.stack((clip(.98 + height*.72 - dirt*.44), rough, metal, glow), axis=-1)
    if i in (1, 3, 4, 5, 9, 10):
        # 웅덩이의 거리장, 용광로의 흐름과 발광 채널은 바꾸지 않는다.
        debris = detail_shade(i)
        orm[:, :, 0] *= 1.-.78*debris
        shade *= 1.-.62*debris
    pigment = col*shade[:, :, None]
    if i == 6:
        shade_marsh(dst,orm,pigment)
    for name, values in [('BaseColor', pigment), ('Normal', (normal+1)*127.5), ('ORM', orm*255)]:
        Image.fromarray(np.clip(values, 0, 255).astype('uint8')).save(dst / (name+'.png'), compress_level=1)
    print('Baked', i, flush=True)


if "--zone" in sys.argv:
    index = int(sys.argv[sys.argv.index("--zone")+1])
    if index not in zones or index in (4, 6, 9):
        raise ValueError("Select a dry zone without a flow map")
    make(index)
else:
    if "--water-only" not in sys.argv:
        foundry.bake(Path(sys.argv[1]))
    if "--foundry-only" in sys.argv:
        make(9)
    else:
        bake_waves(Path(sys.argv[1]))
        for index in ((4, 6) if "--water-only" in sys.argv else range(1, 11)):
            make(index)
