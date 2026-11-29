"""시트를 잘라 격자·팔레트·접지를 맞추고 클립 PNG와 보정 기록을 쓴다."""

import argparse
import json
from functools import lru_cache
from pathlib import Path

from PIL import Image

from pixels import cleanup, palette_lock, rgba, rotate_weapon, silhouette, snap, translate


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def write_json(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def find_anchor(frame, master, search_box, master_box, colors):
    """색 마스크의 IoU가 가장 큰 위치에서 머리 또는 몸통 중심을 얻는다."""
    motif = {(x, y) for y in range(master_box[3] - master_box[1])
             for x in range(master_box[2] - master_box[0])
             if master.getpixel((x + master_box[0], y + master_box[1])) in colors}
    if not motif:
        raise ValueError("Anchor mask has no pixels in the master")
    observed = {point for point in silhouette(frame) if frame.getpixel(point) in colors}
    left, top, right, bottom = search_box
    width, height = master_box[2] - master_box[0], master_box[3] - master_box[1]
    best = None
    for y in range(top, bottom - height + 1):
        for x in range(left, right - width + 1):
            patch = {(px - x, py - y) for px, py in observed
                     if x <= px < x + width and y <= py < y + height}
            score = len(patch & motif) / len(patch | motif)
            candidate = (score, -abs(2 * x + width - left - right), -y, -x)
            best = candidate if best is None else max(best, candidate)
    if best is None or best[0] < .35:
        raise ValueError(f"Anchor mask match is too weak: {best}")
    return (-best[3] + width // 2, -best[2] + height // 2), round(best[0], 3)


def register(frame, cell, ground, spec, reference):
    bounds = frame.getchannel("A").getbbox()
    if not bounds:
        raise ValueError("Cannot register an empty frame")
    if "offset" in spec:
        dx, dy = spec["offset"]
        return translate(frame, cell, dx, dy), (dx, dy), spec.get("source_anchor"), None
    if "source_anchor" in spec:
        source_anchor, match = spec["source_anchor"], None
    elif "search_box" in spec:
        if reference is None:
            raise ValueError("Reference mask required by search_box")
        master, master_box, colors = reference
        source_anchor, match = find_anchor(frame, master, spec["search_box"], master_box, colors)
    else:
        source_anchor, match = None, None
    source_x = source_anchor[0] if source_anchor else (bounds[0] + bounds[2]) // 2
    dx = spec.get("anchor_x", cell[0] // 2) - source_x
    target_ground = spec.get("ground", ground)
    dy = 0 if target_ground is None else target_ground - spec.get("source_foot", bounds[3] - 1)
    return translate(frame, cell, dx, dy), (dx, dy), source_anchor, match


@lru_cache(maxsize=8)
def source_image(path):
    with Image.open(path) as image:
        return image.convert("RGBA")


def frame_crop(image, spec):
    if "crop" in spec:
        box = spec["crop"]
    elif "tile" in spec:
        column, row, columns, rows = spec["tile"]
        if not (0 <= column < columns and 0 <= row < rows):
            raise ValueError("Tile index must be inside the source grid")
        box = (column * image.width // columns, row * image.height // rows,
               (column + 1) * image.width // columns, (row + 1) * image.height // rows)
    else:
        return image
    if not (0 <= box[0] < box[2] <= image.width and 0 <= box[1] < box[3] <= image.height):
        raise ValueError(f"Invalid source crop: {box}")
    return image.crop(box)


def build(manifest, output):
    config = read_json(manifest)
    cell = tuple(config["cell"])
    ground = config.get("ground")
    palette = list(map(rgba, config["palette"]))
    outline = rgba(config["outline"]) if config.get("outline") else None
    if outline and outline not in palette:
        raise ValueError("Outline must be in the locked palette")
    reference = None
    if anchor := config.get("anchor_reference"):
        reference = (source_image(manifest.parent / anchor["source"]), anchor["box"],
                     set(map(rgba, anchor["colors"])))
    output.mkdir(parents=True, exist_ok=True)
    records = {}
    for name, specs in config["clips"].items():
        strip = Image.new("RGBA", (cell[0] * len(specs), cell[1]))
        records[name] = []
        for index, overrides in enumerate(specs):
            spec = {**config.get("defaults", {}), **overrides}
            raw = frame_crop(source_image(manifest.parent / spec["source"]), spec)
            grid = None
            if scale := spec.get("scale"):
                raw, grid = snap(raw, scale, spec.get("phase"), spec.get("fixed_grid", False))
            raw, clean = cleanup(raw, speck_size=spec.get("speck_size", 2),
                                 pinhole_size=spec.get("pinhole_size", 1))
            frame, lock = palette_lock(raw, palette, config.get("delta_e_limit", 20))
            if outline and spec.get("apply_outline", False):
                frame, _ = cleanup(frame, outline, 0, 0)
            frame, (dx, dy), anchor, match = register(frame, cell, ground, spec, reference)
            strip.paste(frame, (index * cell[0], 0))
            points = {key: [point[0] + dx, point[1] + dy]
                      for key, point in (("source_anchor", anchor), ("hand", spec.get("hand"))) if point}
            if any(not 0 <= point[0] < cell[0] or not 0 <= point[1] < cell[1]
                   for point in points.values()):
                raise ValueError(f"Registered point leaves cell in {name} frame {index}")
            records[name].append({"source": spec["source"], "grid": grid,
                                  "offset": [dx, dy], "anchor_match": match, **points,
                                  "cleanup": clean, "palette": lock})
        strip.save(output / f"{name}.png")
        launch_points = [{"Frame": index, "X": row["hand"][0], "Y": row["hand"][1]}
                         for index, row in enumerate(records[name]) if "hand" in row]
        if launch_points:
            write_json(output / f"{name}.launch.json", {"Points": launch_points})
    write_json(output / "registration.json", records)


def weapon(args):
    image = source_image(args.input)
    if not all(0 <= value < limit for value, limit in zip(args.grip, image.size)):
        raise ValueError("Grip must be inside the original cell")
    frame, grip = rotate_weapon(image, args.angle, args.grip)
    hand = args.hand or args.grip
    if not all(0 <= value < limit for value, limit in zip(hand, image.size)):
        raise ValueError("Hand must be inside the output cell")
    frame = translate(frame, image.size, hand[0] - grip[0], hand[1] - grip[1])
    frame.save(args.output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    assemble = sub.add_parser("sheet")
    assemble.add_argument("manifest", type=Path)
    assemble.add_argument("output", type=Path)
    rotate = sub.add_parser("weapon")
    rotate.add_argument("input", type=Path)
    rotate.add_argument("output", type=Path)
    rotate.add_argument("--angle", type=float, required=True)
    rotate.add_argument("--grip", type=int, nargs=2, required=True)
    rotate.add_argument("--hand", type=int, nargs=2)
    args = parser.parse_args()
    if args.command == "sheet":
        build(args.manifest, args.output)
    else:
        weapon(args)


if __name__ == "__main__":
    main()
