"""픽셀 아트(32 px/unit, 단순한 명암, 2026-11-27)의 배우 생성 입력을 만든다.

배우마다 모든 프레임의 그림을 덮는 정사각형(여백 8%)을 이전 최종본(평면 그림)에서 잘라 칸에 키운다. 칸 크기는 그 상자가
32 px/unit와 표시 크기(Monsters·Summons.size)로 그려질 때 원본 1픽셀이 생성 캔버스에서 10픽셀 이상이 되도록 고른다.
image_gen은 1픽셀을 8–12 출력 픽셀로 그리므로, 이보다 작으면 같은 픽셀이 둘로 늘어난다.

- 512: 1536×1024 캔버스에 3열×2행, 프레임 6개
- 768: 1536×1024 캔버스에 2열(y 128–896), 프레임 2개
- 1024: 1024×1024 캔버스에 1개

출력: <폴더>/<배우>/<클립>-<n>.png와 layout.json(배우마다 tier, box, size, 캔버스마다 프레임 번호).

    python layout_hq.py <출력 폴더>
"""
import json
import sys
from pathlib import Path

from PIL import Image

from layout import ART, flat_sheets

DATA = ART.parent / "shared/data-schema/data"
TARGET_PPU = 32
OLD_PPU = 150
MIN_GRID = 10
TIERS = (512, 768, 1024)


def sizes() -> dict[str, float]:
    """그림 폴더 이름을 표시 크기에 대응시킨다. 비어 있는 보스는 BOSS_LOOK의 1.6을 쓴다."""
    found = {}
    for table in ("Heroes", "Monsters", "Summons"):
        for row in json.loads((DATA / f"{table}.json").read_text()):
            clips = row.get("clips") or ("hero" if table == "Heroes" else None)
            if clips:
                size = row.get("size")
                if size is None:
                    size = 1.6 if row.get("isBoss") else 1.0
                if found.setdefault(clips, size) != size:
                    raise ValueError(f"Conflicting display sizes for {clips}")
    return found


def union_box(actor: str) -> tuple[int, int, int, int, int]:
    """모든 프레임의 그림을 덮는 정사각형(프레임 좌표)과 프레임 크기."""
    union = None
    for sheet in flat_sheets(actor):
        im = Image.open(sheet).convert("RGBA")
        size = im.height
        for i in range(im.width // size):
            box = im.crop((i * size, 0, (i + 1) * size, size)).getchannel("A").point(lambda v: 255 if v > 128 else 0).getbbox()
            if box:
                union = box if union is None else (min(union[0], box[0]), min(union[1], box[1]), max(union[2], box[2]), max(union[3], box[3]))
    side = min(size, round(max(union[2] - union[0], union[3] - union[1]) * 1.08))
    cx, cy = (union[0] + union[2]) // 2, (union[1] + union[3]) // 2
    left = min(max(cx - side // 2, 0), size - side)
    top = min(max(cy - side // 2, 0), size - side)
    return (left, top, left + side, top + side, size)


def main(out: Path) -> None:
    plan = {}
    scale = sizes()
    for actor in sorted(p.name for p in (ART / "actors").iterdir() if p.is_dir()):
        *box, frame = union_box(actor)
        art = (box[2] - box[0]) * TARGET_PPU / OLD_PPU * scale[actor]
        tier = next((t for t in TIERS if t / art >= MIN_GRID), TIERS[-1])
        per = {512: 6, 768: 2, 1024: 1}[tier]
        canvas_size = (1024, 1024) if tier == 1024 else (1536, 1024)
        clips = {}
        for sheet in sorted(flat_sheets(actor)):
            im = Image.open(sheet).convert("RGBA")
            frames = im.width // im.height
            canvases = []
            for n in range(0, frames, per):
                canvas = Image.new("RGBA", canvas_size, (0, 0, 0, 0))
                indices = list(range(n, min(n + per, frames)))
                for k, i in enumerate(indices):
                    x = i * frame
                    cell = im.crop((x + box[0], box[1], x + box[2], box[3])).resize((tier, tier), Image.Resampling.LANCZOS)
                    at = {512: ((k % 3) * 512, (k // 3) * 512), 768: (k * 768, 128), 1024: (0, 0)}[tier]
                    canvas.alpha_composite(cell, at)
                target = out / actor / f"{sheet.stem}-{n // per}.png"
                target.parent.mkdir(parents=True, exist_ok=True)
                canvas.save(target)
                canvases.append(indices)
            clips[sheet.stem] = {"frames": frames, "canvases": canvases}
        plan[actor] = {"size": scale[actor], "frameSize": frame, "box": box, "tier": tier, "grid": round(tier / art, 2), "clips": clips}
    (out / "layout.json").write_text(json.dumps({"ppu": TARGET_PPU, "actors": plan}, indent=1))


if __name__ == "__main__":
    main(Path(sys.argv[1]))
