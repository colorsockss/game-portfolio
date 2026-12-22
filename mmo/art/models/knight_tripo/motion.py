"""기사 동작 스크립트(attack.py, walk.py, run.py)가 함께 쓰는 계산. 길이는 m, 앞은 -Y, 기사의 오른쪽은 -X다."""
import math
import sys

import bpy
import numpy as np
from mathutils import Matrix, Quaternion

SCALE = 1.8  # 원본은 키 1로 저장되어 있다.
rig = bpy.data.objects["Armature"]
bones = rig.data.bones
FINGERS = ("thumb", "index", "middle", "ring", "pinky")
CAPE = [f"cape_0{i}" for i in range(1, 5)]


def skew(v):
    v = np.asarray(v, float)
    z = np.zeros(v.shape[:-1])
    return np.stack([z, -v[..., 2], v[..., 1], v[..., 2], z, -v[..., 0], -v[..., 1], v[..., 0], z], -1).reshape(*v.shape[:-1], 3, 3)


def rotvec(v):
    v = np.asarray(v, float)
    angle = np.linalg.norm(v, axis=-1)[..., None, None]
    k = skew(v)
    safe = np.where(angle < 1e-8, 1, angle)
    return np.eye(3) + np.where(angle < 1e-8, 1, np.sin(safe) / safe) * k + np.where(angle < 1e-8, .5, (1 - np.cos(safe)) / safe ** 2) * (k @ k)


def log(m):
    cos = np.clip((np.trace(m, axis1=-2, axis2=-1) - 1) / 2, -1, 1)
    angle = np.arccos(cos)
    v = np.stack([m[..., 2, 1] - m[..., 1, 2], m[..., 0, 2] - m[..., 2, 0], m[..., 1, 0] - m[..., 0, 1]], -1)
    return v * np.where(angle < 1e-6, .5, angle / np.maximum(2 * np.sin(angle), 1e-9))[..., None]


def turn(yaw, pitch=0, roll=0):
    """도 단위. 앞 숙임과 옆 기울기를 먼저 주고 좌우로 돌린다."""
    yaw, pitch, roll = (np.radians(np.asarray(a, float)) for a in (yaw, pitch, roll))
    o = np.zeros_like(yaw + pitch + roll)
    axis = lambda x, y, z: rotvec(np.stack(np.broadcast_arrays(x, y, z), -1))
    return axis(o, o, yaw) @ axis(pitch + o, o, o) @ axis(o, -roll + o, o)


def unit(v):
    return v / np.linalg.norm(v, axis=-1, keepdims=True)


def rest(name):
    return np.array(bones[name].matrix_local.to_3x3())


def head(name):
    return np.array(bones[name].head_local) * SCALE


def first_pose(name):
    """동작의 첫 자세: 뼈의 기본 변환, 쉬는 자세에서 돈 월드 회전, 관절 위치."""
    rig.animation_data.action = bpy.data.actions[name]
    rig.animation_data.action_slot = rig.animation_data.action.slots[0]
    bpy.context.scene.frame_set(1)
    bpy.context.view_layer.update()
    pose = rig.pose.bones
    basis = {b.name: b.matrix_basis.copy() for b in pose}
    for bone, matrix in basis.items():
        # 손가락은 손에 붙어 있어야 한다. 양손 검격에서 자루까지 옮겨 둔 위치가 남으면 손바닥에서 떨어진다.
        if bone.startswith(FINGERS):
            matrix.translation = (0, 0, 0)
    return (basis,
            {b.name: np.array(b.matrix.to_3x3().normalized()) @ rest(b.name).T for b in pose},
            {b.name: np.array(b.head) * SCALE for b in pose})


def left_fist(basis):
    """오른손의 쥔 모양을 뒤집은 왼손 손가락의 회전"""
    fist = {}
    for name in basis:
        if name.endswith("_l") and name.startswith(FINGERS):
            w, x, y, z = basis[name[:-1] + "r"].to_quaternion()
            fist[name] = Quaternion((w, x, -y, -z))
    return fist


def place(R, P, name):
    parent = bones[name].parent.name
    P[name] = P[parent] + np.einsum("nij,j->ni", R[parent], head(name) - head(parent))


def leg(side, hip, ankle, pole):
    """발목까지 두 마디로 닿는 무릎 위치와 허벅지·정강이의 회전. 무릎은 pole 쪽으로 굽힌다."""
    thigh, shin, foot = head("thigh_" + side), head("calf_" + side), head("foot_" + side)
    a, b = np.linalg.norm(shin - thigh), np.linalg.norm(foot - shin)
    span = ankle - hip
    reach = np.linalg.norm(span, axis=-1)
    if reach.max() > (a + b) * .9995:
        raise RuntimeError(f"leg {side} overreaches at sample {reach.argmax()}")
    line = unit(span)
    pole = unit(pole - line * (pole * line).sum(-1, keepdims=True))
    along = (a * a + reach ** 2 - b * b) / (2 * reach)
    knee = hip + line * along[:, None] + pole * np.sqrt(np.maximum(a * a - along ** 2, 0))[:, None]

    def aim(rest_axis, direction):
        # 뼈의 축은 다음 관절로, 무릎이 굽는 쪽은 pole로 맞춘다.
        frame = lambda y, z: np.stack([np.cross(y, z), y, z], -1)
        front = np.array((0, -1.0, 0))
        front = unit(front - rest_axis * (front @ rest_axis))
        front_now = unit(pole - direction * (pole * direction).sum(-1, keepdims=True))
        return frame(direction, front_now) @ frame(rest_axis, front).T

    return knee, aim(unit(shin - thigh), unit(knee - hip)), aim(unit(foot - shin), unit(ankle - knee))


def swing_cape(anchor, facing, lean, joints, parts, wind=0, low=(8, 2, 0, -4), laps=2):
    """어깨에 매달린 망토 네 마디를 중력, 공기 저항, 천의 뻣뻣함으로 흔든다. low는 몸을 뚫지 않게 막는 마디별 최소 각도(도)."""
    n = len(anchor)
    lengths = np.linalg.norm(np.diff(joints, axis=0), axis=-1)
    shape = unit(np.diff(joints, axis=0))
    back_limit = np.radians(list(zip(low, (42, 58, 66, 70))))  # 마디마다 뒤로 들리는 범위
    side_limit = np.radians((9, 16, 22, 27))
    sub = 8
    dt = 1 / (30 * parts * sub)
    out = np.empty((n, 5, 3))
    now, speed = joints.copy(), np.zeros((5, 3))
    for lap in range(laps):  # 마지막 바퀴가 반복 재생의 상태다
        for f in range(n):
            for k in range(sub):
                s = min(n - 1, f + k / sub)
                i, t = int(s), s - int(s)
                j = min(n - 1, i + 1)
                root = anchor[i] * (1 - t) + anchor[j] * t
                frame = facing[i]
                want = root + np.concatenate([[np.zeros(3)], np.cumsum((shape * lengths[:, None]) @ frame.T, 0)])
                force = np.array((0, 0, -9.8)) - 9 * (speed - np.array((0, wind, 0))) + (want - now) * np.array((0, 190, 120, 85, 65))[:, None]
                moved = now + speed * dt + force * dt * dt
                moved[0] = root
                for m in range(4):
                    x_, y_, z_ = frame.T @ (moved[m + 1] - moved[m])
                    down = max(math.hypot(y_, z_), 1e-6)
                    # 상체를 숙이면 엉덩이와 뒷다리가 뒤로 나온 만큼 자락도 물러난다.
                    least = back_limit[m][0] + math.radians(max(0, lean[i])) * (1, 1, .9, .7)[m]
                    lift = np.clip(math.atan2(y_, -z_), least, max(least, back_limit[m][1]))
                    tilt = side_limit[m] * math.tanh(math.atan2(x_, down) / side_limit[m])
                    d = np.array((math.sin(tilt), math.cos(tilt) * math.sin(lift), -math.cos(tilt) * math.cos(lift)))
                    moved[m + 1] = moved[m] + frame @ d * lengths[m]
                speed = (moved - now) / dt
                now = moved
            out[f] = now
    return unit(np.diff(out, axis=1)), shape


def point(twist, axis, direction):
    """twist로 돌린 뒤 axis가 direction을 보도록 가장 짧게 더 돌린다."""
    now = twist @ axis
    cross = np.cross(now, direction)
    size = np.linalg.norm(cross, axis=-1, keepdims=True)
    return rotvec(cross / np.maximum(size, 1e-9) * np.arctan2(size, (now * direction).sum(-1, keepdims=True))) @ twist


def bake(R, pelvis, start, frames):
    """월드 회전을 부모 기준 키로 굽고 모든 곡선을 직선 보간으로 둔다. 켜져 있는 동작에 쓴다."""
    basis, turned, at = start
    for name in R:
        pb, parent = rig.pose.bones[name], bones[name].parent.name
        above = R.get(parent, np.repeat(turned[parent][None], len(frames), 0))
        local = rest(name).T @ np.swapaxes(above, -1, -2) @ R[name] @ rest(name)
        previous = None
        for n, frame in enumerate(frames):
            quaternion = Matrix(local[n].tolist()).to_quaternion()
            if previous and quaternion.dot(previous) < 0:
                quaternion.negate()
            pb.rotation_quaternion = previous = quaternion
            pb.keyframe_insert("rotation_quaternion", frame=float(frame), group=name)
            if name == "pelvis":
                pb.location = np.array(basis[name].translation) + rest(name).T @ turned["root"].T @ (pelvis[n] - at[name]) / SCALE
                pb.keyframe_insert("location", frame=float(frame), group=name)
        pb.keyframe_insert("scale", frame=1, group=name)
        if name != "pelvis":
            pb.keyframe_insert("location", frame=1, group=name)
    for layer in rig.animation_data.action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for c in bag.fcurves:
                    for key in c.keyframe_points:
                        key.interpolation = "LINEAR"


def replace(name):
    """같은 이름의 빈 동작으로 바꾸고 켠다."""
    old = bpy.data.actions[name]
    old.name = name + "_Old"
    action = bpy.data.actions.new(name)
    action.use_fake_user = old.use_fake_user
    rig.animation_data.action = action
    bpy.data.actions.remove(old)


# ---- 걷기와 달리기가 함께 쓰는 걸음 계산. 시각은 왼발이 닿는 순간을 0으로 둔 주기(0~1)다. ----
def waves(T):
    """peak에서 가장 큰 사인파를 만드는 함수. times는 한 주기에 반복하는 횟수다."""
    return lambda size, peak, times=1, mean=0: mean + size * np.cos(2 * np.pi * times * (T - peak))


def blend(a, b, k):
    return {n: a[n] * (1 - k) + b[n] * k for n in a}


def cycle(keys, t):
    """주기마다 이어지는 단조 3차 보간"""
    x = np.array(sorted(k % 1 for k in keys if k < 1), float)
    y = np.array([keys[k] for k in sorted(keys) if k < 1], float)
    x, y = np.concatenate([x - 1, x, x + 1]), np.tile(y, 3)
    h, d = np.diff(x), np.diff(y) / np.diff(x)
    m = np.zeros_like(y)
    same = d[:-1] * d[1:] > 0
    w1, w2 = 2 * h[1:] + h[:-1], h[1:] + 2 * h[:-1]
    m[1:-1] = np.where(same, (w1 + w2) / (w1 / np.where(same, d[:-1], 1) + w2 / np.where(same, d[1:], 1)), 0)
    t = np.asarray(t) % 1
    i = np.clip(np.searchsorted(x, t, "right") - 1, 0, len(x) - 2)
    s = (t - x[i]) / h[i]
    return ((1 + 2 * s) * (1 - s) ** 2 * y[i] + s * (1 - s) ** 2 * h[i] * m[i]
            + s * s * (3 - 2 * s) * y[i + 1] + s * s * (s - 1) * h[i] * m[i + 1])


class Foot:
    """발목에서 앞꿈치와 밑창까지의 모양. 기울기(+ = 뒤꿈치를 듦)를 주면 회전과 땅에 놓일 위치를 낸다."""

    def __init__(self, side, toe_out):
        self.names = "foot_" + side, "ball_" + side
        sign = 1 if side == "l" else -1
        self.ball = head(self.names[1]) - head(self.names[0])
        body = bpy.data.objects["knight"]
        groups = {g.index: g.name for g in body.vertex_groups}
        owner = [groups[max(v.groups, key=lambda g: g.weight).group] for v in body.data.vertices]
        self.sole = [np.array([v.co for v, o in zip(body.data.vertices, owner) if o == n]) * SCALE - head(n) for n in self.names]
        self.heel = self.sole[0][self.sole[0][:, 1].argmax()]
        self.yaw = sign * (toe_out - np.degrees(np.arctan2(sign * self.ball[0], -self.ball[1])))
        self.forward = unit(turn(self.yaw) @ self.ball * (1, 1, 0))

    def pose(self, pitch, flat):
        """발과 앞꿈치의 회전, 땅에 붙은 채 구를 때 발목이 물러나는 거리, 발목에서 밑창의 가장 낮은 곳까지의 높이. flat은 앞꿈치가 땅에 남는 비율이다."""
        made = turn(self.yaw + 0 * pitch, pitch)
        toes = turn(self.yaw + 0 * pitch, pitch * (1 - flat * (pitch > 0)))
        lever = np.where(pitch[:, None] > 0, self.ball, self.heel)
        roll = np.einsum("nij,nj->ni", made, lever)[:, 1] - np.einsum("ij,nj->ni", turn(self.yaw), lever)[:, 1]
        low = np.minimum(np.einsum("nij,kj->nki", made, self.sole[0])[..., 2].min(1),
                         ((made @ self.ball)[:, None] + np.einsum("nij,kj->nki", toes, self.sole[1]))[..., 2].min(1))
        return made, toes, roll, low


THIGH, SHIN = (float(np.linalg.norm(head(a) - head(b))) for a, b in (("calf_l", "thigh_l"), ("foot_l", "calf_l")))


def bend_reach(span):
    """고관절에서 발목까지의 벡터로 무릎 굽힘(도)과, 다 편 다리에 대한 거리의 비율을 낸다."""
    reach = np.linalg.norm(span, axis=-1)
    cos = np.clip((THIGH ** 2 + SHIN ** 2 - reach ** 2) / (2 * THIGH * SHIN), -1, 1)
    return np.degrees(np.pi - np.arccos(cos)), reach / (THIGH + SHIN)


def stand(R, P, ankle, feet):
    """몸통의 관절 위치를 잇고 두 다리를 발목에 맞춘다. 무릎은 골반과 발끝이 향하는 방향의 중간을 본다."""
    for bone in ("Abdomen", "spine_03", "neck_01", "head", "thigh_l", "thigh_r"):
        place(R, P, bone)
    for side in "lr":
        front = unit(np.einsum("nij,j->ni", R["pelvis"], (0, -1, 0)) + 1.6 * feet[side].forward)
        _, R["thigh_" + side], R["calf_" + side] = leg(side, P["thigh_" + side], ankle[side], front)


def swing_arm(R, start, side, reach, flex, wrist, pull, apart=0):
    """첫 자세의 팔을 어깨에서 앞(+)뒤로 흔든다. flex는 팔꿈치를 더 굽히는 각도, wrist는 손끝을 드는 각도, pull은 어깨가 나가는 각도다."""
    turned, at = start[1:]
    upper, lower, hand = "upperarm_" + side, "lowerarm_" + side, "hand_" + side
    carry = R["spine_03"] @ turned["spine_03"].T
    R["clavicle_" + side] = carry @ turn(-pull if side == "l" else pull) @ turned["clavicle_" + side]
    R[upper] = carry @ turn(0, -reach, -apart) @ turned[upper]
    hinge = unit(np.cross(at[lower] - at[upper], at[hand] - at[lower]))
    R[lower] = carry @ turn(0, -reach, -apart) @ rotvec(np.radians(flex)[:, None] * hinge) @ turned[lower]
    R[hand] = R[lower] @ turned[lower].T @ turn(0, -wrist) @ turned[hand]


def hang_cape(R, P, start, facing, lean, parts, **air):
    """반복 재생하는 동작의 망토"""
    turned, at = start[1:]
    joints = np.array([at[c] for c in CAPE] + [np.array(rig.pose.bones[CAPE[-1]].tail) * SCALE])
    anchor = P["spine_03"] + R["spine_03"] @ (turned["spine_03"].T @ (joints[0] - at["spine_03"]))
    flow, shape = swing_cape(anchor, facing, lean, joints, parts, **air)
    for m, name in enumerate(CAPE):
        R[name] = point(facing @ turned[name], turned[name].T @ shape[m], flow[:, m])
        R[name][-1] = R[name][0]


def finish(name, R, pelvis, start, frames):
    """움직이지 않는 뼈는 첫 자세로 두고 구운 뒤, -- 뒤의 경로나 같은 파일에 저장한다."""
    replace(name)
    for pb in rig.pose.bones:
        pb.matrix_basis = start[0][pb.name]
        if pb.name not in R:
            for path in ("location", "rotation_quaternion", "scale"):
                pb.keyframe_insert(path, frame=1, group=pb.name)
    bake(R, pelvis, start, frames)
    bpy.context.scene.frame_set(1)
    extra = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    bpy.ops.wm.save_as_mainfile(filepath=extra[0] if extra else bpy.data.filepath, compress=True)
    print("saved", bpy.data.filepath)
