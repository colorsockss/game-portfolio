"""생성 도구에 첨부할 셀·접지·픽셀 격자 가이드를 그린다."""

import argparse
from pathlib import Path

from PIL import Image, ImageDraw


def guide(size, scale, columns, rows, ground, height, width, counts=None):
    if not (1 <= height <= ground < size and 1 <= width <= size):
        raise ValueError("Figure box must fit inside the cell")
    if counts and (len(counts) != rows or any(not 1 <= n <= columns for n in counts)):
        raise ValueError("Frame counts must fit the guide")
    pitch = size * scale
    image = Image.new("RGB", (columns * pitch, rows * pitch), "#222938")
    draw = ImageDraw.Draw(image)
    for row in range(rows):
        for column in range(counts[row] if counts else columns):
            x, y = column * pitch, row * pitch
            draw.rectangle((x, y, x + pitch - 1, y + pitch - 1), fill="#f5f7fb")
            for tick in range(1, size):
                offset = tick * scale
                draw.line((x + offset, y, x + offset, y + pitch - 1), fill="#e1e7f1")
                draw.line((x, y + offset, x + pitch - 1, y + offset), fill="#e1e7f1")
            left = x + (size - width) // 2 * scale
            draw.rectangle((left, y + (ground - height) * scale, left + width * scale,
                            y + ground * scale), outline="#6a9bbb", width=max(1, scale // 4))
            draw.line((x, y + ground * scale, x + pitch - 1, y + ground * scale),
                      fill="#ca7864", width=max(1, scale // 4))
            draw.rectangle((x, y, x + pitch - 1, y + pitch - 1),
                           outline="#78869a", width=max(1, scale // 4))
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cell", type=int, required=True)
    parser.add_argument("--scale", type=int, required=True)
    parser.add_argument("--columns", type=int, default=1)
    parser.add_argument("--rows", type=int, default=1)
    parser.add_argument("--ground", type=int, required=True)
    parser.add_argument("--height", type=int, required=True)
    parser.add_argument("--width", type=int, required=True)
    parser.add_argument("--counts", type=int, nargs="+")
    args = parser.parse_args()
    if min(args.cell, args.scale, args.columns, args.rows) < 1:
        parser.error("Cell, scale, columns and rows must be positive")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    guide(args.cell, args.scale, args.columns, args.rows, args.ground, args.height,
          args.width, args.counts).save(args.output)


if __name__ == "__main__":
    main()
