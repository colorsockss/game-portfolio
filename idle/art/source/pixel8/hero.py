"""승인된 영웅 B의 격자와 색으로 24 PPU 시트를 만든다."""
import json
from collections import Counter
from functools import lru_cache
from math import ceil, floor
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image, ImageColor

from pixels import (
    ALPHA_THRESHOLD, ART, BATTLE, CARDINAL, DIAGONAL, PPU, SOURCE, TRANSPARENT, arguments, components,
    enlarge, save_asset, save_png, snap,
)

RAW = SOURCE / 'generated/hero'
BODY_HEIGHT = PPU
ORIGINAL_BODY_HEIGHT = 150
# 승인본에서 비슷한 갈색·강철색을 합쳐 12색을 고정한다.
PALETTE_HEX = (
    '#251811', '#854B33', '#99583B', '#AF6844', '#FCC593', '#1856BB',
    '#CD2732', '#F9454B', '#A3B3C1', '#B1C1CF', '#D1DCE8', '#F9C452',
)
PALETTE = tuple(ImageColor.getrgb(color) + (255,) for color in PALETTE_HEX)
OUTLINE = PALETTE[0]
GOLD = PALETTE[-1]
SKIN = PALETTE[4]
# 자동 감지가 한 픽셀을 둘로 읽은 두 칸은 육안으로 확인한 격자로 복원한다.
GRID_OVERRIDES = {('die', 1): 16, ('hit', 0): 15}
# 검토 GIF는 게임과 같은 프레임 속도를 쓴다.
FPS = {'idle': 4, 'walk': 8, 'attack': 12, 'cast': 10, 'hit': 12, 'die': 10}
# 42px 프레임에서 머리, 장화, 칼날의 픽셀을 원본 자세를 보며 다듬는다.
INK = dict(zip('oabcstrRgGyY', PALETTE))
INK['.'] = TRANSPARENT
TOUCH_UPS = {
    ('idle', 0): ((20, 30, '..'),),
    ('idle', 1): ((19, 7, 'oooooo'), (17, 8, 'ooccccboo'), (16, 9, 'occcccbbbo'), (21, 30, '..')),
    ('walk', 3): ((22, 16, 'o'), (22, 17, 'o')),
    ('attack', 0): ((20, 30, '..'),),
    ('attack', 1): ((31, 13, '.'), (22, 30, '..')),
    ('attack', 2): ((26, 20, 'ooooooo'), (26, 21, 'yygygyo')),
    ('cast', 0): ((22, 17, 'o'), (27, 17, '.o.'), (27, 18, 'oYo'), (27, 19, '.o.')),
    ('die', 1): ((18, 9, '.'), (18, 10, 'ob')),
}


@lru_cache(maxsize=None)
def palette_color(color):
    r, g, b = color[:3]
    return min(PALETTE, key=lambda rgb: (r - rgb[0])**2 + 2*(g - rgb[1])**2 + (b - rgb[2])**2)


def axis_overlaps(length, ratio):
    # 첫·마지막 표본에 같은 여백을 주어 잘라낸 그림의 중심을 보존한다.
    count = round(length * ratio)
    step = 1 / ratio
    origin = (length - count * step) / 2
    for index in range(count):
        start = origin + index * step
        end = start + step
        yield [
            (pixel, min(end, pixel + 1) - max(start, pixel))
            for pixel in range(max(0, floor(start)), min(length, ceil(end)))
        ]


def area_sample(image, horizontal_ratio, vertical_ratio):
    horizontal = list(axis_overlaps(image.width, horizontal_ratio))
    vertical = list(axis_overlaps(image.height, vertical_ratio))
    pixel_area = horizontal_ratio * vertical_ratio
    source = image.load()
    areas = {}
    for y, rows in enumerate(vertical):
        for x, columns in enumerate(horizontal):
            votes = Counter()
            for sy, height in rows:
                for sx, width in columns:
                    pixel = source[sx, sy]
                    if pixel[3]:
                        votes[palette_color(pixel)] += width * height * pixel_area
            areas[x, y] = votes
    return (len(horizontal), len(vertical)), areas


def choose_pixels(areas, sparkle):
    solid = {
        point for point, votes in areas.items()
        if sum(votes.values()) >= 0.5
        or (sum(votes.values()) >= 0.39 and votes[OUTLINE] >= 0.19)
    }
    # 단일 픽셀 틈만 메우고, 지면과 무기 사이의 열린 윤곽은 보존한다.
    for (x, y), votes in areas.items():
        if sum(votes.values()) >= 0.18 and all((x+dx, y+dy) in solid for dx, dy in CARDINAL):
            solid.add((x, y))

    groups = components(solid)
    if not groups:
        raise ValueError('Sprite disappeared during reduction')
    body, *details = groups
    if sparkle:
        for group in details:
            if len(group) >= 2 and any(areas[point][GOLD] >= 0.15 for point in group):
                body.update(group)

    pixels = {}
    for x, y in body:
        votes = areas[x, y]
        edge = any((x + dx, y + dy) not in body for dx, dy in CARDINAL)
        if edge:
            pixels[x, y] = OUTLINE
        else:
            pixels[x, y] = max(votes, key=lambda color: votes[color] * (
                0.78 if color == OUTLINE else 1.18 if color == GOLD else 1
            ))

    # 외곽선 안쪽의 2×2 검은 모서리를 주변 면색으로 얇게 만든다.
    cleaned = pixels.copy()
    for (x, y), color in pixels.items():
        if color != OUTLINE:
            continue
        adjacent = [pixels.get((x+dx, y+dy)) for dx, dy in CARDINAL]
        if None in adjacent or adjacent.count(OUTLINE) != 2 or SKIN in adjacent:
            continue
        materials = set(adjacent) - {OUTLINE}
        if len(materials) != 1:
            continue
        material = materials.pop()
        if areas[x, y][material] < 0.22:
            continue
        if any(all(pixels.get(point) == OUTLINE for point in ((x+dx, y), (x, y+dy), (x+dx, y+dy)))
               for dx, dy in DIAGONAL):
            cleaned[x, y] = material
    return cleaned


def reduce_sprite(image, width, height, sparkle=False):
    size, areas = area_sample(image, width / image.width, height / image.height)
    colors = choose_pixels(areas, sparkle)
    reduced = Image.new('RGBA', size)
    for point, color in colors.items():
        reduced.putpixel(point, color)
    return reduced.crop(reduced.getbbox())


def snapped_cells(layout, executable, scratch):
    cells = {}
    cell_size, top = layout['cell'], layout['cellTop']
    for clip, spec in layout['clips'].items():
        frames = []
        for page, indices in enumerate(spec['canvases']):
            canvas = Image.open(RAW / f'{clip}-{page}.png').convert('RGBA')
            if canvas.size != tuple(layout['canvasSize']):
                raise ValueError(f'Unexpected canvas size in {clip}-{page}: {canvas.size}')
            for column, index in enumerate(indices):
                left = column * cell_size
                region = canvas.crop((left, top, left + cell_size, top + cell_size))
                bounds = region.getchannel('A').point(
                    lambda alpha: 255 if alpha >= ALPHA_THRESHOLD else 0
                ).getbbox()
                if bounds is None:
                    raise ValueError(f'Empty hero cell: {clip}-{index + 1}')
                cell, snapped = scratch / 'cell.png', scratch / 'snapped.png'
                region.save(cell)
                image, _ = snap(executable, cell, snapped, 32, GRID_OVERRIDES.get((clip, index)))
                raw_size = bounds[2] - bounds[0], bounds[3] - bounds[1]
                frames.append((image.crop(image.getbbox()), raw_size, spec['guideBounds'][index]))
        if len(frames) != spec['frames']:
            raise ValueError(f'Unexpected frame count for {clip}: {len(frames)}')
        cells[clip] = frames
    return cells


def place(image, center, ground, side):
    x, y = round(center - image.width / 2), ground - image.height
    if min(x, y) < 0 or max(x + image.width, ground) > side:
        raise ValueError(f'Sprite {image.size} at {(x, y)} does not fit {side}px frame')
    frame = Image.new('RGBA', (side, side))
    frame.paste(image, (x, y))
    return frame


def polish_frame(frame, clip, index):
    for left, y, pixels in TOUCH_UPS.get((clip, index), ()):
        for column, color in enumerate(pixels):
            frame.putpixel((left + column, y), INK[color])
    return frame


def review_clip(review, clip, frames):
    images = [enlarge(frame) for frame in frames]
    folder = review / 'hero'
    for index, image in enumerate(images):
        save_png(image, folder / f'{clip}-{index + 1}.png')
    save_png(enlarge(make_sheet(frames)), folder / f'{clip}-sheet.png')
    # GIF 프레임의 투명 인덱스를 동일하게 유지한다.
    palette = Image.new('P', (1, 1))
    gif_colors = [0, 0, 0] + [channel for color in PALETTE for channel in color[:3]]
    palette.putpalette(gif_colors + [0] * (768 - len(gif_colors)))
    indexed = []
    for frame in images:
        image = frame.convert('RGB').quantize(palette=palette, dither=Image.Dither.NONE)
        image.paste(0, mask=frame.getchannel('A').point(lambda alpha: 255 - alpha))
        indexed.append(image)
    indexed[0].save(folder / f'{clip}.gif', save_all=True, append_images=indexed[1:],
                    duration=round(1000/FPS[clip]), loop=0, disposal=2, transparency=0, optimize=False)


def make_sheet(frames):
    side = frames[0].height
    sheet = Image.new('RGBA', (len(frames) * side, side))
    for index, frame in enumerate(frames):
        sheet.paste(frame, (index * side, 0))
    return sheet


def build_hero(executable, review, publish):
    layout = json.loads((RAW / 'layout.json').read_text())
    old_left, old_top, old_right, _ = layout['box']
    scale = BODY_HEIGHT / ORIGINAL_BODY_HEIGHT
    guide_scale = (old_right - old_left) / layout['cell']
    side = 2 * ceil(layout['frameSize'] * scale / 2)
    guide_ground = Counter(
        box[3] for spec in layout['clips'].values() for box in spec['guideBounds']
    ).most_common(1)[0][0]
    ground = round((old_top + guide_ground * guide_scale) * scale)
    with TemporaryDirectory() as directory:
        scratch = Path(directory)
        cells = snapped_cells(layout, executable, scratch)
        anchor, _ = snap(executable, RAW / 'reference.png', scratch / 'anchor.png', 32, 24)
    anchor = anchor.crop(anchor.getbbox())
    reference = reduce_sprite(anchor, BODY_HEIGHT * anchor.width / anchor.height, BODY_HEIGHT)
    if reference.height != BODY_HEIGHT:
        raise ValueError(f'Expected a {BODY_HEIGHT}px reference, got {reference.height}px')
    save_png(enlarge(place(reference, side / 2, ground, side)), review / 'hero/reference.png')

    _, (_, idle_height), _ = cells['idle'][0]
    # 스냅 격자의 행·열 수가 달라져도 원본 좌표에서는 한 축척을 쓴다.
    artwork_scale = BODY_HEIGHT / idle_height
    for clip, poses in cells.items():
        frames = []
        for index, (image, (width, height), guide) in enumerate(poses):
            reduced = reduce_sprite(image, width * artwork_scale, height * artwork_scale,
                                    sparkle=clip == 'cast')
            guide_center = (guide[0] + guide[2]) / 2
            center = side / 2 + (old_left + guide_center * guide_scale - layout['frameSize']/2) * scale
            frame = polish_frame(place(reduced, center, ground, side), clip, index)
            _, top, _, bottom = frame.getbbox()
            if bottom != ground or (clip == 'idle' and bottom - top != BODY_HEIGHT):
                raise ValueError(f'Unexpected hero height or ground row: {clip}-{index + 1}')
            frames.append(frame)
        review_clip(review, clip, frames)
        if publish:
            path = f'hero/{clip}.png'
            save_asset(make_sheet(frames), ART / 'actors' / path, BATTLE / 'Actors' / path)
    return {'ppu': PPU, 'frameSize': side, 'ground': ground, 'palette': PALETTE_HEX}


if __name__ == '__main__':
    args = arguments('Build 24 PPU hero sprites and review images.')
    result = build_hero(args.snapper, args.review, not args.preview_only)
    print(json.dumps(result))
