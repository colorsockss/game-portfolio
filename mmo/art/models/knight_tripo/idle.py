"""기사 필드 대기(Idle): 곧게 서서 거의 움직이지 않는다. 다른 동작은 모두 이 자세에서 시작해 돌아온다.

  Blender -b SolarKnight_Animated.blend --python idle.py            # 결과를 같은 파일에 저장한다
  Blender -b SolarKnight_Animated.blend --python idle.py -- <경로>  # 다른 파일에 저장한다

참고 GIF(docs/animation/knight-reference의 Idle)에서 읽은 자세다. 칼은 오른다리 옆에서 앞쪽 아래를 향하고, 납작한 면이 옆을 봐서 정면에는 얇은 날만 보인다.
"""
import sys
from pathlib import Path

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from motion import FINGERS, Foot, clenched_fist, finish, first_pose, hang_cape, head, place, rig, stand, turn, waves
from swing import settle_arm

FRAMES, PARTS = 78, 1  # 2.6초에 한 번 숨을 쉰다.
BREATH = .55  # 가슴이 젖혀지는 각도(도). 키의 변화가 0.3%를 넘지 않는다.
ANKLE = {"l": (.150, -.125), "r": (-.145, -.040)}  # 왼발이 반 발 앞이다(m).
TOE_OUT = 9
WRIST_R, BLADE = (-.312, -.070, .948), (-.02, -.53, -.85)  # 오른손목과 검의 방향
WRIST_L = (.305, -.085, .952)

F = np.arange(FRAMES * PARTS + 1) / PARTS + 1
wave = waves((F - 1) / FRAMES)
start = first_pose("Idle")  # 자루를 쥔 오른손의 파지만 쓴다.
fist = clenched_fist()
for name in start[0]:
    if name.endswith("_l") and name.startswith(FINGERS):
        start[0][name] = fist[name].to_matrix().to_4x4() if name.startswith("thumb") else fist[name].slerp(fist[name].__class__(), .22).to_matrix().to_4x4()

still, R, P = np.zeros(len(F)), {}, {}
breath = wave(1, .42)
R["pelvis"] = turn(still)
P["pelvis"] = head("pelvis") + np.stack([still, still, still - .013], -1)
R["Abdomen"], R["spine_03"] = turn(still, -.3 * BREATH * breath), turn(still, -BREATH * breath)
R["neck_01"], R["head"] = turn(still, -.4 * BREATH * breath), turn(still)
ankle, feet = {}, {}
for side in "lr":
    feet[side] = foot = Foot(side, TOE_OUT)
    R["foot_" + side], R["ball_" + side], _, low = foot.pose(still, still)
    ankle[side] = np.stack([still + ANKLE[side][0], still + ANKLE[side][1], .001 - low], -1)
stand(R, P, ankle, feet)
for side, s in (("r", 1), ("l", -1)):
    R["clavicle_" + side] = R["spine_03"] @ turn(still, 0, -s * .5 * (1 + breath))
    place(R, P, "clavicle_" + side)
    place(R, P, "upperarm_" + side)
settle_arm(R, P, start, "r", WRIST_R, (-.45, .75, -.2), BLADE, (1, 0, 0))
settle_arm(R, P, start, "l", WRIST_L, (.45, .75, -.2))
# 망토는 등에서 곧게 내려와 숨과 함께 끝만 조금 흔들린다.
hang_cape(R, P, start, turn(wave(.35, .7), 0, wave(.25, .2)), still, PARTS, laps=4)
for name in R:
    R[name][-1] = R[name][0]
finish("Idle", R, P["pelvis"], start, F)
