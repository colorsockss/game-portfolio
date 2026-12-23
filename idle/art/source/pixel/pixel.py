"""생성 그림을 스냅하고 검수 시트와 게임 복사본을 저장하는 공통 함수."""
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

from PIL import Image, ImageDraw, ImageFont

from layout import ART

SOURCE = ART / "source/pixel"
GENERATED = SOURCE / "generated-final"
ASSETS = ART.parent / "client/Assets"
WORLD_PPU = 32


def require(condition, message):
    if not condition:
        raise ValueError(message)


def load(path):
    with Image.open(path) as image:
        return image.convert("RGBA")


def alpha_mask(image, minimum=128):
    return image.getchannel("A").point(lambda value: 255 if value >= minimum else 0)


def binary_alpha(image):
    image.putalpha(alpha_mask(image))
    clean = Image.new("RGBA", image.size)
    clean.paste(image, mask=image.getchannel("A"))
    return clean


def opaque_colors(image):
    return {f"{r:02x}{g:02x}{b:02x}" for r, g, b, a in image.getdata() if a == 255}


def remove_islands(image):
    # 대각선으로 닿는 픽셀까지 한 덩어리로 본다.
    width, height = image.size
    opaque = {index for index, alpha in enumerate(image.getchannel("A").getdata()) if alpha}
    while opaque:
        start = opaque.pop()
        component = [start]
        for index in component:
            y, x = divmod(index, width)
            for ny in range(max(0, y - 1), min(height, y + 2)):
                for nx in range(max(0, x - 1), min(width, x + 2)):
                    neighbor = ny * width + nx
                    if neighbor in opaque:
                        opaque.remove(neighbor)
                        component.append(neighbor)
        if len(component) < 4:
            for index in component:
                y, x = divmod(index, width)
                image.putpixel((x, y), (0, 0, 0, 0))
    return image


def snap(executable, path, target, pixel_size, colors, palette=(), *, natural_measurement=False):
    command = [executable, path, target, str(colors)]
    if pixel_size is not None:
        command.extend(("--pixel-size", str(pixel_size)))
    if palette:
        command.extend(("--palette", ",".join(palette)))
    result = subprocess.run(command, capture_output=True, text=True)
    require(result.returncode == 0, f"Pixel Snapper failed for {path}: {result.stderr or result.stdout}")
    if natural_measurement:
        match = re.search(r"Pixel size: ([\d.]+)px \(auto-detected\)", result.stdout)
        require(match is not None, f"Missing natural pixel size for {path}")
        return binary_alpha(load(target)), float(match[1])
    image = binary_alpha(load(target))
    actual = opaque_colors(image)
    require(0 < len(actual) <= colors, f"Unexpected palette size for {path}: {len(actual)}")
    require(not palette or actual <= set(palette), f"Unexpected colors for {path}")
    return image


def crop_cell(image, index, cols, rows):
    row, col = divmod(index, cols)
    return image.crop((round(col * image.width / cols), round(row * image.height / rows),
                       round((col + 1) * image.width / cols), round((row + 1) * image.height / rows)))


def save_atomic(image, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=path.parent) as directory:
        temporary = Path(directory) / path.name
        image.save(temporary, format="PNG")
        temporary.replace(path)


def review_sheet(rows, path, scale=4):
    # 프레임을 정수배로 확대하고 줄 사이에 이름을 쓴다.
    font = ImageFont.load_default()

    def cell_width(label, image):
        return max(int(font.getlength(label)) + 1, image.width * scale) + 8

    width = max(sum(cell_width(label, img) for label, img in row) for row in rows) + 8
    height = sum(max(img.height for _, img in row) * scale + 24 for row in rows) + 8
    sheet = Image.new("RGBA", (width, height), "#3a4057")
    draw = ImageDraw.Draw(sheet)
    y = 8
    for row in rows:
        x = 8
        for label, image in row:
            draw.text((x, y), label, fill="white", font=font)
            large = image.resize((image.width * scale, image.height * scale), Image.Resampling.NEAREST)
            sheet.alpha_composite(large, (x, y + 16))
            x += cell_width(label, image)
        y += max(img.height for _, img in row) * scale + 24
    save_atomic(sheet, path)


def proportional_crop(image, box, source_size):
    """기준 캔버스의 좌표를 실제 캔버스에 비례해 대응시킨다."""
    return image.crop(tuple(round(edge * image.size[i % 2] / source_size[i % 2])
                            for i, edge in enumerate(box)))


def save_artwork(image, source, asset=None):
    save_atomic(image, source)
    if asset is not None:
        save_atomic(image, asset)
