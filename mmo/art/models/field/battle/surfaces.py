"""전투 구역의 60m 정사각 지표. 서버의 x가 오른쪽, z가 위쪽이다. 노멀은 OpenGL로 저장한다."""
from pathlib import Path
import sys
from layout import zones, ground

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
    data = ground.parents[1] / 'shared/data/files/Map.tsv'
    bounds = {}
    cx, cz = zones[i]
    result = np.zeros_like(x)
    for line in data.read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == 'kind':
            bounds[fields[1]] = tuple(map(int, fields[2:5]))
        elif fields[0] == 'object':
            w, h, solid = bounds[fields[1]]
            px, pz, yaw = map(int, fields[2:])
            if yaw % 180:
                w, h = h, w
            px, pz = px + w/2 - cx, pz + h/2 - cz
            if max(abs(px), abs(pz)) > 30:
                continue
            radius = max(w, h)*1.15 + 2
            ix = slice(*axis.searchsorted((px-radius, px+radius)))
            iz = slice(*axis.searchsorted((-pz-radius, -pz+radius)))
            dist = ((x[iz, ix]-px)/(.42*w+.3))**2 + ((z[iz, ix]-pz)/(.42*h+.3))**2
            result[iz, ix] = np.maximum(result[iz, ix], np.exp(-dist)*(.67 if solid else .37))
    return result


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
    if i in (1, 2, 3, 7):
        colors = {1: ('5d9b2b', 'b2de4c', 'f2ce94'), 2: ('062635', '276740', '163737'),
                  3: ('b4511d', 'f79930', '9a451c'), 7: ('abcaf2', 'ffffff', '8aabcf')}
        lo, hi, track = colors[i]
        col = mix(rgb(lo), hi, .45 + spread)
        d = np.abs(u - 2*np.sin(v*.23))
        if i == 1:
            d = np.minimum(np.abs(u - v*.6 + 2.5 + 1.3*np.sin(.46*v)), np.abs(u + .8*v - 1.2 + 1.6*np.cos(.32*v)))
        if i == 3:
            d = np.abs(x-2)
        if i == 7:
            d = np.abs(u - 2.7*np.sin(v*.29) + .18*lumps + .5*clouds)
            height *= .35
            shade = .96 + .1*spread + .07*detail
        trail = stripe(d + spread*.9, 1.65, 1.1)
        if i == 7:
            shade += .026*np.sin(3.6*u + 4*clouds + v*.9)
            trail *= .35
            shade -= .13*stripe(grid(v,.67),.13)*stripe(np.abs(d-.69),.09)
        rut = stripe(d - 1 + grain*.1, .115, .14) * (.20 if i == 7 else 1.)
        col = mix(col, track, trail*.88 + rut)
        shade -= .24*rut
        height -= .12*rut
        if i in (1, 2):
            petals = (noise(rng, 980) > .415) * clip((lumps + .2)*3) * (1-trail)
            col = mix(col, 'fff3a4' if i == 1 else '4af7ce', petals)
            glow = petals*(.26 if i == 1 else .1)
        if i == 7:
            rough -= trail*.35
            glow = .21+.065*spread
        if i == 3:
            glow = .085+.025*spread
    elif i in (4, 6):
        shore = u + 1.55 + 1.65*np.sin(v*.37) + .74*clouds + .25*lumps
        if i == 6:
            shore = np.abs(u - 1.84*np.sin(v*.42)) - 2.45 + spread*1.8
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
            glow = .27*water
        else:
            joints = np.minimum(grid(v+.11*warp, .85), grid(u + .61*np.floor(v/.85)+.2*warp, 1.2))
            col = mix(rgb('745775'), '312339', stripe(joints, .045, .08))
            col = mix(col, mix(rgb('190e32'), '66319b', .36 + spread*.78 + .09*ripple), water)
            glow = water*(.14 + ripple*.09) + .1*foam
            height -= stripe(joints, .06)*.22
        height = height*(1-water) + (.06*wave + .005*ripple)*water
        metal = clip(.50 + .075*shore)
        rough -= .58*water
        shade = shade*(1-water) + (1. + wave)*water
    else:
        # 석판의 줄눈과 모서리, 금속 상감의 거칠기를 따로 굽는다.
        joints = np.minimum(grid(x + grain*.012, 1.25), grid(z + .625*np.floor(x/1.25), 1.25))
        seam = stripe(joints + grain*.016, .032, .045)
        bevel = stripe(joints-.055, .018)
        gold = stripe(grid(r, 4), .042) + stripe(grid(r+.24, 4), .026)
        if i == 5:
            col = mix(rgb('a15a75'), 'ffd2c6', .56 + spread*.85)
            frame = np.maximum(grid(u, 7), grid(v, 7))
            petal = np.hypot(grid(u, 7), grid(v, 7)) - (1.34 + .52*np.cos(4*np.arctan2(grid(u, 7), grid(v, 7))))
            gold = stripe(frame-3.24, .037) + stripe(frame-3.06, .022) + stripe(petal, .045)
            bloom = clip((noise(rng, 930) + .44*spread - .22)*5)*clip(np.abs(u)*.32)
            col = mix(col, 'ff6bb0', bloom)
            col = mix(col, 'ffe5ec', bloom*clip(lumps*4))
            glow = bloom*.24
        elif i == 8:
            lapis = stripe(grid(r, 6)-1.9, .29) + stripe(np.sin(a*8)*r, .18)*stripe(r, 6)
            col = mix(rgb('ffc04f'), '15337b', lapis)
            gold = stripe(grid(r, 6)-1.55, .055)+stripe(grid(r, 6)-2.25, .055)
            sand = clip((spread-.12)*4)
            seam *= 1-sand
            col = mix(col, 'ffda7a', sand)
        elif i == 9:
            channel = grid(u, 24)-6 - .12*lumps
            hot = stripe(channel, .79) * (1-stripe(grid(v, 2.35), .11)) * clip(.83 + .65*grain + spread*.47)
            col = mix(rgb('151920'), '652612', .18 + spread*.65 + stripe(channel, 1.9, 2))
            col = mix(col, 'ff5705', hot)
            col = mix(col, 'ffd23d', hot*clip(grain+.3))
            gold = stripe(np.abs(channel)-.81, .05) + stripe(np.abs(channel)-1.23, .023)
            glow = hot + .03*seam
            metal += .5
        else:
            col = mix(rgb('09143e'), '3438a0', .47+spread)
            star = np.minimum.reduce([np.abs(r*np.cos(a-t*np.pi/4))-1.55 for t in range(4)])
            rays = np.abs(np.sin(a*4))*r - .29*np.maximum(0, 5.7-r)
            gold += stripe(grid(r, 8)-2.7,.024) + stripe(grid(r, 8)-2.83,.018)
            gold += stripe(rays, .056)*stripe(r, 5.7) + stripe(star, .04)*stripe(r, 4)
            gold += stripe(r-5.7, .046)+stripe(r-6.05, .023)
            gold += stripe(np.sin(a*32), .065)*stripe(r-5.88, .16)
            gold += stripe(np.hypot(grid(r, 4), np.sin(a*8)*r), .13)
            stars = (noise(rng, 1000) > .50).astype('f')
            col = mix(col, 'b2ddff', stars)
            glow = clip(gold)*.72 + stars
        gold = clip(gold)
        height = height*.44 - seam*.14 + gold*.046
        shade = 1.02 + .19*spread + .092*detail - .25*seam + .19*bevel
        col = mix(col, 'ffd572', gold)
        metal = clip(metal + gold*.65)
        rough = .54 - .23*metal + .16*grain
    dirt = contact(i)
    shade *= 1 - dirt*(.76 + grain*.3)
    if i == 8:
        inlay = stripe(np.sin(a*24)*r, .093) * stripe(r-4.2, .78)
        col = mix(col, 'ffdb7e', inlay)
        metal = clip(metal + .5*inlay)
        glow = .145+.19*inlay
    if i == 2:
        shade *= .86 + .31*noise(rng, 25)
    if i == 5:
        shade *= .94 + .16*noise(rng, 33)
        glow += .085
    dy, dx = np.gradient(height)
    normal = np.stack((-dx, dy, np.full_like(dx, .28)), axis=-1)
    normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
    orm = np.stack((clip(.98 + height*.72 - dirt*.44), rough, metal, glow), axis=-1)
    for name, values in [('BaseColor', col*shade[:, :, None]), ('Normal', (normal+1)*127.5), ('ORM', orm*255)]:
        Image.fromarray(np.clip(values, 0, 255).astype('uint8')).save(dst / (name+'.png'), compress_level=1)
    print('Baked', i, flush=True)


for index in range(1, 11):
    make(index)
