"""초원 배경과 배우를 네이티브 픽셀 격자에서 합성한다.

    python3 idle/art/source/app-icon/compose.py idle/art idle/client/Assets/AppIcon
"""
import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image, ImageOps


def load(path: Path) -> Image.Image:
    with Image.open(path) as image:
        return image.convert("RGBA")


def enlarge(image: Image.Image, factor: int) -> Image.Image:
    return image.resize((image.width * factor, image.height * factor), Image.Resampling.NEAREST)


def idle_frame(art: Path, actor: str) -> Image.Image:
    sheet = load(art / "actors" / actor / "idle.png")
    frame = sheet.crop((0, 0, sheet.height, sheet.height))
    return frame.crop(frame.getbbox())


def background(art: Path) -> Image.Image:
    folder = art / "backgrounds"
    far = load(folder / "meadow_far.png")
    near = load(folder / "meadow_near.png")
    horizon = near.getbbox()[1]
    top = horizon - 131

    def crop(layer, offset):
        left = min(max(0, (layer.width - 216) // 2 + offset), layer.width - 216)
        return layer.crop((left, top, left + 216, top + 216))

    # 나무와 꽃이 전경의 세 배우 실루엣을 가리지 않는 구간을 고른다.
    return Image.alpha_composite(crop(far, 42), crop(near, 32))


def foreground(art: Path) -> Image.Image:
    image = Image.new("RGBA", (216, 216))
    # 드래곤과 슬라임은 용사를 보도록 좌우를 뒤집는다.
    for actor, center, bottom, flip in (
        ("fire_dragon", 115, 111, True),
        ("green_slime", 125, 144, True),
        ("hero", 86, 145, False),
    ):
        sprite = idle_frame(art, actor)
        # 용은 두 픽셀마다 하나를 고르고 슬라임은 두 배로 키워 아이콘의 안전 영역에 담는다.
        if actor == "fire_dragon":
            width = (sprite.width + 1) // 2
            height = (sprite.height + 1) // 2
            sprite = sprite.crop((0, 0, width * 2, height * 2))
            sprite = sprite.resize((width, height), Image.Resampling.NEAREST)
        elif actor == "green_slime":
            sprite = enlarge(sprite, 2)
        if flip:
            sprite = ImageOps.mirror(sprite)
        image.alpha_composite(sprite, (center - sprite.width // 2, bottom - sprite.height))
    return image


def main():
    parser = argparse.ArgumentParser(description="Compose the full and adaptive app icons.")
    parser.add_argument("art", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    bg = background(args.art)
    fg = foreground(args.art)
    if bg.getchannel("A").getextrema() != (255, 255) or set(fg.getchannel("A").getdata()) != {0, 255}:
        raise ValueError("App icon layers must have an opaque background and binary-alpha foreground")
    if any((x + 0.5 - 108) ** 2 + (y + 0.5 - 108) ** 2 > 66 ** 2
           for y in range(fg.height) for x in range(fg.width) if fg.getpixel((x, y))[3]):
        raise ValueError("App icon character outside the adaptive icon safe circle")
    # 적응형 아이콘은 108dp 중 가운데 72dp가 보인다.
    full = (44, 44, 172, 172)
    images = {
        "icon.png": enlarge(Image.alpha_composite(bg, fg).crop(full).convert("RGB"), 8),
        "adaptive-background.png": enlarge(bg.convert("RGB"), 2),
        "adaptive-foreground.png": enlarge(fg, 2),
    }
    args.out.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=args.out) as directory:
        for name, image in images.items():
            temp = Path(directory) / name
            image.save(temp)
            temp.replace(args.out / name)


if __name__ == "__main__":
    main()
