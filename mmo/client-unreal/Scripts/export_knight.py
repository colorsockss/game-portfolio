# 타이틀 기사의 1.8 m 리그에 Quaternius의 Universal Animation Library 1·2 동작을 옮긴다.
# mmo/art/models/knight_tripo/game/ → mmo/art/characters/knight.fbx와 텍스처. 그 뒤 Unreal에서 import_characters.py를 돌린다.
# 마법사는 아직 System G6(export_characters.py)이다. UAL은 저장소에 두지 않고 MMO_ART_SOURCE(기본 ~/.cache/mmo-art-sources)에 푼다.
#   ual1/Universal Animation Library[Standard]/      Universal Animation Library[Standard].zip(itch.io)
#   ual2/Universal Animation Library 2[Standard]/    Universal Animation Library 2[Standard].zip(itch.io)
#
#   ~/.cache/blender/Blender.app/Contents/MacOS/Blender --disable-autoexec -b --factory-startup --python mmo/client-unreal/Scripts/export_knight.py
#
import math
import os
import sys
from pathlib import Path

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from attach_equipment import attach_equipment
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

SOURCE = os.environ.get("MMO_ART_SOURCE", os.path.expanduser("~/.cache/mmo-art-sources"))
UAL1 = os.path.join(SOURCE, "ual1/Universal Animation Library[Standard]/Unity/UAL1_Standard.fbx")
UAL2 = os.path.join(SOURCE, "ual2/Universal Animation Library 2[Standard]/Unity/UAL2_Standard.fbx")
ART = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../art"))
OUT = os.path.join(ART, "characters")
KNIGHT = os.path.join(ART, "models", "knight_tripo", "game")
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


def load_knight():
    """본과 가중치를 편집한 게임용 원본을 열고 표현 표의 1.8배에 맞춰 정규화한다."""
    bpy.ops.wm.open_mainfile(filepath=os.path.join(KNIGHT, "SolarKnight_Game.blend"), load_ui=False)
    target = bpy.data.objects["Armature"]
    mesh = bpy.data.objects["knight"]
    if mesh.find_armature() != target or len(mesh.data.loop_triangles) != 6386:
        fail("Invalid knight rig or LOD 0 triangle count")
    if any(not 1 <= len(v.groups) <= 4 or abs(sum(g.weight for g in v.groups) - 1) > 1e-5 for v in mesh.data.vertices):
        fail("Invalid knight skin weights")
    scale = Matrix.Scale(1.0 / 1.8, 4)
    target.data.transform(scale)
    mesh.data.transform(scale)
    bpy.context.view_layer.update()
    return target, mesh


def cape_rotation(role, phase, joint, chest, hips):
    """상체의 숙임을 그대로 물려받지 않도록 등에서 자락까지 절대 경사를 정한다."""
    progress = phase / math.tau
    pitch, roll, yaw = chest.to_euler("XYZ")
    hip_yaw = hips.to_euler("XYZ").z
    twist = math.atan2(math.sin(hip_yaw - yaw), math.cos(hip_yaw - yaw))
    wave = math.sin(phase - joint * 0.65)
    # 어깨에서 먼저 들리고 무게가 실린 자락은 늦게 내려온다.
    angles = (39, 19, 8, 3)
    sway = (joint + 1) * 0.45 * wave
    if role == "Run":
        angles = (57, 56, 51, 45)
        sway = (joint + 1) * 1.45 * math.sin(phase * 2 - joint * 0.7)
    elif role == "Gather":
        bend = min(1, max(0, (math.degrees(pitch) - 20) / 70))
        angles = (40 + 48 * bend, 23 + 41 * bend, 10 + 20 * bend, 5 + 5 * bend)
    elif role in ("Attack", "Skill"):
        lift = math.sin(phase / 2) ** 2
        if role == "Skill":
            lift = math.exp(-((progress - 0.26) / 0.175) ** 2) * math.sin(phase / 2)
        angles = (40 + 19 * lift, 18 + 35 * lift, 10 + 39 * lift, 6 + 40 * lift)
        if role == "Skill":
            windup = math.exp(-((progress - 0.145) / 0.08) ** 2)
            angles = tuple(a + windup * d for a, d in zip(angles, (23, 29, 32, 37)))
    elif role == "Death":
        # 바닥에 먼저 닿는 아래 두 마디부터 접는다.
        fall = min(1, max(0, (progress - 0.245) / (0.185 - 0.009 * joint)))
        fall *= fall * (3 - 2 * fall)
        angles = tuple(a - (96.36 + a) * fall for a in (40, 22, 14, 9))
        sway *= 1 - fall
    # 허리의 회전을 따라가되 등 쪽은 어깨에 가깝게 둔다.
    turn = yaw + twist * (0.45, 0.72, 0.85, 0.9)[joint]
    tilt = roll * (0.4, 0.18, 0.08, 0.0)[joint]
    if role == "Death":
        tilt *= 1 - fall
        turn *= 1 - fall
    return (Matrix.Rotation(turn, 4, "Z") @ Matrix.Rotation(tilt, 4, "Y")
            @ Matrix.Rotation(math.radians(angles[joint] + sway), 4, "X"))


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
        # 발바닥의 실제 스킨 가중치로 지면 높이를 측정한다.
        body = bpy.data.objects["knight"]
        self.soles = []
        for v in body.data.vertices:
            if v.co.z < 0.085:
                groups = [(target.data.bones[body.vertex_groups[g.group].name], g.weight) for g in v.groups]
                self.soles.append([(b.name, b.matrix_local.inverted() @ v.co, w) for b, w in groups])
        self.ratio = (wt @ self.pelvis_rest_t).z / self.pelvis_rest_s.z

    def pose(self, role, phase):
        """지금 프레임의 UAL 자세를 기사의 뼈마다 matrix_basis로."""
        wt_inv = self.target.matrix_world.inverted()
        ws = self.source.matrix_world
        posed, basis = {}, {}

        def delta(key):
            return rot(posed[key] @ self.target.data.bones[key].matrix_local.inverted())

        for bone in self.bones:
            rest = bone.matrix_local
            base = posed[bone.parent.name] @ bone.parent.matrix_local.inverted() @ rest if bone.parent else rest.copy()
            source_name = BONE_MAP.get(bone.name)
            if bone.name.startswith("cape_"):
                joint = int(bone.name[-1]) - 1
                swing = cape_rotation(role, phase, joint, delta("spine_03"), delta("pelvis"))
                posed[bone.name] = swing @ rest
                origin = base.translation.copy()
                if joint == 0:
                    # 망토의 안쪽 주름이 견갑과 팔꿈치 뒤에 오도록 등에서 간격을 둔다.
                    gap = 0.036 if role == "Run" else 0.077
                    if role == "Skill":
                        gap += 0.018 * math.exp(-((phase / math.tau - 0.145) / 0.08) ** 2)
                    offset = swing @ Vector((0, gap, 0))
                    offset.z *= 0.12
                    if role == "Death":
                        fall = max(0, min(1, (phase / math.tau - 0.245) / 0.185))
                        offset *= 1 - fall
                        # 자락이 바닥에 닿기 직전에 등에서 살짝 들리고, 닿은 다음 얇게 접힌다.
                        origin.z += fall ** 3 * (0.009 - origin.z)
                        origin.z += 0.034 * math.exp(-((fall - 0.78) / 0.092) ** 2)
                    origin += offset
                posed[bone.name].translation = origin
                basis[bone.name] = base.inverted() @ posed[bone.name]
                if role == "Death" and joint == 0:
                    # 넘어지는 동안 자락을 접고 바닥에 누우면 등 아래 주름의 두께를 줄인다.
                    fold = math.sin(math.pi * fall) ** 2
                    basis[bone.name] @= Matrix.Diagonal((1, 1 - 0.24 * fold, 1 - 0.94 * fall, 1))
                continue
            if source_name is None:
                posed[bone.name] = base
                basis[bone.name] = Matrix.Identity(4)
                continue
            s_now = ws @ self.source.pose.bones[source_name].matrix
            want = rot(wt_inv) @ rot(s_now) @ self.offset[bone.name]
            # 판금 흉갑과 닫힌 투구가 전방을 향하도록 원본 리그의 상체 기울기를 보정한다.
            if role != "Death" and bone.name in ("spine_03", "neck_01", "head"):
                correction = {"spine_03": 14, "neck_01": 8, "head": 10}[bone.name]
                want = want @ Matrix.Rotation(math.radians(-correction), 3, "X").to_quaternion()
            head = base.translation
            if bone.name == "pelvis":
                moved = (ws @ self.source.pose.bones["pelvis"].head) - self.pelvis_rest_s
                head = self.pelvis_rest_t + rot(wt_inv) @ (moved * self.ratio)
            posed[bone.name] = Matrix.Translation(head) @ want.to_matrix().to_4x4()
            basis[bone.name] = base.inverted() @ posed[bone.name]
        # 대기·채집 등 접지 동작은 발바닥을 지면에 두고 달리기의 공중 구간은 유지한다.
        floor = min(sum((posed[name] @ point).z * w for name, point, w in sole) for sole in self.soles)
        if role == "Run":
            floor = min(0, floor)
        if role == "Death":
            fall = max(0, min(1, (phase / math.tau - 0.3) / 0.12))
            floor = floor * (1 - fall) - 0.046 * fall
            # 지면에 닿은 자락은 골반 보정에서 제외한다.
            cloak = self.target.data.bones["cape_01"]
            chest_delta = posed["spine_03"] @ self.target.data.bones["spine_03"].matrix_local.inverted()
            cloak_frame = rot(chest_delta @ cloak.matrix_local)
            basis["cape_01"].translation += cloak_frame.inverted() @ Vector((0, 0, floor * fall))
        pelvis = self.target.data.bones["pelvis"]
        basis["pelvis"].translation -= rot(pelvis.matrix_local).inverted() @ Vector((0, 0, floor))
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
    count = 0
    for pack, name, *skip in segments:
        if pack == "hold":
            count += name
        else:
            first, last = actions[pack][name].frame_range
            count += int(last) - int(first) + 1 - skip[0]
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
            phase = math.tau * (frame - 1) / max(1, count - 1)
            for name_, matrix in retarget.pose(role, phase).items():
                pb = target.pose.bones[name_]
                pb.matrix_basis = matrix
                pb.keyframe_insert("rotation_quaternion", frame=frame)
                if name_ == "cape_01":
                    pb.keyframe_insert("scale", frame=frame)
                if name_ in ("pelvis", "cape_01"):
                    pb.keyframe_insert("location", frame=frame)
            frame += 1
        hold = 0
    return baked, frame - 1


def selection_idle(target, combat_idle):
    """선택 단상에서 발을 지면에 고정한 채 숨을 고르는 4초짜리 반복 동작."""
    scene = bpy.context.scene
    use_action(target, combat_idle)
    scene.frame_set(1)
    bones = target.data.bones
    pose = target.pose.bones
    fingers = ("thumb", "index", "middle", "ring", "pinky")
    grip = {pb.name: pb.rotation_quaternion.copy() for pb in pose if pb.name.startswith(fingers)}
    action = bpy.data.actions.new("SelectionIdle")
    use_action(target, action)

    def rotate(axis, degrees):
        return Matrix.Rotation(math.radians(degrees), 3, axis).to_quaternion()

    def direction(name, axis):
        rest = bones[name]
        start = (rest.tail_local - rest.head_local).normalized()
        return start.rotation_difference(Vector(axis).normalized())

    def frame(axis, hint):
        normal = Vector(hint).cross(axis).normalized()
        return Matrix((axis.cross(normal), axis, normal)).transposed().to_quaternion()

    # 몸의 앞은 -Y다. 양 팔꿈치는 뒤로 보내고 팔뚝은 앞으로 내려온다.
    arms = {
        "upperarm_r": direction("upperarm_r", (-0.42, 0.145, -1)),
        "lowerarm_r": direction("lowerarm_r", (-0.206, -0.14, -1)),
        "upperarm_l": direction("upperarm_l", (0.33, 0.11, -1)),
        "lowerarm_l": direction("lowerarm_l", (0.15, -0.41, -1)),
        "hand_l": direction("hand_l", (0.05, -0.12, -1)),
    }
    # 검과 손바닥의 기준축을 분리한다. 손가락마다 장갑 두께가 달라 마디별로 굽힘을 조절한다.
    curl = {
        "thumb": (0.090, 0.098, 0.090),
        "index": (0.091, 0.305, 0.627),
        "middle": (0.292, 0.571, 0.577),
        "ring": (0.328, 0.726, 0.577),
        "pinky": (0.358, 0.773, 0.635),
    }
    for finger, weights in curl.items():
        for joint, weight in enumerate(weights, 1):
            name = f"{finger}_{joint:02d}_r"
            grip[name] = Matrix.Identity(3).to_quaternion().slerp(grip[name], weight)
    # 장비 뼈의 기본 X축이 손목에서 중지 첫 마디를 향한다. 손등부터 팔뚝에 맞추고 그 안에서 검을 기울인다.
    knuckles = Vector((-0.202, -0.094, -1)).normalized()
    local_axis = Vector((1.454, 1, 0.300)).normalized()
    hand = frame(knuckles, (-0.135, -1, 0)) @ frame(Vector((1, 0, 0)), local_axis).inverted()
    down = hand @ local_axis
    arms["hand_r"] = hand @ rot(bones["Weapon_R"].matrix_local).inverted()
    equipment = hand.inverted() @ frame(down, (1, 0, 0)) @ rotate("Y", -7)
    grip_offset = Vector((0.05126, 0.07461, -0.00636)) / 1.8

    # 골반에서 몸을 돌리고 두 발을 벌린다. 발목에서 기울기를 상쇄하고 벌어진 만큼 골반을 내린다.
    stance = {
        "pelvis": rotate("Z", -30),
        "thigh_r": rotate("Y", 4),
        "thigh_l": rotate("Y", -4),
        "foot_r": rotate("Y", -4),
        "foot_l": rotate("Y", 4),
    }
    leg = bones["foot_r"].head_local - bones["thigh_r"].head_local
    drop = (stance["thigh_r"] @ leg - leg).z
    # 단상 가운데로 중심을 옮겨 검을 포함한 실루엣의 좌우 여백을 맞춘다.
    hips = rot(bones["pelvis"].matrix_local).inverted() @ Vector((0.015, 0, -drop))

    duration = FPS * 4
    order = ordered_bones(target)
    for frame in range(duration + 1):
        phase = math.tau * frame / duration
        breath = math.sin(phase) - 0.12 * math.sin(2 * phase)
        chest = rotate("Z", -4 + 0.3 * math.cos(phase)) @ rotate("X", -2.3 - 0.85 * breath)
        turns = {
            "Abdomen": rotate("X", -0.65 - 0.35 * breath),
            "spine_03": chest,
            "neck_01": rotate("Z", -2) @ rotate("X", -1.5 - 0.45 * breath),
            "head": rotate("Z", 2 + 1.35 * math.sin(phase - 0.7)) @ rotate("X", -0.08 - 0.30 * math.sin(phase - 0.3)),
        }
        for name, turn in arms.items():
            turns[name] = rotate("X", -0.35 * math.sin(phase - 0.25)) @ turn
        for i in range(4):
            turns[f"cape_0{i + 1}"] = rotate("X", (10, 6, 3, 2)[i] + (0.35 + 0.25 * i) * math.sin(phase - 0.6 * i))
        for b in order:
            pb = pose[b.name]
            pb.matrix_basis = Matrix.Identity(4)
            if b.name == "Weapon_R":
                pb.rotation_quaternion = equipment
                pb.location = grip_offset
            elif b.name in grip:
                weight = 1.0 if b.name.endswith("_r") else 0.38
                pb.rotation_quaternion = pb.rotation_quaternion.slerp(grip[b.name], weight)
            else:
                parent = turns[b.parent.name] if b.parent else Matrix.Identity(3).to_quaternion()
                turn = turns.setdefault(b.name, parent)
                rest = rot(b.matrix_local)
                delta = stance[b.name] if b.name in stance else parent.inverted() @ turn
                pb.rotation_quaternion = rest.inverted() @ delta @ rest
                if b.name == "pelvis":
                    pb.location = hips
            pb.keyframe_insert("rotation_quaternion", frame=frame + 1)
            if b.name in ("pelvis", "cape_01", "Weapon_R"):
                pb.keyframe_insert("location", frame=frame + 1)
            if b.name == "cape_01":
                pb.keyframe_insert("scale", frame=frame + 1)
    return action, duration + 1


def check_selection_pose(target, action, body, equipment):
    """팔꿈치 방향, 오른쪽 손목의 꺾임, 손가락을 포함한 본체와 검의 교차를 확인한다."""
    use_action(target, action)
    scene = bpy.context.scene
    graph = bpy.context.evaluated_depsgraph_get()
    for frame in range(1, int(action.frame_range[1]) + 1):
        scene.frame_set(frame)
        # 골반의 회전을 제거한 옆모습에서 팔꿈치는 어깨와 손목을 잇는 선 뒤에 있어야 한다.
        bones = target.pose.bones
        pelvis = bones["pelvis"]
        to_body = rot(pelvis.matrix @ pelvis.bone.matrix_local.inverted()).inverted()
        for side in ("r", "l"):
            shoulder = bones[f"upperarm_{side}"].head
            elbow = to_body @ (bones[f"lowerarm_{side}"].head - shoulder)
            wrist = to_body @ (bones[f"hand_{side}"].head - shoulder)
            if not wrist.z < elbow.z < 0 or elbow.y <= wrist.y * (elbow.z / wrist.z):
                fail(f"SelectionIdle frame {frame}: reversed elbow on side {side}")
        # 단상에서 오른손은 팔뚝과 거의 일직선을 이룬다. 호흡 중에도 이 선을 유지한다.
        wrist = bones["hand_r"].head
        forearm = wrist - bones["lowerarm_r"].head
        hand = bones["middle_01_r"].head - wrist
        if forearm.angle(hand) > math.radians(8):
            fail(f"SelectionIdle frame {frame}: excessive right wrist bend")
        # 두 메시의 부모와 로컬 좌표계가 같아 같은 공간에서 비교할 수 있다.
        hits = BVHTree.FromObject(body, graph).overlap(BVHTree.FromObject(equipment, graph))
        if hits:
            fail(f"SelectionIdle frame {frame}: {len(hits)} body/equipment intersections")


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
    target, mesh = load_knight()
    bpy.context.scene.render.fps = FPS
    images = {}
    for kind, name in (("basecolor", "BaseColor.png"), ("normal", "Normal.png"), ("orm", "ORM.png")):
        image = bpy.data.images[name]
        if not image.packed_file or tuple(image.size) != (2048, 2048):
            fail(f"Missing packed 2K texture {name}")
        images[kind] = image.packed_file.data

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
    # 장비 뼈는 필드 동작을 구운 뒤 추가된다. 키가 없으면 FBX 내보내기 중 선택 자세가 남을 수 있다.
    weapon = target.pose.bones["Weapon_R"]
    for action in baked.values():
        use_action(target, action)
        weapon.matrix_basis = Matrix.Identity(4)
        weapon.keyframe_insert("rotation_quaternion", frame=1)
        weapon.keyframe_insert("location", frame=1)
    baked["SelectionIdle"], frames["SelectionIdle"] = selection_idle(target, baked[GRIP_ROLE])
    sword = attach_equipment(target, "Weapon_Sword")

    for retarget in retarget_of.values():
        turn = retarget.source.parent
        bpy.data.objects.remove(retarget.source)
        bpy.data.objects.remove(turn)
    for action in list(bpy.data.actions):
        if action not in baked.values():
            bpy.data.actions.remove(action)
    check_selection_pose(target, baked["SelectionIdle"], mesh, sword)
    use_action(target, baked["Idle"])
    # Unreal은 FBX에서 이름이 Armature인 아마추어 노드를 뼈로 두지 않는다. 동작의 이름은 Armature|<역할>이 된다(export_characters.py와 같음).
    target.name = "Armature"

    bpy.ops.object.select_all(action="DESELECT")
    for obj in (target, mesh, sword):
        obj.select_set(True)
    bpy.context.view_layer.objects.active = target
    path = os.path.join(OUT, f"{class_name}.fbx")
    staging = Path(path).with_suffix(".tmp.fbx")
    bpy.ops.export_scene.fbx(
        filepath=str(staging),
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
    tris = sum(len(m.data.loop_triangles) for m in (mesh, sword))
    if tris != 7006 or len(target.data.bones) != 57:
        fail(f"Unexpected knight export: {tris} triangles, {len(target.data.bones)} bones")
    for kind, data in images.items():
        dest = Path(OUT, "textures", f"{class_name}_{kind}.png")
        temporary = dest.with_suffix(".tmp")
        temporary.write_bytes(data)
        temporary.replace(dest)
    staging.replace(path)
    print(f"[export] {path}: {tris} triangles, {len(target.data.bones)} bones, "
          f"actions {sorted((role, n) for role, n in frames.items())}")
