# 직업별 게임 원본에서 스킨과 동작을 함께 꺼낸다. Blender 배치 모드에서 -- Knight, -- Mage 또는 -- Archer를 지정한다.
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix
from mathutils.bvhtree import BVHTree


def check_staff(rig, body, staff):
    """지팡이와 손, 로브, 발이 겹치면 해당 동작과 프레임을 출력한다."""
    scene = bpy.context.scene
    graph = bpy.context.evaluated_depsgraph_get()
    for action in bpy.data.actions:
        rig.animation_data.action = action
        for frame in range(1, int(action.frame_range.y) + 1):
            scene.frame_set(frame)
            if BVHTree.FromObject(body, graph).overlap(BVHTree.FromObject(staff, graph)):
                raise RuntimeError(f"Mage {action.name} frame {frame}: staff intersects body")


def check_knight_motion(rig, body, sword):
    """키 사이의 관통을 검사하고 이동 속도를 더한 뒤 접지점의 전후 미끄러짐을 잰다."""
    scene = bpy.context.scene
    graph = bpy.context.evaluated_depsgraph_get()
    fps = scene.render.fps / scene.render.fps_base
    if fps != 30:
        raise RuntimeError(f"Unexpected knight frame rate: {fps}")

    def positions(mesh):
        vertices = mesh.evaluated_get(graph).data.vertices
        xyz = np.empty((len(vertices), 3), dtype=np.float32)
        vertices.foreach_get("co", xyz.ravel())
        return xyz * 1.8  # 단위 높이로 저장한 기사를 필드의 미터 단위로 변환한다.

    for action in bpy.data.actions:
        rig.animation_data.action = action
        rig.animation_data.action_slot = action.slots[0]
        speed = {"Walk": 2, "Run": 6}.get(action.name)
        previous = None
        drift = []
        for step in range(2 * (int(action.frame_range.y) - 1) + 1):
            scene.frame_set(1 + step // 2, subframe=(step % 2) * 0.5)
            xyz = positions(body)
            if min(xyz[:, 2].min(), positions(sword)[:, 2].min()) < -0.002:
                raise RuntimeError(f"Knight {action.name} frame {1 + step / 2}: below ground")
            if BVHTree.FromObject(body, graph).overlap(BVHTree.FromObject(sword, graph)):
                raise RuntimeError(f"Knight {action.name} frame {1 + step / 2}: sword intersects body")
            if speed is None or step % 2:
                continue
            # 정수 프레임 두 장 모두 바닥에서 1cm 이내인 같은 정점만 비교한다. 전방은 -Y다.
            if previous is not None:
                contact = (xyz[:, 2] < 0.01) & (previous[:, 2] < 0.01)
                if contact.any():
                    delta = xyz[contact, 1] - previous[contact, 1] - speed / fps
                    drift.append(np.median(np.abs(delta)) * 1000)
            previous = xyz
        if speed is not None:
            if not drift or np.mean(drift) > 10:
                raise RuntimeError(f"Knight {action.name}: missing contact or excessive foot drift")
            print(f"[export] Knight {action.name}: {np.mean(drift):.2f} mm/frame over {len(drift)} contacts")


def export(name):
    slug = name.lower()
    art = Path(__file__).resolve().parents[2] / "art"
    filename = "SolarKnight_Animated.blend" if name == "Knight" else name + "_Game.blend"
    source = art / "models" / (slug + "_tripo") / "game" / filename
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
    if name == "Mage":
        check_staff(rig, body, next(mesh for mesh in meshes if mesh != body))
    actions = {"Idle", "Run", "Walk", "Attack", "Skill", "Hit", "Cast", "Death", "Gather", "SelectionIdle"}
    if name == "Mage":
        actions.update({"Bolt", "Frost", "Meteor", "Pyro", "Heal", "Spirit"})
    if name == "Knight":
        if sum(len(mesh.data.loop_triangles) for mesh in meshes) != 7006 or len(rig.data.bones) != 57:
            raise RuntimeError("Unexpected knight triangle or bone count")
        actions.remove("Cast")
        sys.path.insert(0, str(Path(__file__).resolve().parent))
        from export_knight import check_selection_pose
        sword = bpy.data.objects["Weapon_Sword"]
        check_selection_pose(rig, bpy.data.actions["SelectionIdle"], body, sword)
        check_knight_motion(rig, body, sword)
    if {action.name for action in bpy.data.actions} != actions:
        raise RuntimeError("Unexpected action set")
    # 기사는 리타기팅 때 단위 높이로 이미 환산했다. 나머지는 같은 기준 높이로 뼈, 본체, 장비, 동작의 이동량을 함께 환산한다.
    height = 1.0 if name == "Knight" else 1.8
    scale = Matrix.Scale(1 / height, 4)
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
                                point.co.y /= height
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


if __name__ == "__main__":
    for character in sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ("Knight", "Mage", "Archer"):
        if character not in {"Knight", "Mage", "Archer"}:
            raise ValueError("Unknown class " + character)
        export(character)
