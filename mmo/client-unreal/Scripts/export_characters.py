# 직업별 게임 원본에서 스킨과 동작을 함께 꺼낸다. Blender 배치 모드에서 -- Knight, -- Mage 또는 -- Archer를 지정한다.
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix
from mathutils.bvhtree import BVHTree


def check_blade(action, samples, first, last):
    """타격 순간 검끝이 칼날 대신 검의 넓은 면으로 상대를 미는지 검사한다."""
    points = np.asarray(samples)
    window = slice(first - 1, last)
    if len(samples) <= last:
        raise RuntimeError(f"Knight {action}: incomplete swing")
    axis = points[window, 3] - points[window, 2]
    axis /= np.linalg.norm(axis, axis=1, keepdims=True)
    normal = np.cross(points[window, 1] - points[window, 0], axis)
    normal /= np.linalg.norm(normal, axis=1, keepdims=True)
    travel = np.gradient(points[:, 3], axis=0)[window]
    travel -= axis * (travel * axis).sum(axis=1, keepdims=True)
    sine = np.abs((travel * normal).sum(axis=1)) / np.linalg.norm(travel, axis=1)
    angle = np.degrees(np.arcsin(np.clip(sine, 0, 1))).max()
    if not np.isfinite(angle) or angle > 5:
        raise RuntimeError(f"Knight {action}: invalid blade angle {angle:.2f}")
    print(f"[export] Knight {action}: max blade error {angle:.2f} deg")


def check_motion(name, rig, body, gear):
    """이동 중 지면과의 간격, 발 미끄러짐과 장비 관통을 검사한다."""
    scene = bpy.context.scene
    graph = bpy.context.evaluated_depsgraph_get()
    fps = scene.render.fps / scene.render.fps_base
    if fps != (50 if name == "Mage" else 30):
        raise RuntimeError(f"Unexpected {name} frame rate: {fps}")
    # 기사만 단위 높이로 저장했다. 아래에서 이동 거리와 키의 단위를 미터로 맞춘다.
    scale = 1.8 if name == "Knight" else 1.0

    def positions(mesh):
        vertices = mesh.evaluated_get(graph).data.vertices
        xyz = np.empty((len(vertices), 3), dtype=np.float32)
        vertices.foreach_get("co", xyz.ravel())
        return xyz * scale

    def dominant(mesh, index):
        group = max(mesh.data.vertices[index].groups, key=lambda g: g.weight)
        return mesh.vertex_groups[group.group].name

    # 활을 쥔 왼손은 손잡이와 함께 움직인다. 장전 중 오른손은 시위와 화살에만 접촉할 수 있다.
    # 로브와 양쪽 다리의 검사 면은 마법사 원본에 따로 표시했다.
    if name == "Mage":
        mask = body.data.attributes.get("coat_check")
        if mask is None or mask.domain != "FACE" or mask.data_type != "INT":
            raise RuntimeError("Missing robe and leg faces")
        robe = [tuple(f.vertices) for f in body.data.polygons if mask.data[f.index].value == 1]
        legs = [tuple(f.vertices) for f in body.data.polygons if mask.data[f.index].value == 2]
        if not robe or not legs:
            raise RuntimeError("Incomplete robe and leg faces")

    grip = None
    edges = np.array([e.vertices[:] for e in body.data.edges]).T
    rest = np.array([v.co[:] for v in body.data.vertices]) * scale
    lengths = np.linalg.norm(rest[edges[0]] - rest[edges[1]], axis=1)
    strikes = {"Attack": (13, 15), "Skill": (9, 11), "Whirl": (9, 21)} if name == "Knight" else {}
    if strikes and len(gear.data.vertices) != 336:
        raise RuntimeError("Verify the sword profile before exporting")
    hand, socket = ("hand_l", "Weapon_L") if name == "Archer" else ("hand_r", "Weapon_R")
    if name == "Archer":
        fingers = ("hand_", "thumb_", "index_", "middle_", "ring_", "pinky_")
        draw_hand = {i for i in range(len(body.data.vertices))
                     if (bone := dominant(body, i)).endswith("_r") and bone.startswith(fingers)}
        touch = {face.index for face in body.data.polygons if all(i in draw_hand for i in face.vertices)}
        joints = [dominant(gear, i) for i in range(len(gear.data.vertices))]
        drawing = {face.index for face in gear.data.polygons
                   if any(joints[i] in ("string", "nocked_arrow") for i in face.vertices)}
        bow = [tuple(f.vertices) for f in gear.data.polygons if all(joints[i] == "Weapon_L" for i in f.vertices)]
        arrow = [tuple(f.vertices) for f in gear.data.polygons if all(joints[i] == "nocked_arrow" for i in f.vertices)]
        if not bow or not arrow:
            raise RuntimeError("Missing bow or nocked arrow geometry")

    for action in bpy.data.actions:
        speed = {"Walk": 2, "Run": 6}.get(action.name)
        shooting = name == "Archer" and action.name in ("Attack", "Skill", "Rain")
        draw_start, release = (6, 12) if action.name == "Rain" else (8, 16)
        rig.animation_data.action = action
        rig.animation_data.action_slot = action.slots[0]
        # 이동은 1/4프레임마다 확인하고, 미끄러짐은 같은 정점이 연속한 두 정수 프레임에서 모두 바닥 1cm 이내일 때 잰다.
        blade_samples = []
        parts = 4
        previous = None
        drift = []
        for step in range(parts * (int(action.frame_range.y) - 1) + 1):
            scene.frame_set(1 + step // parts, subframe=(step % parts) / parts)
            label = f"{name} {action.name} frame {1 + step / parts}"
            if name in ("Archer", "Knight"):
                pose = rig.pose.bones
                relative = pose[hand].matrix.inverted() @ pose[socket].matrix
                if grip is None:
                    grip = relative.copy()
                if (grip.translation - relative.translation).length * scale > .0005 or abs(
                        grip.to_quaternion().dot(relative.to_quaternion())) < .99999:
                    raise RuntimeError(f"{label}: weapon moved in grip")
                if shooting and draw_start <= 1 + step / parts <= release:
                    # 중지가 시위를 거는 첫 관절을 잰다.
                    gap = (pose["middle_tip_r"].head - pose["string"].head).length
                    if gap > 0.015:
                        raise RuntimeError(f"{label}: draw hand is {gap * 1000:.2f} mm away from the string")
            xyz = positions(body)
            weapon = positions(gear)
            if min(xyz[:, 2].min(), weapon[:, 2].min()) < -0.002:
                raise RuntimeError(f"{label}: below ground")
            if name == "Mage":
                if BVHTree.FromPolygons(xyz, robe).overlap(BVHTree.FromPolygons(xyz, legs)):
                    raise RuntimeError(f"{label}: robe intersects legs")
            if not step % parts:
                if action.name in strikes:
                    # 태양검의 두 번째 단면 양 끝과 검신의 뿌리, 검끝 순서다.
                    blade_samples.append(weapon[[12, 19, 60, 61]])
                # 등과 머리카락이 연결된 부분이나 겨드랑이에서 한쪽 정점만 따라가는 오류를 막는다.
                extension = np.linalg.norm(xyz[edges[0]] - xyz[edges[1]], axis=1) - lengths
                if extension.max() > (.14 if name == "Mage" else .11):
                    raise RuntimeError(f"{label}: stretched edge by {extension.max() * 1000:.1f} mm")
            if shooting and pose["nocked_arrow"].scale.x > .03:
                shaft = BVHTree.FromPolygons(weapon, arrow)
                if shaft.overlap(BVHTree.FromPolygons(weapon, bow)):
                    raise RuntimeError(f"{label}: nocked arrow intersects bow")
            hits = BVHTree.FromObject(body, graph).overlap(BVHTree.FromObject(gear, graph))
            if shooting:
                hits = [(i, j) for i, j in hits if i not in touch or j not in drawing]
            if hits:
                raise RuntimeError(f"{label}: {gear.name} intersects body at {hits[0]}")
            if speed is None or step % parts:
                continue
            if previous is not None:
                contact = (xyz[:, 2] < 0.01) & (previous[:, 2] < 0.01)
                if contact.any():
                    delta = xyz[contact, 1] - previous[contact, 1] - speed / fps
                    drift.append(np.median(np.abs(delta)) * 1000)
            previous = xyz
        if blade_samples:
            check_blade(action.name, blade_samples, *strikes[action.name])
        if speed is not None:
            if not drift or np.mean(drift) > 10:
                raise RuntimeError(f"{name} {action.name}: missing contact or excessive foot drift")
            print(f"[export] {name} {action.name}: {np.mean(drift):.2f} mm/frame over {len(drift)} contacts")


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
    check_motion(name, rig, body, next(mesh for mesh in meshes if mesh != body))
    actions = {"Idle", "Run", "Walk", "Attack", "Skill", "Hit", "Cast", "Death", "Gather", "SelectionIdle"}
    if name == "Archer":
        actions.update({"Rain", "Hawk"})
    if name == "Knight":
        actions.update({"Bash", "Whirl", "Aegis", "Fury"})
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
    if {action.name for action in bpy.data.actions} != actions:
        raise RuntimeError("Unexpected action set")
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from wardrobe import bake
    bake(slug, body, out / "textures")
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
    dest = out / (slug + ".fbx")
    staging = dest.with_suffix(".tmp.fbx")
    bpy.ops.export_scene.fbx(
        filepath=str(staging), use_selection=True, object_types={"ARMATURE", "MESH"},
        apply_scale_options="FBX_SCALE_ALL", mesh_smooth_type="FACE", add_leaf_bones=False,
        bake_anim=True, bake_anim_use_all_actions=True, bake_anim_use_nla_strips=False,
        bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, path_mode="STRIP",
    )
    staging.replace(dest)
    print(f"[export] {dest}: {len(actions)} clips, {len(rig.data.bones)} bones")


if __name__ == "__main__":
    for character in sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ("Knight", "Mage", "Archer"):
        if character not in {"Knight", "Mage", "Archer"}:
            raise ValueError("Unknown class " + character)
        export(character)
