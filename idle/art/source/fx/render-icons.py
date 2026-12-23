"""생성 원본의 상태 효과 아이콘을 전투용 10×10 격자에 맞춘다."""
import argparse
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "pixel"))
from pixel import ASSETS, GENERATED, crop_cell, load, review_sheet, save_atomic, snap


def render_icons(executable, review):
    folder = GENERATED / "icons"
    layout = json.loads((folder / "layout.json").read_text())
    cols, rows = layout["iconCols"], layout["iconRows"]
    size = 10
    results = []
    with TemporaryDirectory() as work:
        raw_path = Path(work) / "raw.png"
        output = Path(work) / "snapped.png"
        for index, names in enumerate(layout["iconSheets"]):
            if not any(name.startswith("effect_") for name in names):
                continue
            source = load(folder / f"sheet-{index}.png")
            for cell, name in enumerate(names):
                if not name.startswith("effect_"):
                    continue
                raw = crop_cell(source, cell, cols, rows)
                raw.save(raw_path)
                extent = raw.getbbox()
                pixel_size = max(extent[2] - extent[0], extent[3] - extent[1]) / size
                while True:
                    image = snap(executable, raw_path, output, pixel_size, 8)
                    content = image.crop(image.getbbox())
                    if max(content.size) <= size:
                        break
                    pixel_size += 1
                icon = Image.new("RGBA", (size, size))
                icon.paste(content, ((size - content.width) // 2, (size - content.height) // 2))
                results.append((name, icon))
    for name, icon in results:
        save_atomic(icon, ASSETS / "Battle/EffectIcons" / f"{name}.png")
    if review:
        review_sheet([results[:5], results[5:]], review)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("snapper", type=Path)
    parser.add_argument("--review", type=Path)
    args = parser.parse_args()
    render_icons(args.snapper.resolve(), args.review)
