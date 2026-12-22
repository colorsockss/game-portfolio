"""휘두르기 동작의 공용 풀이. attack.py와 skills.py의 표를 받아 한 번 재생하는 동작을 만든다.

몸통과 발은 키포즈를 잇고, 두 팔은 손과 검끝이 지날 곳을 조건으로 각가속도가 가장 작은 관절 궤적을 푼다.
단위는 m와 도, 시각은 30fps 프레임(1 = 0초)이다. 앞은 -Y, 기사의 오른쪽은 -X다.
"""
import math

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

from motion import CAPE, FINGERS, SCALE, bake, first_pose, head, left_fist, leg, log, place, point, replace, rest, rig, rotvec, swing_cape, turn, unit

PARTS = 4
# 양손 파지에서 손목부터 잰 장갑 안쪽의 중심과 두 손의 간격(m). export_characters.py의 check_two_hands와 같다.
GRIP_R, GRIP_L, GRIP_GAP = np.array((-.0039, -.0627, -.1134)), np.array((-.0061, -.0097, -.1031)), .105


def axis(v):
    return unit(np.array(v, float))


class Swing:
    """동작 하나. R = 샘플마다의 월드 회전(쉬는 자세 기준), P = 관절 위치."""

    def __init__(self, name, frames, source=None, spin=None, both=False):
        """both면 두 손으로 쥔다."""
        self.name, self.frames, self.source, self.both = name, frames, source or name, both
        self.F = np.arange((frames - 1) * PARTS + 1) / PARTS + 1
        self.N = len(self.F)
        self.start = first_pose(self.source, both)
        self.basis, self.turned, self.at = self.start
        if both:
            # 자루를 돌려 쥐면 왼손 검지와 중지 끝이 자루의 장식에 스친다. 조금 편다.
            for finger in ("index_02_l", "index_03_l", "middle_02_l", "middle_03_l"):
                self.basis[finger] = Quaternion().slerp(self.basis[finger].to_quaternion(), .74).to_matrix().to_4x4()
        gear = bpy.data.objects["Weapon_Sword"]
        vertices = gear.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices
        self.blade = {i: self.turned["hand_r"].T @ (np.array(vertices[i].co) * SCALE - self.at["hand_r"]) for i in (12, 19, 60, 61)}
        self.R, self.P = {}, {}
        self.regrip, self.held = None, {}
        # 온몸이 왼발 앞꿈치를 축으로 도는 각도(도). 나머지 표는 함께 도는 좌표에서 적는다.
        self.whirl = None if spin is None else turn(self.curve({k: (v,) for k, v in spin.items()})[:, 0])

    def fist_grip(self, source, keys, roll=0):
        """keys(0~1)만큼 자루를 source의 첫 자세처럼 손바닥과 직각에 가깝게 고쳐 쥔다. 한 손의 비스듬한 파지로 검을 세우면 손목이 꺾인다. roll은 그때 검을 자루 축으로 돌려 넓은 면이 보이게 하는 각도다. sword보다 먼저 부른다."""
        amount = np.clip(self.curve(keys)[:, 0], 0, 1)
        # 손가락은 자루보다 조금 먼저 풀리고 조금 늦게 쥔다.
        window = np.lib.stride_tricks.sliding_window_view
        loose = window(np.pad(np.clip(np.minimum(amount, 1 - amount) / .1, 0, 1), 8), 11).max(-1)
        loose = np.convolve(loose, np.hanning(9)[1:-1] / 4, "valid")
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
        self.regrip = []
        for n, (_, turned) in enumerate(self.held["Weapon_R"]):
            spin, s = place((0, 0, 0), turned)[1], amount[n]
            where = ends[0] + (ends[1] - ends[0]) * s - spin @ (marks[0] + (marks[1] - marks[0]) * s) + lift * loose[n]
            self.held["Weapon_R"][n] = (frame.T @ where / SCALE, turned)
            self.regrip.append(spin @ q.T)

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

    def sword(self, SWORD, FOREARM, edge, hit, plane, limit=(-60, 72), pole=(-.75, .35, -.55), settle=None, strict=False):
        """SWORD: (프레임, 오른손목, 검의 방향, 가중치). strict면 키 자세부터 날을 벨 면에 맞춘다.
        두 손으로 쥐면 두 팔을 함께 풀어 왼손을 오른손 아래의 자루에 붙인다. 왼손은 자루를 따라 돌 수 있지만 떨어지거나 기울지 않는다. settle은 벤 뒤 날이 검축으로 돌면 안 되는 구간이다."""
        blade, right = self.blade, Arm(self, "r", limit, 42 if self.both else 27)
        guard = (self.at["hand_r"], unit(self.turned["hand_r"] @ (blade[61] - blade[60])), 3)
        aims = [(0, *guard)]
        for f, p, d, w in SWORD:
            # 프레임을 (처음, 끝)으로 적으면 그동안 두 프레임마다 같은 곳에 머문다.
            span = np.arange(f[0], f[1] + .1, 2) if isinstance(f, tuple) else (f,)
            aims += [(self.sample(k), np.array(p), axis(d), w) for k in span]
        aims.append((self.N - 1, *guard))
        left = None
        if self.both:
            left = Arm(self, "l", (-75, 80), 42)
            left.hilt = unit(self.turned["hand_l"].T @ self.turned["hand_r"] @ (blade[61] - blade[60]))
            left.pole = self.of_chest(.6, .3, -.75)
            if edge:
                self.turn_hilt(right, right.solve(aims, self.of_chest(*pole), roll=self.curve(FOREARM)[:, 0], partner=left)[0], hit)
        made = right.solve(aims, self.of_chest(*pole), edge, self.curve(FOREARM)[:, 0], hit=hit, plane=plane, strict=strict, partner=left)
        for arm, state in zip((right, left), made):
            self.store(arm.side, arm, *state)
        if self.both:
            hand = self.R["hand_r"]
            rear = self.P["hand_r"] + hand @ GRIP_R - GRIP_GAP * unit(hand @ (blade[61] - blade[60]))
            gap = np.linalg.norm(self.P["hand_l"] + self.R["hand_l"] @ GRIP_L - rear, axis=-1).max()
            if gap > .004:
                raise RuntimeError(f"{self.name}: left hand is {gap * 1000:.1f} mm off the hilt")
        if settle:
            # 벤 뒤에 날이 검축으로 도는 속도(도/프레임). 크면 다 내리친 팔이 되감기는 것처럼 보인다.
            hand = self.R["hand_r"]
            turning = log(hand[1:] @ np.swapaxes(hand[:-1], -1, -2))
            turning = np.degrees((turning * unit(hand[1:] @ (blade[61] - blade[60]))).sum(-1)) * PARTS
            turning = np.abs(turning[self.sample(settle[0]):self.sample(settle[1])]).max()
            if turning > 10:
                raise RuntimeError(f"{self.name}: blade rolls {turning:.0f} deg per frame after the hit, limit 10")

    def turn_hilt(self, arm, state, hit):
        """팔을 비틀지 않고도 날이 벨 방향을 보도록 손안에서 자루를 돌려 쥔다. 검끝과 자루의 자리는 그대로다."""
        _, _, hand, _, wrist = arm.fk(*state, arm.base, arm.origin)
        blade, i = self.blade, self.sample(hit)
        long = unit(blade[61] - blade[60])
        move = hand[i].T @ np.gradient(self.world(wrist + hand @ blade[61]), axis=0)[i]
        flat, want = unit(np.cross(blade[19] - blade[12], long)), unit(np.cross(move, long))
        angle = math.atan2(np.cross(flat, want) @ long, flat @ want)
        angle -= math.pi * round(angle / math.pi)  # 양날이라 반 바퀴는 같다
        spun = rotvec(angle * long)
        for v in (12, 19):
            blade[v] = blade[60] + spun @ (blade[v] - blade[60])
        first_pose(self.source, True)
        grip, turned = rig.pose.bones["Weapon_R"], self.turned["hand_r"]
        center = Matrix.Translation(((self.at["hand_r"] + turned @ blade[60]) / SCALE).tolist())
        grip.matrix = center @ Matrix((turned @ spun @ turned.T).tolist()).to_4x4() @ center.inverted() @ grip.matrix
        bpy.context.view_layer.update()
        self.basis["Weapon_R"] = grip.matrix_basis.copy()
        print(f"[swing] {self.name}: hilt turned {math.degrees(angle):.0f} deg in the hand")

    def offhand(self, OFFHAND, roll, limit=(-60, 72), pole=(.5, .45, -.9)):
        left, relaxed = Arm(self, "l", limit), (self.at["hand_l"], None, 3)
        aims = [(0, *relaxed)] + [(self.sample(f), np.array(p), None, w) for f, p, w in OFFHAND] + [(self.N - 1, *relaxed)]
        self.store("l", left, *left.solve(aims, self.of_chest(*pole), roll=roll, elbow_pull=.5)[0])

    def legs(self, moves):
        """moves[발] = ("step", 표) 또는 ("pivot", 표).
        step: 앞으로 디딘 거리, 발목 높이, 앞코 들림[, 바깥으로 디딘 거리, 좌우 회전]. pivot: 앞꿈치를 축으로 뒤꿈치 들림, 좌우 회전."""
        R, P, at, turned, N = self.R, self.P, self.at, self.turned, self.N
        for side in ("l", "r"):
            place(R, P, "thigh_" + side)
            foot, ball = "foot_" + side, "ball_" + side
            lever = turned[foot].T @ (at[ball] - at[foot])
            kind, keys = moves[side]
            if kind == "pivot":
                pivot = self.curve(keys, .4)
                R[foot] = turn(pivot[:, 1], pivot[:, 0]) @ turned[foot]
                R[ball] = turn(pivot[:, 1]) @ turned[ball]
                P[ball] = np.repeat(at[ball][None], N, 0)
                ankle = P[ball] - R[foot] @ lever
            else:
                step = self.curve({k: (*v, 0, 0)[:5] for k, v in keys.items()}, .3)
                R[foot] = turn(step[:, 4], -step[:, 2]) @ turned[foot]
                R[ball] = turn(step[:, 4], -np.maximum(step[:, 2], 0)) @ turned[ball]
                # 앞코를 들고 디딜 때 뒤꿈치가, 뒤꿈치를 들고 뗄 때 앞꿈치가 땅에 남도록 발목을 올린다.
                ankle = at[foot] + np.stack([step[:, 3] * (1 if side == "l" else -1), -step[:, 0], step[:, 1]], -1)
            thigh, shin = "thigh_" + side, "calf_" + side
            # 무릎은 골반과 발끝이 향하는 방향의 중간을 본다.
            pole = unit(R["pelvis"] @ np.array((0, -1, 0)) + 1.6 * R[foot] @ turned[foot].T @ unit(np.array((*(at[ball] - at[foot])[:2], 0))))
            P[foot] = ankle
            P[shin], *made_leg = leg(side, P[thigh], ankle, pole)
            for bone, made in zip((thigh, shin), made_leg):
                # 첫 자세의 다리 비틀림과 차이를 전 구간에 고르게 남겨 시작 자세를 지킨다.
                R[bone] = made @ made[0].T @ turned[bone] if np.degrees(np.linalg.norm(log(made[0].T @ turned[bone]))) < 1 else made

    def world(self, points):
        """함께 도는 좌표의 위치를 월드로 옮긴다."""
        return points if self.whirl is None else np.einsum("nij,nj->ni", self.whirl, points - self.at["ball_l"]) + self.at["ball_l"]

    def finish(self, clench, grasp=.6, hem=None, fist=None):
        """온몸의 회전을 더하고 망토를 흔든 뒤 굽는다. 왼손은 fist(없으면 오른손의 쥔 모양을 뒤집은 것)의 clench * grasp만큼 말아 쥔다.
        hem: 낮게 앉을 때 망토 밑단이 바닥을 뚫지 않게 막는 높이. 시작 자세의 밑단에서 잰다."""
        R, P, F, at, turned = self.R, self.P, self.F, self.at, self.turned
        facing = turn(.55 * self.chest[:, 0] + .45 * self.track[:, 3])
        if self.whirl is not None:
            for name in R:
                R[name] = self.whirl @ R[name]
            for name in P:
                P[name] = self.world(P[name])
            facing = self.whirl @ facing
        joints = np.array([at[c] for c in CAPE] + [np.array(rig.pose.bones[CAPE[-1]].tail) * SCALE])
        anchor = P["spine_03"] + R["spine_03"] @ (turned["spine_03"].T @ (joints[0] - at["spine_03"]))
        flow, shape = swing_cape(anchor, facing, self.chest[:, 1], joints, PARTS, floor=None if hem is None else joints[-1][2] + hem)
        # 양 끝에서는 첫 자세로 모은다.
        ease = np.clip(np.minimum((F - 1) / 3, (self.frames - F) / 5), 0, 1)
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
                    pb.rotation_quaternion = self.basis[pb.name].to_quaternion().slerp(fist[pb.name], grasp * clench[n])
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

    def __init__(self, clip, side, roll, wrist=27):
        self.clip, self.side, self.roll, self.wrist, self.hilt = clip, side, roll, wrist, None
        self.upper = head("lowerarm_" + side) - head("upperarm_" + side)
        self.fore = head("hand_" + side) - head("lowerarm_" + side)
        self.along = unit(self.fore)
        self.hinge = unit(np.cross(self.upper, self.fore))
        self.bent = math.acos(unit(self.upper) @ self.along)
        self.swing = np.stack([unit(np.cross(self.along, (0, 1, 0)))] * 2)
        self.swing[1] = np.cross(self.along, self.swing[0])
        self.palm = unit(head("middle_01_" + side) - head("hand_" + side))
        self.base, self.origin = clip.R["clavicle_" + side], clip.P["upperarm_" + side]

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
        return np.stack([over(8 - flex), over(flex - 128), over(np.abs(twist) - 75), over(wrist - self.wrist),
                         over(self.roll[0] - spin), over(spin - self.roll[1])], -1) * .9

    def solve(self, aims, pole, edge=None, roll=0, elbow_pull=.12, hit=None, plane=None, strict=False, partner=None):
        """aims: (샘플 번호, 손목 위치, 방향 또는 None, 가중치). 방향은 검끝으로 잰다. partner: 같은 자루를 쥐고 함께 풀 왼팔"""
        clip, blade = self.clip, self.clip.blade
        F, N = clip.F, clip.N
        arms = [self, partner] if partner else [self]
        long = blade[61] - blade[60]
        flat = unit(np.cross(blade[19] - blade[12], long))

        def residual(state, index, travel):
            (q, x), *other = state
            base, origin = self.base[index], self.origin[index]
            upper, lower, hand, elbow, wrist = self.fk(q, x, base, origin)
            out = [self.limits(q, x, hand, unit(wrist - elbow)), x[:, 2:] * .12, (x[:, 1:2] - np.radians(roll)[index, None]) * .6]
            # 팔꿈치가 몸 안쪽이나 위로 뒤집히지 않게 약하게 당긴다.
            out.append((1 - np.einsum("ij,ij->i", unit(elbow - origin), pole[index]))[:, None] * elbow_pull)
            goal = np.zeros((len(x), 6))
            for sample, where, axis, weight in aims:
                k = np.flatnonzero(index == sample)
                goal[k, :3] = (wrist[k] - where) * 30 * weight
                if axis is not None:
                    tip = hand[k] @ (long if clip.regrip is None else clip.regrip[sample] @ long)
                    goal[k, 3:] = (unit(tip) - axis) * 22 * weight
            out.append(goal)
            if travel is not None:
                out.append((np.einsum("nij,j->ni", hand, flat) * travel[index]).sum(-1, keepdims=True) * 40)
            for q, x in other:
                hilt = unit(hand @ long)
                rear = wrist + hand @ GRIP_R - GRIP_GAP * hilt
                _, _, hand, elbow, wrist = partner.fk(q, x, partner.base[index], partner.origin[index])
                out += [partner.limits(q, x, hand, unit(wrist - elbow)), x[:, 2:] * .12, x[:, 1:2] * .3,
                        (1 - np.einsum("ij,ij->i", unit(elbow - partner.origin[index]), partner.pole[index]))[:, None] * .3,
                        (wrist + hand @ GRIP_L - rear) * 900, (hand @ partner.hilt - hilt) * 12]
            return np.concatenate(out, -1)

        # 키마다 앞의 답에서 시작해 자세를 풀고 그 사이를 이어 초깃값으로 쓴다.
        lead = None
        if strict:
            lead = np.zeros((N, 3))
            tips = [p + d * np.linalg.norm(long) for _, p, d, _ in aims]
            if clip.whirl is not None:
                tips = [clip.whirl[a[0]] @ (p - clip.at["ball_l"]) for a, p in zip(aims, tips)]
            for k, (i, _, d, _) in enumerate(aims[1:-1], 1):
                if edge[0] <= F[i] <= edge[1]:
                    move = tips[k + 1] - tips[k - 1]
                    move = move if clip.whirl is None else clip.whirl[i].T @ move
                    lead[i] = unit(move - d * (move @ d)) * .5
        state, poses = [(np.eye(3)[None], np.zeros((1, 4))) for _ in arms], []
        for aim in aims:
            i = np.array([aim[0]])
            for _ in range(80):
                state = self.step(state, lambda s: residual(s, i, lead), 0)
            poses.append((aim[0], [(q[0], x[0]) for q, x in state]))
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
        everything, course, plane = np.arange(N), np.zeros((N, 3)), clip.curve(plane) if plane else 0
        for sweep in range(90):
            travel = None
            if edge and sweep > 60:
                travel = course
            elif edge and sweep > 15:
                _, _, hand, _, wrist = self.fk(*state[0], self.base, self.origin)
                axis = unit(hand @ long)
                move = np.gradient(clip.world(wrist + hand @ blade[61]), axis=0)
                if clip.whirl is not None:
                    move = np.einsum("nji,nj->ni", clip.whirl, move)
                move -= axis * (move * axis).sum(-1, keepdims=True)
                gate = np.clip(np.minimum(F - edge[0] + .7, edge[1] + .7 - F) / .7, 0, 1)
                # 느린 구간은 방향이 흔들리므로 빠를수록 크게 반영하고, 마지막에는 방향을 고정해 수렴시킨다.
                want = move / np.linalg.norm(move, axis=-1).max() * gate[:, None]
                # 구간 밖에서는 타격 순간의 칼날 면을 검의 방향을 따라 비틀지 않고 옮겨 목표로 삼는다.
                face = hand @ flat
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
            rear = wrist + hand @ GRIP_R - GRIP_GAP * unit(hand @ long)

            def gap(q, x):
                held, end = partner.fk(q, x, partner.base, partner.origin)[2::2]
                return end + held @ GRIP_L - rear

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
            if not partner:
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
        if smooth:
            # 첫 자세와 끝 자세는 멈춘 채 이어진다. 끝을 한 번씩 되풀이해 속도를 0으로 둔다.
            speed = np.concatenate([np.concatenate([log(np.swapaxes(q[:-1], -1, -2) @ q[1:]), np.diff(x, axis=0)], -1) for q, x in state], -1)
            speed = np.concatenate([np.zeros((1, size)), speed, np.zeros((1, size))])
            D = np.zeros((n + 1, n))
            D[np.arange(1, n), np.arange(1, n)] = 1
            D[np.arange(1, n), np.arange(n - 1)] = -1
            A = np.diff(D, axis=0)
            weight = 14.0 * np.array([1, 1, 1, .8, .7, .8, .8])
            for k in range(size):
                a = np.diff(speed[:, k])
                s = slice(k, None, size)
                H[s, s] += weight[k % 7] ** 2 * A.T @ A
                g[s] += weight[k % 7] ** 2 * A.T @ a
            for i in (0, n - 1):
                H[np.arange(i * size, i * size + size), np.arange(i * size, i * size + size)] += 1e9
        d = np.linalg.solve(H, -g).reshape(n, size)
        d *= np.minimum(1, .35 / np.maximum(np.abs(d).max(-1, keepdims=True), 1e-9)) if not smooth else min(1, .3 / np.abs(d).max())
        return move(d)
