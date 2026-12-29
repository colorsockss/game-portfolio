# 마법과 바람이 남기는 자락의 플립북을 굽는다. 8×8칸, 칸마다 256 px, sRGB. R 겹쳐 접힌 빛나는 실, G 빛을 받은 자락의 밝기, B 가림(알파), A는 1이다.
# 물에 풀린 먹처럼, 가늘게 뿌린 점들을 소용돌이치는 흐름에 실어 보낸다. 점이 모여 접힌 자리가 실이 되고 넓게 퍼진 자리는 얇은 막이 된다.
# 칸마다 자락이 판을 가득 채우게 맞춰 담으므로, 퍼지는 크기는 재질이 판의 크기로 정한다.
#
#   python3 mmo/art/effects/source/ink.py [출력 폴더]   (numpy, Pillow. 1분쯤 걸린다)
import os
import sys

import numpy as np
from PIL import Image

CELLS, SIZE, FRAMES = 8, 256, 64
COUNT = 600_000
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rng = np.random.default_rng(29)


def swirl(cells, seed):
    """이어지는 격자의 흐름 함수를 미분한 소용돌이. 퍼지거나 모이는 곳이 없어 자락이 끊기지 않고 접힌다."""
    n = 256
    grid = np.random.default_rng(seed).normal(size=(cells, cells))
    wave = np.fft.fft2(grid)
    full = np.zeros((n, n), complex)
    half = cells // 2
    for j in range(-half, half):
        for i in range(-half, half):
            full[j % n, i % n] = wave[j % cells, i % cells]
    page = np.fft.ifft2(full).real
    dy, dx = (np.roll(page, -1, 0) - np.roll(page, 1, 0)), (np.roll(page, -1, 1) - np.roll(page, 1, 1))
    flow = np.stack([dy, -dx], -1)
    return (flow / np.sqrt((flow ** 2).sum(-1)).mean()).astype(np.float32)


def read(field, at):
    x = at * 256
    lo = np.floor(x).astype(np.int32)
    f = (x - lo).astype(np.float32)
    a, b = lo[:, 0] % 256, lo[:, 1] % 256
    a1, b1 = (a + 1) % 256, (b + 1) % 256
    return (field[b, a] * ((1 - f[:, :1]) * (1 - f[:, 1:])) + field[b, a1] * (f[:, :1] * (1 - f[:, 1:]))
            + field[b1, a] * ((1 - f[:, :1]) * f[:, 1:]) + field[b1, a1] * (f[:, :1] * f[:, 1:]))


# 가운데를 지나는 부드러운 획 열넷. 가장자리가 흐려야 지도처럼 잘린 조각이 아니라 연기로 보인다.
blob = rng.integers(0, 14, COUNT)
place, way = rng.normal(size=(14, 2)) * .13, rng.random(14) * np.pi
length, width = rng.uniform(.06, .15, 14), rng.uniform(.005, .034, 14)
along, side = rng.normal(size=COUNT) * length[blob], rng.normal(size=COUNT) * width[blob]
bow = 5 * rng.normal(size=14)[blob] * along ** 2
c, n = np.cos(way)[blob], np.sin(way)[blob]
at = (place[blob] + np.stack([c * along - n * (side + bow), n * along + c * (side + bow)], -1)).astype(np.float32)
fields = [(swirl(6, 3), .30, .3), (swirl(10, 5), .36, .6), (swirl(18, 7), .20, 1.2), (swirl(36, 9), .06, 3.)]


def blur(page, radius):
    k = np.arange(-int(radius * 3) - 1, int(radius * 3) + 2)
    w = np.exp(-(k / radius) ** 2 / 2)
    w /= w.sum()
    for axis in (0, 1):
        page = np.apply_along_axis(lambda v: np.convolve(v, w, "same"), axis, page)
    return page


sheet = np.zeros((CELLS * SIZE, CELLS * SIZE, 3), np.float32)
time, scale = 0., 0.
for n in range(FRAMES):
    goal = 1.0 * (1 - (1 - (n + 1) / FRAMES) ** 1.9)
    while time < goal - 1e-6:
        step = min(.02, goal - time)
        move = at * 1.25 * np.exp(-3. * time)
        for field, power, drift in fields:
            move = move + read(field, at + .5 + np.array([.05, .03]) * drift * time) * power * (.35 + .65 * np.exp(-1.2 * time))
        at += (move * step * .62).astype(np.float32)
        # 퍼지면서 옅어진다.
        at += rng.normal(size=at.shape).astype(np.float32) * .0032 * np.sqrt(step / .02)
        time += step
    middle = np.median(at, 0)
    far = np.quantile(np.abs(at - middle).max(1), .985)
    scale = far if scale == 0 else max(scale, far)
    x = ((at - middle) / scale * .94 * .5 + .5) * SIZE
    page = np.histogram2d(x[:, 1], x[:, 0], bins=SIZE, range=((0, SIZE), (0, SIZE)))[0]
    # 칸을 채운 넓이로 나눠 퍼질수록 옅어지는 정도만 남긴다.
    page = page / COUNT * SIZE * SIZE * .19
    fine, soft = blur(page, .8), blur(page, 2.4)
    veil = 1 - np.exp(-.62 * soft - .5 * fine)
    slope = blur(soft, 2.)
    dy, dx = np.gradient(slope)
    light = np.clip(.52 - 1.9 * (dx * .5 + dy * .85) / (slope + .25), .06, 1)
    row, column = divmod(n, CELLS)
    cell = sheet[row * SIZE:(row + 1) * SIZE, column * SIZE:(column + 1) * SIZE]
    cell[..., 0], cell[..., 1], cell[..., 2] = np.clip(fine - .72 * soft, 0, None) + .08 * fine, light * np.minimum(veil * 4, 1), veil
sheet[..., 0] /= np.percentile(sheet[..., 0][sheet[..., 0] > .02], 98.5)
axis = np.abs((np.arange(SIZE) + .5) / SIZE * 2 - 1)
fade = np.clip((1 - axis) / .12, 0, 1)
sheet *= np.tile(np.minimum(fade[:, None], fade[None, :]), (CELLS, CELLS))[..., None]
# 게임은 이 그림을 sRGB로 읽는다.
sheet = np.clip(sheet, 0, 1)
sheet = np.where(sheet <= .0031308, sheet * 12.92, 1.055 * np.maximum(sheet, 1e-6) ** (1 / 2.4) - .055)
Image.fromarray((sheet * 255 + .5).astype(np.uint8)).save(os.path.join(OUT, "fluid_ink.png"), optimize=True)
print("[ink]", [round(float(sheet[..., k].mean()), 3) for k in range(3)])
