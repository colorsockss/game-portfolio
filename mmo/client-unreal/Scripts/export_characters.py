# 직업별 게임 원본에서 스킨과 동작을 함께 꺼낸다. Blender 배치 모드에서 -- Knight, -- Mage 또는 -- Archer를 지정한다.
import math
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree


sys.path.insert(0, str(Path(__file__).resolve().parent))
from field_motions import CUTS, MOTIONS, SHOTS, TWO_HANDS, check_cut_arm, check_diagonal_cut, check_gauntlet_stretch


# 기사 스킬에서 칼날이 진행 방향을 봐야 하는 프레임. 한 손 동작은 기본 공격과 같은 장착점을 쓴다.
SKILL_CUTS = {"Skill": (8, 11), "Bash": (8, 10), "Whirl": (8, 19), "Hamstring": (8, 11)}
# 벤 자세나 막는 자세로 멈춰 있는 프레임
HOLDS = {"Skill": (12.5, 15), "Bash": (14, 15.5), "Aegis": (14, 32), "Fury": (16, 31)}
# 칼을 들 때 자루를 손바닥과 직각으로 고쳐 쥐는 동작
REGRIPS = {"Attack", "Skill", "Bash", "Aegis", "Whirl", "Hamstring", "Fury"}
# 죽음에서 무기를 놓치는 프레임과, 놓친 무기가 바닥에 멈춰 있는 첫 프레임
LET_GO, LAID = {"Knight": 9, "Mage": 8.25, "Archer": 5.5}, {"Knight": 22, "Mage": 42, "Archer": 25}
FISTS = ("hand_", "thumb_", "index_", "middle_", "ring_", "pinky_")
# 마법사의 스킬에서 지팡이를 감아쥐거나 밀어 쥐는 손이다. 이 손만 지팡이에 닿을 수 있다.
STAFF_HANDS = {"Bolt": "lr", "Frost": "lr", "Meteor": "r", "Heal": "r", "Pyro": "r", "Spirit": "r"}


def check_sword_entry(entries):
    """대기·달리기에서 기본 공격으로 섞을 때 칼끝이 위로 솟는지 검사한다."""
    # 양 끝의 검 방향만 보간하면 팔꿈치와 손목 회전이 더해질 때 생기는 뒤집힘을 놓친다.
    # 무기 본의 로컬 Y가 검끝 방향이다. 각 본을 짧은 방향으로 섞고 검부터 부모 순으로 합성한다.
    attack = entries["Attack"]
    for source in ("Idle", "Run"):
        peak = -1.0
        for start in entries[source]:
            for step, target in enumerate(attack):
                t = step / (len(attack) - 1)
                axis = Vector((0, 1, 0))
                for a, b in zip(start, target):
                    q = a * (1 - t) + b * (t if a.dot(b) >= 0 else -t)
                    axis = q.normalized() @ axis
                if not math.isfinite(axis.z) or axis.z > .35 * t:
                    raise RuntimeError(f"Knight {source} to Attack: blade flips up at {t:.3f}")
                peak = max(peak, axis.z)
        print(f"[export] Knight {source} to Attack: peak vertical blade component {peak:.3f}")


def check_guard(tips):
    """대기의 검끝에서 멀리 떨어진 자세로 시작하거나 끝나면, 0.1초 동안 섞일 때 검이 베는 것보다 빠르게 튄다."""
    home = tips["Idle"][0]
    for action, (first, last) in tips.items():
        # 연무장에서만 쓰는 연속 검격은 두 손 자세로 시작하고, 쓰러지면 돌아오지 않는다.
        if action in MOTIONS["knight"] or action in ("Run", "Walk", "SelectionIdle"):
            continue
        gap = max((tip - home).length for tip in ((first,) if action == "Death" else (first, last)))
        if not math.isfinite(gap) or gap > .5:
            raise RuntimeError(f"Knight {action}: sword starts or ends {gap:.2f} m away from Idle")


def check_blade(action, samples, first, last, parts):
    """타격 순간 검끝이 칼날 대신 검의 넓은 면으로 상대를 미는지 검사한다."""
    dense = np.asarray(samples)
    points = dense[::parts]
    window = slice(first - 1, last)
    if len(points) <= last:
        raise RuntimeError(f"Knight {action}: incomplete swing")
    if action == "Attack":
        check_diagonal_cut(dense[:, 3], parts)
        # 키 사이에 손목이 뒤집히면 정수 프레임에서 검사한 검끝 궤적만으로는 잡히지 않는다.
        for stride in (1, 2, 4):
            start = (first - 1) * parts // stride
            stop = (last - 1) * parts // stride + 1
            check_edge(action, dense[::stride], slice(start, stop))
    tip = points[:, 3]
    if action in SKILL_CUTS and np.max(np.linalg.norm(np.diff(tip, axis=0), axis=1)) >= 1.52:
        raise RuntimeError(f"Knight {action}: the wake would break where the tip jumps")
    # 검을 들어 올릴 때가 벨 때보다 빠르면 칼이 튀어 오르는 것처럼 보인다.
    speed = np.linalg.norm(np.diff(dense[:, 3], axis=0), axis=1) * parts
    lift, cut = speed[:(first - 3) * parts].max(), speed[(first - 2) * parts:(last + 1) * parts].max()
    if action not in CUTS and not lift < 1.1 * cut:
        raise RuntimeError(f"Knight {action}: sword rises at {lift:.2f} m per frame but cuts at {cut:.2f}")
    # 스킬은 0.28초(9.4프레임)에 맞는다. 설명에 맞는 궤적인지 앞뒤의 검끝으로 잰다. 앞은 -Y, 왼쪽은 +X다.
    if action == "Skill" and not (tip[5, 2] > 1.95 and tip[5, 0] < -.5 and tip[9, 1] < -1.4 and tip[12, 2] < .75 and tip[12, 0] > .6):
        raise RuntimeError("Knight Skill: expected a full cut from the right shoulder to the lower left")
    if action == "Bash" and not (tip[5, 2] > 2.1 and tip[9, 1] < -1.4 and tip[11, 2] < .65
                                 and np.all(np.diff(tip[7:11, 2]) < 0) and np.ptp(tip[6:19, 0]) < .3):
        raise RuntimeError("Knight Bash: expected a straight overhead smash")
    if action == "Hamstring" and not (tip[window, 2].max() < .75 and tip[7, 0] - tip[11, 0] > 1.8):
        raise RuntimeError("Knight Hamstring: expected a wide cut at leg height from his left to his right")
    check_edge(action, points, window)


def check_edge(action, points, window):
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


def check_arm_path(pose, scale, previous, label):
    chest = pose["spine_03"]
    to_chest = chest.bone.matrix_local.to_quaternion() @ chest.matrix.to_quaternion().inverted()
    center = (pose["upperarm_l"].head + pose["upperarm_r"].head) * .5
    arms = []
    for side in ("l", "r"):
        arm = [pose[name + "_" + side] for name in ("clavicle", "upperarm", "lowerarm", "hand")]
        arms.append([to_chest @ ((b.head - center) * scale) for b in arm[-2:]])
        for b in arm:
            # 초당 240번 샘플링한다. 끝점이 움직이지 않아도 팔뚝이 축을 따라 돌 수 있다.
            q = b.matrix_basis.to_quaternion()
            angle = 2 * math.acos(min(1, abs(q.dot(previous.get(b.name, q)))))
            if angle > math.radians(15):
                raise RuntimeError(f"{label}: abrupt arm rotation at {b.name}")
            previous[b.name] = q
    # 두 팔뚝이 카메라에서 겹쳐도 실제로는 앞뒤로 떨어져 있어야 한다.
    left, right = arms
    if min((left[0].lerp(left[1], i / 8) - right[0].lerp(right[1], j / 8)).length
           for i in range(9) for j in range(9)) < .12:
        raise RuntimeError(f"{label}: crossed forearms")


def grip_center(pose, side, scale):
    # 태양검 양손 파지에서 손목 기준으로 잰 장갑 안쪽 중심이다.
    hand = pose["hand_" + side]
    rotation = hand.matrix.to_quaternion() @ hand.bone.matrix_local.to_quaternion().inverted()
    return hand.head * scale + rotation @ Vector((-.0039, -.0627, -.1134) if side == "r" else (-.0061, -.0097, -.1031))


def check_palm(pose, side, label):
    """팔꿈치가 굽는 면에서 집게손가락 쪽이 돌아간 각도를 잰다. 0도에서 엄지가 위를 보고, 90도를 넘으면 손의 안팎이 뒤집힌 것이다."""
    wrist, elbow = pose["hand_" + side].head, pose["lowerarm_" + side].head
    forearm = (wrist - elbow).normalized()
    index, pinky = ((pose.get(finger + "_" + side) or pose[finger + "_01_" + side]).head for finger in ("index", "pinky"))
    upper, across = (v - forearm * v.dot(forearm) for v in (pose["upperarm_" + side].head - elbow, index - pinky))
    turn = math.degrees(upper.angle(across))
    if not math.isfinite(turn) or turn > 90:
        raise RuntimeError(f"{label}: hand {side} is turned inside out by {turn:.0f} deg")


def check_cock(action, wrists, hit):
    """칼을 들 때 손목을 젖혀 칼을 뒤로 넘기는지 본다. 칼이 팔뚝과 한 줄이면 팔에 붙은 막대처럼 보인다.
    wrists: 1/4프레임마다의 (아래팔과 칼이 이루는 각도, 손목이 엄지 쪽으로 꺾인 각도, 팔꿈치가 굽은 각도)."""
    lay, side, _ = max(wrists[4:(hit - 2) * 4])
    print(f"[export] Knight {action}: sword laid back {lay:.0f} deg from the forearm, wrist {side:.0f} deg")
    if not (lay > 50 and side > -25):
        raise RuntimeError(f"Knight {action}: the wrist does not cock on the raise ({lay:.0f} deg from the forearm, wrist {side:.0f} deg)")


def check_elbow(action, wrists, first, last):
    """칼을 들 때 팔꿈치가 굽고 벨 때 펴지는지 본다. 손목만 맞추면 뻗은 팔로 들어 올려 접은 팔로 벤다. wrists는 check_cock과 같다."""
    raised = max(flex for *_, flex in wrists[4:(first - 2) * 4])
    after = max(flex for *_, flex in wrists[(last - 1) * 4:(last + 5) * 4])
    print(f"[export] Knight {action}: elbow {raised:.0f} deg on the raise, {after:.0f} deg after the hit")
    if not (raised > 50 and after < 80):
        raise RuntimeError(f"Knight {action}: the arm must bend on the raise and extend into the cut ({raised:.0f} -> {after:.0f} deg)")


def check_steady(action, tips):
    """멈춰 있는 동안 검끝이 프레임마다 떨지 않는지 본다."""
    shake = np.linalg.norm(np.diff(tips, axis=0), axis=1).max()
    print(f"[export] Knight {action}: tip moves {shake * 100:.1f} cm per frame while holding")
    if not shake < .015:
        raise RuntimeError(f"Knight {action}: the sword shakes {shake * 100:.1f} cm per frame while holding, limit 1.5")


def check_laid(name, blades, limit):
    """놓친 무기가 바닥에 누워 움직이지 않는지 본다. blades는 1/4프레임마다의 무기 위의 점들, limit은 누운 높이의 한계(m)다."""
    blades = np.asarray(blades)
    slide, high = np.linalg.norm(blades - blades[-1], axis=-1).max(), blades[..., 2].max()
    print(f"[export] {name} Death: dropped weapon slides {slide * 1000:.1f} mm, {high * 100:.0f} cm high")
    if not (slide < .01 and high < limit):
        raise RuntimeError(f"{name} Death: the dropped weapon must lie still on the ground ({slide * 1000:.1f} mm, {high * 100:.0f} cm)")


def check_regrip(pose, weapon, scale, label):
    # 자루를 고쳐 쥐는 동안에도 자루는 손바닥 중심을 지나야 한다. 한 손의 비스듬한 파지는 7.6mm 떨어져 있다.
    along = Vector(weapon[61] - weapon[60]).normalized()
    offset = grip_center(pose, "r", scale) - Vector(weapon[60])
    gap = (offset - along * offset.dot(along)).length
    if not math.isfinite(gap) or gap > .01:
        raise RuntimeError(f"{label}: hilt is {gap * 1000:.1f} mm off the palm")


def check_staff_slide(pose, weapon, home, label):
    # 밀어 쥐는 동안에도 지팡이는 제 축을 따라서만 움직여야 손바닥에서 떨어지지 않는다.
    hand = pose["hand_r"].matrix
    relative = hand.inverted() @ pose["Weapon_R"].matrix
    axis = Vector(np.linalg.svd(weapon - weapon.mean(0), full_matrices=False)[2][0].tolist())
    moved = hand.to_3x3() @ (relative.translation - home.translation)
    gap = (moved - axis * moved.dot(axis)).length
    turned = abs(home.to_quaternion().dot(relative.to_quaternion()))
    if not math.isfinite(gap) or gap > .004 or turned < .99999:
        raise RuntimeError(f"{label}: staff is {gap * 1000:.1f} mm off the palm")


def check_two_hands(pose, weapon, scale, label, pommel):
    # 두 손이 자루를 따라 10.5cm 떨어진다. 한 손의 비스듬한 파지는 손바닥 중심이 자루에서 벗어나 있으므로 자루 위의 자리로 잰다.
    front, rear = grip_center(pose, "r", scale), grip_center(pose, "l", scale)
    if pommel:
        # 검을 한 손으로 쥔 채 왼손을 얹으면 굵은 자루 끝을 감싼다. 손바닥이 그만큼 비켜 있다.
        hand = pose["hand_l"]
        rear += hand.matrix.to_quaternion() @ hand.bone.matrix_local.to_quaternion().inverted() @ Vector((-.012, 0, 0))
    root, axis = Vector(weapon[60]), Vector(weapon[61] - weapon[60]).normalized()
    front = root + axis * (front - root).dot(axis)
    error = (front - rear - .105 * axis).length
    if not math.isfinite(error) or error > .005:
        raise RuntimeError(f"{label}: two-hand grip error {error * 1000:.2f} mm")
    # 두 손이 자루에 붙은 채로도 한쪽만 한 바퀴 돌 수 있다. 검축에 수직인 평면에서 파지 방향을 비교한다.
    left = rear - pose["hand_l"].head * scale
    right = front - pose["hand_r"].head * scale
    left -= axis * left.dot(axis)
    right -= axis * right.dot(axis)
    if min(left.length, right.length) < .001:
        raise RuntimeError(f"{label}: undefined grip direction")
    return error, math.atan2(axis.dot(left.cross(right)), left.dot(right))


def measure_posture(pose, rest_rotation):
    # 앞은 -Y다. 갑옷이나 머리 장식 대신 양어깨 중심과 골반으로 몸의 축을 잰다.
    shoulders = (pose["upperarm_l"].head + pose["upperarm_r"].head) * 0.5
    axis = shoulders - pose["pelvis"].head
    angles = [math.degrees(math.atan2(-axis.y, axis.z)), math.degrees(math.atan2(axis.x, axis.z))]
    for bone, inverse in rest_rotation.items():
        # 발목의 위치와 독립적으로 정강이, 발, 앞꿈치의 회전을 잰다.
        up = (pose[bone].matrix.to_quaternion() @ inverse) @ Vector((0, 0, 1))
        angles.append(math.degrees(math.atan2(-up.y, up.z)))
    return angles


def check_posture(name, action, samples):
    angles = np.degrees(np.unwrap(np.radians(samples), axis=0))
    if not np.isfinite(angles).all():
        raise RuntimeError(f"{name} {action}: invalid body axis")
    lean, bank, shin_l, shin_r, foot_l, foot_r = angles.T[:6]
    print(f"[posture] {name} {action}: {len(samples)} samples, "
          f"lean {lean.min():.1f}..{lean.max():.1f}, lateral {bank.min():.1f}..{bank.max():.1f} deg")
    if action != "Run":
        return
    if lean.min() < 12:
        raise RuntimeError(f"{name} Run: lost forward lean")
    for side, shin, foot in (("l", shin_l, foot_l), ("r", shin_r, foot_r)):
        # 정지 자세에 대한 두 본의 앞뒤 회전 차이다. 해부학적 관절각과는 다르다.
        flex = np.abs(shin - foot)
        print(f"[roll] {name} {side}: foot range {np.ptp(foot):.1f}, peak difference {flex.max():.1f} deg")
        if np.ptp(foot) < 40 or flex.max() > 55:
            raise RuntimeError(f"{name} Run: check ankle {side} at {1 + np.argmax(flex) / 4:.2f}")
    if name == "Knight":
        for toe, foot in zip(angles.T[6:], (foot_l, foot_r)):
            if np.ptp(toe - foot) < 1:
                raise RuntimeError("Knight Run: locked toe joint")


def check_knight_stride(legs, down, step, side):
    """한쪽이 이륙하고 반대쪽이 착지하기 전, 허벅지와 무릎이 함께 펴지는지 본다."""
    cycle = (step + np.arange(1, len(down) + 1)) % len(down)
    landing = np.flatnonzero(down[cycle, 1 - side])[0]
    return_step = np.flatnonzero(down[cycle, side])[0]
    back, bend = legs[cycle, side].T
    label = f"Knight Run {'lr'[side]} after {1 + step / 4:.2f}"
    # 기사 리그의 재발 방지 기준이다. 영상에서 읽어 낸 관절각은 아니다.
    reach = (back[:landing] >= 25) & (bend[:landing] <= 20)
    if not np.any(reach[:-2] & reach[1:-1] & reach[2:]):
        raise RuntimeError(f"{label}: missing trailing leg extension")
    peak = np.argmin(np.where(reach, bend[:landing], np.inf))
    if not np.any(bend[peak + 1:return_step] >= 90):
        raise RuntimeError(f"{label}: missing knee recovery")
    print(f"[stride] {label}: peak at {1 + cycle[peak] / 4:.2f}, thigh back {back[peak]:.1f}, knee bend {bend[peak]:.1f} deg")


def check_push_off(name, samples, leg_angles):
    """한 주기를 원으로 보고 각 디딤이 끝날 때 앞꿈치가 지면에 남는지 확인한다."""
    # 첫 프레임은 끝에서도 반복한다. 마법사와 궁수는 양쪽 끝을 걸쳐 한 발을 딛는다.
    heights = np.asarray(samples[:-1])
    if not np.isfinite(heights).all():
        raise RuntimeError(f"{name} Run: invalid boot position")
    down = heights[:, :, 0] < .01
    if np.any(down.all(axis=1)):
        raise RuntimeError(f"{name} Run: both feet planted")
    release = down & ~np.roll(down, -1, axis=0)
    steps, sides = np.nonzero(release)
    if not len(steps) or np.any(sides == np.roll(sides, 1)):
        raise RuntimeError(f"{name} Run: expected alternating push-offs")
    if name == "Knight":
        legs = np.asarray(leg_angles[:-1])
        if legs.shape != (*down.shape, 2) or not np.isfinite(legs).all():
            raise RuntimeError("Knight Run: incomplete leg samples")
    for step, side in zip(steps, sides):
        _, toe, heel = heights[step, side]
        label = f"{name} Run {'lr'[side]} at {1 + step / 4:.2f}"
        print(f"[push-off] {label}: toe {toe * 1000:.1f} mm, heel {heel * 1000:.1f} mm")
        if toe >= .01 or heel - toe < .015:
            raise RuntimeError(f"{label}: heel did not rise before toe-off")
        if name == "Knight":
            check_knight_stride(legs, down, step, side)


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
        joints = [dominant(body, i) for i in range(len(body.data.vertices))]
        hidden = [i for i, joint in enumerate(joints) if joint.startswith("hem_")]
        palms = {side: {f.index for f in body.data.polygons if any(joints[i].startswith(FISTS) and joints[i].endswith(side) for i in f.vertices)} for side in "lr"}

    # 양쪽을 한 쌍씩 기록한다. 앞꿈치가 따로 있는 기사는 한쪽만 빠져도 검사를 통과할 수 없다.
    segments = ("calf", "foot", "ball") if name == "Knight" else ("calf", "foot")
    rest_rotation = {}
    for part in segments:
        for side in ("l", "r"):
            bone = f"{part}_{side}"
            if bone not in rig.data.bones:
                raise RuntimeError(f"{name}: missing joint {bone}")
            rest_rotation[bone] = rig.data.bones[bone].matrix_local.to_quaternion().inverted()
    grips = {}
    entries = {"Idle": [], "Run": [], "Attack": []}
    tips = {}
    edges = np.array([e.vertices[:] for e in body.data.edges]).T
    rest = np.array([v.co[:] for v in body.data.vertices]) * scale
    lengths = np.linalg.norm(rest[edges[0]] - rest[edges[1]], axis=1)
    strikes = {"Attack": (14, 15), **SKILL_CUTS, **CUTS} if name == "Knight" else {}
    # 앞꿈치 본이 없는 리그도 장화의 실제 표면으로 디딤을 판별한다. 앞은 -Y다.
    foot_groups = [dominant(body, i) for i in range(len(rest))]
    boots = []
    for side in ("l", "r"):
        sole = np.flatnonzero([group in ("foot_" + side, "ball_" + side) for group in foot_groups])
        if not len(sole) or np.ptp(rest[sole, 1]) <= 0:
            raise RuntimeError(f"{name}: missing boot surface {side}")
        depth = rest[sole, 1]
        span = np.ptp(depth)
        boots.append((sole, sole[depth < depth.min() + .39 * span], sole[depth > depth.max() - .39 * span]))
    soles = np.concatenate([boot[0] for boot in boots])
    if strikes:
        # 12·19는 양쪽 날, 60은 날의 뿌리, 61은 칼끝(art/models/knight_tripo/sword.py가 이 번호에 둔다).
        left, right, root, tip = (gear.data.vertices[i].co for i in (12, 19, 60, 61))
        spine = root + (tip - root) * ((left + right) / 2 - root).dot(tip - root) / (tip - root).length_squared
        if (abs((tip - root).length - .42) > .001 or ((left + right) / 2 - spine).length > .001
                or not .03 < (left - right).length < .07 or abs((left - right).normalized().dot((tip - root).normalized())) > .02):
            raise RuntimeError("Verify the sword profile before exporting")
    if name == "Knight":
        # 장갑에만 더 짧은 허용치를 둔다. 망토가 펴지는 길이를 그대로 쓰면 손 변형을 놓친다.
        digits = ("hand_", "thumb_", "index_", "middle_", "ring_", "pinky_")
        groups = [dominant(body, i) for i in range(len(rest))]
        gloves = {}
        for side in ("l", "r"):
            mask = np.array([g.startswith(digits) and g.endswith("_" + side) for g in groups])
            selected = mask[edges[0]] & mask[edges[1]]
            if not selected.any():
                raise RuntimeError(f"Knight: missing gauntlet edges {side}")
            gloves[side] = (edges[0, selected], edges[1, selected], lengths[selected])
    hand, socket = ("hand_l", "Weapon_L") if name == "Archer" else ("hand_r", "Weapon_R")
    worn = gear.data.attributes.get("strap")  # 화살통의 어깨끈은 살에 닿는 것이 맞다(quiver.py).
    strap = {face.index for face in gear.data.polygons if worn and worn.data[face.index].value}
    if name == "Archer":
        draw_hand = {i for i in range(len(body.data.vertices))
                     if (bone := dominant(body, i)).endswith("_r") and bone.startswith(FISTS)}
        touch = {face.index for face in body.data.polygons if all(i in draw_hand for i in face.vertices)}
        joints = [dominant(gear, i) for i in range(len(gear.data.vertices))]
        drawing = {face.index for face in gear.data.polygons
                   if any(joints[i] in ("string", "nocked_arrow") for i in face.vertices)}
        bow = [tuple(f.vertices) for f in gear.data.polygons if all(joints[i] == "Weapon_L" for i in f.vertices)]
        arrow = [tuple(f.vertices) for f in gear.data.polygons if all(joints[i] == "nocked_arrow" for i in f.vertices)]
        if not bow or not arrow:
            raise RuntimeError("Missing bow or nocked arrow geometry")

    for action in bpy.data.actions:
        speed = {"Walk": 1.3 if name == "Knight" else 2, "Run": 6}.get(action.name)
        shooting = name == "Archer" and action.name in ("Attack", "Skill", "Rain", "Snare", "Silence", "Star", *SHOTS)
        # 단상에서는 검과 지팡이를 등에 멘다. 호흡 중에도 등뼈에 대한 장착 위치와 각도를 유지한다.
        on_back = name in ("Knight", "Mage") and action.name == "SelectionIdle"
        mount = "spine_03" if on_back else hand
        draw_start, release = SHOTS.get(action.name, (6, 12) if action.name == "Rain" else (8, 16))
        rig.animation_data.action = action
        rig.animation_data.action_slot = action.slots[0]
        # 이동은 1/4프레임마다 확인하고, 미끄러짐은 같은 정점이 연속한 두 정수 프레임에서 모두 바닥 1cm 이내일 때 잰다.
        blade_samples = []
        hip_angles = []
        grip_error = 0.0
        wrists = []
        still = []
        laid = []
        dropped = [i for i in range(0, len(gear.data.vertices), 10) if dominant(gear, i).startswith("Weapon_")]
        previous_arm = {}
        max_bend = 0.0
        # 기본 공격은 120Hz로 굽는 키의 중간에서도 두 손의 간격과 검날, 충돌을 확인한다.
        parts = 8 if name == "Knight" and action.name == "Attack" else 4
        previous = None
        drift = []
        strides = []
        posture = []
        contacts = []
        leg_angles = []
        for step in range(parts * (int(action.frame_range.y) - 1) + 1):
            scene.frame_set(1 + step // parts, subframe=(step % parts) / parts)
            label = f"{name} {action.name} frame {1 + step / parts}"
            pose = rig.pose.bones
            if name == "Knight" and action.name in entries:
                # 첫 0.1초는 120Hz로, 전환을 시작할 수 있는 대기와 달리기는 매 프레임 읽는다.
                sample = step % parts == 0
                if action.name == "Attack":
                    sample = step <= 3 * parts and step % 2 == 0
                if sample:
                    chain = []
                    joint = pose[socket]
                    while joint:
                        q = joint.matrix.to_quaternion()
                        chain.append(joint.parent.matrix.to_quaternion().inverted() @ q if joint.parent else q)
                        joint = joint.parent
                    entries[action.name].append(chain)
            posture.append(measure_posture(pose, rest_rotation))
            if speed or (name == "Knight" and action.name == "Attack"):
                # 전완과 손목에서 중지 뿌리로 향하는 축 사이의 각도를 두 손 모두 잰다.
                for side in ("l", "r"):
                    wrist = pose["hand_" + side].head
                    finger = "middle_01_" if name == "Knight" else "middle_"
                    forearm = wrist - pose["lowerarm_" + side].head
                    palm = pose[finger + side].head - wrist
                    bend = math.degrees(forearm.angle(palm))
                    if not math.isfinite(bend) or bend > 35:
                        raise RuntimeError(f"{label}: excessive wrist bend {side} {bend:.2f} deg")
                    max_bend = max(max_bend, bend)
            if name != "Knight" and action.name == "SelectionIdle":
                for side in "lr":
                    check_palm(pose, side, label)
            # 쓰러지며 휘저은 팔은 빼고, 연무장에서만 쓰는 동작은 재지 않는다.
            if name == "Knight" and action.name not in ("Death", *MOTIONS["knight"]):
                check_palm(pose, "r", label)
            if name in ("Archer", "Knight") or on_back:
                relative = pose[mount].matrix.inverted() @ pose[socket].matrix
                if on_back and pose[socket].head.y <= pose[mount].head.y:
                    raise RuntimeError(f"{label}: expected weapon behind torso")
                # 양손 검격은 칼날을 잡는 각도가 다르고, 궁수의 선택 대기는 활자루를 주먹 안에서 돌려 쥔다. 나머지 동작은 공통 장착점을 유지한다.
                turned = (name == "Knight" and action.name in CUTS) or (name, action.name) == ("Archer", "SelectionIdle")
                grip = grips.setdefault(action.name if on_back or turned else None, relative)
                # 자루를 고쳐 쥐는 동작은 처음과 끝만 공통 장착점과 맞춘다. 사이는 check_regrip이 본다.
                turning = name == "Knight" and action.name in REGRIPS and 0 < step < parts * (int(action.frame_range.y) - 1)
                fallen = action.name == "Death" and 1 + step / parts >= LET_GO[name]
                if not turning and not fallen and ((grip.translation - relative.translation).length * scale > .0005 or abs(
                        grip.to_quaternion().dot(relative.to_quaternion())) < .99999):
                    raise RuntimeError(f"{label}: weapon moved relative to {mount}")
                if name == "Archer" and not fallen and (grips.setdefault(None, relative).translation - relative.translation).length > .0005:
                    raise RuntimeError(f"{label}: bow handle left the fist")
                if shooting and draw_start <= 1 + step / parts <= release:
                    # 중지가 시위를 거는 첫 관절을 잰다.
                    gap = (pose["middle_tip_r"].head - pose["string"].head).length
                    if gap > 0.015:
                        raise RuntimeError(f"{label}: draw hand is {gap * 1000:.2f} mm away from the string")
            xyz = positions(body)
            weapon = positions(gear)
            if action.name == "Death" and 1 + step / parts >= LAID[name]:
                laid.append(weapon[[60, 61]] if name == "Knight" else weapon[dropped])
            if name == "Knight" and action.name == "Attack":
                check_arm_path(pose, scale, previous_arm, label)
                for side, (start, end, baseline) in gloves.items():
                    extension = np.linalg.norm(xyz[start] - xyz[end], axis=1) - baseline
                    check_gauntlet_stretch(extension.max(), f"{label} {side}")
            if name == "Knight" and action.name in REGRIPS:
                check_regrip(pose, weapon, scale, label)
            held = TWO_HANDS.get(action.name) if name == "Knight" else None
            if held and held[0] <= 1 + step / parts <= held[1]:
                error, _ = check_two_hands(pose, weapon, scale, label, action.name not in CUTS)
                grip_error = max(grip_error, error)
            if name == "Knight" and action.name in HOLDS and step % parts == 0 and HOLDS[action.name][0] <= 1 + step / parts <= HOLDS[action.name][1]:
                still.append(weapon[61])
            if name == "Knight" and step in (0, parts * (int(action.frame_range.y) - 1)):
                tips.setdefault(action.name, []).append(Vector(weapon[61]))
            if action.name in strikes:
                frame = 1 + step / parts
                if action.name == "Attack":
                    a, b, c = (pose[bone].head for bone in ("upperarm_r", "lowerarm_r", "hand_r"))
                    check_cut_arm(frame, (c - pose["hand_l"].head).length * scale,
                                  (a - c).length / ((a - b).length + (b - c).length))
                if action.name in REGRIPS and step % (parts // 4) == 0:
                    elbow, wrist, palm, index, pinky = (pose[bone].head for bone in ("lowerarm_r", "hand_r", "middle_01_r", "index_01_r", "pinky_01_r"))
                    forearm, across, thumb = wrist - elbow, palm - wrist, index - pinky
                    thumb -= across * (thumb.dot(across) / across.length_squared)
                    wrists.append((math.degrees(forearm.angle(Vector(weapon[61] - weapon[60]))),
                                   math.degrees(math.atan2(-forearm.dot(thumb.normalized()), forearm.dot(across.normalized()))),
                                   math.degrees(forearm.angle(elbow - pose["upperarm_r"].head))))
                # 태양검의 두 번째 단면 양 끝과 검신의 뿌리, 검끝 순서다.
                blade_samples.append(weapon[[12, 19, 60, 61]])
                hips = pose["thigh_l"].head - pose["thigh_r"].head
                hip_angles.append(math.atan2(hips.y, hips.x))
            # 엎드린 로브의 앞자락은 땅에 묻는다(fall.py).
            solid = np.delete(xyz, hidden, 0) if action.name == "Death" and name == "Mage" else xyz
            if min(solid[:, 2].min(), weapon[:, 2].min()) < -0.002:
                raise RuntimeError(f"{label}: below ground")
            if action.name == "Run":
                contacts.append([[xyz[indices, 2].min() for indices in boot] for boot in boots])
                if name == "Knight":
                    angles = []
                    for side in ("l", "r"):
                        knee = pose["calf_" + side].head
                        thigh = knee - pose["thigh_" + side].head
                        shin = pose["foot_" + side].head - knee
                        # 블렌더에서 전진 방향은 -Y, 무릎은 다리 두 축이 일직선일 때 0도다.
                        angles.append((math.degrees(math.atan2(thigh.y, -thigh.z)), math.degrees(thigh.angle(shin))))
                    leg_angles.append(angles)
            if action.name == "Walk" and xyz[soles, 2].min() > .01:
                raise RuntimeError(f"{label}: both feet off the ground during walk")
            # 무릎을 꿇으면 접히지 않는 로브의 앞트임으로 허벅지가 나온다.
            if name == "Mage" and action.name != "Death":
                if BVHTree.FromPolygons(xyz, robe).overlap(BVHTree.FromPolygons(xyz, legs)):
                    raise RuntimeError(f"{label}: robe intersects legs")
            if not step % parts:
                # 등과 머리카락이 연결된 부분이나 겨드랑이에서 한쪽 정점만 따라가는 오류를 막는다.
                extension = np.linalg.norm(xyz[edges[0]] - xyz[edges[1]], axis=1) - lengths
                if extension.max() > (.14 if name == "Mage" else .11):
                    raise RuntimeError(f"{label}: stretched edge by {extension.max() * 1000:.1f} mm")
            if shooting and pose["nocked_arrow"].scale.x > .03:
                shaft = BVHTree.FromPolygons(weapon, arrow)
                if shaft.overlap(BVHTree.FromPolygons(weapon, bow)):
                    raise RuntimeError(f"{label}: nocked arrow intersects bow")
            body_tree = BVHTree.FromObject(body, graph)
            hits = [(i, j) for i, j in body_tree.overlap(BVHTree.FromObject(gear, graph)) if j not in strap]
            if shooting:
                hits = [(i, j) for i, j in hits if i not in touch or j not in drawing]
            if name == "Mage" and action.name in STAFF_HANDS:
                check_staff_slide(pose, weapon, grips.setdefault("staff", pose["hand_r"].matrix.inverted() @ pose["Weapon_R"].matrix), label)
                hits = [(i, j) for i, j in hits if not any(i in palms[side] for side in STAFF_HANDS[action.name])]
            if name != "Knight" and action.name == "Death" and 0 <= 1 + step / parts - LET_GO[name] <= .05 * fps:
                # 놓는 0.05초 동안은 펴지는 손을 스치며 빠져나간다.
                hits = [(i, j) for i, j in hits if not any(foot_groups[v].startswith((*FISTS, "lowerarm_")) for v in body.data.polygons[i].vertices)]
            if hits:
                raise RuntimeError(f"{label}: {gear.name} intersects body at {hits[0]}")
            if speed is None or step % parts:
                continue
            # 손과 같은 쪽 발의 전후 이동이 반대인지 한 주기의 궤적으로 확인한다.
            strides.append([pose[bone].head.y for bone in ("hand_l", "hand_r", "foot_l", "foot_r")])
            if previous is not None:
                contact = (xyz[:, 2] < 0.01) & (previous[:, 2] < 0.01)
                if contact.any():
                    delta = xyz[contact, 1] - previous[contact, 1] - speed / fps
                    drift.append(np.median(np.abs(delta)) * 1000)
            previous = xyz
        check_posture(name, action.name, posture)
        if laid:
            check_laid(name, laid, .12 if name == "Knight" else .3)
        if still:
            check_steady(action.name, still)
        if action.name == "Run":
            check_push_off(name, contacts, leg_angles)
        if blade_samples:
            if action.name == "Attack":
                print(f"[export] Knight Attack: max wrist bend {max_bend:.2f} deg")
            check_blade(action.name, blade_samples, *strikes[action.name], parts)
            if wrists:
                check_cock(action.name, wrists, strikes[action.name][0])
                # 회오리와 절단은 팔을 접어 들지 않고 옆으로 뻗어 벤다.
                if action.name in ("Attack", "Skill", "Bash"):
                    check_elbow(action.name, wrists, *strikes[action.name])
            turned = np.unwrap(hip_angles)
            sweep = math.degrees(np.ptp(turned))
            # 회오리는 골반까지 한 바퀴를 돈다. 나머지는 하체를 남긴다.
            low, high = (355, 420) if action.name == "Whirl" else (0, 100)
            if action.name == "Whirl" and math.degrees(turned[-1] - turned[0]) > -355:
                raise RuntimeError("Knight Whirl: expected one full turn to his right")
            if not low <= sweep <= high:
                raise RuntimeError(f"Knight {action.name}: excessive hip rotation {sweep:.1f} deg")
            print(f"[export] Knight {action.name}: hip range {sweep:.1f} deg, grip error {grip_error * 1000:.2f} mm")
        if speed is not None:
            motion = np.asarray(strides[:-1])
            centered = motion - motion.mean(axis=0)
            if np.any((centered[:, :2] * centered[:, 2:]).sum(axis=0) >= 0):
                raise RuntimeError(f"{name} {action.name}: expected opposing arm and leg swings")
            if not drift or np.mean(drift) > 10:
                raise RuntimeError(f"{name} {action.name}: missing contact or excessive foot drift")
            print(f"[export] {name} {action.name}: {np.mean(drift):.2f} mm/frame over {len(drift)} contacts, "
                  f"max wrist bend {max_bend:.2f} deg")

    if name == "Knight":
        check_sword_entry(entries)
        check_guard(tips)


def shrink_head(body):
    """궁수의 머리와 머리카락을 목 위의 한 점을 기준으로 줄여 묶은 머리까지 8등신으로 맞춘다. 뼈와 원본 파일은 그대로 둔다."""
    names = {g.index: g.name for g in body.vertex_groups}
    pivot = Vector((0, -.02, 1.52))
    for vertex in body.data.vertices:
        # 등으로 늘어뜨린 머리는 아래로 갈수록 덜 줄여 끝의 자리를 지킨다.
        t = min(max((vertex.co.z - 1.20) / .35, 0), 1)
        weight = sum(g.weight for g in vertex.groups if names[g.group] in ("head", "hair")) * t * t * (3 - 2 * t)
        vertex.co += (vertex.co - pivot) * weight * (.87 - 1)
    top = max(v.co.z for v in body.data.vertices)
    if not 1.75 < top < 1.78:
        raise RuntimeError(f"Unexpected archer height: {top:.3f} m")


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
    actions = {"Idle", "Run", "Walk", "Attack", "Skill", "Hit", "Cast", "Death", "Gather", "SelectionIdle"}
    if name == "Archer":
        actions.update({"Snare", "Hawk", "Rain", "Silence", "Star"})
    if name == "Knight":
        actions.update({"Bash", "Whirl", "Aegis", "Hamstring", "Fury"})
    if name == "Mage":
        actions.update({"Bolt", "Frost", "Meteor", "Pyro", "Heal", "Spirit"})
    if name == "Knight":
        if sum(len(mesh.data.loop_triangles) for mesh in meshes) != 8114 or len(rig.data.bones) != 57:
            raise RuntimeError("Unexpected knight triangle or bone count")
        actions.remove("Cast")
        sys.path.insert(0, str(Path(__file__).resolve().parent))
        from export_knight import check_selection_pose
        sword = bpy.data.objects["Weapon_Sword"]
        check_selection_pose(rig, bpy.data.actions["SelectionIdle"], body, sword)
    actions.update(MOTIONS[slug])
    if {action.name for action in bpy.data.actions} != actions:
        raise RuntimeError("Unexpected action set")
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from wardrobe import bake
    bake(slug, body, out / "textures")
    if name == "Archer":
        shrink_head(body)
    check_motion(name, rig, body, next(mesh for mesh in meshes if mesh != body))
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
        # 기사의 빠른 검격은 60Hz 키 사이에서 검끝이 어긋난다. 30fps 장면의 1/4프레임까지 남긴다.
        bake_anim_step=0.25 if name == "Knight" else 1.0,
        bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, path_mode="STRIP",
    )
    staging.replace(dest)
    print(f"[export] {dest}: {len(actions)} clips, {len(rig.data.bones)} bones")


if __name__ == "__main__":
    for character in sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ("Knight", "Mage", "Archer"):
        if character not in {"Knight", "Mage", "Archer"}:
            raise ValueError("Unknown class " + character)
        export(character)
