"""기사 달리기(Run, 6m/s)를 걸음 주기의 표로 만든다. 각도는 도, 시각은 왼발이 닿는 순간을 0으로 둔 주기(0~1)다.

  Blender -b SolarKnight_Animated.blend --python run.py            # 결과를 같은 파일에 저장한다
  Blender -b SolarKnight_Animated.blend --python run.py -- <경로>  # 다른 파일에 저장한다

참고 GIF(docs/animation/knight-reference의 Run)처럼 몸을 앞으로 숙이고 뒷다리를 끝까지 편다. 디딜 때 가라앉고 뜰 때 올라오며, 어깨가 크게 돌고 두 팔이 다리와 반대로 오간다.
디딘 발은 땅과 같은 속도로 물러난다. 뜬 다리는 허벅지와 무릎의 각도로 정한다. 두 다리는 반 주기 어긋난 같은 움직임이다.
"""
import sys
from pathlib import Path

import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from motion import SHIN, THIGH, Foot, cycle, finish, first_pose, hang_cape, head, place, stand, turn, waves
from swing import settle_arm

SPEED = 6.0
FRAMES, CYCLES, PARTS = 50, 2, 4
F = np.arange(FRAMES * PARTS + 1) / PARTS + 1
T = (F - 1) / FRAMES * CYCLES
STRIDE = SPEED * FRAMES / 30 / CYCLES
OFF = .20  # 앞꿈치가 떨어지는 때
REACH = .36  # 닿는 순간 발목이 고관절보다 앞선 거리(m)
WIDTH, TOE_OUT = .082, 5

# 발의 기울기(+ = 뒤꿈치를 듦)와 앞꿈치 마디가 땅에 남는 비율
PITCH = {0: -4, .04: 0, .09: 0, .13: 12, .165: 38, .20: 66, .28: 92, .40: 104, .50: 104, .60: 74, .70: 34, .79: 4, .87: -14, .94: -12}
TOE = {0: 0, .09: 1, .20: 1, .33: 0}
HIP = {0: .846, .07: .816, .13: .828, .20: .873, .33: .918, .44: .890}  # 고관절의 높이(m). 걸음마다 되풀이한다.
# 뜬 다리: 허벅지가 앞으로 나간 각도와 무릎이 굽은 각도. 디딘 동안은 땅에 붙은 발에서 거꾸로 푼다.
LIFT = {.24: -37, .28: -34, .34: -24, .44: 0, .54: 33, .62: 60, .70: 79, .77: 82, .85: 68, .93: 46}
BEND = {.24: 17, .28: 30, .34: 58, .44: 98, .54: 116, .62: 110, .70: 95, .77: 78, .85: 52, .93: 34}

# 어깨에서 손목까지: (바깥, 앞, 위) m
SWORD = {0: (.15, .00, -.440), .14: (.155, -.12, -.415), .29: (.155, -.25, -.345), .38: (.155, -.27, -.335), .50: (.155, -.18, -.395), .64: (.15, -.06, -.435), .79: (.13, .10, -.425), .87: (.125, .125, -.415), .94: (.13, .07, -.43)}
BLADE = {0: -40, .14: -46, .30: -50, .42: -50, .56: -44, .70: -34, .82: -27, .90: -30}  # 앞에서 아래로 내린 각도
FIST = {0: (.09, -.20, -.36), .10: (.06, .01, -.43), .19: (.03, .17, -.31), .29: (.01, .26, -.13), .38: (.00, .27, -.09), .46: (.01, .23, -.19), .56: (.05, .10, -.40), .66: (.08, -.05, -.44), .79: (.10, -.21, -.36), .90: (.10, -.25, -.33)}

wave = waves(T)
start = first_pose("Idle")
at = start[2]
flat = lambda table, t: np.stack([cycle({k: v[i] for k, v in table.items()}, t) for i in range(3)], -1)

# ---- 몸통: 등뼈를 앞으로 숙인 채 그 축으로 비튼다. 골반은 앞으로 나간 다리를, 가슴은 앞으로 나간 팔을 따라 돈다. ----
R, P = {}, {}
bob = wave(1, .08, 2)  # 디딜 때 몸이 조금 더 접힌다
twist = lambda lean, yaw, roll=0: turn(0 * T, lean) @ turn(yaw, 0 * T, roll)
R["pelvis"] = twist(25 + 1.5 * bob, wave(-10, .93), wave(3.5, .10))
R["Abdomen"] = twist(34 + 2 * bob, wave(3, .9))
R["spine_03"] = twist(42 + 2.5 * bob, wave(17, .88), wave(-3, .10))
R["neck_01"] = twist(27 + 1.5 * bob, wave(6, .9))
R["head"] = twist(5 + bob, wave(1.5, .9))
hips = (head("thigh_l") + head("thigh_r")) / 2 - head("pelvis")
P["pelvis"] = np.stack([0 * T, 0 * T + at["pelvis"][1] + .13, cycle({k / 1: v for k, v in {**HIP, **{k + .5: v for k, v in HIP.items()}}.items()}, T)], -1) - np.einsum("nij,j->ni", R["pelvis"], hips) * (1, 0, 1)

# ---- 다리 ----
ankle, feet = {}, {}
for side, sign, shift in (("l", 1, 0), ("r", -1, .5)):
    t = (T - shift) % 1
    t[np.isclose(t, 1)] = 0
    feet[side] = foot = Foot(side, TOE_OUT)
    R["foot_" + side], R["ball_" + side], _, low = foot.pose(cycle(PITCH, t), cycle(TOE, t))
    # 디딘 발목의 자리를 고관절 기준의 두 각도로 바꿔, 뜬 다리의 표와 한 곡선으로 잇는다.
    grid = np.arange(0, 1, 1 / (FRAMES / CYCLES * PARTS))
    down = grid[grid <= OFF + 1e-6]
    _, _, roll, under = foot.pose(cycle(PITCH, down), cycle(TOE, down))
    ahead = REACH + roll - roll[0] - STRIDE * down
    deep = cycle({**HIP, **{k + .5: v for k, v in HIP.items()}}, down) - (.001 - under)
    span = np.hypot(ahead, deep)
    print(f"[run {side}] reach {(span / (THIGH + SHIN)).min():.3f}..{(span / (THIGH + SHIN)).max():.3f}")
    inner = np.arccos(np.clip((THIGH ** 2 + span ** 2 - SHIN ** 2) / (2 * THIGH * span), -1, 1))
    knee = np.degrees(np.pi - np.arccos(np.clip((THIGH ** 2 + SHIN ** 2 - span ** 2) / (2 * THIGH * SHIN), -1, 1)))
    thigh = np.degrees(np.arctan2(ahead, deep) + inner)
    lift = np.radians(cycle({**dict(zip(down, thigh)), **LIFT}, t))
    shin = lift - np.radians(cycle({**dict(zip(down, knee)), **BEND}, t))
    hip = P["pelvis"] + np.einsum("nij,j->ni", R["pelvis"], head("thigh_" + side) - head("pelvis"))
    free = np.where(t > OFF, np.sin(np.pi * np.clip((t - OFF) / (1 - OFF), 0, 1)) ** 2, 0)
    y = hip[:, 1] - THIGH * np.sin(lift) - SHIN * np.sin(shin)
    z = hip[:, 2] - THIGH * np.cos(lift) - SHIN * np.cos(shin)
    planted = t <= OFF + 1e-6
    centre = at["pelvis"][1] + .13
    path = centre - (REACH + np.interp(t, down, roll - roll[0]) - STRIDE * t)
    # 닿아 있는 동안은 골반의 비틀림과 상관없이 땅에 붙인다.
    ease = np.clip(np.minimum((t - OFF) / .10, (1 - t) / .10), 0, 1)
    ease = np.where(planted, 0, ease * ease * (3 - 2 * ease))
    y0 = centre - THIGH * np.sin(lift) - SHIN * np.sin(shin)
    ankle[side] = np.stack([sign * (WIDTH + .025 * free), np.where(planted, path, y0 + (y - y0) * ease), np.where(planted, .001 - low, z)], -1)
    ankle[side][:, 2] = np.maximum(ankle[side][:, 2], .001 - low)
stand(R, P, ankle, feet)

# ---- 두 팔 ----
for side, sign, table, pole in (("r", -1, SWORD, (-.55, .75, -.1)), ("l", 1, FIST, (.45, .75, -.35))):
    pull = np.array(flat(table, T)[:, 1] - .0) * 22  # 손이 앞으로 갈 때 어깨도 따라 나간다
    R["clavicle_" + side] = R["spine_03"] @ turn(sign * -pull)
    place(R, P, "clavicle_" + side)
    place(R, P, "upperarm_" + side)
    wrist = P["upperarm_" + side] + flat(table, T) * (sign, -1, 1)
    if side == "r":
        tilt = np.radians(cycle(BLADE, T))
        settle_arm(R, P, start, side, wrist, pole, np.stack([0 * T - .09, -np.cos(tilt), np.sin(tilt)], -1), (1, 0, 0))
    else:
        settle_arm(R, P, start, side, wrist, pole)

hang_cape(R, P, start, turn(.35 * wave(17, .92)), 0 * T + 8, PARTS, wind=SPEED * 1.25, low=(44, 54, 60, 63), laps=4)
for name in R:
    R[name][-1] = R[name][0]
finish("Run", R, P["pelvis"], start, F)
top = P["head"][:, 2]
print("[run] stride", STRIDE, "head bob", round(np.ptp(top) * 1000), "mm, off centre", round(np.abs(P["head"][:, 0]).max() * 1000), "mm")
