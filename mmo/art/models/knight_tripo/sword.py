"""기사의 태양검. Codex가 그린 정면도(sword_front.png) 한 장에서 윤곽, 두께, 재질 지도를 만들어 기사 원본과 celestial.blend의 Weapon_Sword를 바꾼다.

/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 --python mmo/art/models/knight_tripo/sword.py
"""
import math
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
TEXTURES = HERE.parents[1] / "characters/textures"
SIZE = 1024
# 검의 좌표는 기사의 키가 1인 단위이고 +Y가 칼끝이다. 칼날의 뿌리와 끝은 동작이 기대는 값이라 바꾸지 않는다.
ROOT, TIP, POMMEL = .055, .475, -.110
WIDEN = 1.14  # 칼날만 조금 넓혀 게임 카메라에서도 읽히게 한다.
# 기사 원본에서 검은 자루 축으로 이만큼 돌아가 손에 붙어 있다. 동작과 검사가 모두 이 방향에 맞춰져 있다.
TWIST = math.radians(82)
KNOB = .74  # 자루 끝 장식의 배율. 휘두를 때 팔뚝과 골반, 망토에 닿지 않는 크기다.
SLIM = .80  # 손잡이는 손가락이 감싸는 굵기(지름 약 3.9cm)로 줄인다.


def load(path):
    image = bpy.data.images.load(str(path))
    image.colorspace_settings.name = "Non-Color"
    data = np.empty(len(image.pixels), "f")
    image.pixels.foreach_get(data)
    return data.reshape(image.size[1], image.size[0], 4)[::-1, :, :3].copy()


def store(name, rgb):
    image = bpy.data.images.new(name, SIZE, SIZE, alpha=False)
    image.colorspace_settings.name = "Non-Color"
    full = np.ones((SIZE, SIZE, 4), "f")
    full[..., :3] = np.clip(rgb, 0, 1)
    image.pixels.foreach_set(full[::-1].ravel())
    image.filepath_raw = str(TEXTURES / (name + ".png"))
    image.file_format = "PNG"
    image.save()


def blur(a, r):
    for axis in (0, 1):
        pad = np.pad(a, [(r + 1, r) if k == axis else (0, 0) for k in range(a.ndim)], mode="edge")
        line = np.cumsum(pad, axis=axis, dtype="d")
        n = a.shape[axis]
        a = ((np.take(line, range(2 * r + 1, n + 2 * r + 1), axis) - np.take(line, range(n), axis)) / (2 * r + 1)).astype("f")
    return a


# 그림: 배경(자홍)을 빼고, 가장자리에 밴 자홍은 안쪽 색을 밀어내 지운다.
art = load(HERE / "sword_front.png")
H, W = art.shape[:2]
pink = np.minimum(art[..., 0], art[..., 2]) - art[..., 1]
solid = pink < .30
core = blur((pink < .12).astype("f"), 1) > .98
rows = np.nonzero(solid.sum(1) > 1)[0]
top, bottom = rows[0], rows[-1]
paint, known = art.copy(), core.copy()
for _ in range(26):
    for axis in (0, 1):
        for sign in (-1, 1):
            copy = np.roll(known, sign, axis) & ~known
            paint[copy] = np.roll(paint, sign, axis)[copy]
            known |= copy
wide = solid.sum(1)
middle = np.array([np.nonzero(solid[y])[0].mean() if wide[y] else 0 for y in range(H)])
center = float(np.median(middle[top + 40:bottom - 40]))
# 가드에서 가장 넓은 줄, 날의 뿌리, 손잡이의 위아래, 자루 끝 장식의 시작을 폭에서 찾는다.
guard = int(np.argmax(wide))
blade_width = np.median(wide[guard - 160:guard - 90])
gone = lambda y: abs(wide[y] - np.median(wide[guard + 120:guard + 200])) < 6
grip_top = next(y for y in range(guard, bottom) if all(gone(k) for k in range(y, y + 30)))
# 가죽은 붉고 어둡다. 마지막으로 감은 줄까지가 손잡이다.
strip = art[:, int(center) - 14:int(center) + 15]
skin = (strip[..., 0] - strip[..., 1] > .12) & (strip[..., 0] - strip[..., 2] > .06) & (strip.max(2) < .62)
grip_low = max(y for y in range(grip_top, bottom - 90) if skin[y].mean() > .5) + 3
out = np.abs(np.arange(W) - center)
wing_top = next(y for y in range(guard - 120, guard + 1) if solid[y][out > blade_width * .75].sum() > 1)
reach = int(max(out[solid[y]].max() for y in range(wing_top, grip_top))) + 4
boss = grip_top - 34 * H / 1536  # 태양 장식의 가운데
print(f"[sword] {W}x{H} top {top} wings {wing_top} guard {guard} grip {grip_top}-{grip_low} bottom {bottom} center {center:.1f} blade {blade_width}")

# 세로: 칼날은 끝에서 뿌리까지, 그 아래는 같은 배율. 손잡이만 줄여 지금 동작의 두 손 간격과 자루 끝을 지킨다.
root = guard + 8
unit = (TIP - ROOT) / (root - top)
grip_scale = (ROOT - POMMEL - unit * ((grip_top - root) + (bottom - grip_low) * KNOB)) / (unit * (grip_low - grip_top))


def y_of(row):
    if row <= grip_top:
        return ROOT - (row - root) * unit
    y = ROOT - (grip_top - root) * unit
    y -= (min(row, grip_low) - grip_top) * unit * grip_scale
    return y - max(0, row - grip_low) * unit * KNOB


# 지도: 칼날(왼쪽, 가로만 두 배)과 자루(오른쪽, 두 배)를 1024 한 장에 놓는다.
BLADE = (int(center - 48), top - 6, 96, root - top + 26)   # 그림의 x, y, 너비, 높이
HILT = (int(center - reach - 4), wing_top - 8, 2 * reach + 8, bottom - wing_top + 16)
SPOT = {"blade": (8, 4, 2., (SIZE - 8) / BLADE[3]), "hilt": (232, 60, 2.25, 2.25)}
if HILT[3] * 2.25 > SIZE - 64:
    k = (SIZE - 68) / HILT[3]
    SPOT["hilt"] = (232, 60, min(2.25, 780 / HILT[2]), k)


def uv(part, column, row):
    (x, y, _, _), (px, py, sx, sy) = (BLADE if part == "blade" else HILT), SPOT[part]
    return (px + (column - x) * sx) / SIZE, 1 - (py + (row - y) * sy) / SIZE


verts, faces, coords = [], [], []


def add(point):
    verts.append(tuple(point))
    return len(verts) - 1


def face(ids, st):
    faces.append(tuple(ids))
    coords.append(tuple(st))


# 칼날: 날, 연마면, 홈, 가운데 능선으로 이어지는 단면을 뿌리에서 끝까지 잇는다.
def half(row):
    band = [wide[max(top, r)] for r in range(int(row) - 2, int(row) + 3)]
    return float(np.mean(band)) * .5


mark = root - (.106 - ROOT) / unit  # 검사와 이펙트가 날의 폭을 재는 높이
stations = [root + 14, root - 12, mark, root - 170, root - 300, root - 430, root - 560]
stations = [r for r in stations if r > top + 150] + [top + 150, top + 95, top + 48, top + 18]
rings = []
for row in stations:
    w = half(min(row, wing_top - 6))
    thick = .0068 * min(1., w / (blade_width * .5) + .12)
    ring = []
    for side in (1, -1):
        for t, z in ((-1., 0.), (-.62, .74), (-.34, .66), (0., 1.), (.34, .66), (.62, .74), (1., 0.)):
            if z == 0 and side < 0:
                continue
            ring.append((add((t * w * unit * WIDEN, y_of(row), z * thick * side)), t * w))
    # 앞면 7점(양끝 포함), 뒷면 5점. 뒷면은 왼쪽에서 오른쪽 순서다.
    front, back = ring[:7], [ring[0], *ring[7:], ring[6]]
    rings.append((row, front, back))
for (r0, f0, b0), (r1, f1, b1) in zip(rings, rings[1:]):
    for lower, upper, flip in ((f0, f1, False), (b0, b1, True)):
        for i in range(6):
            ids = [lower[i], lower[i + 1], upper[i + 1], upper[i]]
            st = [uv("blade", center + ids[k][1], (r0, r0, r1, r1)[k]) for k in range(4)]
            ids = [k for k, _ in ids]
            face(ids[::-1] if flip else ids, st[::-1] if flip else st)
tip = add((0, TIP, 0))
row, front, back = rings[-1]
for line, flip in ((front, False), (back, True)):
    for i in range(6):
        ids, st = [line[i][0], line[i + 1][0], tip], [uv("blade", center + line[i][1], row), uv("blade", center + line[i + 1][1], row), uv("blade", center, top)]
        face(ids[::-1] if flip else ids, st[::-1] if flip else st)
root_mark = add((0, ROOT, 0))
row, front, back = rings[0]
loop = [k for k, _ in front] + [k for k, _ in back[-2:0:-1]]
for a, b in zip(loop, loop[1:] + loop[:1]):
    face((b, a, root_mark), [uv("blade", center, root)] * 3)
edge_left, edge_right = rings[2][1][0][0], rings[2][1][6][0]

# 손잡이: 가죽을 감은 타원 관. 앞뒤가 같은 그림을 쓴다.
SIDES = 12
previous = None
for i in range(6):
    row = grip_top - 6 + (grip_low - grip_top + 12) * i / 5
    w = float(np.mean(wide[int(row) - 3:int(row) + 4])) * .5 if 0 < i < 5 else float(np.median(wide[grip_top + 20:grip_low - 20])) * .5
    ring = [(add((math.cos(a) * w * unit * SLIM, y_of(row), math.sin(a) * w * unit * SLIM * .9)), math.cos(a) * w * .94) for a in (math.tau * k / SIDES for k in range(SIDES))]
    if previous:
        for k in range(SIDES):
            q = [previous[1][k - 1], previous[1][k], ring[k], ring[k - 1]]
            face([v for v, _ in q], [uv("hilt", center + x, (previous[0], previous[0], row, row)[n]) for n, (_, x) in enumerate(q)])
    previous = row, ring


# 가드와 자루 끝: 그림의 윤곽을 격자로 떠서 가장자리로 갈수록 얇은 부조로 만들고 줄인다.
def relief(y0, y1, depth, power, bumps, target, step=2, narrow=1.):
    """윤곽 안쪽의 깊이(가장자리까지의 거리)로 두께를 정한 한쪽 면. bumps는 (가로, 세로, 반지름, 높이)의 둥근 장식."""
    x0, x1 = int(center - reach), int(center + reach)
    mask = solid[y0:y1, x0:x1].copy()
    if y0 < guard:
        # 날개 사이로 보이는 칼날은 칼날 메시가 맡는다. 태양 장식의 원 안만 남긴다.
        v, u = np.mgrid[y0:y1, x0:x1]
        mask &= ~((np.abs(u - center) < blade_width * .62) & (v < boss - 24) & ((u - center) ** 2 + (v - boss) ** 2 > 36 ** 2))
    far = np.zeros(mask.shape, "f")
    ring = mask.copy()
    for d in range(1, 60):
        far[ring] = d
        shrunk = ring.copy()
        for axis in (0, 1):
            for sign in (-1, 1):
                shrunk &= np.roll(ring, sign, axis)
        ring = shrunk
        if not ring.any():
            break
    bm = bmesh.new()
    grid = {}
    for gy in range(0, mask.shape[0], step):
        for gx in range(0, mask.shape[1], step):
            if mask[gy, gx]:
                z = depth * min(1., far[gy, gx] / 11.) ** power
                for bx, by, r, h in bumps:
                    q = 1 - ((gx + x0 - bx) ** 2 + (gy + y0 - by) ** 2) / (r * r)
                    if q > 0:
                        z = max(z, h * math.sqrt(q))
                grid[gx, gy] = bm.verts.new((gx + x0 - center, -(gy + y0), z))
    for (gx, gy), v in grid.items():
        four = [grid.get(k) for k in ((gx, gy), (gx + step, gy), (gx + step, gy + step), (gx, gy + step))]
        if all(four):
            bm.faces.new(four[::-1])
        elif sum(k is not None for k in four) == 3:
            bm.faces.new([k for k in four if k][::-1])
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    rim = [v for v in bm.verts if v.is_boundary]
    for _ in range(5):
        moved = {}
        for v in rim:
            near = [e.other_vert(v) for e in v.link_edges if e.is_boundary]
            if len(near) == 2:
                moved[v] = v.co.lerp((near[0].co + near[1].co) * .5, .5)
        for v, co in moved.items():
            v.co = co
    for v in rim:
        v.co.z = depth * .10
    mesh = bpy.data.meshes.new("relief")
    bm.to_mesh(mesh)
    bm.free()
    ob = bpy.data.objects.new("relief", mesh)
    bpy.context.scene.collection.objects.link(ob)
    mod = ob.modifiers.new("d", "DECIMATE")
    mod.ratio = min(1., target / max(1, sum(len(f.vertices) - 2 for f in mesh.polygons)))
    done = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    done.calc_loop_triangles()
    points = [v.co.copy() for v in done.vertices]
    triangles = [tuple(t.vertices) for t in done.loop_triangles]
    edges = {}
    for t in triangles:
        for a, b in zip(t, t[1:] + t[:1]):
            edges[a, b] = edges.get((a, b), 0) + 1
    border = [(a, b) for a, b in edges if (b, a) not in edges]
    bpy.data.objects.remove(ob)
    ids = {}
    for side in (1, -1):
        ids[side] = [add((p.x * unit * narrow, y_of(-p.y), p.z * side)) for p in points]
        for t in triangles:
            order = t if side > 0 else t[::-1]
            face([ids[side][i] for i in order], [uv("hilt", center + points[i].x, -points[i].y) for i in order])
    for a, b in border:
        face((ids[1][b], ids[1][a], ids[-1][a], ids[-1][b]), [uv("hilt", center + points[i].x * .985, -points[i].y) for i in (b, a, a, b)])
    return len(triangles) * 2 + len(border) * 2


def dome(cy, r, low, high, narrow=1.):
    """부조 위에 얹는 둥근 보석. 앞뒤에 하나씩."""
    for side in (1, -1):
        rings = [[(add(((q * math.cos(a)) * r * unit * narrow, y_of(cy - q * math.sin(a) * r), side * (low + (high - low) * math.sqrt(1 - q * q)))), q * math.cos(a) * r, cy - q * math.sin(a) * r)
                  for a in (math.tau * k / 10 for k in range(10))] for q in (1., .72)]
        peak = add((0, y_of(cy), side * high)), 0., cy
        for k in range(10):
            for q in ([rings[0][k - 1], rings[0][k], rings[1][k], rings[1][k - 1]], [rings[1][k - 1], rings[1][k], peak]):
                q = q if side > 0 else q[::-1]
                face([v for v, _, _ in q], [uv("hilt", center + x, y) for _, x, y in q])


disc = bottom - 1.02 * float(np.median(wide[bottom - 60:bottom - 40])) * .5
used = relief(wing_top - 4, grip_top + 2, .0080, .62, [(center, boss, 34, .0120)], 230)
used += relief(grip_low - 2, bottom + 2, .0110, .5, [], 80, narrow=KNOB)
dome(boss, 13, .009, .0175)
dome(disc, 12, .009, .0150, KNOB)

# 내보내기 검사와 기사의 동작이 읽는 네 점을 약속한 번호에 둔다: 12·19 = 양쪽 날, 60 = 날의 뿌리, 61 = 칼끝.
marks = {12: edge_left, 19: edge_right, 60: root_mark, 61: tip}
order = [i for i in range(len(verts)) if i not in marks.values()]
for slot in sorted(marks):
    order.insert(slot, marks[slot])
place = {old: new for new, old in enumerate(order)}
mesh = bpy.data.meshes.new("Weapon_Sword")
mesh.from_pydata([verts[i] for i in order], [], [tuple(place[i] for i in f) for f in faces])
layer = mesh.uv_layers.new(name="UVMap")
layer.data.foreach_set("uv", np.array([c for st in coords for c in st], "f").ravel())
mesh.polygons.foreach_set("use_smooth", np.ones(len(mesh.polygons), bool))
mesh.update()
assert not mesh.validate(), "degenerate sword"
# 날과 능선, 부조의 옆면은 날카롭게 남긴다.
mesh.set_sharp_from_angle(angle=math.radians(33))
mesh.calc_loop_triangles()
print(f"[sword] {len(mesh.vertices)} vertices, {len(mesh.loop_triangles)} triangles, relief {used}, tip {verts[tip]}, grip x{grip_scale:.2f}")

# 재질 지도 ----------------------------------------------------------------------------------------------------------------------
luma = paint @ np.array([.30, .59, .11], "f")
red = paint[..., 0] - paint[..., 1]
gold = np.clip((paint[..., 0] - paint[..., 2] - .10) * 6, 0, 1) * np.clip((paint[..., 1] - paint[..., 2] - .03) * 14, 0, 1)
rows_ = np.arange(H)[:, None]
leather = ((rows_ > grip_top - 2) & (rows_ < grip_low + 2)) * (1 - gold * np.clip((luma - .22) * 6, 0, 1))
fine = luma - blur(luma, 7)
height = blur(luma, 1) - .6 * blur(luma, 12)
gy, gx = np.gradient(height)
steep = np.where(leather > .5, 2.6, 4.2)
normal = np.dstack((-gx * steep, gy * steep, np.ones_like(gx)))
normal /= np.linalg.norm(normal, axis=2, keepdims=True)
# 캐릭터 재질이 틈의 색을 한 번 더 누르므로 금의 틈은 얕게 준다.
hollow = np.clip(-(luma - blur(luma, 5)) * 3.2, 0, .6) * (1 - .72 * gold)
steel = (1 - gold) * (1 - leather)
dark = np.clip((.34 - luma) * 4, 0, 1) * steel
# 금속은 안료를 밝게 잡아야 하늘과 해를 받아 빛난다. 새긴 바닥은 어둡게 남긴다.
linear = np.where(paint <= .04045, paint / 12.92, ((paint + .055) / 1.055) ** 2.4)
grey = linear.mean(2, keepdims=True)
# 그림의 금은 레몬빛에서 갈색까지 흔들린다. 밝기만 쓰고 색은 한 줄의 금빛에서 고른다.
ramp = np.array([[.05, .018, .004], [.34, .15, .026], [.78, .43, .10], [1, .80, .40]], "f")
shine = np.clip(luma * 1.12, 0, 1)
gilt = np.dstack([np.interp(shine, (.06, .34, .66, .98), ramp[:, i]) for i in range(3)])
tone = gilt * gold[..., None] + linear * (leather * (1 - gold) * 1.25)[..., None] + (grey * np.array([.95, .99, 1.05], "f") * 1.10) * (steel * (1 + .5 * dark))[..., None]
tone = np.clip(tone, 0, .92)
base = np.where(tone <= .0031308, tone * 12.92, 1.055 * tone ** (1 / 2.4) - .055)
rough = steel * (.24 + .34 * dark + np.clip(-fine, 0, .2) * .8) + gold * (1 - leather) * .34 + leather * .66
# 게임 카메라에서 금은 반사보다 제 색으로 읽힌다. 금속도를 조금 낮춰 그늘에서도 금빛을 남긴다.
metal = np.clip(1 - leather, 0, 1) * (1 - .74 * gold)
orm = np.dstack((1 - hollow, np.clip(rough, .16, 1), metal))


def lay(source, fill):
    page = np.empty((SIZE, SIZE, 3), "f")
    page[:] = fill
    for part, box in (("blade", BLADE), ("hilt", HILT)):
        (x, y, w, h), (px, py, sx, sy) = box, SPOT[part]
        tall, broad = int(h * sy), int(w * sx)
        v, u = np.mgrid[0:tall, 0:broad].astype("f")
        v, u = np.clip(y + (v + .5) / sy - .5, 0, H - 2), np.clip(x + (u + .5) / sx - .5, 0, W - 2)
        i, j = v.astype(int), u.astype(int)
        a, b = (v - i)[..., None], (u - j)[..., None]
        page[py:py + tall, px:px + broad] = ((source[i, j] * (1 - b) + source[i, j + 1] * b) * (1 - a)
                                             + (source[i + 1, j] * (1 - b) + source[i + 1, j + 1] * b) * a)[:SIZE - py, :SIZE - px]
    return page


store("Weapon_Sword_basecolor", lay(base.astype("f"), (.3, .3, .3)))
flat = lay(normal.astype("f"), (0, 0, 1))
store("Weapon_Sword_normal", flat / np.linalg.norm(flat, axis=2, keepdims=True) * .5 + .5)
store("Weapon_Sword_orm", lay(orm.astype("f"), (1, .5, 1)))


# 원본에 넣기 --------------------------------------------------------------------------------------------------------------------
bpy.data.libraries.write(str(HERE / "game/.sword.blend"), {mesh})
for path in (HERE.parent / "celestial.blend", HERE / "game/SolarKnight_Animated.blend"):
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False)
    bpy.context.preferences.filepaths.save_version = 0
    held = bpy.data.objects["Weapon_Sword"]
    old = held.data
    slot = old.materials[0]
    with bpy.data.libraries.load(str(HERE / "game/.sword.blend"), link=False) as (_, loaded):
        loaded.meshes = ["Weapon_Sword"]
    new = loaded.meshes[0]
    rig = held.find_armature()
    if rig:
        new.transform(rig.data.bones["Weapon_R"].matrix_local @ Matrix.Rotation(TWIST, 4, "Y"))
    new.materials.append(slot)
    held.data = new
    bpy.data.meshes.remove(old)
    new.name = "Weapon_Sword"
    if rig:
        held.vertex_groups.clear()
        held.vertex_groups.new(name="Weapon_R").add(range(len(new.vertices)), 1., "REPLACE")
    bpy.ops.wm.save_as_mainfile(filepath=str(path), compress=True)
    print(f"[sword] {path.name}")
(HERE / "game/.sword.blend").unlink()
