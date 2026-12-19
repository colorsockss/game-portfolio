"""설원 전나무 잔가지의 침엽과 부분적으로 내려앉은 눈을 기본색·높이·거칠기로 굽는다."""
from math import cos, sin
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from cherry_atlas import pack


def spray(seed, snow):
    rng = Random(seed)
    rand = rng.uniform
    tone = np.array((52., 87., 91.))
    rgba = Image.new("RGBA", (512, 512), (41, 71, 77, 0))
    ridges = Image.new("L", rgba.size)
    cover = Image.new("L", rgba.size)
    draw = ImageDraw.Draw(rgba)
    relief = ImageDraw.Draw(ridges)
    drift = ImageDraw.Draw(cover)
    slant = rand(-23., 23.)

    def axis(t):
        return (256. + t*slant + 9.*sin(6.*t), 5. + t*446.)

    def blade(x, y, length, angle, width, light):
        dx, dy = sin(angle), cos(angle)
        end = x + length*dx, y + length*dy
        outline = [(x - width*dy, y + width*dx), (x + width*dy, y - width*dx), end]
        draw.polygon(outline, tuple(int(v) for v in tone*light) + (255,))
        relief.polygon(outline, int(light*52.))
        if width > 1.55:
            draw.line(((x, y), end), tuple(int(v) for v in (tone*light + 19.)) + (255,))

    def twig(anchor, angle, reach, thickness, light):
        x, y = anchor
        dx, dy = sin(angle), cos(angle)
        end = x + reach*dx, y + reach*dy
        draw.line([anchor, end], (96, 65, 39, 255), thickness)
        relief.line([anchor, end], 80, thickness)
        # 가지 끝으로 갈수록 잎을 짧고 곧게 세운다.
        for i in range(int(reach*.43)):
            t = min(1., (i + rand(0., 1.))/(reach*.43))
            sign = -1. if i % 2 else 1.
            arc = angle + sign*rand(.42, 1.43)*(1.-.68*t)
            blade(x+dx*t*reach, y+dy*t*reach, rand(20., 41.)*(1.-.32*t),
                  arc, rand(1.8, 4.2), light*rand(.61, 1.35)*(.76+.44*t))
        if rng.random() < snow:
            t = rand(.22, .65)
            for _ in range(rng.randint(6, 13)):
                h = t+rand(-.18, .22)
                px, py = x+dx*h*reach+rand(-8.,8.), y+dy*h*reach+rand(-8.,8.)
                r = rand(6., 18.)
                drift.ellipse((px-r, py-r, px+r, py+r), 235)

    for k in range(16):
        t = k/18. + rand(.01,.06)
        sign = 1. if k%2 else -1.
        reach = (1.-t*t)*rand(166., 207.) + 31.
        angle = sign*rand(.69, 1.09)
        x, y = axis(t)
        reach = min(reach, (216.-(x-256.)*sign)/abs(sin(angle)), (462.-y)/cos(angle))
        # 옆가지가 갈라지는 지점에서 더 짧은 두 갈래가 나온다.
        for fraction in (.38, .61):
            twig((x+fraction*reach*sin(angle), y+fraction*reach*cos(angle)),
                 angle+sign*rand(-.71, .67), .43*reach, 4, rand(.72, .96))
        twig((x,y), angle, reach, 8, rand(.81, 1.15))
    for k in range(12):
        x, y = axis(k/12.)
        xx, yy = axis((k+1)/12.)
        twig((x,y), (xx-x)/37., yy-y, 12-k//2, 1.18)

    c = np.array(rgba, dtype='f')
    b = np.asarray(ridges,dtype='f')/49.
    alpha = np.asarray(rgba.getchannel("A").filter(ImageFilter.GaussianBlur(7.)),dtype='f')/255.
    ice = np.asarray(cover.filter(ImageFilter.GaussianBlur(5.)),dtype='f')/255.
    noise = np.random.default_rng(seed)
    grain = noise.normal(0., 1., alpha.shape)
    clump = Image.fromarray(noise.standard_normal((48,48)).astype('f'))
    clump = np.asarray(clump.resize(rgba.size, Image.Resampling.BICUBIC))
    frost = ice*alpha*(.45+.38*np.minimum(b,1.7)+.12*clump+.049*grain)
    cap = np.clip((frost-.22)*2.11, 0., 1.)
    snow_color = np.array([184.,207.,218.]) + (7.*clump+4.*grain)[:,:,None]
    c[:,:,:3] += cap[:,:,None]*(snow_color-c[:,:,:3])
    c[:,:,3] = np.maximum(c[:,:,3], cap*255.)
    # 작은 밉에서도 이웃 타일의 가지가 새어 나오지 않도록 투명 여백을 둔다.
    c[:3,:,3] = c[-4:,:,3] = c[:,:5,3] = c[:,-5:,3] = 0.
    return pack(c, b*(1.-.37*cap)+cap*1.54, 220.+31.*cap, 162.+61.*cap+grain*6., .56)


def atlas(base, normal, orm):
    result = [Image.new(mode, (2048,2048)) for mode in ('RGBA','RGB','RGB')]
    for dst,src in zip(result, (base, normal, orm)):
        dst.paste(src.resize((1536,2048), Image.Resampling.LANCZOS))
    for i, snow in enumerate((0., .055, .21, .42)):
        for dst,src in zip(result, spray(314+i, snow)):
            dst.paste(src, (1536, i*512))
    return result


