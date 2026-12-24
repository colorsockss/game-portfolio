# 플립북(fluid.py)의 64칸에서 비지 않은 자리를 모두 덮는 다각형을 구한다. 투명한 자리를 그리지 않는 판(MmoPlayerVfx.inl의 BuildPuffs)에 붙여 넣는다.
# BOUNDS는 그 파일의 SmokeCell, BlastCell과 같은 식이다. 그림이나 식을 바꾸면 다시 돌린다.
#
#   python3 mmo/art/effects/source/cut.py
import math
import os
from bisect import bisect_right

from PIL import Image, ImageChops

HERE = os.path.dirname(os.path.abspath(__file__))
GRID, SIDES, STEP = 64, 16, 32
BOUNDS = {
    "smoke": (range(4, 62), lambda f: (.235 - .0035 * f, .345 - .0055 * f, min(.996, .70 + .0075 * f), min(.996, .825 + .0055 * f))),
    "blast": (range(1, 52), lambda f: (max(.004, .28 - .0058 * f), max(.004, .35 - .0078 * f), min(.996, .72 + .0095 * f), min(.87, .78 + .006 * f))),
}


def visible(kind):
    """판의 좌표(0–1)에서 어느 칸이든 불(R)이나 가림(B)이 2/255를 넘는 자리의 모서리."""
    frames, bounds = BOUNDS[kind]
    red, _, blue = Image.open(os.path.join(HERE, "..", f"fluid_{kind}.png")).convert("RGB").split()
    pixels = (ImageChops.lighter(red, blue) if kind == "blast" else blue).load()
    found = set()
    for f in frames:
        x0, y0, x1, y1 = bounds(f)
        for row in range(GRID):
            for column in range(GRID):
                x = min(255, int((x0 + (x1 - x0) * (column + .5) / GRID) * 256))
                y = min(255, int((y0 + (y1 - y0) * (row + .5) / GRID) * 256))
                if any(pixels[c % 8 * 256 + x, c // 8 * 256 + y] > 2 for c in (f, min(f + 1, 63))):
                    found |= {(a / GRID, b / GRID) for a in (column, column + 1) for b in (row, row + 1)}
    return found


def angle(point):
    return math.atan2(point[1] - .5, point[0] - .5) % math.tau


def covers(outline, points):
    ring = sorted(outline, key=angle)
    turns = [angle(p) for p in ring]
    if len(set(turns)) < len(turns):
        return False
    for x, y in points:
        i = bisect_right(turns, angle((x, y))) - 1
        (ax, ay), (bx, by) = ring[i], ring[(i + 1) % len(ring)]
        if (bx - ax) * (y - ay) - (by - ay) * (x - ax) < -1e-9:
            return False
    return True


def area(outline):
    return abs(sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(outline, outline[1:] + outline[:1]))) / 2


def cut(points):
    """사각형에서 시작해, 자리를 모두 덮는 동안 넓이가 가장 많이 주는 꼭짓점을 한 눈금씩 옮긴다."""
    outline = []
    for i in range(SIDES):
        c, s = math.cos(math.tau * i / SIDES), math.sin(math.tau * i / SIDES)
        reach = .5 / max(abs(c), abs(s))
        outline.append(tuple(round((.5 + v * reach) * STEP) / STEP for v in (c, s)))
    while True:
        best = None
        for i, (x, y) in enumerate(outline):
            for dx, dy in ((a, b) for a in (-1, 0, 1) for b in (-1, 0, 1) if a or b):
                moved = (x + dx / STEP, y + dy / STEP)
                if min(moved) < 0 or max(moved) > 1:
                    continue
                trial = outline[:i] + [moved] + outline[i + 1:]
                size = area(trial)
                if size < area(outline) - 1e-6 and (not best or size < best[0]) and covers(trial, points):
                    best = size, trial
        if not best:
            return outline
        outline = best[1]


for name in BOUNDS:
    shape = cut(visible(name))
    print(f"{name} {area(shape):.0%}", " ".join(f"{{{x * STEP:g}.f,{y * STEP:g}.f}}," for x, y in shape))
