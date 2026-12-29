"""바닥 균열 그림을 그린다: python3 cracks.py (Pillow만 쓴다).

R 가운데에서 뻗는 갈라진 금, G 갈라지는 순서, B 뭉게진 연기다."""
import math
import random
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = Path(__file__).parent


def cracks():
    size, half = 512, 256
    line, order = Image.new("L", (1024, 1024)), Image.new("L", (1024, 1024), 255)
    pen, clock = ImageDraw.Draw(line), ImageDraw.Draw(order)
    rng = random.Random(7)

    def grow(x, y, angle, width, length, depth):
        while length > 0 and width > .7:
            step = rng.uniform(14, 34)
            angle += rng.uniform(-.55, .55)
            nx, ny = x + math.cos(angle) * step, y + math.sin(angle) * step
            r = math.hypot(nx - 512, ny - 512)
            if r > 494:
                return
            pen.line((x, y, nx, ny), fill=255, width=max(1, round(width)))
            clock.line((x, y, nx, ny), fill=min(254, round(r / 2)), width=max(6, round(width) + 8))
            if depth < 3 and rng.random() < .36:
                grow(nx, ny, angle + rng.choice((-1, 1)) * rng.uniform(.5, 1.1), width * .62, length * .55, depth + 1)
            x, y, width, length = nx, ny, width * .955, length - step

    for i in range(13):
        grow(512, 512, math.tau * i / 13 + rng.uniform(-.2, .2), rng.uniform(9, 16), rng.uniform(380, 560), 0)
    sharp = line.resize((size, size), Image.LANCZOS)
    glow = sharp.filter(ImageFilter.GaussianBlur(7)).point(lambda v: v * .9)
    smoke = Image.new("L", (size, size))
    for cell, gain in ((4, 128), (8, 64), (16, 36), (32, 20), (64, 8)):
        grid = Image.new("L", (cell, cell))
        grid.putdata([rng.randrange(256) for _ in range(cell * cell)])
        tiled = Image.new("L", (cell * 3, cell * 3))
        for a in range(3):
            for b in range(3):
                tiled.paste(grid, (a * cell, b * cell))
        layer = tiled.resize((size * 3, size * 3), Image.BICUBIC).crop((size, size, size * 2, size * 2))
        smoke = ImageChops.add(smoke, layer.point(lambda v, g=gain: v * g / 256))
    Image.merge("RGB", (ImageChops.lighter(sharp, glow), order.resize((size, size), Image.LANCZOS), smoke)).save(HERE / "cracks.png", optimize=True)


if __name__ == "__main__":
    cracks()
