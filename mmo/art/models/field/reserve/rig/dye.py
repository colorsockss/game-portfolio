"""짐승과 장비 재질에서 공유하는 방향성 잡음, 털과 색 혼합."""
import numpy as np

from surface_bake import smooth


def noise(u, v):
    # 두 축의 길이를 따로 잡아 몸을 타고 흐르는 털 방향을 만든다.
    i = np.floor(u).astype('i')
    j = np.floor(v).astype('i')
    a, b = smooth(0., 1., u - i), smooth(0., 1., v - j)

    def corner(x, y):
        bits = ((i + x) * 73856093) ^ ((j + y) * 19349663)
        bits = (bits ^ (bits >> 13)) * 1103515245
        return ((bits >> 9) & 65535).astype('f') / 32767.5 - 1.

    return (1. - b) * ((1. - a) * corner(0, 0) + a * corner(1, 0)) + b * ((1. - a) * corner(0, 1) + a * corner(1, 1))


def fur(x, y, z, back, long):
    # 등은 뒤로, 갈기는 아래로, 다리는 발끝으로 빗는다. 잔털과 큰 털뭉치의 굵기를 다르게 둔다.
    leg = smooth(back * .52, back * .33, z)
    neck = smooth(-.28, -.72, y)
    fall = .38 + .46 * neck
    cross = (1. - leg) * (z + y * fall + .57 * abs(x)) + leg * (y + abs(x) * .86)
    along = y - .84 * z + x * .29
    warp = noise(x * 9. + z * 4., y * 5. - z * 5.)
    strand = cross + .025 * warp + .006 * np.sin(61. * along + 3. * warp)
    lock = noise(strand * 32., along * (8. if long else 14.))
    fiber = noise((strand + .004 * lock) * 164., along * (19. if long else 35.))
    return .82 * lock + .86 * fiber + .33 * noise(strand * 284., along * 52.)


def mix(layer, mask, target):
    if layer.ndim == 2:
        mask = mask[:, None]
    layer += mask * (target - layer)
