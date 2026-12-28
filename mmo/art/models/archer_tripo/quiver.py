"""궁수의 화살통을 등에 붙이고 어깨끈을 두른다.

    blender -b Archer_Game.blend -P quiver.py -- <저장할 blend>

화살통과 화살은 등뼈(spine_03)에 실린 섬이다. 정해 둔 축으로 옮기므로 여러 번 돌려도 결과가 같다.
끈은 오른쪽 어깨에서 왼쪽 허리를 지나는 평면으로 몸통을 잘라 만들고, 가장 가까운 살의 스킨 값을 따른다.
"""
import sys
from math import cos, pi, sin

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

BOTTOM, TOP, SIZE = Vector((-.135, .140, 1.120)), Vector((-.240, .195, 1.480)), .88
CENTER, UP, WIDTH, STEPS = Vector((0, .01, 1.27)), Vector((-.46, 0, .80)).normalized(), .034, 32
body, gear = bpy.data.objects["archer"], bpy.data.objects["Weapon_Bow"]
names = {g.index: g.name for g in body.vertex_groups}


def owner(vertex):
    return names[max(vertex.groups, key=lambda g: g.weight).group]


def torso():
    skip = ("hair", "head", "arm", "hand", "index", "middle", "ring", "pinky", "thumb", "hem", "thigh", "calf", "foot")
    faces = [tuple(p.vertices) for p in body.data.polygons if not any(owner(body.data.vertices[i]).startswith(s) or s + "_" in owner(body.data.vertices[i]) for i in p.vertices for s in skip)]
    return BVHTree.FromPolygons([body.matrix_world @ v.co for v in body.data.vertices], faces)


bm = bmesh.new()
bm.from_mesh(gear.data)
deform, uv = bm.verts.layers.deform.active, bm.loops.layers.uv.active
strap = bm.faces.layers.bool.get("strap") or bm.faces.layers.bool.new("strap")  # 살에 닿는 것이 맞는 면이다. 내보낼 때의 겹침 검사가 뺀다.
spine = gear.vertex_groups["spine_03"].index
hand = {gear.vertex_groups[n].index for n in ("Weapon_L", "nocked_arrow", "string")}
seen, islands = set(), []
for start in bm.verts:
    if start in seen:
        continue
    stack, island = [start], []
    seen.add(start)
    while stack:
        v = stack.pop()
        island.append(v)
        for e in v.link_edges:
            other = e.other_vert(v)
            if other not in seen:
                seen.add(other)
                stack.append(other)
    if not any(k in hand and w > .5 for k, w in island[0][deform].items()):
        islands.append(island)
islands.sort(key=len, reverse=True)
case = next(i for i in islands if len(i) == 40)
shafts = [i for i in islands if len(i) == 16]
if len(shafts) != 4:
    raise ValueError(f"Expected four arrows, found {[len(i) for i in islands]}")
bmesh.ops.delete(bm, geom=[v for i in islands if i is not case and i not in shafts for v in i], context="VERTS")

# 통의 축: 가장 낮은 고리와 가장 높은 고리의 가운데를 잇는다.
points = sorted((v.co.copy() for v in case), key=lambda p: p.z)
spread = sum(points, Vector()) / len(points)
low = sum((p for p in points if p.z < spread.z - .12), Vector()) / sum(p.z < spread.z - .12 for p in points)
high = sum((p for p in points if p.z > spread.z + .12), Vector()) / sum(p.z > spread.z + .12 for p in points)
turn = (high - low).rotation_difference(TOP - BOTTOM).to_matrix().to_4x4()
length = (TOP - BOTTOM).length / (high - low).length
axis = (TOP - BOTTOM).normalized()
along = Matrix.Identity(3) + (length - 1) * Matrix([[a * b for b in axis] for a in axis])
thin = Matrix.Identity(3) * SIZE + (1 - SIZE) * Matrix([[a * b for b in axis] for a in axis])
for v in case:
    v.co = BOTTOM + (along @ thin @ (turn.to_3x3() @ (v.co - low)))
for v in (v for i in shafts for v in i):
    # 화살은 줄이지 않고 통과 함께 옮긴다. 입에서 나온 길이가 그대로다.
    v.co = TOP + thin @ (turn.to_3x3() @ (v.co - high))

skin = torso()
side = UP.cross(Vector((0, 1, 0))).normalized()
world = [body.matrix_world @ v.co for v in body.data.vertices]
rows = []
for k in range(STEPS):
    a = 2 * pi * k / STEPS
    ray = UP * cos(a) + Vector((0, 1, 0)) * sin(a)
    row = []
    for s in (-.5, .5):
        origin = CENTER + side * (s * WIDTH)
        hit, normal, index, _ = skin.ray_cast(origin + ray * .6, -ray)
        if hit is None:
            raise ValueError(f"The strap misses the body at {a:.2f}")
        row.append((hit, ray, index))
    rows.append(row)
# 옷의 잔주름을 따라 톱니처럼 꺾이지 않게 반지름을 고른다. 살을 파고들지는 않는다.
radius = [[(h - (CENTER + side * ((-.5, .5)[j] * WIDTH))).dot(r) for j, (h, r, _) in enumerate(row)] for row in rows]
for _ in range(3):
    radius = [[max(radius[i][j], (radius[i - 1][j] + 2 * radius[i][j] + radius[(i + 1) % STEPS][j]) / 4) for j in (0, 1)] for i in range(STEPS)]
groups = {n: gear.vertex_groups.get(n) or gear.vertex_groups.new(name=n) for n in {names[g.group] for v in body.data.vertices for g in v.groups}}
ring = []
for i, row in enumerate(rows):
    pair = []
    for j, (_, ray, _) in enumerate(row):
        v = bm.verts.new(CENTER + side * ((-.5, .5)[j] * WIDTH) + ray * (radius[i][j] + .006))
        near = min((n for n in range(len(world)) if owner(body.data.vertices[n]) in ("pelvis", "Abdomen", "spine_03", "clavicle_l", "clavicle_r", "neck_01")), key=lambda n: (world[n] - v.co).length_squared)
        for g in body.data.vertices[near].groups:
            v[deform][groups[names[g.group]].index] = g.weight
        pair.append(v)
    ring.append(pair)
for i in range(STEPS):
    a, b = ring[i], ring[(i + 1) % STEPS]
    face = bm.faces.new((a[0], b[0], b[1], a[1]))
    face.smooth = face[strap] = True
    face.normal_update()
    if face.normal.dot(face.calc_center_median() - CENTER) < 0:
        face.normal_flip()
    for loop in face.loops:
        j = 0 if loop.vert in (a[0], b[0]) else 1
        k = i + (loop.vert in b)
        loop[uv].uv = ((3.24 + .36 * j) / 8, .27 + .40 * abs((k / 4) % 2 - 1))
bm.normal_update()
bm.to_mesh(gear.data)
gear.data.update()
bpy.ops.wm.save_as_mainfile(filepath=sys.argv[sys.argv.index("--") + 1], compress=True)
print("QUIVER", len(gear.data.vertices), "vertices")
