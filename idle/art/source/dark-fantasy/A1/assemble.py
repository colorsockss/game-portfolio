"""네 배우의 네이티브 포즈 아틀라스에서 전투용 스트립을 만든다."""

import argparse
from dataclasses import dataclass
from pathlib import Path

from PIL import Image, ImageDraw

SOURCE = Path(__file__).resolve().parent
ART = SOURCE.parents[2]
UNITY_ACTORS = ART.parent / 'client/Assets/Battle/Actors'
ATLAS_COLUMNS = 4
POSE_NAMES = (
    'base', 'breathe', 'step_a', 'step_b',
    'pass_a', 'pass_b', 'windup', 'strike',
    'recoil', 'fall', 'down', 'ready',
    'release',
)
CLIP_COUNTS = {'idle': 2, 'walk': 4, 'attack': 4, 'hit': 2, 'die': 3, 'cast': 4, 'enter': 2}


@dataclass(frozen=True)
class Actor:
    cell: int
    ground: int
    clips: dict[str, tuple[str, ...]]


def clips(extra, *, recovery='breathe'):
    return {
        'idle': ('base', 'breathe'),
        'walk': ('step_a', 'pass_a', 'step_b', 'pass_b'),
        # ActorClips에서 공격과 시전의 타격은 0부터 세어 2번 프레임이다.
        'attack': ('base', 'windup', 'strike', recovery),
        'hit': ('recoil', recovery),
        'die': ('recoil', 'fall', 'down'),
        **extra,
    }


ACTORS = {
    'hero': Actor(40, 31, clips({'cast': ('breathe', 'ready', 'release', 'base')})),
    'green_slime': Actor(33, 31, clips({'enter': ('ready', 'base')}, recovery='pass_b')),
    'poison_slime': Actor(42, 27, clips({'enter': ('ready', 'base')})),
    'spirit_wolf': Actor(74, 49, clips({'enter': ('ready', 'base')})),
}


def load_poses(actor_id, actor):
    side = actor.cell
    path = SOURCE / f'{actor_id}-poses.png'
    with Image.open(path) as source:
        atlas = source.convert('RGBA')
    rows = (len(POSE_NAMES) + ATLAS_COLUMNS - 1) // ATLAS_COLUMNS
    if atlas.size != (ATLAS_COLUMNS * side, rows * side):
        raise ValueError(f'Unexpected atlas dimensions: {path}')
    poses = {}
    for name in dict.fromkeys(pose for sequence in actor.clips.values() for pose in sequence):
        index = POSE_NAMES.index(name)
        x, y = index % ATLAS_COLUMNS * side, index // ATLAS_COLUMNS * side
        frame = atlas.crop((x, y, x + side, y + side))
        alpha = frame.getchannel('A')
        bounds = alpha.getbbox()
        if set(alpha.getdata()) != {0, 255} or not bounds:
            raise ValueError(f'Expected binary alpha and a visible pose: {actor_id}/{name}')
        left, _, right, bottom = bounds
        if bottom != actor.ground or left + right - 2 * (side // 2) not in (-1, 0):
            raise ValueError(f'Unexpected pose anchor: {actor_id}/{name} {bounds}')
        poses[name] = frame
    return poses


def make_strips(actor_id, actor, art_folder):
    side = actor.cell
    poses = load_poses(actor_id, actor)
    strips = {}
    for clip, sequence in actor.clips.items():
        art_path = art_folder / f'{clip}.png'
        count = CLIP_COUNTS[clip]
        with Image.open(art_path) as current:
            if current.width != current.height * count or len(sequence) != count:
                raise ValueError(f'Frame count changed: {art_path}')
        strip = Image.new('RGBA', (side * count, side))
        for index, pose in enumerate(sequence):
            strip.paste(poses[pose], (index * side, 0))
        strips[clip] = strip
    return strips


def contact_sheet(actor_id, strips, output):
    scale = 8
    # 큰 여백이 있는 배우도 원본 픽셀 배율은 유지하면서 한 화면에서 비교한다.
    frames = [
        strip.crop((x, 0, x + strip.height, strip.height))
        for strip in strips.values()
        for x in range(0, strip.width, strip.height)
    ]
    bounds = [frame.getbbox() for frame in frames]
    left = min(box[0] for box in bounds) - 2
    top = max(0, min(box[1] for box in bounds) - 2)
    right = max(box[2] for box in bounds) + 2
    bottom = max(box[3] for box in bounds) + 2
    cell_width = (right - left) * scale
    cell_height = (bottom - top) * scale
    label_width, label_height = 96, 24
    preview = Image.new('RGB', (
        label_width + cell_width * 4, label_height + cell_height * len(strips)
    ), '#202b32')
    draw = ImageDraw.Draw(preview)
    draw.text((12, 6), actor_id, fill='#d9e2e3')
    for row, (clip, strip) in enumerate(strips.items()):
        y = label_height + row * cell_height
        draw.text((12, y + 12), clip, fill='#d9e2e3')
        for index in range(strip.width // strip.height):
            x = label_width + index * cell_width
            draw.rectangle((x, y, x + cell_width - 1, y + cell_height - 1),
                           fill='#253238' if index % 2 == 0 else '#29363b')
            origin = index * strip.height
            frame = strip.crop((origin, 0, origin + strip.height, strip.height))
            frame = frame.crop((left, top, right, bottom))
            enlarged = frame.resize((cell_width, cell_height), Image.Resampling.NEAREST)
            preview.paste(enlarged, (x, y), enlarged)
    preview.save(output / f'{actor_id}-x8.png')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true',
                        help='Check the saved art and Unity strips against the source atlases.')
    parser.add_argument('--preview-dir', type=Path, help='Write 8× contact sheets here.')
    args = parser.parse_args()
    if args.preview_dir:
        args.preview_dir.mkdir(parents=True, exist_ok=True)

    planned = {}
    for actor_id, actor in ACTORS.items():
        art_folder = ART / 'actors' / actor_id
        planned[actor_id] = make_strips(actor_id, actor, art_folder)
    for actor_id, strips in planned.items():
        for clip, strip in strips.items():
            for target in (ART / 'actors', UNITY_ACTORS):
                path = target / actor_id / f'{clip}.png'
                if args.check:
                    with Image.open(path) as current:
                        if (current.size != strip.size
                                or current.convert('RGBA').tobytes() != strip.tobytes()):
                            raise ValueError(f'Strip does not match the source atlas: {path}')
                else:
                    temporary = path.with_suffix('.png.tmp')
                    strip.save(temporary, format='PNG')
                    temporary.replace(path)
        if args.preview_dir:
            contact_sheet(actor_id, strips, args.preview_dir)
        print(f'{actor_id}: {len(strips)} clips, {sum(s.width // s.height for s in strips.values())} frames')


if __name__ == '__main__':
    main()
