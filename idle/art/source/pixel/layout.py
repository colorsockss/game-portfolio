"""픽셀 아트 전환(2026-11-27)의 생성 입력을 만든다.

배우의 클립 시트(art/actors/<배우>/<클립>.png)마다 1536×1024 캔버스에 512×512 칸 3열×2행으로 프레임을 왼쪽 위부터 놓는다.
보스(BOSSES)는 표시 크기(1.65·1.9배)만큼 더 촘촘한 픽셀로 그려야 하므로 따로 1536×1024 캔버스에 768×768 칸 두 개씩 놓는다
(bosses/<배우>/<클립>-<n>.png, n번째 캔버스는 프레임 2n과 2n+1).
아이콘(art/icons/*.png, 이름순)은 1536×1024 캔버스에 256×256 칸 6열×4행으로 24개씩 놓는다(icons/sheet-<n>.png).
image_gen이 같은 배치로 다시 그리면 process.py가 같은 칸으로 자른다. 바탕은 투명이고, 칸 경계는 그리지 않는다.

    python layout.py <출력 폴더>
"""
import json
import sys
from pathlib import Path

from PIL import Image

ART = Path(__file__).resolve().parents[2]
CELL, COLS, ROWS = 512, 3, 2
CANVAS = (CELL * COLS, CELL * ROWS)
ICON, ICON_COLS, ICON_ROWS = 256, 6, 4
BOSSES = ("ogre_chief", "fire_dragon")
ARCHIVE = "previous-style-2026-11-27"
BOSS_CELL = 768


def cells(frames: int) -> list[tuple[int, int]]:
    """프레임 i가 놓이는 칸의 왼쪽 위(캔버스 픽셀)."""
    if frames > COLS * ROWS:
        raise ValueError(f"{frames} frames do not fit {COLS}x{ROWS} cells")
    return [((i % COLS) * CELL, (i // COLS) * CELL) for i in range(frames)]


def flat_sheets(actor: str) -> list[Path]:
    """전환 전의 클립 시트. 전환한 뒤에는 process.py가 옮겨 둔 이전 최종본을 읽는다."""
    archived = ART / "source/actors" / actor / ARCHIVE
    return list((archived if archived.is_dir() else ART / "actors" / actor).glob("*.png"))


def boss_box(actor: str) -> tuple[int, int, int, int]:
    """보스 프레임에서 잘라 768 칸에 키울 정사각형(프레임 좌표). 모든 프레임의 그림을 덮는 상자에 여백 8%를 둔다."""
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
    return (left, top, left + side, top + side)


def flat_icons() -> Path:
    archived = ART / "source/icons" / ARCHIVE
    return archived if archived.is_dir() else ART / "icons"


def main(out: Path) -> None:
    plan = {}
    bosses: dict[str, tuple[int, int, int, int]] = {}
    for actor in sorted(p for p in (ART / "actors").iterdir() if p.is_dir()):  # 이름은 지금 폴더에서, 그림은 flat_sheets에서
        for sheet in sorted(flat_sheets(actor.name)):
            im = Image.open(sheet).convert("RGBA")
            size = im.height
            frames = im.width // size
            canvas = Image.new("RGBA", CANVAS, (0, 0, 0, 0))
            for i, (x, y) in enumerate(cells(frames)):
                frame = im.crop((i * size, 0, (i + 1) * size, size)).resize((CELL, CELL), Image.Resampling.LANCZOS)
                canvas.alpha_composite(frame, (x, y))
            target = out / actor.name / f"{sheet.stem}.png"
            target.parent.mkdir(parents=True, exist_ok=True)
            canvas.save(target)
            plan.setdefault(actor.name, {})[sheet.stem] = {"frames": frames, "frameSize": size}
            if actor.name in BOSSES:
                box = bosses.setdefault(actor.name, boss_box(actor.name))
                for n in range(0, frames, 2):
                    pair = Image.new("RGBA", CANVAS, (0, 0, 0, 0))
                    for k in range(min(2, frames - n)):
                        x = (n + k) * size
                        frame = im.crop((x + box[0], box[1], x + box[2], box[3])).resize((BOSS_CELL, BOSS_CELL), Image.Resampling.LANCZOS)
                        pair.alpha_composite(frame, (k * BOSS_CELL, (CANVAS[1] - BOSS_CELL) // 2))
                    target = out / "bosses" / actor.name / f"{sheet.stem}-{n // 2}.png"
                    target.parent.mkdir(parents=True, exist_ok=True)
                    pair.save(target)
    icons = sorted(p.stem for p in flat_icons().glob("*.png"))
    sheets = []
    for n in range(0, len(icons), ICON_COLS * ICON_ROWS):
        names = icons[n:n + ICON_COLS * ICON_ROWS]
        canvas = Image.new("RGBA", CANVAS, (0, 0, 0, 0))
        for i, name in enumerate(names):
            icon = Image.open(flat_icons() / f"{name}.png").convert("RGBA").resize((ICON, ICON), Image.Resampling.LANCZOS)
            canvas.alpha_composite(icon, ((i % ICON_COLS) * ICON, (i // ICON_COLS) * ICON))
        target = out / "icons" / f"sheet-{len(sheets)}.png"
        target.parent.mkdir(parents=True, exist_ok=True)
        canvas.save(target)
        sheets.append(names)
    (out / "layout.json").write_text(json.dumps({
        "cell": CELL, "cols": COLS, "rows": ROWS, "actors": plan,
        "bossCell": BOSS_CELL, "bossBoxes": bosses,
        "icon": ICON, "iconCols": ICON_COLS, "iconRows": ICON_ROWS, "iconSheets": sheets,
    }, indent=1))


if __name__ == "__main__":
    main(Path(sys.argv[1]))
