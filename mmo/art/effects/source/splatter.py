# 105 절단의 피가 땅에 뿌려진 자국을 굽는다. 512 px. 왼쪽 가운데(0.19, 0.5)에서 오른쪽으로 튄다.
# R 두께(젖은 빛을 낼 기울기), G 닿는 차례(0이 가운데), B 덮는 정도, A는 1이다.
#
#   python3 mmo/art/effects/source/splatter.py [출력 폴더]   (numpy, Pillow)
import os
import sys

import numpy as np
from PIL import Image

SIZE, FINE = 512, 1536
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rng = np.random.default_rng(105)
thick, order = np.zeros((FINE, FINE), np.float32), np.ones((FINE, FINE), np.float32)
ORIGIN = np.array([.19, .5])


def drop(center, angle, length, width, when):
    """머리가 굵고 꼬리가 튄 곳을 가리키는 물방울. 길이가 너비와 같으면 둥근 방울이다."""
    reach = max(length, width) * 1.4
    x0, x1 = (np.clip(center[0] + np.array([-reach, reach]), 0, 1) * FINE).astype(int)
    y0, y1 = (np.clip(center[1] + np.array([-reach, reach]), 0, 1) * FINE).astype(int)
    if x1 <= x0 or y1 <= y0:
        return
    y, x = np.mgrid[y0:y1, x0:x1] / FINE
    dx, dy = x - center[0], y - center[1]
    a, b = (dx * np.cos(angle) + dy * np.sin(angle)) / length, -dx * np.sin(angle) + dy * np.cos(angle)
    b = b / (width * np.where(a < 0, np.clip(1 + a, .02, 1) ** 1.3, 1)) if length > width * 1.2 else b / width
    if length > width * 1.2:
        a = np.where(a > 0, a * length / width, a)
    dome = np.sqrt(np.clip(1 - a * a - b * b, 0, 1)) * min(1, width / .016) ** .5
    part = thick[y0:y1, x0:x1]
    fresh = dome > part
    order[y0:y1, x0:x1][fresh] = when
    np.maximum(part, dome, out=part)


# 고인 자리. 방울이 서로 붙어 한 덩이가 되게 거리의 합으로 구한다.
yy, xx = np.mgrid[0:FINE, 0:FINE] / FINE
pool = np.zeros((FINE, FINE))
for _ in range(34):
    at = ORIGIN + rng.normal(size=2) * (.034, .046) + (.035 * rng.random(), 0)
    pool += np.exp(-((xx - at[0]) ** 2 + (yy - at[1]) ** 2) / rng.uniform(.008, .021) ** 2)
wet = pool > .55
thick[wet], order[wet] = np.sqrt(np.clip((pool[wet] - .55) * .9, 0, 1)), .02
for _ in range(150):
    angle, far = np.clip(rng.normal() * .36, -.95, .95), .05 + .70 * rng.random() ** 1.5
    size = rng.uniform(.4, 1) ** 2 * (1 - .55 * far)
    drop(ORIGIN + far * np.array([np.cos(angle), np.sin(angle)]), angle, .018 + .085 * size * rng.random(), .003 + .013 * size, far)
for _ in range(520):
    angle, far = np.clip(rng.normal() * .52, -1.3, 1.3), .03 + .76 * rng.random() ** 1.2
    drop(ORIGIN + far * np.array([np.cos(angle), np.sin(angle)]), angle, r := .0012 + .0052 * rng.random() ** 3, r, far)

cover = (thick > .06).astype(np.float32)
page = np.stack([thick, order * cover + (1 - cover) * .5, cover], -1)
page = page.reshape(SIZE, FINE // SIZE, SIZE, FINE // SIZE, 3).mean((1, 3))
Image.fromarray((np.clip(page, 0, 1) * 255).round().astype(np.uint8)).save(os.path.join(OUT, "splatter.png"))
