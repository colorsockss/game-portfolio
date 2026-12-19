"""용광로의 원본 철골과 플라이휠은 보존하고 눌어붙은 뒷면 기어만 두 축으로 다시 깎는다."""
import math

import numpy as np

# 블렌더의 Y, Z(m). FBX를 읽은 언리얼의 위치는 (-Y, Z) * 100으로 변환된다.
HUB = (.155, 2.88)
PINION = (-1.195, 2.88)
TEETH = (30, 18)
MODULE = 2 * (HUB[0] - PINION[0]) / sum(TEETH)


def original(mesh):
    points = np.array([v.co[:] for v in mesh.vertices])
    tri = np.array([f.vertices[:] for f in mesh.polygons])
    mapping = np.array([p.uv[:] for p in mesh.uv_layers.active.data]).reshape(-1, 3, 2)
    normals = np.array([v.vector[:] for v in mesh.corner_normals]).reshape(-1, 3, 3)
    x, y, z = points[tri].mean(axis=1).T
    # 바닥에는 양쪽을 잇는 가로대와 작은 고정 밸브가 있다.
    shaft = (z > .515) & ~((z < 1.4) & (y < -2.0))
    flywheel = shaft & (x >= -.936) & (x < .135)
    stand = ~shaft | (x < -.936) | (x > .842)
    assert not (flywheel & stand).any()
    assert 17000 < flywheel.sum() < 19000 and 21000 < stand.sum() < 23000
    for spin, mask in enumerate((stand, flywheel)):
        ids, subset = np.unique(tri[mask], return_inverse=True)
        part = points[ids].copy()
        if spin:
            # 테두리 높이를 방위별로 재어 편심과 타원 성분만 빼고 주물과 리벳 요철은 남긴다.
            radius = np.linalg.norm(part[:, 1:] - HUB, axis=1)
            weight = np.clip((radius - .68) / 1.22, 0., 1.)[:, None]
            part[:, 1:] -= weight * (.042, .115)
            v = part[:, 1:] - HUB
            part[:, 1:] += weight * (v @ np.array([[-.009, .004], [.004, .009]]))
            # 절단면은 회전하는 칼라 안쪽에 넣고 고정 지지대와 간격을 확보한다.
            near = radius < 1.01
            axle = part[near, 0]
            part[near, 0] = axle + .71*np.maximum(0., -.705-axle) - .76*np.maximum(0., axle+.05)
        else:
            # 긴 삼각형 중 앞면을 가로지른 두 정점도 칼라 안으로 들어오게 한다.
            cap = (part[:, 0] < 0.) & (part[:, 2] > 1.4)
            part[cap, 0] = np.minimum(part[cap, 0], -.921)
        yield spin, part, subset.reshape(-1, 3), mapping[mask], normals[mask]


def teeth(count, phase):
    """20도 인벌류트 치면을 피치원에서 맞춘다. 주물의 간극은 양쪽 치면에서 뺀다."""
    pitch = .5 * MODULE * count
    pressure = math.radians(20)
    base = pitch * math.cos(pressure)
    root, tip = pitch - 1.28 * MODULE, pitch + MODULE
    def angle(r):
        a = math.acos(min(1., base / r))
        return .45 * math.pi / count + math.tan(pressure) - pressure - math.tan(a) + a

    curve = [(root, angle(root)+.008)] + [(r, angle(r)) for r in (max(base, root+.003), pitch, tip)]
    for i in range(count):
        a = (i + phase) * math.tau / count
        for sign, edge in ((-1, curve), (1, reversed(curve))):
            for r, b in edge:
                yield a + sign * b, r

def assemble(mesh):
    points, faces, uvs, split, colours = [], [], [], [], []
    # 점 단위로 강체를 구분하면 같은 재질 한 섹션으로 네 거리 단계를 유지할 수 있다.
    def tag(spin, alloy=0.):
        return (float(spin == 1), float(spin == 2), alloy, 1.)

    for spin, part, subset, mapping, normals in original(mesh):
        faces.extend((subset + len(points)).tolist())
        points.extend(part.tolist())
        colours.extend([tag(spin)] * len(part))
        uvs.extend(mapping.reshape(-1, 2).tolist())
        split.extend(normals.reshape(-1, 3).tolist())
    first = len(faces)

    def lathe(spin, center, alloy, contour, profile):
        # 정면부터 옆면, 뒷면 순서로 돌아간다. 반경 0은 톱니 외곽을 따른다.
        start = len(points)
        n = len(contour)
        for j, (x, radius) in enumerate(profile):
            for i, (a, r) in enumerate(contour):
                r = radius if radius else r
                points.append((x, center[0] + r * math.cos(a), center[1] + r * math.sin(a)))
                if j:
                    b, c = start + j*n + i, start + j*n + (i+1) % n
                    faces.extend(((b-n, c-n, b), (b, c-n, c)))
        for back in (0, 1):
            base = start + back * n * (len(profile) - 1)
            k = len(points)
            points.append((profile[-back][0], *center))
            for i in range(n):
                b, c = base + i, base + (i+1) % n
                faces.append((k, b, c) if back else (k, c, b))
        colours.extend([tag(spin, alloy)] * (len(points) - start))

    def drum(spin, axis, alloy, x1, x2, r, count=40):
        edge = min(.022, .15 * r, (x2 - x1)*.18)
        ring = [(math.tau*i/count, r) for i in range(count)]
        lathe(spin, axis, alloy, ring,
              ((x1, r-edge), (x1+edge, r), (x2-edge, r), (x2, r-edge)))

    # 앞쪽 절개선을 베어링과 회전 원판 양쪽 안으로 가려 단면이 열리지 않게 한다.
    drum(0, HUB, .45, -.992, -.901, .695)
    for a in range(0, 360, 45):
        center = (HUB[0]+.56*math.cos(math.radians(a)), HUB[1]+.56*math.sin(math.radians(a)))
        drum(0, center, .87, -1.056, -.96, .069, 6)
    drum(1, HUB, .76, -.884, -.719, .783)
    drum(1, HUB, .46, -.076, .178, .434)
    drum(1, HUB, .63, .092, .428, .246)

    # 큰 기어는 플라이휠과 같은 강체다. 작은 기어의 빈 골을 왼쪽 큰 이와 맞춘다.
    for i, (axis, n) in enumerate(zip((HUB, PINION), TEETH)):
        root = MODULE * (n*.5 - 1.28)
        lathe(i+1, axis, (.52, .84)[i], list(teeth(n, .5*i)),
              ((.344, root-.038), (.368, 0.), (.648, 0.), (.672, root-.038)))
        drum(i+1, axis, (.85, .48)[i], .27, .702, root*.43, 30)
        for a in range(0, 360, 60):
            dist = root * .73
            center = (axis[0]+dist*math.cos(math.radians(a)), axis[1]+dist*math.sin(math.radians(a)))
            drum(i+1, center, .28, .325, .68, .058, 6)

    # 뒷 지지대에서 작은 기어의 축까지 주철 받침을 뻗는다.
    drum(0, HUB, .44, .718, .996, .315, 30)
    drum(0, PINION, .52, .718, .96, .212, 28)
    drum(0, PINION, .87, .939, 1.012, .102, 8)
    mid = .5 * (HUB[0]+PINION[0]), HUB[1]
    brace = [(.25*math.tau*(i+.5), 1.) for i in range(4)]
    start = len(points)
    lathe(0, mid, .32, brace, ((.754, 1.), (.927, 1.)))
    for i in range(start, len(points)):
        x, y, z = points[i]
        points[i] = (x, mid[0]+.994*(y-mid[0]), mid[1]+.201*(z-mid[1]))

    # 잘린 안쪽에 면적이 사라진 삼각형이 있으면 내보내기 전에 걸러낸다.
    points = np.array(points)
    tri = np.asarray(faces)
    p = points[tri]
    normal = np.cross(p[:, 1]-p[:, 0], p[:, 2]-p[:, 0])
    length = np.linalg.norm(normal, axis=1)
    keep = length > 1.e-9
    # 새 부품은 각 면의 주축으로 평면 투영한다. 기본 텍스처의 빈 아틀라스를 읽지 않는다.
    block = normal[first:] / length[first:, None]
    axis = (np.abs(block).argmax(axis=1)[:, None] + (1, 2)) % 3
    local_uv = np.take_along_axis(p[first:], axis[:, None, :], axis=2)
    mask = keep[:first]
    normals = np.vstack((np.asarray(split).reshape(-1, 3, 3)[mask], np.repeat(block[:,None,:], 3, axis=1)))
    coords = np.vstack((np.asarray(uvs).reshape(-1, 3, 2)[mask], local_uv))
    assert keep[first:].all() and len(tri) <= 48000
    ids, new = np.unique(tri[keep], return_inverse=True)
    mesh.clear_geometry()
    mesh.from_pydata(points[ids].tolist(), [], new.reshape(-1, 3).tolist(), shade_flat=False)
    mesh.update()
    if not mesh.uv_layers.active:
        mesh.uv_layers.new(name="UVMap")
    mesh.uv_layers.active.data.foreach_set("uv", coords.astype(np.float32).ravel())
    mesh.normals_split_custom_set(normals.reshape(-1, 3))
    paint = mesh.color_attributes.new(name="Drive", type="BYTE_COLOR", domain="POINT")
    paint.data.foreach_set("color_srgb", np.asarray(colours, np.float32)[ids].ravel())
    mesh.update()
    assert not mesh.validate()


def inspect_drive(mesh):
    """서로 다른 세 강체의 겹침만 검사한다. 큰 바퀴가 세 바퀴 돌면 작은 쪽도 제자리다."""
    from mathutils.bvhtree import BVHTree
    source = np.array([v.co[:] for v in mesh.vertices])
    paint = np.array([c.color_srgb[:] for c in mesh.color_attributes["Drive"].data])
    group = (paint[:, 0] + 2 * paint[:, 1]).astype(int)
    tri = np.array([f.vertices[:] for f in mesh.polygons])
    assert np.all(group[tri] == group[tri[:, :1]])
    parts = [tri[group[tri[:, 0]] == i].tolist() for i in range(3)]
    assert all(parts)
    fixed = BVHTree.FromPolygons(source.tolist(), parts[0], all_triangles=True)
    for frame in range(43):
        points = source.copy()
        angle = math.tau * 3 * frame / 43
        for i, pivot in enumerate((HUB, PINION), 1):
            a = angle if i == 1 else -angle * TEETH[0] / TEETH[1]
            c, s = math.cos(a), math.sin(a)
            points[group == i, 1:] = (points[group == i, 1:] - pivot) @ np.array([[c, s], [-s, c]]) + pivot
        verts = points.tolist()
        drive, pinion = (BVHTree.FromPolygons(verts, part, all_triangles=True) for part in parts[1:])
        if fixed.overlap(drive) or fixed.overlap(pinion) or drive.overlap(pinion):
            raise ValueError(f"Foundry gear collision at step {frame}")

