"""게임의 배경과 배우를 한 픽셀 격자에서 합성한다. 용은 배경층에 두어 마스크에 잘려도 된다.

    python3 idle/art/source/app-icon/compose.py idle/art idle/client/Assets/AppIcon
"""
import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image, ImageOps

GRID = 72  # 적응형 아이콘 한 변(108dp)의 칸 수
VISIBLE = 48  # 그 가운데 72dp. 원형 마스크의 지름이기도 하다.
SAFE = 22  # 어떤 마스크에도 잘리지 않는 반지름(33dp)
HERO_FRAME = 1  # 검을 들고 뛰어드는 공격 프레임


def load(path: Path) -> Image.Image:
    with Image.open(path) as image:
        return image.convert("RGBA")


def enlarge(image: Image.Image, factor: int) -> Image.Image:
    return image.resize((image.width * factor, image.height * factor), Image.Resampling.NEAREST)


def background(art: Path) -> Image.Image:
    box = (8, 30, 8 + GRID, 30 + GRID)
    image = load(art / "backgrounds/lava_far.png").crop(box)
    image.alpha_composite(load(art / "backgrounds/lava_near.png").crop(box))
    sheet = load(art / "actors/fire_dragon/idle.png")
    dragon = sheet.crop((0, 0, sheet.height, sheet.height))
    # 용은 영웅을 보도록 좌우를 뒤집는다.
    dragon = ImageOps.mirror(dragon.crop(dragon.getbbox()))
    image.paste(dragon, (37, 0), dragon)
    return image


def foreground(art: Path) -> Image.Image:
    folder = art / "actors/hero"
    sheet = load(folder / "attack.png")
    size = sheet.height
    point = json.loads((folder / "attack.weapon.json").read_text())["Points"][HERO_FRAME]
    sword = load(art / f"weapons/{point['Sprite']}.png")
    # 검 그림은 자루를 쥐는 칸이 정가운데다. 뒤집지 않는 프레임만 쓴다.
    assert not point["FlipX"] and not point["FlipY"]
    hero = Image.new("RGBA", (2 * size, 2 * size))
    hero.alpha_composite(sheet.crop((HERO_FRAME * size, 0, (HERO_FRAME + 1) * size, size)))
    hero.alpha_composite(sword, (point["X"] - sword.width // 2, point["Y"] - sword.height // 2))
    hero = hero.crop(hero.getbbox())
    image = Image.new("RGBA", (GRID, GRID))
    image.alpha_composite(hero, (33 - hero.width // 2, 51 - hero.height))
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
    middle = GRID / 2
    if any((x + 0.5 - middle) ** 2 + (y + 0.5 - middle) ** 2 > SAFE ** 2
           for y in range(GRID) for x in range(GRID) if fg.getpixel((x, y))[3]):
        raise ValueError("App icon character outside the adaptive icon safe circle")
    edge = (GRID - VISIBLE) // 2
    full = enlarge(Image.alpha_composite(bg, fg).crop((edge, edge, edge + VISIBLE, edge + VISIBLE)).convert("RGB"), 22)
    trim = (full.width - 1024) // 2
    images = {
        "icon.png": full.crop((trim, trim, trim + 1024, trim + 1024)),
        "adaptive-background.png": enlarge(bg.convert("RGB"), 6),
        "adaptive-foreground.png": enlarge(fg, 6),
    }
    args.out.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=args.out) as directory:
        for name, image in images.items():
            temp = Path(directory) / name
            image.save(temp)
            temp.replace(args.out / name)


if __name__ == "__main__":
    main()
