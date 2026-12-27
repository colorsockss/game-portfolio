# 전투 구역의 공기에 흩날리는 모양(zone_air_shapes*.png. Antigravity. prompts-used-zone-air.md)을 4×4 아틀라스 zone_air.png(1024×1024)로 묶는다.
# 앞의 12칸은 첫 장, 마지막 줄은 두 번째 장에서 고른 다른 모양이다. 칸의 차례는 MmoZoneAir.inl이 쓴다. 흑백이고 색과 빛은 머티리얼이 입힌다.
# NumPy와 그림 입출력이 함께 들어 있는 Blender로 돌린다.
#
#   /Applications/Blender.app/Contents/MacOS/Blender --disable-autoexec -b --factory-startup --python-exit-code 1 --python mmo/art/effects/source/zone_air.py
import os

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
CELL, MARGIN = 256, 12
SPARE = (0, 2, 8, 9)


def cells(name):
    image = bpy.data.images.load(os.path.join(HERE, name))
    image.colorspace_settings.name = "Non-Color"
    sheet = np.empty(4 * image.size[0] * image.size[1], np.float32)
    image.pixels.foreach_get(sheet)
    sheet = sheet.reshape(image.size[1], image.size[0], 4)[::-1, :, :3].mean(-1)
    h, w = sheet.shape[0] // 3, sheet.shape[1] // 4
    return [np.clip((sheet[r * h:(r + 1) * h, c * w:(c + 1) * w] - .04) / .9, 0, 1) for r in range(3) for c in range(4)]


def resize(shape, size):
    """줄일 때는 겹치는 넓이로 평균하고 늘릴 때는 선형으로 잇는다."""
    for axis in (0, 1):
        old = shape.shape[axis]
        reach = max(old / size, 1)
        at = np.abs((np.arange(size)[:, None] + .5) * old / size - .5 - np.arange(old))
        weight = np.clip(1 - at / reach, 0, None)
        shape = np.moveaxis(np.tensordot(weight / weight.sum(1, keepdims=True), shape, (1, axis)), 0, axis)
    return shape


def fit(shape):
    """보이는 부분만 잘라 칸에 맞춘다. 가로세로 비율은 그대로 두고, 칸의 끝에서는 어둡게 재운다."""
    ys, xs = np.nonzero(shape > .1)
    side = int(max(np.ptp(ys), np.ptp(xs)) * 1.12) + 5
    y0, x0 = (ys.min() + ys.max() - side) // 2, (xs.min() + xs.max() - side) // 2
    y, x = np.mgrid[y0:y0 + side, x0:x0 + side]
    inside = (y >= 0) & (y < shape.shape[0]) & (x >= 0) & (x < shape.shape[1])
    square = np.zeros((side, side), np.float32)
    square[inside] = shape[y[inside], x[inside]]
    edge = np.minimum(np.arange(side), np.arange(side)[::-1]) / (.05 * side)
    tile = np.zeros((CELL, CELL), np.float32)
    tile[MARGIN:-MARGIN, MARGIN:-MARGIN] = resize(square * np.clip(np.minimum.outer(edge, edge), 0, 1), CELL - 2 * MARGIN)
    return tile


spare = cells("zone_air_shapes_2.png")
tiles = [fit(shape) for shape in cells("zone_air_shapes.png") + [spare[i] for i in SPARE]]
atlas = np.ones((CELL * 4, CELL * 4, 4), np.float32)
for index, tile in enumerate(tiles):
    row, column = divmod(index, 4)
    atlas[row * CELL:(row + 1) * CELL, column * CELL:(column + 1) * CELL, :3] = tile[..., None]
    if not .01 < tile.mean() < .7 or tile.max() < .6:
        raise SystemExit(f"tile {index} is empty or solid")
output = bpy.data.images.new("ZoneAir", *atlas.shape[1::-1], is_data=True)
output.pixels.foreach_set(atlas[::-1].ravel())
output.file_format = "PNG"
output.save(filepath=os.path.join(os.path.dirname(HERE), "zone_air.png"))
print(f"{len(tiles)} tiles -> zone_air.png")
