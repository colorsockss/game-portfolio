"""압축을 푼 Tripo GLB를 바닥 중심 기준으로 정렬하고 재질과 접선이 있는 FBX로 내보낸다."""
import json
import math
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from relief import refine
import bpy
import numpy as np
from mathutils import Matrix, Vector

folder, *keys = sys.argv[sys.argv.index('--') + 1:]
folder = Path(folder)
root = Path(__file__).resolve().parent
sizes = json.loads((root / 'models.json').read_text())
landmarks = json.loads((root.parent / 'reserve/landmarks.json').read_text())
sizes.update(landmarks)


def preview_dais(mesh):
    """내보내기 후 검토용 장면에서만 두 재질을 분리해 형태와 금속 띠를 확인한다."""
    first = len(mesh.materials)
    for name, rgb, metal, rough in (("Lapis", (.016,.035,.082), 0., .455), ("Brass", (.68,.42,.17), 1., .27)):
        material = bpy.data.materials.new(name)
        material.use_nodes = True
        shader = material.node_tree.nodes.get("Principled BSDF")
        shader.inputs["Base Color"].default_value = (*rgb, 1.)
        shader.inputs["Metallic"].default_value = metal
        shader.inputs["Roughness"].default_value = rough
        mesh.materials.append(material)
    for f in mesh.polygons:
        u = mesh.uv_layers.active.data[f.loop_start].uv.x
        if u > 1.5:
            f.material_index = first + int(u > 3.5)


def review(scene, path, span, z):
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 3
    scene.cycles.use_denoising = True
    scene.world = bpy.data.worlds.new('Diffuse')
    scene.world.color = (.42, .46, .52)
    scene.render.resolution_x = scene.render.resolution_y = 440
    scene.render.resolution_percentage = 100
    center = Vector((0, 0, z * .46))
    bpy.ops.object.light_add(type='SUN', rotation=(.56, -.58, -.2))
    bpy.context.object.data.energy = 3
    bpy.ops.object.camera_add()
    scene.camera = camera = bpy.context.object
    camera.data.type = 'ORTHO'
    camera.data.ortho_scale = span * 1.45
    for i, pos in enumerate([(-1, -.28, .55), (.25, -1, .55)]):
        camera.location = center + Vector(pos) * span * 2
        camera.rotation_euler = (center - camera.location).to_track_quat('-Z', 'Y').to_euler()
        scene.render.filepath = str(path) + str(i) + '.png'
        bpy.ops.render.render(write_still=True)


def reduce_for_field(obj, limit):
    # 새 HD 원본의 텍스처 좌표는 유지하고 UV 경계끼리 따로 움직이지 않게 한다.
    import bmesh
    mesh = obj.data
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1.e-7)
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    if mesh.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    modifier = obj.modifiers.new('Field', 'DECIMATE')
    modifier.use_collapse_triangulate = True
    modifier.ratio = min(1., (limit-16)/len(mesh.polygons))
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    mesh = obj.data
    # 하위 장식이 삼각형 두 장으로 눌려 겹치면 제거한다.
    bm = bmesh.new()
    bm.from_mesh(mesh)
    flat = [f for f in bm.faces if all(len(v.link_faces) == 2 for v in f.verts)]
    if flat:
        bmesh.ops.delete(bm, geom=flat, context='FACES')
        bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    assert 0 < len(mesh.polygons) <= limit, obj.name
    for f in mesh.polygons:
        f.use_smooth = True
    return mesh


def replace_dais(mesh):
    """천구의 금속 발과 고리의 위치·UV·법선을 유지하고, 발아래 부서진 원반 두 겹을 복원한다."""
    # 가장 좁은 목 아래의 금속은 새 안착부 안으로 4 cm 들어간다. 돌 위에 뜬 금속 부스러기는 제외한다.
    source = np.array([v.co[:] for v in mesh.vertices])
    tri = np.array([f.vertices[:] for f in mesh.polygons])
    uv = np.array([v.uv[:] for v in mesh.uv_layers.active.data]).reshape(-1, 3, 2)
    normals = np.array([v.vector[:] for v in mesh.corner_normals]).reshape(-1, 3, 3)
    high = source[tri, 2].max(axis=1)
    keep = (high >= .70) & ((high > 1.06) | (np.linalg.norm(source[tri, :2], axis=2).max(axis=1) < 1.61))
    old, new = np.unique(tri[keep], return_inverse=True)
    assert 0 < len(old) < len(source) and uv.min() >= 0 and uv.max() <= 1.001
    points = source[old].tolist()
    triangles = new.reshape(-1, 3).tolist()
    mapping = uv[keep].reshape(-1, 2).tolist()
    split = normals[keep].reshape(-1, 3).tolist()

    # 반지름과 높이는 m다. 경사와 짧은 수직면을 번갈아 쌓아 해가 비칠 때 각 단의 모서리가 읽히게 한다.
    profile = [(3.44, 0), (3.48, .04), (3.48, .115), (3.45, .14), (3.38, .14),
               (3.38, .23), (3.44, .23), (3.44, .26), (3.38, .32), (2.71, .32),
               (2.66, .365), (2.66, .41), (2.60, .44), (2.60, .525), (2.66, .54),
               (2.66, .565), (2.605, .62), (1.53, .62), (1.48, .67), (1.48, .70),
               (1.44, .74), (1.28, .74)]
    sides = 96
    rays = [(math.cos(i*math.tau/sides), math.sin(i*math.tau/sides)) for i in range(sides)]
    start = len(points)
    for r, z in profile:
        points.extend((r*x, r*y, z) for x, y in rays)
    for k, ((r0, z0), (r1, z1)) in enumerate(zip(profile, profile[1:])):
        dr, dz = r1-r0, z1-z0
        length = math.hypot(dr, dz)
        # 기존 UV 0~1은 그대로 쓰고 2~3은 청금석, 4~5는 금속으로 구별한다.
        band = 4 if k in (2, 6, 10, 14, 17, 18, 19, 20) else 2
        for i in range(sides):
            for pair in (((i, 0), (i+1, 0), (i+1, 1)), ((i, 0), (i+1, 1), (i, 1))):
                triangles.append(tuple(start+(k+t)*sides+j%sides for j, t in pair))
                for j, t in pair:
                    x, y = rays[j%sides]
                    split.append((dz*x/length, dz*y/length, -dr/length))
                    mapping.append((band+j/sides, (k+t)/len(profile)))
    for k, sign in ((0, -1), (len(profile)-1, 1)):
        center = len(points)
        points.append((0., 0., profile[k][1]))
        for i in range(sides):
            a, b = i, (i+sign)%sides
            triangles.append((center, start+k*sides+a, start+k*sides+b))
            split.extend([(0., 0., sign)]*3)
            mapping.extend(((4.5+.47*x, .5+.47*y) for x, y in [(0., 0.), rays[a], rays[b]]))

    mesh.clear_geometry()
    mesh.from_pydata(points, [], triangles, shade_flat=False)
    mesh.update()
    if not mesh.uv_layers.active:
        mesh.uv_layers.new(name="UVMap")
    mesh.uv_layers.active.data.foreach_set("uv", np.asarray(mapping, np.float32).ravel())
    mesh.normals_split_custom_set(split)
    mesh.update()
    assert len(mesh.loops) == len(mapping) and not mesh.validate()
    assert np.allclose(source[old], np.array([v.co[:] for v in mesh.vertices])[:len(old)])
    print("Dais", len(tri), int(keep.sum()), len(mesh.polygons), flush=True)


def align(scene, key):
    source = folder / 'standard' / (key + '.glb') if key in landmarks else folder / (key + '-raw.glb')
    bpy.ops.import_scene.gltf(filepath=str(source))
    obj, = [o for o in scene.objects if o.type == 'MESH']
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    mesh = obj.data
    mesh.validate()
    if 'lod0Triangles' in sizes[key]:
        # 잔가지와 연결벽이 들어갈 만큼 원본을 줄여 전체 면수 상한을 지킨다.
        core = {"Willow": 37400, "Fir": 36800, "WolfGate": 50474}
        mesh = reduce_for_field(obj, core.get(key, sizes[key]['lod0Triangles']))
    # 압축 해제 뒤 같은 점으로 모인 삼각형은 접선을 정의할 수 없다.
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(mesh)
    degenerate = [f for f in bm.faces if f.calc_area() < 1.e-10]
    if degenerate:
        print("Degenerate faces", key, len(degenerate))
        bmesh.ops.delete(bm, geom=degenerate, context='FACES')
        bm.to_mesh(mesh)
    bm.free()
    if key == 'Outcrop':
        if mesh.has_custom_normals:
            bpy.ops.mesh.customdata_custom_splitnormals_clear()
        mesh.update()
    width, depth, height, yaw = sizes[key]['bounds']
    mesh.transform(Matrix.Rotation(math.radians(yaw), 4, 'Z'))
    points = np.array([v.co[:] for v in mesh.vertices])
    lo, hi = points.min(0), points.max(0)
    center = (lo + hi) * .5
    center[2] = lo[2]
    # 모델의 비율을 유지한 채 지면의 점유 사각형에 맞춘다.
    scale = min(np.array((depth, width, height)) / (hi - lo))
    mesh.transform(Matrix.Scale(scale, 4) @ Matrix.Translation(-Vector(center)))
    mesh.update()
    refine(mesh, key)
    # 나루의 말뚝은 물속에 놓는다. 판자와 장식의 기울기, 간격과 크기는 그대로 둔다.
    if sunk := sizes[key].get("belowGroundMeters"):
        mesh.transform(Matrix.Translation((0., 0., -sunk)))
        mesh.update()
    if key == "WolfGate":
        sys.path.insert(0, str(root))
        from rampart import join_rampart
        join_rampart(mesh, sizes[key]['lod0Triangles'])
        points = np.asarray([v.co[:] for v in mesh.vertices])
        hi, lo, scale = points.max(axis=0), points.min(axis=0), 1.
    if key in ("Willow", "Fir"):
        sys.path.insert(0, str(root))
        if key == "Willow":
            from willow import drape as add_leaves
        else:
            from fir import crown as add_leaves
        add_leaves(mesh, root.parents[2]/f'field_props/SM_Battle{key}/high/BaseColor.png', sizes[key]['lod0Triangles'])
        points = np.asarray([v.co[:] for v in mesh.vertices])
        hi, lo, scale = points.max(axis=0), points.min(axis=0), 1.
    if key == "Cherry":
        sys.path.insert(0,str(root))
        from cherry import crown
        crown(mesh,sizes[key]['lod0Triangles'])
        points = np.asarray([v.co[:] for v in mesh.vertices])
        hi, lo, scale = points.max(axis=0), points.min(axis=0), 1.
    if key == "Orrery":
        replace_dais(mesh)
    if key == "SmelterWheel":
        sys.path.insert(0, str(root))
        from smelter import assemble, inspect_drive
        assemble(mesh)
        inspect_drive(mesh)
    mesh.calc_loop_triangles()
    assert mesh.uv_layers.active and len(mesh.loop_triangles) and np.isfinite(points).all()
    return obj, (hi-lo)*scale


def convert(key):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    if key == 'Rails':
        # 원본의 궤간이 광차 안쪽 너비보다 작다. 차륜 위치에서 단면을 다시 세운다.
        sys.path.insert(0, str(root))
        from railway import build
        mesh = bpy.data.meshes.new(key)
        size = build(mesh)
        obj = bpy.data.objects.new(key, mesh)
        scene.collection.objects.link(obj)
        bpy.context.view_layer.objects.active = obj
    else:
        obj, size = align(scene, key)
        mesh = obj.data
    name = 'SM_Battle' + key
    obj.name = mesh.name = name
    # 게임에는 bake.py가 이 상세 모델에서 줄이고 구운 것을 쓴다. 선로는 이미 가벼워 그대로 쓴다.
    out = root.parents[2] / 'field_props' / name / ('' if key == 'Rails' else 'high')
    out.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    tmp = out / (name + '.tmp.fbx')
    bpy.ops.export_scene.fbx(filepath=str(tmp), use_selection=True, object_types={'MESH'},
                             apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE',
                             bake_anim=False, path_mode='STRIP', use_tspace=True)
    tmp.replace(out / (name + '.fbx'))
    print('Prepared', key, len(mesh.loop_triangles), size.round(2), flush=True)
    if not (folder / (key + '0.png')).exists():
        if key == "Orrery":
            preview_dais(mesh)
        if key in ("Cherry", "Willow", "Fir"):
            mat = bpy.data.materials.new(key)
            mat.use_nodes = True
            img = mat.node_tree.nodes.new("ShaderNodeTexImage")
            img.image = bpy.data.images.load(str(out / "BaseColor.png"))
            shader = mat.node_tree.nodes.get("Principled BSDF")
            mat.node_tree.links.new(img.outputs["Color"], shader.inputs["Base Color"])
            mat.node_tree.links.new(img.outputs["Alpha"], shader.inputs["Alpha"])
            mesh.materials.clear()
            mesh.materials.append(mat)
        if key == "Rails" and (out / "BaseColor.png").is_file():
            mat = bpy.data.materials.new("Track")
            mesh.materials.append(mat)
            mat.use_nodes = True
            node = mat.node_tree.nodes.new("ShaderNodeTexImage")
            node.image = bpy.data.images.load(str(out / "BaseColor.png"))
            mat.node_tree.links.new(node.outputs["Color"], mat.node_tree.nodes.get("Principled BSDF").inputs["Base Color"])
        review(scene, folder / key, max(size), size[2])


for key in keys:
    convert(key)
