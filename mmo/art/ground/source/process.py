# 주의: 땅의 색과 표면은 2026-12-22부터 bake.py가 굽는다. 이 파일을 그대로 돌리면 새 그림을 덮으므로 noise.png의 원본으로만 둔다.
# Codex image_gen으로 뽑은 땅 텍스처(mmo/art/ground/source/)를 최종본(mmo/art/ground/)으로 만든다(backlog 103).
#   - <이름>.png는 이음매를 지운 1024² 색 텍스처다.
#   - <이름>_surface.png는 비선형 색 변환 없이 읽는 거칠기, 법선 Y, 가림, 법선 X다.
#     블록 압축에서도 정밀도가 높은 초록과 알파에 경사를 넣는다.
#   - noise.png: 땅 머티리얼이 큰 얼룩과 구름 그림자에 쓰는 256×256 타일 노이즈(R, G, B가 서로 다른 씨앗). 생성기 없이 여기서 만든다.
# 저장소에 의존성을 더하지 않으려고 저장소 밖 가상환경의 Pillow로 돌린다(python3 -m venv ~/.venvs/art; ~/.venvs/art/bin/pip install pillow).
#
#   ~/.venvs/art/bin/python -I mmo/art/ground/source/process.py
import os
import random

from PIL import Image, ImageChops, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.dirname(HERE)
NAMES = ["grass", "forest", "dirt", "cobble", "scorched"]
WORK = 1024
# 표면별로 작은 요철, 완만한 경사, 기본 거칠기, 홈의 음영을 조절한다.
SURFACE = {
    "grass": (1.8, 2.6, 178, 1.9),
    "forest": (2.1, 2.4, 166, 2.2),
    "dirt": (2.5, 3.1, 194, 2.6),
    "cobble": (2.4, 3.2, 145, 2.7),
    "scorched": (2.1, 2.8, 208, 2.1),
}


def seamless(image):
    offset = ImageChops.offset(image, WORK // 2, WORK // 2)
    # 가운데는 원본(1), 가장자리로 갈수록 반 칸 민 그림(0). 섞는 띠는 한 변의 1/4이다.
    band = WORK * 0.25
    mask = Image.new("L", (WORK, WORK))
    mask.putdata([
        round(255 * min(1.0, min(x, WORK - 1 - x, y, WORK - 1 - y) / band))
        for y in range(WORK) for x in range(WORK)
    ])
    return Image.composite(image, offset, mask)


def surface_map(tile, name):
    """가장자리를 감아 높이 기울기와 홈의 깊이를 구한다. UV의 V는 아래가 양수다."""
    fine, broad, rough, shadow = SURFACE[name]
    height = tile.convert("L")
    n = tile.width
    pad = 32
    extended = Image.new("L", (n + pad * 2, n + pad * 2))
    for x in (-n, 0, n):
        for y in (-n, 0, n):
            extended.paste(height, (pad + x, pad + y))

    def blur(radius):
        return extended.filter(ImageFilter.GaussianBlur(radius)).crop((pad, pad, n + pad, n + pad))

    detail, form, base = blur(.85), blur(3.5), blur(9)
    ridge = ImageChops.subtract(detail, base, 1, 128)
    ao = ridge.point(lambda v: max(65, 252 - max(0, 128 - v) * shadow))
    wear = ridge.point(lambda v: max(66, min(248, rough - (v - 128) * 1.65)))

    def slope(dx, dy):
        def delta(layer, radius, gain):
            a = ImageChops.offset(layer, dx * radius, dy * radius)
            b = ImageChops.offset(layer, -dx * radius, -dy * radius)
            return ImageChops.subtract(a, b, 2 / gain, 128)

        return ImageChops.add(delta(detail, 1, fine), delta(form, 4, broad), 1, -128)

    return Image.merge("RGBA", (wear, slope(0, 1), ao, slope(1, 0)))


def value_noise(size, cells, seed):
    """size 픽셀에 cells×cells 칸의 타일 값 노이즈(0–1)를 세 옥타브로."""
    total = [0.0] * (size * size)
    for octave, weight in ((1, 0.55), (2, 0.3), (4, 0.15)):
        rng = random.Random(seed * 10 + octave)
        n = cells * octave
        grid = [[rng.random() for _ in range(n)] for _ in range(n)]
        for y in range(size):
            fy = y / size * n
            iy, ty = int(fy), fy - int(fy)
            ty = ty * ty * (3 - 2 * ty)
            for x in range(size):
                fx = x / size * n
                ix, tx = int(fx), fx - int(fx)
                tx = tx * tx * (3 - 2 * tx)
                a = grid[iy % n][ix % n] * (1 - tx) + grid[iy % n][(ix + 1) % n] * tx
                b = grid[(iy + 1) % n][ix % n] * (1 - tx) + grid[(iy + 1) % n][(ix + 1) % n] * tx
                total[y * size + x] += weight * (a * (1 - ty) + b * ty)
    return total


for name in NAMES:
    source = Image.open(os.path.join(HERE, f"{name}.png")).convert("RGB").resize((WORK, WORK), Image.LANCZOS)
    tile = seamless(source)
    tile.save(os.path.join(OUT, f"{name}.png"))
    surface_map(tile, name).save(os.path.join(OUT, f"{name}_surface.png"))
    print(name)

channels = [value_noise(256, 4, seed) for seed in (1, 2, 3)]
noise = Image.new("RGB", (256, 256))
noise.putdata([tuple(round(c[i] * 255) for c in channels) for i in range(256 * 256)])
noise.save(os.path.join(OUT, "noise.png"))
print("noise")
