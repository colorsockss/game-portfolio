"""승인된 원본 격자를 영웅·이끼 슬라임 시트와 초원 타일로 내보낸다."""

from PIL import Image

from pixels import ART, BATTLE, binary_alpha, save_asset

NATIVE = ART / 'source/dark-fantasy'
CLIPS = {'idle': 2, 'walk': 4, 'attack': 4, 'hit': 2, 'die': 3}


def actor_sheets(actor, filename, side, extra_clips):
    with Image.open(NATIVE / filename) as source:
        frame = binary_alpha(source.convert('RGBA'))
    if frame.size != (side, side) or frame.getbbox()[3] != 31:
        raise ValueError(f'Unexpected frame size or ground row: {filename}')
    for clip, count in {**CLIPS, **extra_clips}.items():
        sheet = Image.new('RGBA', (side * count, side))
        for index in range(count):
            sheet.paste(frame, (index * side, 0))
        save_asset(sheet, ART / 'actors' / actor / f'{clip}.png',
                   BATTLE / 'Actors' / actor / f'{clip}.png')


def main():
    actor_sheets('hero', 'stormblade.png', 32, {'cast': 4})
    actor_sheets('green_slime', 'moss-slime.png', 33, {'enter': 2})
    with Image.open(NATIVE / 'meadow.png') as source:
        meadow = source.convert('RGBA')
    if meadow.size != (144, 106) or meadow.getchannel('A').getextrema() != (255, 255):
        raise ValueError('Expected an opaque 144x106 meadow tile')
    save_asset(meadow, ART / 'backgrounds/meadow_far.png', BATTLE / 'Backgrounds/Far/meadow.png')
    (ART / 'backgrounds/meadow_near.png').unlink(missing_ok=True)
    (BATTLE / 'Backgrounds/Near/meadow.png').unlink(missing_ok=True)
    (BATTLE / 'Backgrounds/Near/meadow.png.meta').unlink(missing_ok=True)


if __name__ == '__main__':
    main()
