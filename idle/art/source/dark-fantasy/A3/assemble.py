"""오른쪽을 보는 몬스터의 네이티브 포즈를 기존 프레임 순서에 맞춰 내보낸다."""

import argparse
import os
import re
import sys
from pathlib import Path
from tempfile import NamedTemporaryFile

from PIL import Image, ImageDraw

from dragon_palette import recolor

SOURCE = Path(__file__).resolve().parent
sys.path.insert(0, str(SOURCE.parent.parent / 'pixel8'))

from pixels import ART, BATTLE, enlarge, save_asset  # noqa: E402

# 기존 중앙 피벗에서 발까지의 거리(각각 11, 14, 22, 26픽셀)를 유지한다.
ACTORS = {
    'frost_wolf': (48, 35),
    'rock_golem': (52, 40),
    'ogre_chief': (68, 56),
    'fire_dragon': (88, 70),
}
CLIPS = {
    'idle': ('base', 'breath'),
    'walk': ('walk-a', 'pass-a', 'walk-b', 'pass-b'),
    'enter': ('walk-a', 'walk-b'),
    'attack': ('base', 'wind-up', 'strike', 'breath'),
    'hit': ('recoil', 'base'),
    'die': ('base', 'fall', 'down'),
}
SPECIAL = ('special-ready', 'charge', 'charge-hold', 'release', 'special-recover')
RECT = re.compile(
    r'(      name: (\w+)\n      rect:\n        serializedVersion: 2\n)'
    r'        x: \d+\n        y: 0\n        width: \d+\n        height: \d+\n'
)


def load_frame(path, side, ground):
    with Image.open(path) as source:
        frame = source.convert('RGBA')
    box = frame.getbbox()
    if (frame.size != (side, side) or box is None or box[3] != ground
            or abs(box[0] + box[2] - side) > 1
            or set(frame.getchannel('A').getdata()) != {0, 255}):
        raise ValueError(f'Invalid canvas, ground, centering or alpha: {path}')
    return frame


def slice_metadata(text, actor, clip, side, count):
    names = {f'{actor}_{clip}_{index}': index for index in range(count)}
    found = set()

    def replace(match):
        name = match[2]
        if name not in names or name in found:
            raise ValueError(f'Unexpected sprite name: {name}')
        found.add(name)
        return (f'{match[1]}        x: {names[name] * side}\n        y: 0\n'
                f'        width: {side}\n        height: {side}\n')

    updated = RECT.sub(replace, text)
    if found != names.keys():
        raise ValueError(f'Unexpected sprite metadata: {actor}/{clip}')
    return updated


def save_metadata(path, metadata):
    with NamedTemporaryFile(dir=path.parent, prefix='.', suffix='.tmp', delete=False) as temporary:
        scratch = Path(temporary.name)
    try:
        scratch.write_text(metadata)
        scratch.chmod(0o644)
        os.replace(scratch, path)
    finally:
        scratch.unlink(missing_ok=True)


def contact_sheet(actor, sheets, side, ground, directory):
    scale = 8
    cell = side * scale
    margin = 16
    label = 24
    cols = max(sheet.width // side for sheet in sheets.values())
    board = Image.new('RGB', (margin + cols * (cell + margin),
                             margin + len(sheets) * (cell + label + margin)), '#25242f')
    draw = ImageDraw.Draw(board)
    for row, (clip, sheet) in enumerate(sheets.items()):
        for index in range(sheet.width // side):
            x = margin + index * (cell + margin)
            y = margin + row * (cell + label + margin)
            draw.text((x, y), f'{actor} / {clip}  {index + 1}/{sheet.width // side}', fill='#dedbe8')
            y += label
            draw.rectangle((x, y, x + cell - 1, y + cell - 1), fill='#302e3c')
            draw.line((x, y + ground * scale, x + cell - 1, y + ground * scale), fill='#504c61')
            frame = enlarge(sheet.crop((index * side, 0, (index + 1) * side, side)), scale)
            board.paste(frame, (x, y), frame)
    directory.mkdir(parents=True, exist_ok=True)
    board.save(directory / f'{actor}-contact-x8.png')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--review', type=Path)
    options = parser.parse_args()
    outputs = []
    for actor, (side, ground) in ACTORS.items():
        clips = dict(CLIPS)
        if actor in {'ogre_chief', 'fire_dragon'}:
            clips['special'] = SPECIAL
        sheets = {}
        for clip, pose_names in clips.items():
            art = ART / 'actors' / actor / f'{clip}.png'
            unity = BATTLE / 'Actors' / actor / art.name
            meta = unity.with_suffix('.png.meta')
            with Image.open(art) as existing:
                if existing.width != existing.height * len(pose_names):
                    raise ValueError(f'Unexpected original frame count: {art}')
            sheet = Image.new('RGBA', (side * len(pose_names), side))
            for index, name in enumerate(pose_names):
                pose = load_frame(SOURCE / actor / 'poses' / f'{name}.png', side, ground)
                if actor == 'fire_dragon':
                    pose = recolor(pose, name)
                sheet.paste(pose, (index * side, 0))
            current_meta = meta.read_text()
            updated_meta = slice_metadata(current_meta, actor, clip, side, len(pose_names))
            if options.check:
                with Image.open(art) as art_image, Image.open(unity) as unity_image:
                    if (art_image.size != sheet.size or art_image.convert('RGBA').tobytes() != sheet.tobytes()
                            or unity_image.size != sheet.size or art.read_bytes() != unity.read_bytes()
                            or current_meta != updated_meta):
                        raise ValueError(f'Export does not match source: {art}')
            else:
                outputs.append((sheet, art, unity, meta, updated_meta))
            sheets[clip] = sheet
        if options.review:
            contact_sheet(actor, sheets, side, ground, options.review)
    for sheet, art, unity, meta, updated_meta in outputs:
        save_asset(sheet, art, unity)
        if meta.read_text() != updated_meta:
            save_metadata(meta, updated_meta)


if __name__ == '__main__':
    main()
