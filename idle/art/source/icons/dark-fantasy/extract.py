"""생성 시트를 셀별로 스냅한 뒤 정수 픽셀 캔버스에 가운데 정렬한다.

사용법: python3 extract.py /path/to/spritefusion-pixel-snapper [출력 폴더]
"""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image

SOURCE = Path(__file__).resolve().parent
ART = SOURCE.parents[2]

# 시트, 왼쪽 위부터의 셀 번호, 이름, 일반·소형 스냅 간격.
# 0은 스냅퍼의 자동 감지를 쓰고 None은 해당 크기의 출력이 없다는 뜻이다.
ICONS = (
    ("gear", 0, "slot_weapon", 0, 33),
    ("gear", 1, "slot_armor", 27, 31),
    ("gear", 2, "slot_accessory", 24, 36),
    ("gear", 3, "main_equipment", 27, None),
    ("gear", 4, "main_inventory", 27, None),
    ("gear", 5, "main_rebirth", 26, None),
    ("controls", 3, "main_settings", 33, 40),
    ("gear", 7, "main_upgrade", 26, None),
    ("gear", 8, "main_skills", 29, None),
    ("combat", 0, "skill_fireball", 24, 32),
    ("combat", 1, "skill_heal", 25, 36),
    ("combat", 2, "skill_roar", 28, 35),
    ("combat", 3, "skill_slash", 25, 34),
    ("combat", 4, "skill_volley", 26, 32),
    ("combat", 5, "skill_wolf", 27, 34),
    ("combat", 6, "stat_attack", 28, 35),
    ("combat", 7, "stat_critChance", 29, 37),
    ("combat", 8, "stat_maxHp", 0, 36),
    ("effects", 0, "effect_attackUp", 27, 34),
    ("effects", 1, "effect_burn", 25, 34),
    ("effects", 2, "effect_cleanse", 25, 37),
    ("effects", 3, "effect_moveSlow", 26, 33),
    ("effects", 4, "effect_poison", 24, 32),
    ("effects", 5, "effect_regen", 28, 35),
    ("effects", 6, "effect_shield", 26, 35),
    ("effects", 7, "effect_slow", 30, 38),
    ("effects", 8, "effect_stun", 29, 36),
    ("interface", 0, "currency_gold", 32, 39),
    ("controls", 5, "currency_exp", 31, 38),
    ("interface", 2, "main_logout", 30, None),
    ("controls", 8, "ui_boss", 30, 38),
    ("interface", 4, "ui_close", 24, 32),
    ("controls", 2, "ui_level", 31, None),
    ("interface", 6, "ui_lock", 28, None),
    ("interface", 7, "ui_prev", 25, 31),
    ("interface", 8, "ui_next", 25, 31),
    ("controls", 1, "ui_spinner", 32, 36),
)

# 소형 아이콘에서 스냅으로 합쳐진 획과 모서리의 수동 픽셀 편집.
# 점은 투명 픽셀이다.
RETOUCH = {
    "currency_gold_s": (
        ("..oooo..", ".ohhhso.", "ohgbgbso", "ohggggso", "ohgbggso", "ogggssso", ".osssso.", "..oooo.."),
        dict(o="#201815", h="#ffe0a0", g="#cc9b4f", b="#a96d33", s="#875528"),
    ),
    "ui_close_s": (
        (".oooooo.", "orrssrro", "orwrrwro", "osrwwrso", "osrwwrso", "orwrrwro", "odddddo", ".oooooo."),
        dict(o="#15171a", r="#873534", s="#6b282c", d="#482326", w="#f9d9a6"),
    ),
    "stat_maxHp_s": (
        (".oo..oo.", "ohhoosso", "ohrrrrso", "orrrrrso", ".orrrso.", "..orso..", "...oo...", "........"),
        dict(o="#1b1518", h="#df8277", r="#b14e4f", s="#8b3439"),
    ),
    "skill_heal_s": (
        ("...oo...", "...hro..", "..ohro..", ".hhghhho", ".orrhrro", "..orho..", "...oo...", "........"),
        dict(o="#182322", h="#a1ebbc", r="#5dba93", g="#f6d37c"),
    ),
}


def hard_alpha(image):
    image.putalpha(image.getchannel("A").point(lambda a: 255 if a >= 128 else 0))
    return image


def cell(sheet, index):
    x, y = index % 3, index // 3
    box = (round(x * sheet.width / 3), round(y * sheet.height / 3),
           round((x + 1) * sheet.width / 3), round((y + 1) * sheet.height / 3))
    image = sheet.crop(box)
    left, top, right, bottom = hard_alpha(image.copy()).getbbox()
    return image.crop((left - 28, top - 28, right + 28, bottom + 28))


def edit_pixels(name):
    rows, colors = RETOUCH[name]
    image = Image.new("RGBA", (8, 8))
    for y, row in enumerate(rows):
        for x, key in enumerate(row):
            if key != ".":
                rgb = bytes.fromhex(colors[key][1:])
                image.putpixel((x, y), (*rgb, 255))
    return image


def main():
    snapper = Path(sys.argv[1]).resolve()
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else ART / "icons"
    out.mkdir(parents=True, exist_ok=True)
    sheets = {name: Image.open(SOURCE / f"{name}.png").convert("RGBA") for name, *_ in ICONS}

    with TemporaryDirectory() as temporary:
        src = Path(temporary) / "cell.png"
        dst = Path(temporary) / "snapped.png"
        for sheet, index, key, large, small in ICONS:
            cell(sheets[sheet], index).save(src)
            for native, suffix, step in ((12, "", large), (8, "_s", small)):
                if step is None:
                    continue
                name = key + suffix
                args = [str(snapper), str(src), str(dst), "18" if step else "24"]
                if step:
                    args.extend(("--pixel-size", str(step)))
                subprocess.run(args, check=True, stdout=subprocess.DEVNULL)
                image = hard_alpha(Image.open(dst).convert("RGBA"))
                image = image.crop(image.getbbox())
                if max(image.size) > native:
                    raise ValueError(f"{name}: {image.size} does not fit {native}px")
                canvas = Image.new("RGBA", (native, native))
                canvas.paste(image, ((native - image.width) // 2, (native - image.height) // 2))
                if name in RETOUCH:
                    canvas = edit_pixels(name)
                canvas.save(out / f"{name}.png", optimize=True)


if __name__ == "__main__":
    main()
