"""새 Tripo 몬스터의 경량 메시를 펼치고, 원본에서 2K PBR을 굽는다."""
import subprocess
import tempfile
import os
from pathlib import Path
import json
import struct

import bmesh
import bpy
import numpy as np


def active(obj):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def sculpt(source, budget):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(source))
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'
    sc.cycles.samples = 1
    sc.world = bpy.data.worlds.new('Studio')
    high, = [o for o in sc.objects if o.type == 'MESH']
    game = high.copy()
    game.data = high.data.copy()
    sc.collection.objects.link(game)
    game.data.materials.clear()
    active(game)
    mesh = game.data
    while mesh.uv_layers:
        mesh.uv_layers.remove(mesh.uv_layers[0])
    if mesh.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-7)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    # 원래 UV 조각을 그대로 두면 정점 예산 대부분이 이음매에 들어간다.
    # 펼친 뒤의 정점을 세어 원본부터 다시 감축한다.
    raw = mesh.copy()
    target = int(budget * 1.43)
    for attempt in range(5):
        if attempt:
            game.data = raw.copy()
            bpy.data.meshes.remove(mesh)
            mesh = game.data
        mod = game.modifiers.new('Silhouette', 'DECIMATE')
        mod.use_collapse_triangulate = True
        mod.ratio = min(1., target/len(raw.polygons))
        bpy.ops.object.modifier_apply(modifier=mod.name)
        mesh = game.data
        bm = bmesh.new()
        bm.from_mesh(mesh)
        flat = [f for f in bm.faces if all(len(v.link_faces) == 2 for v in f.verts)]
        if flat:
            bmesh.ops.delete(bm, geom=flat, context='FACES')
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()
        for f in mesh.polygons:
            f.use_smooth = True
        for e in mesh.edges:
            e.use_edge_sharp = False
        mesh.uv_layers.new(name='UVMap')
        idx = np.array([v.vertex_index for v in mesh.loops], dtype=np.uint32)
        with tempfile.TemporaryDirectory() as directory:
            model = Path(directory)/'mesh.npz'
            result = Path(directory)/'uv.npy'
            points = np.array([v.co[:] for v in mesh.vertices], dtype=np.float32)
            np.savez(model, points=points, faces=idx.reshape(-1,3))
            subprocess.run([os.getenv("MMO_UV_PYTHON", "python3"),
                            Path(__file__).with_name("unwrap.py"), model, result], check=True)
            uv = np.load(result)
            mesh.uv_layers.active.data.foreach_set("uv", uv.ravel())
            mesh.update()
        count = len(np.unique(np.column_stack((idx, uv)), axis=0))
        print('Unwrap', source.stem, target, len(mesh.polygons), count, budget, flush=True)
        if count <= budget and (count >= .915*budget or attempt >= 3):
            break
        target = int(target * budget/count * (.91 if attempt>=2 else .964))
    if count > budget or not np.isfinite(uv).all():
        raise ValueError(f'Invalid UV budget for {source}')
    bpy.data.meshes.remove(raw)
    return high, game


def bake(high, game, path):
    active(game)
    high.select_set(True)
    mat = bpy.data.materials.new(high.data.materials[0].name + '_Game')
    mat.use_nodes = True
    game.data.materials.append(mat)
    dst = mat.node_tree
    src = high.data.materials[0].node_tree
    bsdf = next(n for n in src.nodes if n.type == 'BSDF_PRINCIPLED')
    output = next(n for n in src.nodes if n.type == 'OUTPUT_MATERIAL')
    albedo = bsdf.inputs['Base Color'].links[0].from_node
    rm = bsdf.inputs['Roughness'].links[0].from_node.inputs[0].links[0].from_node
    size = 2048
    folder = path.parent.parent/'baked'/path.stem
    folder.mkdir(exist_ok=True, parents=True)

    def project(name, tex=None):
        # 4K 원본의 탄젠트 노멀도 셰이더에 연결한 상태로 새 저폴리 UV에 투영한다.
        image = bpy.data.images.new(name, width=size, height=size, alpha=False)
        if name != 'BaseColor':
            image.colorspace_settings.name = 'Non-Color'
        node = dst.nodes.new('ShaderNodeTexImage')
        node.image = image
        dst.nodes.active = node
        if tex:
            emit = src.nodes.new('ShaderNodeEmission')
            src.links.new(tex.outputs[0], emit.inputs[0])
            src.links.new(emit.outputs[0], output.inputs[0])
        span = max(high.dimensions)
        bpy.ops.object.bake(type='EMIT' if tex else 'NORMAL', use_clear=True, margin=6,
                            margin_type='EXTEND', use_selected_to_active=True,
                            cage_extrusion=span*.009, max_ray_distance=span*.027)
        if tex:
            src.nodes.remove(emit)
            src.links.new(bsdf.outputs[0], output.inputs[0])
        image.filepath_raw = str(folder/(name+'.png'))
        image.file_format = 'PNG'
        image.save()
        return node

    base = project('BaseColor', albedo)
    mixed = project('MetallicRoughness', rm)
    normal = project('Normal', None)
    shader = dst.nodes.get('Principled BSDF')
    split = dst.nodes.new('ShaderNodeSeparateColor')
    normal_map = dst.nodes.new('ShaderNodeNormalMap')
    dst.links.new(base.outputs[0], shader.inputs['Base Color'])
    dst.links.new(mixed.outputs[0], split.inputs[0])
    dst.links.new(split.outputs[1], shader.inputs['Roughness'])
    dst.links.new(split.outputs[2], shader.inputs['Metallic'])
    dst.links.new(normal.outputs[0], normal_map.inputs['Color'])
    dst.links.new(normal_map.outputs[0], shader.inputs['Normal'])
    active(game)


def process(source, path, budget):
    high, game = sculpt(source, budget)
    bake(high, game, path)
    tmp = path.with_suffix('.tmp.glb')
    bpy.ops.export_scene.gltf(filepath=str(tmp), export_format='GLB', use_selection=True,
                              export_animations=False, export_image_format='AUTO')
    with tmp.open('rb') as f:
        length = struct.unpack_from('<I', f.read(20), 12)[0]
        doc = json.loads(f.read(length))
    prim = doc['meshes'][0]['primitives'][0]
    vertices = doc['accessors'][prim['attributes']['POSITION']]['count']
    triangles = doc['accessors'][prim['indices']]['count']//3
    assert vertices <= budget and len(doc['images']) == 3, (source, vertices, budget)
    tmp.replace(path)
    print("LOD", path.stem, vertices, triangles, flush=True)
