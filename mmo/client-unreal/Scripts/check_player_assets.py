"""언리얼에서 세 직업의 머티리얼, 2K 텍스처와 애니메이션 반복 경계를 검사한다."""

import math
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from field_motions import CUTS, MOTIONS, TWO_HANDS, check_cut_arm

materials = unreal.MaterialEditingLibrary
props = unreal.MaterialProperty
space = unreal.AnimPoseSpaces.WORLD
poses = unreal.AnimPoseExtensions


def check_materials(mesh, folder, slug):
    # 기사의 검은 본체처럼 PBR 지도 세 장을 쓰고, 활과 지팡이는 절차 재질을 쓴다.
    expected = ["M_CharacterPBR", "M_CharacterPBR" if slug == "knight" else "M_Celestial"]
    for slot in mesh.get_editor_property("materials"):
        instance = slot.get_editor_property("material_interface")
        parent = instance.get_editor_property("parent")
        name = parent.get_name()
        if name not in expected or parent.get_path_name() != f"/Game/Characters/{name}.{name}":
            raise RuntimeError(f"Unexpected material on {slug}: {name}")
        expected.remove(name)
        if (parent.get_editor_property("shading_model") != unreal.MaterialShadingModel.MSM_DEFAULT_LIT
                or not parent.get_editor_property("used_with_skeletal_mesh")):
            raise RuntimeError(f"Invalid skeletal material: {name}")
        for channel in ("BASE_COLOR", "ROUGHNESS", "METALLIC", "AMBIENT_OCCLUSION", "EMISSIVE_COLOR"):
            prop = getattr(props, "MP_" + channel)
            node = materials.get_material_property_input_node(parent, prop)
            if not node:
                raise RuntimeError(f"{name}: disconnected {channel}")
            orm = {"AMBIENT_OCCLUSION": "R", "ROUGHNESS": "G", "METALLIC": "B"}
            if name == "M_CharacterPBR" and channel in orm:
                output = materials.get_material_property_input_node_output_name(parent, prop)
                if channel == "ROUGHNESS":
                    # 슬라임의 젖은 겉(Jelly)을 고르는 분기를 지난다. 플레이어는 꺼 두므로 False 쪽이 ORM이다.
                    if (str(node.get_editor_property("parameter_name")) != "Jelly"
                            or materials.get_material_instance_static_switch_parameter_value(instance, "Jelly")):
                        raise RuntimeError(f"{slug}: incorrect roughness switch")
                    names = list(map(str, materials.get_material_expression_input_names(node)))
                    branch = names.index("False")
                    switch, node = node, materials.get_inputs_for_material_expression(parent, node)[branch]
                    output = materials.get_input_node_output_name_for_material_expression(switch, node)
                if str(node.get_editor_property("parameter_name")) != "ORM" or str(output) != orm[channel]:
                    raise RuntimeError(f"{slug}: incorrect ORM binding on {channel}")
        if name == "M_Celestial":
            style = materials.get_material_instance_scalar_parameter_value(instance, "Engraving")
            if style != {"mage": 1., "archer": 2.}[slug]:
                raise RuntimeError(f"{slug}: incorrect weapon engraving")
            for channel, output in (("ROUGHNESS", "MicroRoughness"), ("METALLIC", "MetalAmount"),
                                    ("AMBIENT_OCCLUSION", "Occluded"), ("EMISSIVE_COLOR", "Radiance"),
                                    ("NORMAL", "Relief")):
                prop = getattr(props, "MP_" + channel)
                if str(materials.get_material_property_input_node_output_name(parent, prop)) != output:
                    raise RuntimeError(f"Incorrect weapon material output: {channel}")
            continue
        eyes = materials.get_material_instance_static_switch_parameter_value(instance, "Eyelids")
        overrides = instance.get_editor_property("base_property_overrides")
        motion = overrides.get_editor_property("override_b_has_pixel_animation") and overrides.get_editor_property("has_pixel_animation")
        if eyes != (slug in ("mage", "archer")) or eyes != motion:
            raise RuntimeError(f"{slug}: incorrect portrait switch")
        normal = materials.get_material_property_input_node(parent, props.MP_NORMAL)
        if not normal or str(normal.get_editor_property("parameter_name")) != "Normal":
            raise RuntimeError(f"{slug}: missing normal map input")
        weapon = instance.get_name().endswith("_Weapon")
        if materials.get_material_instance_scalar_parameter_value(instance, "Gleam") != (1. if weapon else 0.):
            raise RuntimeError(f"{slug}: incorrect weapon gleam")
        for param in ("BaseColor", "Normal", "ORM"):
            texture = materials.get_material_instance_texture_parameter_value(instance, param)
            key = ("Weapon_Sword" if weapon else slug) + "_" + param.lower()
            if not texture or texture.get_path_name() != f"{folder}/Textures/{key}.{key}":
                raise RuntimeError(f"{slug}: incorrect texture for {param}")
            size = (texture.blueprint_get_size_x(), texture.blueprint_get_size_y())
            srgb = texture.get_editor_property("srgb")
            flip = texture.get_editor_property("flip_green_channel")
            compression = texture.get_editor_property("compression_settings")
            if size != ((1024, 1024) if weapon else (2048, 2048)) or srgb != (param == "BaseColor") or flip != (param == "Normal"):
                raise RuntimeError(f"{key}: invalid texture settings")
            if (compression == unreal.TextureCompressionSettings.TC_NORMALMAP) != (param == "Normal"):
                raise RuntimeError(f"{key}: unexpected compression {compression}")
            if param != "Normal" and compression != unreal.TextureCompressionSettings.TC_BC7:
                raise RuntimeError(f"{key}: expected BC7")
            if param != "Normal" and texture.get_editor_property("compression_quality") != unreal.TextureCompressionQuality.TCQ_HIGHEST:
                raise RuntimeError(f"{key}: expected the highest quality (ASTC 4x4)")
            if param == "ORM":
                normals = materials.get_material_instance_texture_parameter_value(instance, "Normal")
                if (texture.get_editor_property("composite_texture") != normals
                        or texture.get_editor_property("composite_texture_mode") != unreal.CompositeTextureMode.CTM_NORMAL_ROUGHNESS_TO_GREEN
                        or not 0.0 < texture.get_editor_property("composite_power") <= 1.0):
                    raise RuntimeError(f"{key}: missing normal variance on green roughness")
            unreal.log(f"PBR_CHECK {key} {size} sRGB={srgb} flip={flip} {compression}")
    if expected:
        raise RuntimeError(f"{slug}: missing materials {expected}")


def track_rotation(rotation, previous, peak, bone, sample):
    values = (rotation.x, rotation.y, rotation.z, rotation.w)
    magnitude = math.hypot(*values)
    if not math.isfinite(magnitude) or abs(magnitude - 1.0) > 0.001:
        raise RuntimeError(f"Invalid rotation of {bone} at sample {sample}")
    unit = tuple(v / magnitude for v in values)
    if sample:
        # q와 -q는 같은 자세다. 부호가 바뀐 키는 반 바퀴 회전으로 세지 않는다.
        dot = sum(a * b for a, b in zip(previous[bone], unit))
        degrees = math.degrees(2 * math.acos(min(1.0, abs(dot))))
        if degrees > peak[0]:
            peak = (degrees, bone, sample)
    previous[bone] = unit
    return peak


def check_knight_compression(seq, scale, clip):
    # 120Hz 키 사이의 자세까지 압축 전후로 비교한다. 공격할 때는 오른발 앞꿈치만 계속 고정된다.
    raw = unreal.AnimPoseEvaluationOptions()
    compressed = unreal.AnimPoseEvaluationOptions()
    compressed.set_editor_property("evaluation_type", unreal.AnimDataEvalType.COMPRESSED)
    duration = seq.get_play_length()
    samples = round(duration * 240)
    if clip == "Attack" and unreal.AnimationLibrary.get_num_keys(seq) < round(duration * 120) + 1:
        raise RuntimeError("Knight Attack: missing subframe keys")
    planted = {
        "Idle": ("foot_l", "foot_r", "ball_l", "ball_r"),
        "Attack": ("ball_r",),
        "Run": (),
    }[clip]
    # 대기는 골반을 세워 두고 숨만 쉬므로 어깨의 오르내림을 본다.
    riser, min_lift = {"Idle": ("upperarm_l", 1.5), "Run": ("pelvis", 90), "Attack": ("pelvis", 45)}[clip]
    peak = (0.0, "", 0)
    drift = 0.0
    heights = []
    for i in range(samples + 1):
        time = duration * i / samples
        source = poses.get_anim_pose_at_time(seq, time, raw)
        field = poses.get_anim_pose_at_time(seq, time, compressed)
        points = {}
        for bone in poses.get_bone_names(source):
            expected = poses.get_bone_pose(source, bone, space).translation
            actual = poses.get_bone_pose(field, bone, space).translation
            distance = (actual - expected).length() * scale
            if not math.isfinite(distance):
                raise RuntimeError(f"Invalid compressed pose at {i}, {bone}")
            # 거의 멈춘 마디의 회전은 압축이 고정해, 1cm쯤 흔들리는 대기의 망토 끝이 1mm쯤 어긋난다. 떨리지는 않는다.
            if not (clip == "Idle" and str(bone).lower().startswith("cape") and distance <= 1.5):
                peak = max(peak, (distance, str(bone), i))
            points[str(bone).lower()] = actual
        if clip == "Attack":
            # 오른손으로만 베는 기본 공격은 압축한 키와 그 사이에서도 오른팔을 뻗어야 한다.
            shoulder, elbow, wrist = (points[bone] for bone in ("upperarm_r", "lowerarm_r", "hand_r"))
            reach = (shoulder - wrist).length() / ((shoulder - elbow).length() + (elbow - wrist).length())
            # 오른쪽 앞꿈치를 축으로 왼발을 내디딘다. 접지 구간(1~2, 12.5~21, 28~31프레임)마다 왼발의 기준점을 갱신한다.
            if i in (0, 92, 216):
                landing = points
            if i <= 8 or 92 <= i <= 160 or i >= 216:
                for bone in ("foot_l", "ball_l"):
                    drift = max(drift, (points[bone] - landing[bone]).length() * scale)
            check_cut_arm(1 + 30 * time, (wrist - points["hand_l"]).length() * scale / 1000, reach)
        if i == 0:
            start = points
        for bone in planted:
            drift = max(drift, (points[bone] - start[bone]).length() * scale)
        heights.append(points[riser].z * scale)
    lift = max(heights) - min(heights)
    # 달리기에서 양발은 움직이므로 원점 고정 대신 각 시각의 원본과 비교한다.
    report = (f"{seq.get_name()} {samples + 1} samples, peak {peak[0]:.3f} mm {peak[1]} at {peak[2]}, "
              f"{riser} {lift:.3f} mm")
    if planted:
        report += f", planted foot drift {drift:.3f} mm"
    if peak[0] > 0.5 or drift > (1 if clip == "Attack" else 0.5) or lift < min_lift:
        raise RuntimeError(f"Compressed {clip} lost motion or contact: {report}")
    unreal.log(f"COMPRESSION_CHECK {report}")


# 직업 스킬(art/models의 knight_tripo, archer_tripo, mage_tripo의 skills.py)의 디딤: 내딛는 발, 떼기 직전·디딘 뒤·거두기 직전·돌아온 뒤의 프레임(1부터), 디딘 거리(mm).
# 기사의 반대쪽 발은 앞꿈치를 축으로 돈다. 그 발도 옮겨 디디거나(회오리) 미끄러지면(절단) 뒤에 멈춰 있는 프레임을 적는다. 강타와 수호는 제자리에 선 채라 아래의 planted에서 두 발을 본다. 궁수는 앞꿈치 뼈가 없고 발목까지 고정한다. Star는 쏜 뒤 뒤꿈치를 들므로 그전까지 잰다.
# 마법사도 발목까지 고정하고, 프레임은 50fps로 센다.
STEPS = {
    "Skill": ("r", "l", 3, 8, 15.5, 23, 800),
    "Whirl": ("l", "r", 7, 23.5, 26.5, 34.5, 1000, (1, 4.5), (10, 29.5), (34.5, 36)),
    "Hamstring": ("l", "r", 3.5, 12.5, 17, 24.5, 1150, (1, 5.5), (13, 18), (24.5, 29)),
    "Fury": ("r", "l", 7, 14, 33, 40.5, 110),
    "Snare": ("l", "r", 1, 12, 25, 35, 330),
    "Rain": ("l", "r", 1, 7, 24, 32, 180),
    "Silence": ("l", "r", 1, 9, 28, 38, 230),
    "Star": ("l", "r", 1, 10, 16, 40, 540),
    # 마법사의 기본 공격. 내리꽂는 동안 오른발은 뒤꿈치를 들어 발목이 움직이므로 발바닥을 붙인 두 구간만 본다. 기사의 기본 공격은 따로 잰다.
    "Attack": ("r", "l", 11, 20, 38, 54, 240, (1, 13), (50, 61)),
    "Bolt": ("r", "l", 17, 27, 43, 57, 330),
    "Meteor": ("r", "l", 60, 74, 92, 108, 330),
    "Heal": ("r", "l", 1, 17, 70, 86, 120),
    "Pyro": ("r", "l", 88, 100, 118, 135, 350),
    "Spirit": ("l", "r", 1, 24, 66, 92, 250),
}


def check_step(seq, scale, slug, clip):
    pivot, step, leave, land, lift, home, reach, *rests = STEPS[clip]
    joint = "ball" if slug == "knight" else "foot"
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property("evaluation_type", unreal.AnimDataEvalType.COMPRESSED)
    duration = seq.get_play_length()
    samples = round(duration * (100 if slug == "mage" else 60))
    drift = far = 0.0
    contacts = {}
    for i in range(samples + 1):
        pose = poses.get_anim_pose_at_time(seq, duration * i / samples, options)
        names = {str(bone).lower(): bone for bone in poses.get_bone_names(pose)}
        frame = 1 + i / 2
        phase = 0 if frame <= leave or frame >= home else 1 if land <= frame <= lift else None
        rest = next((k for k, (first, last) in enumerate(rests) if first <= frame <= last), None) if rests else 0
        for key, bone in ((("pivot", rest), f"{joint}_{pivot}"), (("step", phase), f"foot_{step}")):
            if key[1] is None:
                continue
            point = poses.get_bone_pose(pose, names[bone], space).translation
            contacts.setdefault(key, point)
            drift = max(drift, (point - contacts[key]).length() * scale)
    far = (contacts["step", 1] - contacts["step", 0]).length() * scale
    unreal.log(f"STEP_CHECK {slug} {clip} step {far:.1f} mm, drift {drift:.2f} mm")
    if far < reach or drift > 3:
        raise RuntimeError(f"{slug}: {clip} short step or sliding foot {far:.1f}, {drift:.2f} mm")


def check_motion(mesh, folder, slug):
    clips = ["SelectionIdle", "Idle", "Walk", "Run", "Attack", "Skill", "Hit", "Gather", "Death"]
    if slug != "knight":
        clips.append("Cast")
    if slug == "knight":
        clips.extend(["Bash", "Whirl", "Hamstring", "Aegis", "Fury"])
    if slug == "archer":
        clips.extend(["Snare", "Hawk", "Rain", "Silence", "Star"])
    if slug == "mage":
        clips.extend(["Bolt", "Meteor", "Heal", "Frost", "Pyro", "Spirit"])
    clips.extend(MOTIONS[slug])
    options = unreal.AnimPoseEvaluationOptions()
    scale = 18.0  # 표현 표의 Scale(1.8). 궁수는 머리를 줄여 메시의 높이가 1.8 m가 아니다.
    feet = ("foot_l", "foot_r")
    tracked = ("pelvis", "head", "hand_l", "hand_r", *feet)
    for clip in clips:
        seq = unreal.load_asset(f"{folder}/{slug}_Anim_Armature_{clip}")
        if not isinstance(seq, unreal.AnimSequence) or seq.get_editor_property("skeleton") != mesh.get_editor_property("skeleton"):
            raise RuntimeError(f"{slug}: missing or incompatible animation {clip}")
        # 원본의 프레임 간격에 맞춰 검사하고 마지막 자세는 재생 종료 시점에서 읽는다.
        duration = seq.get_play_length()
        rate = 50 if slug == "mage" else 30
        sweep = (slug, clip) == ("knight", "Attack")
        shot = (slug, clip) == ("archer", "Attack")
        volley = (slug, clip) == ("archer", "Skill")
        if slug == "knight" and clip in ("Idle", "Run", "Attack", "Skill"):
            rate = 60
        frames = round(duration * rate)
        bolt = (slug, clip) == ("mage", "Bolt")
        palm = (slug, clip) == ("mage", "Skill")
        if palm and frames != 60:
            raise RuntimeError("mage: expected a 1.2 second left-hand attack")
        if bolt and frames != 60:
            raise RuntimeError("mage: expected a 1.2 second bolt cast")
        if sweep and frames != 60:
            raise RuntimeError("knight: expected one second for the basic attack")
        if (shot or volley) and frames != 30:
            raise RuntimeError(f"archer: expected one second for {clip}")
        if frames <= 0:
            raise RuntimeError(f"{slug}: empty clip {clip}")
        if slug == "knight" and clip in ("Idle", "Run", "Attack"):
            check_knight_compression(seq, scale, clip)
        if (slug == "archer" and clip in ("Snare", "Rain", "Silence", "Star")) or (slug == "knight" and clip in STEPS and clip != "Attack") or (slug == "mage" and clip in STEPS and clip != "Skill"):
            check_step(seq, scale, slug, clip)
        first = None
        recovery = []
        movement = 0.0
        # 지지발과 의도적으로 드는 발을 구분한다. 드는 발도 착지한 뒤에는 같은 허용치를 쓴다.
        sword = slug == "knight" and clip in ("Attack", "Skill", "Bash", "Aegis", *CUTS)
        planted = ((slug == "knight" and clip in ("Idle", "Hit", "Bash", "Aegis"))
                   or (slug == "archer" and clip in ("Idle", "Hawk"))
                   or (slug == "mage" and clip in ("SelectionIdle", "Idle", "Skill")))
        peak_drop = 0.0
        frost = (slug, clip) == ("mage", "Frost")
        rear_contact = None
        rear_lifts = [0.0, 0.0]
        max_wrist_gap = 0.0
        max_drift = 0.0
        torso_angles = []
        side_angles = []
        previous_rotations = {}
        previous_local = {}
        peak = (0.0, "", 0)
        local_peak = (0.0, "", 0)
        for i in range(frames + 1):
            pose = poses.get_anim_pose_at_time(seq, duration * (i / frames), options)
            if i == 0:
                required = set(tracked)
                required.update(("abdomen", "spine_03", "neck_01", "upperarm_l", "upperarm_r",
                                 "lowerarm_l", "lowerarm_r", "calf_l", "calf_r", "thigh_l", "thigh_r"))
                if slug == "knight":
                    required.update(("ball_l", "ball_r"))
                if palm:
                    required.add("middle_l")
                names = {str(bone).lower(): bone for bone in poses.get_bone_names(pose)}
                missing = required - names.keys()
                if missing:
                    raise RuntimeError(f"{slug}: {clip} missing joints {sorted(missing)}")
            # 손가락과 장비를 포함한 모든 본을 읽는다. 회전이 가장 빠른 곳은 육안 검토를 위해 기록한다.
            points = {}
            for bone, key in names.items():
                transform = poses.get_bone_pose(pose, key, space)
                point = transform.translation
                if not all(math.isfinite(v) for v in (point.x, point.y, point.z)):
                    raise RuntimeError(f"{slug}: {clip} invalid transform {bone} at sample {i}")
                # 위팔과 아래팔이 반대로 돌면 메시 기준 회전만으로는 팔꿈치가 꺾인 정도를 놓친다.
                local = poses.get_bone_pose(pose, key, unreal.AnimPoseSpaces.LOCAL)
                peak = track_rotation(transform.rotation, previous_rotations, peak, bone, i)
                local_peak = track_rotation(local.rotation, previous_local, local_peak, bone, i)
                points[bone] = point
            axis = (points["upperarm_l"] + points["upperarm_r"]) * 0.5 - points["pelvis"]
            # 세 직업 모두 메시의 +Y가 앞이다. 옆으로 기운 각도가 전경각을 대신하지 않게 한다.
            torso_angles.append(math.degrees(math.atan2(axis.y, axis.z)))
            side_angles.append(math.degrees(math.atan2(axis.x, axis.z)))
            joints = {bone: points[bone] for bone in tracked}
            if first is None:
                first = joints
            # 왼손을 머리 위까지 올린 뒤 0.4초에는 손목을 내려 앞으로 쏜다.
            if palm and i in (14, 20):
                reach = (joints["hand_l"].z - joints["head"].z) * scale
                if (i == 14 and reach < 150) or (i == 20 and reach > 0):
                    raise RuntimeError(f"mage: invalid left-hand attack at sample {i}: {reach:.2f} mm")
                unreal.log(f"PALM_CHECK mage {i} relative wrist height {reach:.2f} mm")
            # 0.56초에 마력탄은 지팡이를 앞으로 내지르고, 냉기는 몸을 낮추며 지팡이를 내리찍는다.
            if (bolt or frost) and i == 21:
                wound = joints
            if bolt and i == 28:
                reach = (joints["hand_r"].y - wound["hand_r"].y) * scale
                unreal.log(f"BOLT_CHECK mage thrust {reach:.2f} mm")
                if reach < 450:
                    raise RuntimeError(f"mage: weak bolt thrust {reach:.2f} mm")
            if frost and i == 28:
                fall = {bone: (wound[bone].z - joints[bone].z) * scale for bone in ("hand_r", "pelvis")}
                unreal.log(f"FROST_CHECK mage hand {fall['hand_r']:.2f} mm, pelvis {fall['pelvis']:.2f} mm")
                if fall["hand_r"] < 450 or fall["pelvis"] < 200:
                    raise RuntimeError(f"mage: weak frost slam {fall}")
            if sword:
                # 기본 공격의 좌우 손목 간격은 위의 압축 자세 검사에서 구간별로 확인한다.
                start, end = TWO_HANDS.get(clip, (1, math.inf))
                if start <= 1 + 30 * duration * i / frames <= end:
                    max_wrist_gap = max(max_wrist_gap, (joints["hand_l"] - joints["hand_r"]).length() * scale)
                hips = poses.get_bone_pose(pose, "thigh_l", space).translation - poses.get_bone_pose(
                    pose, "thigh_r", space).translation
                if i == 0:
                    initial_hips = hips
                if (clip != "Attack" and max_wrist_gap > 300) or hips.x * initial_hips.x + hips.y * initial_hips.y <= 0:
                    raise RuntimeError(f"knight: {clip} frame {i} invalid sword stance")
            distances = {bone: (joints[bone] - first[bone]).length() * scale for bone in tracked}
            if not all(math.isfinite(distance) for distance in distances.values()):
                raise RuntimeError(f"{slug}: invalid pose {clip} frame {i}")
            delta = max(distances.values())
            movement = max(movement, delta)
            if planted:
                max_drift = max(max_drift, *(distances[bone] for bone in feet))
            if sweep:
                # 기본 공격은 한 번만 재생한다. 마지막 두 프레임는 대기로 섞이는 동안 검이 다시 튀면 안 된다.
                if i >= frames - 2:
                    recovery.append(joints)
                # 무릎을 들어 왼발로 내딛고 골반을 내린다.
                if i == 0:
                    pivot = points["ball_r"]
                max_drift = max(max_drift, (points["ball_r"] - pivot).length() * scale)
                if i == 11 and (joints["foot_l"].z - first["foot_l"].z) * scale < 115:
                    raise RuntimeError("knight: missing forward step")
                if i == 31 and distances["foot_l"] < 800:
                    raise RuntimeError("knight: short left step")
                peak_drop = max(peak_drop, (first["pelvis"].z - joints["pelvis"].z) * scale)
                if i == 15:
                    loaded = joints["pelvis"]
                if i == 31:
                    transfer = (loaded - joints["pelvis"]).length() * scale
            if shot or volley:
                # 궁수는 오른발을 뺀다. 두 착지 위치를 독립적으로 검사한다.
                fixed, rear = "foot_l", "foot_r"
                if shot:
                    start, land, leave, end = 1, 8, 21, 26
                    low, high = 385, 415
                else:
                    start, land, leave, end = 6, 11, 21, 26
                    low, high = 285, 312
                max_drift = max(max_drift, distances[fixed])
                if i <= start or i >= end:
                    max_drift = max(max_drift, distances[rear])
                elif land <= i <= leave:
                    if rear_contact is None:
                        rear_contact = joints[rear]
                        if not low <= distances[rear] <= high:
                            raise RuntimeError(f"{slug}: incorrect rear step length")
                    max_drift = max(max_drift, (joints[rear] - rear_contact).length() * scale)
                else:
                    k = 0 if i < land else 1
                    rear_lifts[k] = max(rear_lifts[k], (joints[rear].z - first[rear].z) * scale)
                peak_drop = max(peak_drop, (first["pelvis"].z - joints["pelvis"].z) * scale)
        low_angle, high_angle = min(torso_angles), max(torso_angles)
        unreal.log(f"BODY_CHECK {slug} {clip} {len(names)} bones, lean {low_angle:.2f}..{high_angle:.2f} deg, "
                   f"lateral {min(side_angles):.2f}..{max(side_angles):.2f} deg, "
                   f"peak {peak[1]} {peak[0]:.2f} deg at {peak[2]}, "
                   f"local {local_peak[1]} {local_peak[0]:.2f} deg at {local_peak[2]}")
        if clip == "Run" and low_angle < 12:
            raise RuntimeError(f"{slug}: import lost running lean")
        if clip in ("Run", "Attack", "Skill", "Bolt", "Meteor", "Heal", "Frost", "Pyro", "Spirit"):
            for mode, (degrees, bone, sample) in (("component", peak), ("local", local_peak)):
                if degrees > 90:
                    raise RuntimeError(f"{slug}: {clip} sudden {mode} rotation of {bone} at sample {sample}")
        if sword:
            unreal.log(f"GRIP_CHECK knight {clip} max wrist separation {max_wrist_gap:.2f} mm")
        if sweep:
            unreal.log(f"SWEEP_CHECK knight transfer {transfer:.2f} mm, drop {peak_drop:.2f} mm")
            if not (330 <= transfer <= 450 and 240 <= peak_drop <= 320):
                raise RuntimeError(f"knight: expected forward weight transfer during the descending cut {transfer:.2f}, {peak_drop:.2f} mm")
        if shot:
            unreal.log(f"DRAW_CHECK archer lift {rear_lifts} mm, drop {peak_drop:.2f} mm")
            if not (60 <= min(rear_lifts) <= max(rear_lifts) <= 90 and 145 <= peak_drop <= 195):
                raise RuntimeError("archer: missing rear step or weight transfer on draw")
        if volley:
            unreal.log(f"VOLLEY_CHECK archer lift {rear_lifts} mm, drop {peak_drop:.2f} mm")
            if not (60 <= min(rear_lifts) <= max(rear_lifts) <= 100 and peak_drop >= 40):
                raise RuntimeError("archer: missing weight transfer or recovery step")
        if planted or sweep or shot or volley:
            if max_drift > 3.0:
                raise RuntimeError(f"{slug}: {clip} planted foot drift {max_drift:.3f} mm")
            unreal.log(f"FOOT_CHECK {slug} {clip} max drift {max_drift:.3f} mm")
        if sweep:
            # 낮은 준비 자세로 돌아온다. 마지막 구간의 변위와 정지를 검사한다.
            delta = max((joints[b] - recovery[-2][b]).length() * scale for b in tracked)
            drift = max((joints[b] - row[b]).length() * scale for b in tracked for row in recovery)
            guard = (first["hand_r"].z - first["pelvis"].z) * scale
            lowered = (first["hand_r"].z - joints["hand_r"].z) * scale
            if drift > 10 or not -50 <= guard <= 110 or abs(lowered) > 25:
                raise RuntimeError(f"knight: invalid guard or recovery {guard:.2f}, {lowered:.2f}, {drift:.2f} mm")
            unreal.log(f"GUARD_CHECK knight height {guard:.2f}, lowered {lowered:.2f}, recovery {drift:.2f} mm")
        if movement < 0.5 or (clip != "Death" and delta > 3.0):
            raise RuntimeError(f"{slug}: {clip} movement {movement:.3f}, end displacement {delta:.3f} mm")
        unreal.log(f"MOTION_CHECK {slug} {clip} {frames + 1} samples, end displacement {delta:.3f} mm")


# 커맨드렛에서도 사용할 수 있는 기본 객체로 장비와 UV 경계까지 포함해 센다.
reduction = unreal.get_default_object(unreal.SkeletalMeshEditorSubsystem)
for hero in ("Knight", "Archer", "Mage"):
    directory = f"/Game/Characters/{hero}"
    body = unreal.load_asset(f"{directory}/{hero.lower()}")
    if not body or reduction.get_lod_count(body) != 3:
        raise RuntimeError(f"{hero}: expected a skeletal mesh with 3 LODs")
    vertices = reduction.get_num_verts(body, 0)
    if not 0 < vertices <= 10000:
        raise RuntimeError(f"{hero}: invalid vertex count {vertices} including equipment")
    unreal.log(f"MESH_CHECK {hero} LOD0 {vertices} vertices")
    check_materials(body, directory, hero.lower())
    check_motion(body, directory, hero.lower())
unreal.log("PBR_CHECK all player assets passed")
