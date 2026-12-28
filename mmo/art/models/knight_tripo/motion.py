"""세 직업의 동작 스크립트가 함께 쓰는 계산. 길이는 m, 앞은 -Y, 캐릭터의 오른쪽은 -X다."""
import math
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Quaternion

SCALE = 1.8 if "knight" in bpy.data.objects else 1  # 기사 원본만 키 1로 저장되어 있다.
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


def first_pose(name, hilt=False):
    """동작의 첫 자세: 뼈의 기본 변환, 쉬는 자세에서 돈 월드 회전, 관절 위치. hilt면 두 손으로 자루를 쥔 손가락을 그대로 둔다."""
    rig.animation_data.action = bpy.data.actions[name]
    rig.animation_data.action_slot = rig.animation_data.action.slots[0]
    bpy.context.scene.frame_set(1)
    bpy.context.view_layer.update()
    pose = rig.pose.bones
    basis = {b.name: b.matrix_basis.copy() for b in pose}
    for bone, matrix in basis.items():
        # 손가락은 손에 붙어 있어야 한다. 양손 검격에서 자루까지 옮겨 둔 위치가 한 손 동작에 남으면 손바닥에서 떨어진다.
        if not hilt and bone.startswith(FINGERS):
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


def clenched_fist():
    """자루 없이 꽉 말아 쥔 왼손. 손가락은 손너비를 축으로 손바닥 쪽으로 접고 엄지는 그 위를 덮는다."""
    across = unit(head("pinky_01_l") - head("index_01_l"))
    curls = {f"{finger}_0{k}_l": (across, angle) for finger in ("index", "middle", "ring", "pinky") for k, angle in ((1, 78), (2, 82), (3, 48))}
    curls.update({"thumb_01_l": ((-.93, .37, 0), 16), "thumb_02_l": ((.94, -.35, .04), 26), "thumb_03_l": ((.94, -.34, .04), 27)})
    fist = {}
    for name, (axis, angle) in curls.items():
        rest_pose = bones[name].matrix_local.to_quaternion()
        fist[name] = rest_pose.inverted() @ Quaternion(axis, math.radians(angle)) @ rest_pose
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


def swing_cape(anchor, facing, lean, joints, parts, wind=0, low=(8, 2, 0, -4), high=(42, 58, 66, 70), drape=(1, 1, .9, .7), laps=2, floor=None):
    """어깨에 매달린 망토 네 마디를 중력, 공기 저항, 천의 뻣뻣함으로 흔든다. low와 high는 마디마다 뒤로 들리는 가장 작은 각도와 큰 각도(도)다. low는 망토가 몸을 뚫지 않게 막는다.
    drape: 상체를 숙인 각도를 마디마다 따라가는 비율. 다리를 뒤로 뻗지 않고 웅크리면 아래 마디는 곧게 드리운다.
    floor: 밑단이 내려갈 수 있는 가장 낮은 높이(m). 시각마다 다르면 배열로 준다. 낮게 앉으면 바닥에 닿는 만큼 뒤로 퍼진다."""
    n = len(anchor)
    lengths = np.linalg.norm(np.diff(joints, axis=0), axis=-1)
    shape = unit(np.diff(joints, axis=0))
    back_limit = np.radians(list(zip(low, high)))
    side_limit = np.radians((9, 16, 22, 27))
    sub = 8
    floor = None if floor is None else np.broadcast_to(floor, (n,))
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
                free = moved.copy()
                for spread in range(45 if floor is not None else 1):
                    for m in range(4):
                        x_, y_, z_ = frame.T @ (free[m + 1] - moved[m])
                        down = max(math.hypot(y_, z_), 1e-6)
                        # 상체를 숙이면 엉덩이와 뒷다리가 뒤로 나온 만큼 자락도 물러난다.
                        least = back_limit[m][0] + math.radians(max(0, lean[i])) * drape[m]
                        lift = np.clip(math.atan2(y_, -z_), least, max(least, back_limit[m][1])) + math.radians(spread) * (.3, .7, 1, 1.2)[m]
                        tilt = side_limit[m] * math.tanh(math.atan2(x_, down) / side_limit[m])
                        d = np.array((math.sin(tilt), math.cos(tilt) * math.sin(lift), -math.cos(tilt) * math.cos(lift)))
                        moved[m + 1] = moved[m] + frame @ d * lengths[m]
                    if floor is None or moved[4][2] >= floor[i]:
                        break
                # 바닥에 끌리는 동안은 멈춘 것으로 본다. 들어 올린 거리를 속도로 넘기면 자락이 바닥에서 튄다.
                speed = (moved - now) / dt * (spread == 0)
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


# ---- 있던 동작에 움직임을 더하는 궁수와 마법사(archer_tripo, mage_tripo의 motions.py) ----
class Layer:
    """바탕 동작을 1/4프레임마다 읽는다. R은 쉬는 자세에서 돈 월드 회전, P는 관절 위치다."""

    def __init__(self, base, parts=4, frames=None):
        """frames를 주면 바탕의 길이를 그만큼으로 늘이거나 줄인다."""
        self.base = base
        first_pose(base.name)
        old = int(base.frame_range[1]) - 1
        if frames and frames != old:
            for curve in [c for a in base.layers for s in a.strips for b in s.channelbags for c in b.fcurves]:
                for key in curve.keyframe_points:
                    key.co.x = 1 + (key.co.x - 1) * frames / old
                curve.update()
        self.F = np.arange((frames or old) * parts + 1) / parts + 1
        self.T = (self.F - 1) / (self.F[-1] - 1)
        # 손가락, 무기, 시위의 곡선은 바탕 그대로 둔다. 손을 옮기면 따라간다.
        self.names = [b.name for b in bones if b.parent and not b.name.startswith((*FINGERS, "Weapon", "string", "nocked"))]
        self.R = {n: np.empty((len(self.F), 3, 3)) for n in self.names}
        self.P = {n: np.empty((len(self.F), 3)) for n in self.names}
        for i, f in enumerate(self.F):
            bpy.context.scene.frame_set(int(f), subframe=f % 1)
            for n in self.names:
                pose = rig.pose.bones[n]
                self.R[n][i] = np.array(pose.matrix.to_3x3().normalized()) @ rest(n).T
                self.P[n][i] = np.array(pose.head) * SCALE
        self.start = first_pose(base.name)

    def turn(self, names, rotation):
        for n in names:
            self.R[n] = rotation @ self.R[n]

    def place(self):
        """바뀐 회전과 골반에 맞춰 관절 위치를 다시 잇는다."""
        for n in self.names:
            if n != "pelvis":
                place(self.R, self.P, n)

    def limb(self, upper, lower, end, target, pole):
        """두 마디를 target에 닿게 한다. 바탕의 비틀림은 남기고 방향만 가장 짧게 돌린다."""
        root = self.P[upper]
        a, b = np.linalg.norm(head(lower) - head(upper)), np.linalg.norm(head(end) - head(lower))
        span = target - root
        reach = np.linalg.norm(span, axis=-1)
        if reach.max() > (a + b) * .9995:
            raise RuntimeError(f"{self.base.name} {end}: overreaches at frame {self.F[reach.argmax()]:.2f}, {reach.max() / (a + b):.3f}")
        line = unit(span)
        side = unit(pole - line * (pole * line).sum(-1, keepdims=True))
        along = (a * a + reach ** 2 - b * b) / (2 * reach)
        joint = root + line * along[:, None] + side * np.sqrt(np.maximum(a * a - along ** 2, 0))[:, None]
        self.R[upper] = point(self.R[upper], unit(head(lower) - head(upper)), unit(joint - root))
        self.R[lower] = point(self.R[lower], unit(head(end) - head(lower)), unit(target - joint))
        self.P[lower], self.P[end] = joint, target

    def arm(self, side, wrist, pole, hand=None, share=.5, hinge=0):
        """손목을 옮긴다. hand를 주면 손의 방향을 맞추고 비틀림의 share만큼을 아래팔이 나눠 맡는다.
        hinge는 위팔을 돌려 팔꿈치가 원래 굽는 쪽으로 굽게 하는 비율이다."""
        upper, lower, palm = (part + side for part in ("upperarm_", "lowerarm_", "hand_"))
        held = np.swapaxes(self.R[lower], -1, -2) @ self.R[palm]
        self.limb(upper, lower, palm, wrist, pole)
        if hinge:
            axis, ahead = unit(head(lower) - head(upper)), np.array((0, -1.0, 0))
            fold = np.einsum("nji,nj->ni", self.R[upper], self.P[palm] - self.P[lower])
            fold -= axis * (fold @ axis)[:, None]
            ahead = unit(ahead - axis * (ahead @ axis))
            roll = np.unwrap(np.arctan2(np.cross(ahead, fold) @ axis, fold @ ahead))
            turned = self.R[upper] @ rotvec(hinge * roll[:, None] * axis)
            self.R[upper] = turned
            down = unit(head(palm) - head(lower))
            self.R[lower] = point(turned, down, unit(self.P[palm] - self.P[lower]))
        self.R[palm] = self.R[lower] @ held if hand is None else hand
        if hand is not None:
            axis = unit(head(palm) - head(lower))
            q = [Matrix((a.T @ b).tolist()).to_quaternion() for a, b in zip(self.R[lower], self.R[palm])]
            twist = np.unwrap([2 * math.atan2(np.dot(p[1:], axis), p[0]) for p in q])
            twist -= 2 * np.pi * np.round(np.median(twist) / (2 * np.pi))
            self.R[lower] = self.R[lower] @ rotvec(share * twist[:, None] * axis)

    def legs(self, limit=.992):
        """발은 바탕 자리에 두고, 무릎이 완전히 펴지며 튀지 않게 골반을 그만큼만 낮춘다."""
        ankle = {s: self.P["foot_" + s].copy() for s in "lr"}
        knee = {s: self.P["calf_" + s] - (self.P["thigh_" + s] + ankle[s]) / 2 for s in "lr"}
        need = np.zeros(len(self.F))
        self.place()
        for s in "lr":
            full = limit * (np.linalg.norm(head("calf_" + s) - head("thigh_" + s)) + np.linalg.norm(head("foot_" + s) - head("calf_" + s)))
            span = self.P["thigh_" + s] - ankle[s]
            need = np.maximum(need, span[:, 2] - np.sqrt(np.maximum(full ** 2 - (span[:, :2] ** 2).sum(-1), 0)))
        if need.max() > 0:
            wide = 12
            loop = np.concatenate([need[:-1]] * 3)
            top = np.max([np.roll(loop, k) for k in range(-wide, wide + 1)], 0)
            window = np.hanning(2 * wide + 3)[1:-1]
            soft = np.convolve(top, window / window.sum(), "same")[len(need) - 1:2 * len(need) - 1]
            self.P["pelvis"][:, 2] -= soft[:-1].take(range(len(need)), mode="wrap")
        self.place()
        for s in "lr":
            self.limb("thigh_" + s, "calf_" + s, "foot_" + s, ankle[s], knee[s])

    def charge(self, run, body, speed=6):
        """기사 달리기(knight_run)의 몸통과 다리를 이 체형으로 옮긴다. 팔은 방향만 옮기고, 머리카락과 옷자락은 바탕 그대로 둔다."""
        R, P, clear, home = run
        long = lambda at: sum(np.linalg.norm(at(a) - at(b)) for a, b in (("thigh_l", "calf_l"), ("calf_l", "foot_l")))
        size = long(head) / long(home.__getitem__)
        floor = head("foot_l")[2] - size * home["foot_l"][2]
        for n in ("pelvis", "Abdomen", "spine_03", "neck_01", "head", *(b + s for b in ("thigh_", "calf_", "foot_", "clavicle_") for s in "lr")):
            self.R[n] = R[n].copy()
        for s in "lr":
            upper, lower, palm = (b + s for b in ("upperarm_", "lowerarm_", "hand_"))
            for n, end in ((upper, lower), (lower, palm)):
                self.R[n] = point(R[n], unit(head(end) - head(n)), unit(P[end] - P[n]))
            self.R[palm] = self.R[lower] @ np.swapaxes(R[lower], -1, -2) @ R[palm]
        hips = lambda at: (at("thigh_l") + at("thigh_r")) / 2
        self.P["pelvis"] = size * hips(P.__getitem__) + (0, 0, floor) - self.R["pelvis"] @ (hips(head) - head("pelvis"))
        groups = {g.index: g.name for g in body.vertex_groups}
        owner = [groups[max(v.groups, key=lambda g: g.weight).group] for v in body.data.vertices]
        step = speed * (self.F[1] - self.F[0]) / bpy.context.scene.render.fps
        for s in "lr":
            foot = "foot_" + s
            sole = np.array([v.co for v, o in zip(body.data.vertices, owner) if o == foot]) - head(foot)
            sole = np.einsum("nij,kj->nki", self.R[foot][:-1], sole)
            low = sole[..., 2].argmin(1)
            n = np.arange(len(low))
            ankle = size * P[foot][:-1]
            ankle[:, 2] = size * clear[s][:-1] - sole[n, low, 2]
            # 디딘 동안 땅에 닿은 점이 이동 속도로 물러나게 하고, 생긴 차이는 발이 뜬 동안 푼다.
            down = np.flatnonzero(clear[s][:-1] < .006)
            down = np.roll(down, -1 - np.diff(down).argmax()) if np.diff(down).max() > 1 else down
            roll = [0.0]
            for a, b in zip(down, down[1:]):
                roll.append(roll[-1] + step + sole[a, low[a], 1] - sole[b, low[a], 1])
            gap = roll - ankle[down, 1]
            gap -= gap.mean()
            at = down[0] + (down - down[0]) % len(low)
            free = np.arange(at[-1] + 1, at[0] + len(low))
            k = (free - at[-1]) / (at[0] + len(low) - at[-1])
            ankle[down, 1] += gap
            ankle[free % len(low), 1] += gap[-1] + (gap[0] - gap[-1]) * k * k * (3 - 2 * k)
            self.P[foot] = np.concatenate([ankle, ankle[:1]])
            for b in ("thigh_", "calf_"):
                self.P[b + s] = size * P[b + s] + (0, 0, floor)
        self.legs(.997)

    def store(self, name, loop=True, fixed=None):
        """바탕을 복사해 고친 뼈의 곡선만 바꾼다. fixed는 동작 내내 고정할 뼈의 회전이다."""
        if loop:
            for n in self.names:
                self.R[n][-1] = self.R[n][0]
            self.P["pelvis"][-1] = self.P["pelvis"][0]
        old = bpy.data.actions.get(name)
        action = self.base.copy()
        action.use_fake_user = True
        if old:
            bpy.data.actions.remove(old)
        action.name = name
        rig.animation_data.action = action
        rig.animation_data.action_slot = action.slots[0]
        gone = {f'pose.bones["{n}"].rotation_quaternion' for n in (*self.R, *(fixed or {}))} | {'pose.bones["pelvis"].location'}
        for layer in action.layers:
            for strip in layer.strips:
                for bag in strip.channelbags:
                    for curve in [c for c in bag.fcurves if c.data_path in gone]:
                        bag.fcurves.remove(curve)
        bpy.context.scene.frame_set(1)
        bake(self.R, self.P["pelvis"], self.start, self.F)
        for bone, quaternion in (fixed or {}).items():
            rig.pose.bones[bone].rotation_quaternion = quaternion
            rig.pose.bones[bone].keyframe_insert("rotation_quaternion", frame=1, group=bone)


def load_base(path, clips):
    with bpy.data.libraries.load(str(path)) as (_, into):
        into.actions = list(clips)
    return dict(zip(clips, into.actions))


def knight_clip(clip, at, mirror=False):
    """기사 동작을 at의 프레임마다 읽는다. mirror는 무기를 왼손에 드는 직업을 위해 좌우를 뒤집는다.

    쉬는 자세에서 돈 월드 회전, 관절 위치, 밑창에서 땅까지의 높이, 쉬는 자세의 관절 위치를 낸다."""
    scale = 1.8
    kinds = [getattr(bpy.data, k) for k in ("objects", "armatures", "meshes", "actions", "materials", "textures", "images", "node_groups", "shape_keys")]
    known = {i.as_pointer() for k in kinds for i in k}
    with bpy.data.libraries.load(str(Path(__file__).with_name("game") / "SolarKnight_Animated.blend")) as (_, into):
        into.objects, into.actions = ["Armature", "knight"], [clip]
    (knight, body), action = into.objects, into.actions[0]
    scene = bpy.context.scene
    scene.collection.objects.link(knight)
    knight.animation_data_create().action = action
    knight.animation_data.action_slot = action.slots[0]
    data = knight.data.bones
    names = [b.name for b in data if b.parent and not b.name.startswith((*FINGERS, "Weapon", "cape"))]
    home = {n: np.array(data[n].head_local) * scale for n in names}
    lie = {n: np.array(data[n].matrix_local.to_3x3()) for n in names}
    R, P = {n: np.empty((len(at), 3, 3)) for n in names}, {n: np.empty((len(at), 3)) for n in names}
    for i, f in enumerate(at):
        scene.frame_set(int(f), subframe=f % 1)
        for n in names:
            pose = knight.pose.bones[n]
            R[n][i] = np.array(pose.matrix.to_3x3().normalized()) @ lie[n].T
            P[n][i] = np.array(pose.head) * scale
    groups = {g.index: g.name for g in body.vertex_groups}
    owner = [groups[max(v.groups, key=lambda g: g.weight).group] for v in body.data.vertices]
    clear = {}
    for s in "lr":
        clear[s] = np.min([(P[n][:, None] + np.einsum("nij,kj->nki", R[n], np.array(
            [v.co for v, o in zip(body.data.vertices, owner) if o == n]) * scale - home[n]))[..., 2].min(1) for n in ("foot_" + s, "ball_" + s)], 0)
    bpy.data.batch_remove([i for k in kinds for i in k if i.as_pointer() not in known])
    if mirror:
        flip = np.diag((-1.0, 1, 1))
        other = lambda n: n[:-1] + {"l": "r", "r": "l"}[n[-1]] if n.endswith(("_l", "_r")) else n
        R, P = {other(n): flip @ m @ flip for n, m in R.items()}, {other(n): p * (-1, 1, 1) for n, p in P.items()}
        home, clear = {other(n): p * (-1, 1, 1) for n, p in home.items()}, {other("_" + s)[1]: h for s, h in clear.items()}
    return R, P, clear, home


def knight_run(T, mirror=False):
    """기사 달리기를 한 주기(두 걸음)로 읽는다. 0에서 왼발 디딤의 가운데가 온다. 내는 값은 knight_clip과 같다."""
    count = 200
    R, P, clear, home = knight_clip("Run", 1 + 25 * np.arange(2 * count) / count, mirror)
    # 두 주기의 가운데를 쓰면 한 주기만으로 이어진다.
    R = {n: between(m[:count], m[count:], np.full(count, .5)) for n, m in R.items()}
    P = {n: (p[:count] + p[count:]) / 2 for n, p in P.items()}
    clear = {s: (h[:count] + h[count:]) / 2 for s, h in clear.items()}
    angle = np.arange(count) / count * 2 * np.pi
    down = clear["l"] < .006
    middle = np.arctan2(np.sin(angle[down]).mean(), np.cos(angle[down]).mean()) / (2 * np.pi)
    x = ((np.asarray(T) + middle) % 1) * count
    i, k = x.astype(int) % count, x % 1
    j = (i + 1) % count
    mix = lambda v: v[i] + (v[j] - v[i]) * k.reshape(-1, *[1] * (v.ndim - 1))
    return {n: between(m[i], m[j], k) for n, m in R.items()}, {n: mix(p) for n, p in P.items()}, {s: mix(h) for s, h in clear.items()}, home


def through(keys, f):
    """프레임마다 정한 값(숫자나 벡터)을 멈칫거림 없이 잇는다. 처음과 끝에서는 멈춘다."""
    x = np.array(sorted(keys), float)
    y = np.array([keys[k] for k in sorted(keys)], float).reshape(len(x), -1)
    h, d = np.diff(x)[:, None], np.diff(y, axis=0) / np.diff(x)[:, None]
    m = np.zeros_like(y)
    m[1:-1] = (d[:-1] * h[1:] + d[1:] * h[:-1]) / (h[1:] + h[:-1])
    i = np.clip(np.searchsorted(x, f, "right") - 1, 0, len(x) - 2)
    s = np.clip((f - x[i]) / h[i, 0], 0, 1)[:, None]
    out = ((1 + 2 * s) * (1 - s) ** 2 * y[i] + s * (1 - s) ** 2 * h[i] * m[i]
           + s * s * (3 - 2 * s) * y[i + 1] + s * s * (s - 1) * h[i] * m[i + 1])
    return out[:, 0] if out.shape[1] == 1 else out


def between(a, b, k):
    """두 회전 사이를 가까운 쪽으로 돌며 잇는다."""
    return a @ rotvec(np.asarray(k)[:, None] * log(np.swapaxes(a, -1, -2) @ b))


def save():
    bpy.context.scene.frame_set(1)
    extra = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    bpy.ops.wm.save_as_mainfile(filepath=extra[0] if extra else bpy.data.filepath, compress=True)
    print("saved", bpy.data.filepath)


# ---- 자세 표로 만드는 스킬 동작 ----
def keyed(keys, f):
    """정한 값을 넘치지 않게 잇는다. 묶은 시각 (a, b)는 그동안 멈춘다."""
    flat = {t: v for k, v in keys.items() for t in (k if isinstance(k, tuple) else (k,))}
    x = np.array(sorted(flat), float)
    y = np.array([flat[k] for k in sorted(flat)], float).reshape(len(x), -1)
    h = np.diff(x)[:, None]
    d = np.diff(y, axis=0) / h
    m = np.zeros_like(y)
    same = d[:-1] * d[1:] > 0
    a, b = np.where(same, d[:-1], 1), np.where(same, d[1:], 1)
    w1, w2 = 2 * h[1:] + h[:-1], h[1:] + 2 * h[:-1]
    m[1:-1] = np.where(same, (w1 + w2) / (w1 / a + w2 / b), 0)
    i = np.clip(np.searchsorted(x, f, "right") - 1, 0, len(x) - 2)
    s = np.clip((f - x[i]) / h[i, 0], 0, 1)[:, None]
    out = ((1 + 2 * s) * (1 - s) ** 2 * y[i] + s * (1 - s) ** 2 * h[i] * m[i]
           + s * s * (3 - 2 * s) * y[i + 1] + s * s * (s - 1) * h[i] * m[i + 1])
    return out[:, 0] if out.shape[1] == 1 else out


def retime(action, frames, when):
    """시위, 화살, 손가락까지 새 시각으로 옮긴 복사본. when은 {새 프레임: 원래 프레임}이다."""
    new = action.copy()
    at = np.arange((frames - 1) * 4 + 1) / 4 + 1
    old = np.interp(at, sorted(when), [when[k] for k in sorted(when)])
    for bag in (b for layer in new.layers for strip in layer.strips for b in strip.channelbags):
        for curve in bag.fcurves:
            if len(curve.keyframe_points) < 2:
                continue
            values = [curve.evaluate(t) for t in old]
            keep = at if np.ptp(values) > 1e-6 else at[[0, -1]]
            curve.keyframe_points.clear()
            curve.keyframe_points.add(len(keep))
            curve.keyframe_points.foreach_set("co", np.stack([keep, values if len(keep) > 2 else values[:2]], -1).ravel())
            for key in curve.keyframe_points:
                key.interpolation = "LINEAR"
            curve.update()
    return new


class Stance:
    """자세 표로 만드는 한 번짜리 동작. 바탕의 첫 자세에서 시작해 같은 자세로 돌아온다. 궁수와 마법사의 skills.py가 쓴다."""

    def __init__(self, name, base, mesh):
        self.name, self.base, self.mesh = name, base, mesh
        self.pace = bpy.context.scene.render.fps / 30
        self.c = c = Layer(base)
        self.f = c.F
        self.R0 = {n: c.R[n][0].copy() for n in c.names}
        self.P0 = {n: c.P[n][0].copy() for n in c.names}

    def k(self, keys):
        return keyed(keys, self.f)

    def body(self, pelvis, hips, waist, chest, neck, face):
        """pelvis는 첫 자세에서 옮긴 거리, 나머지는 첫 자세에서 더 돈 (좌우, 앞 숙임, 오른쪽 기울기)다."""
        c = self.c
        for n in c.names:
            c.R[n] = np.repeat(self.R0[n][None], len(self.f), 0)
        c.P["pelvis"] = self.P0["pelvis"] + self.k(pelvis)
        parts = {"pelvis": (hips, ("pelvis", "hem_l", "hem_r")), "Abdomen": (waist, ("Abdomen",)), "neck_01": (neck, ("neck_01",)), "head": (face, [n for n in ("head", "hair") if n in c.names]),
                 "spine_03": (chest, ("spine_03", *(p + s for p in ("clavicle_", "upperarm_", "lowerarm_", "hand_") for s in "lr")))}
        for keys, names in parts.values():
            yaw, pitch, roll = self.k(keys).T
            c.turn(names, turn(0, pitch, roll) @ turn(yaw))

    def stand(self, right, left=None):
        """발은 (옆, 앞뒤, 높이, 좌우 회전, 뒤꿈치를 든 각도)를 첫 자세에서 더한다. 뒤꿈치를 들면 앞코가 제자리에 남는다."""
        c = self.c
        still = {1: (0, 0, 0, 0, 0), 2: (0, 0, 0, 0, 0)}
        c.place()
        feet = {}
        group = {g.index: g.name for g in self.mesh.vertex_groups}
        for s, keys in (("r", right), ("l", left or still)):
            x, y, z, yaw, heel = self.k(keys).T
            foot = "foot_" + s
            sole = np.array([v.co for v in self.mesh.data.vertices if group[max(v.groups, key=lambda g: g.weight).group] == foot]) - head(foot)
            turned = turn(yaw) @ self.R0[foot]
            across = unit(np.einsum("nij,j->ni", turned, (1, 0, 0)) * (1, 1, 0))
            c.R[foot] = rotvec(np.radians(heel)[:, None] * across) @ turned
            toe = sole[sole[:, 1] < sole[:, 1].min() + .03].mean(0)
            ankle = self.P0[foot] + np.stack([x, y, 0 * z], -1)
            ankle += (turned - c.R[foot]) @ toe
            low = lambda R: np.einsum("nij,kj->nki", R, sole)[..., 2].min(1)
            ankle[:, 2] = self.P0[foot][2] + low(self.R0[foot][None]) - low(c.R[foot]) + z
            feet[s] = ankle, turned
        # 다리가 다 펴지며 튀지 않게 골반을 모자란 만큼만 부드럽게 낮춘다.
        full = .99 * (np.linalg.norm(head("calf_l") - head("thigh_l")) + np.linalg.norm(head("foot_l") - head("calf_l")))
        need = np.max([c.P["thigh_" + s][:, 2] - a[:, 2] - np.sqrt(np.maximum(full ** 2 - ((c.P["thigh_" + s] - a)[:, :2] ** 2).sum(-1), 0)) for s, (a, _) in feet.items()] + [0 * self.f], 0)
        wide = round(8 * self.pace)
        top = np.max([np.pad(need, wide * 2, "edge")[k:k + len(need) + 2 * wide] for k in range(2 * wide + 1)], 0)
        window = np.hanning(2 * wide + 3)[1:-1]
        c.P["pelvis"][:, 2] -= np.convolve(top, window / window.sum(), "valid") * np.clip(np.minimum(self.f - 1, self.f[-1] - self.f) / 2, 0, 1)
        c.place()
        for s, (ankle, turned) in feet.items():
            foot = "foot_" + s
            knee = unit(np.einsum("nij,j->ni", c.R["pelvis"], (0, -1, 0)) + 1.4 * np.einsum("nij,j->ni", turned, (0, -1, 0)))
            made = leg(s, c.P["thigh_" + s], ankle, knee)
            c.P["calf_" + s], c.P[foot] = made[0], ankle
            for n, end, R in (("thigh_" + s, "calf_" + s, made[1]), ("calf_" + s, foot, made[2])):
                c.R[n] = point(R @ R[0].T @ self.R0[n], unit(head(end) - head(n)), unit(c.P[end] - c.P[n]))

    def store(self):
        """처음과 끝을 바탕의 첫 자세에 정확히 맞춰 저장한다."""
        c = self.c
        for n in c.names:
            off = c.R[n][0].T @ self.R0[n]
            near = np.clip(1 - (self.f - 1) / (5 * self.pace), 0, 1) + np.clip(1 - (self.f[-1] - self.f) / (5 * self.pace), 0, 1)
            c.R[n] = between(c.R[n], c.R[n] @ off, near)
        c.store(self.name)
        bpy.data.actions.remove(self.base)
