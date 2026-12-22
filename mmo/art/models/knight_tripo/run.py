"""기사 달리기(Run, 6m/s): 몸을 낮추고 검을 겨눈 채 돌진하는 자세(run_base.blend)에 가슴, 팔, 망토의 움직임을 더한다.

  Blender -b SolarKnight_Animated.blend --python run.py            # 결과를 같은 파일에 저장한다
  Blender -b SolarKnight_Animated.blend --python run.py -- <경로>  # 다른 파일에 저장한다

다리와 골반, 머리는 바탕 그대로다. 각도는 도, 시각은 왼발이 닿는 순간을 0으로 둔 주기(0~1)이며 두 주기가 한 묶음이다.
"""
import sys
from pathlib import Path

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from motion import CAPE, FINGERS, SCALE, finish, first_pose, left_fist, rest, rig, turn, unit, rotvec, waves

FRAMES, CYCLES, PARTS = 50, 2, 4
F = np.arange(FRAMES * PARTS + 1) / PARTS + 1
T = (F - 1) / FRAMES * CYCLES
wave = waves(T)

CHEST = wave(5, .78)  # 왼팔이 뒤로 갈 때 왼쪽 어깨도 뒤로 돈다(+ = 왼쪽 어깨가 뒤).
LEFT = wave(17, .30)  # 왼팔을 앞(+)뒤로 더 흔드는 각도
LEFT_ELBOW = wave(12, .72, 1, 6)  # 뒤로 갈 때 팔꿈치를 더 굽힌다.
RIGHT = wave(5, .80)  # 검을 든 팔은 작게 흔들어 검의 무게가 보이게 한다.
FIST = .35  # 왼손을 말아 쥐는 정도
# 망토 마디마다 위아래(걸음마다 한 번)와 좌우(한 주기에 한 번)로 물결치는 각도와, 다음 마디로 넘어가는 늦음
LIFT, SWAY, LAG = (2, 5, 9, 13), (1, 3, 5, 7), .085

clip = "Run"
grip = first_pose("Idle")[0]
with bpy.data.libraries.load(str(Path(__file__).with_name("run_base.blend"))) as (_, into):
    into.actions = [clip]
base = into.actions[0]
start = first_pose(base.name)
moving = [b.name for b in rig.data.bones if b.parent and not b.name.startswith((*FINGERS, "Weapon"))]
R, pelvis = {name: np.empty((len(F), 3, 3)) for name in moving}, np.empty((len(F), 3))
for n, f in enumerate(F):
    bpy.context.scene.frame_set(int(f), subframe=f % 1)
    for name in moving:
        R[name][n] = np.array(rig.pose.bones[name].matrix.to_3x3().normalized()) @ rest(name).T
    pelvis[n] = np.array(rig.pose.bones["pelvis"].head) * SCALE
for name, fist in left_fist(grip).items():
    start[0][name] = start[0][name].to_quaternion().slerp(fist, FIST).to_matrix().to_4x4()

# 가슴이 돌면 팔과 망토가 함께 돌고, 허리는 절반만 돈다. 머리는 앞을 본다.
R["Abdomen"] = turn(CHEST / 2) @ R["Abdomen"]
for name in ("spine_03", *CAPE, *(part + side for part in ("clavicle_", "upperarm_", "lowerarm_", "hand_") for side in "lr")):
    R[name] = turn(CHEST) @ R[name]
for side, reach, flex in (("l", LEFT, LEFT_ELBOW), ("r", RIGHT, 0 * T)):
    upper, lower, hand = (part + side for part in ("upperarm_", "lowerarm_", "hand_"))
    # 팔은 숙인 가슴의 좌우 축으로 흔들고, 팔꿈치는 위팔과 아래팔이 이루는 면 안에서 굽힌다.
    swing = rotvec(-np.radians(reach)[:, None] * (turn(CHEST) @ (1, 0, 0)))
    along = lambda name: unit(R[name] @ rest(name)[:, 1])
    bend = rotvec(np.radians(flex)[:, None] * unit(np.cross(along(upper), along(lower))))
    R[lower], R[hand] = swing @ bend @ R[lower], swing @ bend @ R[hand]
    R[upper] = swing @ R[upper]
for m, name in enumerate(CAPE):
    lift = wave(LIFT[m], .1 + LAG * m, 2) + wave(LIFT[m] * .3, .3 + LAG * m, 3)
    R[name] = turn(wave(SWAY[m], .2 + 1.5 * LAG * m), lift) @ R[name]
for name in moving:
    R[name][-1] = R[name][0]

bpy.data.actions.remove(base)
finish(clip, R, pelvis, start, F)
