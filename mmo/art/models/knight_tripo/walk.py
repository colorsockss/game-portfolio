"""기사 걷기(Walk, 2m/s)를 걸음 주기의 표로 만든다. 각도는 도, 시각은 왼발 뒤꿈치가 닿는 순간을 0으로 둔 주기(0~1)다.

  Blender -b SolarKnight_Animated.blend --python walk.py            # 결과를 같은 파일에 저장한다
  Blender -b SolarKnight_Animated.blend --python walk.py -- <경로>  # 다른 파일에 저장한다

디딘 발은 땅과 같은 속도로 물러나며 뒤꿈치, 발바닥, 앞꿈치 순서로 구른다. 골반 높이는 디딘 무릎이 KNEE에 가깝도록 푼다.
달리기(Run)처럼 50프레임에 두 주기를 넣고 왼발부터 디뎌, 두 동작이 섞이는 속도에서도 같은 발이 나간다.
"""
import sys
from pathlib import Path

import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from motion import Foot, bend_reach, blend, cycle, finish, first_pose, head, hang_cape, place, stand, swing_arm, turn, waves

SPEED = 2.0
FRAMES, CYCLES, PARTS = 50, 2, 4
F = np.arange(FRAMES * PARTS + 1) / PARTS + 1
T = (F - 1) / FRAMES * CYCLES
STRIDE = SPEED * FRAMES / 30 / CYCLES
OFF = .54  # 앞꿈치가 떨어지는 때

# 발의 기울기(+ = 뒤꿈치를 듦)와 앞꿈치 마디가 땅에 남는 비율
PITCH = {0: -17, .05: -7, .10: 0, .33: 0, .39: 10, .47: 34, .54: 60, .59: 66, .68: 48, .82: 10, .91: -12, .97: -18}
TOE = {0: 0, .33: 1, .54: 1, .70: 0}
CLEAR = {0: .001, .54: .001, .66: .035, .80: .030, .91: .035, 1: .001}  # 신발 밑창에서 가장 낮은 곳의 높이(m)
KNEE = {0: 16, .12: 22, .25: 14, .38: 11, .50: 22}  # 디딘 다리의 무릎 굽힘
UNDER = .22  # 디딘 발목이 고관절 바로 아래를 지나는 때
WIDTH = .088  # 몸 가운데에서 발목까지(m)
TOE_OUT = 8

wave = waves(T)
start = first_pose("Idle")  # 손의 쥔 모양과 팔의 기본 자세는 필드 대기에서 가져온다.
at = start[2]

# ---- 몸통: 앞으로 나간 다리 쪽 골반이 앞서고, 가슴은 반대로 돈다. 체중은 디딘 발로 옮겨 간다. ----
R, P = {}, {}
hips = dict(yaw=wave(-7, .02), pitch=wave(1, .10, 2, 3), roll=wave(3.6, .14))
trunk = dict(yaw=wave(6.5, .05), pitch=wave(1.1, .13, 2, 5), roll=wave(-1.6, .16))
look = dict(yaw=wave(1.2, .05), pitch=wave(.5, .15, 2, 2), roll=wave(-.4, .16))
R["pelvis"], R["spine_03"], R["head"] = turn(**hips), turn(**trunk), turn(**look)
R["Abdomen"], R["neck_01"] = turn(**blend(hips, trunk, .5)), turn(**blend(trunk, look, .5))
center = at["pelvis"][1]
P["pelvis"] = np.stack([wave(.020, .30), wave(.008, .42, 2, center), np.zeros(len(T))], -1)

# ---- 발 ----
ankle, feet = {}, {}
for side, sign, shift in (("l", 1, 0), ("r", -1, .5)):
    t = (T - shift) % 1
    t[np.isclose(t, 1)] = 0
    feet[side] = foot = Foot(side, TOE_OUT)
    place_at = lambda t, roll: center + STRIDE * (t - UNDER) - roll
    R["foot_" + side], R["ball_" + side], roll, low = foot.pose(cycle(PITCH, t), cycle(TOE, t))
    edge = np.array([OFF - 1e-4, OFF, 0])
    y0, y1, y2 = place_at(edge, foot.pose(cycle(PITCH, edge), cycle(TOE, edge))[2])
    # 떼는 순간의 속도를 줄여 이어 가고(다 이으면 무릎이 펴졌다 접히며 튄다), 닿기 직전에는 뒤로 당겨 땅과의 속도 차를 줄인다.
    span = 1 - OFF
    s = np.clip((t - OFF) / span, 0, 1)
    v0, v1 = (y1 - y0) / 1e-4 * span * .6, .45 * STRIDE * span
    swing = ((1 + 2 * s) * (1 - s) ** 2 * y1 + s * (1 - s) ** 2 * v0 + s * s * (3 - 2 * s) * y2 + s * s * (s - 1) * v1)
    bow = np.where(t > OFF, np.sin(np.pi * s) ** 2, 0) * .012
    ankle[side] = np.stack([sign * (WIDTH + bow), np.where(t > OFF, swing, place_at(t, roll)), cycle(CLEAR, t) - low], -1)

# ---- 골반 높이: 디딘 다리의 무릎 굽힘으로 푼다 ----
stance = T[:FRAMES * PARTS // CYCLES] <= .52
terms = np.stack([np.ones(len(T)), wave(1, 0, 2), wave(1, .125, 2), wave(1, 0, 4), wave(1, .0625, 4)], -1)
want = cycle({**KNEE, .75: 20}, T)


def bend(height):
    hip = P["pelvis"] + np.einsum("nij,j->ni", R["pelvis"], head("thigh_l") - head("pelvis")) + height[:, None] * (0, 0, 1)
    return bend_reach(ankle["l"] - hip)


k = np.array([.90, 0, 0, 0, 0])
error = lambda k: np.concatenate([(bend(terms @ k)[0] - want)[:len(stance)][stance],
                                  np.maximum(bend(terms @ k)[1] - .989, 0)[:len(stance)] * 6911, k[3:] * 400])
for _ in range(60):
    r = error(k)
    J = np.stack([(error(k + d) - r) / 1e-5 for d in np.eye(5) * 1e-5], -1)
    k = k + np.clip(np.linalg.solve(J.T @ J + np.eye(5) * 1e2, -J.T @ r), -.01, .01)
P["pelvis"][:, 2] = terms @ k
stand(R, P, ankle, feet)

# ---- 팔: 대기의 팔을 어깨에서 흔든다. 검을 든 오른팔은 작게 흔들고, 팔꿈치는 어깨보다 조금 늦게 굽는다. ----
# apart는 검자루가 허벅지에 닿지 않게 팔을 벌리는 각도, wrist는 검끝이 출렁이지 않게 되받는 손목이다.
swing_arm(R, start, "l", wave(-21, .02, 1, -3), wave(-10, .08, 1, -8), wave(-3, .12), wave(-3, .02))
swing_arm(R, start, "r", wave(9, .02, 1, -1), wave(4, .09, 1, 9), wave(-9, .05, 1, 3), wave(1.6, .02), apart=8)

facing = turn(1.3 * trunk["yaw"], 0, trunk["roll"])  # 자락은 어깨보다 조금 더 크게 좌우로 흔들린다
hang_cape(R, P, start, facing, trunk["pitch"], PARTS, wind=SPEED, low=(10, 14, 17, 18), laps=4)

finish("Walk", R, P["pelvis"], start, F)
print("[walk] pelvis", np.round(k, 4), "bob", round(float(np.ptp(P["pelvis"][:, 2])) * 1000), "mm")
