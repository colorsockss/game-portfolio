"""궁수의 선택 대기(8초 반복). motion_base.blend의 첫 자세에서 무게 중심, 몸통, 두 팔, 활을 다시 잡고 숨과 무게 이동을 입힌다.

  Blender -b game/Archer_Game.blend --python selection.py            # 결과를 같은 파일에 저장한다
  Blender -b game/Archer_Game.blend --python selection.py -- <경로>  # 다른 파일에 저장한다

앞은 -Y, 궁수의 왼쪽(활)은 +X다. 활은 앞쪽 끝이 허벅지 앞 안쪽으로 내려오고 뒤쪽 끝이 팔 뒤로 올라가며, 시위는 아래팔과 몸 사이를 지난다.
숨은 한 번에 80프레임이고, 세 번 쉬는 동안 무게와 시선이 한 번 천천히 오간다.
"""
import math
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Quaternion

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "knight_tripo"))
from motion import Layer, load_base, rig, rotvec, save, turn, unit, waves

FRAMES, BREATHS = 240, 3
IN, DOWN = 18, 20  # 활의 앞쪽 끝이 몸 안쪽과 아래를 보는 각도
ROLL = 36  # 시위가 활대 위에서 몸 쪽으로 기우는 각도
GRIP = 12  # 그 가운데 손목을 꺾지 않고 주먹 안에서 활자루를 돌려 맞추는 각도
ARMS = [part + side for part in ("clavicle_", "upperarm_", "lowerarm_", "hand_") for side in "lr"]
CHEST = ["spine_03", *ARMS]
NECK = ["neck_01", "head", "hair"]

base = load_base(Path(__file__).with_name("motion_base.blend"), ("SelectionIdle",))["SelectionIdle"]
c = Layer(base, parts=1, frames=FRAMES)
for name in c.names:  # 바탕에서는 첫 자세만 쓴다.
    c.R[name][:], c.P[name][:] = c.R[name][0], c.P[name][0]
wave = waves(c.T)
# 숨마다 깊이가 조금씩 다르고, 들이쉴 때보다 내쉴 때가 길다.
depth = 1 + wave(.14, .40)


def breath(size, late=0):
    """late 프레임 늦게 따라오는 숨. 들이쉰 끝에서 size, 내쉰 끝에서 -size다."""
    x = 2 * np.pi * ((c.F - 1 - late) / (FRAMES / BREATHS) - .42)
    return size * depth * np.cos(x + .28 * np.sin(x))


def vec(*parts):
    return np.stack(np.broadcast_arrays(*parts, c.T)[:-1], -1)


# ---- 자세: 골반을 뒤로 물려 오른발 위에 싣고, 가슴과 어깨는 골반과 반대로 기울인다. ----
c.turn(["pelvis"], turn(6 + wave(1.1, .30), -2, 5 + wave(.9, .22)))
c.P["pelvis"] = c.P["pelvis"] + vec(.004 + wave(.009, .22), .050 + wave(.004, .45), .016 + breath(.0015))
c.turn(["Abdomen"], turn(1 + wave(.8, .34), 1 - breath(.5), 2 - wave(.5, .22)))
c.turn(CHEST, turn(1 + wave(1.0, .38), 1 - breath(1.5, 3), 4 - wave(.8, .24)))
c.turn(["neck_01"], turn(wave(1.0, .50), 2 - breath(.4, 5), 1))
c.turn(["head"], turn(-2 + wave(3.2, .56) + wave(1.1, .30, 2), 3 + breath(.5, 8) + wave(.8, .70), 3 + wave(1.2, .60)))
c.turn(["hair"], turn(-2 + wave(2.6, .60), 2 + breath(1.0, 14), 2 + wave(1.6, .64) + breath(.6, 18)))
for s, sign in (("l", -1), ("r", 1)):
    c.turn(["clavicle_" + s], turn(0, 0, sign * (-3 + breath(1.6, 4))))
    c.turn(["hem_" + s], turn(0, breath(.7, 10), wave(1.0, .30)))
# 힘을 뺀 왼발은 조금 더 앞과 밖에 둔다.
c.P["foot_l"] = c.P["foot_l"] + (.030, -.085, 0)
c.P["calf_l"] = c.P["calf_l"] + (.030, -.085, 0)
c.R["foot_l"] = turn(7) @ c.R["foot_l"]
c.legs(.994)

# ---- 활: 활대의 축과 시위 쪽을 정하고, 손은 그 활을 쥔 채 따라간다. ----
mesh = bpy.data.objects["Weapon_Bow"]
group = {g.index: g.name for g in mesh.vertex_groups}
solid = [i for i, v in enumerate(mesh.data.vertices) if group[max(v.groups, key=lambda g: g.weight).group] == "Weapon_L"]
posed = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices
points = np.array([posed[i].co for i in solid])
bow, string = rig.pose.bones["Weapon_L"], np.array(rig.pose.bones["string"].head)
# 바탕 동작은 집게손가락 쪽을 뒤로 둔 채 활을 쥔다. 그 손의 집게손가락 쪽 활대를 앞으로 돌려 손바닥이 몸을 보게 한다.
limb = unit(points[points[:, 1].argmax()] - points[points[:, 1].argmin()])


def frame(axis, toward):
    """활대의 축과 시위 쪽으로 만든 직교 좌표."""
    toward = unit(toward - axis * (toward @ axis))
    return np.stack([axis, toward, np.cross(axis, toward)], 1)


i, d = math.radians(IN), math.radians(DOWN)
aim = np.array((-math.sin(i) * math.cos(d), -math.cos(i) * math.cos(d), -math.sin(d)))
up = unit(np.array((0, 0, 1)) - aim * aim[2])
inside = np.cross(aim, up) * -np.sign(np.cross(aim, up)[0])
lean = math.radians(ROLL - GRIP)
hold = frame(aim, up * math.cos(lean) + inside * math.sin(lean)) @ frame(limb, string - np.array(bow.head)).T
side = np.array((1.0, 0, 0))
rock = rotvec(np.radians(breath(1.9, 9) + wave(.7, .5))[:, None] * side) @ turn(wave(1.2, .46))  # 숨을 따라 활의 두 끝이 번갈아 오르내린다.
drift = vec(-breath(.002, 7) + wave(.003, .4), breath(.003, 8), breath(.004, 6))
start = c.P["upperarm_l"].mean(0)
c.arm("l", .35 * c.P["upperarm_l"] + .65 * start + (.113, .050, -.418) + drift, vec(.55, 1, 0), rock @ hold @ c.start[1]["hand_l"])
start = c.P["upperarm_r"].mean(0)
c.arm("r", .35 * c.P["upperarm_r"] + .65 * start + (-.072, .010, -.430) + drift * (-1, .8, 1.1), vec(-.55, 1, 0), None)
c.R["hand_r"] = turn(0, breath(1.2, 14)) @ c.R["hand_r"]

axis = np.array(bow.matrix.to_3x3().normalized()).T @ limb
spin = math.radians(GRIP) * np.sign(np.cross(up, inside) @ aim)
c.store("SelectionIdle", fixed={"Weapon_L": bow.rotation_quaternion @ Quaternion(axis.tolist(), spin)})
bpy.data.actions.remove(base)
save()
