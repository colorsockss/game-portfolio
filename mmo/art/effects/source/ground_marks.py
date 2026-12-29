# 스킬이 땅에 남기는 자국을 스킬마다 다른 그림으로 굽는다. 512 px, 가운데가 맞은 자리다.
#   rupture  강타: 칼(+X)을 따라 길게 갈라져 들린 흙의 판
#   crater   운석: 움푹 파인 둘레와 식은 바위 껍질
#   roots    덩굴 올가미: 굵기가 다른 뿌리
# R 벌어진 틈(뿌리는 몸통이 덮는 정도), GB 겉면의 기울기(0.5가 평평), A 자국이 덮는 정도
#
#   python3 mmo/art/effects/source/ground_marks.py [출력 폴더]   (numpy, Pillow)
import os
import sys

import numpy as np
from PIL import Image

SIZE, FINE = 512, 1024
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
Y, X = np.mgrid[0:FINE, 0:FINE].astype(np.float32) / FINE * 2 - 1
R = np.hypot(X, Y)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(rng, cells, octaves=4):
    """가장자리가 이어지지 않아도 되는 값 잡음. 0~1."""
    out, gain, total = np.zeros((FINE, FINE), np.float32), 1., 0.
    for _ in range(octaves):
        grid = Image.fromarray(rng.random((cells + 3, cells + 3), np.float32))
        out += gain * np.asarray(grid.resize((FINE, FINE), Image.BICUBIC))
        total, gain, cells = total + gain, gain * .5, cells * 2
    return np.clip(out / total, 0, 1)


def cells(points, x, y):
    """가장 가까운 점의 번호와 이웃 조각과의 경계까지의 거리(경계에서 0)."""
    far = np.stack([np.hypot(x - px, y - py) for px, py in points])
    which = far.argmin(0)
    near = np.take_along_axis(far, which[None], 0)[0]
    at = np.array(points, np.float32)
    edge = np.full(x.shape, 9., np.float32)
    for i, (px, py) in enumerate(points):
        apart = np.hypot(at[which, 0] - px, at[which, 1] - py)
        edge = np.where(which == i, edge, np.minimum(edge, (far[i] ** 2 - near ** 2) / np.maximum(2 * apart, 1e-4)))
    return which, edge


def save(name, gap, height, cover, strength):
    gy, gx = np.gradient(height, 2. / FINE)
    slope = [np.clip(.5 - g * strength, 0, 1) for g in (gx, gy)]
    picture = np.stack([np.clip(gap, 0, 1), *slope, np.clip(cover, 0, 1)], -1)
    image = Image.fromarray((picture * 255 + .5).astype(np.uint8), "RGBA")
    # 덮지 않는 곳의 색이 줄이면서 섞이지 않게 채널마다 따로 줄인다.
    Image.merge("RGBA", [c.resize((SIZE, SIZE), Image.LANCZOS) for c in image.split()]).save(f"{OUT}/{name}.png", optimize=True)


def rupture():
    rng = np.random.default_rng(102)
    warp, fine = noise(rng, 5), noise(rng, 24)
    x, y = X + (warp - .5) * .22, Y + (noise(rng, 5) - .5) * .22
    # 칼을 따라 길고, 가까울수록 잘게 부서진다.
    points = [(np.sign(t) * abs(t) ** 1.25 * .95, s * (.10 + .55 * (1 - abs(t)))) for t, s in zip(rng.uniform(-1, 1, 74), rng.normal(0, .62, 74))]
    which, edge = cells(points, x * 1.02, y)
    at = np.array(points, np.float32)
    away = np.hypot(at[:, 0] * .8, at[:, 1] * 1.5)
    lift = np.clip(1.05 - away, 0, 1) * rng.uniform(.45, 1., len(points))
    # 칼이 지나간 줄에서 바깥으로 들리며 기운다.
    tilt = lift * np.sign(at[:, 1] + 1e-3) * rng.uniform(.5, 1.3, len(points))
    lean = lift * rng.uniform(-.6, .6, len(points))
    height = lift[which] * .12 - tilt[which] * (y - at[which, 1]) * .55 + lean[which] * (x - at[which, 0]) * .45
    height += (fine - .5) * .035 + (noise(rng, 60, 2) - .5) * .012
    wide = .006 + .026 * lift[which] * (.4 + 1.2 * warp)
    # 가운데를 가로지르는 큰 틈.
    seam = np.abs(y + .10 * np.sin(x * 5.1) + .05 * np.sin(x * 13.)) - .070 * np.clip(1 - np.abs(x) * 1.12, 0, 1) * (.35 + 1.1 * warp)
    gap = np.maximum(1 - smooth(wide * .35, wide, edge), 1 - smooth(0., .018, seam))
    rim = np.hypot(X * .92, Y * 1.45) + (warp - .5) * .60 + (fine - .5) * .45
    save("rupture", gap * (1 - smooth(.70, .92, rim)), height, 1 - smooth(.62, .88, rim), .30)


def crater():
    rng = np.random.default_rng(202)
    warp, fine = noise(rng, 6), noise(rng, 26)
    r = R + (warp - .5) * .16
    count = 118
    turn, far = rng.uniform(0, np.pi * 2, count), np.sqrt(rng.uniform(.0, .62, count))
    points = np.stack([np.cos(turn) * far, np.sin(turn) * far], -1).astype(np.float32)
    which, edge = cells(points, X + (warp - .5) * .10, Y + (noise(rng, 7) - .5) * .10)
    # 껍질은 가운데가 부푼 베개 모양이고 파인 둘레가 솟는다.
    pillow = np.sqrt(np.clip(edge / .05, 0, 1)) * .045
    bowl = .20 * np.exp(-((r - .74) / .085) ** 2) - .16 * (1 - smooth(.10, .72, r))
    # 둘레 밖으로 튄 흙의 살.
    angle = np.arctan2(Y, X) / (np.pi * 2)
    ray = np.zeros_like(R)
    for teeth, gain in ((23, .45), (61, .35), (139, .20)):
        comb = np.asarray(Image.fromarray(rng.random((1, teeth), np.float32)).resize((4096, 1), Image.BICUBIC))[0]
        ray += gain * comb[((angle + .5 + (warp - .5) * .02) * 4095).astype(int) % 4096]
    ray = np.clip(ray * 1.7 - .35, 0, 1)
    height = bowl + pillow * (1 - smooth(.58, .72, r)) + (fine - .5) * .035 + ray * .05 * smooth(.74, .84, r)
    molten = (1 - smooth(.004, .020 - .010 * np.clip(r, 0, 1), edge)) * (1 - smooth(.52, .70, r + (fine - .5) * .16))
    save("crater", molten, height, 1 - smooth(.72 + .20 * ray, .82 + .22 * ray, r + (fine - .5) * .20), .20)


def roots():
    rng = np.random.default_rng(302)
    height, cover = np.zeros((FINE, FINE), np.float32), np.zeros((FINE, FINE), np.float32)

    def grow(x, y, angle, width, length, bend, depth):
        nonlocal height, cover
        gone, swing = 0., rng.uniform(0, 6.28)
        while gone < length and width > .0028:
            step = max(width * .10, .0025)
            angle += (bend + 2.6 * np.sin(gone * 11. + swing) + rng.normal(0, 5.)) * step
            x, y, gone = x + np.cos(angle) * step, y + np.sin(angle) * step, gone + step
            size = width * (1. - gone / length) ** .75
            if max(abs(x), abs(y)) + size > .97 or size < .0022:
                return
            a, b = [int((v - size * 1.3 + 1) * FINE / 2) for v in (x, y)], [int((v + size * 1.3 + 1) * FINE / 2) + 2 for v in (x, y)]
            view = np.s_[a[1]:b[1], a[0]:b[0]]
            d = np.hypot(X[view] - x, Y[view] - y) / size
            height[view] = np.maximum(height[view], np.sqrt(np.clip(1 - d * d, 0, 1)) * size)
            cover[view] = np.maximum(cover[view], 1 - smooth(.86, 1.12, d))
            if depth < 2 and rng.random() < step * (5.5 if depth == 0 else 4.):
                side = rng.choice((-1, 1))
                grow(x, y, angle + side * rng.uniform(.5, 1.), size * rng.uniform(.42, .66), (length - gone) * rng.uniform(.45, .85), -side * rng.uniform(.4, 2.), depth + 1)

    # 굵은 뿌리 일곱이 제멋대로 뻗는다. 고르게 두면 바큇살로 보인다.
    for turn, width, length in ((.2, .056, 1.05), (.75, .026, .55), (1.15, .040, .80), (1.9, .050, 1.0), (2.5, .024, .5), (2.95, .034, .72), (3.6, .054, 1.05), (4.2, .028, .62), (4.75, .044, .95), (5.5, .036, .82)):
        grow(np.cos(turn) * .03, np.sin(turn) * .03, turn, width, length, rng.uniform(-1.6, 1.6), 0)
    bark = noise(rng, 70, 2)
    save("roots", cover, height * 1.2 + (bark - .5) * .010 * cover, cover, .16)


if __name__ == "__main__":
    for picture in (rupture, crater, roots):
        picture()
