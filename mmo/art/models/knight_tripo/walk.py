"""기사 걷기(Walk, 1.3m/s)를 걸음 주기의 표로 만든다. 각도는 도, 시각은 왼발 뒤꿈치가 닿는 순간을 0으로 둔 주기(0~1)다.

  Blender -b SolarKnight_Animated.blend --python walk.py            # 결과를 같은 파일에 저장한다
  Blender -b SolarKnight_Animated.blend --python walk.py -- <경로>  # 다른 파일에 저장한다

참고 GIF(docs/animation/knight-reference의 Walk)처럼 느리고 무겁게 걷는다. 투구의 높이는 거의 그대로고 발은 바닥 가까이 지나가며, 가슴과 두 팔만 걸음마다 조금씩 돈다.
디딘 발은 땅과 같은 속도로 물러나며 뒤꿈치, 발바닥, 앞꿈치 순서로 구른다.
달리기(Run)처럼 한 동작에 두 주기를 넣고 왼발부터 디뎌, 두 동작이 섞이는 속도에서도 같은 발이 나간다.
"""
import sys
from pathlib import Path

import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from motion import Foot, bend_reach, blend, cycle, finish, first_pose, head, hang_cape, stand, swing_arm, turn, waves

SPEED = 1.3
FRAMES, CYCLES, PARTS = 68, 2, 4
F = np.arange(FRAMES * PARTS + 1) / PARTS + 1
T = (F - 1) / FRAMES * CYCLES
STRIDE = SPEED * FRAMES / 30 / CYCLES
OFF = .58  # 앞꿈치가 떨어지는 때

# 발의 기울기(+ = 뒤꿈치를 듦)와 앞꿈치 마디가 땅에 남는 비율
PITCH = {0: -18, .05: -8, .11: 0, .34: 0, .42: 12, .50: 32, .58: 56, .63: 58, .71: 40, .84: 8, .92: -12, .97: -19}
TOE = {0: 0, .34: 1, .58: 1, .73: 0}
CLEAR = {0: .001, .58: .001, .69: .022, .82: .022, .92: .030, 1: .001}  # 신발 밑창에서 가장 낮은 곳의 높이(m)
UNDER = .25  # 디딘 발목이 고관절 바로 아래를 지나는 때
WIDTH = .081  # 몸 가운데에서 발목까지(m). 두 발이 같다.
TOE_OUT = 8
FULL = .990  # 가장 많이 편 다리의 길이 비율
SINK = 26  # 몸무게를 받은 다리가 적어도 이만큼은 굽는다(도).

wave = waves(T)
start = first_pose("Idle")  # 손의 쥔 모양과 팔의 기본 자세는 대기에서 가져온다.
at = start[2]

# ---- 몸통: 앞으로 나간 다리 쪽 골반이 앞서고, 가슴은 반대로 돈다. 투구는 앞을 보며 가운데 선을 지킨다. ----
R, P = {}, {}
hips = dict(yaw=wave(-5, .02), pitch=wave(.6, .10, 2, 2), roll=wave(2.4, .16))
trunk = dict(yaw=wave(6.5, .04), pitch=wave(.6, .14, 2, 1.5), roll=wave(-1.2, .16))
look = dict(yaw=wave(.6, .05), pitch=wave(.3, .16, 2, 2), roll=wave(0, 0))
R["pelvis"], R["spine_03"], R["head"] = turn(**hips), turn(**trunk), turn(**look)
R["Abdomen"], R["neck_01"] = turn(**blend(hips, trunk, .5)), turn(**blend(trunk, look, .5))
center = at["pelvis"][1]
P["pelvis"] = np.stack([wave(.010, .30), wave(.006, .42, 2, center), np.zeros(len(T))], -1)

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
    bow = np.where(t > OFF, np.sin(np.pi * s) ** 2, 0) * .010
    ankle[side] = np.stack([sign * (WIDTH + bow), np.where(t > OFF, swing, place_at(t, roll)), cycle(CLEAR, t) - low], -1)

# ---- 골반 높이: 다리가 닿는 한도와 디딘 무릎의 굽힘을 넘지 않는 가장 높은 곳을 부드럽게 잇는다 ----
long = sum(np.linalg.norm(head(a) - head(b)) for a, b in (("calf_l", "thigh_l"), ("foot_l", "calf_l")))
limit = np.full(len(T), np.inf)
for side, shift in (("l", 0), ("r", .5)):
    hip = P["pelvis"] + np.einsum("nij,j->ni", R["pelvis"], head("thigh_" + side) - head("pelvis"))
    t = (T - shift) % 1
    ratio = np.where((t > .05) & (t < .42), np.cos(np.radians(SINK / 2)), FULL)
    flat = ((ankle[side] - hip)[:, :2] ** 2).sum(-1)
    limit = np.minimum(limit, ankle[side][:, 2] - hip[:, 2] + np.sqrt((long * ratio) ** 2 - flat))
step = FRAMES * PARTS // CYCLES // 2
low = np.min([np.roll(limit[:-1], k) for k in range(0, len(T) - 1, step)], 0)  # 두 걸음이 같은 높이로 오르내린다
low = np.min([np.roll(low, k) for k in range(-10, 11)], 0)
window = np.hanning(23)[1:-1]
low = np.convolve(np.concatenate([low] * 3), window / window.sum(), "same")[len(low):2 * len(low)]
P["pelvis"][:, 2] = np.append(low, low[0])
stand(R, P, ankle, feet)

# ---- 팔: 대기의 팔을 어깨에서 흔든다. 길게 늘어뜨린 팔이라 팔꿈치는 거의 굽지 않는다. 검은 날의 방향을 지키며 오간다. ----
# apart는 검자루가 허벅지에 닿지 않게 팔을 벌리는 각도, wrist는 검끝이 출렁이지 않게 되받는 손목이다.
swing_arm(R, start, "l", wave(-9, .02, 1, 6), wave(-4, .08, 1, 14), wave(-2, .12), wave(-2, .02))
swing_arm(R, start, "r", wave(8, .00, 1, 0), wave(3, .06, 1, 8), wave(-7, .02, 1, 5), wave(1.4, .02), apart=3)

# 칼 든 손은 어깨가 돌아도 앞을 겨눈다. 정면에서는 늘 얇은 날만 보인다.
R["hand_r"] = turn(.2 * trunk["yaw"], wave(1.5, .05, 1, -6)) @ start[1]["hand_r"]

facing = turn(1.2 * trunk["yaw"], 0, trunk["roll"])  # 자락은 어깨보다 조금 더 크게 좌우로 흔들린다
hang_cape(R, P, start, facing, trunk["pitch"], PARTS, wind=SPEED, low=(9, 12, 14, 15), laps=4)

finish("Walk", R, P["pelvis"], start, F)
top = P["head"] + np.einsum("nij,j->ni", R["head"], (0, 0, .2))
print("[walk] stride", round(STRIDE, 2), "hip", np.round(P["pelvis"][:, 2].min(), 3), "helmet bob", round(np.ptp(top[:, 2]) * 1000), "mm, off centre", round(np.abs(top[:, 0]).max() * 1000), "mm, knee", np.round(np.ptp(low) * 1000))
