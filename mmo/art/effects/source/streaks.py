# 이펙트의 결을 한 장에 굽는다. 512 px, 상하좌우로 이어진다. R 가는 빛 올, G 붓으로 쓸린 굵은 결, B 말려 풀리는 연기. A는 1이다.
# 가로(U)가 쓸리는 쪽이다. 셰이더가 극좌표로 읽으면 방사형 파편이 되고, 초승달을 따라 읽으면 칼이 끈 결이 된다.
#
#   python3 mmo/art/effects/source/streaks.py [출력 폴더]
import os
import sys

import numpy as np
from PIL import Image

N = 512
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rng = np.random.default_rng(41)
V, U = np.mgrid[0:N, 0:N].astype(np.float32)


def noise(cells, seed, squash=1):
    # 이어지는 값 노이즈. squash만큼 가로로 늘인다.
    grid = np.random.default_rng(seed).random((cells, max(1, cells // squash)))
    y, x = V / N * grid.shape[0], U / N * grid.shape[1]
    y0, x0 = y.astype(int), x.astype(int)
    fy, fx = y - y0, x - x0
    fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
    at = lambda j, i: grid[(y0 + j) % grid.shape[0], (x0 + i) % grid.shape[1]]
    return (at(0, 0) * (1 - fx) + at(0, 1) * fx) * (1 - fy) + (at(1, 0) * (1 - fx) + at(1, 1) * fx) * fy


def fractal(cells, seed, octaves=5, squash=1, ridged=False):
    total, weight = 0, 0
    for k in range(octaves):
        n = noise(cells << k, seed + k, squash)
        total = total + (1 - np.abs(2 * n - 1) if ridged else n) * .5 ** k
        weight += .5 ** k
    return total / weight


def strokes(count, length, width, power):
    # 양 끝이 가늘어지고 조금 휜 획. 겹치면 밝은 쪽이 남는다.
    page = np.zeros((N, N), np.float32)
    for _ in range(count):
        l, w = length[0] * (length[1] / length[0]) ** rng.random(), width[0] * (width[1] / width[0]) ** rng.random()
        u0, v0, bend, slope = rng.random() * N, rng.random() * N, rng.normal() * l / 70, rng.normal() * .012
        glow = rng.random() ** power
        us = np.arange(int(l))
        s = us / l
        mid = v0 + slope * us + bend * np.sin(np.pi * s)
        body = np.sin(np.pi * s ** .6) ** .8
        reach = int(np.ceil(w * 3)) + 1
        for d in range(-reach, reach + 1):
            rows = np.floor(mid).astype(int) + d
            far = (rows - mid) / (w * (.35 + .65 * body))
            np.maximum.at(page, (rows % N, (us + int(u0)) % N), (glow * body * np.exp(-far * far)).astype(np.float32))
    return page


def shift(page, du, dv):
    # 이어지는 자리로 밀어 읽는다.
    x, y = (U + du) % N, (V + dv) % N
    x0, y0 = x.astype(int) % N, y.astype(int) % N
    fx, fy = x - np.floor(x), y - np.floor(y)
    at = lambda j, i: page[(y0 + j) % N, (x0 + i) % N]
    return (at(0, 0) * (1 - fx) + at(0, 1) * fx) * (1 - fy) + (at(1, 0) * (1 - fx) + at(1, 1) * fx) * fy


def unit(x, low, high):
    x = np.clip((x - low) / (high - low), 0, 1)
    return x * x * (3 - 2 * x)


hair = np.maximum(strokes(560, (60, 420), (.55, 1.1), 1.6), .85 * strokes(150, (120, 500), (1.1, 2.2), 1.2))
hair = hair * (.35 + .65 * unit(fractal(6, 11, 3, 4), .3, .6))
brush = np.maximum(strokes(150, (120, 480), (3, 11), 1.1), .8 * strokes(260, (70, 300), (1.4, 4), 1.2))
brush = shift(brush, 0, 9 * (fractal(4, 21, 3) - .5)) * unit(fractal(16, 31, 4, 8), .22, .62)
warp = 62 * (fractal(3, 51, 4) - .5), 62 * (fractal(3, 61, 4) - .5)
wisp = shift(fractal(6, 71, 5, 1, True) ** 3.4, *warp) * unit(shift(fractal(5, 81, 4), *warp), .30, .62)
page = np.stack([hair, brush, wisp / np.percentile(wisp, 99.7)], -1)
# 셰이더에서 선형값으로 읽히게 sRGB로 적는다.
Image.fromarray((np.clip(page, 0, 1) ** (1 / 2.2) * 255 + .5).astype(np.uint8)).save(os.path.join(OUT, "streaks.png"), optimize=True)
print([round(float(page[..., k].mean()), 3) for k in range(3)])
