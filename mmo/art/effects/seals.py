"""세 직업의 마법진과 바닥 균열 그림을 그린다: python3 seals.py (Pillow만 쓴다).

마법진은 R 바깥 고리, G 가운데 고리, B 안쪽 문양이라 재질이 고리마다 따로 돌린다.
균열은 R 가운데에서 뻗는 갈라진 금, G 갈라지는 순서, B 뭉게진 연기다."""
import math
import random
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = Path(__file__).parent
SIZE, FINE = 1024, 2
FULL = SIZE * FINE
MID = FULL / 2


def at(radius, degrees):
    a = math.radians(degrees)
    return MID + MID * radius * math.cos(a), MID + MID * radius * math.sin(a)


class Ring:
    """고리 하나. 반지름은 그림 절반을 1로 센다."""

    def __init__(self):
        self.image = Image.new("L", (FULL, FULL))
        self.draw = ImageDraw.Draw(self.image)

    def circle(self, radius, width=.006, ink=255):
        r = MID * radius
        self.draw.ellipse((MID - r, MID - r, MID + r, MID + r), outline=ink, width=max(1, round(MID * width)))

    def line(self, points, width=.006, ink=255):
        self.draw.line([at(*p) for p in points], fill=ink, width=max(1, round(MID * width)), joint="curve")

    def fill(self, points, ink=255):
        self.draw.polygon([at(*p) for p in points], fill=ink)

    def dot(self, radius, degrees, size, ink=255):
        x, y = at(radius, degrees)
        r = MID * size
        self.draw.ellipse((x - r, y - r, x + r, y + r), fill=ink)

    def moon(self, radius, degrees, size, turn=0):
        """빛나는 원에서 비켜난 원을 파낸 초승달"""
        self.dot(radius, degrees, size)
        x, y = at(radius, degrees)
        a = math.radians(degrees + turn)
        r = MID * size * .86
        x, y = x + math.cos(a) * r * .5, y + math.sin(a) * r * .5
        self.draw.ellipse((x - r, y - r, x + r, y + r), fill=0)

    def star(self, points, outer, inner, turn=0, width=0, ink=255):
        shape = [(outer if i % 2 == 0 else inner, turn + 180 * i / points) for i in range(2 * points)]
        if width:
            self.line(shape + shape[:2], width, ink)
        else:
            self.fill(shape, ink)

    def polygon(self, sides, radius, turn=0, step=1, width=.007, ink=255):
        for start in range(math.gcd(sides, step)):
            shape = [(radius, turn + 360 * (start + step * i) / sides) for i in range(sides // math.gcd(sides, step))]
            self.line(shape + shape[:2], width, ink)

    def ticks(self, count, inner, outer, width=.004, turn=0, ink=255):
        for i in range(count):
            self.line([(inner, turn + 360 * i / count), (outer, turn + 360 * i / count)], width, ink)

    def runes(self, count, radius, size, seed, width=.007):
        """획 서너 개로 만든 뜻 없는 글자"""
        rng = random.Random(seed)
        for i in range(count):
            turn = 360 * i / count
            grid = [(x, y) for x in (-.5, 0, .5) for y in (-1, 0, 1)]
            pen = rng.choice(grid)
            for _ in range(rng.randint(3, 5)):
                step = rng.choice([p for p in grid if p != pen])
                ends = []
                for x, y in (pen, step):
                    ends.append((radius + y * size, turn + math.degrees(x * size * 1.2 / radius)))
                self.line(ends, width)
                pen = step


def save(name, rings):
    out = []
    for ring in rings:
        sharp = ring.image.resize((SIZE, SIZE), Image.LANCZOS)
        glow = ImageChops.add(sharp.filter(ImageFilter.GaussianBlur(5)), sharp.filter(ImageFilter.GaussianBlur(16)))
        out.append(ImageChops.lighter(sharp, glow.point(lambda v: v * .42)))
    Image.merge("RGB", out).save(HERE / f"{name}.png", optimize=True)


def knight():
    """해와 검: 톱니 고리, 방패 여덟, 십자로 선 검"""
    outer, middle, inner = Ring(), Ring(), Ring()
    outer.circle(.97, .012)
    outer.circle(.925, .005)
    outer.circle(.80, .009)
    outer.runes(36, .862, .032, 3)
    for i in range(24):
        a = 15 * i
        outer.fill([(.80, a - 3.2), (.80, a + 3.2), (.745, a)])
    middle.circle(.70, .006)
    middle.circle(.50, .010)
    for i in range(8):
        a = 45 * i
        middle.line([(.68, a - 7), (.68, a + 7), (.61, a + 8), (.53, a), (.61, a - 8), (.68, a - 7)], .008)
        middle.line([(.655, a), (.56, a)], .006)
        middle.line([(.63, a - 4), (.63, a + 4)], .006)
        middle.dot(.60, a + 22.5, .016)
        middle.line([(.51, a + 22.5), (.69, a + 22.5)], .003, 150)
    inner.circle(.44, .005)
    inner.star(16, .43, .27, 0, .005)
    for i in range(4):
        a = 90 * i
        inner.fill([(.42, a), (.20, a + 7), (.06, a + 32), (.06, a - 32), (.20, a - 7)])
        inner.fill([(.30, a + 45), (.10, a + 57), (.10, a + 33)], 190)
    inner.circle(.13, .010)
    save("seal_knight", (outer, middle, inner))


def archer():
    """달과 잎: 잎사귀 고리, 달의 차고 기욺, 여덟 갈래 바람 별"""
    outer, middle, inner = Ring(), Ring(), Ring()
    outer.circle(.965, .007)
    outer.circle(.775, .005)
    for i in range(32):
        a = 11.25 * i
        lean = 5.2 if i % 2 else -5.2
        outer.fill([(.80, a), (.86, a + lean * .2 - 2.1), (.945, a + lean), (.87, a + lean * .6 + 2.3)])
    for k in range(3):
        outer.line([(.87 + .055 * math.sin(math.radians(8 * d + 120 * k)), d) for d in range(0, 362, 2)], .004, 170)
    middle.circle(.72, .008)
    middle.circle(.47, .006)
    for i in range(8):
        a = 45 * i
        middle.moon(.595, a, .066, 0 if i % 2 else 180)
        x = a + 22.5
        middle.fill([(.68, x), (.595, x + 2.4), (.51, x), (.595, x - 2.4)])
        middle.fill([(.595, x - 6.5), (.612, x), (.595, x + 6.5), (.578, x)])
    inner.circle(.43, .005)
    for i in range(8):
        a = 45 * i
        curve = [(.06 + .36 * t / 14, a + 62 * (1 - t / 14) ** 2) for t in range(15)]
        inner.line(curve, .011)
        inner.fill([(.42, a), (.30, a + 6), (.25, a + 1), (.31, a - 5)])
    inner.star(8, .16, .06, 22.5)
    save("seal_archer", (outer, middle, inner))


def mage():
    """성좌: 룬 두 줄, 겹친 별다각형, 눈과 여섯 별"""
    outer, middle, inner = Ring(), Ring(), Ring()
    outer.circle(.975, .008)
    outer.circle(.945, .004)
    outer.runes(48, .885, .034, 11)
    outer.circle(.825, .009)
    outer.ticks(120, .795, .82, .003)
    middle.circle(.77, .004)
    middle.polygon(12, .765, 0, 5, .005)
    middle.circle(.53, .008)
    for i in range(12):
        middle.dot(.765, 30 * i, .017)
    middle.runes(24, .485, .024, 29, .006)
    inner.circle(.435, .006)
    inner.polygon(6, .43, 30, 2, .009)
    inner.polygon(3, .43, 0, 1, .004, 170)
    for i in range(6):
        a = 60 * i + 30
        inner.dot(.43, a, .024)
        inner.moon(.30, a + 30, .030, 180)
    inner.circle(.21, .008)
    inner.star(8, .19, .055, 0)
    save("seal_mage", (outer, middle, inner))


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
    knight()
    archer()
    mage()
    cracks()
