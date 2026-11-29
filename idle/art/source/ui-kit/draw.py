"""다크 판타지 UI 부품을 원본 픽셀 크기로 그린다.

9-slice 테두리는 왼쪽, 아래, 오른쪽, 위 순서다.
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

OUTLINE = "#111418"
BORDERS = {
    "button": (3, 3, 3, 2),
    "panel": (4, 4, 4, 4),
    "parchment": (4, 4, 4, 4),
    "tile": (3, 3, 3, 3),
    "slot": (3, 3, 3, 3),
    "chip": (2, 2, 2, 2),
    "cell": (2, 2, 2, 2),
    "band": (0, 2, 0, 2),
    "track": (2, 2, 2, 2),
    "input": (3, 3, 3, 3),
}


def frame(size, face, upper, lower, inset, *, rivet=None, lip=None):
    """잘린 모서리, 한 픽셀 외곽선, 철판 반사광."""
    w, h = size
    image = Image.new("RGBA", size)
    draw = ImageDraw.Draw(image)
    draw.polygon(
        [(1, 0), (w - 2, 0), (w - 1, 1), (w - 1, h - 2),
         (w - 2, h - 1), (1, h - 1), (0, h - 2), (0, 1)],
        fill=OUTLINE,
    )
    draw.rectangle((1, 1, w - 2, h - 2), fill=inset)
    draw.line([(1, h - 2), (1, 1), (w - 2, 1)], fill=upper)
    draw.line([(2, h - 2), (w - 2, h - 2), (w - 2, 2)], fill=lower)
    draw.rectangle((2, 2, w - 3, h - (4 if lip else 3)), fill=face)
    if lip:
        draw.line((2, h - 3, w - 3, h - 3), fill=lip)
    if rivet:
        for x in (2, w - 3):
            for y in (2, h - 3):
                draw.point((x, y), fill=rivet)
    return image


def band():
    image = Image.new("RGBA", (3, 7), OUTLINE)
    image.paste("#858585", (0, 1, 3, 2))
    image.paste("#ffffff", (0, 2, 3, 5))
    image.paste("#555555", (0, 5, 3, 6))
    return image


def pattern(*rows):
    palette = {".": (0, 0, 0, 0), "o": OUTLINE, "*": "#e4e4e4", "+": "#9e9e9e"}
    image = Image.new("RGBA", (len(rows[0]), len(rows)))
    draw = ImageDraw.Draw(image)
    for y, row in enumerate(rows):
        for x, key in enumerate(row):
            draw.point((x, y), fill=palette[key])
    return image


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / "ui"
    out.mkdir(parents=True, exist_ok=True)
    sprites = {
        "button": frame((10, 10), "#9e9e9e", "#e9e9e9", "#525252", "#757575", lip="#686868"),
        "panel": frame((13, 13), "#242c30", "#987d59", "#54463a", "#353c3d", rivet="#c4a479"),
        "parchment": frame((13, 13), "#cbb78f", "#987d59", "#54463a", "#ac986f", rivet="#f0d7a4"),
        "tile": frame((9, 9), "#4c4c4c", "#b1b1b1", "#3f3f3f", "#656565"),
        "slot": frame((9, 9), "#363636", "#444444", "#909090", "#606060"),
        "chip": frame((7, 7), "#777777", "#bbbbbb", "#414141", "#696969"),
        "cell": frame((7, 7), "#2b353a", "#455357", "#182124", "#303b3e"),
        "track": frame((7, 6), "#191f22", "#343e42", "#576166", "#1e2428"),
        "input": frame((9, 9), "#192023", "#44494b", "#7e735d", "#31383b"),
        "band": band(),
        "gauge": Image.new("RGBA", (3, 1), "#eeeeee"),
        "dot": pattern(".ooo.", "o**+o", "o*++o", "o+++o", ".ooo."),
        "check": pattern("....o.", "...o*o", "o.o*o.", "o*o*o.", ".o*o..", "..o..."),
        "rays": pattern(
            "......*.....", ".+....*.....", "..+...*...+.", "...+..*..+..",
            "....+.*.+...", "......*+....", "************", "....+**.....",
            "...+..*+....", "..+...*.+...", "......*..+..", "......*.....",
        ),
    }
    for name, art in sprites.items():
        art.save(out / f"{name}.png", optimize=True)
        print(name, art.size, BORDERS.get(name, "-"))


if __name__ == "__main__":
    main()
