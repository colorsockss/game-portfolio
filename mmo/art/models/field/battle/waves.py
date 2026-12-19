"""수면의 기울기, 굴절광, 포말을 같은 주기 경계에서 구워 하나의 선형 텍스처에 담는다."""
from pathlib import Path
import sys

import numpy as np
from PIL import Image


def bake(directory):
    size = 512
    n = size * 2
    rng = np.random.default_rng(7135)
    fx, fy = np.meshgrid(np.fft.rfftfreq(n)*n, np.fft.fftfreq(n)*n)

    def swell(cycles, angle, stretch):
        # 방향을 중심으로 파장이 조금씩 다른 성분을 남긴다. 반대편 픽셀에 연속인 주기 함수다.
        c, s = np.cos(angle), np.sin(angle)
        radius = np.hypot(c*fx + s*fy, (c*fy - s*fx)*stretch)
        envelope = np.exp(-.5*((radius-cycles)/(.39*cycles))**2)
        spectrum = np.fft.rfft2(rng.normal(size=(n,n)))
        h = np.fft.irfft2(spectrum*envelope)
        return (h-h.mean())/h.std()

    def slope(height):
        return [(np.roll(height,-1,axis) - np.roll(height,1,axis))*.5 for axis in (1,0)]

    major = swell(12., .21, 2.4)
    cross = swell(19., -1.04, 1.42)
    minor = swell(46., .67, 1.81)
    bed = major + cross*.53
    sx, sy = slope(bed + minor*.14)
    # 미세파의 방향은 보존하고, 두 축의 공통 축척으로 기울기를 압축한다.
    scale = .21/np.hypot(sx.std(), sy.std())

    # 굴절된 빛이 바닥에 모이는 밀도를 누적한다. 타일 밖의 빛은 반대편에 분배한다.
    dx, dy = slope(bed)
    y, x = np.indices((n,n))
    tx, ty = (x-118.*dx)*.5, (y-118.*dy)*.5
    ix, iy = np.floor(tx).astype(int), np.floor(ty).astype(int)
    density = np.zeros((size,size))
    for ox in (0,1):
        for oy in (0,1):
            w = (1.-np.abs(tx-ix-ox))*(1.-np.abs(ty-iy-oy))
            np.add.at(density, ((iy+oy)%size, (ix+ox)%size), w*.25)
    k = np.fft.rfftfreq(size)**2 + np.fft.fftfreq(size)[:, None]**2
    focused = np.fft.irfft2(np.fft.rfft2(density)*np.exp(-16.*k))
    light = np.clip((focused-.5)*.29,0.,1.)
    # 큰 구멍 사이를 작은 물방울이 연결한다. 물결을 따라 물거품이 잘게 끊기도록 한다.
    beads = swell(83., 1.18, 1.1)
    filaments = np.abs(.76*cross + .43*minor + beads*.24)
    foam = np.clip(1.-filaments*1.82,0.,1.)*.71 + .34*np.clip(.47+.51*beads,0.,1.)

    def half(field):
        return field.reshape(size,2,size,2).mean(axis=(1,3))

    channels = np.stack((.5 + scale*half(sx), .5 + scale*half(sy), light, half(foam)),axis=-1)
    if not np.all(np.isfinite(channels)) or min(channels.std(axis=(0,1))) < .07:
        raise RuntimeError("Invalid water channels")
    directory.mkdir(parents=True, exist_ok=True)
    path = directory / "T_SurfaceWaves.png"
    tmp = path.with_suffix(".tmp")
    Image.fromarray(np.rint(np.clip(channels,0.,1.)*255).astype("uint8")).save(tmp, format="PNG")
    tmp.replace(path)


if __name__ == "__main__":
    bake(Path(sys.argv[1]))
