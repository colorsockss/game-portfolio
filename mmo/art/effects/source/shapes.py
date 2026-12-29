# 스킬의 형체 여덟 장(shapes/, prompts-shapes.md)을 한 장으로 묶는다. 4×2칸, 칸마다 512 px.
# R 형체. G와 B는 그림 전체에 깔린 붓 결과 자락(../streaks.png의 G, B)으로, 재질이 형체를 뜯어 없앨 때 읽는다. A는 1이다.
#
#   python3 mmo/art/effects/source/shapes.py   (numpy, Pillow)
import os

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
CELL = 512
NAMES = ("wings", "shield", "lion", "hawk", "lance", "arrow", "moon", "lily")
sheet = np.zeros((2 * CELL, 4 * CELL, 3), np.uint8)
for k, name in enumerate(NAMES):
    page = np.asarray(Image.open(os.path.join(HERE, "shapes", name + ".png")).convert("L"), np.float32)
    rows, columns = np.where(page > 40)
    top, bottom, left, right = rows.min(), rows.max() + 1, columns.min(), columns.max() + 1
    # 형체가 칸을 같은 여백으로 채우게 자른다. 정사각형을 지켜 비율은 그대로다.
    side = int(max(bottom - top, right - left) * 1.05)
    y, x = (top + bottom - side) // 2, (left + right - side) // 2
    wide = np.zeros((side, side), np.float32)
    ys, xs = max(y, 0), max(x, 0)
    part = page[ys:min(y + side, page.shape[0]), xs:min(x + side, page.shape[1])]
    wide[ys - y:ys - y + part.shape[0], xs - x:xs - x + part.shape[1]] = np.clip(part - 5, 0, None)
    cell = np.asarray(Image.fromarray(wide).resize((CELL, CELL), Image.LANCZOS))
    axis = np.clip((1 - np.abs((np.arange(CELL) + .5) / CELL * 2 - 1)) / .02, 0, 1)
    cell = np.clip(cell / np.percentile(cell[cell > 20], 99.5), 0, 1) * np.minimum(axis[:, None], axis[None, :])
    row, column = divmod(k, 4)
    # 셰이더에서 그림의 밝기 그대로 선형값으로 읽히게 sRGB로 적는다.
    sheet[row * CELL:(row + 1) * CELL, column * CELL:(column + 1) * CELL, 0] = np.round(cell ** (1 / 2.2) * 255)
grain = np.asarray(Image.open(os.path.join(HERE, "..", "streaks.png")).convert("RGB").resize((CELL, CELL), Image.LANCZOS))
sheet[..., 1:] = np.tile(grain[..., 1:], (2, 4, 1))
Image.fromarray(sheet).save(os.path.join(HERE, "..", "shapes.png"), optimize=True)
print("[shapes]", sheet.shape)
