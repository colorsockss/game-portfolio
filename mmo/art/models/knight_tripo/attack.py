"""기사 기본 공격(Attack)을 키포즈와 궤적 최적화로 만든다. 아래 표의 단위는 m와 도, 시각은 30fps 프레임(1 = 0초)이다.

  Blender -b SolarKnight_Animated.blend --python attack.py            # 결과를 같은 파일에 저장한다
  Blender -b SolarKnight_Animated.blend --python attack.py -- <경로>  # 다른 파일에 저장한다

앞은 -Y, 기사의 오른쪽은 -X다. 몸통과 발은 키포즈를 잇고, 두 팔은 손과 검끝이 지날 곳을 조건으로 각가속도가 가장 작은 관절 궤적을 푼다.
시작과 끝 자세는 지금 있는 Attack의 첫 자세를 그대로 써서 대기·연속 공격과의 연결을 유지한다.
"""
import math
import sys
from pathlib import Path

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from motion import CAPE, SCALE, bake, bones, first_pose, head, left_fist, leg, log, place, point, replace, rig, rotvec, swing_cape, turn, unit

FRAMES, PARTS = 31, 4
F = np.arange((FRAMES - 1) * PARTS + 1) / PARTS + 1
N = len(F)

# 프레임: (골반 x, y, z의 시작 자세 대비 이동, 좌우 회전(+ = 왼쪽), 앞 숙임, 옆 기울기(+ = 오른쪽 어깨가 내려감))
PELVIS = {
    1: (0, 0, 0, 0, 0, 0), 4.5: (.03, .035, -.03, -14, -2, -1), 9: (.045, .055, -.055, -32, -3, -2),
    11: (.045, .02, -.065, -27, 0, -1), 13: (.01, -.15, -.095, -2, 5, 1), 14: (-.005, -.215, -.125, 14, 7, 2),
    15.5: (-.02, -.275, -.16, 32, 9, 3), 17.5: (-.03, -.30, -.175, 40, 9, 3), 21: (-.03, -.285, -.165, 38, 8, 3),
    26: (.005, -.12, -.075, 15, 3, 1), 29.4: (0, 0, 0, 0, 0, 0), 31: (0, 0, 0, 0, 0, 0),
}
# 가슴과 머리는 월드 기준 회전이다. 골반이 먼저 풀리고 가슴이 약 한 프레임 뒤에 따라간다. 시선은 목표에 남긴다.
CHEST = {
    1: (0, 0, 0), 4.5: (-26, -3, -4), 9: (-60, -7, -7), 11.2: (-58, -4, -6), 13: (-24, 9, 0), 14: (6, 16, 4),
    15.5: (42, 24, 9), 17.5: (56, 27, 11), 21: (52, 25, 10), 26: (20, 10, 4), 29.4: (0, 0, 0), 31: (0, 0, 0),
}
HEAD = {
    1: (0, 0, 0), 9: (-12, 3, -2), 12: (-8, 6, -1), 14: (4, 11, 2), 17.5: (16, 12, 4), 21: (14, 11, 3), 26: (4, 5, 1), 29.4: (0, 0, 0), 31: (0, 0, 0),
}
# 오른발: 시작 자세 대비 앞(+)으로 디딘 거리, 발목 높이, 앞코 들림.
STEP = {
    1: (0, 0, 0), 7.8: (0, 0, 0), 9.3: (.03, .075, -16), 11: (.20, .135, -4), 12.7: (.44, .085, 15), 14: (.52, .0, 8), 14.8: (.52, 0, 0),
    23.3: (.52, 0, 0), 24.6: (.44, .045, -14), 26.5: (.13, .07, -4), 28.2: (0, 0, 0), 31: (0, 0, 0),
}
# 왼발은 앞꿈치를 축으로 뒤꿈치만 들고 돌린다: 뒤꿈치 들림, 좌우 회전.
PIVOT = {
    1: (0, 0), 10.5: (0, 0), 13.5: (17, 8), 15.5: (33, 16), 17.5: (37, 18), 21: (35, 18), 26: (13, 7), 29: (0, 0), 31: (0, 0),
}
# 오른손목과 검의 방향(크기는 무시한다), 가중치. None은 그 조건을 두지 않는다.
# 꼭대기(10.8)부터 버티기(19)까지 검의 방향은 한 평면에 가깝게 둔다. 벗어나면 날을 맞추느라 벨 때 팔이 돈다.
SWORD = [
    (4, (-.43, -.06, 1.14), (-.84, -.44, .30), 0.7),
    (6.5, (-.42, .16, 1.50), (-.55, .10, .83), 0.5),
    (9, (-.19, .28, 1.65), (-.12, .23, .96), 1),
    (10.8, (-.28, .14, 1.64), (-.69, .69, .22), 1),
    (12.7, (-.55, -.49, 1.69), (-.84, .27, .47), 0.41),
    (14.15, (-.14, -1.00, 1.25), (-.06, -.98, .38), 1.5),
    (15.2, (.12, -.81, .97), (.67, -.72, -.20), 0.77),
    (17, (.41, -.67, .60), (.82, -.39, -.41), 0.6),
    (19, (.33, -.83, .67), (.91, -.15, -.39), 1),
    (21.5, (.29, -.66, .80), (1.32, -.13, -.47), 1),
    (25.2, (.03, -.60, .93), (.42, -.82, -.38), 0.8),
    (28, (-.24, -.32, .97), (-.28, -.86, -.42), 0.6),
]
ROLL_R, ROLL_L = (-60, 72), (-60, 72)  # 위팔이 제 축으로 돌 수 있는 범위(도)
# 오른쪽 아래팔의 비틀림(도). 날을 돌리는 일을 준비 동작 전체에 나눠, 꼭대기에서 팔이 갑자기 구르지 않게 한다.
FOREARM = {1: (-18,), 3: (-18,), 10.5: (60,), 21: (62,), 29: (-18,), 31: (-18,)}
ROLL = 20  # 왼쪽 아래팔의 비틀림(도)
# 왼손은 준비할 때 가슴 앞에서 목표를 겨누고, 벨 때 팔꿈치부터 옆구리로 당겨 몸통의 회전을 받는다.
OFFHAND = [
    (5, (.27, -.40, 1.14), 1), (9, (.17, -.52, 1.23), 1), (11.2, (.18, -.58, 1.23), 1), (13.9, (.35, -.47, 1.10), .7),
    (16.6, (.39, -.23, 1.04), 1), (21, (.40, -.20, 1.03), 1), (26, (.38, -.17, 1.02), .7),
]
EDGE = (12.3, 15.4)  # 칼날이 검끝의 진행 방향과 나란해야 하는 구간
# 벨 때의 칼날 면을 앞뒤로 이어 가는 세기. 검을 들 때 이미 벨 면에 날을 맞추고, 벤 뒤에는 거둘 때까지 팔을 되감지 않는다.
PLANE = {1: (0,), 4: (0,), 10: (.3,), 14: (.5,), 21: (.5,), 26: (0,), 31: (0,)}

gear = bpy.data.objects["Weapon_Sword"]
scene = bpy.context.scene


def curve(keys, soften=.55):
    """단조 3차 보간. 키에서 넘치지 않고, 살짝 뭉개서 가속도가 끊기지 않게 한다."""
    x = np.array(sorted(keys), float)
    y = np.array([keys[k] for k in sorted(keys)], float)
    h, d = np.diff(x)[:, None], np.diff(y, axis=0) / np.diff(x)[:, None]
    m = np.zeros_like(y)
    w1, w2 = 2 * h[1:] + h[:-1], h[1:] + 2 * h[:-1]
    same = d[:-1] * d[1:] > 0
    m[1:-1] = np.where(same, (w1 + w2) / (w1 / np.where(same, d[:-1], 1) + w2 / np.where(same, d[1:], 1)), 0)
    pad = 8
    t = np.clip(np.arange(-pad, N + pad) / PARTS + 1, 1, FRAMES)
    i = np.clip(np.searchsorted(x, t, "right") - 1, 0, len(x) - 2)
    s = ((t - x[i]) / h[i, 0])[:, None]
    out = ((1 + 2 * s) * (1 - s) ** 2 * y[i] + s * (1 - s) ** 2 * h[i] * m[i]
           + s * s * (3 - 2 * s) * y[i + 1] + s * s * (s - 1) * h[i] * m[i + 1])
    kernel = np.exp(-.5 * (np.arange(-pad, pad + 1) / (soften * PARTS)) ** 2)
    smooth = np.stack([np.convolve(c, kernel / kernel.sum(), "valid") for c in out.T], -1)
    raw = out[pad:-pad]
    # 양 끝은 뭉개지 않아야 시작 자세와 정확히 같다.
    inside = np.clip(np.minimum(F - 1, FRAMES - F) / 2, 0, 1)[:, None]
    return raw + (smooth - raw) * inside


# 지금 동작의 첫 자세. turned = 쉬는 자세에서 돈 월드 회전, at = 관절 위치(m).
start = first_pose("Attack")
start_basis, turned, at = start
vertices = gear.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices
blade = {i: turned["hand_r"].T @ (np.array(vertices[i].co) * SCALE - at["hand_r"]) for i in (12, 19, 60, 61)}

# ---- 몸통 ----
R, P = {}, {}  # 샘플마다의 월드 회전(쉬는 자세 기준)과 관절 위치
track = curve(PELVIS)
R["pelvis"] = turn(*track[:, 3:].T) @ turned["pelvis"]
P["pelvis"] = at["pelvis"] + track[:, :3]
chest = curve(CHEST)
R["spine_03"] = turn(*chest.T) @ turned["spine_03"]
R["Abdomen"] = turn(*((track[:, 3:] + chest) / 2).T) @ turned["Abdomen"]
look = curve(HEAD)
R["head"] = turn(*look.T) @ turned["head"]
R["neck_01"] = turn(*((look + chest) / 2).T) @ turned["neck_01"]
# 견갑은 팔을 들 때 올라가고 뻗을 때 앞으로 나온다.
raise_r = curve({1: (0, 0), 9: (15, -9), 11: (15, -8), 14: (1, 15), 17: (-3, 17), 21: (-3, 15), 28: (0, 0), 31: (0, 0)})
R["clavicle_r"] = R["spine_03"] @ turned["spine_03"].T @ turn(raise_r[:, 1], 0, -raise_r[:, 0]) @ turned["clavicle_r"]
raise_l = curve({1: (0, 0), 9: (3, 9), 11.2: (3, 9), 16: (4, -13), 21: (3, -12), 28: (0, 0), 31: (0, 0)})
R["clavicle_l"] = R["spine_03"] @ turned["spine_03"].T @ turn(-raise_l[:, 1], 0, raise_l[:, 0]) @ turned["clavicle_l"]


for bone in ("Abdomen", "spine_03", "neck_01", "head", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r"):
    place(R, P, bone)


# ---- 팔 ----
class Arm:
    """어깨 3, 팔꿈치 굽힘, 아래팔 비틀림, 손목 2 자유도. 비틀림은 아래팔과 손목이 반씩 나눈다."""

    def __init__(self, side, roll):
        self.side, self.roll = side, roll
        self.upper = head("lowerarm_" + side) - head("upperarm_" + side)
        self.fore = head("hand_" + side) - head("lowerarm_" + side)
        self.along = unit(self.fore)
        self.hinge = unit(np.cross(self.upper, self.fore))
        self.bent = math.acos(unit(self.upper) @ self.along)
        self.swing = np.stack([unit(np.cross(self.along, (0, 1, 0)))] * 2)
        self.swing[1] = np.cross(self.along, self.swing[0])
        self.palm = unit(head("middle_01_" + side) - head("hand_" + side))
        self.base, self.origin = R["clavicle_" + side], P["upperarm_" + side]

    def fk(self, q, x, base, origin):
        """x = 굽힘, 비틀림, 손목 2"""
        upper = base @ q
        elbow = origin + upper @ self.upper
        bend = upper @ rotvec(x[:, :1] * self.hinge)
        half = rotvec(x[:, 1:2] / 2 * self.along)
        lower = bend @ half
        wrist = elbow + bend @ self.fore
        hand = lower @ half @ rotvec(x[:, 2:] @ self.swing)
        return upper, lower, hand, elbow, wrist

    def spin(self, q):
        """위팔이 제 축으로 돈 각도(도)"""
        about = np.stack([q[:, 2, 1] - q[:, 1, 2], q[:, 0, 2] - q[:, 2, 0], q[:, 1, 0] - q[:, 0, 1]], -1) @ unit(self.upper)
        return np.degrees(2 * np.arctan2(about, 1 + np.trace(q, axis1=1, axis2=2)))

    def limits(self, q, x, hand, bend_axis):
        flex = np.degrees(x[:, 0] + self.bent)
        wrist = np.degrees(np.arccos(np.clip(((hand @ self.palm) * bend_axis).sum(-1), -1, 1)))
        twist = np.degrees(x[:, 1])
        # 위팔 비틀림을 막지 않으면 손과 검끝이 맞아도 어깨가 한 바퀴 감긴다.
        spin = self.spin(q)
        over = lambda v: np.maximum(v, 0)
        return np.stack([over(8 - flex), over(flex - 128), over(np.abs(twist) - 75), over(wrist - 27),
                         over(self.roll[0] - spin), over(spin - self.roll[1])], -1) * .9

    def solve(self, aims, pole, edge=None, roll=0, elbow_pull=.12):
        """aims: (샘플 번호, 손목 위치, 방향 또는 None, 가중치). 방향은 검끝으로 잰다."""
        def residual(q, x, base, origin, index, travel):
            upper, lower, hand, elbow, wrist = self.fk(q, x, base, origin)
            out = [self.limits(q, x, hand, unit(wrist - elbow)), x[:, 2:] * .12, (x[:, 1:2] - np.radians(roll)[index, None]) * .6]
            # 팔꿈치가 몸 안쪽이나 위로 뒤집히지 않게 약하게 당긴다.
            out.append((1 - np.einsum("ij,ij->i", unit(elbow - origin), pole[index]))[:, None] * elbow_pull)
            goal = np.zeros((len(x), 6))
            for sample, where, axis, weight in aims:
                k = np.flatnonzero(index == sample)
                goal[k, :3] = (wrist[k] - where) * 30 * weight
                if axis is not None:
                    tip = hand[k] @ (blade[61] - blade[60])
                    goal[k, 3:] = (unit(tip) - axis) * 22 * weight
            out.append(goal)
            if travel is not None:
                flat = unit(np.cross(blade[19] - blade[12], blade[61] - blade[60]))
                out.append((np.einsum("nij,j->ni", hand, flat) * travel[index]).sum(-1, keepdims=True) * 40)
            return np.concatenate(out, -1)

        # 키마다 앞의 답에서 시작해 자세를 풀고 그 사이를 이어 초깃값으로 쓴다.
        q, x = np.eye(3)[None], np.zeros((1, 4))
        poses = []
        for aim in aims:
            i = np.array([aim[0]])
            for _ in range(80):
                q, x = self.step(q, x, lambda a, b: residual(a, b, self.base[i], self.origin[i], i, None), 0)
            poses.append((aim[0], q[0], x[0]))
        poses[-1] = (N - 1, *poses[0][1:])  # 끝은 시작과 같은 자세다
        q, x = np.empty((N, 3, 3)), np.empty((N, 4))
        for (i, qa, xa), (j, qb, xb) in zip(poses, poses[1:]):
            s = np.linspace(0, 1, j - i + 1)
            q[i:j + 1] = qa @ rotvec(s[:, None] * log(qa.T @ qb))
            x[i:j + 1] = xa + s[:, None] * (xb - xa)
        everything, course, plane = np.arange(N), np.zeros((N, 3)), curve(PLANE)
        for sweep in range(90):
            travel = None
            if edge and sweep > 60:
                travel = course
            elif edge and sweep > 15:
                _, _, hand, _, wrist = self.fk(q, x, self.base, self.origin)
                axis = unit(hand @ (blade[61] - blade[60]))
                move = np.gradient(wrist + hand @ blade[61], axis=0)
                move -= axis * (move * axis).sum(-1, keepdims=True)
                gate = np.clip(np.minimum(F - edge[0] + .7, edge[1] + .7 - F) / .7, 0, 1)
                # 느린 구간은 방향이 흔들리므로 빠를수록 크게 반영하고, 마지막에는 방향을 고정해 수렴시킨다.
                want = move / np.linalg.norm(move, axis=-1).max() * gate[:, None]
                # 구간 밖에서는 타격 순간의 칼날 면을 검의 방향을 따라 비틀지 않고 옮겨 목표로 삼는다.
                face = hand @ unit(np.cross(blade[19] - blade[12], blade[61] - blade[60]))
                hit = sample(13.9)
                for i in [*range(hit + 1, N), *range(hit - 1, -1, -1)]:
                    near = face[i - 1 if i > hit else i + 1]
                    face[i] = unit(near - axis[i] * (near @ axis[i]))
                want += np.cross(axis, face) * plane * (1 - gate[:, None])
                course = course * .6 + want * .4
                travel = course
            q, x = self.step(q, x, lambda a, b: residual(a, b, self.base, self.origin, everything, travel), 1)
        # 마지막 두 프레임에는 대기로 섞이므로 그 전에 시작 자세로 완전히 멈춘다.
        s = np.clip((F - 27) / 3.2, 0, 1)
        s = s * s * (3 - 2 * s)
        q = q @ rotvec(s[:, None] * log(np.swapaxes(q, -1, -2) @ q[-1]))
        spin = self.spin(q)
        if spin.min() < self.roll[0] - 3 or spin.max() > self.roll[1] + 3:
            raise RuntimeError(f"upper arm {self.side} twists {spin.min():.0f}..{spin.max():.0f} deg, limit {self.roll}")
        return q, x + s[:, None] * (x[-1] - x)

    def step(self, q, x, residual, smooth):
        """가우스-뉴턴 한 번. 자세 조건은 샘플마다 따로라 수치 미분 7번이면 되고, 매끄러움은 이웃 샘플의 차분이다."""
        n, eps = len(x), 1e-5
        r = residual(q, x)
        J = np.empty((n, r.shape[1], 7))
        for k in range(7):
            d = np.zeros((n, 7))
            d[:, k] = eps
            J[:, :, k] = (residual(q @ rotvec(d[:, :3]), x + d[:, 3:]) - r) / eps
        H = np.zeros((n * 7, n * 7))
        g = np.zeros(n * 7)
        for i in range(n):
            s = slice(i * 7, i * 7 + 7)
            H[s, s] += J[i].T @ J[i] + np.eye(7) * (1e-3 if smooth else 1e-2)
            g[s] += J[i].T @ r[i]
        if smooth:
            # 첫 자세와 끝 자세는 멈춘 채 이어진다. 끝을 한 번씩 되풀이해 속도를 0으로 둔다.
            speed = np.concatenate([log(np.swapaxes(q[:-1], -1, -2) @ q[1:]), np.diff(x, axis=0)], -1)
            speed = np.concatenate([np.zeros((1, 7)), speed, np.zeros((1, 7))])
            D = np.zeros((n + 1, n))
            D[np.arange(1, n), np.arange(1, n)] = 1
            D[np.arange(1, n), np.arange(n - 1)] = -1
            A = np.diff(D, axis=0)
            weight = 14.0 * np.array([1, 1, 1, .8, .7, .8, .8])
            for k in range(7):
                a = np.diff(speed[:, k])
                s = slice(k, None, 7)
                H[s, s] += weight[k] ** 2 * A.T @ A
                g[s] += weight[k] ** 2 * A.T @ a
            for i in (0, n - 1):
                H[np.arange(i * 7, i * 7 + 7), np.arange(i * 7, i * 7 + 7)] += 1e9
        d = np.linalg.solve(H, -g).reshape(n, 7)
        d *= np.minimum(1, .35 / np.maximum(np.abs(d).max(-1, keepdims=True), 1e-9)) if not smooth else min(1, .3 / np.abs(d).max())
        return q @ rotvec(d[:, :3]), x + d[:, 3:]


def sample(frame):
    return int(round((frame - 1) * PARTS))


axis = lambda v: unit(np.array(v, float))
side_of = lambda x, y, z: np.einsum("nij,j->ni", R["spine_03"], axis((x, y, z)))
right, left = Arm("r", ROLL_R), Arm("l", ROLL_L)
guard = (at["hand_r"], unit(turned["hand_r"] @ (blade[61] - blade[60])), 3)
aims = [(0, *guard)] + [(sample(f), np.array(p), axis(d), w) for f, p, d, w in SWORD] + [(N - 1, *guard)]
q, x = right.solve(aims, side_of(-.75, .35, -.55), EDGE, curve(FOREARM)[:, 0])
R["upperarm_r"], R["lowerarm_r"], R["hand_r"], P["lowerarm_r"], P["hand_r"] = right.fk(q, x, right.base, right.origin)
# 벤 뒤에 날이 검축으로 도는 속도(도/프레임). 크면 다 내리친 팔이 되감기는 것처럼 보인다.
turning = log(R["hand_r"][1:] @ np.swapaxes(R["hand_r"][:-1], -1, -2))
turning = np.degrees((turning * unit(R["hand_r"][1:] @ (blade[61] - blade[60]))).sum(-1)) * PARTS
turning = np.abs(turning[sample(14.5):sample(21)]).max()
if turning > 10:
    raise RuntimeError(f"blade rolls {turning:.0f} deg per frame after the hit, limit 10")
relaxed = (at["hand_l"], None, 3)
aims = [(0, *relaxed)] + [(sample(f), np.array(p), None, w) for f, p, w in OFFHAND] + [(N - 1, *relaxed)]
# 준비할 때 손바닥이 위로 뒤집히지 않게 아래팔을 안으로 돌린다.
clench = curve({1: (0,), 5: (1,), 26: (1,), 30: (0,), 31: (0,)})[:, 0]
q, x = left.solve(aims, side_of(.5, .45, -.9), roll=ROLL * clench, elbow_pull=.5)
R["upperarm_l"], R["lowerarm_l"], R["hand_l"], P["lowerarm_l"], P["hand_l"] = left.fk(q, x, left.base, left.origin)

# ---- 다리 ----
step, pivot = curve(STEP, .3), curve(PIVOT, .4)
for side in ("l", "r"):
    place(R, P, "thigh_" + side)
    foot, ball = "foot_" + side, "ball_" + side
    lever = turned[foot].T @ (at[ball] - at[foot])
    if side == "l":
        R[foot] = turn(pivot[:, 1], pivot[:, 0]) @ turned[foot]
        R[ball] = turn(pivot[:, 1]) @ turned[ball]
        P[ball] = np.repeat(at[ball][None], N, 0)
        ankle = P[ball] - R[foot] @ lever
    else:
        R[foot] = turn(np.zeros(N), -step[:, 2]) @ turned[foot]
        R[ball] = turn(np.zeros(N), -np.maximum(step[:, 2], 0)) @ turned[ball]
        # 앞코를 들고 디딜 때 뒤꿈치가, 뒤꿈치를 들고 뗄 때 앞꿈치가 땅에 남도록 발목을 올린다.
        ankle = at[foot] + np.stack([np.zeros(N), -step[:, 0], step[:, 1]], -1)
    thigh, shin = "thigh_" + side, "calf_" + side
    # 무릎은 골반과 발끝이 향하는 방향의 중간을 본다.
    pole = unit(R["pelvis"] @ np.array((0, -1, 0)) + 1.6 * R[foot] @ turned[foot].T @ unit(np.array((*(at[ball] - at[foot])[:2], 0))))
    P[foot] = ankle
    P[shin], *made_leg = leg(side, P[thigh], ankle, pole)
    for bone, made in zip((thigh, shin), made_leg):
        # 첫 자세의 다리 비틀림과 차이를 전 구간에 고르게 남겨 시작 자세를 지킨다.
        R[bone] = made @ made[0].T @ turned[bone] if np.degrees(np.linalg.norm(log(made[0].T @ turned[bone]))) < 1 else made

# ---- 망토: 어깨에 매달린 네 마디를 중력, 공기 저항, 천의 뻣뻣함으로 흔든다 ----
joints = np.array([at[c] for c in CAPE] + [np.array(rig.pose.bones[CAPE[-1]].tail) * SCALE])
anchor = P["spine_03"] + R["spine_03"] @ (turned["spine_03"].T @ (joints[0] - at["spine_03"]))
facing = turn(.55 * chest[:, 0] + .45 * track[:, 3])
flow, shape = swing_cape(anchor, facing, chest[:, 1], joints, PARTS)
# 양 끝에서는 첫 자세로 모은다.
ease = np.clip(np.minimum((F - 1) / 3, (FRAMES - F) / 5), 0, 1)
ease = (ease * ease * (3 - 2 * ease))[:, None]
for m, name in enumerate(CAPE):
    R[name] = point(facing @ turned[name], turned[name].T @ shape[m], unit(flow[:, m] * ease + shape[m] * (1 - ease)))

# ---- 굽기 ----
replace("Attack")
fist = left_fist(start_basis)
for pb in rig.pose.bones:
    pb.matrix_basis = start_basis[pb.name]
    if pb.name in fist:
        # 왼손은 오른손의 쥔 모양을 뒤집어 60%만 말아 쥔다.
        for n in range(0, N, PARTS):
            pb.rotation_quaternion = start_basis[pb.name].to_quaternion().slerp(fist[pb.name], .6 * clench[n])
            pb.keyframe_insert("rotation_quaternion", frame=float(F[n]), group=pb.name)
        for path in ("location", "scale"):
            pb.keyframe_insert(path, frame=1, group=pb.name)
    elif pb.name not in R:
        for path in ("location", "rotation_quaternion", "scale"):
            pb.keyframe_insert(path, frame=1, group=pb.name)
bake(R, P["pelvis"], start, F)
scene.frame_set(1)
extra = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
bpy.ops.wm.save_as_mainfile(filepath=extra[0] if extra else bpy.data.filepath, compress=True)
print("[attack] saved", bpy.data.filepath)
