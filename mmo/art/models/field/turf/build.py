# 잔디밭의 풀잎 조각과 길가의 잔돌 무더기. 잔디의 색은 셰이더(Scripts/Lawn.ush)가 땅과 함께 정하고, 여기서는 잎의 모양과 그 색에 곱하는 값만 만든다.
#   정점 색: 풀은 RGB가 곱하는 값/4의 제곱근, A가 뿌리에서 잰 높이(m). 돌은 RGB가 선형 색의 제곱근이고 A는 0.
#   UV: U는 풀이면 잎마다 다른 0~.9이고 돌이면 1, V는 뿌리 0에서 잎 끝 1.
#
#   /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 --python mmo/art/models/field/turf/build.py
import os

import bmesh
import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
# 잔디 색에 곱하는 값과 그 무게. 마른 풀은 붉은색을 올려 짚빛을 낸다.
LAWN = [([1., 1., 1.], 60), ([1.25, 1.10, .95], 22), ([.72, .80, .95], 14), ([2.6, 1.35, 1.5], 4)]
STRAW = [([3.0, 1.45, 1.7], 40), ([1.9, 1.20, 1.3], 34), ([1., 1., 1.], 26)]


def export(name, vertices, faces, colors, uvs, stone):
    """colors: 정점마다 RGBA."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([tuple(v) for v in vertices], [], [tuple(int(i) for i in f) for f in faces])
    mesh.polygons.foreach_set("use_smooth", np.full(len(faces), not stone))
    layer = mesh.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
    uv = mesh.uv_layers.new(name="UVMap")
    for loop in mesh.loops:
        c = colors[loop.vertex_index]
        layer.data[loop.index].color = c
        uv.data[loop.index].uv = tuple(map(float, uvs[loop.vertex_index]))
    o = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(o)
    o.select_set(True)
    path = os.path.join(HERE, name + ".fbx")
    bpy.ops.export_scene.fbx(filepath=path + ".tmp", use_selection=True, object_types={"MESH"}, apply_scale_options="FBX_SCALE_NONE",
                             mesh_smooth_type="FACE" if stone else "OFF", colors_type="LINEAR", bake_anim=False)
    os.replace(path + ".tmp", path)
    print(f"[turf] {name}: {len(faces)} triangles")


def turf(name, seed, tufts, blades, palette, length, width, radius, cover=0):
    """tufts 무더기에 잎을 blades장씩. 잎은 세 마디로 휘고, 사이에는 삼각형 한 장짜리 잔풀 cover장이 땅을 덮는다."""
    rng = np.random.default_rng(seed)
    v, f, c, t = [], [], [], []
    rgb, weight = np.array([p[0] for p in palette]), np.array([p[1] for p in palette], float)

    def blade(root, span, wide, pitch, bend, rings):
        turn = rng.random() * 2 * np.pi
        along, side = np.array([np.cos(turn), np.sin(turn)]), np.array([-np.sin(turn), np.cos(turn)])
        tone, own = rgb[rng.choice(len(palette), p=weight / weight.sum())] * rng.uniform(.86, 1.16), rng.random() * .9
        at, z, base, last = root + along * rng.uniform(.0, .03), 0., len(v), len(rings) - 1
        for k, (taper, height) in enumerate(rings):
            for s in ((.5, -.5) if taper else (0,)):
                v.append([*(at + side * wide * taper * s), z - .02 * (k == 0)])
                c.append([*np.sqrt(np.clip(tone / 4, 0, 1)), z])
                t.append([own, height])
            if k < last:
                step = span * (rings[k + 1][1] - height)
                at, z = at + along * step * np.cos(pitch), z + step * np.sin(pitch)
                pitch -= bend
        for k in range(last - 1):
            f.extend([[base + 2 * k, base + 2 * k + 1, base + 2 * k + 3], [base + 2 * k, base + 2 * k + 3, base + 2 * k + 2]])
        f.append([base + 2 * last - 2, base + 2 * last - 1, base + 2 * last])

    def spot():
        r, a = radius * np.sqrt(rng.random()), rng.random() * 2 * np.pi
        return np.array([r * np.cos(a), r * np.sin(a)])

    for _ in range(tufts):
        root, vigor = spot(), rng.uniform(.72, 1.12)
        for _ in range(blades):
            blade(root + rng.normal(0, .055, 2), rng.uniform(*length) * vigor, rng.uniform(*width), rng.uniform(1.12, 1.48), rng.uniform(.30, .85),
                  ((1., 0.), (.80, .5), (0., 1.)))
    for _ in range(cover):
        blade(spot(), length[0] * rng.uniform(.55, .95), width[1] * rng.uniform(.9, 1.3), rng.uniform(.95, 1.4), 0., ((1., 0.), (0., 1.)))
    export(name, v, f, c, t, False)


def rubble(name, seed, count, radius, lo, hi):
    rng = np.random.default_rng(seed)
    v, f, c = [], [], []
    for k in range(count):
        size = lo * (hi / lo) ** (rng.random() ** 1.7)
        r, a = radius * rng.random() ** .7, rng.random() * 2 * np.pi
        points = rng.normal(size=(8, 3))
        points = points / np.linalg.norm(points, axis=1)[:, None] * size * np.array([1, rng.uniform(.6, .95), rng.uniform(.4, .7)])
        bm = bmesh.new()
        for p in points:
            bm.verts.new(p)
        hull = bmesh.ops.convex_hull(bm, input=bm.verts)
        bmesh.ops.delete(bm, geom=[g for g in hull["geom_interior"] + hull["geom_unused"] if isinstance(g, bmesh.types.BMVert)], context="VERTS")
        if size > .06:
            bmesh.ops.bevel(bm, geom=list(bm.edges), offset=size * .09, segments=1, affect="EDGES")
        bmesh.ops.triangulate(bm, faces=bm.faces)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.verts.index_update()
        tone = np.array([.112, .097, .079]) + np.array([.125, .112, .092]) * rng.random()
        base = len(v)
        for p in bm.verts:
            v.append([p.co.x + r * np.cos(a), p.co.y + r * np.sin(a), p.co.z + size * .16])
            c.append([*np.sqrt(tone * (.55 + .5 * np.clip(p.co.z / size + .5, 0, 1))), 0.])
        f += [[base + q.index for q in face.verts] for face in bm.faces]
        bm.free()
    export(name, v, f, c, [[1., 0.]] * len(v), True)


# 잔디밭의 두 조각. 잎이 정강이보다 낮아 발밑의 표시와 전리품을 가리지 않는다.
turf("SM_Turf1", 11, 25, 6, LAWN, (.24, .40), (.036, .058), 1.42, 80)
turf("SM_Turf2", 12, 23, 6, LAWN, (.20, .34), (.036, .058), 1.42, 90)
turf("SM_Turf3", 13, 17, 6, STRAW, (.26, .46), (.022, .038), 1.30, 80)
# 잔디 위로 솟는 키 큰 풀과 넓은 잎. 낮은 햇빛에 그림자를 드리워 평평한 초원에 높낮이를 만든다.
turf("SM_Turf4", 14, 13, 7, [([1.05, 1., 1.], 50), ([1.5, 1.15, 1.1], 28), ([2.7, 1.35, 1.6], 22)], (.50, .88), (.026, .042), .62)
turf("SM_Turf5", 15, 8, 7, [([.62, .74, .95], 50), ([.95, .98, 1.], 50)], (.28, .52), (.050, .085), .42)
rubble("SM_Rubble1", 21, 9, .75, .035, .15)
rubble("SM_Rubble2", 22, 13, 1.05, .025, .09)
