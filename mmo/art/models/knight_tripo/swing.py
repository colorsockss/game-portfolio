"""휘두르기 동작의 공용 풀이. attack.py와 skills.py의 표를 받아 한 번 재생하는 동작을 만든다.

몸통과 발은 키포즈를 잇고, 두 팔은 손과 검끝이 지날 곳을 조건으로 각가속도가 가장 작은 관절 궤적을 푼다.
단위는 m와 도, 시각은 30fps 프레임(1 = 0초)이다. 앞은 -Y, 기사의 오른쪽은 -X다.
"""
import math

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

from motion import bones, CAPE, FINGERS, SCALE, bake, between, first_pose, head, left_fist, leg, log, place, point, replace, rest, rig, rotvec, swing_cape, turn, unit

PARTS = 4
HILT = "LowDrive"  # 첫 자세에서 두 손이 자루를 쥐고 있는 동작. 왼손의 쥔 모양과 방향을 빌린다.
# 양손 파지에서 손목부터 잰 장갑 안쪽의 중심과 두 손의 간격(m). export_characters.py의 check_two_hands와 같다.
GRIP_R, GRIP_L, GRIP_GAP = np.array((-.0039, -.0627, -.1134)), np.array((-.0181, -.0097, -.1031)), .105  # 왼손은 굵은 자루 끝을 감싸므로 손바닥을 12mm 비킨다.


STARTS = np.radians([(spin, twist) for spin in (0, -50, 50) for twist in (0, -90, -45, 45, 90)])


def axis(v):
    return unit(np.array(v, float))


def settle_arm(R, P, start, side, wrist, pole, blade=None, flat=None):
    """팔 하나를 손목 위치에서 거꾸로 푼다. 손목을 wrist에 두고 팔꿈치는 pole 쪽으로 굽힌다. blade와 flat을 주면 검의 방향과 넓은 면이 볼 쪽도 맞춘다.
    wrist, pole, blade, flat은 하나이거나 시각마다 하나다."""
    count = len(P["pelvis"])
    wrist, pole, blade, flat = (None if v is None else np.broadcast_to(np.asarray(v, float), (count, 3)) for v in (wrist, pole, blade, flat))
    pole, blade, flat = (None if v is None else unit(v) for v in (pole, blade, flat))
    arm = Arm(type("Still", (), {"R": R, "P": P, "N": count}), side, (-75, 80))
    gear = bpy.data.objects["Weapon_Sword"].evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices
    corner = {i: start[1]["hand_r"].T @ (np.array(gear[i].co) * SCALE - start[2]["hand_r"]) for i in (12, 19, 60, 61)}
    long = unit(corner[61] - corner[60])
    face = unit(np.cross(corner[19] - corner[12], long))

    def residual(state):
        q, x = state[0]
        upper, _, hand, elbow, end = arm.fk(q, x, arm.base[:len(x)], arm.origin[:len(x)])
        at = slice(None) if len(x) == count and not first else slice(0, 1)
        out = [arm.limits(q, x, upper, hand, unit(end - elbow)), (end - wrist[at]) * 60, x[:, 1:] * (.1, .12, .12), (1 - (unit(elbow - arm.origin[:len(x)]) * pole[at]).sum(-1))[:, None] * .5]
        if blade is not None:
            look = hand @ face
            out += [(hand @ long - blade[at]) * 22, (look - flat[at] * np.sign((look * flat[at]).sum(-1))[:, None]) * 16]
        return np.concatenate(out, -1)

    first = False
    # 팔을 여러 각도로 비튼 자세에서 시작해 가장 잘 맞는 답을 고르고, 그 답에서 모든 샘플을 푼다.
    state = [(rotvec(STARTS[:, :1] * unit(arm.upper)), STARTS[:, 1:] * (0, 1, 0, 0))]
    base, origin, first = arm.base, arm.origin, True
    arm.base, arm.origin = np.repeat(base[:1], len(STARTS), 0), np.repeat(origin[:1], len(STARTS), 0)
    for _ in range(80):
        state = arm.step(state, residual, 0)
    best = np.argmin((residual(state) ** 2).sum(-1))
    arm.base, arm.origin, first = base, origin, False
    state = [tuple(np.repeat(part[best:best + 1], count, 0) for part in state[0])]
    for _ in range(30):
        state = arm.step(state, residual, 0)
    q, x = state[0]
    R["upperarm_" + side], R["lowerarm_" + side], R["hand_" + side], P["lowerarm_" + side], P["hand_" + side] = arm.fk(q, x, base, origin)
    flex = np.degrees(x[:, 0] + arm.bent)
    print(f"[arm {side}] wrist off {np.linalg.norm(P['hand_' + side] - wrist, axis=-1).max() * 1000:.1f} mm, elbow {flex.min():.0f}..{flex.max():.0f}, twist {np.degrees(x[:, 1]).min():.0f}..{np.degrees(x[:, 1]).max():.0f}, wrist {np.degrees(np.abs(x[:, 2:])).max(0).round()}, upper roll {arm.spin(q).min():.0f}..{arm.spin(q).max():.0f}")
    if blade is not None:
        off = np.degrees(np.arccos(np.clip(((R["hand_r"] @ long) * blade).sum(-1), -1, 1)))
        print(f"[arm r] blade off {off.max():.1f} deg, flat off {np.degrees(np.arccos(np.clip(np.abs(((R['hand_r'] @ face) * flat).sum(-1)), 0, 1))).max():.1f} deg")


SLIP = 1  # 왼손이 자루에 다가가고 물러나는 시간(프레임)


def opened(name):
    """쥐기 직전의 편 손가락. 엄지는 자루가 손바닥으로 들어오게 40도 벌린다."""
    rest = bones[name].matrix_local.to_quaternion()
    return rest.inverted() @ Quaternion((-1, 0, 0), math.radians(40)) @ rest if name.startswith("thumb_01") else Quaternion()


class Swing:
    """동작 하나. R = 샘플마다의 월드 회전(쉬는 자세 기준), P = 관절 위치."""

    def __init__(self, name, frames, source=None, spin=None, both=None, about=(0, 0), plant=None):
        """both = (처음, 끝): 그 프레임 동안 왼손도 자루를 쥔다. 앞뒤로는 시작 자세에서 와서 돌아간다.
        about = (앞, 바깥): 돌기 전에 왼발을 옮겨 디딘 거리. 그 앞꿈치를 축으로 돈다. plant = (처음, 끝): 도는 좌표에 적은 골반과 내딛는 발을 월드에 적은 자리로 옮겨 가는 구간. 다 돌기 전에 디딘 발이 몸과 함께 돌지 않게 한다."""
        self.name, self.frames, self.source, self.both = name, frames, source or name, both
        self.F = np.arange((frames - 1) * PARTS + 1) / PARTS + 1
        self.N = len(self.F)
        gear = bpy.data.objects["Weapon_Sword"]
        corner = lambda i: np.array(gear.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices[i].co) * SCALE
        if both:
            basis, turned, _ = first_pose(HILT, True)
            self.hilt_l = turned["hand_l"].T @ unit(corner(61) - corner(60))
            self.fist = {n: m.to_quaternion() for n, m in basis.items() if n.endswith("_l") and n.startswith(FINGERS)}
            # 빌린 손은 가는 자루를 쥔 모양이다. 굵은 자루 끝에 맞춰 손가락을 펴고 엄지를 비킨다.
            for finger, q in self.fist.items():
                if not finger.startswith("thumb"):
                    self.fist[finger] = Quaternion().slerp(q, .65)
            self.fist["thumb_01_l"] = Quaternion(Vector(rest("thumb_01_l").T[:, 0]), math.radians(-12)) @ self.fist["thumb_01_l"]
        self.start = first_pose(self.source)
        self.basis, self.turned, self.at = self.start
        self.hang = np.array([self.at[c] for c in CAPE] + [np.array(rig.pose.bones[CAPE[-1]].tail) * SCALE])
        # 대기는 이 풀이로 만든 자세가 아니다. 손과 검뿐 아니라 팔꿈치와 무릎, 뼈의 비틀림까지 맞춰야 이어지는 순간에 갑옷이 돌지 않는다.
        self.pin = self.source == "Idle"
        self.blade = {i: self.turned["hand_r"].T @ (corner(i) - self.at["hand_r"]) for i in (12, 19, 60, 61)}
        self.R, self.P = {}, {}
        # 오른손 뼈에서 잰 검의 자리. 자루를 고쳐 쥐면 샘플마다 다르다.
        self.blades, self.held = {i: np.repeat(b[None], self.N, 0) for i, b in self.blade.items()}, {}
        # 온몸이 왼발 앞꿈치를 축으로 도는 각도(도). 나머지 표는 함께 도는 좌표에서 적는다.
        self.whirl = None if spin is None else turn(self.curve({k: (v,) for k, v in spin.items()})[:, 0])
        self.center = self.at["ball_l"] + (about[1], -about[0], 0)
        s = np.zeros(self.N) if plant is None else np.clip((self.F - plant[0]) / (plant[1] - plant[0]), 0, 1)
        self.planted = s * s * (3 - 2 * s)

    def fist_grip(self, source, keys, roll=0, loosen=1):
        """keys(0~1)만큼 자루를 source의 첫 자세처럼 손바닥과 직각에 가깝게 고쳐 쥔다. 한 손의 비스듬한 파지로 검을 세우거나 뒤로 넘기면 손목이 꺾이거나 검이 아래팔과 한 줄로 뻗는다.
        roll은 그때 검을 자루 축으로 돌려 넓은 면이 보이게 하는 각도, loosen은 자루가 손안에서 도는 동안 손가락을 푸는 정도다. sword보다 먼저 부른다."""
        amount = np.clip(self.curve(keys)[:, 0], 0, 1)
        # 손가락은 자루보다 조금 먼저 풀리고 조금 늦게 쥔다.
        window = np.lib.stride_tricks.sliding_window_view
        loose = window(np.pad(np.clip(np.abs(np.gradient(amount)) * PARTS / .1, 0, 1), 8), 11).max(-1)
        loose = np.convolve(loose, np.hanning(9)[1:-1] / 4, "valid") * loosen
        loose *= np.clip(np.minimum(self.F - 1, self.frames - self.F) / 1.5, 0, 1)  # 양 끝은 대기의 파지 그대로다.
        held = first_pose(source, True)[0]
        for name in ("Weapon_R", *(b.name for b in rig.pose.bones if b.name.endswith("_r") and b.name.startswith(FINGERS))):
            (p, q, _), (to, goal, _) = self.basis[name].decompose(), held[name].decompose()
            if name == "Weapon_R":
                hilt = Vector(q.to_matrix().transposed() @ Vector(rest(name).T @ (self.blade[61] - self.blade[60]))).normalized()
                # source의 검은 그 동작에 맞춰 자루 축으로 돌아가 있으므로 자루의 기울기만 빌린다.
                goal = (q @ hilt).rotation_difference(goal @ hilt) @ q @ Quaternion(hilt, math.radians(roll))
            self.held[name] = [(p.lerp(to, s), q.slerp(goal, s)) for s in amount]
            if name == "Weapon_R":
                continue
            # 고쳐 쥐는 동안 손가락을 풀고 엄지를 비킨다. 쥔 채로 자루를 돌리면 손가락을 뚫는다.
            aside = Vector(rest(name).T @ np.radians((-9.6, -2.4, 0)))
            for n, (at, q) in enumerate(self.held[name]):
                if name == "thumb_01_r":
                    q = Quaternion(aside, aside.length * loose[n]) @ q
                elif not name.startswith("thumb"):
                    q = Quaternion().slerp(q, 1 - .9 * loose[n])
                self.held[name][n] = (at, q)
        # 자루에서 손바닥 중심에 가장 가까운 점을 축으로 돌린다. 위치를 따로 이으면 돌리는 동안 자루가 손바닥을 뚫는다.
        frame, center = rest("Weapon_R"), head("hand_r") + GRIP_R - head("Weapon_R")
        lift = unit(np.cross(head("middle_01_r") - head("hand_r"), head("index_01_r") - head("pinky_01_r")))
        lift = lift * np.sign(lift @ GRIP_R) * .007
        place = lambda p, q: (frame @ np.array(p) * SCALE, frame @ np.array(q.to_matrix()) @ frame.T)
        (p, q), (to, goal) = (place(*self.held["Weapon_R"][0]), place(*held["Weapon_R"].decompose()[:2]))
        long = unit(q.T @ (self.blade[61] - self.blade[60]))
        root = q.T @ (self.blade[60] + head("hand_r") - head("Weapon_R") - p)
        marks = [root + long * ((spin.T @ (center - at) - root) @ long) for at, spin in ((p, q), (to, goal))]
        ends = [at + spin @ m for (at, spin), m in zip(((p, q), (to, goal)), marks)]
        socket = head("Weapon_R") - head("hand_r")
        for n, (_, turned) in enumerate(self.held["Weapon_R"]):
            spin, s = place((0, 0, 0), turned)[1], amount[n]
            where = ends[0] + (ends[1] - ends[0]) * s - spin @ (marks[0] + (marks[1] - marks[0]) * s) + lift * loose[n]
            self.held["Weapon_R"][n] = (frame.T @ where / SCALE, turned)
            for i, b in self.blade.items():
                self.blades[i][n] = socket + where + spin @ q.T @ (b - socket - p)

    def rear(self):
        """오른손 뼈에서 잰, 왼손이 쥘 자루의 자리"""
        root = self.blades[60]
        long = unit(self.blades[61] - root)
        return root + long * (((GRIP_R - root) * long).sum(-1, keepdims=True) - GRIP_GAP)

    def sample(self, frame):
        return int(round((frame - 1) * PARTS))

    def curve(self, keys, soften=.55):
        """단조 3차 보간. 키에서 넘치지 않고, 살짝 뭉개서 가속도가 끊기지 않게 한다."""
        x = np.array(sorted(keys), float)
        y = np.array([keys[k] for k in sorted(keys)], float)
        h, d = np.diff(x)[:, None], np.diff(y, axis=0) / np.diff(x)[:, None]
        m = np.zeros_like(y)
        w1, w2 = 2 * h[1:] + h[:-1], h[1:] + 2 * h[:-1]
        same = d[:-1] * d[1:] > 0
        m[1:-1] = np.where(same, (w1 + w2) / (w1 / np.where(same, d[:-1], 1) + w2 / np.where(same, d[1:], 1)), 0)
        pad = 8
        t = np.clip(np.arange(-pad, self.N + pad) / PARTS + 1, 1, self.frames)
        i = np.clip(np.searchsorted(x, t, "right") - 1, 0, len(x) - 2)
        s = ((t - x[i]) / h[i, 0])[:, None]
        out = ((1 + 2 * s) * (1 - s) ** 2 * y[i] + s * (1 - s) ** 2 * h[i] * m[i]
               + s * s * (3 - 2 * s) * y[i + 1] + s * s * (s - 1) * h[i] * m[i + 1])
        kernel = np.exp(-.5 * (np.arange(-pad, pad + 1) / (soften * PARTS)) ** 2)
        smooth = np.stack([np.convolve(c, kernel / kernel.sum(), "valid") for c in out.T], -1)
        raw = out[pad:-pad]
        # 양 끝은 뭉개지 않아야 시작 자세와 정확히 같다.
        inside = np.clip(np.minimum(self.F - 1, self.frames - self.F) / 2, 0, 1)[:, None]
        return raw + (smooth - raw) * inside

    def torso(self, PELVIS, CHEST, HEAD, SHOULDER_R, SHOULDER_L):
        """SHOULDER: 견갑의 들림과 앞으로 나옴. 팔을 들 때 올라가고 뻗을 때 앞으로 나온다."""
        R, P, turned = self.R, self.P, self.turned
        self.track, self.chest, look = track, chest, _ = self.curve(PELVIS), self.curve(CHEST), self.curve(HEAD)
        R["pelvis"] = turn(*track[:, 3:].T) @ turned["pelvis"]
        P["pelvis"] = self.at["pelvis"] + track[:, :3]
        if self.whirl is not None:
            P["pelvis"] += (self.fixed(P["pelvis"]) - P["pelvis"]) * self.planted[:, None]
        R["spine_03"] = turn(*chest.T) @ turned["spine_03"]
        R["Abdomen"] = turn(*((track[:, 3:] + chest) / 2).T) @ turned["Abdomen"]
        R["head"] = turn(*look.T) @ turned["head"]
        R["neck_01"] = turn(*((look + chest) / 2).T) @ turned["neck_01"]
        for side, keys, s in (("r", SHOULDER_R, 1), ("l", SHOULDER_L, -1)):
            up = self.curve(keys) * s
            R["clavicle_" + side] = R["spine_03"] @ turned["spine_03"].T @ turn(up[:, 1], 0, -up[:, 0]) @ turned["clavicle_" + side]
        for bone in ("Abdomen", "spine_03", "neck_01", "head", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r"):
            place(R, P, bone)

    def of_chest(self, x, y, z):
        return np.einsum("nij,j->ni", self.R["spine_03"], axis((x, y, z)))

    def store(self, side, arm, q, x):
        R, P = self.R, self.P
        R["upperarm_" + side], R["lowerarm_" + side], R["hand_" + side], P["lowerarm_" + side], P["hand_" + side] = arm.fk(q, x, arm.base, arm.origin)
        if self.pin:
            near = np.clip(1 - np.minimum(self.F - 1, self.frames - self.F) / 6, 0, 1)
            for bone in ("upperarm_" + side, "lowerarm_" + side):
                R[bone] = between(R[bone], R[bone] @ R[bone][0].T @ self.turned[bone], near * near * (3 - 2 * near))

    def sword(self, SWORD, FOREARM, edge, hit, plane, limit=(-60, 72), pole={1: (-.75, .35, -.55, .12)}, settle=None, strict=False, cock=None, face=None, broad=None, cut=None):
        """SWORD: (프레임, 오른손목, 검의 방향, 가중치). strict면 키 자세부터 날을 벨 면에 맞춘다.
        두 손으로 쥐는 동안은 두 팔을 함께 풀어 왼손을 오른손 아래의 자루에 붙인다. 왼손은 자루를 따라 돌 수 있지만 떨어지거나 기울지 않는다. settle은 벤 뒤 날이 검축으로 돌면 안 되는 구간이다.
        cock: {프레임: (오른손목을 검이 뒤로 넘어가는 쪽으로 젖히는 각도, 가중치)}. 없으면 손목을 곧게 두려고만 해서 검이 팔뚝에 붙은 막대처럼 움직인다.
        pole: {프레임: (가슴에서 본 팔꿈치의 방향 셋, 당기는 세기)}. 1은 꼭 적고, 끝은 1로 돌아간다.
        broad: {프레임: (검의 넓은 면이 볼 쪽 셋, 세기)}. 주면 edge와 plane 대신 이 표가 동작 내내 날의 면을 정한다. 벨 때는 베는 면의 법선을 적는다. 첫 프레임이 볼 쪽을 시작 자세와 견줘 앞뒤를 정하므로 중간에 뒤집지 않는다.
        cut: (처음, 끝). 그동안 넓은 면을 표 대신 검끝이 지나가는 면에 맞춘다. 한 번 풀어 얻은 궤적으로 다시 푼다.
        face: 타격 때 검의 넓은 면이 향할 쪽. 양날이라 뒤집어도 베이므로, 손바닥이 위인지 아래인지를 정해야 할 때 준다."""
        broad = self.curve(broad) if isinstance(broad, dict) else broad
        if cut:
            self.sword(SWORD, FOREARM, edge, hit, plane, limit, pole, settle, strict, cock, face, broad)
            broad = self.swept(broad, *cut)
        blade, right = self.blade, Arm(self, "r", limit)
        guard = (self.at["hand_r"], unit(self.turned["hand_r"] @ (blade[61] - blade[60])), 3)
        aims = [(0, *guard)]
        for f, p, d, w in SWORD:
            # 프레임을 (처음, 끝)으로 적으면 그동안 같은 곳에 머문다. 목표가 두 프레임마다면 그 사이에 검이 끌려갔다 돌아와 떤다.
            span = np.arange(f[0], f[1] + .1, .5) if isinstance(f, tuple) else (f,)
            aims += [(self.sample(k), np.array(p), axis(d), w / 2 if isinstance(f, tuple) else w) for k in span]
        aims.append((self.N - 1, *guard))
        if cock:
            keys = self.curve(cock)
            back = unit(np.cross(right.along, self.blades[61] - self.blades[60]))
            right.bend = np.radians(keys[:, :1]) * back @ right.swing.T
            right.firm = .12 + keys[:, 1:]
        left = None
        if self.both:
            left = Arm(self, "l", (-75, 80))
            left.hilt, left.pole = self.hilt_l, self.of_chest(.6, .3, -.75)
            left.touch = ((self.F >= self.both[0] - SLIP) & (self.F <= self.both[1] + SLIP)).astype(float)
            # 손가락을 편 손바닥부터 자루에 대고, 놓을 때도 손바닥 쪽으로 물러난다. 다른 쪽에서 오가면 손가락이 자루를 뚫고 지나간다.
            left.slip = .12 * np.clip(np.maximum(self.both[0] - self.F, self.F - self.both[1]) / SLIP, 0, 1)[:, None]
            inward = unit(np.cross(left.palm, left.across))
            left.reach = GRIP_L + inward * np.sign(inward @ GRIP_L) * left.slip
        pole = self.curve({**pole, self.frames: pole[1]})
        made = right.solve(aims, np.einsum("nij,nj->ni", self.R["spine_03"], unit(pole[:, :3])), edge, self.curve(FOREARM)[:, 0], hit=hit, plane=plane, strict=strict, partner=left, facing=face, elbow_pull=pole[:, 3:], broad=broad)
        for arm, state in zip((right, left), made):
            self.store(arm.side, arm, *state)
        if self.both:
            rear = self.P["hand_r"] + (self.R["hand_r"] @ self.rear()[..., None])[..., 0]
            gap = (np.linalg.norm(self.P["hand_l"] + self.R["hand_l"] @ GRIP_L - rear, axis=-1) * (left.touch * (left.slip[:, 0] == 0))).max()
            if gap > .004:
                raise RuntimeError(f"{self.name}: left hand is {gap * 1000:.1f} mm off the hilt")
        if settle:
            # 벤 뒤에 날이 검축으로 도는 속도(도/프레임). 크면 다 내리친 팔이 되감기는 것처럼 보인다.
            hand = self.R["hand_r"]
            turning = log(hand[1:] @ np.swapaxes(hand[:-1], -1, -2))
            turning = np.degrees((turning * unit((hand @ (self.blades[61] - self.blades[60])[..., None])[1:, :, 0])).sum(-1)) * PARTS
            turning = np.abs(turning[self.sample(settle[0]):self.sample(settle[1])]).max()
            if turning > 10:
                raise RuntimeError(f"{self.name}: blade rolls {turning:.0f} deg per frame after the hit, limit 10")

    def swept(self, broad, first, last):
        """넓은 면의 표에서 처음~끝 구간을, 방금 푼 검끝이 지나가는 면의 법선으로 바꾼다."""
        hand = self.R["hand_r"]
        carry = lambda v: (hand @ v[..., None])[..., 0]
        long = self.blades[61] - self.blades[60]
        flat = unit(carry(np.cross(self.blades[19] - self.blades[12], long)))
        move = np.gradient(self.world(self.P["hand_r"] + carry(self.blades[61])), axis=0)
        if self.whirl is not None:
            move = np.einsum("nji,nj->ni", self.whirl, move)
        need = unit(np.cross(carry(long), move))
        # 표의 부호는 시작 자세와 견줘 정한다. 지금 면과 같은 쪽을 고른 뒤 표의 부호로 되돌린다.
        need *= np.sign((need * flat).sum(-1, keepdims=True)) * np.sign(flat[0] @ broad[0, :3])
        gate = np.clip(np.minimum(self.F - first + 1, last + 1 - self.F), 0, 1)[:, None]
        return broad + (np.concatenate([need, np.full((self.N, 1), 1.6)], -1) - broad) * gate

    def offhand(self, OFFHAND, roll, limit=(-60, 72), pole=(.5, .45, -.9)):
        left, relaxed = Arm(self, "l", limit), (self.at["hand_l"], None, 3)
        aims = [(0, *relaxed)] + [(self.sample(k), np.array(p), None, w) for f, p, w in OFFHAND for k in (f if isinstance(f, tuple) else (f,))] + [(self.N - 1, *relaxed)]
        self.store("l", left, *left.solve(aims, self.of_chest(*pole), roll=roll, elbow_pull=np.full((self.N, 1), .5))[0])

    def heel(self, side, bend, yaw, lever):
        """앞꿈치를 축으로 디딘 다리의 무릎이 bend(도)만큼 굽는 뒤꿈치 들림(도)"""
        at = self.at
        hip, ball = self.P["thigh_" + side], at["ball_" + side]
        a, b = (np.linalg.norm(at[f"{m}_{side}"] - at[f"{n}_{side}"]) for m, n in (("calf", "thigh"), ("foot", "calf")))
        reach = np.sqrt(a * a + b * b + 2 * a * b * np.cos(np.radians(bend)))
        low, high = np.full(self.N, -25.), np.full(self.N, 75.)
        for _ in range(24):
            lift = (low + high) / 2
            far = np.linalg.norm(ball - turn(yaw, lift) @ self.turned["foot_" + side] @ lever - hip, axis=-1) > reach
            low, high = np.where(far, lift, low), np.where(far, high, lift)
        lift = (lift + np.sqrt(lift * lift + 9)) / 2  # 뒤꿈치가 떨어지는 순간을 둥글게 잇는다.
        near = np.clip(np.minimum(self.F - 1, self.frames - self.F) / 3, 0, 1)
        return lift * near * near * (3 - 2 * near)

    def legs(self, moves):
        """moves[발] = ("step", 표[, 월드의 표]), ("pivot", 표) 또는 ("push", 표).
        step: 앞으로 디딘 거리, 발목 높이, 앞코 들림[, 바깥으로 디딘 거리, 좌우 회전]. 도는 동작에서는 plant부터 월드의 표를 따른다. pivot: 앞꿈치를 축으로 뒤꿈치 들림, 좌우 회전[, 앞꿈치를 앞으로 옮긴 거리, 높이, 바깥으로 옮긴 거리].
        push: 무릎 굽힘, 좌우 회전. 골반이 멀어져 무릎이 그보다 더 펴져야 할 때만 뒤꿈치가 들린다."""
        R, P, at, turned, N = self.R, self.P, self.at, self.turned, self.N
        for side in ("l", "r"):
            place(R, P, "thigh_" + side)
            foot, ball = "foot_" + side, "ball_" + side
            lever = turned[foot].T @ (at[ball] - at[foot])
            kind, keys, *landed = moves[side]
            out = 1 if side == "l" else -1
            if kind in ("pivot", "push"):
                pivot = self.curve({k: (*v, 0, 0, 0)[:5] for k, v in keys.items()}, .4)
                if kind == "push":
                    pivot[:, 0] = self.heel(side, pivot[:, 0], pivot[:, 1], lever)
                R[foot] = turn(pivot[:, 1], pivot[:, 0]) @ turned[foot]
                R[ball] = turn(pivot[:, 1]) @ turned[ball]
                P[ball] = at[ball] + pivot[:, 2:] @ ((0, -1, 0), (0, 0, 1), (out, 0, 0))
                ankle = P[ball] - R[foot] @ lever
            else:
                made = []
                for table in (keys, *landed):
                    step = self.curve({k: (*v, 0, 0)[:5] for k, v in table.items()}, .3)
                    # 앞코를 들고 디딜 때 뒤꿈치가, 뒤꿈치를 들고 뗄 때 앞꿈치가 땅에 남도록 발목을 올린다.
                    made.append((turn(step[:, 4], -step[:, 2]) @ turned[foot], turn(step[:, 4], -np.maximum(step[:, 2], 0)) @ turned[ball],
                                 at[foot] + np.stack([step[:, 3] * out, -step[:, 0], step[:, 1]], -1)))
                R[foot], R[ball], ankle = made[0]
                if landed:
                    back = np.swapaxes(self.whirl, -1, -2)
                    R[foot], R[ball] = (between(R[bone], back @ to, self.planted) for bone, to in zip((foot, ball), made[1]))
                    ankle = ankle + (self.fixed(made[1][2]) - ankle) * self.planted[:, None]
            thigh, shin = "thigh_" + side, "calf_" + side
            # 무릎은 골반과 발끝이 향하는 방향의 중간을 본다.
            pole = unit(R["pelvis"] @ np.array((0, -1, 0)) + 1.6 * R[foot] @ turned[foot].T @ unit(np.array((*(at[ball] - at[foot])[:2], 0))))
            if self.pin:
                # 무릎이 대기에서 향하던 쪽과의 차이를 끝까지 남긴다.
                line = unit(ankle - P[thigh])
                pole = unit(pole - line * (pole * line).sum(-1, keepdims=True))
                knee = at[shin] - at[thigh]
                pole = pole + unit(knee - line[0] * (knee @ line[0])) - pole[0]
            P[foot] = ankle
            P[shin], *made_leg = leg(side, P[thigh], ankle, pole)
            for bone, made in zip((thigh, shin), made_leg):
                # 첫 자세의 다리 비틀림과 차이를 전 구간에 고르게 남겨 시작 자세를 지킨다.
                R[bone] = made @ made[0].T @ turned[bone] if self.pin or np.degrees(np.linalg.norm(log(made[0].T @ turned[bone]))) < 1 else made

    def world(self, points):
        """함께 도는 좌표의 위치를 월드로 옮긴다."""
        return points if self.whirl is None else np.einsum("nij,nj->ni", self.whirl, points - self.center) + self.center

    def fixed(self, points):
        """월드의 위치를 함께 도는 좌표로 옮긴다."""
        return np.einsum("nji,nj->ni", self.whirl, points - self.center) + self.center

    def off(self, frame, side, x, y, z):
        """그 프레임의 어깨에서 잰 손목 자리. torso 뒤에 부른다."""
        return tuple(self.P["upperarm_" + side][self.sample(frame)] + (x, y, z))

    def finish(self, clench, grasp=.6, hem=None, fist=None, flare=None, drape=(1, 1, .9, .7), stay=False, billow=None):
        """온몸의 회전을 더하고 망토를 흔든 뒤 굽는다. 왼손은 fist(없으면 오른손의 쥔 모양을 뒤집은 것)의 clench * grasp만큼 말아 쥔다.
        hem: 낮게 앉을 때 망토 밑단이 바닥을 뚫지 않게 막는 높이. 시작 자세의 밑단에서 잰다.
        drape: 숙인 상체를 망토 네 마디가 따라가는 비율(swing_cape).
        stay: 시작 자세로 돌아오지 않고 마지막 자세로 끝난다.
        flare: 망토 네 마디가 뒤로 들리는 최대 각도(도). 빠르게 돌 때 망토가 머리 높이로 뜨지 않게 한다.
        billow: {프레임: 망토가 바람에 뜨는 각도(도)}. 상체를 숙인 각도에 더한다."""
        R, P, F, at, turned = self.R, self.P, self.F, self.at, self.turned
        if self.both:
            on, off = self.both
            # 손가락을 편 채로 손바닥을 대고 나서 말아 쥔다(wrap). 대기의 반쯤 굽은 손을 거치면 손가락 끝이 자루를 지난다.
            wrap = self.curve({1: (0,), on: (0,), on + 1.2: (1,), off - 1.2: (1,), off: (0,), self.frames: (0,)})[:, 0]
            clench, grasp, fist = self.curve({1: (0,), max(1.1, on - SLIP - 1.5): (0,), on - SLIP: (1,), off + SLIP: (1,), off + SLIP + 2.5: (0,), self.frames: (0,)})[:, 0], 1, self.fist
        facing = turn(.55 * self.chest[:, 0] + .45 * self.track[:, 3])
        if self.whirl is not None:
            for name in R:
                R[name] = self.whirl @ R[name]
            for name in P:
                P[name] = self.world(P[name])
            facing = self.whirl @ facing
        joints = self.hang
        anchor = P["spine_03"] + R["spine_03"] @ (turned["spine_03"].T @ (joints[0] - at["spine_03"]))
        flow, shape = swing_cape(anchor, facing, self.chest[:, 1] + (0 if billow is None else self.curve({k: (v,) for k, v in billow.items()})[:, 0]), joints, PARTS, floor=None if hem is None else joints[-1][2] + hem, drape=drape, laps=1 if stay else 2, **({"high": flare} if flare else {}))
        # 양 끝에서는 첫 자세로 모은다.
        ease = np.clip(np.minimum((F - 1) / 3, np.inf if stay else (self.frames - F) / 5), 0, 1)
        ease = (ease * ease * (3 - 2 * ease))[:, None]
        for m, name in enumerate(CAPE):
            # 매달린 모양은 몸과 함께 돈다. 돌지 않는 동작에서는 월드에 둔다.
            hang = np.repeat(shape[m][None], self.N, 0) if self.whirl is None else facing @ shape[m]
            R[name] = point(facing @ turned[name], turned[name].T @ shape[m], unit(flow[:, m] * ease + hang * (1 - ease)))

        replace(self.name)
        fist = {} if clench is None else fist or left_fist(self.basis)
        for pb in rig.pose.bones:
            pb.matrix_basis = self.basis[pb.name]
            if pb.name in self.held:
                for n, (pb.location, pb.rotation_quaternion) in enumerate(self.held[pb.name]):
                    for path in ("location", "rotation_quaternion"):
                        pb.keyframe_insert(path, frame=float(F[n]), group=pb.name)
                pb.keyframe_insert("scale", frame=1, group=pb.name)
            elif pb.name in fist:
                for n in range(0, self.N, PARTS):
                    grip = opened(pb.name).slerp(fist[pb.name], wrap[n]) if self.both else fist[pb.name]
                    pb.rotation_quaternion = self.basis[pb.name].to_quaternion().slerp(grip, grasp * clench[n])
                    pb.keyframe_insert("rotation_quaternion", frame=float(F[n]), group=pb.name)
                for path in ("location", "scale"):
                    pb.keyframe_insert(path, frame=1, group=pb.name)
            elif pb.name not in R:
                for path in ("location", "rotation_quaternion", "scale"):
                    pb.keyframe_insert(path, frame=1, group=pb.name)
        bake(R, P["pelvis"], self.start, F)
        bpy.context.scene.frame_set(1)


class Arm:
    """어깨 3, 팔꿈치 굽힘, 아래팔 비틀림, 손목 2 자유도. 비틀림은 아래팔과 손목이 반씩 나눈다."""

    def __init__(self, clip, side, roll):
        self.clip, self.side, self.roll, self.hilt = clip, side, roll, None
        self.upper = head("lowerarm_" + side) - head("upperarm_" + side)
        self.fore = head("hand_" + side) - head("lowerarm_" + side)
        self.along = unit(self.fore)
        self.hinge = unit(np.cross(self.upper, self.fore))
        self.bent = math.acos(unit(self.upper) @ self.along)
        self.swing = np.stack([unit(np.cross(self.along, (0, 1, 0)))] * 2)
        self.swing[1] = np.cross(self.along, self.swing[0])
        # 쉬는 자세는 아래팔이 21도 엎친 자세라, 사람 팔처럼 엎침보다 뒤침 쪽으로 더 돌 수 있게 범위의 가운데를 옮긴다(도).
        self.supine = 15 if side == "r" else -15
        self.palm = unit(head("middle_01_" + side) - head("hand_" + side))
        # 손목을 엄지 쪽으로 꺾는 축과 손바닥 쪽으로 굽히는 축
        thumb = head("index_01_" + side) - head("pinky_01_" + side)
        self.across = unit(thumb)
        thumb = unit(thumb - self.palm * (thumb @ self.palm))
        self.sway = self.swing @ np.stack([np.cross(self.palm, thumb), thumb], -1)
        self.base, self.origin = clip.R["clavicle_" + side], clip.P["upperarm_" + side]
        self.bend, self.firm = np.zeros((clip.N, 2)), np.full((clip.N, 1), .12)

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

    def limits(self, q, x, upper, hand, bend_axis):
        flex = np.degrees(x[:, 0] + self.bent)
        wrist = np.degrees(np.arccos(np.clip(((hand @ self.palm) * bend_axis).sum(-1), -1, 1)))
        twist = np.degrees(x[:, 1])
        # 위팔 비틀림을 막지 않으면 손과 검끝이 맞아도 어깨가 한 바퀴 감긴다.
        spin = self.spin(q)
        over = lambda v: np.maximum(v, 0)
        # 손목은 앞뒤로는 많이 굽지만 엄지 쪽과 새끼손가락 쪽으로는 조금만 꺾인다.
        side, fold = np.degrees(x[:, 2:] @ self.sway).T
        # 팔꿈치가 굽는 면에서 엄지 쪽이 돌아간 각도. 90도를 넘으면 손의 안팎이 뒤집혀 보인다. export_characters.py의 check_palm과 같다.
        flat = lambda v: unit(v - bend_axis * (v * bend_axis).sum(-1, keepdims=True))
        palm = np.degrees(np.arccos(np.clip((flat(-upper @ self.upper) * flat(hand @ self.across)).sum(-1), -1, 1)))
        return np.stack([over(8 - flex), over(flex - 128), over(np.abs(twist - self.supine) - 90), over(wrist - 32) * 1.5, over(side - 25), over(-40 - side), over(np.abs(fold) - 40), over(palm - 87),
                         over(self.roll[0] - spin), over(spin - self.roll[1])], -1) * .9

    def solve(self, aims, pole, edge=None, roll=0, elbow_pull=None, hit=None, plane=None, strict=False, partner=None, facing=None, broad=None):
        """aims: (샘플 번호, 손목 위치, 방향 또는 None, 가중치). 방향은 검끝으로 잰다. partner: 같은 자루를 쥐고 함께 풀 왼팔"""
        clip, blade = self.clip, self.clip.blades
        F, N = clip.F, clip.N
        arms = [self, partner] if partner else [self]
        long, tip, rear_grip = blade[61] - blade[60], blade[61], clip.rear()
        flat = unit(np.cross(blade[19] - blade[12], long))
        carry = lambda hand, v: (hand @ v[..., None])[..., 0]
        if broad is not None:
            broad = broad * (*[np.sign(clip.turned["hand_r"] @ flat[0] @ broad[0, :3])] * 3, 1)
            edge = plane = None

        def residual(state, index, travel, face=None):
            (q, x), *other = state
            base, origin = self.base[index], self.origin[index]
            upper, lower, hand, elbow, wrist = self.fk(q, x, base, origin)
            out = [self.limits(q, x, upper, hand, unit(wrist - elbow)), (x[:, 2:] - self.bend[index]) * self.firm[index], (x[:, 1:2] - np.radians(roll)[index, None]) * .6]
            # 팔꿈치가 몸 안쪽이나 위로 뒤집히지 않게 약하게 당긴다.
            out.append((1 - np.einsum("ij,ij->i", unit(elbow - origin), pole[index]))[:, None] * elbow_pull[index])
            goal = np.zeros((len(x), 6))
            for sample, where, axis, weight in aims:
                k = np.flatnonzero(index == sample)
                goal[k, :3] = (wrist[k] - where) * 30 * weight
                if axis is not None:
                    goal[k, 3:] = (unit(hand[k] @ long[sample]) - axis) * 22 * weight
            out.append(goal)
            ends = np.isin(index, (0, N - 1))[:, None]

            def home(side, elbow, hand):
                return [(elbow - clip.at["lowerarm_" + side]) * 60 * ends, (hand - clip.turned["hand_" + side]).reshape(-1, 9) * 12 * ends] if clip.pin else []

            out += home(self.side, elbow, hand)
            if broad is not None:
                axis = unit(carry(hand, long[index]))
                want = broad[index, :3]
                out.append((carry(hand, flat[index]) - unit(want - axis * (want * axis).sum(-1, keepdims=True))) * 14 * broad[index, 3:])
            if travel is not None:
                out.append((carry(hand, flat[index]) * travel[index]).sum(-1, keepdims=True) * 40)
            if face is not None:
                out.append((carry(hand, flat[index]) - face[0]) * face[1])
            for q, x in other:
                hilt, rear = unit(carry(hand, long[index])), wrist + carry(hand, rear_grip[index])
                upper, _, hand, elbow, wrist = partner.fk(q, x, partner.base[index], partner.origin[index])
                touch = partner.touch[index, None]
                out += [partner.limits(q, x, upper, hand, unit(wrist - elbow)), x[:, 2:] * .12, x[:, 1:2] * .3,
                        (1 - np.einsum("ij,ij->i", unit(elbow - partner.origin[index]), partner.pole[index]))[:, None] * .3,
                        (wrist + carry(hand, partner.reach[index]) - rear) * 900 * touch, (hand @ partner.hilt - hilt) * 12 * touch,
                        (wrist - clip.at["hand_l"]) * 90 * ends, *home("l", elbow, hand)]
            return np.concatenate(out, -1)

        # 키마다 이웃한 답에서 시작해 자세를 풀고 그 사이를 이어 초깃값으로 쓴다.
        lead = None
        if strict:
            lead = np.zeros((N, 3))
            tips = [p + d * np.linalg.norm(long[0]) for _, p, d, _ in aims]
            if clip.whirl is not None:
                tips = [clip.whirl[a[0]] @ (p - clip.center) for a, p in zip(aims, tips)]
            for k, (i, _, d, _) in enumerate(aims[1:-1], 1):
                if edge[0] <= F[i] <= edge[1]:
                    move = tips[k + 1] - tips[k - 1]
                    move = move if clip.whirl is None else clip.whirl[i].T @ move
                    lead[i] = unit(move - d * (move @ d)) * .5
        # 타격 자세를 먼저 풀고 앞뒤로 이어 간다. 준비부터 풀면 손목을 젖힌 자세에 끌려, 벤 뒤에 날이 검축으로 돈다.
        center = min(range(1, len(aims) - 1), key=lambda k: abs(aims[k][0] - clip.sample(hit))) if hit else 0
        states = {-1: [(np.eye(3)[None], np.zeros((1, 4))) for _ in arms]}
        plane = clip.curve(plane) if plane else np.zeros((N, 1))
        for k, near in ((0, -1), (center, 0), *((k, k - 1) for k in range(center + 1, len(aims))), *((k, k + 1) for k in range(center - 1, 0, -1))):
            state, i, face = states[near], np.array([aims[k][0]]), None
            if k == center and facing:
                face = np.array([facing], float)
            elif near > 0 and plane[i[0], 0]:
                # 양날이라 뒤집혀도 벨 면에는 맞는다. 옆 자세의 넓은 면을 이어받아 준비와 타격 사이에 검이 반 바퀴 돌지 않게 한다.
                (q, x), j = state[0], np.array([aims[near][0]])
                before = carry(self.fk(q, x, self.base[j], self.origin[j])[2], flat[j])
                face = unit(before - aims[k][2] * (before @ aims[k][2])[:, None])
            # 팔이 감긴 채 멈춘 답에 갇히지 않게, 아래팔과 위팔을 여러 각도로 비튼 자세에서 함께 풀어 가장 잘 맞는 것을 고른다.
            state = [(np.repeat(q, len(STARTS), 0), np.repeat(x, len(STARTS), 0)) for q, x in state]
            (q, x), many = state[0], np.repeat(i, len(STARTS))
            state[0] = q @ rotvec(STARTS[:, :1] * unit(self.upper)), x + STARTS[:, 1:] * (0, 1, 0, 0)
            aim = lambda s: residual(s, many, lead, None if face is None else (face, plane[i] * 12))
            for _ in range(60):
                state = self.step(state, aim, 0)
            best = np.argmin((aim(state) ** 2).sum(-1) + (STARTS ** 2).sum(-1) * .05)
            states[k] = [(q[best:best + 1], x[best:best + 1]) for q, x in state]
        poses = [(aim[0], [(q[0], x[0]) for q, x in states[k]]) for k, aim in enumerate(aims)]
        poses[-1] = (N - 1, poses[0][1])  # 끝은 시작과 같은 자세다
        state = []
        for arm in range(len(arms)):
            q, x = np.empty((N, 3, 3)), np.empty((N, 4))
            for (i, a), (j, b) in zip(poses, poses[1:]):
                (qa, xa), (qb, xb) = a[arm], b[arm]
                s = np.linspace(0, 1, j - i + 1)
                q[i:j + 1] = qa @ rotvec(s[:, None] * log(qa.T @ qb))
                x[i:j + 1] = xa + s[:, None] * (xb - xa)
            state.append((q, x))
        everything, course = np.arange(N), np.zeros((N, 3))
        for sweep in range(90):
            travel = None
            if edge and sweep > 60:
                travel = course
            elif edge and sweep > 15:
                _, _, hand, _, wrist = self.fk(*state[0], self.base, self.origin)
                axis = unit(carry(hand, long))
                move = np.gradient(clip.world(wrist + carry(hand, tip)), axis=0)
                if clip.whirl is not None:
                    move = np.einsum("nji,nj->ni", clip.whirl, move)
                move -= axis * (move * axis).sum(-1, keepdims=True)
                gate = np.clip(np.minimum(F - edge[0] + .7, edge[1] + .7 - F) / .7, 0, 1)
                # 느린 구간은 방향이 흔들리므로 빠를수록 크게 반영하고, 마지막에는 방향을 고정해 수렴시킨다.
                want = move / np.linalg.norm(move, axis=-1).max() * gate[:, None]
                # 구간 밖에서는 타격 순간의 칼날 면을 검의 방향을 따라 비틀지 않고 옮겨 목표로 삼는다.
                face = carry(hand, flat)
                center = clip.sample(hit)
                for i in [*range(center + 1, N), *range(center - 1, -1, -1)]:
                    near = face[i - 1 if i > center else i + 1]
                    face[i] = unit(near - axis[i] * (near @ axis[i]))
                want += np.cross(axis, face) * plane * (1 - gate[:, None])
                course = course * .6 + want * .4
                travel = course
            state = self.step(state, lambda s: residual(s, everything, travel), 1)
        if partner:
            # 관절의 한계와 타협해 남은 몇 mm를, 왼팔을 가장 적게 움직여 없앤다.
            hand, wrist = self.fk(*state[0], self.base, self.origin)[2::2]
            rear = wrist + carry(hand, rear_grip)

            def gap(q, x):
                held, end = partner.fk(q, x, partner.base, partner.origin)[2::2]
                return (end + carry(held, partner.reach) - rear) * partner.touch[:, None]

            q, x = state[1]
            for _ in range(6):
                e, eps = gap(q, x), 1e-5
                J = np.stack([(gap(q @ rotvec(d[:, :3]), x + d[:, 3:]) - e) / eps for d in np.eye(7)[:, None] * eps], -1)
                d = -np.einsum("nji,nj->ni", J, np.linalg.solve(J @ np.swapaxes(J, -1, -2) + np.eye(3) * 1e-5, e[..., None])[..., 0])
                q, x = q @ rotvec(d[:, :3]), x + d[:, 3:]
            state[1] = (q, x)
        # 마지막 두 프레임에는 대기로 섞이므로 그 전에 시작 자세로 완전히 멈춘다.
        s = np.clip((F - clip.frames + 4) / 3.2, 0, 1)
        s = s * s * (3 - 2 * s)
        out = []
        for arm, (q, x) in zip(arms, state):
            q = q @ rotvec(s[:, None] * log(np.swapaxes(q, -1, -2) @ q[-1]))
            x = x + s[:, None] * (x[-1] - x)
            spin = arm.spin(q)
            if spin.min() < arm.roll[0] - 3 or spin.max() > arm.roll[1] + 3:
                raise RuntimeError(f"{clip.name}: upper arm {arm.side} twists {spin.min():.0f}..{spin.max():.0f} deg, limit {arm.roll}")
            out.append((q, x))
        return out

    def step(self, state, residual, smooth):
        """가우스-뉴턴 한 번. 자세 조건은 샘플마다 따로라 수치 미분을 팔마다 7번 하면 되고, 매끄러움은 이웃 샘플의 차분이다."""
        n, eps, size = len(state[0][1]), 1e-5, 7 * len(state)
        move = lambda d: [(q @ rotvec(d[:, 7 * a:7 * a + 3]), x + d[:, 7 * a + 3:7 * a + 7]) for a, (q, x) in enumerate(state)]
        r = residual(state)
        J = np.empty((n, r.shape[1], size))
        for k in range(size):
            d = np.zeros((n, size))
            d[:, k] = eps
            J[:, :, k] = (residual(move(d)) - r) / eps
        H = np.zeros((n * size, n * size))
        g = np.zeros(n * size)
        for i in range(n):
            s = slice(i * size, i * size + size)
            H[s, s] += J[i].T @ J[i] + np.eye(size) * (1e-3 if smooth else 1e-2)
            g[s] += J[i].T @ r[i]
        weight = 14.0 * np.array([1, 1, 1, .8, .7, .8, .8] * len(state))

        def pace(state):
            """첫 자세와 끝 자세는 멈춘 채 이어진다. 끝을 한 번씩 되풀이해 속도를 0으로 둔다."""
            speed = np.concatenate([np.concatenate([log(np.swapaxes(q[:-1], -1, -2) @ q[1:]), np.diff(x, axis=0)], -1) for q, x in state], -1)
            return np.concatenate([np.zeros((1, size)), speed, np.zeros((1, size))])

        if smooth:
            speed = pace(state)
            D = np.zeros((n + 1, n))
            D[np.arange(1, n), np.arange(1, n)] = 1
            D[np.arange(1, n), np.arange(n - 1)] = -1
            A = np.diff(D, axis=0)
            for k in range(size):
                a = np.diff(speed[:, k])
                s = slice(k, None, size)
                H[s, s] += weight[k] ** 2 * A.T @ A
                g[s] += weight[k] ** 2 * A.T @ a
            for i in (0, n - 1):
                H[np.arange(i * size, i * size + size), np.arange(i * size, i * size + size)] += 1e9
        d = np.linalg.solve(H, -g).reshape(n, size)
        d *= np.minimum(1, .35 / np.maximum(np.abs(d).max(-1, keepdims=True), 1e-9)) if not smooth else min(1, .3 / np.abs(d).max())
        # 관절의 한계에서 답이 양쪽으로 튀지 않게, 오차가 실제로 줄어드는 만큼만 움직인다.
        tries = [move(d * t) for t in (0, 1, .5, .25, .1, .03)]
        cost = np.stack([(residual(s) ** 2).sum(-1) for s in tries])
        if smooth:
            return tries[np.argmin([c.sum() + ((np.diff(pace(s), axis=0) * weight) ** 2).sum() for c, s in zip(cost, tries)])]
        best, every = cost.argmin(0), np.arange(n)
        return [tuple(np.stack([s[a][part] for s in tries])[best, every] for part in (0, 1)) for a in range(len(state))]
