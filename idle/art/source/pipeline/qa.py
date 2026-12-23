"""클립의 픽셀과 자세를 검사하고 8배 비교 시트를 만든다."""

import argparse
from pathlib import Path
from statistics import pvariance

from PIL import Image, ImageDraw

from build import read_json, write_json
from pixels import CROSS, components, rgba, silhouette


def checker(size, tile):
    image = Image.new("RGBA", size, "#e5ebf4")
    draw = ImageDraw.Draw(image)
    for y in range(0, size[1], tile):
        for x in range(0, size[0], tile):
            if (x // tile + y // tile) % 2:
                draw.rectangle((x, y, x + tile - 1, y + tile - 1), fill="#f6f8fc")
    return image


def load_frames(path, cell):
    with Image.open(path) as source:
        image = source.convert("RGBA")
    if image.height != cell[1] or not image.width or image.width % cell[0]:
        raise ValueError(f"{path} has size {image.size}, expected a strip of {cell} cells")
    return [image.crop((x, 0, x + cell[0], cell[1])) for x in range(0, image.width, cell[0])]


def preview(rows, cell, zoom):
    pitch_x, pitch_y = cell[0] * zoom, cell[1] * zoom
    label_width, header, gap = 72, 24, 6
    columns = max(len(frames) for _, frames in rows)
    image = Image.new("RGBA", (label_width + (pitch_x + gap) * columns + gap,
                              header + (pitch_y + gap) * len(rows) + gap), "#eef2f8")
    draw = ImageDraw.Draw(image)
    background = checker((pitch_x, pitch_y), zoom * 2)
    for column in range(columns):
        draw.text((label_width + column * (pitch_x + gap) + 6, 6), str(column), fill="#233650")
    for row, (label, frames) in enumerate(rows):
        y = header + row * (pitch_y + gap)
        draw.text((6, y + max(4, pitch_y // 2 - 6)), label, fill="#233650")
        for column, frame in enumerate(frames):
            x = label_width + column * (pitch_x + gap)
            image.paste(background, (x, y))
            image.alpha_composite(frame.resize((pitch_x, pitch_y), Image.Resampling.NEAREST), (x, y))
    return image.convert("RGB")


def stats(frames, outlines, annotations, outline_max_channel=None):
    rows, colors, dimensions, previous_anchor, previous = [], set(), [], None, None
    dark_total = edge_total = 0
    for index, frame in enumerate(frames):
        note = annotations[index]
        opaque = silhouette(frame)
        colors.update(frame.getpixel(point) for point in opaque)
        ignored = set()
        for left, top, right, bottom in note.get("effect_boxes", []):
            ignored.update((x, y) for x, y in opaque if left <= x < right and top <= y < bottom)
        edges = {point for point in opaque if point not in ignored and
                 any((point[0] + dx, point[1] + dy) not in opaque for dx, dy in CROSS)}
        dark = sum(color in outlines or (outline_max_channel is not None and
                   max(color[:3]) <= outline_max_channel)
                   for color in (frame.getpixel(point) for point in edges))
        dark_total += dark
        edge_total += len(edges)
        bound = frame.getchannel("A").getbbox()
        head = note.get("head_box")
        if head:
            dimensions.append((head[2] - head[0], head[3] - head[1]))
        anchor = note.get("anchor")
        if anchor is None and note.get("measure_centroid") and opaque:
            anchor = [round(sum(axis) / len(axis), 2) for axis in zip(*opaque)]
        delta = [b - a for a, b in zip(previous_anchor, anchor)] if previous_anchor and anchor else None
        if delta is not None:
            delta = [round(value, 2) for value in delta]
        previous_anchor = anchor
        union = opaque | (previous[0] if previous else set())
        difference = (sum(previous[1].getpixel(p) != frame.getpixel(p) for p in union) / len(union)
                      if previous and union else None)
        rows.append({
            "colors": len({frame.getpixel(point) for point in opaque}),
            "partial_alpha": sum(0 < value < 255 for value in frame.getchannel("A").getdata()),
            "isolated_pixels": sum(len(group) for group in components(opaque) if len(group) <= 2),
            "edge_pixels": len(edges),
            "outline_pct": (round(100 * dark / len(edges), 2)
                            if edges and (outlines or outline_max_channel is not None) else None),
            "bbox": bound, "bbox_height": bound[3] - bound[1] if bound else None,
            "foot_row": note.get("foot_row", bound[3] - 1 if bound else None),
            "head_box": head, "head_size": dimensions[-1] if head else None,
            "anchor": anchor, "anchor_delta": delta, "build_offset": note.get("build_offset"),
            "changed_pct": round(100 * difference, 2) if difference is not None else None,
            "silhouette_changed_pct": (round(100 * len(opaque ^ previous[0]) / len(union), 2)
                                       if previous and union else None),
        })
        previous = (opaque, frame)
    feet = [row["foot_row"] for row in rows if row["foot_row"] is not None]
    return {"colors": len(colors), "isolated_pixels": sum(row["isolated_pixels"] for row in rows),
            "outline_pct": (round(100 * dark_total / edge_total, 2)
                            if edge_total and (outlines or outline_max_channel is not None) else None),
            "foot_row_range": max(feet) - min(feet) if feet else None,
            "head_size_variance": [round(pvariance(axis), 3) for axis in zip(*dimensions)] if dimensions else None,
            "frames": rows}


def comparison(rows, reference_rows, cell, zoom):
    if len(rows) != len(reference_rows):
        raise ValueError("Every comparison row needs a reference")
    left = preview(reference_rows, cell, zoom)
    right = preview(rows, cell, zoom)
    combined = Image.new("RGB", (left.width + right.width + 20, max(left.height, right.height) + 24), "#d9e1ec")
    combined.paste(left, (0, 24))
    combined.paste(right, (left.width + 20, 24))
    draw = ImageDraw.Draw(combined)
    draw.text((6, 5), f"REFERENCE / {zoom}x", fill="#233650")
    draw.text((left.width + 26, 5), f"CANDIDATE / {zoom}x", fill="#233650")
    return combined


def background_previews(base, output, config, rows):
    """원경과 근경을 합친 전투 배경에서 배우의 대비를 확인한다."""
    directory = base / config["directory"]
    clips = dict(rows)
    width = config["width"]
    for scene in config["scenes"]:
        with Image.open(directory / f"{scene}_far.png") as source:
            far = source.convert("RGBA")
        with Image.open(directory / f"{scene}_near.png") as source:
            near = source.convert("RGBA")
        if far.size != near.size or not 0 < width <= far.width:
            raise ValueError(f"Invalid background dimensions for {scene}")
        far.alpha_composite(near)
        left = (far.width - width) // 2
        stage = far.crop((left, 0, left + width, far.height))
        for clip, index in config["poses"].items():
            frame = clips[clip][index]
            position = (config.get("actor_x", width // 2) - frame.width // 2,
                        config["ground"] - config["actor_ground"])
            bounds = frame.getbbox()
            if (bounds is None or bounds[0] + position[0] < 0 or bounds[1] + position[1] < 0
                    or bounds[2] + position[0] > width or bounds[3] + position[1] > stage.height):
                raise ValueError(f"Background preview clips {clip} frame {index}")
            composite = stage.copy()
            composite.alpha_composite(frame, position)
            stem = f"{scene}-{clip}-{index}"
            folder = output / "backgrounds" / scene
            folder.mkdir(parents=True, exist_ok=True)
            composite = composite.convert("RGB")
            composite.save(folder / f"{stem}-1x.png")
            composite.resize((width * 10, stage.height * 10),
                             Image.Resampling.NEAREST).save(folder / f"{stem}-10x.png")


def run(manifest, output, zoom):
    config = read_json(manifest)
    cell = tuple(config["cell"])
    output.mkdir(parents=True, exist_ok=True)
    registration = read_json(manifest.parent / config["registration"]) if config.get("registration") else {}
    rows, references, metrics = [], [], {}
    outlines = set(map(rgba, config.get("outline", [])))
    for name, spec in config["clips"].items():
        frames = load_frames(manifest.parent / spec["source"], cell)
        annotations = spec.get("frames", [{} for _ in frames])
        records = registration.get(name, [{} for _ in frames])
        if len(annotations) != len(frames) or len(records) != len(frames):
            raise ValueError(f"Frame metadata count mismatch: {name}")
        notes = [{**({"build_offset": record["offset"]} if "offset" in record else {}),
                  **({"anchor": record["source_anchor"]} if "source_anchor" in record else {}),
                  "measure_centroid": spec.get("measure_centroid", False),
                  **note} for record, note in zip(records, annotations)]
        metrics[name] = stats(frames, outlines, notes, config.get("outline_max_channel"))
        rows.append((name, frames))
        if spec.get("reference"):
            labels = spec["reference"]
            references.append(((name, frames), ("target", load_frames(manifest.parent / labels, cell))))
    preview(rows, cell, zoom).save(output / f"contact-{zoom}x.png")
    if references:
        comparison([item[0] for item in references], [item[1] for item in references],
                   cell, zoom).save(output / f"target-side-by-side-{zoom}x.png")
    if "backgrounds" in config:
        background_previews(manifest.parent, output, config["backgrounds"], rows)
    write_json(output / "metrics.json", metrics)
    for name, row in metrics.items():
        print(name, {key: value for key, value in row.items() if key != "frames"})
        for index, frame in enumerate(row["frames"]):
            print(f"  {index}: {frame}")


def extract_reference(manifest, output):
    """이미 표시된 정수 배율에서 중심 픽셀만 읽고 지정 배경색을 투명하게 바꾼다."""
    config = read_json(manifest)
    backgrounds = set(map(rgba, config["background"]))
    cell = tuple(config["cell"])
    scale = config["scale"]
    with Image.open(manifest.parent / config["source"]) as source:
        image = source.convert("RGBA")
    output.mkdir(parents=True, exist_ok=True)
    for name, boxes in config["clips"].items():
        strip = Image.new("RGBA", (cell[0] * len(boxes), cell[1]))
        for column, (left, top, right, bottom) in enumerate(boxes):
            points = [(x, y) for y in range(top + scale // 2, bottom, scale)
                      for x in range(left + scale // 2, right, scale)]
            tile = Image.new("RGBA", ((right - left) // scale, (bottom - top) // scale))
            tile.putdata([color if (color := image.getpixel(point)) not in backgrounds else (0, 0, 0, 0)
                          for point in points])
            if tile.width > cell[0] or tile.height > cell[1]:
                raise ValueError("Reference crop does not fit comparison cell")
            strip.paste(tile, (column * cell[0] + (cell[0] - tile.width) // 2,
                               config["ground"] - tile.height))
        strip.save(output / f"{name}.png")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--zoom", type=int, default=8)
    parser.add_argument("--extract-reference", action="store_true")
    args = parser.parse_args()
    if args.zoom < 1:
        parser.error("Zoom must be positive")
    if args.extract_reference:
        extract_reference(args.manifest, args.output)
    else:
        run(args.manifest, args.output, args.zoom)


if __name__ == "__main__":
    main()
