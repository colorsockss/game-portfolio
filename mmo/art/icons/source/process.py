# Codex image_gen으로 뽑은 아이콘(mmo/art/icons/source/)을 최종본(mmo/art/icons/, 256×256)으로 만든다(backlog 100).
#   - 아이템·효과·메뉴(투명 배경): 투명 여백을 잘라 정사각형 가운데에 두고(가장자리 6%를 비움) 줄인다. 칸마다 물건의 크기가 고르다.
#   - 스킬(skill_<직업>_sheet.png. 꽉 찬 정사각형 3×2): 칸으로 나눠 줄인다. 왼쪽 위부터 스킬 번호 차례다.
#   - 직업의 초상(portrait_sheet.png. 정사각형 3칸): 머리 둘레만 잘라 class_<직업 번호>.png로 줄인다.
#   - 메뉴와 행동(glyph_sheet.png. 검은 바탕의 단색 기호 5×2, Antigravity): 칸으로 나눠 밝기를 투명도로 바꾸고 한 색으로 칠한다.
# 저장소에 의존성을 더하지 않으려고 저장소 밖 가상환경의 Pillow로 돌린다(python3 -m venv ~/.venvs/art; ~/.venvs/art/bin/pip install pillow).
#
#   ~/.venvs/art/bin/python -I mmo/art/icons/source/process.py
import glob
import os

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.dirname(HERE)
SIZE = 256
MARGIN = 0.06


def fit_transparent(image):
    # 생성기가 물건 둘레에 남긴 옅은 연무(투명도 40 이하가 넓게 깔림)를 걷는다. 깨끗한 원본은 그대로 둔다.
    faint = image.getchannel("A").histogram()
    if sum(faint[9:41]) > image.width * image.height * 0.02:
        image.putalpha(image.getchannel("A").point(lambda a: 0 if a <= 40 else a))
    alpha = image.getchannel("A").point(lambda a: 255 if a > 8 else 0)
    box = alpha.getbbox()
    if box is None:
        raise SystemExit("the image is fully transparent")
    image = image.crop(box)
    inner = round(SIZE * (1 - 2 * MARGIN))
    scale = inner / max(image.size)
    image = image.resize((max(1, round(image.width * scale)), max(1, round(image.height * scale))), Image.LANCZOS)
    canvas = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    canvas.paste(image, ((SIZE - image.width) // 2, (SIZE - image.height) // 2), image)
    return canvas


SKILLS = {"knight": 101, "mage": 201, "archer": 301}


def skills(sheet, first):
    width, height = sheet.width / 3, sheet.height / 2
    # 이웃 칸의 색이 가장자리에 묻지 않게 칸마다 1%를 안으로 들인다.
    inset = width * 0.01
    for index in range(6):
        left, top = index % 3 * width, index // 3 * height
        cell = (round(left + inset), round(top + inset), round(left + width - inset), round(top + height - inset))
        yield f"skill_{first + index}", sheet.crop(cell).resize((SIZE, SIZE), Image.LANCZOS)


GLYPHS = ["menu_bag", "menu_character", "menu_skills", "menu_quest", "menu_settings",
          "action_attack", "action_auto", "action_force", "action_interact", "action_target"]
# 빈 이름은 아직 쓰는 곳이 없는 칸이다(지도, 경비병, 보스).
MARKS = ["npc_1", "npc_2", "npc_3", "npc_10", "npc_11", "menu_party", "action_send", "", "", ""]
BONE = (238, 230, 212)


def glyphs(sheet, names):
    ink = sheet.convert("L").point(lambda v: max(0, min(255, round((v - 40) * 255 / 170))))
    for index, name in enumerate(names):
        if not name:
            continue
        column, row = index % 5, index // 5
        cell = (sheet.width * column // 5, sheet.height * row // 2, sheet.width * (column + 1) // 5, sheet.height * (row + 1) // 2)
        icon = Image.new("RGBA", (cell[2] - cell[0], cell[3] - cell[1]), BONE + (0,))
        icon.putalpha(ink.crop(cell))
        yield name, fit_transparent(icon)


count = 0
for sheet, names in (("glyph_sheet.png", GLYPHS), ("glyph_npc_sheet.png", MARKS)):
    for name, final in glyphs(Image.open(os.path.join(HERE, sheet)).convert("RGB"), names):
        final.save(os.path.join(OUT, name + ".png"), optimize=True)
        count += 1
for job, first in SKILLS.items():
    for name, final in skills(Image.open(os.path.join(HERE, f"skill_{job}_sheet.png")).convert("RGB"), first):
        final.save(os.path.join(OUT, name + ".png"), optimize=True)
        count += 1
sheet = Image.open(os.path.join(HERE, "portrait_sheet.png")).convert("RGB")
for index, (left, top) in enumerate(((.13, .01), (.17, .0), (.16, .02)), 1):
    cell, side = sheet.height, round(sheet.height * .68)
    x, y = round((index - 1 + left) * cell), round(top * cell)
    sheet.crop((x, y, x + side, y + side)).resize((SIZE, SIZE), Image.LANCZOS).save(os.path.join(OUT, f"class_{index}.png"), optimize=True)
    count += 1
for source in sorted(glob.glob(os.path.join(HERE, "*.png"))):
    name = os.path.basename(source)
    if name.endswith("_sheet.png"):
        continue
    image = Image.open(source).convert("RGBA")
    final = fit_transparent(image)
    final.save(os.path.join(OUT, name), optimize=True)
    count += 1
print(f"{count} icons -> {OUT}")
