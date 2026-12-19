"""지역 몬스터의 게임용 본체에만 짧은 거리의 AO를 굽는다. 입력 FBX와 별도 무기는 수정하지 않는다."""
import json
from pathlib import Path
import sys

import bmesh
import bpy
import numpy as np


here = Path(__file__).resolve().parent
models = json.loads((here / "cast.json").read_text())
source = here.parents[3] / "characters/cast"


def pixels(image):
    result = np.empty(image.size[0] * image.size[1] * 4, dtype=np.float32)
    image.pixels.foreach_get(result)
    return result.reshape(-1, 4)


def body(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(source / name / (name + ".fbx")), use_anim=False)
    if name in models:
        actor, = [obj for obj in bpy.context.scene.objects if obj.type == "MESH"]
        valid = actor.name == name and actor.data.materials[0].name.startswith("tripo_mat")
    else:
        # 마을과 기존 몬스터는 무기가 별도 오브젝트다. 본체만 남긴다.
        actor = bpy.data.objects["Low_" + name]
        valid = actor.type == "MESH" and actor.data.materials[0].name == "Raiment"
        for obj in list(bpy.context.scene.objects):
            if obj != actor and obj.type == "MESH":
                bpy.data.objects.remove(obj, do_unlink=True)
    mesh = actor.data
    if not valid or len(mesh.uv_layers) != 1:
        raise ValueError(f"Unexpected character UV or material: {name}")
    # 무기와 손목 사이의 가림은 움직일 때 변한다. 작업용 장면에서만 다른 재질의 면을 뺀다.
    if len(mesh.materials) > 1:
        edit = bmesh.new()
        edit.from_mesh(mesh)
        bmesh.ops.delete(edit, geom=[f for f in edit.faces if f.material_index != 0], context='FACES')
        edit.to_mesh(mesh)
        edit.free()
        mesh.update()
    mesh.materials.clear()
    bpy.ops.object.select_all(action='DESELECT')
    actor.select_set(True)
    bpy.context.view_layer.objects.active = actor
    return actor


def bake(name, out):
    actor = body(name)
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 32
    scene.render.threads_mode = 'FIXED'
    scene.render.threads = 8
    scene.world = bpy.data.worlds.new("Baking")
    # 접힌 옷, 갑옷 이음새와 뿔 아래만 가린다. 큰 형태의 명암은 실시간 조명을 따른다.
    scene.world.light_settings.distance = models[name]["height"] * .068
    packed = bpy.data.images.load(str(source / name / "ORM.png"), check_existing=False)
    packed.colorspace_settings.name = 'Non-Color'
    if tuple(packed.size) != (2048, 2048):
        raise ValueError(f"Unexpected ORM resolution: {name}")
    original = pixels(packed)
    target = bpy.data.images.new("Occlusion", width=2048, height=2048, alpha=True, float_buffer=True)
    target.colorspace_settings.name = 'Non-Color'
    material = bpy.data.materials.new('Bake')
    actor.data.materials.append(material)
    nodes = material.node_tree.nodes
    node = nodes.new('ShaderNodeTexImage')
    node.image = target
    nodes.active = node
    bpy.ops.object.bake(type='AO', use_clear=True, margin=7, margin_type='EXTEND')
    data = pixels(target)
    covered = data[:, 3] > .5
    value = data[covered, 0]
    if covered.mean() < .25 or not np.isfinite(value).all() or value.std() < .02:
        raise ValueError(f"Missing AO on {name}: {covered.mean():.3f}")
    mixed = original.copy()
    mixed[:, 0] = 1.
    mixed[covered, 0] = .26 + .74 * np.sqrt(np.clip(value, 0., 1.))
    packed.pixels.foreach_set(mixed.ravel())
    folder = out / name
    folder.mkdir(exist_ok=True, parents=True)
    tmp = folder / "ORM.tmp.png"
    packed.filepath_raw = str(tmp)
    packed.file_format = 'PNG'
    packed.save()
    # 감마나 양자화가 거칠기와 금속성을 바꿨다면 교체하지 않는다.
    check = bpy.data.images.load(str(tmp), check_existing=False)
    check.colorspace_settings.name = 'Non-Color'
    result = pixels(check)
    if np.max(np.abs(result[:, 1:3] - original[:, 1:3])) > .0001 or np.max(np.abs(result[:, 0] - mixed[:, 0])) > .0021:
        raise ValueError(f"ORM round trip failed: {name}")
    tmp.replace(folder / "ORM.png")
    p10, median, p90 = np.percentile(result[covered, 0], [10, 50, 90])
    print(f"[AO] {name} coverage={covered.mean():.3f} p10={p10:.3f} median={median:.3f} p90={p90:.3f}", flush=True)


if __name__ == "__main__":
    destination, *names = sys.argv[sys.argv.index("--") + 1:]
    if not set(names).issubset(models):
        raise ValueError(f"Unknown regional monsters: {names}")
    for role in names or models:
        bake(role, Path(destination).resolve())

