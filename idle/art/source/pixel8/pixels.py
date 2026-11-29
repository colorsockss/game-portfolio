"""24 PPU 원본을 격자에 맞추고 PNG를 저장한다."""
import argparse
import os
import re
import subprocess
from pathlib import Path
from tempfile import NamedTemporaryFile

from PIL import Image

SOURCE = Path(__file__).resolve().parent
ART = SOURCE.parent.parent
BATTLE = ART.parent / 'client/Assets/Battle'
PPU = 24
TRANSPARENT = (0, 0, 0, 0)
ALPHA_THRESHOLD = 128
NEAREST = Image.Resampling.NEAREST
CARDINAL = ((-1, 0), (1, 0), (0, -1), (0, 1))
DIAGONAL = ((-1, -1), (1, -1), (-1, 1), (1, 1))


def arguments(description):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('--snapper', required=True, type=Path, metavar='EXE')
    parser.add_argument('--review', required=True, type=Path, metavar='DIR')
    parser.add_argument('--preview-only', action='store_true')
    return parser.parse_args()


def snap(executable, source, destination, colors, pixel_size=None):
    command = [str(executable.resolve()), str(source), str(destination), str(colors)]
    if pixel_size is not None:
        command.extend(('--pixel-size', str(pixel_size)))
    result = subprocess.run(command, check=True, capture_output=True, text=True)
    match = re.search(r'Pixel size: ([\d.]+)px', result.stdout)
    if match is None:
        raise ValueError(f'Snapper did not report a pixel size for {source}')
    return binary_alpha(Image.open(destination).convert('RGBA')), float(match[1])


def binary_alpha(image):
    output = Image.new('RGBA', image.size)
    output.putdata([
        (r, g, b, 255) if alpha >= ALPHA_THRESHOLD else TRANSPARENT
        for r, g, b, alpha in image.getdata()
    ])
    return output


def silhouette(image):
    return {
        (x, y)
        for y in range(image.height)
        for x in range(image.width)
        if image.getpixel((x, y))[3]
    }


def components(points, neighbors=CARDINAL + DIAGONAL):
    pending = set(points)
    groups = []
    while pending:
        start = min(pending)
        pending.remove(start)
        group = {start}
        queue = [start]
        for x, y in queue:
            for dx, dy in neighbors:
                point = (x + dx, y + dy)
                if point in pending:
                    pending.remove(point)
                    group.add(point)
                    queue.append(point)
        groups.append(group)
    return sorted(groups, key=len, reverse=True)


def save_png(image, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    # 에디터가 감시하는 PNG에 미완성 파일이 보이지 않도록 같은 폴더에서 교체한다.
    with NamedTemporaryFile(dir=path.parent, prefix='.', suffix='.tmp', delete=False) as temporary:
        scratch = Path(temporary.name)
    try:
        image.save(scratch, format='PNG')
        scratch.chmod(0o644)
        os.replace(scratch, path)
    finally:
        scratch.unlink(missing_ok=True)


def save_asset(image, art_path, unity_path):
    save_png(image, art_path)
    # Pillow로 저장한 결과를 양쪽에서 바이트 단위로 같게 유지한다.
    save_png(image, unity_path)


def enlarge(image, scale=8):
    return image.resize((image.width * scale, image.height * scale), NEAREST)
