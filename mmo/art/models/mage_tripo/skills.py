"""마법사의 스킬 동작 여섯 개를 자세 표로 만든다. 필드 대기(motions.py)의 첫 자세에서 시작해 같은 자세로 돌아온다.

  Blender -b game/Mage_Game.blend --python skills.py                      # 결과를 같은 파일에 저장한다
  Blender -b game/Mage_Game.blend --python skills.py -- <경로> Bolt ...   # 다른 파일에, 적은 동작만 저장한다

시간은 50fps 프레임(1부터), 각도는 도, 길이는 m다. 앞은 -Y, 마법사의 오른쪽(지팡이)은 -X다.
"""
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Quaternion

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "knight_tripo"))
from motion import FINGERS, Stance, between, first_pose, head, point, rest, retime, rig, rotvec, save, turn, unit

REACH = .985 * float(np.linalg.norm(head("lowerarm_l") - head("upperarm_l")) + np.linalg.norm(head("hand_l") - head("lowerarm_l")))
BUTT = .646  # 손목에서 지팡이 끝까지. 머리까지는 1.154m다.
MIRROR = np.array((-1.0, 1, 1))


def staff_in_hand():
    """오른손에서 본 지팡이 머리 쪽 방향과, 손목에서 지팡이까지의 가장 짧은 벡터"""
    _, R, P = first_pose("Idle")
    posed = bpy.data.objects["Weapon_Staff"].evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices
    points = np.array([v.co for v in posed])
    along = unit(points[points[:, 2].argmax()] - points[points[:, 2].argmin()])
    middle = points.mean(0)
    axis = np.linalg.svd(points - middle)[2][0]
    axis *= np.sign(axis @ along)
    gap = middle - P["hand_r"]
    return R["hand_r"].T @ axis, R["hand_r"].T @ (gap - axis * (gap @ axis))


STAFF, PALM = staff_in_hand()
LEFT_PALM = PALM * MIRROR * 1.09  # 왼손 모델의 손바닥이 더 두껍다.
CURL = {"index": 66, "middle": 84, "ring": 90, "pinky": 94, "thumb": -10}  # 지팡이를 쥔 왼손가락이 굽은 각도


def heading(yaw, pitch):
    """yaw는 왼쪽(+), pitch는 위(+). 90도를 넘으면 뒤로 넘어간다."""
    y, p = np.radians(yaw), np.radians(pitch)
    return np.stack([np.sin(y) * np.cos(p), -np.cos(y) * np.cos(p), np.sin(p)], -1)


def held(fore, side, way):
    """아래팔이 fore로 돌아 있을 때 막대가 way를 보게 쥔 손. 아래팔을 먼저 돌려 맞추고 모자란 만큼만 손목을 꺾는다."""
    stick = STAFF if side == "r" else STAFF * MIRROR
    axis = unit(head("hand_" + side) - head("lowerarm_" + side))
    local = np.einsum("nji,nj->ni", fore, way)
    flat = lambda v: v - axis * (v @ axis)[..., None]
    a, b = flat(stick), flat(local)
    roll = np.unwrap(np.arctan2(np.cross(a, b) @ axis, b @ a))
    roll -= 2 * np.pi * np.round(np.median(roll) / (2 * np.pi))
    return point(fore @ rotvec(roll[:, None] * axis), stick, way)


class Clip(Stance):
    def __init__(self, name, frames):
        super().__init__(name, retime(bpy.data.actions["Idle"], frames, {1: 1, frames: 1}), bpy.data.objects["mage"])

    def hang(self, left, right=None):
        """로브 앞자락을 더 돌린 (옆으로, 뒤로). 다리가 로브를 뚫지 않게 벌린다."""
        for s, keys in (("l", left), ("r", right or left)):
            out, back = self.k(keys).T
            self.c.turn(["hem_" + s], turn(0, back, out if s == "l" else -out))

    def arms(self, on, aim, right, left, fingers, thumb, grip=None, at=.3, slide=None, plant=None, elbow=(-.8, .7, -.5), other=(.8, .7, -.5)):
        """right와 left는 어깨에서 손목까지, aim은 지팡이 머리가 보는 (좌우, 위), fingers와 thumb은 왼손 손끝과 엄지 쪽이 보는 방향이다.

        on: 첫 자세에서 이 자세로 옮긴 비율. grip: 왼손도 지팡이를 쥔 비율, at은 두 손의 간격(+는 머리 쪽).
        slide: 오른손을 지팡이 머리 쪽으로 밀어 올려 쥔 거리. plant: 지팡이 끝을 땅에 댄 비율."""
        c, f = self.c, self.f
        n = len(f)
        none = {1: 0, f[-1]: 0}
        on, grip, slide, plant = (self.k(k or none) for k in (on, grip, slide, plant))
        way = heading(*self.k(aim).T)
        turned = c.R["spine_03"] @ self.R0["spine_03"].T
        start = {s: turned @ (self.P0["hand_" + s] - self.P0["upperarm_" + s]) for s in "lr"}
        goal = {s: start[s] + (self.k(k) - start[s]) * on[:, None] for s, k in (("l", left), ("r", right))}
        for s, sign in (("l", 1), ("r", -1)):
            up = np.degrees(np.arcsin(np.clip(unit(goal[s])[:, 2], 0, 1)))
            c.turn(["clavicle_" + s], turn(0, 0, sign * .26 * up))
        c.place()

        def limit(s, wrist):
            span = wrist - c.P["upperarm_" + s]
            far = np.linalg.norm(span, axis=-1, keepdims=True)
            # 팔이 다 펴지며 튀지 않게 끝에서 부드럽게 멈춘다.
            soft = REACH * .94
            return c.P["upperarm_" + s] + span / far * np.where(far > soft, soft + (REACH - soft) * np.tanh((far - soft) / (REACH - soft)), far)

        def bend(s, wrist, pole, make):
            keep = {b + s: c.R[b + s].copy() for b in ("upperarm_", "lowerarm_", "hand_")}
            pole = np.broadcast_to(self.k(pole) if isinstance(pole, dict) else pole, (n, 3))
            c.arm(s, wrist, pole, hinge=1)
            hand = make(c.R["lowerarm_" + s].copy())
            for b, R in keep.items():
                c.R[b] = R
            c.arm(s, wrist, pole, hand, hinge=1)
            return hand

        base = {s: turned @ self.R0["hand_" + s] for s in "lr"}
        wrist = c.P["upperarm_r"] + goal["r"]
        grounded = (BUTT + slide) * way[:, 2] + .012
        wrist[:, 2] += (grounded - wrist[:, 2]) * plant
        wrist = limit("r", wrist)
        hand = bend("r", wrist, elbow, lambda fore: between(base["r"], held(fore, "r", way), on))
        stick = hand @ STAFF
        across = unit(self.k(thumb))
        ahead = unit(self.k(fingers))
        across = unit(across - ahead * (across * ahead).sum(-1, keepdims=True))
        shape = lambda a, b: np.stack([a, b, np.cross(a, b)], -1)
        tips = unit(head("middle_l") - head("hand_l"))
        side = head("thumb_l") - head("hand_l")
        free = shape(ahead, across) @ shape(tips, unit(side - tips * (side @ tips))).T
        open_wrist = c.P["upperarm_l"] + goal["l"]
        aimed = open_wrist
        for _ in range(3):
            holding = {}
            keep = {b: c.R[b].copy() for b in ("upperarm_l", "lowerarm_l", "hand_l")}

            def make(fore):
                holding["hand"] = held(fore, "l", stick)
                return between(between(base["l"], free, on), holding["hand"], grip)

            bend("l", limit("l", aimed), other, make)
            line = wrist + hand @ PALM + stick * at - holding["hand"] @ LEFT_PALM
            aimed = open_wrist + (line - open_wrist) * grip[:, None]
            last = {b: c.R[b] for b in keep}
            c.R.update(keep)
        c.R.update(last)
        c.place()
        full = grip > .99
        if full.any():
            miss = np.linalg.norm(c.P["hand_l"] - line, axis=-1)[full]
            print(f"[skills] {self.name}: left grip misses by {miss.max() * 1000:.0f} mm at {f[full][miss.argmax()]:.2f}")
        self.slide, self.grip = slide, grip

    def store(self, spread):
        """spread는 왼손을 편 비율이다. 지팡이를 쥔 동안에는 감아쥔다."""
        spread = np.clip(self.k(spread), 0, 1) * (1 - self.grip)
        super().store()
        basis = self.c.start[0]
        for n in [n for n in basis if n.startswith(FINGERS) and n.endswith("_l")]:
            # 손가락 뼈는 하나씩이라 뿌리에서 손바닥 쪽으로 굽힌다. 오른손은 모델이 이미 쥔 모양이다.
            pb, now = rig.pose.bones[n], basis[n].to_quaternion()
            way = np.array(rig.data.bones[n].tail_local - rig.data.bones[n].head_local)
            axis = rest(n).T @ unit(np.cross(way, PALM * MIRROR))
            for i in range(0, len(self.f), 4):
                fold = Quaternion(axis.tolist(), float(np.radians(CURL[n[:-2]] * self.grip[i])))
                pb.rotation_quaternion = fold @ now.slerp(Quaternion(), float(spread[i]))
                pb.keyframe_insert("rotation_quaternion", frame=float(self.f[i]), group=n)
        if self.slide.any():
            pb = rig.pose.bones["Weapon_R"]
            home, along = np.array(basis["Weapon_R"].translation), rest("Weapon_R").T @ STAFF
            for i in range(0, len(self.f), 4):
                pb.location = home - along * self.slide[i]
                pb.keyframe_insert("location", frame=float(self.f[i]), group=pb.name)


STILL = (0, 0, 0)
FLAT = (0, 0, 0, 0, 0)


def bolt():
    """201 마력탄: 지팡이를 두 손으로 허리에 끼고 몸을 틀어 모았다가, 왼발을 내디디며 창처럼 곧게 내질러 쏜다."""
    m = Clip("Bolt", 61)
    m.body(pelvis={1: STILL, 14: (-.02, .12, -.10), 23: (-.02, .14, -.12), 29: (.02, -.17, -.18), 33: (.02, -.13, -.16), 42: (.02, -.13, -.15), 60: STILL, 61: STILL},
           hips={1: STILL, 14: (-32, 2, 0), 23: (-36, 2, 0), 29: (-14, 8, 0), 42: (-14, 6, 0), 60: STILL, 61: STILL},
           waist={1: STILL, 14: (-46, 0, 0), 23: (-54, -2, 0), 29: (-30, 14, 0), 33: (-32, 8, 0), 42: (-32, 9, 0), 60: STILL, 61: STILL},
           chest={1: STILL, 14: (-56, 0, 0), 23: (-66, -3, 0), 29: (-42, 17, 0), 33: (-45, 8, 0), 42: (-45, 10, 0), 60: STILL, 61: STILL},
           neck={1: STILL, 14: (-22, 4, 0), 23: (-26, 4, 0), 29: (-14, 8, 0), 42: (-14, 5, 0), 60: STILL, 61: STILL},
           face={1: STILL, 14: (2, 4, 0), 23: (2, 6, 0), 29: (0, 5, 0), 42: (0, 2, 0), 60: STILL, 61: STILL})
    m.hang(left={1: (0, 0), 18: (10, 1), 24: (8, 2), 29: (0, 4), 40: (0, 2), 61: (0, 0)})
    m.stand(right={1: FLAT, 61: FLAT},
            left={(1, 17): FLAT, 22: (-.03, -.17, .11, -4, 6), (27, 43): (-.08, -.36, 0, -8, 0), 50: (-.03, -.17, .08, -4, 8), (57, 61): FLAT})
    m.arms(on={1: 0, 12: 1, 44: 1, 59: 0, 61: 0},
           aim={1: (14, 49), 12: (10, 10), (16, 23): (4, 0), 29: (3, 1), 33: (3, 10), 38: (3, 5), 44: (6, 10), 61: (14, 49)},
           right={1: (-.216, -.257, -.279), 14: (-.165, .09, -.28), 23: (-.165, .12, -.27), 26: (-.18, -.06, -.22), 29: (-.13, -.29, -.21), 33: (-.14, -.20, -.22), 44: (-.14, -.20, -.22), 61: (-.216, -.257, -.279)},
           left={1: (.05, -.11, -.45), 12: (-.05, -.30, -.25), 44: (-.05, -.35, -.2), 61: (.05, -.11, -.45)},
           fingers={1: (0, -.6, -.8), 61: (0, -.6, -.8)}, thumb={1: (-.6, -.6, .4), 61: (-.6, -.6, .4)},
           grip={1: 0, 5: 0, 12: 1, 43: 1, 50: 0, 61: 0}, at=.21, slide={1: 0, 5: 0, 16: -.09, 44: -.09, 57: 0, 61: 0})
    m.store({1: 0, 61: 0})


def meteor():
    """202 운석: 지팡이를 하늘로 치켜들어 부르고, 운석이 떨어지는 1.0~1.5초에 온몸으로 끌어내린다."""
    m = Clip("Meteor", 116)
    m.body(pelvis={1: STILL, 12: (0, .02, -.10), 32: (0, .01, .02), 52: (0, .02, .02), 62: (0, .07, -.01), 76: (.02, -.20, -.22), 88: (.02, -.19, -.21), 114: STILL, 116: STILL},
           hips={1: STILL, 12: (-6, 4, 0), 32: (0, -4, 0), 52: (0, -4, 0), 62: (-6, -5, 0), 76: (6, 12, 0), 88: (6, 11, 0), 114: STILL, 116: STILL},
           waist={1: STILL, 12: (-8, 12, 0), 32: (-2, -10, 0), 52: (0, -11, 0), 62: (-10, -14, 0), 76: (10, 20, 0), 88: (9, 18, 0), 114: STILL, 116: STILL},
           chest={1: STILL, 12: (-10, 14, 0), 32: (-2, -16, 0), 52: (0, -17, 0), 62: (-14, -21, 0), 76: (14, 26, 0), 88: (12, 22, 0), 114: STILL, 116: STILL},
           neck={1: STILL, 12: (-2, 8, 0), 32: (0, -18, 0), 54: (0, -18, 0), 66: (0, -8, 0), 76: (2, 8, 0), 88: (2, 6, 0), 114: STILL, 116: STILL},
           face={1: STILL, 12: (0, 8, 0), 32: (0, -22, 0), 54: (0, -22, 0), 66: (0, -6, 0), 76: (0, -2, 0), 88: (0, -2, 0), 114: STILL, 116: STILL})
    m.hang(left={1: (0, 0), 76: (0, 6), 88: (0, 4), 116: (0, 0)})
    m.stand(right={1: FLAT, 116: FLAT},
            left={(1, 60): FLAT, 67: (-.02, -.18, .13, -4, 4), (74, 92): (-.04, -.36, 0, -8, 0), 100: (-.02, -.18, .09, -4, 8), (108, 116): FLAT})
    m.arms(on={1: 0, 12: 1, 92: 1, 113: 0, 116: 0},
           aim={1: (14, 49), 12: (18, 28), 30: (14, 82), 38: (-14, 80), 46: (20, 78), 52: (10, 88), 63: (2, 116), 70: (3, 72), 76: (6, -9), 88: (6, -11), 116: (14, 49)},
           right={1: (-.216, -.257, -.279), 12: (-.10, -.26, -.30), 30: (-.17, -.17, .38), 52: (-.17, -.15, .40), 63: (-.18, .0, .38), 70: (-.12, -.32, .24), 76: (-.08, -.37, -.28), 88: (-.08, -.35, -.30), 116: (-.216, -.257, -.279)},
           left={1: (.05, -.11, -.45), 12: (.02, -.34, -.18), 32: (.24, -.20, .34), 54: (.24, -.19, .36), 63: (.20, -.30, .30), 76: (.34, .12, -.18), 88: (.33, .12, -.20), 116: (.05, -.11, -.45)},
           fingers={1: (0, -.6, -.8), 12: (0, -.8, .5), 32: (.2, -.25, 1), 56: (.2, -.25, 1), 67: (.9, -.4, .35), 76: (.9, .35, -.25), 88: (.9, .3, -.3), 116: (0, -.6, -.8)},
           thumb={1: (-.6, -.6, .4), 12: (-1, 0, .4), 32: (-1, -.3, .2), 56: (-1, -.3, .2), 67: (-.4, -1, .1), 76: (.3, -1, .1), 88: (.3, -1, .1), 116: (-.6, -.6, .4)},
           slide={1: 0, 8: 0, 28: -.36, 90: -.36, 108: 0, 116: 0})
    m.store({1: 0, 20: 1, 92: .8, 116: 0})


def heal():
    """203 치유: 지팡이를 곧게 세우고 가슴에 손을 얹어 고개를 숙였다가, 손바닥을 위로 펴 앞으로 내민다."""
    m = Clip("Heal", 89)
    m.body(pelvis={1: STILL, 20: (-.05, .01, -.02), 38: (-.05, .01, -.03), 51: (-.05, -.04, .01), 66: (-.05, -.04, .005), 87: STILL, 89: STILL},
           hips={1: STILL, 20: (0, 2, 0), 38: (0, 2, 0), 51: (-4, 0, 0), 66: (-4, 0, 0), 87: STILL, 89: STILL},
           waist={1: STILL, 20: (4, 6, 0), 38: (5, 7, 0), 51: (-6, -5, 0), 66: (-6, -4, 0), 87: STILL, 89: STILL},
           chest={1: STILL, 20: (6, 8, 0), 38: (7, 9, 0), 51: (-14, -8, 0), 66: (-13, -7, 0), 87: STILL, 89: STILL},
           neck={1: STILL, 20: (3, 12, 0), 38: (3, 13, 0), 51: (0, -2, 0), 66: (0, -1, 0), 87: STILL, 89: STILL},
           face={1: STILL, 20: (3, 14, 3), 38: (3, 16, 3), 51: (0, -4, 0), 66: (0, -3, 0), 87: STILL, 89: STILL})
    m.hang(left={1: (0, 0), 89: (0, 0)})
    m.stand(right={1: FLAT, 89: FLAT},
            left={1: FLAT, 9: (-.07, 0, .05, 0, 4), (17, 70): (-.14, 0, 0, 0, 0), 78: (-.07, 0, .05, 0, 4), (86, 89): FLAT})
    m.arms(on={1: 0, 16: 1, 68: 1, 86: 0, 89: 0},
           aim={1: (14, 49), 8: (36, 64), 11: (30, 76), 17: (18, 87), 42: (18, 87), 52: (18, 88), 66: (18, 87), 76: (30, 72), 89: (14, 49)},
           right={1: (-.216, -.257, -.279), 8: (-.27, -.27, -.27), 17: (-.19, -.25, -.22), 42: (-.19, -.25, -.22), 51: (-.23, -.25, -.10), 66: (-.23, -.25, -.12), 77: (-.25, -.27, -.25), 89: (-.216, -.257, -.279)},
           left={1: (.05, -.11, -.45), 18: (-.09, -.21, -.17), 38: (-.09, -.21, -.17), 44: (-.03, -.30, -.18), 51: (.03, -.45, .02), 66: (.04, -.45, .0), 89: (.05, -.11, -.45)},
           fingers={1: (0, -.6, -.8), 18: (-.85, .15, .5), 38: (-.85, .15, .5), 44: (-.4, -.8, .4), 51: (.05, -1, .25), 66: (.05, -1, .2), 89: (0, -.6, -.8)},
           thumb={1: (-.6, -.6, .4), 18: (.3, -.2, 1), 38: (.3, -.2, 1), 44: (.7, -.2, .7), 51: (1, 0, .1), 66: (1, 0, .1), 89: (-.6, -.6, .4)},
           slide={1: 0, 4: 0, 17: .50, 66: .50, 84: 0, 89: 0}, plant={1: 0, 17: 1, 42: 1, 51: 0, 89: 0}, elbow={1: (-.8, .7, -.5), 15: (-.6, .3, -1), 68: (-.6, .3, -1), 89: (-.8, .7, -.5)}, other=(1, .2, -.7))
    m.store({1: 0, 16: .7, 50: 1, 66: 1, 89: 0})


def frost():
    """204 냉기: 두 손으로 지팡이를 높이 들었다가 끝으로 발 앞의 땅을 찍는다. 왼손은 땅을 쓸듯 옆으로 펼친다."""
    m = Clip("Frost", 71)
    m.body(pelvis={1: STILL, 7: (0, .01, -.05), 18: (0, .01, .035), 22: (0, .02, .035), 29: (0, -.02, -.25), 34: (0, -.02, -.24), 46: (0, -.02, -.23), 69: STILL, 71: STILL},
           hips={1: STILL, 18: (0, -4, 0), 22: (0, -4, 0), 29: (0, 10, 0), 46: (2, 10, 0), 69: STILL, 71: STILL},
           waist={1: STILL, 7: (0, 6, 0), 18: (2, -10, 0), 22: (2, -12, 0), 29: (0, 16, 0), 34: (6, 14, 0), 46: (8, 13, 0), 69: STILL, 71: STILL},
           chest={1: STILL, 7: (0, 6, 0), 18: (4, -14, 0), 22: (4, -16, 0), 29: (0, 18, 0), 34: (12, 15, 0), 46: (14, 14, 0), 69: STILL, 71: STILL},
           neck={1: STILL, 18: (0, -8, 0), 22: (0, -8, 0), 29: (0, 10, 0), 46: (0, 4, 0), 69: STILL, 71: STILL},
           face={1: STILL, 18: (0, -8, 0), 22: (0, -8, 0), 29: (0, 8, 0), 46: (0, -2, 0), 69: STILL, 71: STILL})
    m.hang(left={1: (0, 0), 29: (0, 0), 71: (0, 0)})
    m.stand(right={1: FLAT, 7: FLAT, 18: (0, 0, 0, 0, 18), 22: (0, 0, 0, 0, 18), (28, 71): FLAT},
            left={1: FLAT, 7: FLAT, 18: (0, 0, 0, 0, 18), 22: (0, 0, 0, 0, 18), (28, 71): FLAT})
    m.arms(on={1: 0, 10: 1, 50: 1, 68: 0, 71: 0},
           aim={1: (14, 49), 7: (32, 64), 11: (24, 80), (18, 50): (18, 88), 60: (32, 68), 71: (14, 49)},
           right={1: (-.216, -.257, -.279), 6: (-.21, -.29, -.20), 11: (-.06, -.33, -.04), 18: (.04, -.32, .22), 22: (.04, -.31, .25), 26: (.08, -.29, .03), 29: (.08, -.31, -.10), 48: (.06, -.32, -.10), 59: (-.18, -.30, -.20), 71: (-.216, -.257, -.279)},
           left={1: (.05, -.11, -.45), 10: (-.10, -.30, -.2), 28: (-.10, -.34, -.2), 35: (.28, -.30, -.16), 40: (.42, -.08, -.12), 50: (.41, -.06, -.14), 71: (.05, -.11, -.45)},
           fingers={1: (0, -.6, -.8), 28: (0, -1, 0), 34: (.5, -.9, -.05), 40: (1, -.25, .05), 50: (1, -.2, 0), 71: (0, -.6, -.8)},
           thumb={1: (-.6, -.6, .4), 28: (-1, 0, 0), 34: (-.8, -.5, 0), 40: (-.2, -1, 0), 50: (-.2, -1, 0), 71: (-.6, -.6, .4)},
           grip={1: 0, 6: 0, 15: 1, 29: 1, 36: 0, 71: 0}, at=-.12,
           slide={1: 0, 5: 0, 18: .30, 50: .30, 66: 0, 71: 0}, plant={1: 0, 22: 0, 29: 1, 48: 1, 58: 0, 71: 0},
           elbow={1: (-.8, .7, -.5), 12: (-1, .1, -.6), 24: (-1, .1, -.6), 32: (-.9, .3, -.7), 52: (-.9, .3, -.7), 71: (-.8, .7, -.5)})
    m.store({1: 0, 28: 0, 36: 1, 50: 1, 71: 0})


def pyro():
    """205 화염구: 왼손으로 지팡이 머리의 불을 북돋아 키우고, 무거워진 불을 어깨 뒤로 크게 젖혔다가 던진다."""
    m = Clip("Pyro", 146)
    m.body(pelvis={1: STILL, 22: (0, -.02, -.12), 56: (0, .0, -.13), 76: (-.02, .10, -.08), 91: (-.02, .13, -.10), 101: (.03, -.22, -.20), 114: (.03, -.22, -.22), 143: STILL, 146: STILL},
           hips={1: STILL, 22: (-8, 6, 0), 56: (-10, 6, 0), 76: (-26, -2, 0), 91: (-32, -2, 0), 101: (12, 12, 0), 114: (14, 12, 0), 143: STILL, 146: STILL},
           waist={1: STILL, 22: (-10, 12, 0), 56: (-12, 10, 0), 76: (-34, -8, 2), 91: (-42, -11, 3), 101: (18, 20, 0), 114: (22, 22, 0), 143: STILL, 146: STILL},
           chest={1: STILL, 22: (-12, 16, 0), 56: (-14, 12, 0), 76: (-42, -12, 4), 91: (-52, -16, 6), 101: (24, 26, 0), 114: (30, 28, 0), 143: STILL, 146: STILL},
           neck={1: STILL, 22: (4, 6, 0), 56: (4, 2, 0), 76: (-14, -2, 0), 91: (-16, -2, 0), 101: (4, 8, 0), 114: (6, 8, 0), 143: STILL, 146: STILL},
           face={1: STILL, 22: (6, 2, 0), 56: (6, -6, 0), 76: (2, 2, 0), 91: (2, 4, 0), 101: (0, -2, 0), 114: (0, -4, 0), 143: STILL, 146: STILL})
    m.hang(left={1: (0, 0), 76: (2, 2), 92: (4, 4), 101: (0, 6), 114: (0, 5), 146: (0, 0)})
    m.stand(right={1: FLAT, 146: FLAT},
            left={(1, 88): FLAT, 94: (-.02, -.19, .14, -4, 4), (100, 118): (-.04, -.38, 0, -8, 0), 126: (-.02, -.19, .09, -4, 8), (135, 146): FLAT})
    m.arms(on={1: 0, 16: 1, 118: 1, 142: 0, 146: 0},
           aim={1: (14, 49), 22: (20, 34), 40: (18, 44), 56: (18, 58), 76: (6, 128), 91: (4, 146), 96: (3, 104), 101: (3, 30), 104: (3, 10), 109: (7, -8), 116: (5, -10), 146: (14, 49)},
           right={1: (-.216, -.257, -.279), 22: (-.18, -.27, -.31), 56: (-.18, -.27, -.24), 76: (-.20, .02, .16), 91: (-.22, .10, .18), 96: (-.14, -.18, .34), 101: (-.07, -.42, .03), 105: (-.08, -.36, -.19), 108: (-.07, -.36, -.27), 116: (-.07, -.35, -.31), 146: (-.216, -.257, -.279)},
           left={1: (.05, -.11, -.45), 22: (-.02, -.40, -.12), 40: (.0, -.42, -.02), 56: (.0, -.42, .08), 76: (-.02, -.44, .12), 91: (-.02, -.45, .10), 101: (.36, .02, -.16), 114: (.34, .14, -.20), 146: (.05, -.11, -.45)},
           fingers={1: (0, -.6, -.8), 22: (0, -.8, .6), 56: (0, -.7, .8), 76: (0, -1, .15), 91: (0, -1, .1), 96: (.7, -.7, .1), 101: (.7, .3, -.3), 114: (.6, .5, -.4), 146: (0, -.6, -.8)},
           thumb={1: (-.6, -.6, .4), 22: (-.3, .6, .8), 56: (-.3, .7, .6), 76: (-.8, .1, .6), 91: (-.8, .1, .6), 96: (-.4, -.6, .5), 101: (.2, -.9, .1), 114: (.2, -.8, .2), 146: (-.6, -.6, .4)},
           slide={1: 0, 5: 0, 20: -.36, 116: -.36, 134: 0, 146: 0})
    m.store({1: 0, 18: 1, 118: .8, 146: 0})


def spirit():
    """206 정령 소환: 한쪽 무릎을 꿇고 땅 위의 소환진을 손으로 어루만진 뒤, 일어서며 두 팔로 정령을 들어 올린다."""
    m = Clip("Spirit", 146)
    m.body(pelvis={1: STILL, 26: (0, .12, -.36), 62: (0, .12, -.36), 101: (0, -.02, .02), 116: (0, -.02, .015), 143: STILL, 146: STILL},
           hips={1: STILL, 26: (-8, 8, 0), 62: (-8, 8, 0), 101: (0, -4, 0), 116: (0, -4, 0), 143: STILL, 146: STILL},
           waist={1: STILL, 26: (-10, 14, 0), 44: (-4, 15, 0), 62: (-12, 14, 0), 101: (0, -10, 0), 116: (0, -9, 0), 143: STILL, 146: STILL},
           chest={1: STILL, 26: (-12, 18, 0), 44: (-2, 19, 0), 62: (-14, 18, 0), 101: (0, -14, 0), 116: (0, -13, 0), 143: STILL, 146: STILL},
           neck={1: STILL, 26: (2, 12, 0), 62: (2, 12, 0), 101: (0, -8, 0), 116: (0, -7, 0), 143: STILL, 146: STILL},
           face={1: STILL, 26: (4, 14, 0), 44: (10, 14, 0), 62: (2, 14, 0), 101: (0, -12, 0), 116: (0, -10, 0), 143: STILL, 146: STILL})
    m.hang(left={1: (0, 0), 14: (0, 9), 24: (1, 14), 66: (1, 14), 88: (0, 0), 146: (0, 0)}, right={1: (0, 0), 14: (9, 8), 24: (11, 12), 66: (11, 12), 88: (0, 0), 146: (0, 0)})
    m.stand(right={1: FLAT, 11: (.02, .20, .06, -4, 20), (24, 66): (.03, .36, 0, -6, 44), 80: (.02, .18, .06, -4, 20), (92, 146): FLAT})
    m.arms(on={1: 0, 18: 1, 118: 1, 142: 0, 146: 0},
           aim={1: (14, 49), 8: (32, 62), 14: (26, 70), 24: (18, 86), 64: (18, 86), 84: (10, 86), 101: (-24, 72), 116: (-24, 71), 146: (14, 49)},
           right={1: (-.216, -.257, -.279), 8: (-.25, -.27, -.25), 24: (-.18, -.33, -.2), 64: (-.18, -.33, -.2), 82: (-.20, -.28, .0), 101: (-.30, -.10, .34), 116: (-.30, -.10, .33), 146: (-.216, -.257, -.279)},
           left={1: (.05, -.11, -.45), 26: (-.10, -.32, -.32), 36: (.02, -.40, -.26), 46: (.20, -.32, -.28), 56: (.08, -.28, -.36), 66: (.0, -.34, -.32), 84: (.12, -.40, -.04), 101: (.32, -.12, .34), 116: (.32, -.12, .33), 146: (.05, -.11, -.45)},
           fingers={1: (0, -.6, -.8), 26: (-.2, -1, -.1), 46: (.5, -.9, -.1), 62: (0, -1, -.1), 84: (.1, -1, .2), 101: (.55, -.25, .8), 116: (.55, -.25, .8), 146: (0, -.6, -.8)},
           thumb={1: (-.6, -.6, .4), 26: (-1, .2, 0), 46: (-.9, -.5, 0), 62: (-1, 0, 0), 74: (-.1, .1, 1), 84: (1, .1, .1), 101: (.5, .8, .0), 116: (.5, .8, .0), 146: (-.6, -.6, .4)},
           slide={1: 0, 5: 0, 24: .12, 66: .12, 84: 0, 146: 0}, plant={1: 0, 24: 1, 64: 1, 78: 0, 146: 0},
           elbow={1: (-.8, .7, -.5), 20: (-.6, .3, -1), 70: (-.6, .3, -1), 101: (-.9, .3, -.6), 146: (-.8, .7, -.5)})
    m.store({1: 0, 18: 1, 116: 1, 146: 0})


CLIPS = {"Bolt": bolt, "Meteor": meteor, "Heal": heal, "Frost": frost, "Pyro": pyro, "Spirit": spirit}
extra = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
for name in [n for n in extra if n in CLIPS] or CLIPS:
    CLIPS[name]()
if extra and extra[0] in CLIPS:
    sys.argv = sys.argv[:sys.argv.index("--")]
save()
