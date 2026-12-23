# 초원에 촘촘히 까는 풀밭 조각과 길가의 잔돌 무더기. 색은 땅 텍스처(art/ground/source/bake.py)의 풀잎과 같은 팔레트다.
#   정점 색: RGB는 선형 색의 제곱근(어두운 색의 단계를 아낌), A는 바람에 흔들리는 정도. UV의 U는 풀 0, 돌 1.
#
#   /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 --python mmo/art/models/field/turf/build.py
import os

import bmesh
import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
GREEN = [([.052, .084, .018], 36), ([.078, .108, .026], 30), ([.034, .062, .018], 20), ([.150, .140, .044], 10), ([.225, .175, .070], 4)]
DRY = [([.230, .178, .070], 34), ([.170, .138, .050], 30), ([.290, .215, .092], 16), ([.090, .105, .030], 20)]


def export(name, vertices, faces, colors, stone):
    """colors: 정점마다 RGBA(선형)."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([tuple(v) for v in vertices], [], [tuple(int(i) for i in f) for f in faces])
    mesh.polygons.foreach_set("use_smooth", np.full(len(faces), not stone))
    layer = mesh.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
    uv = mesh.uv_layers.new(name="UVMap")
    for loop in mesh.loops:
        c = colors[loop.vertex_index]
        layer.data[loop.index].color = (*np.sqrt(np.clip(c[:3], 0, 1)), c[3])
        uv.data[loop.index].uv = (1. if stone else 0., float(c[3]))
    o = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(o)
    o.select_set(True)
    path = os.path.join(HERE, name + ".fbx")
    bpy.ops.export_scene.fbx(filepath=path + ".tmp", use_selection=True, object_types={"MESH"}, apply_scale_options="FBX_SCALE_NONE",
                             mesh_smooth_type="FACE" if stone else "OFF", colors_type="LINEAR", bake_anim=False)
    os.replace(path + ".tmp", path)
    print(f"[turf] {name}: {len(faces)} triangles")


def turf(name, seed, tufts, palette, length, width, radius):
    rng = np.random.default_rng(seed)
    v, f, c = [], [], []
    rgb, weight = np.array([p[0] for p in palette]), np.array([p[1] for p in palette], float)
    for _ in range(tufts):
        r, a = radius * np.sqrt(rng.random()), rng.random() * 2 * np.pi
        root, vigor = np.array([r * np.cos(a), r * np.sin(a)]), rng.uniform(.6, 1.15) * (1 - .35 * (r / radius) ** 2)
        common = rng.choice(len(palette), p=weight / weight.sum())
        for _ in range(rng.integers(6, 10)):
            turn = rng.random() * 2 * np.pi
            along, side = np.array([np.cos(turn), np.sin(turn)]), np.array([-np.sin(turn), np.cos(turn)])
            span, wide = rng.uniform(*length) * vigor, rng.uniform(*width)
            pitch, bend = rng.uniform(1.05, 1.45), rng.uniform(.35, .95)
            kind = common if rng.random() < .7 else rng.choice(len(palette), p=weight / weight.sum())
            tone = rgb[kind] * rng.uniform(.78, 1.25)
            at, z, base = root + along * rng.uniform(.005, .05), -.02, len(v)
            for taper, ramp, sway in ((1., .42, .0), (.78, .92, .35), (0., 1.45, 1.)):
                for s in ((.5, -.5) if taper else (0,)):
                    v.append([*(at + side * wide * taper * s), z])
                    c.append([*(tone * ramp), sway])
                at, z = at + along * span * .5 * np.cos(pitch), z + span * .5 * np.sin(pitch)
                pitch -= bend
            f += [[base, base + 1, base + 3], [base, base + 3, base + 2], [base + 2, base + 3, base + 4]]
    export(name, v, f, c, False)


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
            c.append([*(tone * (.55 + .5 * np.clip(p.co.z / size + .5, 0, 1))), 0.])
        f += [[base + q.index for q in face.verts] for face in bm.faces]
        bm.free()
    export(name, v, f, c, True)


turf("SM_Turf1", 11, 30, GREEN, (.20, .40), (.017, .030), 1.35)
turf("SM_Turf2", 12, 22, GREEN, (.16, .32), (.016, .028), 1.2)
turf("SM_Turf3", 13, 17, DRY, (.26, .48), (.013, .024), 1.0)
# 풀밭 위로 솟는 키 큰 풀과 넓은 잎. 낮은 햇빛에 그림자를 드리워 평평한 초원에 높낮이를 만든다.
TALL = [([.060, .088, .020], 34), ([.092, .112, .030], 28), ([.036, .060, .018], 18), ([.205, .165, .064], 20)]
BROAD = [([.030, .062, .020], 46), ([.046, .082, .022], 36), ([.085, .100, .030], 18)]
turf("SM_Turf4", 14, 13, TALL, (.55, 1.0), (.020, .034), .62)
turf("SM_Turf5", 15, 8, BROAD, (.30, .58), (.042, .074), .42)
rubble("SM_Rubble1", 21, 9, .75, .035, .15)
rubble("SM_Rubble2", 22, 13, 1.05, .025, .09)
