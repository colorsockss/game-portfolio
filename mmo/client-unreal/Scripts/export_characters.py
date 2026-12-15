# 직업별 게임 원본에서 스킨과 동작을 함께 꺼낸다. Blender 배치 모드에서 -- Mage 또는 -- Archer를 지정한다.
import sys
from pathlib import Path

import bpy
from mathutils import Matrix


def export(name):
    slug = name.lower()
    art = Path(__file__).resolve().parents[2] / "art"
    source = art / "models" / (slug + "_tripo") / "game" / (name + "_Game.blend")
    out = art / "characters"
    bpy.ops.wm.open_mainfile(filepath=str(source))
    rig = bpy.data.objects["Armature"]
    body = bpy.data.objects[slug]
    meshes = [o for o in bpy.context.scene.objects if o.type == "MESH" and o.find_armature() == rig]
    if body not in meshes or len(meshes) != 2 or not any(o.name.startswith("Weapon_") for o in meshes):
        raise RuntimeError("Missing body or class equipment")
    for mesh in meshes:
        if any(not 1 <= len(v.groups) <= 4 or abs(sum(g.weight for g in v.groups) - 1) > 1e-5 for v in mesh.data.vertices):
            raise RuntimeError("Invalid skin weights")
    actions = {"Idle", "Run", "Walk", "Attack", "Skill", "Hit", "Cast", "Death", "Gather", "SelectionIdle"}
    if {action.name for action in bpy.data.actions} != actions:
        raise RuntimeError("Unexpected action set")
    # 기사와 같은 기준 높이로 뼈, 본체, 장비, 동작의 이동량을 함께 환산한다.
    scale = Matrix.Scale(1 / 1.8, 4)
    rig.data.transform(scale)
    bpy.ops.object.select_all(action="DESELECT")
    for mesh in meshes:
        mesh.data.transform(scale)
        mesh.select_set(True)
    for action in bpy.data.actions:
        for layer in action.layers:
            for strip in layer.strips:
                for bag in strip.channelbags:
                    for curve in bag.fcurves:
                        if curve.data_path.endswith(".location"):
                            for point in curve.keyframe_points:
                                point.co.y /= 1.8
                            curve.update()
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    rig.animation_data.action = bpy.data.actions["Idle"]
    bpy.context.scene.frame_set(1)
    images = {}
    for label in ("BaseColor", "Normal", "ORM"):
        image = bpy.data.images[label + ".png"]
        if not image.packed_file or tuple(image.size) != (2048, 2048):
            raise RuntimeError("Missing packed 2K map: " + label)
        images[label.lower()] = image.packed_file.data
    dest = out / (slug + ".fbx")
    staging = dest.with_suffix(".tmp.fbx")
    bpy.ops.export_scene.fbx(
        filepath=str(staging), use_selection=True, object_types={"ARMATURE", "MESH"},
        apply_scale_options="FBX_SCALE_ALL", mesh_smooth_type="FACE", add_leaf_bones=False,
        bake_anim=True, bake_anim_use_all_actions=True, bake_anim_use_nla_strips=False,
        bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, path_mode="STRIP",
    )
    for label, data in images.items():
        path = out / "textures" / f"{slug}_{label}.png"
        temp = path.with_suffix(".tmp")
        temp.write_bytes(data)
        temp.replace(path)
    staging.replace(dest)
    print(f"[export] {dest}: {len(actions)} clips, {len(rig.data.bones)} bones")


models = Path(__file__).resolve().parents[2] / "art/models"
available = [name for name in ("Mage", "Archer") if (models / (name.lower() + "_tripo/game") / (name + "_Game.blend")).is_file()]
for character in sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else available:
    if character not in {"Mage", "Archer"}:
        raise ValueError("Unknown class " + character)
    export(character)
