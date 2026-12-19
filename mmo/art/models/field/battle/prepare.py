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


def convert(key):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    source = folder / 'standard' / (key + '.glb') if key in landmarks else folder / (key + '-raw.glb')
    bpy.ops.import_scene.gltf(filepath=str(source))
    obj, = [o for o in scene.objects if o.type == 'MESH']
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    mesh = obj.data
    mesh.validate()
    if 'lod0Triangles' in sizes[key]:
        mesh = reduce_for_field(obj, sizes[key]['lod0Triangles'])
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
    transform = Matrix.Scale(scale, 4)
    if key == 'Rails':
        # 4 m마다 복제되는 레일의 이음매가 끊기지 않게 긴 축만 맞춘다.
        transform[0][0] = 4.005 / (hi[0] - lo[0])
    mesh.transform(transform @ Matrix.Translation(-Vector(center)))
    mesh.update()
    refine(mesh, key)
    mesh.calc_loop_triangles()
    assert mesh.uv_layers.active and len(mesh.loop_triangles) and np.isfinite(points).all()
    name = 'SM_Battle' + key
    obj.name = mesh.name = name
    out = root.parents[2] / 'field_props' / name
    out.mkdir(exist_ok=True)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    tmp = out / (name + '.tmp.fbx')
    bpy.ops.export_scene.fbx(filepath=str(tmp), use_selection=True, object_types={'MESH'},
                             apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE',
                             bake_anim=False, path_mode='STRIP', use_tspace=True)
    size = (hi - lo) * scale
    tmp.replace(out / (name + '.fbx'))
    print('Prepared', key, len(mesh.loop_triangles), size.round(2), flush=True)
    if not (folder / (key + '0.png')).exists():
        review(scene, folder / key, max(size), size[2])


for key in keys:
    convert(key)
