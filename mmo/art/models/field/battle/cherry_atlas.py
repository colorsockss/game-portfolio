"""기존 벚나무의 밑동과 새 가지, 꽃차례 세 묶음을 2K 세 장에 합친다."""
import math
from random import Random

import numpy as np
from PIL import Image


def pack(color, height, ao, rough, strength):
    dy, dx = np.gradient(height)
    n = np.stack((-strength*dx, strength*dy, np.ones_like(dx)), axis=-1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    channels = (color, 127.5*(1+n), np.stack((ao, rough, np.zeros_like(ao)), axis=-1))
    return [Image.fromarray(np.clip(t, 0, 255).astype('uint8')) for t in channels]


def bark():
    # 껍질의 세로 균열을 가로지르는 짧은 가로 피목.
    rng = np.random.default_rng(4095)
    def layer(w,h):
        noise = Image.fromarray(rng.standard_normal((h,w)).astype('f'))
        return np.asarray(noise.resize((512,512), Image.Resampling.BICUBIC))
    x = np.arange(512)[None,:]/512.
    phase = 17.*x+.19*layer(12,5)+.074*layer(43,19)
    crack = np.exp(-13.*(1+np.cos(phase*math.tau)))
    grain = layer(96,14)*4.+layer(512,310)*1.6
    pore = np.clip(1.9*(layer(18,212)-1.17),0,1)
    tone = .87+.092*layer(9,6)-.22*crack+.45*pore+.015*grain
    color = np.maximum(0.,tone[...,None]*[99,65,57])
    return pack(np.concatenate((color,np.full((*tone.shape,1),255.)),axis=-1),tone,218.-72.*crack,190.+27.*pore,1.18)


def spray(seed, tone):
    """짧은 꽃자루에 겹꽃을 둥근 송이로 뭉치고 작은 잎과 꽃봉오리를 끼운다."""
    rng = Random(seed)
    rand = rng.uniform
    y,x = np.mgrid[0:512,0:512].astype('f')/511
    y = 1.-y
    rgba = np.empty((512,512,4),'f')
    rgba[:] = (*tone,0)
    height = np.zeros_like(x)
    rough = np.full_like(x,179.)
    ao = np.full_like(x,244.)

    def mark(mask, color, relief, dull=177., light=238.):
        rgba[mask,:3] = color[mask] if isinstance(color,np.ndarray) else color
        rgba[mask,3] = 255.
        height[mask] = np.broadcast_to(relief,x.shape)[mask]
        rough[mask] = dull
        ao[mask] = np.broadcast_to(light,x.shape)[mask]

    def line(a,b,width,color):
        (u,v),(w,t) = a,b
        p,q = w-u,t-v
        f = np.clip(((x-u)*p+(y-v)*q)/max(.000001,p*p+q*q),0.,1.)
        sq = ((x-u-f*p)**2+(y-v-f*q)**2)/width**2
        mark(sq < 1., color, .6-.23*sq,186.)

    def leaf(a,angle,size):
        u,v = a
        c,s = math.cos(angle),math.sin(angle)
        dx,dy = (x-u)/size,(y-v)/size
        f = dx*c+dy*s
        g = dx*s-dy*c+.061*np.sin(f*math.pi)
        w = (.197+.009*np.sin(f*82))*np.maximum(0.,np.sin(math.pi*np.clip(f,0.,1.)))**.79
        vein = np.exp(-abs(g)*99)
        tint = rng.choice(([98,83,38],[111,51,42],[142,72,51],[74,77,38]))
        mark(abs(g)<w,(.9+.46*vein+.13*f)[...,None]*tint,.5+.94*(w-abs(g))-.22*vein,147.)

    buds = []
    # 아래쪽은 메시 잔가지에 바로 닿는다. 꽃은 짧은 꽃자루마다 공처럼 뭉쳐 피어, 멀리서도 깃털이 아니라 둥근 송이로 읽힌다.
    lean = rand(-.05,.05)
    line((.5,.006),(.5+lean,.62),.010,(106,54,44))
    knots = [(.5+lean*.4+rand(-.04,.04),.20,.105),(.29+rand(-.03,.03),.34,.118),(.70+rand(-.03,.03),.37,.122),(.47+lean,.49,.125),
             (.24+rand(-.03,.03),.61,.112),(.74+rand(-.03,.03),.66,.115),(.49+lean,.74,.118),(.42+rand(-.07,.07),.89,.09)]
    for u,v,r in knots:
        line((.5+lean*v,max(.02,v-.2)),(u,v),.006,(139,72,54))
        for side in (-1,1):
            if rand(0.,1.) < .55:
                leaf((u,v),math.pi/2.-side*rand(1.2,2.2),r*rand(1.05,1.3))
    for u,v,r in knots:
        # 뒤와 아래의 꽃부터 그려 앞과 위의 밝은 꽃이 덮게 한다.
        ball = [(rand(0.,1.)**.5*r,rand(0.,math.tau)) for _ in range(17)]
        ball = sorted(((d*math.cos(a),d*math.sin(a)) for d,a in ball), key=lambda q: q[1]-1.4*math.hypot(*q))
        buds += [(u+a,v+b,r*rand(.40,.54),min(1.,max(0.,.42+.62*b/r+.30*(1.-math.hypot(a,b)/r)))) for a,b in ball]
        if rand(0.,1.) < .7:
            buds.append((u+r*rand(-.9,.9),v-r*rand(.85,1.05),rand(.022,.032),1.))
    deep = np.array(tone)*[.62,.40,.50]
    for u,v,r,shade in buds:
        # 송이의 윗면은 볕을 받아 희고 아랫면은 겹친 꽃잎 사이로 짙은 분홍이 비친다.
        dye = deep+(np.array(tone)*1.04-deep)*shade
        dx,dy = (x-u)/r,(y-v)/r
        angle = rand(0.,math.tau)
        radius = np.hypot(dx,dy*rand(1.,1.38))
        if r < .033:
            mark(radius<1.,(1.12-.32*radius)[...,None]*[204,77,109],1.4-.32*radius)
            continue
        a = 5*(np.arctan2(dy,dx)+angle)
        petal = np.cos(a)
        lobe = (.83+.18*petal-.097*np.exp(-22.*(1.-petal))+.057*np.cos(2.*a))
        throat = np.clip((.46-radius)*2.4,0.,1.)
        fiber = np.cos(5.*a+1.51*radius)*.027
        curvature = .66*radius+.19*petal+.12*np.cos(2.*a)+fiber
        tint = (.93+.068*curvature+fiber+rand(-.05,.07))[...,None]*dye
        rgb = tint+(np.array([206,92,122])*(.6+.4*shade)-tint)*throat[...,None]
        mark((radius<lobe)&((petal>-.88)|(radius<.4)),rgb,1.62+curvature,169.,243.-48.*throat)
        # 노란 수술 끝.
        for k in range(8):
            d=angle+.7854*k
            a=u+.304*r*math.cos(d)
            b=v+.304*r*math.sin(d)
            mark((x-a)**2+(y-b)**2<(.046*r)**2,(255,195,78),2.1,142.)
    return pack(rgba,height,ao,rough,1.13)


def atlas(base, normal, orm):
    maps = [Image.new(mode,(2048,2048)) for mode in ('RGBA','RGB','RGB')]
    for dst,src in zip(maps,(base,normal,orm)):
        dst.paste(src.resize((1536,2048), Image.Resampling.LANCZOS))
    tiles = (bark(), spray(13,[255,218,218]), spray(29,[251,170,188]), spray(40,[254,233,230]))
    for i,tile in enumerate(tiles):
        for dst,src in zip(maps,tile):
            dst.paste(src,(1536,i*512))
    return maps

