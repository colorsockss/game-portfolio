"""일반 GLB의 위치와 UV를 기준으로 경량 사본을 만든다. Blender 5.3에서 실행한다."""
import json
from pathlib import Path
import struct
import sys

import bmesh
import bpy
import numpy as np


def count_vertices(mesh):
    # 같은 위치의 정점도 UV가 다르면 GLB에서는 별도 정점이다.
    count = len(mesh.loops)
    indices = np.empty(count, dtype=np.int32)
    mesh.loops.foreach_get("vertex_index", indices)
    uv = np.empty(count * 2, dtype=np.float32)
    mesh.uv_layers.active.data.foreach_get("uv", uv)
    corners = np.column_stack((indices, uv.reshape(-1, 2).view(np.int32)))
    return len(np.unique(corners, axis=0))


def check_edges(mesh):
    bm = bmesh.new()
    bm.from_mesh(mesh)
    invalid = sum(not edge.is_manifold for edge in bm.edges)
    bm.free()
    if invalid:
        raise ValueError(f"Non-manifold edges: {invalid}")


def simplify(source, target, budget):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(source))
    obj, = (o for o in bpy.context.scene.objects if o.type == 'MESH')
    mesh = obj.data
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-7)
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    check_edges(mesh)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    if mesh.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    for face in mesh.polygons:
        face.use_smooth = True
    for edge in mesh.edges:
        edge.use_edge_sharp = False
    modifier = obj.modifiers.new("LOD", 'DECIMATE')
    modifier.use_collapse_triangulate = True
    if source.stem == "SheafRavager":
        # 들소는 갈기와 뿔이 상체 윤곽을 만든다. 넓적한 옆구리보다 이 부분을 더 보존한다.
        group = obj.vertex_groups.new(name="Mane")
        group.add(list(range(len(mesh.vertices))), 1.0, 'REPLACE')
        group.add([v.index for v in mesh.vertices if v.co.x > 0.015 and v.co.z > 0.26],
                  0.45, 'REPLACE')
        modifier.vertex_group = group.name
        modifier.vertex_group_factor = 0.085
    deps = bpy.context.evaluated_depsgraph_get()
    lo, hi = 0.0, 1.0
    for _ in range(10):
        modifier.ratio = (lo + hi) / 2
        deps.update()
        result = obj.evaluated_get(deps).data
        count = count_vertices(result)
        if count <= budget:
            lo = modifier.ratio
            if count >= budget - 50:
                break
        else:
            hi = modifier.ratio
    if lo == 0:
        raise ValueError(f"Unreachable vertex budget: {source}")
    modifier.ratio = lo
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    # 작은 부품이 서로 반대 방향의 삼각형 두 장으로 납작해질 수 있다.
    # 내보낼 때 한쪽만 삭제되면 열린 면이 남으므로 이 쌍만 통째로 걷어낸다.
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    flat = [face for face in bm.faces if len(face.verts) == 3
            and all(len(v.link_faces) == 2 for v in face.verts)]
    if flat:
        bmesh.ops.delete(bm, geom=flat, context='FACES')
        bm.to_mesh(obj.data)
        obj.data.update()
    bm.free()
    if obj.data.validate():
        raise ValueError(f"Invalid mesh: {source}")
    check_edges(obj.data)
    tmp = target.with_suffix(".tmp.glb")
    bpy.ops.export_scene.gltf(filepath=str(tmp), export_format='GLB', export_animations=False)
    with tmp.open('rb') as file:
        size = struct.unpack_from("<I", file.read(20), 12)[0]
        doc = json.loads(file.read(size))
    prim = doc["meshes"][0]["primitives"][0]
    vertices = doc["accessors"][prim["attributes"]["POSITION"]]["count"]
    triangles = doc["accessors"][prim["indices"]]["count"] // 3
    if vertices > budget:
        raise ValueError(f"Vertex limit exceeded: {vertices} > {budget}")
    tmp.replace(target)
    print("LOD", target.stem, vertices, triangles, flush=True)


if __name__ == "__main__":
    source, directory, *names = sys.argv[sys.argv.index("--") + 1:]
    models = json.loads((Path(source) / "models.json").read_text(encoding="utf-8"))["models"]
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import rebake
    limits = {item["key"]: item["budget"] for item in models}
    bake = {item["key"] for item in models if item.get("rebake")}
    root = Path(directory).resolve()
    (root / "optimized").mkdir(exist_ok=True)
    for key in names or limits:
        limit = limits[key]
        convert = rebake.process if key in bake else simplify
        convert(root / "standard" / (key + ".glb"), root / "optimized" / (key + ".glb"), limit)
