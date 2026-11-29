"""생성 원본에서 32 PPU 전투 그림과 앱 아이콘을 만든다.

    python3 -B idle/art/source/pixel/process.py <Pixel Snapper 실행 파일> [--review <폴더>]

Python 3와 Pillow를 쓴다. 원본과 입력 배치는 generated-final에 있다.
UI 아이콘은 --rebuild-ui-icons를 지정했을 때 다시 만든다.
"""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image, ImageDraw

from backgrounds import build_backgrounds, review_stages
from layout import ARCHIVE, ICON_COLS, ICON_ROWS
from layout_hq import OLD_PPU
from pixel import (ART, ASSETS, GENERATED, SOURCE, WORLD_PPU, alpha_mask, crop_cell, load,
                   opaque_colors, proportional_crop, remove_islands, require, review_sheet,
                   save_artwork, snap)

# 정렬된 42px 프레임의 활시위 좌표다. 손에 가려지는 구간을 빼고 양쪽 끝을 잇는다.
BOWSTRINGS = {
    "idle": {0: (((29, 20), (27, 23)), ((26, 27), (25, 28))),
             1: (((30, 22), (28, 24)), ((28, 27), (27, 28)))},
    "walk": {1: (((29, 19), (27, 21)), ((26, 25), (25, 27))),
             2: (((30, 19), (28, 21)), ((27, 25), (27, 26))),
             3: (((30, 19), (28, 22)), ((27, 26), (26, 27)))},
    "enter": {0: (((32, 17), (30, 20)), ((28, 25), (27, 26))),
              1: (((32, 18), (29, 22)), ((26, 26), (25, 28)))},
    "attack": {3: (((28, 21), (27, 23)), ((26, 27), (25, 28)))},
    "hit": {0: (((31, 17), (29, 22)), ((28, 26), (27, 27))),
            1: (((29, 19), (28, 23)), ((26, 27), (26, 28)))},
    "die": {0: (((30, 19), (29, 20)), ((26, 24), (24, 26))),
            1: (((29, 22), (27, 25)), ((24, 27), (23, 28))),
            2: (((30, 26), (25, 28)),)},
}

# 첫 대기의 고정 몸통과 움직이는 다리·꼬리가 만나는 경계를 따라 자른다.
IDLE_BODY = {
    "fire_dragon": ((0, 0), (155, 0), (155, 94), (108, 94), (100, 90), (94, 91),
                    (86, 93), (73, 94), (73, 87), (65, 84), (57, 84), (57, 75),
                    (53, 70), (45, 64), (0, 64)),
    "ogre_chief": ((0, 0), (91, 0), (91, 57), (54, 57), (53, 53), (48, 53),
                   (44, 57), (34, 56), (28, 54), (24, 56), (19, 57), (0, 57)),
}
BODY_OFFSETS = {
    "fire_dragon": {"walk": (0, -1, 0, -1), "enter": (-1, 1), "attack": (None, None, None, 0)},
    "ogre_chief": {"walk": (0, -1, 0, -1), "enter": (0, -1)},
}


def repair_bowstring(frame, segments):
    require(frame.size == (42, 42), "Bowstring coordinates require a 42px frame")
    cream = (235, 216, 184, 255)
    source = frame.copy()
    mask = Image.new("1", frame.size)
    draw = ImageDraw.Draw(mask)
    for segment in segments:
        draw.line(segment, fill=1, width=1)
    # 격자 스냅에서 시위 옆으로 번진 크림색은 주변의 원래 색으로 메운다.
    for x in range(23, 35):
        for y in range(16, 30):
            if source.getpixel((x, y)) == cream and not mask.getpixel((x, y)):
                left = source.getpixel((x - 1, y))
                right = source.getpixel((x + 1, y))
                frame.putpixel((x, y), left if left != cream else right)
    frame.paste(cream, mask=mask)
    return frame


def actor_cell(image, slot, tier):
    if tier == 1024:
        return image
    if tier == 768:
        return proportional_crop(image, (slot * 768, 128, (slot + 1) * 768, 896), (1536, 1024))
    require(tier == 512, f"Unknown actor canvas tier: {tier}")
    return crop_cell(image, slot, 3, 2)


def old_boxes(actor, clip, size, count):
    path = ART / "source/actors" / actor / ARCHIVE / f"{clip}.png"
    image = load(path)
    require(image.size == (size * count, size), f"Unexpected flat sheet size for {path}: {image.size}")
    mask = alpha_mask(image, minimum=129)
    boxes = [crop_cell(mask, i, count, 1).getbbox() for i in range(count)]
    require(all(boxes), f"Empty flat frame in {path}")
    return boxes


def idle_palette(canvases):
    # 대기 프레임 전체의 불투명 픽셀을 모아 최대 16색으로 묶는다.
    pixels = [pixel[:3] for canvas in canvases for pixel in canvas.getdata() if pixel[3] == 255]
    sample = Image.new("RGB", (len(pixels), 1))
    sample.putdata(pixels)
    require(pixels, "Empty snapped idle palette")
    quantized = sample.quantize(colors=16).convert("RGB")
    return sorted({f"{r:02x}{g:02x}{b:02x}" for r, g, b in quantized.getdata()})


def idle_grid(executable, source, temporary, nominal, desired):
    """색 경계에 맞춰 이동하는 Snapper의 셀 때문에 생기는 높이 오차를 보정한다."""
    offsets = [0] + [offset for step in range(1, 13) for offset in (step, -step)]
    best = (float("inf"), 0, nominal)
    for offset in offsets:
        pixel_size = nominal * (1 + 0.02 * offset)
        idle = remove_islands(snap(executable, source, temporary, pixel_size, 48))
        bounds = idle.getbbox()
        require(bounds is not None, f"Empty snapped idle frame: {source}")
        height = bounds[3] - bounds[1]
        best = min(best, (abs(height - desired), abs(pixel_size - nominal), pixel_size))
        if height == desired:
            break
    return best[2]


def actor_sheets(executable, temporary, actor, layout, outputs):
    source = GENERATED / "actors" / actor
    old_size = layout["frameSize"]
    tier = layout["tier"]
    box = layout["box"]
    display_size = layout["size"]
    scale = WORLD_PPU * display_size / OLD_PPU
    side = 2 * math.ceil(old_size * scale / 2)
    clips = layout["clips"]
    boxes = {clip: old_boxes(actor, clip, old_size, spec["frames"]) for clip, spec in clips.items()}
    require(all(box[0] <= x0 < x1 <= box[2] and box[1] <= y0 < y1 <= box[3]
                for frames in boxes.values() for x0, y0, x1, y1 in frames), f"Crop misses an old frame: {actor}")

    def canvas_path(clip, index):
        return source / f"{clip}-{index}.png"

    def frame_source(path, canvas, slot):
        cell = actor_cell(canvas, slot, tier)
        if tier == 1024:
            return path, cell
        # 도구가 격자를 색 경계로 옮겨도 셀 끝의 그림이 잘리지 않도록 원본에서 먼저 자른다.
        cell_path = temporary.with_name("actor-cell.png")
        cell.save(cell_path)
        return cell_path, cell

    path = canvas_path("idle", 0)
    idle_path, raw_idle = frame_source(path, load(path), 0)
    raw_box = alpha_mask(raw_idle).getbbox()
    require(raw_box is not None, f"Empty generated idle frame: {actor}")
    raw_height = raw_box[3] - raw_box[1]
    idle_height = boxes["idle"][0][3] - boxes["idle"][0][1]
    target_height = idle_height * scale
    pixel_size = raw_height / target_height
    override = idle_grid(executable, idle_path, temporary, pixel_size, round(target_height))

    old_ground = Counter(bounds[3] for clip, frames in boxes.items()
                         if clip != "enter" for bounds in frames).most_common(1)[0][0]
    ground = round(old_ground * scale)
    idle_canvases = []
    for index, indices in enumerate(clips["idle"]["canvases"]):
        path = canvas_path("idle", index)
        canvas = load(path)
        for slot in range(len(indices)):
            frame_path, _ = frame_source(path, canvas, slot)
            idle_canvases.append(remove_islands(snap(executable, frame_path, temporary, override, 48)))
    palette = idle_palette(idle_canvases)
    warnings = []
    info = {"size": display_size, "frame_size": side, "old_frame_size": old_size, "box": box,
            "tier": tier, "layout_grid": layout["grid"], "pixel_size": pixel_size, "snapper_override": override,
            "palette": palette, "palette_size": len(palette), "ground": ground,
            "old_ground": old_ground, "old_idle_height": idle_height, "generated_idle_height": raw_height,
            "target_idle_height": target_height, "clips": {}, "warnings": warnings}

    body_offsets = BODY_OFFSETS.get(actor, {})
    body_mask = idle_frame = None
    clip_order = list(clips)
    if body_offsets:
        require(side == max(x for x, _ in IDLE_BODY[actor]) + 1, f"Unexpected body mask size: {actor}")
        body_mask = Image.new("1", (side, side))
        ImageDraw.Draw(body_mask).polygon(IDLE_BODY[actor], fill=1)
        clip_order.remove("idle")
        clip_order.insert(0, "idle")

    for clip in clip_order:
        spec = clips[clip]
        count = spec["frames"]
        offsets = body_offsets.get(clip, (None,) * count)
        require(len(offsets) == count, f"Unexpected body offset count: {actor}/{clip}")
        require(sorted(i for indices in spec["canvases"] for i in indices) == list(range(count)),
                f"Wrong sequence in {actor}/{clip}")
        sheet = Image.new("RGBA", (side * count, side))
        frames = [None] * count
        grids = {}
        for index, indices in enumerate(spec["canvases"]):
            path = canvas_path(clip, index)
            _, natural_grid = snap(executable, path, temporary, None, 24, natural_measurement=True)
            grids[path.stem] = natural_grid
            if pixel_size < 0.9 * natural_grid:
                warnings.append(f"{path.stem}: P={pixel_size:.2f} below 90% of natural grid {natural_grid:.1f}")
            canvas = load(path)
            for slot, frame_index in enumerate(indices):
                label = f"{clip}/{frame_index + 1}"
                frame_path, raw = frame_source(path, canvas, slot)
                cell = remove_islands(snap(executable, frame_path, temporary, override, 48, palette))
                bounds = cell.getbbox()
                require(bounds is not None, f"Empty snapped frame: {actor}/{label}")
                if bounds[0] == 0 or bounds[1] == 0 or bounds[2] == cell.width or bounds[3] == cell.height:
                    warnings.append(f"{label}: artwork reaches a cell edge")

                # 새 칸은 이전 프레임을 잘라 키운 것이다. 좌표를 복원하고 이전 자세의 중심과 접지선을 맞춘다.
                raw_bounds = alpha_mask(raw).getbbox()
                require(raw_bounds is not None, f"Empty raw frame: {actor}/{label}")
                old_span = box[2] - box[0]
                mapped = [box[axis % 2] + edge * old_span / raw.size[axis % 2]
                          for axis, edge in enumerate(raw_bounds)]
                frame = cell.crop(bounds)
                reference = boxes[clip][frame_index]
                bottom = ground
                if clip == "enter":
                    bottom += round((reference[3] - old_ground) * scale)
                x = round(((reference[0] + reference[2]) * scale - frame.width) / 2)
                y = bottom - frame.height
                require(frame.width <= side and 0 <= y <= side - frame.height,
                        f"Frame {actor}/{label} ({frame.size}) cannot fit above row {bottom} in {side}x{side}")
                fitted_x = min(max(0, x), side - frame.width)
                if fitted_x != x:
                    warnings.append(f"{label}: shifted horizontally by {fitted_x - x:+d}px to fit")
                aligned = Image.new("RGBA", (side, side))
                aligned.paste(frame, (fitted_x, y))
                offset = offsets[frame_index]
                if offset is not None:
                    require(idle_frame is not None, f"Missing idle body reference: {actor}")
                    aligned.paste(idle_frame, (0, offset), mask=body_mask)
                    remove_islands(aligned)
                    require(aligned.getbbox()[3] == bottom, f"Body edit changed ground: {actor}/{label}")
                segments = BOWSTRINGS.get(clip, {}).get(frame_index) if actor == "goblin_archer" else None
                if segments:
                    aligned = repair_bowstring(aligned, segments)
                    require(aligned.getbbox() == (fitted_x, y, fitted_x + frame.width, bottom),
                            f"Bowstring changed frame bounds: {label}")
                sheet.paste(aligned, (frame_index * side, 0))
                frames[frame_index] = {"bounds": aligned.getbbox(),
                                       "source_bounds_in_old_frame": [round(edge, 2) for edge in mapped],
                                       "ground": bottom, "snap_size": cell.size}
        alpha = sorted(set(sheet.getchannel("A").getdata()))
        colors = opaque_colors(sheet)
        require(alpha == [0, 255] and colors <= set(palette), f"Invalid alpha or colors: {actor}/{clip}")
        require(all(crop_cell(sheet, i, count, 1).getbbox() == tuple(frame["bounds"])
                    for i, frame in enumerate(frames)), f"Incorrect output bounds: {actor}/{clip}")
        if clip == "idle" and body_mask:
            idle_frame = crop_cell(sheet, 0, count, 1)
        info["clips"][clip] = {"frame_count": count, "sheet_size": sheet.size, "alpha": alpha,
                               "palette_size": len(colors), "natural_grids": grids, "frames": frames}
        file = f"{clip}.png"
        outputs[ART / "actors" / actor / file] = (sheet, ASSETS / "Battle/Actors" / actor / file)
    info["clips"] = {clip: info["clips"][clip] for clip in clips}
    info["snapped_idle_height"] = ground - info["clips"]["idle"]["frames"][0]["bounds"][1]
    if info["snapped_idle_height"] != round(target_height):
        warnings.append(f"idle: snapped height {info['snapped_idle_height']}px vs. target {target_height:.1f}px")
    return info


def icon_sheet(executable, temporary, path, names, size, include, outputs):
    source = load(path)
    pixel_size = source.width / (ICON_COLS * size)
    canvas = snap(executable, path, temporary, pixel_size, 48)
    info = {}
    for i, name in enumerate(names):
        if not include(name):
            continue
        cell = crop_cell(canvas, i, ICON_COLS, ICON_ROWS)
        bounds = cell.getbbox()
        require(bounds is not None, f"Empty icon: {name}")
        content = cell.crop(bounds)
        used_size = pixel_size
        if max(content.size) > size:
            # 큰 소형 도안은 원본 칸만 더 굵은 격자로 스냅해 그림의 끝을 보존한다.
            raw = crop_cell(source, i, ICON_COLS, ICON_ROWS)
            raw_path = temporary.with_name("icon-cell.png")
            raw.save(raw_path)
            used_size *= max(content.size) / size
            while max(content.size) > size:
                cell = snap(executable, raw_path, temporary, used_size, 48)
                content = cell.crop(cell.getbbox())
                if max(content.size) > size:
                    used_size += 1
        require(max(content.size) <= size, f"{name} ({content.size}) does not fit {size}x{size}")
        image = Image.new("RGBA", (size, size))
        image.paste(content, ((size - content.width) // 2, (size - content.height) // 2))
        alpha = sorted(set(image.getchannel("A").getdata()))
        require(len(opaque_colors(image)) > 0 and set(alpha) <= {0, 255}, f"Invalid icon: {name}")
        effect = name.startswith("effect_")
        file = f"{name}{'_s' if size == 16 else ''}.png"
        asset = ASSETS / "UI/Sprites/Icons" / file
        if effect:
            asset = None
        outputs[ART / "icons" / file] = (image, asset)
        info[file] = {"source": path.name, "pixel_size": used_size, "size": image.size,
                      "bounds": image.getbbox(), "palette_size": len(opaque_colors(image)),
                      "alpha": alpha, "asset": str(asset.relative_to(ASSETS)) if asset else None}
    return info


def icons(executable, temporary, outputs):
    source = GENERATED / "icons"
    layout = json.loads((source / "layout.json").read_text())
    small = json.loads((source / "small.json").read_text())["small"]
    require((layout["icon"], layout["iconCols"], layout["iconRows"]) == (256, ICON_COLS, ICON_ROWS),
            "Unexpected icon canvas layout")
    sheets = layout["iconSheets"]
    names = [name for sheet in sheets for name in sheet]
    require(len(set(names)) == len(names) and set(small) <= set(names), "Invalid icon names")
    info = {}
    for index, sheet in enumerate(sheets):
        path = source / f"sheet-{index}.png"
        info.update(icon_sheet(executable, temporary, path, sheet, 32, lambda name: True, outputs))
        if any(name.startswith("effect_") for name in sheet):
            info.update(icon_sheet(executable, temporary, path, sheet, 16,
                                   lambda name: name.startswith("effect_"), outputs))
    info.update(icon_sheet(executable, temporary, source / "small-0.png", small, 16, lambda name: True, outputs))
    return info


def inspect_icons(folder, dimensions):
    info = {}
    for path in sorted(folder.glob("*.png")):
        image = load(path)
        side = dimensions(path)
        alpha = sorted(set(image.getchannel("A").getdata()))
        require(image.size == (side, side) and alpha == [0, 255],
                f"Incorrect dimensions or alpha: {path}")
        info[path.name] = {"size": image.size, "alpha": alpha, "bounds": image.getbbox(),
                           "palette_size": len(opaque_colors(image))}
    require(info, f"No icons found in {folder}")
    return info


def make_review(review, outputs, report):
    for actor, info in report["actors"].items():
        rows = []
        for clip, data in info["clips"].items():
            sheet = outputs[ART / "actors" / actor / f"{clip}.png"][0]
            count = data["frame_count"]
            rows.append([(f"{clip} {i + 1}", crop_cell(sheet, i, count, 1)) for i in range(count)])
        review_sheet(rows, review / f"actor-{actor}.png", scale=6)
    entries = [(path.stem, load(path)) for path in sorted((ART / "icons").glob("*.png"))]
    review_sheet([entries[i:i + 6] for i in range(0, len(entries), 6)], review / "icons.png")
    review_stages(review, outputs, report["backgrounds"])


def main():
    parser = argparse.ArgumentParser(description="Convert the final generated art to game sprites.")
    parser.add_argument("snapper", type=Path, help="Path to the Pixel Snapper executable")
    parser.add_argument("--review", type=Path, help="Write visual review sheets with 6x actor frames")
    parser.add_argument("--rebuild-ui-icons", action="store_true", help="Regenerate the existing UI icons")
    args = parser.parse_args()
    executable = args.snapper.resolve(strict=True)
    layout = json.loads((GENERATED / "actors/layout.json").read_text())
    require(layout["ppu"] == WORLD_PPU, "Actor layout uses a different target PPU")
    outputs = {}
    with TemporaryDirectory() as directory:
        temporary = Path(directory) / "snapped.png"
        report = {
            "pixels_per_unit": WORLD_PPU,
            "actors": {actor: actor_sheets(executable, temporary, actor, plan, outputs)
                       for actor, plan in layout["actors"].items()},
            "backgrounds": build_backgrounds(executable, temporary, outputs),
        }
        if args.rebuild_ui_icons:
            icons(executable, temporary, outputs)
    for path, (image, asset) in outputs.items():
        save_artwork(image, path, asset)
    subprocess.run([sys.executable, ART / "source/app-icon/compose.py", ART, ASSETS / "AppIcon"], check=True)
    effect_args = [sys.executable, "-B", ART / "source/fx/render-icons.py", executable]
    if args.review:
        effect_args.extend(("--review", args.review / "effect-icons.png"))
    subprocess.run(effect_args, check=True)
    report["ui_icons"] = inspect_icons(ASSETS / "UI/Sprites/Icons", lambda path: 16 if path.stem.endswith("_s") else 32)
    report["effect_icons"] = inspect_icons(ASSETS / "Battle/EffectIcons", lambda _: 10)
    report["app_icons"] = {}
    for name in ("icon.png", "adaptive-background.png", "adaptive-foreground.png"):
        image = load(ASSETS / "AppIcon" / name)
        report["app_icons"][name] = {"size": image.size, "alpha": sorted(set(image.getchannel("A").getdata())),
                                     "palette_size": len(opaque_colors(image))}
    if args.review:
        make_review(args.review, outputs, report)
    with TemporaryDirectory(dir=SOURCE) as directory:
        temporary = Path(directory) / "report.json"
        temporary.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        temporary.replace(SOURCE / temporary.name)
    print(f"Wrote {len(outputs)} artwork files and three app icons.")


if __name__ == "__main__":
    main()
