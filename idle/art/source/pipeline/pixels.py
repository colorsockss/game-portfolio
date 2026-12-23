"""Pillow로 원본의 격자, 팔레트와 알파를 정리한다."""

from collections import Counter, deque
from functools import lru_cache
from math import cos, pi, sin, sqrt

from PIL import Image


CLEAR = (0, 0, 0, 0)
CROSS = ((0, -1), (-1, 0), (1, 0), (0, 1))
AROUND = CROSS + ((-1, -1), (1, -1), (-1, 1), (1, 1))


def binary(image, alpha=128):
    result = image.convert("RGBA")
    result.putdata([(*rgba[:3], 255) if rgba[3] >= alpha else CLEAR
                    for rgba in result.getdata()])
    return result


def edge_profiles(image):
    """배경 픽셀의 RGB는 버리고 방향마다 색과 알파의 경계 강도를 모은다."""
    width, height = image.size
    columns, rows = [0] * width, [0] * height
    pixels = image.load()
    for y in range(height):
        for x in range(width):
            color = pixels[x, y]
            for there, profile, index in ((pixels[x - 1, y] if x else color, columns, x),
                                          (pixels[x, y - 1] if y else color, rows, y)):
                distance = sum(abs(a - b) for a, b in zip(color, there))
                profile[index] += max(0, distance - 28)
    return columns, rows


def axis_grid(profile, requested, fixed=False):
    total = sum(profile)
    if not total:
        return requested, 0, 0.0

    best = None
    periods = [requested] if fixed else range(max(1, round(requested * .8)),
                                               round(requested * 1.25) + 1)
    for period in periods:
        folded = [0] * period
        for index, weight in enumerate(profile):
            folded[index % period] += weight
        real = sum(weight * cos(2 * pi * phase / period) for phase, weight in enumerate(folded))
        imag = sum(weight * sin(2 * pi * phase / period) for phase, weight in enumerate(folded))
        strength = (real * real + imag * imag) ** .5 / total
        phase = max(range(period), key=lambda pos: (2 * folded[pos]
                    + folded[(pos - 1) % period] + folded[(pos + 1) % period], folded[pos], -pos))
        score = strength - .12 * abs(period - requested) / requested
        candidate = (score, -abs(period - requested), -period, -phase, strength)
        best = candidate if best is None else max(best, candidate)
    return -best[2], -best[3], round(best[4], 4)


def majority_grid(image, step, phase=(0, 0)):
    """완전한 블록과 영상 경계의 일부 블록을 모두 표결한다."""
    step_x, step_y = step
    x_start, y_start = (offset - stride if offset else 0
                        for offset, stride in zip(phase, step))
    xs = range(x_start, image.width, step_x)
    ys = range(y_start, image.height, step_y)
    result = Image.new("RGBA", (len(xs), len(ys)))
    source = image.load()
    output = result.load()
    for row, top in enumerate(ys):
        for column, left in enumerate(xs):
            x0, x1 = max(0, left), min(image.width, left + step_x)
            y0, y1 = max(0, top), min(image.height, top + step_y)
            counts = Counter(source[x, y] for y in range(y0, y1) for x in range(x0, x1))
            transparent = counts.pop(CLEAR, 0)
            if 2 * transparent >= (x1 - x0) * (y1 - y0):
                continue
            center = source[(x0 + x1 - 1) // 2, (y0 + y1 - 1) // 2]
            output[column, row] = max(counts, key=lambda color: (counts[color], color == center, color))
    return result


def snap(image, scale, phase=None, fixed=False):
    image = binary(image)
    grid = [axis_grid(profile, scale, fixed) for profile in edge_profiles(image)]
    steps = [axis[0] for axis in grid]
    phases = list(phase) if phase is not None else [axis[1] for axis in grid]
    if any(not 0 <= offset < stride for offset, stride in zip(phases, steps)):
        raise ValueError("Phase must be inside the grid period")
    return majority_grid(image, steps, phases), {
        "step": steps, "phase": phases, "axis_coherence": [axis[2] for axis in grid],
    }


def rgba(hex_color):
    hex_color = hex_color.removeprefix("#")
    if len(hex_color) != 6:
        raise ValueError(f"Expected a six-digit RGB color, got {hex_color}")
    return (*(int(hex_color[index:index + 2], 16) for index in (0, 2, 4)), 255)


@lru_cache(maxsize=4096)
def lab(rgb):
    linear = [value / 12.92 if value <= .04045 else ((value + .055) / 1.055) ** 2.4
              for value in (channel / 255 for channel in rgb)]
    r, g, b = linear
    xyz = ((.4124564 * r + .3575761 * g + .1804375 * b) / .95047,
           .2126729 * r + .7151522 * g + .0721750 * b,
           (.0193339 * r + .1191920 * g + .9503041 * b) / 1.08883)
    x, y, z = [value ** (1 / 3) if value > (6 / 29) ** 3 else value / (3 * (6 / 29) ** 2) + 4 / 29
               for value in xyz]
    return (116 * y - 16, 500 * (x - y), 200 * (y - z))


def palette_lock(image, palette, limit=20):
    if not palette or len(set(palette)) != len(palette):
        raise ValueError("Palette must contain distinct RGB colors")
    pixels = list(image.getdata())
    source_colors = Counter(color for color in pixels if color[3])
    mapping, distant = {}, {}
    max_distance = 0.0
    for color, count in source_colors.items():
        source_lab = lab(color[:3])
        distance, index = min((sum((a - b) ** 2 for a, b in zip(source_lab, lab(target[:3]))), index)
                              for index, target in enumerate(palette))
        distance = sqrt(distance)
        mapping[color] = palette[index]
        if distance > limit:
            key = "#" + "".join(f"{channel:02x}" for channel in color[:3])
            distant[key] = {"pixels": count, "delta_e": round(distance, 2)}
        max_distance = max(max_distance, distance)
    result = Image.new("RGBA", image.size)
    result.putdata([mapping.get(color, CLEAR) for color in pixels])
    far_colors = {rgba(color) for color in distant}
    far_pixels = [[index % image.width, index // image.width]
                  for index, color in enumerate(pixels) if color in far_colors]
    return result, {"opaque": sum(source_colors.values()), "far": sum(d["pixels"] for d in distant.values()),
                    "max_delta_e": round(max_distance, 2), "far_colors": distant,
                    "far_pixels": far_pixels}


def components(points, neighbors=AROUND):
    remaining = set(points)
    while remaining:
        start = min(remaining, key=lambda p: (p[1], p[0]))
        remaining.remove(start)
        queue = deque([start])
        component = [start]
        while queue:
            x, y = queue.popleft()
            for dx, dy in neighbors:
                point = x + dx, y + dy
                if point in remaining:
                    remaining.remove(point)
                    component.append(point)
                    queue.append(point)
        yield component


def silhouette(image):
    return {(x, y) for y in range(image.height) for x in range(image.width)
            if image.getpixel((x, y))[3]}


def cleanup(image, outline=None, speck_size=2, pinhole_size=1):
    """반투명, 작은 조각, 닫힌 구멍을 제거하고 필요하면 안쪽 가장자리를 칠한다."""
    result = binary(image)
    body = silhouette(result)
    pixels = result.load()
    removed = filled = 0
    for component in components(body):
        if len(component) <= speck_size:
            removed += len(component)
            body.difference_update(component)
            for point in component:
                pixels[point] = CLEAR
    background = {(x, y) for y in range(result.height) for x in range(result.width)} - body
    for component in components(background, CROSS):
        if (len(component) > pinhole_size or any(x in (0, result.width - 1)
                or y in (0, result.height - 1) for x, y in component)):
            continue
        votes = Counter(pixels[x + dx, y + dy] for x, y in component for dx, dy in CROSS
                        if (x + dx, y + dy) in body)
        if votes:
            color = votes.most_common(1)[0][0]
            for point in component:
                pixels[point] = color
            body.update(component)
            filled += len(component)
    if outline:
        for x, y in body:
            if any((x + dx, y + dy) not in body for dx, dy in CROSS):
                pixels[x, y] = outline
    return result, {"removed_specks": removed, "filled_pinholes": filled}


def translate(image, size, dx, dy):
    bounds = image.getchannel("A").getbbox()
    if bounds and (bounds[0] + dx < 0 or bounds[1] + dy < 0
                   or bounds[2] + dx > size[0] or bounds[3] + dy > size[1]):
        raise ValueError(f"Translation {(dx, dy)} clips bounding box {bounds} in {size}")
    result = Image.new("RGBA", size)
    result.paste(image, (dx, dy))
    return result


def scale2x(image):
    """이웃의 연속된 색면을 이용해 대각선을 두 배 격자에 이어 준다."""
    image = binary(image)
    result = Image.new("RGBA", (2 * image.width, 2 * image.height))
    pixels, output = image.load(), result.load()
    for y in range(image.height):
        for x in range(image.width):
            center = pixels[x, y]
            top, bottom = pixels[x, max(y - 1, 0)], pixels[x, min(y + 1, image.height - 1)]
            left, right = pixels[max(x - 1, 0), y], pixels[min(x + 1, image.width - 1), y]
            for index, (horizontal, vertical) in enumerate(((left, top), (right, top),
                                                             (left, bottom), (right, bottom))):
                output[2 * x + index % 2, 2 * y + index // 2] = (
                    horizontal if top != bottom and left != right and horizontal == vertical else center)
    return result


def rotate_weapon(image, angle, grip):
    """손잡이 좌표를 셀 중앙에 두고 Scale2x 3회, 회전, 8픽셀 표결을 한다."""
    center = (image.width // 2, image.height // 2)
    margin = image.width + image.height
    padded_size = (image.width + 2 * margin, image.height + 2 * margin)
    pivot = (center[0] + margin, center[1] + margin)
    working = translate(image, padded_size, pivot[0] - grip[0], pivot[1] - grip[1])
    for _ in range(3):
        working = scale2x(working)
    working = working.rotate(angle, resample=Image.Resampling.NEAREST,
                             center=(8 * pivot[0] + 4, 8 * pivot[1] + 4))
    return majority_grid(working, (8, 8)), pivot
