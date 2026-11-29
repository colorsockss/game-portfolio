"""A2 원본 포즈를 게임용 가로 시트와 8배 검수표로 내보낸다."""

import argparse
import sys
from pathlib import Path

from PIL import Image, ImageDraw

SOURCE = Path(__file__).resolve().parent
sys.path.insert(0, str(SOURCE.parent.parent / 'pixel8'))
from pixels import ART, BATTLE, enlarge, save_asset, save_png  # noqa: E402


# 셀과 접지 경계는 기존 시트의 중앙 피벗과 접지 위치를 유지한다.
ACTORS = {
    'goblin_scout': (42, 31),
    'goblin_archer': (42, 31),
    'goblin_shaman': (42, 31),
    'forest_boar': (54, 35),
}

CLIPS = {
    'idle': ('base', 'breath'),
    'walk': ('contact-a', 'pass-a', 'contact-b', 'pass-b'),
    'attack': ('base', 'windup', 'strike', 'breath'),
    'hit': ('recoil', 'base'),
    'die': ('recoil', 'fall', 'down'),
    'enter': ('contact-a', 'base'),
}

def read_poses(actor, side, ground, clips):
    poses = {}
    for name in dict.fromkeys(name for frames in clips.values() for name in frames):
        with Image.open(SOURCE / actor / f'{name}.png') as source:
            frame = source.convert('RGBA')
        alpha = frame.getchannel('A')
        box = alpha.getbbox()
        if frame.size != (side, side) or not box or box[3] != ground:
            raise ValueError(f'Unexpected frame size or ground row: {actor}/{name}')
        if set(alpha.getdata()) != {0, 255}:
            raise ValueError(f'Expected binary alpha: {actor}/{name}')
        if abs(box[0] + box[2] - side) > 1:
            raise ValueError(f'Expected horizontally centered art: {actor}/{name}')
        poses[name] = frame
    return poses


def export(actor, side, ground, review, preview_only):
    clips = CLIPS | {'idle': ('base', 'inhale')} if actor == 'forest_boar' else CLIPS
    poses = read_poses(actor, side, ground, clips)
    zoom = 8
    label_height = 26
    column_count = max(map(len, clips.values()))
    row_height = side * zoom + label_height
    board = Image.new('RGB', (side * zoom * column_count, row_height * len(clips)), '#242931')
    labels = ImageDraw.Draw(board)
    for row, (clip, names) in enumerate(clips.items()):
        name = f'{clip}.png'
        art = ART / 'actors' / actor / name
        unity = BATTLE / 'Actors' / actor / name
        for path in (art, unity):
            with Image.open(path) as existing:
                if existing.width != len(names) * existing.height:
                    raise ValueError(f'Unexpected source frame count: {path}')
        if not unity.with_suffix('.png.meta').is_file():
            raise ValueError(f'Missing Unity metadata: {unity}')
        sheet = Image.new('RGBA', (side * len(names), side))
        y = row * row_height
        labels.text((10, y + 6), f'{actor} / {clip} / {len(names)}', fill='#e5e2d7')
        labels.line((0, y + label_height + ground * zoom, board.width,
                     y + label_height + ground * zoom), fill='#495351')
        for index, pose in enumerate(names):
            frame = poses[pose]
            sheet.paste(frame, (index * side, 0))
            preview = enlarge(frame, zoom)
            board.paste(preview, (index * side * zoom, y + label_height), preview)
        if not preview_only:
            save_asset(sheet, art, unity)
    save_png(board, review / f'{actor}-contact-8x.png')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--review', required=True, type=Path)
    parser.add_argument('--preview-only', action='store_true')
    parser.add_argument('--actor', choices=ACTORS)
    args = parser.parse_args()
    for actor in (args.actor,) if args.actor else ACTORS:
        export(actor, *ACTORS[actor], args.review, args.preview_only)


if __name__ == '__main__':
    main()
