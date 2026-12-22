"""궁수의 스킬 동작 여섯 개를 자세 표로 만든다. 기본 공격(motions.py)의 첫 자세에서 시작해 같은 자세로 돌아온다.

  Blender -b game/Archer_Game.blend --python skills.py                      # 결과를 같은 파일에 저장한다
  Blender -b game/Archer_Game.blend --python skills.py -- <경로> Snare ...  # 다른 파일에, 적은 동작만 저장한다

시간은 30fps 프레임(1부터), 각도는 도, 길이는 m다. 앞은 -Y, 궁수의 왼쪽(활)은 +X다.
"""
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Quaternion

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "knight_tripo"))
from motion import FINGERS, Layer, between, first_pose, head, leg, point, rig, rotvec, save, turn, unit

ARM = float(np.linalg.norm(head("lowerarm_l") - head("upperarm_l")) + np.linalg.norm(head("hand_l") - head("lowerarm_l")))
FEET = [part + side for part in ("thigh_", "calf_", "foot_") for side in "lr"]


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


def frame(yaw, pitch, cant):
    """조준 방향의 (오른쪽, 앞, 위) 축. cant는 활의 위쪽을 오른쪽으로 눕히는 각도다."""
    y, p, c = (np.radians(np.asarray(a, float)) for a in (yaw, pitch, cant))
    o = 0 * (y + p + c)
    ahead = np.stack([np.sin(y) * np.cos(p) + o, -np.cos(y) * np.cos(p) + o, np.sin(p) + o], -1)
    right = np.stack([-np.cos(y) + o, -np.sin(y) + o, o], -1)
    up = np.cross(right, ahead)
    top = np.cos(c)[..., None] * up + np.sin(c)[..., None] * right
    return np.stack([np.cross(ahead, top), ahead, top], -1)


def bow_frame():
    """왼손에서 본 활의 (오른쪽, 화살, 위쪽 끝) 축과, 왼손에서 시위의 오늬까지의 벡터. 기본 공격이 다 당긴 자세에서 잰다."""
    first_pose("Attack")
    bpy.context.scene.frame_set(16)
    mesh = bpy.data.objects["Weapon_Bow"]
    group = {g.index: g.name for g in mesh.vertex_groups}
    owner = [group[max(v.groups, key=lambda g: g.weight).group] for v in mesh.data.vertices]
    posed = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices
    part = lambda name: np.array([posed[i].co for i, o in enumerate(owner) if o == name])
    nock, hand = (np.array(rig.pose.bones[n].head) for n in ("string", "hand_l"))
    shaft, limbs = part("nocked_arrow"), part("Weapon_L")
    ahead = unit(shaft[np.linalg.norm(shaft - nock, axis=1).argmax()] - nock)
    top = limbs[limbs[:, 2].argmax()] - limbs[limbs[:, 2].argmin()]
    top = unit(top - ahead * (top @ ahead))
    held = np.array(rig.pose.bones["hand_l"].matrix.to_3x3().normalized()) @ np.array(rig.data.bones["hand_l"].matrix_local.to_3x3()).T
    return held.T @ np.stack([np.cross(ahead, top), ahead, top], -1), held.T @ (nock - hand)


GRIP, NOCK = bow_frame()


class Clip:
    def __init__(self, name, frames, when=None):
        self.name = name
        self.base = retime(bpy.data.actions["Attack"], frames, when or {1: 1, 31: 31})
        self.c = c = Layer(self.base)
        self.f = c.F
        # 활을 든 손과 시위를 당기는 손의 관계는 기본 공격 그대로 쓴다.
        held = np.swapaxes(c.R["hand_l"], -1, -2)
        self.pull = held @ c.R["hand_r"], np.einsum("nij,nj->ni", held, c.P["hand_r"] - c.P["hand_l"])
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
        parts = {"pelvis": (hips, ("pelvis", "hem_l", "hem_r")), "Abdomen": (waist, ("Abdomen",)), "neck_01": (neck, ("neck_01",)), "head": (face, ("head", "hair")),
                 "spine_03": (chest, ("spine_03", *(p + s for p in ("clavicle_", "upperarm_", "lowerarm_", "hand_") for s in "lr")))}
        for keys, names in parts.values():
            yaw, pitch, roll = self.k(keys).T
            c.turn(names, turn(0, pitch, roll) @ turn(yaw))

    def hang(self, hair, hem):
        """머리카락과 옷자락이 더 흔들리는 (좌우, 뒤로 들림). 앞 숙임과 반대로 처진다."""
        c = self.c
        yaw, lift = self.k(hair).T
        c.turn(["hair"], turn(yaw, lift))
        for s in "lr":
            c.turn(["hem_" + s], turn(0, self.k(hem)))

    def stand(self, right, left=None):
        """발은 (옆, 앞뒤, 높이, 좌우 회전, 뒤꿈치를 든 각도)를 첫 자세에서 더한다. 뒤꿈치를 들면 앞코가 제자리에 남는다."""
        c = self.c
        still = {1: (0, 0, 0, 0, 0), 2: (0, 0, 0, 0, 0)}
        c.place()
        feet = {}
        body = bpy.data.objects["archer"]
        group = {g.index: g.name for g in body.vertex_groups}
        for s, keys in (("r", right), ("l", left or still)):
            x, y, z, yaw, heel = self.k(keys).T
            foot = "foot_" + s
            sole = np.array([v.co for v in body.data.vertices if group[max(v.groups, key=lambda g: g.weight).group] == foot]) - head(foot)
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
        wide = 8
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

    def shoot(self, aim, line, reach, on, release, loose):
        """aim: (좌우, 위, 눕힘). line: 화살이 지나는 곳을 목에서 (오른쪽, 위)로 잰다. reach: 왼팔을 편 비율. on: 활을 겨눈 비율.

        다 당길 때까지 오른손은 시위에 붙어 가고, release 뒤에는 loose({프레임: 오른쪽 어깨에서의 위치})를 따라 거둔다."""
        c, f = self.c, self.f
        yaw, pitch, cant = self.k(aim).T
        T, level = frame(yaw, pitch, cant), frame(yaw, pitch, 0 * cant)
        on, reach = self.k(on), self.k(reach) * ARM
        side, up = self.k(line).T
        hold = T @ GRIP.T
        nock = hold @ NOCK
        ahead = T[..., 1]
        # 화살이 정한 선을 따라 놓이고 왼팔이 reach만큼 펴지는 곳에 활을 둔다.
        start = c.P["neck_01"] + level[..., 0] * side[:, None] + level[..., 2] * up[:, None] - nock
        gap = start - c.P["upperarm_l"]
        b, d = (gap * ahead).sum(-1), (gap ** 2).sum(-1) - reach ** 2
        inside = b * b - d
        if inside[on > .99].min() < 0:
            raise RuntimeError(f"{self.name}: arrow line is out of reach at {f[on > .99][inside[on > .99].argmin()]}")
        aimed = start + ahead * (-b + np.sqrt(np.maximum(inside, 0)))[:, None]
        turned = c.R["spine_03"] @ self.R0["spine_03"].T
        idle = c.P["upperarm_l"] + between(np.eye(3)[None].repeat(len(f), 0), turned, np.full(len(f), .5)) @ (self.P0["hand_l"] - self.P0["upperarm_l"])
        wrist = idle + (aimed - idle) * on[:, None]
        hand = between(np.repeat(self.R0["hand_l"][None], len(f), 0), hold, on)
        # 왼팔꿈치는 활의 왼쪽으로 빼야 시위가 아래팔에 닿지 않는다.
        c.arm("l", wrist, (-T[..., 0] - .45 * T[..., 2]) * on[:, None] + (1 - on[:, None]) * np.array((.8, .4, -.5)), hand)
        # 오른손
        grip, reachback = self.pull
        drawn = wrist + np.einsum("nij,nj->ni", hand, reachback)
        last = np.flatnonzero(f <= release)[-1]
        shoulder = c.P["upperarm_r"]
        path = {release: drawn[last] - shoulder[last], **loose, f[-1]: self.P0["hand_r"] - self.P0["upperarm_r"]}
        after_release = f > release
        target = np.where(after_release[:, None], shoulder + keyed(path, np.maximum(f, release)), drawn)
        elbow = .12 * level[..., 0] - level[..., 1] * (1, 1, 0) + (0, 0, .2)
        rest = np.array((-.75, .85, -.30))
        elbow = rest + (elbow - rest) * self.k({1: 0, 6: 1, 8: 1})[:, None]
        # 놓은 팔은 뒤로 뻗으므로 팔꿈치가 아래로 처지며 돌아온다.
        elbow = np.where(after_release[:, None], keyed({release: elbow[last], release + 6: (-.35, .45, -.9), f[-1] - 3: rest, f[-1]: rest}, np.maximum(f, release)), elbow)
        held = hand @ grip
        c.arm("r", target, elbow, hinge=1)
        wristed = np.swapaxes(c.R["lowerarm_r"], -1, -2) @ held
        ease = keyed({release: 0, release + 1: .1, release + 4: .75, release + 8: 1, f[-1] + 1: 1}, np.maximum(f, release))
        let = c.R["lowerarm_r"] @ between(np.repeat(wristed[last:last + 1], len(f), 0), np.repeat(wristed[:1], len(f), 0), ease)
        c.arm("r", target, elbow, np.where(after_release[:, None, None], let, held), hinge=1)

    def carry(self, on, aim, left, right, fingers, thumb):
        """쏘지 않는 동작의 두 팔. left와 right는 어깨에서 손목까지, aim은 든 활의 방향, fingers와 thumb은 오른손 손끝과 엄지 쪽이 보는 방향이다.

        on은 첫 자세에서 이 자세로 옮긴 비율이다."""
        c, f, on = self.c, self.f, self.k(on)
        turned = c.R["spine_03"] @ self.R0["spine_03"].T
        start = {s: turned @ (self.P0["hand_" + s] - self.P0["upperarm_" + s]) for s in "lr"}
        hold = lambda way, side: np.stack([way, side, np.cross(way, side)], -1)
        square = lambda way, side: hold(way, unit(side - way * (side * way).sum(-1, keepdims=True)))
        palm = square(unit(head("middle_r") - head("hand_r")), head("index_r") - head("pinky_r"))
        hands = {"l": frame(*self.k(aim).T) @ GRIP.T, "r": square(unit(self.k(fingers)), self.k(thumb)) @ palm.T}
        for s, keys, pole in (("l", left, (1, .3, -.4)), ("r", right, (-.6, .6, -.6))):
            wrist = c.P["upperarm_" + s] + start[s] + (self.k(keys) - start[s]) * on[:, None]
            hand = between(turned @ self.R0["hand_" + s], hands[s], on)
            c.arm(s, wrist, np.repeat([pole], len(f), 0), hand, hinge=float(s == "r"))

    def open_hand(self, start, end):
        """활을 쥐지 않은 오른손의 굽은 손가락을 편다."""
        for pb in rig.pose.bones:
            if pb.name.startswith(FINGERS) and pb.name.endswith("_r"):
                bent = self.c.start[0][pb.name].to_quaternion()
                for t, k in ((1, 0), (start, .8), (end, .8), (self.f[-1], 0)):
                    pb.rotation_quaternion = bent.slerp(Quaternion(), k)
                    pb.keyframe_insert("rotation_quaternion", frame=t, group=pb.name)

    def store(self):
        """처음과 끝을 기본 공격의 첫 자세에 정확히 맞춰 저장한다."""
        c = self.c
        for n in c.names:
            off = c.R[n][0].T @ self.R0[n]
            near = np.clip(1 - (self.f - 1) / 5, 0, 1) + np.clip(1 - (self.f[-1] - self.f) / 5, 0, 1)
            c.R[n] = between(c.R[n], c.R[n] @ off, near)
        c.store(self.name)
        bpy.data.actions.remove(self.base)


STILL = (0, 0, 0)


def wind():
    """301 바람살: 몸을 뒤로 젖혀 바람을 싣고 앞으로 쏠리며 가볍게 쏜다. 두 번째 바람 화살(0.65~0.775초)까지 활을 겨눈다."""
    m = Clip("Skill", 31, {1: 1, 8: 8, 12: 12, 16: 16, 17.5: 17.5, 25: 20, 31: 31})
    m.body(pelvis={1: STILL, 6: (0, .07, -.05), 12: (0, .12, -.09), 15: (0, .12, -.10), 17.5: (.01, .01, -.10), 24: (.01, .02, -.08), 30: STILL, 31: STILL},
           hips={1: STILL, 6: (-22, -2, 0), 12: (-30, 0, 0), 15: (-32, 0, 0), 18: (-24, 8, 0), 24: (-24, 7, 0), 30: STILL, 31: STILL},
           waist={1: STILL, 6: (-28, -8, 0), 12: (-34, -10, 0), 15: (-34, -9, 0), 18: (-28, 12, 0), 24: (-28, 10, 0), 30: STILL, 31: STILL},
           chest={1: STILL, 6: (-26, -12, 0), 12: (-28, -14, 0), 15: (-28, -13, 0), 18: (-28, 15, 0), 24: (-28, 12, 0), 30: STILL, 31: STILL},
           neck={1: STILL, 6: (-10, -4, 0), 14: (-10, -4, 0), 18: (-8, 8, 0), 24: (-8, 6, 0), 30: STILL, 31: STILL},
           face={1: STILL, 6: (0, 0, 0), 14: (0, 2, 4), 18: (0, 5, 3), 24: (0, 4, 0), 30: STILL, 31: STILL})
    m.hang(hair={1: (0, 0), 6: (0, -10), 13: (0, 4), 16: (-10, 12), 19: (-42, 34), 22: (-34, 24), 25: (-38, 28), 31: (0, 0)},
           hem={1: 0, 8: -3, 15: 2, 18: 14, 24: 8, 31: 0})
    m.stand(right={(1, 7): (0, 0, 0, 0, 0), 9.5: (-.03, .15, .075, -8, 10), (12, 22): (-.06, .294, 0, -18, 0), 24.5: (-.03, .15, .075, -8, 14), (27, 31): (0, 0, 0, 0, 0)})
    m.shoot(aim={1: (0, 0, 40), 6: (0, 14, 34), (12, 24.5): (0, 0, 0), 31: (0, 0, 20)},
            line={1: (.12, .0), 7: (.14, .06), (12, 31): (.14, .07)}, reach={1: .8, 7: .83, 11: .97, (14, 25): .985, 31: .9},
            on={1: 0, 6: 1, 24.5: 1, 30: 0, 31: 0}, release=16,
            loose={18.5: (-.21, .21, .04), 21: (-.30, .27, -.02), 24.5: (-.31, .16, -.12), 28: (-.20, -.08, -.22)})
    m.store()


def hawk():
    """303 매의 눈: 손을 눈썹에 대고 먼 곳을 겨냥해 본 뒤, 두 팔을 날개처럼 펼친다. 날개 연출이 0.25~0.6초에 다 펴지므로 그때 맞춘다."""
    m = Clip("Hawk", 40, {1: 1, 40: 1})
    m.body(pelvis={1: STILL, 5.5: (0, -.01, -.10), 8.5: (0, -.02, -.11), 15: (0, .0, .01), 27: (0, .0, .0), 38: STILL, 40: STILL},
           hips={1: STILL, 5.5: (4, 6, 0), 8.5: (4, 6, 0), 15: (6, -4, 0), 27: (6, -3, 0), 38: STILL, 40: STILL},
           waist={1: STILL, 5.5: (14, 12, 0), 8.5: (14, 13, 0), 15: (16, -10, 0), 27: (16, -8, 0), 38: STILL, 40: STILL},
           chest={1: STILL, 5.5: (24, 16, 0), 8.5: (24, 17, 0), 15: (32, -18, 0), 27: (32, -15, 0), 38: STILL, 40: STILL},
           neck={1: STILL, 5.5: (6, 8, 0), 8.5: (0, 8, 0), 15: (4, -10, 0), 27: (4, -8, 0), 38: STILL, 40: STILL},
           face={1: STILL, 5.5: (8, 2, 0), 8.5: (-10, 0, 0), 15: (0, -8, 0), 27: (0, -6, 0), 38: STILL, 40: STILL})
    m.hang(hair={1: (0, 0), 5.5: (0, -8), 8.5: (0, 0), 12: (0, -16), 17: (0, 16), 23: (0, 6), 40: (0, 0)},
           hem={1: 0, 5.5: 5, 8.5: 5, 14: -3, 19: 4, 40: 0})
    m.stand(right={1: (0, 0, 0, 0, 0), 40: (0, 0, 0, 0, 0)})
    m.carry(on={1: 0, 5.5: 1, 27: 1, 38: 0, 40: 0},
            aim={(1, 8.5): (10, -10, 30), (15, 27): (70, 24, -8), 40: (10, -10, 30)},
            left={(1, 8.5): (.10, -.28, -.22), (15, 27): (.34, -.10, .19), 40: (.12, -.30, -.16)},
            right={(1, 8.5): (.0, -.185, .25), 11.5: (-.20, -.26, .18), (15, 27): (-.36, -.04, .20), 40: (-.20, -.16, -.20)},
            fingers={(1, 8.5): (.88, -.38, .12), (15, 27): (-.80, -.10, .60), 40: (-.5, -.5, -.5)},
            thumb={(1, 8.5): (.25, .8, -.1), (15, 27): (.5, -.45, .75), 40: (.4, -.6, .6)})
    m.store()
    m.open_hand(5.5, 27)


def snare():
    """302 덩굴 올가미: 무릎을 꿇듯 낮게 앉아 활을 눕히고 다리 높이로 쏜다."""
    m = Clip("Snare", 37, {1: 1, 8: 8, 12: 12, 16: 16, 18: 17.5, 27: 20, 37: 31})
    m.body(pelvis={1: STILL, 9: (.0, .10, -.33), (12, 24): (.0, .10, -.36), 36: STILL, 37: STILL},
           hips={1: STILL, 9: (-24, 6, 0), (12, 24): (-26, 6, 0), 36: STILL, 37: STILL},
           waist={1: STILL, 9: (-26, 12, 0), (12, 16): (-28, 10, 0), 18: (-32, 9, 0), 24: (-30, 10, 0), 36: STILL, 37: STILL},
           chest={1: STILL, 9: (-24, 14, 0), (12, 16): (-28, 11, 0), 18: (-33, 10, 0), 24: (-30, 12, 0), 36: STILL, 37: STILL},
           neck={1: STILL, 9: (-10, 14, 4), (12, 24): (-10, 12, 5), 36: STILL, 37: STILL},
           face={1: STILL, 9: (0, 6, 8), (12, 24): (0, 6, 8), 36: STILL, 37: STILL})
    m.hang(hair={1: (0, 0), 6: (0, -14), 11: (0, 4), 16: (0, 0), 19: (0, 10), 24: (0, 0), 31: (0, 7), 37: (0, 0)},
           hem={1: 0, 9: 6, 20: 6, 37: 0})
    m.stand(right={1: (0, 0, 0, 0, 0), 5: (-.03, .20, .05, -4, 20), 9: (-.05, .40, 0, -8, 42), (12, 25): (-.05, .40, 0, -8, 46), 30: (-.02, .2, .05, -4, 20), 35: (0, 0, 0, 0, 0), 37: (0, 0, 0, 0, 0)})
    m.shoot(aim={1: (0, 0, 50), 9: (0, -6, 38), (12, 20): (0, 0, 35), 37: (0, 0, 50)},
            line={1: (.12, -.02), (8, 37): (.20, .02)}, reach={1: .8, 8: .84, 11: .975, (14, 22): .985, 37: .9},
            on={1: 0, 7: 1, 22: 1, 36: 0, 37: 0}, release=16,
            loose={18: (-.26, .20, .02), 20.5: (-.31, .22, -.04), 25: (-.30, .10, -.14), 31: (-.20, -.10, -.22)})
    m.store()


def rain():
    """304 화살비: 뒤로 젖히며 활을 하늘로 들어 올려 쏘고, 화살이 오르는 곳을 올려다본다."""
    m = Clip("Rain", 34, {1: 1, 6: 8, 9: 11.5, 12: 16, 14: 17.5, 24: 21, 34: 31})
    m.body(pelvis={1: STILL, 4.5: (.0, .02, -.08), (10, 18): (-.01, -.03, -.02), 33: STILL, 34: STILL},
           hips={1: STILL, 5: (-16, 2, 0), (10, 18): (-26, -8, 0), 33: STILL, 34: STILL},
           waist={1: STILL, 4.5: (-16, 8, 0), (10, 13): (-26, -18, 2), 20: (-26, -14, 2), 33: STILL, 34: STILL},
           chest={1: STILL, 4.5: (-12, 10, 0), (10, 13): (-24, -27, 4), 20: (-26, -20, 4), 33: STILL, 34: STILL},
           neck={1: STILL, 4.5: (-6, 0, 0), (10, 19): (-8, -28, 2), 32: STILL, 34: STILL},
           face={1: STILL, 5: (0, -14, 0), (10, 20): (0, -40, 0), 32: STILL, 34: STILL})
    m.hang(hair={1: (0, 0), 5: (-4, 10), 9: (0, -8), 12: (0, -8), 15: (0, -14), 20: (0, -8), 28: (0, 0), 34: (0, 0)},
           hem={1: 0, 5: 4, 10: -4, 18: -2, 34: 0})
    m.stand(right={1: (0, 0, 0, 0, 0), 4: (-.02, .10, .05, -6, 8), (7, 24): (-.04, .20, 0, -12, 0), 28: (-.02, .10, .05, -6, 10), 32: (0, 0, 0, 0, 0), 34: (0, 0, 0, 0, 0)})
    m.shoot(aim={1: (0, 0, 20), 5: (0, 20, 10), (10, 17): (0, 62, 0), 28.5: (0, 26, 0), 34: (0, 10, 20)},
            line={1: (.12, .0), (6, 34): (.15, .05)}, reach={1: .8, 6: .84, 9: .97, (11, 18): .985, 34: .9},
            on={1: 0, 5: 1, 24: 1, 33: 0, 34: 0}, release=12,
            loose={13.5: (-.20, .12, .02), 16: (-.30, .16, -.08), 21: (-.30, .04, -.20), 27: (-.20, -.12, -.24)})
    m.store()


def silence():
    """305 고요의 화살: 발을 모아 곧게 서서 고개를 숙이고 조용히 당긴다. 놓은 뒤에도 몸은 흔들리지 않는다."""
    m = Clip("Silence", 40, {1: 1, 8: 8, 12: 12, 16: 16, 18: 17.5, 28: 20, 40: 31})
    m.body(pelvis={1: STILL, 8: (.03, -.05, .015), (12, 26): (.03, -.06, .02), 39: STILL, 40: STILL},
           hips={1: STILL, 8: (-34, 0, 0), (12, 26): (-38, 0, 0), 39: STILL, 40: STILL},
           waist={1: STILL, 8: (-34, -2, 0), (12, 26): (-38, -3, 0), 39: STILL, 40: STILL},
           chest={1: STILL, 8: (-26, -2, 0), (13, 16): (-30, -4, 0), 18: (-32, -4, 0), 26: (-30, -3, 0), 39: STILL, 40: STILL},
           neck={1: STILL, 8: (-10, 8, 0), (12, 26): (-10, 10, 0), 39: STILL, 40: STILL},
           face={1: STILL, 8: (0, 14, 6), (12, 26): (-2, 20, 7), 39: STILL, 40: STILL})
    m.hang(hair={1: (0, 0), 8: (0, 4), 16: (0, -2), 19: (0, 3), 26: (0, 0), 40: (0, 0)}, hem={1: 0, 40: 0})
    m.stand(right={1: (0, 0, 0, 0, 0), 5: (.10, -.08, .04, -16, 8), (9, 28): (.20, -.15, 0, -36, 0), 33: (.10, -.08, .04, -16, 8), 38: (0, 0, 0, 0, 0), 40: (0, 0, 0, 0, 0)})
    m.shoot(aim={1: (0, 0, 20), 8: (0, 0, 4), (12, 26): (0, 0, 0), 40: (0, 0, 20)},
            line={1: (.12, .0), (8, 40): (.13, .06)}, reach={1: .8, 8: .82, 12: .96, (15, 28): .985, 40: .9},
            on={1: 0, 7: 1, 28: 1, 39: 0, 40: 0}, release=16,
            loose={18: (-.13, .03, .07), (22, 27): (-.10, -.10, .10), 33: (-.16, -.14, -.10)})
    m.store()


def star():
    """306 별빛 관통: 활을 하늘로 들었다가 크게 벌려 앉으며 끝까지 당기고, 놓는 순간 온몸이 앞으로 쏠린다."""
    m = Clip("Star", 43, {1: 1, 7: 8, 12: 12, 16: 16, 17.5: 17.5, 28: 20, 43: 31})
    m.body(pelvis={1: STILL, 5: (0, .02, .0), 12: (-.01, .20, -.22), 16: (-.01, .24, -.25), 18.5: (.01, .10, -.22), 28: (.01, .11, -.20), 41: STILL, 43: STILL},
           hips={1: STILL, 5: (-14, -4, 0), 12: (-34, 2, 0), 16: (-38, 2, 0), 19: (-44, 6, 0), 28: (-42, 5, 0), 41: STILL, 43: STILL},
           waist={1: STILL, 5: (-16, -8, 0), 12: (-32, -4, 0), 16: (-36, -6, 0), 19: (-46, 12, 0), 28: (-44, 9, 0), 41: STILL, 43: STILL},
           chest={1: STILL, 5: (-16, -12, 0), 12: (-26, -8, 0), 16: (-28, -10, 0), 19: (-42, 14, 0), 28: (-38, 10, 0), 41: STILL, 43: STILL},
           neck={1: STILL, 5: (-6, -10, 0), 12: (-10, 0, 0), 16: (-10, 0, 0), 19: (-12, 8, 0), 28: (-10, 6, 0), 41: STILL, 43: STILL},
           face={1: STILL, 5: (0, -20, 0), 12: (0, 3, 3), 16: (0, 4, 3), 19: (0, 4, 0), 28: (0, 2, 0), 41: STILL, 43: STILL})
    m.hang(hair={1: (0, 0), 5: (0, 8), 10: (0, -14), 16: (0, -4), 18: (-26, 18), 21: (-46, 36), 26: (-34, 16), 31: (-24, 12), 43: (0, 0)},
           hem={1: 0, 9: -4, 16: 0, 19: 10, 25: 4, 43: 0})
    m.stand(right={1: (0, 0, 0, 0, 0), 5: (-.04, .24, .08, -12, 14), (10, 16): (-.08, .56, 0, -30, 0), 19: (-.08, .56, 0, -30, 16), 28: (-.08, .56, 0, -30, 12), 34: (-.04, .26, .07, -12, 14), 40: (0, 0, 0, 0, 0), 43: (0, 0, 0, 0, 0)})
    m.shoot(aim={1: (0, 10, 20), 6: (0, 52, 8), 8: (0, 44, 6), (13.5, 27): (0, 0, 0), 34: (0, 10, 6), 43: (0, 0, 20)},
            line={1: (.12, .0), 7: (.14, .06), (13, 43): (.14, .07)}, reach={1: .8, 7: .84, 11: .97, (14, 28): .985, 43: .9},
            on={1: 0, 5.5: 1, 28: 1, 41: 0, 43: 0}, release=16,
            loose={17.5: (-.18, .20, .06), 20: (-.22, .37, .05), 26: (-.24, .35, -.02), 34: (-.24, .06, -.20)})
    m.store()


CLIPS = {"Skill": wind, "Hawk": hawk, "Snare": snare, "Rain": rain, "Silence": silence, "Star": star}
extra = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
for name in [n for n in extra if n in CLIPS] or CLIPS:
    CLIPS[name]()
if extra and extra[0] in CLIPS:
    sys.argv = sys.argv[:sys.argv.index("--")]
save()
