"""게임용 소품의 삼각형을 줄이고, 줄어든 굴곡을 원본에서 텍스처로 다시 굽는다.

UV 배치를 그대로 두어 UV와 높이로 구역을 나누는 지역별 재질이 그대로 맞는다.
원본은 prepare.py와 textures.py가 낸 art/field_props/SM_Battle*/high/이고, 결과는 그 위 폴더에 쓴다.

  Blender --disable-autoexec -b --factory-startup --python-exit-code 1 --python bake.py -- WolfGate RoseWall ...
"""
import math
from pathlib import Path
import sys

import bmesh
import bpy
from mathutils.bvhtree import BVHTree
import numpy as np

keys = sys.argv[sys.argv.index("--") + 1:]
EXPORT = keys[0] == "--core"  # reduce_core.py에 줄 줄기를 high/Core.fbx로 낸다.
keys = keys[EXPORT:]
PROPS = Path(__file__).resolve().parents[3] / "field_props"
SIZE = 2048
SCALE = 2  # 굽는 해상도의 배수. 텍셀마다 네 점을 평균해 조각 경계의 계단을 없앤다.
# 원본에서 이만큼(m) 안에 드는 가장 단순한 모델을 고른다. 기본 카메라(1 m가 약 64픽셀)에서 한 픽셀 남짓이다.
TOLERANCE = .02
RATIOS = (.25, .3, .35)
# 가는 가지와 짚이 튀어나온 것은 끝이 짧아지지 않게 더 남긴다.
SPIKY = {"ElderOak": .5, "HayBarn": .5, "HayWain": .5}
MAPS = ("BaseColor", "Normal", "ORM")
# 잎과 꽃은 알파로 오린 낱장이라 줄이면 숱이 준다. 줄기만 줄인다.
LEAF_COLUMN = {"Cherry": .751, "Fir": .751, "Willow": .751}
# 잎 덩어리에 뚫린 구멍이 수천 개라 블렌더에서는 뿌리와 가지만 뭉개진다. reduce_core.py가 줄인 줄기를 쓴다.
TANGLED = ("Willow", "Fir")


def select(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def pixels(image):
    out = np.empty(image.size[0] * image.size[1] * 4, np.float32)
    image.pixels.foreach_get(out)
    return out.reshape(image.size[1], image.size[0], 4)


def picture(path, data):
    """8비트 PNG로 저장한다. data는 아래 줄부터 센 0~1 값이다."""
    height, width, channels = data.shape
    image = bpy.data.images.new(path.stem, width, height, alpha=channels == 4)
    image.colorspace_settings.name = "Non-Color"
    full = np.ones((height, width, 4), np.float32)
    full[..., :channels] = data
    image.pixels.foreach_set((np.round(np.clip(full, 0, 1) * 255) / 255).ravel())
    image.file_format = "PNG"
    settings = bpy.context.scene.render.image_settings
    settings.file_format, settings.color_mode, settings.color_depth = "PNG", "RGBA" if channels == 4 else "RGB", "8"
    settings.compression = 60
    image.save_render(str(path.with_suffix(".tmp.png")))
    path.with_suffix(".tmp.png").replace(path)


def sample(data, uv):
    """가장자리를 잇는 이중 선형 보간."""
    h, w = data.shape[:2]
    x, y = uv[:, 0] * w - .5, uv[:, 1] * h - .5
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = (x - x0)[:, None], (y - y0)[:, None]
    x0, x1, y0, y1 = x0 % w, (x0 + 1) % w, y0 % h, (y0 + 1) % h
    return ((data[y0, x0] * (1-fx) + data[y0, x1] * fx) * (1-fy) + (data[y1, x0] * (1-fx) + data[y1, x1] * fx) * fy)


def shrink(data, mask):
    """덮인 점만 평균해 저장할 해상도로 줄인다."""
    h, w = data.shape[0] // SCALE, data.shape[1] // SCALE
    weight = mask.reshape(h, SCALE, w, SCALE).sum((1, 3))
    total = (data * mask[..., None]).reshape(h, SCALE, w, SCALE, -1).sum((1, 3))
    return total / np.maximum(weight, 1)[..., None], weight > 0


def divide(obj, key):
    """덧붙인 부재(UV 0~1 밖)와 잎을 떼어 낸다. 텍스처의 자리를 쓰지 않거나 겹쳐 써서 구울 수 없다."""
    mesh = obj.data
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 3])
    layer = bm.loops.layers.uv.active
    fixed = bm.faces.layers.int.new("fixed")
    for face in bm.faces:
        u = [loop[layer].uv.x for loop in face.loops]
        v = [loop[layer].uv.y for loop in face.loops]
        kept = min(u) < -.001 or max(u) > 1.001 or min(v) < -.001 or max(v) > 1.001
        face[fixed] = int(kept or sum(u) / 3 > LEAF_COLUMN.get(key, 9))
    count = sum(not face[fixed] for face in bm.faces)
    others = len(bm.faces) - count
    kept = []
    if others:
        rest = obj.copy()
        rest.data = mesh.copy()
        bpy.context.scene.collection.objects.link(rest)
        copy = bm.copy()
        copy_fixed = copy.faces.layers.int["fixed"]
        bmesh.ops.delete(copy, geom=[f for f in copy.faces if not f[copy_fixed]], context="FACES")
        copy.faces.layers.int.remove(copy_fixed)
        copy.to_mesh(rest.data)
        copy.free()
        kept = [rest]
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f[fixed]], context="FACES")
    bm.faces.layers.int.remove(bm.faces.layers.int["fixed"])
    bm.to_mesh(mesh)
    bm.free()
    print("Divided", key, count, "kept", others, flush=True)
    return kept


def simplify(obj, key, ratio):
    """원본 UV를 가진 매끈한 저폴리로 줄인다."""
    mesh = obj.data
    count = len(mesh.polygons)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    # 갈라져 있던 정점을 붙여야 UV 경계의 두 쪽이 함께 움직인다.
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1.e-5)
    bm.to_mesh(mesh)
    bm.free()
    select(obj)
    if mesh.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    if ratio < 1.:
        modifier = obj.modifiers.new("Game", "DECIMATE")
        modifier.ratio, modifier.use_collapse_triangulate = ratio, True
        bpy.ops.object.modifier_apply(modifier=modifier.name)
    mesh = obj.data
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges[:], dist=1.e-5)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 3])
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.calc_area() < 1.e-9], context="FACES")
    layer = bm.loops.layers.uv.active
    for face in bm.faces:
        face.smooth = True
    for edge in bm.edges:
        # 이미 UV가 갈라진 모서리에서만 노멀을 꺾는다. 정점이 늘지 않고 노멀 맵의 급한 기울기가 줄어든다.
        edge.smooth = True
        if len(edge.link_faces) == 2 and edge.calc_face_angle(0.) > math.radians(55):
            a, b = edge.link_loops
            split = (a[layer].uv - b.link_loop_next[layer].uv).length > 1.e-4 or (a.link_loop_next[layer].uv - b[layer].uv).length > 1.e-4
            edge.smooth = not split
    bm.to_mesh(mesh)
    bm.free()
    print("Simplified", key, count, "->", len(mesh.polygons), flush=True)


def emission(material, build, keep=False):
    tree = material.node_tree
    for node in list(tree.nodes):
        if not keep or node.name != "Target":
            tree.nodes.remove(node)
    out, light = tree.nodes.new("ShaderNodeOutputMaterial"), tree.nodes.new("ShaderNodeEmission")
    tree.links.new(light.outputs[0], out.inputs[0])
    tree.links.new(build(tree), light.inputs["Color"])


def bake(high, low, kind, image, samples, reach, depth, own=False):
    scene = bpy.context.scene
    scene.cycles.samples = samples
    node = low.data.materials[0].node_tree.nodes["Target"]
    node.image = image
    low.data.materials[0].node_tree.nodes.active = node
    bpy.ops.object.select_all(action="DESELECT")
    if not own:
        high.select_set(True)
    low.select_set(True)
    bpy.context.view_layer.objects.active = low
    high.hide_render = own
    bpy.ops.object.bake(type=kind, use_selected_to_active=not own, cage_extrusion=reach, max_ray_distance=depth, margin=0, use_clear=True)
    high.hide_render = False
    return pixels(image)


def run(key):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "METAL"
    prefs.get_devices()
    for device in prefs.devices:
        device.use = device.type == "METAL"
    scene.cycles.device = "GPU"
    scene.cycles.use_denoising = False
    name = "SM_Battle" + key
    folder = PROPS / name
    bpy.ops.import_scene.fbx(filepath=str(folder / "high" / (name + ".fbx")))
    high, = [o for o in scene.objects if o.type == "MESH"]
    high.data.materials.clear()
    select(high)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    kept = divide(high, key)
    core = folder / "high" / "Core.fbx"
    if EXPORT:
        select(high)
        bpy.ops.export_scene.fbx(filepath=str(core), use_selection=True, object_types={"MESH"}, apply_scale_options="FBX_SCALE_NONE",
                                 mesh_smooth_type="FACE", bake_anim=False, path_mode="STRIP")
        return
    ratios = (SPIKY[key],) if key in SPIKY else RATIOS
    for ratio in ratios:
        if key in TANGLED:
            bpy.ops.wm.obj_import(filepath=str(core.with_suffix(".obj")), global_scale=.01)
            low = bpy.context.selected_objects[0]
            select(low)
            bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
            low.data.materials.clear()
            # 이름이 같아야 잎과 합칠 때 한 UV로 이어진다.
            low.data.uv_layers.active.name = high.data.uv_layers.active.name
            simplify(low, key, 1.)
        else:
            low = high.copy()
            low.data = high.data.copy()
            scene.collection.objects.link(low)
            simplify(low, key, ratio)
        # 두 표면이 실제로 벌어진 거리로 단순화의 정도와 광선의 길이를 정한다. 광선이 길면 맞은편 벽을 찍는다.
        tree = BVHTree.FromPolygons([v.co[:] for v in low.data.vertices], [f.vertices[:] for f in low.data.polygons])
        gap = np.array([tree.find_nearest(v.co)[3] for v in list(high.data.vertices)[::3]])
        if np.quantile(gap, .995) <= TOLERANCE or ratio == ratios[-1] or key in TANGLED:
            break
        bpy.data.objects.remove(low)
    reach = float(max(np.quantile(gap, .999) * 1.3, .012))
    print(f"Chosen {key} {ratio} median {np.median(gap)*100:.2f} cm, 99.5% {np.quantile(gap, .995)*100:.2f} cm", flush=True)

    maps = {}
    for kind in MAPS:
        image = bpy.data.images.load(str(folder / "high" / (kind + ".png")))
        image.colorspace_settings.name = "Non-Color"
        maps[kind] = image
    original = {kind: pixels(image) for kind, image in maps.items()}
    material = bpy.data.materials.new("High")
    high.data.materials.append(material)
    receiver = bpy.data.materials.new("Low")
    receiver.node_tree.nodes.new("ShaderNodeTexImage").name = "Target"
    low.data.materials.append(receiver)
    big = SIZE * SCALE
    canvas = bpy.data.images.new("Canvas", big, big, alpha=True, float_buffer=True, is_data=True)

    # 색을 바로 굽지 않고 원본의 UV를 구워, 원본 텍스처를 한 번만 보간해 읽는다.
    def coordinate(tree):
        mapping, join = tree.nodes.new("ShaderNodeUVMap"), tree.nodes.new("ShaderNodeSeparateXYZ")
        tree.links.new(mapping.outputs[0], join.inputs[0])
        mix = tree.nodes.new("ShaderNodeCombineColor")
        tree.links.new(join.outputs[0], mix.inputs[0])
        tree.links.new(join.outputs[1], mix.inputs[1])
        mix.inputs[2].default_value = 1.
        return mix.outputs[0]
    emission(material, coordinate)
    found = bake(high, low, "EMIT", canvas, 1, reach, reach * 2.2).copy()

    # 광선이 맞은 곳의 위치와 면의 방향. 저폴리의 값과 견줘 엉뚱한 면을 맞힌 점을 거른다.
    def geometry(output):
        def build(tree):
            node, half = tree.nodes.new("ShaderNodeNewGeometry"), tree.nodes.new("ShaderNodeVectorMath")
            half.operation = "MULTIPLY_ADD"
            half.inputs[1].default_value = (1., 1., 1.)
            # 방출색은 음수가 될 수 없어 옮겨서 굽고 되돌린다.
            half.inputs[2].default_value = (100., 100., 100.)
            tree.links.new(node.outputs[output], half.inputs[0])
            return half.outputs[0]
        return build
    place, facing = [], []
    for store, output in ((place, "Position"), (facing, "True Normal")):
        emission(material, geometry(output))
        store.append(bake(high, low, "EMIT", canvas, 1, reach, reach * 2.2)[..., :3] - 100.)
        emission(receiver, geometry(output), keep=True)
        store.append(bake(high, low, "EMIT", canvas, 1, reach, 0, own=True)[..., :3] - 100.)
    distance = np.linalg.norm(place[0] - place[1], axis=2)
    agree = (facing[0] * facing[1]).sum(2)

    nodes = material.node_tree.nodes
    nodes.clear()
    out, shader = nodes.new("ShaderNodeOutputMaterial"), nodes.new("ShaderNodeBsdfDiffuse")
    relief, picture_node = nodes.new("ShaderNodeNormalMap"), nodes.new("ShaderNodeTexImage")
    picture_node.image = maps["Normal"]
    links = material.node_tree.links
    links.new(picture_node.outputs[0], relief.inputs["Color"])
    links.new(relief.outputs[0], shader.inputs["Normal"])
    links.new(shader.outputs[0], out.inputs[0])
    normal = bake(high, low, "NORMAL", canvas, 1, reach, reach * 2.2)[..., :3].copy()

    # 원본과 게임용의 차폐를 따로 재, 굴곡과 함께 사라진 틈의 그늘만 차폐 맵에 더한다.
    links.remove(relief.outputs[0].links[0])
    scene.world = scene.world or bpy.data.worlds.new("World")
    scene.world.light_settings.distance = .5
    small = bpy.data.images.new("Shade", SIZE // 2, SIZE // 2, alpha=True, float_buffer=True, is_data=True)
    before = bake(high, low, "AO", small, 96, reach, reach * 2.2)[..., 0].copy()
    after = bake(high, low, "AO", small, 96, reach, reach * 2.2, own=True)[..., 0].copy()

    # 저폴리가 덮는 텍셀: 광선이 빗나간 곳은 같은 UV의 원본 값을 그대로 쓴다.
    flat = bpy.data.images.new("Cover", big, big, alpha=True, float_buffer=True, is_data=True)
    receiver.node_tree.links.remove(receiver.node_tree.nodes["Emission"].inputs["Color"].links[0])
    receiver.node_tree.nodes["Emission"].inputs["Color"].default_value = (1., 1., 1., 1.)
    cover = bake(high, low, "EMIT", flat, 1, reach, 0, own=True)[..., 0] > .5
    hit = cover & (found[..., 2] > .5) & (distance < reach * 1.5) & (agree > .1)
    print(f"Hit {key} {hit.sum() / max(cover.sum(), 1) * 100:.2f}% of {cover.mean() * 100:.1f}% covered", flush=True)
    ys, xs = np.nonzero(cover)
    uv = np.stack([(xs + .5) / big, (ys + .5) / big], 1)
    inside = hit[ys, xs]
    uv[inside] = found[ys[inside], xs[inside], :2]
    yl, xl = np.mgrid[0:SIZE, 0:SIZE]
    for kind in MAPS:
        channels = 4 if maps[kind].channels == 4 and maps[kind].depth == 32 else 3
        full = np.zeros((big, big, channels), np.float32)
        full[ys, xs] = sample(original[kind][..., :channels], uv)
        if kind == "Normal":
            use = hit & (normal[..., 2] > .02)
            full[use] = normal[use]
        value, valid = shrink(full, cover)
        base = original[kind][..., :channels]
        if base.shape[0] != SIZE:
            base = sample(base, np.stack([(xl.ravel() + .5) / SIZE, (yl.ravel() + .5) / SIZE], 1)).reshape(SIZE, SIZE, channels)
        if kind == "ORM":
            shade = np.clip((before + .04) / (after + .04), .55, 1.)
            good = hit.reshape(SIZE // 2, SCALE * 2, SIZE // 2, SCALE * 2).mean((1, 3)) > .9
            shade[~good] = 1.
            grown = np.repeat(np.repeat(shade, 2, 0), 2, 1)
            value[..., 0] *= (grown + np.roll(grown, 1, 0) + np.roll(grown, 1, 1) + np.roll(grown, (1, 1), (0, 1))) / 4
        # 조각 둘레 여섯 텍셀은 새 값으로 넓혀 밉맵에서 옛 경계가 비치지 않게 한다.
        for _ in range(6):
            near = np.zeros_like(value)
            weight = np.zeros(valid.shape, np.float32)
            for axis, step in ((0, 1), (0, -1), (1, 1), (1, -1)):
                moved = np.roll(valid, step, axis)
                near += np.roll(value, step, axis) * moved[..., None]
                weight += moved
            edge = ~valid & (weight > 0)
            value[edge] = near[edge] / weight[edge][:, None]
            valid |= edge
        value = np.where(valid[..., None], value, base)
        if kind == "Normal":
            vector = value * 2 - 1
            value = vector / np.maximum(np.linalg.norm(vector, axis=2, keepdims=True), 1.e-5) * .5 + .5
        picture(folder / (kind + ".png"), value)

    bpy.data.objects.remove(high)
    bpy.ops.object.select_all(action="DESELECT")
    for part in (*kept, low):
        part.select_set(True)
        part.data.materials.clear()
    bpy.context.view_layer.objects.active = low
    if kept:
        bpy.ops.object.join()
    if len(low.data.uv_layers) != 1:
        raise RuntimeError(f"Expected one UV layer: {key} {[layer.name for layer in low.data.uv_layers]}")
    low.name = low.data.name = name
    low.data.materials.append(bpy.data.materials.new(name))
    path = folder / (name + ".tmp.fbx")
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True, object_types={"MESH"}, apply_scale_options="FBX_SCALE_NONE",
                             mesh_smooth_type="FACE", bake_anim=False, path_mode="STRIP", use_tspace=True)
    path.replace(folder / (name + ".fbx"))
    print("Baked", key, len(low.data.polygons), flush=True)


for key in keys:
    run(key)
