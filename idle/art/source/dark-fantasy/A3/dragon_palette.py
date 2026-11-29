"""불의 용의 원본 포즈에 다크 판타지 색표를 적용한다."""

# 비늘, 날개 막, 뿔·발톱, 역광의 대표 원본색과 대응 색이다.
SWATCHES = (
    ('1b1218', '1b141f'),
    ('351b19', '3f242b'),
    ('4f241f', '522d37'),
    ('9d2b36', '643440'),
    ('d13b41', '98484f'),
    ('f26661', 'c07772'),
    ('e28295', 'c88a8a'),
    ('b9522f', '724a46'),
    ('da7130', '986651'),
    ('f89c43', 'bd8463'),
    ('bb9fa7', '937b80'),
    ('decac2', 'bfaaa0'),
    ('f6ebe1', 'e8d7be'),
    ('c6c2f1', '8f9aaf'),
    ('d1cbf4', 'b1b6c6'),
    ('4d4749', '51414b'),
    ('605456', '64545e'),
    ('867d7f', '83717c'),
)
COLORS = tuple((bytes.fromhex(old), tuple(bytes.fromhex(new))) for old, new in SWATCHES)


def recolor(frame, pose):
    # 예고와 발사가 배경과 구별되도록 특수기 발광부의 픽셀은 원본색을 유지한다.
    glow = {'charge': (69, 26, 71, 29), 'charge-hold': (69, 26, 71, 29),
            'release': (70, 41, 77, 45)}.get(pose)
    mapped = {}
    pixels = []
    for index, pixel in enumerate(frame.getdata()):
        rgb = pixel[:3]
        x, y = index % frame.width, index // frame.width
        if not pixel[3] or (glow and glow[0] <= x < glow[2] and glow[1] <= y < glow[3]):
            pixels.append(pixel)
            continue
        if rgb not in mapped:
            mapped[rgb] = min(COLORS, key=lambda pair: sum(
                (channel - reference) ** 2 for channel, reference in zip(rgb, pair[0])))[1]
        pixels.append((*mapped[rgb], pixel[3]))
    output = frame.copy()
    output.putdata(pixels)
    return output
