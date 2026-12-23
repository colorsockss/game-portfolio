"""초원 조각을 원래 격자 크기로 잘라 24 PPU 스크롤 배경을 조립한다."""
import json
from math import dist
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image, ImageColor, ImageDraw

from pixels import (
    ART, BATTLE, NEAREST, PPU, SOURCE, TRANSPARENT, arguments, components,
    enlarge, save_asset, save_png, silhouette, snap,
)

RAW = SOURCE / 'generated/meadow'
HEIGHT = 14 * PPU
HORIZON = round(0.385 * HEIGHT)
GRID = 16
# 구름 원본의 푸른 그림자와 밝은 면에서 뽑은 색을 위에서부터 쓴다.
SKY_BANDS = ('#A4AADC', '#B0B4EB', '#C8CEF6', '#DDE1FA')
GRASS = '#8AC857'
TUFT = '#5B9F4A'
HILLS_PALETTE = (
    '#251F19', '#1D5047', '#55AA7B', '#5FA859', '#8DC05E',
    '#A5D771', '#CFF198', '#78BDB1', '#AEE4CF',
)


def recolor(image, palette):
    colors = tuple(ImageColor.getrgb(color) for color in palette)
    opaque_colors = {pixel[:3] for pixel in image.getdata() if pixel[3]}
    mapping = {rgb: min(colors, key=lambda color: dist(rgb, color)) for rgb in opaque_colors}
    result = Image.new('RGBA', image.size)
    result.putdata([mapping[pixel[:3]] + (255,) if pixel[3] else TRANSPARENT
                    for pixel in image.getdata()])
    return result


def cut_objects(image, count):
    # 조각 사이 투명한 여백에서 잘라 내고 작은 알파 노이즈는 버린다.
    objects = []
    for points in components(silhouette(image))[:count]:
        left = min(x for x, _ in points)
        top = min(y for _, y in points)
        right = max(x for x, _ in points) + 1
        bottom = max(y for _, y in points) + 1
        tile = Image.new('RGBA', (right-left, bottom-top))
        for x, y in points:
            tile.putpixel((x-left, y-top), image.getpixel((x, y)))
        objects.append((left, top, tile))
    if len(objects) != count:
        raise ValueError(f'Expected {count} meadow pieces, found {len(objects)}')
    return objects


def hills_strip(image):
    image = recolor(image.crop(image.getbbox()), HILLS_PALETTE)
    # 경계의 언덕선과 잔디 띠를 가장 비슷한 안쪽 열에서 가져와 한 칸씩 잇는다.
    width, height = image.size
    profile = image.crop((2, 0, 3, height))
    image.paste(profile, (0, 0))
    image.paste(profile, (width - 1, 0))
    return image


def make_far(hills, trees, clouds):
    strip = hills_strip(hills)
    far = Image.new('RGBA', (2 * strip.width, HEIGHT), GRASS)
    brush = ImageDraw.Draw(far)
    for (start, end), color in zip(((0, 31), (31, 62), (62, 91), (91, HORIZON)), SKY_BANDS):
        brush.rectangle((0, start, far.width - 1, end - 1), fill=color)
    # 자연 격자를 유지하면서 크기가 다른 구름을 서로 다른 높이에 놓는다.
    cloud_shapes = [piece for _, _, piece in sorted(clouds, key=lambda obj: obj[2].width, reverse=True)]
    for cloud, position in zip(cloud_shapes, ((22, 34), (157, 51), (103, 23), (74, 73))):
        # 하늘 조각의 진한 갈색 대신 구름 원본의 푸른 그림자 계열을 테두리에 쓴다.
        cloud = recolor(cloud, ('#A4AADC', '#C4C3F9', '#E8E8FC', '#FEFEFE'))
        far.alpha_composite(cloud, position)
    for left in range(0, far.width, strip.width):
        far.alpha_composite(strip, (left, HORIZON - strip.height + 1))
    for (_, _, tree), left in zip(sorted(trees), (12, 158, 108)):
        far.alpha_composite(tree, (left, HORIZON - tree.height))
    return far


def make_near(ground, props):
    tile = recolor(ground, (GRASS, TUFT))
    # 원본 타일 경계에 잘린 잔디가 없도록 맨 바깥 열은 바탕색으로 잇는다.
    brush = ImageDraw.Draw(tile)
    for x in (0, tile.width - 1):
        brush.line((x, 0, x, tile.height - 1), fill=GRASS)
    near = Image.new('RGBA', (2 * tile.width, HEIGHT))
    for y in range(HORIZON, HEIGHT, tile.height):
        patch = tile.crop((0, 0, tile.width, min(tile.height, HEIGHT - y)))
        for x in range(0, near.width, tile.width):
            near.alpha_composite(patch, (x, y))
    # 큰 나무는 원경에만 두고 작은 잔디·꽃·바위는 지평선 아래 18px에 놓는다.
    top = sorted((item for item in props if item[1] < 36), key=lambda item: item[0])
    bottom = sorted((item for item in props if item[1] >= 36), key=lambda item: item[0])
    for (_, _, prop), x, depth in zip(
            (bottom[0], top[2], bottom[2], top[1], bottom[3]),
            (7, 35, 69, 105, 135), (11, 17, 16, 14, 18)):
        near.alpha_composite(prop, (x, HORIZON + depth - prop.height))
    return near


def tile_view(layer, left, width, height):
    result = Image.new('RGBA', (width, height))
    for x in range(-(left % layer.width), width, layer.width):
        visible = layer.crop((max(0, -x), 0, min(layer.width, width - x), height))
        result.paste(visible, (max(0, x), 0))
    return result


def review_meadow(far, near, review):
    save_png(enlarge(far), review / 'meadow-far.png')
    save_png(enlarge(near), review / 'meadow-near.png')
    for name, layer in (('far', far), ('near', near)):
        seam = tile_view(layer, layer.width - 48, 96, HORIZON + 28)
        seam = seam.crop((0, HORIZON - 48, seam.width, seam.height))
        save_png(enlarge(seam), review / f'meadow-{name}-seam.png')

    # 기준 화면의 월드 뷰와 같은 134×240 아트 픽셀로 서 있는 자세를 확인한다.
    idle_path = review / 'hero/idle-1.png'
    if idle_path.is_file():
        with Image.open(idle_path) as preview:
            idle = preview.resize((preview.width // 8, preview.height // 8), NEAREST)
    else:
        with Image.open(ART / 'actors/hero/idle.png') as sheet:
            idle = sheet.convert('RGBA').crop((0, 0, sheet.height, sheet.height))
    scene = Image.alpha_composite(tile_view(far, 28, 134, HEIGHT), tile_view(near, 20, 134, HEIGHT))
    scene.alpha_composite(idle, ((scene.width - idle.width) // 2, HEIGHT // 2 - idle.height // 2))
    top = (HEIGHT - 240) // 2
    save_png(enlarge(scene.crop((0, top, scene.width, top + 240))), review / 'meadow-hero.png')


def build_meadow(executable, review, publish):
    pieces = {}
    with TemporaryDirectory() as directory:
        scratch = Path(directory) / 'snap.png'
        for name in ('far', 'mid', 'props', 'ground', 'sky'):
            pieces[name], _ = snap(executable, RAW / f'meadow_{name}.png', scratch, 24, GRID)

    far = make_far(pieces['far'], cut_objects(pieces['mid'], 3), cut_objects(pieces['sky'], 4))
    near = make_near(pieces['ground'], cut_objects(pieces['props'], 8))
    for layer in (far, near):
        left = layer.crop((0, 0, 1, HEIGHT))
        right = layer.crop((layer.width - 1, 0, layer.width, HEIGHT))
        if left.tobytes() != right.tobytes():
            raise ValueError('Meadow layer does not wrap horizontally')
    ground = near.crop((0, HORIZON, near.width, HEIGHT))
    if (far.getchannel('A').getextrema() != (255, 255)
            or ground.getchannel('A').getextrema() != (255, 255)
            or near.crop((0, 0, near.width, HORIZON)).getbbox() is not None):
        raise ValueError('Unexpected meadow layer opacity or horizon')
    review_meadow(far, near, review)
    if publish:
        for name, layer in (('Far', far), ('Near', near)):
            save_asset(layer, ART / 'backgrounds' / f'meadow_{name.lower()}.png',
                       BATTLE / 'Backgrounds' / name / 'meadow.png')
    return {'ppu': PPU, 'horizon': HORIZON, 'far': far.size, 'near': near.size}


if __name__ == '__main__':
    args = arguments('Build 24 PPU meadow layers and review images.')
    print(json.dumps(build_meadow(args.snapper, args.review, not args.preview_only)))
