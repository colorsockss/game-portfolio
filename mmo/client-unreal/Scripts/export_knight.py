# Blender에서 만든 기사(1.8 m, 뼈 16개)에 Quaternius의 Universal Animation Library 1·2 동작을 옮긴다.
# mmo/art/models/knight_v3/game/ → mmo/art/characters/knight.fbx와 텍스처. 그 뒤 Unreal에서 import_characters.py를 돌린다.
# 마법사는 아직 System G6(export_characters.py)이다. UAL은 저장소에 두지 않고 MMO_ART_SOURCE(기본 ~/.cache/mmo-art-sources)에 푼다.
#   ual1/Universal Animation Library[Standard]/      Universal Animation Library[Standard].zip(itch.io)
#   ual2/Universal Animation Library 2[Standard]/    Universal Animation Library 2[Standard].zip(itch.io)
#
#   ~/.cache/blender/Blender.app/Contents/MacOS/Blender --disable-autoexec -b --factory-startup --python mmo/client-unreal/Scripts/export_knight.py
#
import math
import os
import shutil
import sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from attach_equipment import attach_equipment
from mathutils import Matrix, Vector

SOURCE = os.environ.get("MMO_ART_SOURCE", os.path.expanduser("~/.cache/mmo-art-sources"))
UAL1 = os.path.join(SOURCE, "ual1/Universal Animation Library[Standard]/Unity/UAL1_Standard.fbx")
UAL2 = os.path.join(SOURCE, "ual2/Universal Animation Library 2[Standard]/Unity/UAL2_Standard.fbx")
ART = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../art"))
OUT = os.path.join(ART, "characters")
KNIGHT = os.path.join(ART, "models", "knight_v3", "game")
FPS = 30

# 직업 → 역할마다 (팩, 동작, 앞에서 버릴 프레임 수) 조각들. 조각은 이어 붙인다(스킬 = 베기 + 회복). ("hold", n)은 다음 조각의 첫 자세를 n프레임
# 더 둔다. 칼끝이 가장 빨리 나가는 때를 데이터의 타격까지의 시간(Classes의 기사 공격 430 ms, Skills의 기사 공격 스킬 280 ms)에 맞춘 것이다.
# Sword_Attack은 383 ms, Sword_Regular_A는 250 ms라 1프레임씩 앞에 두어 417 ms와 283 ms.
ATTACK_HOLD = 1
SKILL_HOLD = 1
# 공격은 대기(Sword_Idle)의 자세에서 시작해 그 자세로 끝나는 Sword_Attack이다. 연속기의 조각(Sword_Regular_A·B·C)은 몸이 120–170° 돌아
# 기본 공격으로 되풀이하면 빙빙 돌아 보여서, 한 번 크게 도는 베기(Sword_Regular_A + 회복)는 스킬에 쓴다.
CLASSES = {
    "knight": {
        "Idle": [("ual1", "Sword_Idle", 0)],
        "Run": [("ual1", "Jog_Fwd_Loop", 0)],
        "Attack": [("hold", ATTACK_HOLD), ("ual1", "Sword_Attack", 0)],
        "Skill": [("hold", SKILL_HOLD), ("ual2", "Sword_Regular_A", 0), ("ual2", "Sword_Regular_A_Rec", 0)],
        "Gather": [("ual2", "Farm_Harvest", 0)],
        "Hit": [("ual1", "Hit_Chest", 0)],
        "Death": [("ual1", "Death01", 0)],
    },
}
# 무기 뼈의 자리를 정하는 동작(손가락이 칼자루를 쥔 것).
GRIP_ROLE = "Idle"
# 기사 ← UAL. 손가락은 같은 이름이라 아래에서 더한다.
BONE_MAP = {
    "pelvis": "pelvis", "Abdomen": "spine_01", "spine_03": "spine_03", "neck_01": "neck_01", "head": "Head",
}
for side in ("l", "r"):
    for name in ("clavicle", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot", "ball"):
        BONE_MAP[f"{name}_{side}"] = f"{name}_{side}"
    for finger in ("thumb", "index", "middle", "ring", "pinky"):
        for i in (1, 2, 3):
            BONE_MAP[f"{finger}_0{i}_{side}"] = f"{finger}_0{i}_{side}"


def fail(message):
    print(f"[export] ERROR {message}")
    sys.exit(1)


def rot(matrix):
    return matrix.to_3x3().normalized().to_quaternion()


def import_fbx(path):
    if not os.path.isfile(path):
        fail(f"{path} is missing")
    before = set(bpy.data.objects)
    actions_before = set(bpy.data.actions)
    bpy.ops.import_scene.fbx(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    armature = next(o for o in new if o.type == "ARMATURE")
    return armature, [o for o in new if o.type == "MESH"], [a for a in bpy.data.actions if a not in actions_before]


def hand_parts(mesh, group):
    """손바닥, 손등과 분리된 손가락 메시를 연결된 꼭짓점 단위로 찾는다."""
    vertices = mesh.data.vertices
    remaining = {v.index for v in vertices if any(g.group == group.index for g in v.groups)}
    adjacent = {i: set() for i in remaining}
    for edge in mesh.data.edges:
        a, b = edge.vertices
        if a in remaining and b in remaining:
            adjacent[a].add(b)
            adjacent[b].add(a)
    while remaining:
        part = [remaining.pop()]
        for i in part:
            for j in adjacent[i] & remaining:
                remaining.remove(j)
                part.append(j)
        yield [vertices[i] for i in part]


def add_fingers(mesh, bones, side):
    # 장갑의 다섯 손가락은 각각 여섯 꼭짓점으로 된 단면 다섯 줄이다. 마디 중심을 기준으로 뼈를 세운다.
    hand = f"hand_{side}"
    palm = mesh.vertex_groups[hand]
    parts = [p for p in hand_parts(mesh, palm) if max(v.co.z for v in p) < bones[hand].head.z]
    if len(parts) != 5 or any(len(p) != 30 for p in parts):
        fail(f"Unexpected glove topology on {hand}")
    thumb = max(parts, key=lambda p: max(v.co.z for v in p))
    parts.remove(thumb)
    parts.sort(key=lambda p: abs(sum(v.co.x for v in p)))
    for part, finger in zip(parts + [thumb], ("pinky", "ring", "middle", "index", "thumb")):
        direction = Vector((0.85 if side == "l" else -0.85, 0, -1)) if finger == "thumb" else Vector((0, 0, -1))
        part.sort(key=lambda v: v.co.dot(direction))
        rings = [part[i:i + 6] for i in range(0, 30, 6)]
        centers = [sum((v.co for v in ring), Vector()) / 6 for ring in rings]
        parent = bones[hand]
        for i in range(3):
            bone = bones.new(f"{finger}_0{i + 1}_{side}")
            bone.parent = parent
            bone.head = centers[i]
            bone.tail = centers[i + 1 if i < 2 else 4]
            indices = [v.index for ring in (rings[i:i + 1] if i < 2 else rings[i:]) for v in ring]
            palm.remove(indices)
            mesh.vertex_groups.new(name=bone.name).add(indices, 1.0, "REPLACE")
            parent = bone
        if finger == "middle":
            bones[hand].tail = centers[0]


def prepare_knight(target, mesh):
    """V3의 16개 자세용 뼈를 기준으로 UAL 동작과 상체 슬롯에 필요한 관절을 더한다."""
    names = {"Root": "root", "Pelvis": "pelvis", "Chest": "Abdomen", "Head": "head"}
    for side in ("l", "r"):
        for old, new in (("UpperArm", "upperarm"), ("Forearm", "lowerarm"), ("Hand", "hand"),
                         ("Thigh", "thigh"), ("Shin", "calf"), ("Foot", "foot")):
            names[f"{old}.{side.upper()}"] = f"{new}_{side}"
    for old, new in names.items():
        target.data.bones[old].name = new
        if old in mesh.vertex_groups:
            mesh.vertex_groups[old].name = new

    bpy.context.view_layer.objects.active = target
    bpy.ops.object.mode_set(mode="EDIT")
    bones = target.data.edit_bones
    # FBX가 루트 끝에 붙인 골반을 떼어야 달리거나 숙일 때의 이동 키가 적용된다.
    bones["pelvis"].use_connect = False
    bones["root"].tail = (0, -0.1, 0)
    abdomen, head = bones["Abdomen"], bones["head"]
    abdomen.head.z = 1.07
    abdomen.tail = (0, 0, 1.23)
    chest = bones.new("spine_03")
    chest.parent, chest.head, chest.tail = abdomen, abdomen.tail, (0, 0, 1.49)
    neck = bones.new("neck_01")
    neck.parent, neck.head, neck.tail = chest, chest.tail, head.head
    head.parent = neck
    head.tail = (0, 0, 1.75)
    for side, sign in (("l", 1), ("r", -1)):
        upper = bones[f"upperarm_{side}"]
        clavicle = bones.new(f"clavicle_{side}")
        clavicle.parent, clavicle.head, clavicle.tail = chest, (sign * 0.025, 0, 1.46), upper.head
        upper.parent = clavicle
        add_fingers(mesh, bones, side)
        foot = bones[f"foot_{side}"]
        foot.tail = (sign * 0.169, -0.09, 0.037)
        toe = bones.new(f"ball_{side}")
        toe.parent, toe.head, toe.tail = foot, foot.tail, (sign * 0.18, -0.17, 0.03)
    bpy.ops.object.mode_set(mode="OBJECT")

    # 팔·다리가 움직일 때 겨드랑이, 허리와 옷자락의 이음새가 갈라지지 않게 경계만 섞는다.
    groups = mesh.vertex_groups
    for name in ("spine_03", "neck_01", "clavicle_l", "clavicle_r", "ball_l", "ball_r"):
        groups.new(name=name)
    for v in mesh.data.vertices:
        x, y, z = v.co
        side = "l" if x > 0 else "r"
        original = groups[v.groups[0].group]
        def blend(name, weight):
            w = max(0, min(weight, 1))
            if w:
                original.add([v.index], 1 - w, "REPLACE")
                groups[name].add([v.index], w, "REPLACE")
        if original.name == "Abdomen":
            blend("spine_03", (z - 1.17) / 0.15)
        elif original.name == "head":
            blend("neck_01", (1.57 - z) / 0.06)
        elif original.name == "pelvis" and z < 0.94:
            # 앞자락은 무릎이 올라와도 관통하지 않게 일찍부터 허벅지를 따른다.
            rate = 5.3 if y < -0.09 else 4.1
            blend(f"thigh_{side}", (0.946 - z) * rate * min(1, abs(x) / 0.055))
        elif original.name.startswith("upperarm_"):
            blend(f"clavicle_{side}", (z - 1.37) / 0.22)
        elif original.name.startswith("calf_"):
            blend(f"thigh_{side}", (z - 0.59) / 0.19)
        elif original.name.startswith("thigh_"):
            blend(f"calf_{side}", (0.68 - z) / 0.17)
        elif original.name.startswith("foot_"):
            blend(f"ball_{side}", (-y - 0.065) / 0.08)
    # 기존 표현 표가 키 1인 메시를 1.8배 하므로 메시와 바인드 포즈를 함께 정규화한다.
    scale = Matrix.Scale(1.0 / 1.8, 4)
    target.data.transform(scale)
    mesh.data.transform(scale)
    bpy.context.view_layer.update()


def ordered_bones(armature):
    def depth(bone):
        return 0 if bone.parent is None else 1 + depth(bone.parent)
    return sorted(armature.data.bones, key=depth)


def use_action(obj, action):
    obj.animation_data_create()
    obj.animation_data.action = action
    if action.slots and obj.animation_data.action_slot is None:
        obj.animation_data.action_slot = action.slots[0]


def landmark(armature, bone_name, side_of):
    """쉬는 자세에서 뼈의 비틀림을 정하는 몸의 방향(월드). 팔과 손가락은 손가락 마디의 선(새끼 → 검지), 엄지는 손바닥의 법선, 발은 옆, 나머지는 앞(-Y)."""
    w = armature.matrix_world
    side = side_of(bone_name)
    if side and bone_name.startswith(("upperarm", "lowerarm", "hand", "index", "middle", "ring", "pinky", "thumb")):
        bones = armature.data.bones
        knuckles = w @ bones[f"index_01_{side}"].head_local - w @ bones[f"pinky_01_{side}"].head_local
        if bone_name.startswith("thumb"):
            palm = w @ bones[f"middle_01_{side}"].head_local - w @ bones[f"hand_{side}"].head_local
            return knuckles.cross(palm)
        return knuckles
    if bone_name.startswith(("foot", "ball")):
        return Vector((1, 0, 0))
    return Vector((0, -1, 0))


def rest_frame(armature, bone_name, side_of):
    """뼈의 방향(Y)과 몸의 방향(X)으로 만든 직교 틀(월드 회전)."""
    rest = armature.matrix_world @ armature.data.bones[bone_name].matrix_local
    y = (rest.to_3x3().normalized() @ Vector((0, 1, 0))).normalized()
    x = landmark(armature, bone_name, side_of)
    x = (x - y * x.dot(y)).normalized()
    return Matrix((x, y, x.cross(y))).transposed().to_quaternion()


def face_like(source, target):
    """UAL은 +Y를, 기사는 -Y를 본다. 발끝(foot → ball)의 방향이 같아지게 원본 아마추어를 Z축으로 돌린 빈 부모 아래에 둔다(월드 회전을 옮기므로
    보는 쪽이 같아야 함). 오브젝트를 직접 돌리면 UAL의 동작에 든 오브젝트의 회전 키가 덮어써 동작 중에는 돌지 않았다."""
    def yaw(armature):
        w, b = armature.matrix_world, armature.data.bones
        toe = sum((w @ b[f"ball_{s}"].head_local - w @ b[f"foot_{s}"].head_local for s in ("l", "r")), Vector())
        return math.atan2(toe.y, toe.x)
    turn = bpy.data.objects.new(f"{source.name}_Turn", None)
    bpy.context.scene.collection.objects.link(turn)
    turn.rotation_euler.z = yaw(target) - yaw(source)
    source.parent = turn
    source.matrix_parent_inverse = Matrix.Identity(4)
    bpy.context.view_layer.update()


def side_suffix(name):
    return name[-1] if name[-2:] in ("_l", "_r") else None


class Retarget:
    """UAL 아마추어 하나의 동작을 기사 아마추어로 옮긴다."""

    def __init__(self, target, source):
        self.target, self.source = target, source
        self.bones = ordered_bones(target)
        wt, ws = target.matrix_world, source.matrix_world
        self.offset = {}
        for name, source_name in BONE_MAP.items():
            if name not in target.data.bones or source_name not in source.data.bones:
                fail(f"bone {name} or {source_name} is missing")
            t_rest = wt @ target.data.bones[name].matrix_local
            s_rest = ws @ source.data.bones[source_name].matrix_local
            # 쉬는 자세의 두 뼈를 같은 몸의 방향(뼈의 방향과 비틀림)으로 맞추는 월드 회전. 손바닥이 아래(UAL)와 안쪽(기사)처럼 달라도 맞는다.
            align = rest_frame(target, name, side_suffix) @ rest_frame(source, source_name, side_suffix).inverted()
            self.offset[name] = rot(s_rest).inverted() @ align.inverted() @ rot(t_rest)
        self.pelvis_rest_t = target.data.bones["pelvis"].head_local.copy()
        self.pelvis_rest_s = ws @ source.data.bones["pelvis"].head_local
        self.ratio = (wt @ self.pelvis_rest_t).z / self.pelvis_rest_s.z

    def pose(self):
        """지금 프레임의 UAL 자세를 기사의 뼈마다 matrix_basis로."""
        wt_inv = self.target.matrix_world.inverted()
        ws = self.source.matrix_world
        posed, basis = {}, {}
        for bone in self.bones:
            rest = bone.matrix_local
            base = posed[bone.parent.name] @ bone.parent.matrix_local.inverted() @ rest if bone.parent else rest.copy()
            source_name = BONE_MAP.get(bone.name)
            if source_name is None:
                posed[bone.name] = base
                basis[bone.name] = Matrix.Identity(4)
                continue
            s_now = ws @ self.source.pose.bones[source_name].matrix
            want = rot(wt_inv) @ rot(s_now) @ self.offset[bone.name]
            head = base.translation
            if bone.name == "pelvis":
                moved = (ws @ self.source.pose.bones["pelvis"].head) - self.pelvis_rest_s
                head = self.pelvis_rest_t + rot(wt_inv) @ (moved * self.ratio)
            posed[bone.name] = Matrix.Translation(head) @ want.to_matrix().to_4x4()
            basis[bone.name] = base.inverted() @ posed[bone.name]
        return basis


def bake(retarget_of, actions, role, segments):
    """조각들을 이어 역할 이름의 동작 하나로 굽는다."""
    target = next(iter(retarget_of.values())).target
    baked = bpy.data.actions.new(role)
    use_action(target, baked)
    for pb in target.pose.bones:
        pb.rotation_mode = "QUATERNION"
    frame = 1
    scene = bpy.context.scene
    hold = 0
    for segment in segments:
        if segment[0] == "hold":
            hold = segment[1]
            continue
        pack, name, skip = segment
        action = actions[pack].get(name)
        if action is None:
            fail(f"{pack} has no action {name}")
        retarget = retarget_of[pack]
        use_action(retarget.source, action)
        start, end = int(action.frame_range[0]) + skip, int(action.frame_range[1])
        for f in [start] * hold + list(range(start, end + 1)):
            scene.frame_set(f)
            for name_, matrix in retarget.pose().items():
                pb = target.pose.bones[name_]
                pb.matrix_basis = matrix
                pb.keyframe_insert("rotation_quaternion", frame=frame)
                if name_ == "pelvis":
                    pb.keyframe_insert("location", frame=frame)
            frame += 1
        hold = 0
    return baked, frame - 1


def add_weapon_bone(target, grip_action):
    """칼을 쥔 동작의 첫 프레임에서 손가락이 감싼 곳에 Weapon_R을 둔다(Y축 = 새끼손가락 → 검지 쪽, Z축 = 손바닥의 법선)."""
    use_action(target, grip_action)
    bpy.context.scene.frame_set(1)
    pose = target.pose.bones
    joints = [pose[f"{f}_0{i}_r"].head for f in ("index", "middle", "ring", "pinky") for i in (1, 2, 3)]
    center = sum(joints, Vector()) / len(joints)
    forward = (pose["middle_01_r"].head - pose["hand_r"].head).normalized()
    along = pose["index_01_r"].head - pose["pinky_01_r"].head
    along = (along - forward * along.dot(forward)).normalized()
    normal = forward.cross(along).normalized()
    grip = Matrix((along.cross(normal), along, normal)).transposed().to_4x4()
    grip.translation = center
    hand_posed = pose["hand_r"].matrix
    local = hand_posed.inverted() @ grip
    hand_rest = target.data.bones["hand_r"].matrix_local
    bpy.context.view_layer.objects.active = target
    bpy.ops.object.mode_set(mode="EDIT")
    bone = target.data.edit_bones.new("Weapon_R")
    bone.parent = target.data.edit_bones["hand_r"]
    bone.head = (0, 0, 0)
    bone.tail = (0, 0.05, 0)
    bone.matrix = hand_rest @ local
    bpy.ops.object.mode_set(mode="OBJECT")


os.makedirs(os.path.join(OUT, "textures"), exist_ok=True)
for class_name, roles in CLASSES.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = FPS
    target, meshes, _ = import_fbx(os.path.join(KNIGHT, "knight_v3.fbx"))
    if len(meshes) != 1:
        fail(f"{class_name}.fbx should have one mesh, found {len(meshes)}")
    mesh = meshes[0]
    prepare_knight(target, mesh)
    mesh.name = class_name
    mesh.data.materials[0].name = class_name

    retarget_of, actions = {}, {}
    for pack, path in (("ual1", UAL1), ("ual2", UAL2)):
        source, source_meshes, source_actions = import_fbx(path)
        for m in source_meshes:
            bpy.data.objects.remove(m)
        face_like(source, target)
        retarget_of[pack] = Retarget(target, source)
        actions[pack] = {a.name.rsplit("|", 1)[-1]: a for a in source_actions}

    frames = {}
    baked = {}
    for role, segments in roles.items():
        baked[role], frames[role] = bake(retarget_of, actions, role, segments)
    add_weapon_bone(target, baked[GRIP_ROLE])
    sword = attach_equipment(target, "Weapon_Sword")

    for retarget in retarget_of.values():
        turn = retarget.source.parent
        bpy.data.objects.remove(retarget.source)
        bpy.data.objects.remove(turn)
    for action in list(bpy.data.actions):
        if action not in baked.values():
            bpy.data.actions.remove(action)
    use_action(target, baked["Idle"])
    # Unreal은 FBX에서 이름이 Armature인 아마추어 노드를 뼈로 두지 않는다. 동작의 이름은 Armature|<역할>이 된다(export_characters.py와 같음).
    target.name = "Armature"

    bpy.ops.object.select_all(action="DESELECT")
    for obj in (target, mesh, sword):
        obj.select_set(True)
    bpy.context.view_layer.objects.active = target
    path = os.path.join(OUT, f"{class_name}.fbx")
    bpy.ops.export_scene.fbx(
        filepath=path,
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        apply_scale_options="FBX_SCALE_ALL",
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
        bake_anim=True,
        bake_anim_use_all_actions=True,
        bake_anim_use_nla_strips=False,
        bake_anim_force_startend_keying=True,
        bake_anim_simplify_factor=0.0,
        path_mode="STRIP",
    )
    for kind in ("basecolor", "normal", "orm"):
        shutil.copyfile(os.path.join(KNIGHT, f"knight_v3_{kind}.png"), os.path.join(OUT, "textures", f"{class_name}_{kind}.png"))
    tris = sum(len(p.vertices) - 2 for m in (mesh, sword) for p in m.data.polygons)
    print(f"[export] {path}: {tris} triangles, {len(target.data.bones)} bones, "
          f"actions {sorted((role, n) for role, n in frames.items())}")
