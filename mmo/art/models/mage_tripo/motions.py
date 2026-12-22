"""마법사의 필드 대기, 걷기(2m/s), 달리기(6m/s), 기본 공격(1.2초, 0.4초에 발사)을 motion_base.blend의 자세에 덧입혀 만든다.

  Blender -b game/Mage_Game.blend --python motions.py            # 결과를 같은 파일에 저장한다
  Blender -b game/Mage_Game.blend --python motions.py -- <경로>  # 다른 파일에 저장한다

각도는 도, 길이는 m, 앞은 -Y, 마법사의 오른쪽(지팡이)은 -X다. 걷기와 달리기는 한 주기이며 0에서 왼발이 몸 아래에 있다.
"""
import sys
from pathlib import Path

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "knight_tripo"))
from motion import Layer, first_pose, knight_run, load_base, point, rig, rotvec, save, through, turn, unit, waves

HERE = Path(__file__).resolve().parent
ARMS = [part + side for part in ("clavicle_", "upperarm_", "lowerarm_", "hand_") for side in "lr"]
CHEST = ["spine_03", *ARMS]
base = load_base(HERE / "motion_base.blend", ("Idle", "Walk", "Run", "Attack"))
clips = {name: Layer(action) for name, action in base.items()}


def staff_axis():
    """오른손에서 본 지팡이 머리 쪽 방향. 지팡이는 오른손에 고정되어 있다."""
    walk = clips["Walk"]
    first_pose(walk.base.name)
    posed = bpy.data.objects["Weapon_Staff"].evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices
    points = np.array([v.co for v in posed])
    return walk.R["hand_r"][0].T @ unit(points[points[:, 2].argmax()] - points[points[:, 2].argmin()])


STAFF = staff_axis()
# 기본 공격의 바탕은 손가락이 벌어져 지팡이를 쥐지 않는다. 걷기의 쥔 손을 쓴다.
GRIP = {n: m.to_quaternion() for n, m in first_pose(clips["Walk"].base.name)[0].items()
        if n.endswith("_r") and n.startswith(("thumb", "index", "middle", "ring", "pinky"))}


def vec(*parts):
    return np.stack(np.broadcast_arrays(*parts), -1)


def hold_staff(c, wrist, pitch, out, pole=(-1, .7, -.35)):
    """걷기에서 쥔 손목 모양을 쓰고, 지팡이 머리가 pitch만큼 위, out만큼 바깥 앞을 보게 한다."""
    p, o = np.radians(pitch), np.radians(out)
    aim = vec(-np.cos(p) * np.sin(o), -np.cos(p) * np.cos(o), np.sin(p))
    n = len(c.F)
    c.arm("r", wrist, np.broadcast_to(pole, (n, 3)), point(np.repeat(clips["Walk"].R["hand_r"][:1], n, 0), STAFF, aim))


def swing(c, side, reach, flex):
    """팔을 어깨에서 앞(+)뒤로 더 흔들고 팔꿈치를 더 굽힌다."""
    upper, lower, palm = (part + side for part in ("upperarm_", "lowerarm_", "hand_"))
    across = c.R["spine_03"] @ (1, 0, 0)
    move = rotvec(-np.radians(reach)[:, None] * across)
    line = lambda a, b: unit(c.P[b] - c.P[a])
    hinge = unit(np.cross(line(upper, lower), line(lower, palm)) - .35 * across)
    bend = rotvec(np.radians(flex)[:, None] * hinge)
    c.R[lower], c.R[palm] = move @ bend @ c.R[lower], move @ bend @ c.R[palm]
    c.R[upper] = move @ c.R[upper]


def follow(c, wrist_side, height):
    """어깨를 기준으로 옆, 앞, 아래. 걸음마다 가슴이 돌아도 지팡이가 출렁이지 않게 좌우와 앞뒤는 평균을 쓴다."""
    at = c.P["upperarm_r"]
    return at.mean(0) * (1, 1, 0) + at * (0, 0, 1) + vec(*wrist_side, height)


def idle():
    """지팡이를 걷기와 같은 각도로 세워 들고, 숨을 쉬며 무게를 옮긴다."""
    c = clips["Idle"]
    wave = waves(c.T)
    c.P["pelvis"] = c.P["pelvis"] + vec(wave(.014, .30), wave(.005, .55), -.012 + wave(.005, .42))
    c.turn(["pelvis"], turn(wave(1.0, .35), 0, wave(.9, .30)))
    c.turn(["Abdomen"], turn(3 + wave(.8, .4), wave(.5, .45)))
    c.turn(CHEST, turn(6 + wave(1.2, .45), wave(1.3, .5)))
    c.turn(["head"], turn(wave(3.0, .10) + wave(1.0, .3, 2), wave(1.0, .6)))
    for s, sign in (("l", -1), ("r", 1)):
        c.turn(["clavicle_" + s], turn(0, 0, sign * wave(1.2, .48)))
        c.turn(["hem_" + s], turn(0, wave(.8, .58), wave(.8, .45)))
    c.legs()
    swing(c, "l", 5 + wave(2.0, .60), 14 + wave(3.0, .55))
    drift = vec(wave(.005, .62), wave(.006, .55), wave(.010, .58))
    hold_staff(c, follow(c, (-.215, -.245), -.270) + drift, 54 + wave(1.5, .66), -7 + wave(1.5, .60))
    c.store("Idle")


def walk():
    c = clips["Walk"]
    wave = waves(c.T)
    # 디딘 다리가 내내 굽어 있지 않도록 몸이 발 위를 지날 때 골반을 올린다. 더 올리면 보폭이 길어 몸이 출렁인다.
    c.P["pelvis"][:, 2] += wave(.008, .01, 2, .008)
    c.legs(.987)
    c.turn(["Abdomen"], turn(wave(1.5, .74)))
    c.turn(CHEST, turn(wave(3.0, .74), wave(1.0, .1, 2)))
    for s in "lr":
        c.turn(["hem_" + s], turn(0, wave(1.5, .15, 2), wave(1.0, .9)))
    c.place()
    swing(c, "l", wave(4, .30, 1, -9), wave(5, .34, 1, -10))
    hold_staff(c, follow(c, (-.235, wave(.022, .27, 1, -.190)), -.290 + wave(.006, .10, 2)), wave(2.0, .15, 1, 43), wave(1.5, .60, 1, -6))
    c.store("Walk")


def run():
    """기사 달리기를 옮긴다. 지팡이는 뒤로 뺀 오른손에 낮게 눕혀 머리로 앞을 겨누고, 왼손은 앞으로 뻗어 균형을 잡는다."""
    c = clips["Run"]
    wave = waves(c.T)
    c.charge(knight_run(c.T), bpy.data.objects["mage"])
    # 왼무릎이 올라오는 .65에 옷자락을 내려야 왼쪽 앞섶이 늘어나지 않는다.
    for s in "lr":
        c.turn(["hem_" + s], turn(wave(2.0, .15), 3 + wave(8.0, .38, 2) + wave(4.0, .15)))
    c.place()
    hold_staff(c, follow(c, (-.20, wave(.055, .28, 1, .015)), -.385 + wave(.010, .10, 2)), wave(4.0, .90, 1, -10), wave(2.0, .80, 1, 2))
    c.store("Run")


def attack():
    """지팡이의 궤적과 몸은 그대로 둔다. 왼손은 얼굴을 가로지르지 않고 가슴 앞에서 힘을 모았다가 지팡이를 내지를 때 옆으로 펼친다."""
    c = clips["Attack"]
    f, n = c.F, len(c.F)
    home = c.P["hand_l"][0]
    wrist = through({1: home, 6: (.300, -.300, 1.105), 11: (.185, -.400, 1.190), 16: (.095, -.440, 1.215), 19: (.150, -.500, 1.185),
                     22: (.400, -.420, 1.130), 25: (.560, -.215, 1.085), 29: (.585, -.010, 1.050), 35: (.540, .075, 1.030),
                     43: (.475, .020, 1.025), 52: (.375, -.130, 1.050), 61: home}, f)
    pole = through({1: (1, .8, -.5), 11: (1, .45, -.7), 18: (1, .45, -.8), 25: (.6, 1, -.6), 35: (.5, 1, -.3), 48: (.8, 1, -.4), 61: (1, .8, -.5)}, f)
    # 팔은 비틀리지 않은 첫 자세에서 가슴을 따라 옮긴 뒤 맞추고, 손은 아래팔보다 조금 늦게 따라온다.
    turned = c.R["spine_03"] @ c.R["spine_03"][0].T
    first = np.repeat(c.R["lowerarm_l"][:1].transpose(0, 2, 1) @ c.R["hand_l"][:1], n, 0)
    for name in ("upperarm_l", "lowerarm_l"):
        c.R[name] = turned @ c.R[name][0]
    c.arm("l", wrist, pole, hinge=1)
    lag = through({1: 0, 11: -14, 17: -22, 21: 16, 25: 24, 30: 8, 40: -4, 61: 0}, f)
    across = np.cross(unit(c.P["hand_l"] - c.P["lowerarm_l"]), unit(c.P["lowerarm_l"] - c.P["upperarm_l"]))
    c.R["hand_l"] = rotvec(np.radians(lag)[:, None] * unit(across)) @ c.R["lowerarm_l"] @ first
    for s in "lr":
        c.turn(["hem_" + s], turn(0, through({1: 0, 21: 0, 24: 0, 29: 3, 37: -1, 46: .5, 61: 0}, f)))
    c.store("Attack", fixed=GRIP)


for make in (idle, walk, run, attack):
    make()
for action in base.values():
    bpy.data.actions.remove(action)
save()
