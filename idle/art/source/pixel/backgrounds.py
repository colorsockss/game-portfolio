"""스테이지별 생성 키트의 하늘, 풍경, 소품, 땅으로 32 PPU 배경을 조립한다."""
from collections import Counter
from functools import lru_cache
import math
import random

from PIL import Image, ImageDraw, ImageOps

from layout import ARCHIVE
from pixel import (ART, ASSETS, GENERATED, WORLD_PPU, crop_cell, load, opaque_colors,
                   remove_islands, require, review_sheet, save_artwork, snap)

HEIGHT = 14 * WORLD_PPU
MIN_WIDTH = 256
MIN_NEAR_WIDTH = 576
MID_PROP_GAP = 20
NEAR_PROP_GAP = 8
NEAR_PROP_DEPTH = 18
PIECES = ("far", "mid", "props", "ground", "sky")


def horizon_row(stage):
    # 이전 평면 원경에서 평평한 바닥색이 화면 폭의 95%를 차지하기 시작하는 행을 쓴다.
    path = ART / "source/backgrounds" / ARCHIVE / f"{stage}_far.png"
    if not path.is_file():
        return round(0.385 * HEIGHT)
    far = load(path)
    floor = Counter(far.crop((0, far.height - 1, far.width, far.height)).getdata()).most_common(1)[0][0]
    start, end = far.height * 3 // 10, far.height // 2
    level = [sum(pixel == floor for pixel in far.crop((0, row, far.width, row + 1)).getdata()) / far.width
             for row in range(start, end)]
    return next((round((start + i) * HEIGHT / far.height) for i in range(len(level) - 4)
                 if min(level[i:i + 5]) >= 0.95), round(0.385 * HEIGHT))


def components(image, minimum):
    """서로 닿는 픽셀들을 투명 여백이 없는 별도 스프라이트로 자른다."""
    width, height = image.size
    remaining = {i for i, value in enumerate(image.getchannel("A").getdata()) if value}
    pieces = []
    while remaining:
        group = [min(remaining)]
        remaining.remove(group[0])
        for index in group:
            y, x = divmod(index, width)
            for row in range(max(0, y - 1), min(height, y + 2)):
                for col in range(max(0, x - 1), min(width, x + 2)):
                    neighbor = row * width + col
                    if neighbor in remaining:
                        remaining.remove(neighbor)
                        group.append(neighbor)
        if len(group) >= minimum:
            xs = [index % width for index in group]
            ys = [index // width for index in group]
            sprite = Image.new("RGBA", (max(xs) - min(xs) + 1, max(ys) - min(ys) + 1))
            for x, y in zip(xs, ys):
                sprite.putpixel((x - min(xs), y - min(ys)), image.getpixel((x, y)))
            pieces.append((len(group), sprite))
    return [sprite for _, sprite in sorted(pieces, key=lambda piece: -piece[0])]


def trimmed(image):
    bounds = image.getbbox()
    require(bounds is not None, "Empty background piece")
    return image.crop(bounds)


def close_far_strip(image):
    """같은 방향으로 이어지는 열을 찾아 겹치고, 그 중앙 구간을 원본 팔레트로 섞는다."""
    band = 6
    search = image.width // 6
    columns = [tuple(image.crop((x, 0, x + 1, image.height)).getdata())
               for x in range(image.width)]
    tops = [next((i for i, pixel in enumerate(column) if pixel[3]), image.height)
            for column in columns]

    @lru_cache(maxsize=None)
    def column_cost(a, b):
        # 투명 경계의 높이뿐 아니라 바로 옆 열로 이어지는 방향도 비교한다.
        color_delta = sum(sum(abs(p - q) for p, q in zip(left[:3], right[:3]))
                          for left, right in zip(columns[a], columns[b]) if left[3] and right[3])
        return 900 * abs(tops[a] - tops[b]) + color_delta

    def cost(left, right):
        # 겹친 구간 자체와 그 앞뒤의 접속부를 함께 비교한다.
        edge_delta = 2 * column_cost(right - 1, right) + column_cost(left + band - 1, left + band)
        return (sum(column_cost(left + i, right + i) for i in range(band)) + edge_delta +
                (left + image.width - right - band) * image.height * 3)

    left, right = min(((a, image.width - band - b)
                       for a in range(search + 1)
                       for b in range(search + 1)), key=lambda pair: cost(*pair))
    strip = image.crop((left, 0, right, image.height))
    palette = sorted({pixel for column in columns for pixel in column if pixel[3]})

    @lru_cache(maxsize=None)
    def mix(old, new, step):
        if old[3] != new[3]:
            return new if step * 2 >= band else old
        if not old[3]:
            return old
        rgb = [(a * (band - step) + b * step) / band for a, b in zip(old[:3], new[:3])]
        return min(palette, key=lambda color: sum((a - b) ** 2 for a, b in zip(color, rgb)))

    for i in range(band):
        for y, (old, new) in enumerate(zip(columns[right + i], columns[left + i])):
            strip.putpixel((i, y), mix(old, new, i + 1))
    return strip


def join_horizontal(image, band):
    """끝 열을 맞추고 이음매에 쓰는 색도 조각의 팔레트에서 고른다."""
    source = image.copy()
    colors = sorted({pixel for pixel in source.getdata() if pixel[3]})

    @lru_cache(maxsize=None)
    def palette_color(color):
        return min(colors, key=lambda candidate: sum((a - b) ** 2 for a, b in zip(color, candidate)))

    band = min(band, image.width // 2)
    for y in range(image.height):
        left_color = source.getpixel((0, y))
        right_color = source.getpixel((image.width - 1, y))
        if left_color[3] == right_color[3]:
            seam = tuple(round((a + b) / 2) for a, b in zip(left_color, right_color))
        else:
            seam = left_color if left_color[3] else right_color
        for offset in range(band):
            weight = offset / band
            for x in (offset, image.width - 1 - offset):
                color = source.getpixel((x, y))
                if offset == 0:
                    result = seam
                elif color[3] == seam[3]:
                    result = tuple(round(a + (b - a) * weight) for a, b in zip(seam, color))
                else:
                    result = seam if weight < 0.5 else color
                image.putpixel((x, y), palette_color(result) if result[3] else (0, 0, 0, 0))
    return image


def sides_match(image):
    return image.crop((0, 0, 1, image.height)).tobytes() == image.crop(
        (image.width - 1, 0, image.width, image.height)).tobytes()


def strip_join_delta(strip):
    columns = [strip.crop((x, 0, x + 1, strip.height)).tobytes() for x in range(strip.width)]
    # 같은 열을 복제하는 대신, 경계를 넘을 때의 변화량을 보통 열 사이의 변화량과 비교한다.
    deltas = [sum(abs(a - b) for a, b in zip(columns[x - 1], column)) / len(column)
              for x, column in enumerate(columns)]
    interior = sorted(deltas[1:])
    return {"wrap": round(deltas[0], 2), "interior_p95": round(interior[round(0.95 * (len(interior) - 1))], 2)}


def wrap(layer, sprite, x, y):
    left = x % layer.width
    layer.alpha_composite(sprite, (left, y))
    if left + sprite.width > layer.width:
        layer.alpha_composite(sprite, (left - layer.width, y))


def spaced_props(props, width, gap, rng):
    """최소 여백을 확보하고, 남은 폭만 시드에 따라 서로 다른 간격으로 나눈다."""
    slack = width - sum(prop.width + gap for prop in props)
    require(slack >= 0, "Props do not fit the requested tile and gap")
    weights = [rng.randint(1, 6) for _ in props]
    total_weight = sum(weights)
    left = rng.randrange(width)
    positions = []
    for prop, weight in zip(props, weights):
        positions.append((left % width, prop))
        left += prop.width + gap + slack * weight // total_weight
    return positions


def check_prop_gaps(positions, width, gap, stage):
    ordered = sorted(positions, key=lambda item: item[0])
    starts = [x for x, _ in ordered]
    ends = [x + prop.width for x, prop in ordered]
    next_starts = starts[1:] + [starts[0] + width]
    require(all(start - end >= gap for start, end in zip(next_starts, ends)),
            f"Scenery props overlap or crowd the seam: {stage}")


def sky_bands(width, horizon, colors):
    sky = Image.new("RGBA", (width, HEIGHT), colors[-1])
    draw = ImageDraw.Draw(sky)
    for i, color in enumerate(colors):
        top = round(i * horizon / len(colors))
        end = round((i + 1) * horizon / len(colors))
        draw.rectangle((0, top, width - 1, end - 1), fill=color)
        if i:
            # 위·아래 혼합 밀도를 달리한 두 행을 이어 하늘 띠의 경계를 부드럽게 한다.
            for x in range(width):
                phase = (x * round(width / 4) * 4 // width) % 4
                if phase == 2:
                    draw.point((x, top - 1), fill=color)
                if phase == 0:
                    draw.point((x, top), fill=colors[i - 1])
    return sky


def stage_layers(executable, temporary, directory, outputs):
    stage = directory.name
    rng = random.Random(stage)
    horizon = horizon_row(stage)
    grids = {}
    snapped = {}
    for name in PIECES:
        snapped[name], grids[name] = snap(executable, directory / f"{name}.png", temporary, None, 40,
                                          natural_measurement=True)
    # 자연 격자 중 가장 큰 값을 택해 원본 픽셀을 쪼개지 않는다.
    pixel_size = max(grids.values())
    for name in PIECES:
        if grids[name] != pixel_size or name == "ground":
            colors = 3 if name == "ground" else 40
            snapped[name] = snap(executable, directory / f"{name}.png", temporary, pixel_size, colors)
    sky_colors = (directory / "palette.txt").read_text().split()
    require(3 <= len(sky_colors) <= 6, f"Expected 3–6 sky bands: {stage}")
    strip = close_far_strip(trimmed(remove_islands(snapped["far"])))
    ground = snapped["ground"]
    require(ground.getchannel("A").getextrema() == (255, 255), f"Ground must be opaque: {stage}")
    ground = join_horizontal(join_horizontal(ground, 3).transpose(Image.Transpose.TRANSPOSE), 3)
    ground = ground.transpose(Image.Transpose.TRANSPOSE)
    require(sides_match(ground) and sides_match(ground.transpose(Image.Transpose.TRANSPOSE)),
            f"Ground tile edges differ: {stage}")

    far_width = strip.width * math.ceil(MIN_WIDTH / strip.width)
    near_width = ground.width * math.ceil(MIN_NEAR_WIDTH / ground.width)
    far = sky_bands(far_width, horizon, sky_colors)
    near = Image.new("RGBA", (near_width, HEIGHT))
    sky = components(snapped["sky"], 4)
    mid = components(snapped["mid"], 25)[:4]
    props = [cell.crop(bounds) for i in range(8)
             if (bounds := (cell := remove_islands(crop_cell(snapped["props"], i, 4, 2))).getbbox())]
    require(len(mid) >= 2 and len(props) == 8 and sky, f"Missing scenery pieces: {stage}")

    for i, detail in enumerate(sky):
        x = i * far_width // len(sky) + rng.randint(-12, 12)
        y = rng.randint(horizon // 9, max(horizon // 9, horizon - strip.height - detail.height // 2))
        wrap(far, detail, x, y)
    for x in range(0, far.width, strip.width):
        far.alpha_composite(strip, (x, horizon - strip.height))
    mid_rng = random.Random(f"{stage}:mid")
    if stage in {"snow", "lava"}:
        # 큰 소품 두 개로 먼 능선의 반복점을 가리고, 나머지는 그 사이에서 간격을 확보한다.
        joins = (0, (far_width // strip.width // 2) * strip.width, 3 * far_width // 4)
        mid_positions = [((join - prop.width // 2 + mid_rng.randint(-4, 4)) % far_width, prop)
                         for join, prop in zip(joins, mid)]
    else:
        if stage == "fortress":
            # 원경에 아치가 이미 있으므로 횃불 기둥과 깃발을 쓴다.
            mid = mid[1:] * 2
        elif stage == "camp":
            # 울타리는 원경에 있고, 그 앞에는 두 종류의 천막을 둔다.
            mid = mid[:2]
        mid_positions = spaced_props(mid, far_width, MID_PROP_GAP, mid_rng)
    check_prop_gaps(mid_positions, far_width, MID_PROP_GAP, stage)
    for x, prop in mid_positions:
        hanging = (stage == "lava" and prop is mid[2]) or (stage == "fortress" and prop is mid[1])
        y = 0 if stage == "lava" and hanging else horizon - prop.height - (16 if hanging else 0)
        wrap(far, prop, x, y)
    for y in range(horizon, HEIGHT, ground.height):
        for x in range(0, near.width, ground.width):
            near.paste(ground, (x, y))
    small_props = [prop for prop in props if prop.height <= NEAR_PROP_DEPTH]
    near_rng = random.Random(f"{stage}:near")
    chosen = []
    available = []
    count = near_width // 48
    for i in range(count):
        if not available:
            available = small_props.copy()
        excluded = chosen[-1:] + (chosen[:1] if i == count - 1 else [])
        choices = [prop for prop in available if prop not in excluded]
        if not choices:
            choices = [prop for prop in small_props if prop not in excluded]
        prop = near_rng.choice(choices)
        chosen.append(prop)
        if prop in available:
            available.remove(prop)
    near_positions = spaced_props(chosen, near_width, NEAR_PROP_GAP, near_rng)
    check_prop_gaps(near_positions, near_width, NEAR_PROP_GAP, stage)
    for x, prop in near_positions:
        # 무대 중앙 피벗에서 가장 뒤쪽 전투 줄은 y=0.9다. 소품 띠 끝은 그보다 높다.
        y = horizon + near_rng.randint(0, NEAR_PROP_DEPTH - prop.height)
        require(y + prop.height <= HEIGHT // 2 - math.ceil(0.9 * WORLD_PPU),
                f"Near prop reaches the battle lanes: {stage}")
        wrap(near, prop, x, y)

    require(far.getchannel("A").getextrema() == (255, 255), f"Transparent far layer: {stage}")
    require(near.getchannel("A").tobytes() == b"\x00" * (near.width * horizon) +
            b"\xff" * (near.width * (HEIGHT - horizon)), f"Incorrect near horizon: {stage}")

    layers = {}
    for name, layer, period in (("far", far, strip.width), ("near", near, ground.width)):
        require(layer.width >= MIN_WIDTH and layer.width % period == 0,
                f"Layer does not tile: {stage}/{name}")
        file = f"{stage}_{name}.png"
        outputs[ART / "backgrounds" / file] = (layer, ASSETS / "Battle/Backgrounds" / name.title() / f"{stage}.png")
        # 경계에 걸친 소품은 양쪽에 이어 그려지므로 최종 열의 픽셀은 서로 다를 수 있다.
        edge_delta = sum(layer.getpixel((0, y)) != layer.getpixel((layer.width - 1, y))
                         for y in range(HEIGHT))
        layers[name] = {"size": layer.size, "repeat_width": period,
                        "wrapped_edge_pixel_differences": edge_delta,
                        "palette_size": len(opaque_colors(layer)),
                        "alpha": sorted(set(layer.getchannel("A").getdata()))}
    layers["far"]["strip_join_rgba_delta"] = strip_join_delta(strip)
    return {"horizon": horizon, "pixels_per_unit": WORLD_PPU, "natural_grids": grids,
            "pixel_size": pixel_size, "snapped_sizes": {name: image.size for name, image in snapped.items()},
            "pieces": {"far": 1, "mid": len(mid_positions), "props": len(near_positions),
                       "ground": 1, "sky": len(sky)},
            "prop_minimum_gaps": {"mid": MID_PROP_GAP, "near": NEAR_PROP_GAP},
            "near_prop_rows": [horizon, horizon + NEAR_PROP_DEPTH],
            "ground_tile_size": ground.size, "ground_edges_match": True, "sky_palette": sky_colors,
            "layers": layers}


def build_backgrounds(executable, temporary, outputs):
    return {directory.name: stage_layers(executable, temporary, directory, outputs)
            for directory in sorted((GENERATED / "backgrounds").iterdir()) if directory.is_dir()}


def tile_window(layer, width, height, center, top):
    window = Image.new("RGBA", (width, height))
    start = (width // 2 - center) % layer.width
    for x in range(start - layer.width, width, layer.width):
        window.paste(layer.crop((0, top, layer.width, top + height)), (x, 0))
    return window


def review_stages(review, outputs, stages):
    # CameraFraming의 기준 화면은 폭 180 art px, 오른쪽 x=2.25, 배우 무리 중심 y=0.45다.
    width, height = 180, 200
    left = round(2.25 * WORLD_PPU) - width
    top = HEIGHT // 2 - round(0.45 * WORLD_PPU) - height // 2
    # battle.ts의 영웅 자리와 적의 가장 뒤·앞 줄. 적의 x는 접근 중인 예시다.
    placement = (("fire_dragon", 0.68, 0.9, True), ("hero", -2, 0, False),
                 ("goblin_scout", -0.15, -0.9, True))
    for stage, info in stages.items():
        far, near = (outputs[ART / "backgrounds" / f"{stage}_{name}.png"][0] for name in ("far", "near"))
        horizon = info["horizon"]
        scene = Image.alpha_composite(
            tile_window(far, width, height, far.width // 2 + left + width // 2, top),
            tile_window(near, width, height, near.width // 2 + left + width // 2, top))
        for actor, x, y, flip in placement:
            idle = outputs[ART / "actors" / actor / "idle.png"][0]
            frame = idle.crop((0, 0, idle.height, idle.height))
            if flip:
                frame = ImageOps.mirror(frame)
            # ActorArt가 쓰는 프레임 가운데 피벗에서 실제 발 위치까지의 여백도 보존한다.
            scene.alpha_composite(frame, (round(x * WORLD_PPU) - left - frame.width // 2,
                                           HEIGHT // 2 - round(y * WORLD_PPU) - top - frame.height // 2))
        review_sheet([[(f"{stage} / lanes: +0.9, 0, -0.9", scene)]], review / f"stage-{stage}.png", scale=6)
        save_artwork(scene.resize((width * 6, height * 6), Image.Resampling.NEAREST),
                     review / f"stage-{stage}-actors.png")
        panorama_width = far.width + 120
        panorama_top = horizon - 110
        seams = Image.alpha_composite(
            tile_window(far, panorama_width, 146, far.width // 2, panorama_top),
            tile_window(near, panorama_width, 146, near.width // 2, panorama_top))
        review_sheet([[("far loop and internal joins", seams)]], review / f"stage-{stage}-seams.png", scale=3)
