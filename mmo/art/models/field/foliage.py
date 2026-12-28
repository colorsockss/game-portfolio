"""공용 텍스처의 잎 여덟 칸과 풀·꽃 여덟 칸을 작은 잎이 촘촘한 가지로 다시 굽는다. build.py가 텍스처를 새로 구웠으면 그 뒤에 실행한다.

/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 --python mmo/art/models/field/foliage.py [-- 45 ..]

칸 번호를 주면 그 칸만 다시 굽고 나머지는 그대로 둔다.
"""
import math
import sys
from pathlib import Path

import bpy
import numpy as np

DEST = Path(__file__).resolve().parents[2] / "environment/textures"
TILE, CELL, FINE = 256, 240, 4
SIZE = CELL * FINE
Y, X = (np.mgrid[0:SIZE, 0:SIZE].astype("f") + .5) / SIZE
rng = np.random.default_rng(20261223)
# 칸 번호: 이름은 surfaces.py의 NAMES와 같다. 잎의 길이, 길이에 견준 너비, 색(sRGB, 그늘 → 볕).
LEAVES = {
    40: ("oak", .150, .56, ["3f4a22", "5f6e2c", "86893b"]),
    41: ("oval", .118, .56, ["34461f", "54702f", "80904a"]),
    42: ("needle", .098, .105, ["1f3328", "31503b", "4c6b48"]),
    43: ("maple", .138, .92, ["55260f", "8a4a1c", "ab7a2e"]),
    44: ("oval", .100, .66, ["2a4224", "456230", "67823c"]),
    45: ("fern", .095, .27, ["2c5230", "4c7438", "7d8f3a"]),
    46: ("maple", .122, .86, ["1e3322", "35512f", "586f3a"]),
    47: ("thorn", .080, .34, ["46331f", "6b5030", "7f6a42"]),
}


def srgb(code):
    return np.array(list(bytes.fromhex(code)), "f") / 255


class Page:
    """높이가 가장 큰 조각만 남기는 한 칸. slope는 조각마다 기운 정도라 잎마다 빛을 다르게 받는다."""

    def __init__(self):
        self.high = np.full((SIZE, SIZE), -9., "f")
        self.color = np.zeros((SIZE, SIZE, 3), "f")
        self.slope = np.zeros((SIZE, SIZE, 2), "f")
        self.gaps = []

    def put(self, window, mask, high, color, slope):
        mask = mask & (high > self.high[window])
        self.high[window][mask] = high[mask]
        self.color[window][mask] = color[mask]
        self.slope[window][mask] = slope[mask]

    def leaf(self, x, y, angle, length, width, tone, z, shape="oval"):
        # 잎이 비는 구멍과 칸의 둥근 테두리. 줄기와 바늘은 지난다.
        tip = x + length * .6 * math.cos(angle), y + length * .6 * math.sin(angle)
        if shape != "blade" and self.gaps and (((tip[0] - .5) / .47) ** 2 + ((tip[1] - .45) / .51) ** 2 > 1
                                               or any(math.hypot(tip[0] - a, (tip[1] - b) * 1.3) < r for a, b, r in self.gaps)):
            return
        reach = length * 1.05 + width
        lo = [max(0, int((c - reach) * SIZE)) for c in (y, x)]
        hi = [min(SIZE, int((c + reach) * SIZE) + 2) for c in (y, x)]
        if lo[0] >= hi[0] or lo[1] >= hi[1]:
            return
        w = np.s_[lo[0]:hi[0], lo[1]:hi[1]]
        a, b = X[w] - x, Y[w] - y
        c, s = math.cos(angle), math.sin(angle)
        u, v = (a * c + b * s) / length, (b * c - a * s) / width
        v = v + rng.normal(0, .16) * np.sin(np.clip(u, 0, 1) * 3.1)
        t = np.clip(u, 0, 1)
        arc = lambda bend, power: np.maximum(np.sin(math.pi * t ** bend), 0) ** power
        if shape == "oak":
            edge = arc(.80, .7) * (.80 + .22 * np.cos(t * 26))
        elif shape == "maple":
            # 세 갈래로 벌어진 잎: 가운데 잎과 양옆 잎의 합집합.
            side = np.abs(v)
            edge = np.maximum(.42 * arc(.9, .6),
                              np.where((t > .12) & (t < .66), .96 * (1 - np.abs(t - .40) / .27).clip(0, 1) ** .75, 0))
            edge = np.where(side < .1, np.maximum(edge, .12), edge)
        elif shape in ("needle", "blade"):
            edge = arc(.6, .5)
        else:
            edge = arc(.74, .85)
        mask = (u >= 0) & (u <= 1) & (np.abs(v) < edge)
        rib = np.exp(-np.abs(v) * 11)
        veins = .5 + .5 * np.cos((t - np.abs(v) * .22) * 34)
        shade = .80 + .26 * t - .13 * np.abs(v) + .20 * rib + (.0 if shape in ("needle", "blade") else .07) * veins
        fold, roll, dip = .55, rng.normal(0, .42), rng.normal(0, .30)
        across = roll - fold * np.sign(v) * (1 - rib)
        along = dip + .7 * (t - .45)
        slope = np.dstack((along * c - across * s, along * s + across * c))
        color = np.asarray(tone)[None, None] * shade[..., None]
        self.put(w, mask, (z + .10 * np.sin(math.pi * t) - .05 * np.abs(v)).astype("f"), color.astype("f"), slope.astype("f"))

    def blade(self, x, lean, height, width, tone, z, base=-.02):
        """밑동에서 솟아 끝이 휘는 풀잎."""
        t = (Y - base) / height
        center = x + lean * np.clip(t, 0, 1) ** 2.1
        half = width * (1 - np.clip(t, 0, 1) ** 1.8) + .0012
        v = (X - center) / half
        mask = (t >= 0) & (t <= 1) & (np.abs(v) < 1) & (np.abs(X - .5) < .475)
        across = rng.normal(0, .35) + .75 * v
        color = np.asarray(tone)[None, None] * (.55 + .62 * np.clip(t, 0, 1) + .12 * np.exp(-np.abs(v) * 6))[..., None]
        self.put(np.s_[:, :], mask, (z + .1 * t).astype("f"), color.astype("f"),
                 np.dstack((across, np.full_like(X, .35 * lean / height))).astype("f"))

    def finish(self, floor, keep):
        """높이의 가림을 색과 AO에 새기고 네 배로 그린 것을 줄인다. keep는 재질이 자르는 기준 .35를 덮인 비율로 바꾼다(.60이면 58%가 덮인 화소부터 보임). 빈 곳은 가까운 색으로 채워 밉의 테두리가 검어지지 않게 한다."""
        solid = self.high > -5
        depth = np.where(solid, self.high, floor)
        occ = np.ones_like(depth)
        for r in (3, 8, 18):
            blur = depth.copy()
            for axis in (0, 1):
                line = np.cumsum(np.pad(blur, [(r + 1, r) if k == axis else (0, 0) for k in (0, 1)], mode="edge"), axis=axis, dtype="d")
                n = blur.shape[axis]
                blur = ((np.take(line, range(2 * r + 1, n + 2 * r + 1), axis) - np.take(line, range(n), axis)) / (2 * r + 1)).astype("f")
            occ -= .42 * np.clip(blur - depth, 0, .6)
        occ = np.clip(occ, .30, 1)
        shrink = lambda a: a.reshape(CELL, FINE, CELL, FINE, -1).mean((1, 3))
        weight = shrink(solid.astype("f"))
        inner = lambda a: shrink(a * solid.reshape(SIZE, SIZE, *([1] * (a.ndim - 2)))) / np.maximum(weight, 1e-4)
        color, ao, slope = inner(self.color * (.30 + .70 * occ)[..., None]), inner(occ), inner(self.slope)
        normal = np.dstack((-slope[..., 0], -slope[..., 1], np.ones((CELL, CELL))))
        normal /= np.linalg.norm(normal, axis=2, keepdims=True)
        valid = weight[..., 0] > .15
        fill = color[valid].mean(0)
        for _ in range(12):
            for axis in (0, 1):
                for sign in (-1, 1):
                    copy = np.roll(valid, sign, axis) & ~valid
                    color[copy] = np.roll(color, sign, axis)[copy]
                    valid |= copy
        color[~valid] = fill
        return np.dstack((color, weight * keep)), normal * .5 + .5, np.dstack((ao, np.full_like(ao, .72), np.zeros_like(ao), np.zeros_like(ao)))


def tones(codes):
    a, b, c = map(srgb, codes)

    def pick(light):
        light = np.clip(light + rng.normal(0, .27), 0, 1)
        tone = a + (b - a) * light * 2 if light < .5 else b + (c - b) * (light * 2 - 1)
        return tone * rng.uniform(.88, 1.12) * (1 + rng.normal(0, .035, 3))
    return pick


def branch(kind, length, ratio, codes):
    page, pick = Page(), tones(codes)
    page.gaps = [(.5 + side * rng.uniform(.10, .36), (k + rng.uniform(.2, .8)) / 4.4, rng.uniform(.055, .088)) for side in (-1, 1) for k in range(4)]
    bark = srgb("3d2c1e")
    stem = lambda y: .5 + .018 * math.sin(y * 7)
    for k in range(26):
        y = k / 26 * .93 - .03
        page.leaf(stem(y), y, math.atan2(.05, stem(y + .05) - stem(y)), .06, .010 * (1.1 - y), bark, .5, "blade")
    for side in (-1, 1):
        for j in range(6):
            # 가지 사이로 하늘과 그늘이 비치게 벌린다. 게임에서는 한 칸이 70픽셀 안팎이라 빽빽하면 판때기로 보인다.
            y0 = .04 + (j + .25 * side) * .150 + rng.uniform(-.02, .02)
            rise = .30 + j * .11 + rng.uniform(-.10, .10)
            reach = (.44 - .030 * j) * rng.uniform(.74, 1.04)
            layer = rng.uniform(.2, 1.5)
            steps = 13
            for i in range(steps):
                s = i / steps
                x = stem(y0) + side * reach * s * math.cos(rise)
                y = y0 + reach * s * math.sin(rise) + .035 * s * s
                heading = rise + .12 * s
                angle = heading if side > 0 else math.pi - heading
                page.leaf(x, y, angle, reach / steps * 1.5, .0055 * (1.2 - s), bark * 1.15, layer, "blade")
                if s < .10:
                    continue
                if kind == "needle":
                    for _ in range(5):
                        turn = rng.choice((-1, 1)) * rng.uniform(.25, .95)
                        page.leaf(x + rng.normal(0, .006), y + rng.normal(0, .006), angle + turn, length * rng.uniform(.8, 1.35), length * ratio, pick(.2 + .6 * s), layer + rng.uniform(-.3, .5), "needle")
                    if i % 4 == 3:
                        # 옆으로 갈라지는 잔가지의 바늘잎.
                        turn = (1 if i % 8 == 3 else -1) * .85
                        for n in range(12):
                            q = n / 12 * .10
                            px, py = x + q * math.cos(angle + turn), y + q * math.sin(angle + turn)
                            page.leaf(px, py, angle + turn + rng.choice((-1, 1)) * rng.uniform(.3, .9), length * .9, length * ratio, pick(.3 + .5 * s), layer + rng.uniform(-.2, .5), "needle")
                    continue
                if i % 2:
                    continue
                shape = {"thorn": "oval"}.get(kind, kind)
                for turn in ((-.75, .75, .1) if kind != "thorn" else (-.8, .8)):
                    size = length * rng.uniform(.78, 1.18) * (1 - .22 * s)
                    page.leaf(x + rng.normal(0, .010), y + rng.normal(0, .010), angle + turn + rng.normal(0, .28), size, size * ratio * .5 * rng.uniform(.8, 1.15), pick(.22 + .55 * s + .12 * layer), layer + rng.uniform(-.2, .55), shape)
                    if kind != "thorn" and rng.random() < .30:
                        # 속을 채우는 그늘의 잎은 짙고 깊게 둔다.
                        page.leaf(x + rng.normal(0, .028), y + rng.normal(0, .028), rng.uniform(0, 6.28), size, size * ratio * .5, pick(.02) * .72, layer - rng.uniform(.6, 1.1), shape)
    for _ in range(5 if kind != "needle" else 16):
        size = length * rng.uniform(.8, 1.15)
        page.leaf(.5 + rng.normal(0, .035), .86 + rng.uniform(-.06, .05), 1.57 + rng.normal(0, .7), size, size * ratio * (.5 if kind != "needle" else 1), pick(.8), 1.4 + rng.random() * .5,
                  "needle" if kind == "needle" else "oval" if kind == "thorn" else kind)
    return page.finish(-1.6, .60)


def frond(codes):
    """고사리 잎줄기 하나. 밑이 넓고 끝으로 갈수록 좁아지며, 깃조각마다 작은 잎이 마주난다."""
    page, pick = Page(), tones(codes)
    stalk = srgb("5a4a2a")
    stem = lambda y: .5 + .02 * math.sin(y * 4.2)
    for k in range(30):
        y = k / 30 * .99 - .02
        page.leaf(stem(y), y, math.atan2(.05, stem(y + .05) - stem(y)), .05, .0085 * (1.15 - y), stalk, 2.4, "blade")
    pairs = 17
    for j in range(pairs):
        s = j / (pairs - 1)
        y0 = .10 + .855 * s ** .93
        reach = .455 * min(1., (s + .10) / .24) ** .55 * (1 - s) ** .72 + .022
        for side in (-1, 1):
            rise = .34 + .42 * s + rng.uniform(-.05, .05)
            size = reach * rng.uniform(.90, 1.05)
            steps = max(4, round(size / .021))
            layer = .4 + .9 * s + .12 * side
            light = rng.uniform(.30, .72)
            for i in range(steps):
                q = (i + .4) / steps
                x = stem(y0) + side * size * q * math.cos(rise)
                y = y0 + size * q * math.sin(rise) - .05 * size * q * q
                angle = rise if side > 0 else math.pi - rise
                if i == 0:
                    page.leaf(stem(y0), y0, angle, size, .0036, stalk * 1.2, layer + .3, "blade")
                small = (.034 * (1 - .74 * q) + .006) * (1.12 - .45 * s)
                for turn in (-1.02, 1.02):
                    page.leaf(x, y, angle + turn, small, small * .40, pick(light + .30 * q - .12), layer + .1 * rng.random() + .15 * q, "oval")
    return page.finish(-1.4, .74)


def meadow(k):
    page = Page()
    pick = tones(["57491f", "a07f36", "cfae58"] if k == 50 else ["2c3a18", "566427", "8f8d42"])
    tall = k < 51
    for i in range(46 if tall else 30):
        x = .5 + rng.normal(0, .11)
        height = rng.uniform(.42, .98) * (1 if tall else .66)
        page.blade(x, (x - .5) * 1.5 + rng.normal(0, .12), height, rng.uniform(.007, .016), pick(rng.uniform(.1, .85)), rng.uniform(0, 1.6))
    if k < 50:
        return page.finish(-1.2, .92)
    petal = srgb(["c79a48", "b5381f", "d8cda6", "8d68b4", "93a852", "bf6586"][k - 50])
    for j in range(11 if k == 50 else 7):
        x, lean, height = .5 + rng.normal(0, .06), .44 * ((j + .5) / (11 if k == 50 else 7) - .5) + rng.normal(0, .04), rng.uniform(.62, .93)
        page.blade(x, lean, height, .0055, srgb("5b6a2f"), 1.7)
        hx, hy = x + lean, height - .02
        if k in (50, 53, 55):
            # 이삭과 총상꽃: 작은 낟알과 꽃이 줄기를 따라 어긋나게 붙는다.
            for i in range(20 if k != 55 else 13):
                q = i / 20 * (.24 if k != 55 else .30)
                fade = 1 - .5 * q / .3
                page.leaf(hx - lean * q * 2.1 / height, hy - q, 1.57 + (-1 if i % 2 else 1) * rng.uniform(.5, .95), .042 * fade, (.010 if k != 55 else .017) * fade,
                          petal * rng.uniform(.68, 1.18), 2. + .03 * (20 - i), "oval")
        else:
            size, turn = rng.uniform(.040, .056), rng.random() * 6
            count = 5 if k == 51 else 11
            for i in range(count):
                page.leaf(hx, hy, turn + i * math.tau / count, size, size * (.62 if k == 51 else .22), petal * rng.uniform(.72, 1.1), 2. + rng.random() * .2, "oval")
            for i in range(7):
                page.leaf(hx + rng.normal(0, .004), hy + rng.normal(0, .004), i, .013, .007, srgb("8a5a18" if k != 51 else "241712"), 2.5, "oval")
    return page.finish(-1.2, .92)


def load(name):
    image = bpy.data.images.load(str(DEST / name))
    image.colorspace_settings.name = "Non-Color"
    image.alpha_mode = "CHANNEL_PACKED"
    data = np.empty(len(image.pixels), "f")
    image.pixels.foreach_get(data)
    return image, data.reshape(image.size[1], image.size[0], 4)


pages = [load(f"T_Frontier_{name}.png") for name in ("BaseColor", "Normal", "ORME")]
for k in [int(k) for k in sys.argv[sys.argv.index("--") + 1:]] if "--" in sys.argv else range(40, 56):
    cell = meadow(k) if k > 47 else frond(LEAVES[k][3]) if k == 45 else branch(*LEAVES[k])
    top, left = k // 8 * TILE, k % 8 * TILE
    for (_, page), pixels in zip(pages, cell):
        depth = pixels.shape[2]
        page[top:top + TILE, left:left + TILE, :depth] = np.pad(np.clip(pixels, 0, 1), ((7, 9), (7, 9), (0, 0)), mode="edge")
    alpha = cell[0][..., 3]
    print(f"[foliage] {k}: cover {(alpha > .35).mean():.2f}, tone {cell[0][alpha > .35][:, :3].mean(0).round(2)}", flush=True)
    assert .08 < (alpha > .35).mean() < .7
for image, data in pages:
    image.pixels.foreach_set(data.ravel())
    image.save()
