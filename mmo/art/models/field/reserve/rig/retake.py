"""게임용 FBX의 골격과 스킨을 그대로 읽어 동작과 무기 잔상만 다시 만든다. 원본 GLB를 변환할 필요가 없다.

    blender -b --factory-startup --python-exit-code 1 -P retake.py -- <배역 폴더> <출력 폴더> [이름 ..]
"""
import math
from pathlib import Path
import sys

import bpy
import numpy as np

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE))
from anatomy import skeleton
from build import CAST, FPS, animate
from weapons import WEAPONS, bake_trail


def load(key, source):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps = FPS
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = .01
    bpy.ops.import_scene.fbx(filepath=str(source/key/(key + ".fbx")))
    arm, = [o for o in scene.objects if o.type == "ARMATURE"]
    mesh, = [o for o in scene.objects if o.type == "MESH"]
    for o in (mesh, arm):
        if not np.allclose(o.matrix_world, np.eye(4), atol=1e-4):
            raise ValueError(f"{key}: {o.name} is not at the origin")
    # FBX를 읽으면 끝이 맞닿은 뼈가 서로 붙는다. 붙은 뼈는 위치 키를 무시하므로 뗀다.
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    for bone in arm.data.edit_bones:
        bone.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    data = mesh.data
    # 무기는 두 번째 재질이고 정점은 몸 뒤에 이어져 있다.
    body = {i for p in data.polygons if not p.material_index for i in p.vertices}
    first = len(body)
    if body != set(range(first)):
        raise ValueError(f"{key}: body vertices are not contiguous")
    bones, legs = skeleton(key)
    coords = np.array([v.co for v in data.vertices])
    scale = arm.data.bones[next(iter(legs))[0]].head_local.length / bones[legs[0][0]][1].length
    names, group = list(bones), {g.index: g.name for g in mesh.vertex_groups}
    weights = np.zeros((first, len(names)))
    for v in data.vertices[:first]:
        for g in v.groups:
            weights[v.index, names.index(group[g.group])] = g.weight
    for name, (_, head, _, _) in bones.items():
        if math.dist(arm.data.bones[name].head_local, head*scale) > .02:
            raise ValueError(f"{key}: {name} moved from the source skeleton")
    return arm, mesh, bones, legs, coords[:first]/scale, weights/weights.sum(1)[:, None], scale, first


source, output, *keys = sys.argv[sys.argv.index("--") + 1:]
for key in keys or CAST:
    folder = Path(output).resolve()/key
    folder.mkdir(parents=True, exist_ok=True)
    arm, mesh, bones, legs, points, weights, scale, first = load(key, Path(source).resolve())
    actions, ranges = animate(key, CAST[key], arm, mesh, bones, legs, points, weights, scale, folder)
    if key in WEAPONS:
        bake_trail(key, mesh, arm, actions["Attack"], folder, first, scale)
    print("RETAKE", key, ranges, flush=True)
