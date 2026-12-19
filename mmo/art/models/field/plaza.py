"""마을 광장의 석재 상감. 기울기 XY와 석재 명도, 황동 마스크를 한 장에 굽는다."""
from pathlib import Path
import sys

import numpy as np
from PIL import Image


def smooth(lo, hi, data):
    t = np.clip((data - lo) / (hi - lo), 0., 1.)
    return t * t * (3. - 2. * t)


def pave():
    # 12 m 정사각, 완성 지름 11.7 m. 한 방향은 지도 x, 다른 방향은 z다.
    pixels = 2048
    rng = np.random.default_rng(61409)

    def noise(count):
        lattice = rng.normal(0., 1., (count, count)).astype('f')
        return np.asarray(Image.fromarray(lattice).resize((pixels, pixels), Image.Resampling.BICUBIC))

    grit, wear, cloud = noise(911), noise(87), noise(26)
    axis = (np.arange(pixels, dtype='f') + .5 - pixels*.5) * (12./pixels)
    x, y = np.meshgrid(axis, axis)
    x += .0087*wear + .0038*grit + .0046*noise(326)
    y += .0078*noise(62) - .0036*grit + .0042*noise(271)
    radius = np.hypot(x, y)
    heading = np.arctan2(y, x)
    face = .435 + .046*cloud + .019*grit
    gold = np.zeros_like(x)
    relief = np.zeros_like(x)
    # 석재의 절단선 양옆에 가는 면취와 줄눈을 남긴다.
    def inset(dist, value, brass=False, depth=.012, joint=.009):
        band = smooth(.006, -.004, dist)
        cut = 1. - smooth(joint*.26, joint+.007, np.abs(dist))
        fill = smooth(-.024, -.003, -dist)
        face[:] += band * (value-face)
        face[:] *= 1. - .71*cut
        gold[:] += fill*(float(brass)-gold)
        relief[:] += band*(depth-relief)
        relief[:] -= cut*.007

    def rim(center, width, value, brass=False):
        inset(np.abs(radius-center)-width*.5, value, brass, .017 if brass else .012)

    def wedges(count, shift=0.):
        # 접어 맞춘 부채꼴 좌표는 맞은편의 돌과 이음 방향을 공유한다.
        turn = np.pi*2/count
        phi = np.abs((heading+turn*(.5+shift)) % turn-turn*.5)
        return np.cos(phi)*radius, np.sin(phi)*radius

    def blocks(middle, width, count, value):
        turn = heading * (count/(np.pi*2))
        tint = (np.sin(np.floor(turn)*73.82) + np.cos(np.floor(turn)*17.79))*.037
        edge = np.abs((turn % 1.)-.5) * (middle*2*np.pi/count)
        inset(np.maximum(np.abs(radius-middle)-width*.5, edge-np.pi*middle/count+.006), value+tint)

    # 바깥 테두리의 경계석과 두 가닥으로 엮은 리본, 짧은 쐐기돌.
    blocks(5.605,.48,72,.615)
    rim(5.793,.05,.8,True)
    rim(5.548,.135,.306)
    rim(5.392,.065,.76,True)
    blocks(5.062,.578,48,.295)
    swing = .144*np.sin(heading*24.)
    for side in (-1., 1.):
        d = np.abs(radius-5.062+side*swing)
        inset(d-.051,.75,brass=side==1.,joint=.006)
    inset(np.abs(radius-5.062)+.18*np.abs(np.cos(24.*heading))-.066,.64,True)
    rim(4.759,.075,.766,True)
    blocks(4.535,.355,64,.741)
    u,v = wedges(64,.5)
    inset(np.abs(u-4.535)+.82*v-.135,.299)
    rim(4.312,.059,.67,True)

    # 여덟 개의 뾰족 아치가 맞물린 장미창, 그 사이를 채운 암색 판석.
    blocks(2.205,4.13,32,.356)
    u,v = wedges(8)
    arch = np.hypot(u-2.26, v+1.56)-2.31
    def panel(d, value, brass=False):
        inset(np.maximum.reduce([d, radius-4.25, .61-u]), value, brass)
    panel(arch-.185,.695)
    panel(arch-.105,.302)
    panel(arch-.073,.723,True)
    panel(arch-.008,.58)
    panel(arch+.081,.284)
    panel(np.abs(arch+.125)-.024,.698)
    # 잎과 중심 맥, 단부의 고리. 넓은 색면은 정면에서 멀리 보일 때도 남는다.
    stem = np.clip((u-1.14)/2.55,0.,1.)
    leaf = v-.423*np.maximum(0., np.sin(np.pi*stem))**1.4
    panel(np.maximum(leaf, np.abs(u-2.415)-1.274),.635)
    panel(np.maximum(leaf+.093, np.abs(u-2.39)-1.045),.43)
    panel(np.maximum(v-.023, np.abs(u-2.28)-1.19),.715,True)
    for location,offset,r in ((2.425,.558,.195),(3.648,0.,.098)):
        detail = np.hypot(u-location,v-offset)
        inset(detail-r,.756,True)
        inset(detail-r*.65,.327)
    u,v = wedges(8,.5)
    stone = np.abs(u-3.647)+v*1.21
    inset(stone-.535,.737)
    inset(stone-.424,.242)
    inset(stone-.318,.713,True)
    inset(stone-.213,.493)
    # 중앙에는 도드라지지 않는 청회색 통돌과 마모된 황동 장미만 남긴다.
    blocks(1.23,.41,32,.753)
    rim(1.446,.062,.712,True)
    rim(1.215,.167,.332)
    rim(1.01,.09,.75,True)
    inset(radius-.947,.405+.027*wear)
    u,v = wedges(8)
    petal = np.abs(u-.517)+1.962*v
    inset(petal-.375,.656)
    inset(petal-.241,.31)
    inset(petal-.118,.722,True)
    inset(radius-.202,.763,True)
    inset(radius-.127,.264)

    # 우물과 상점 쪽에서 석재의 바탕과 황동을 함께 닳게 한다. 물이 고이는 이음매 주변은 침식 폭이 넓다.
    fine = noise(254)
    grain = noise(56)
    old = noise(9)
    concourse = np.exp(-((x-.96*y-.68*old)/2.54)**2)
    channel = smooth(.639, 1.44, .61*old+.63*grain+.254*fine+.055*grit+.49*concourse)
    cut = smooth(.43,.19,face)
    missing = smooth(.51,1.04,.56*grain+.47*wear+.17*fine+.22*cut+.23*concourse)
    # 같은 균열에서 큰 금과 두세 갈래의 잔금을 만든다.
    fault = noise(5) + .14*noise(27) + .051*noise(89) + .022*fine + .009*grit
    seam = 1. - smooth(.008,.041,np.abs(fault))
    spur = (1. - smooth(.006,.026,np.abs(fault-.43*old+.12*wear))) * (1.-smooth(.12,.38,np.abs(fault)))
    broken = np.maximum(seam,spur)*smooth(-.08,.432,cloud+.4*grain+.42*old)
    chips = smooth(1.25,2.57,grit*.59+wear*.6+cloud*.31+.36*cut)
    vein = 1. - smooth(.005,.054,np.abs(.71*cloud+.21*wear+.036*grit))
    face += .041*cloud+.036*wear+.028*grit+.035*vein+.04*fine+.028*old
    face *= 1.-.27*chips-.13*missing-.061*channel
    face += (.357 + .05*grit - face)*channel*.63
    face *= 1.-.73*broken
    gold *= np.clip(.923-.9*chips+.09*wear+.061*grit-.96*missing-.68*channel-.813*broken,.0,1.)
    height = relief+.0018*wear+.00124*grit+.0019*fine-.016*chips-.011*missing-.018*broken
    dy,dx = np.gradient(height,12./pixels)
    packed = np.stack((.5-.29*dx,.5-.29*dy,face,gold),2)
    assert np.isfinite(packed).all()
    return np.clip(255.*packed+.5,0.,255.).astype('uint8')


if __name__ == "__main__":
    target = Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[2]/'ground/plaza.png'
    data = pave()
    # 알파는 금속도이므로 투명도 가중 없이 채널마다 축소한다.
    layers = [Image.fromarray(channel).resize((1024,1024),Image.Resampling.LANCZOS) for channel in data.transpose(2,0,1)]
    tmp = target.with_suffix('.tmp.png')
    Image.merge('RGBA',layers).save(tmp)
    tmp.replace(target)

