"""궁수의 필드 대기, 걷기(2m/s), 달리기(6m/s), 기본 공격(1초, 0.5초에 발사)을 motion_base.blend의 자세에 덧입혀 만든다.

  Blender -b game/Archer_Game.blend --python motions.py            # 결과를 같은 파일에 저장한다
  Blender -b game/Archer_Game.blend --python motions.py -- <경로>  # 다른 파일에 저장한다
  Blender -b game/Archer_Game.blend --python motions.py -- <경로> run  # 적은 동작만 다시 만든다

각도는 도, 길이는 m, 앞은 -Y, 궁수의 왼쪽(활)은 +X다. 걷기와 달리기는 한 주기이며 0에서 왼발이 몸 아래에 있다.
"""
import sys
from pathlib import Path

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "knight_tripo"))
from motion import Layer, between, first_pose, head, knight_run, load_base, point, rotvec, save, through, turn, unit, waves

HERE = Path(__file__).resolve().parent
ARMS = [part + side for part in ("clavicle_", "upperarm_", "lowerarm_", "hand_") for side in "lr"]
CHEST = ["spine_03", *ARMS]
base = load_base(HERE / "motion_base.blend", ("Idle", "Walk", "Run", "Attack"))
clips = {name: Layer(action, frames=24 if name == "Run" else None) for name, action in base.items()}


def bow_axis():
    """왼손에서 본 활의 위쪽 끝 방향. 활은 왼손에 고정되어 있다."""
    shot = clips["Attack"]
    first_pose(shot.base.name)
    mesh = bpy.data.objects["Weapon_Bow"]
    group = {g.index: g.name for g in mesh.vertex_groups}
    solid = [i for i, v in enumerate(mesh.data.vertices) if group[max(v.groups, key=lambda g: g.weight).group] == "Weapon_L"]
    posed = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices
    points = np.array([posed[i].co for i in solid])
    return shot.R["hand_l"][0].T @ unit(points[points[:, 2].argmax()] - points[points[:, 2].argmin()])


LIMB = bow_axis()
HELD = clips["Run"].R["lowerarm_l"][0].T @ clips["Run"].R["hand_l"][0] @ rotvec(np.radians(10) * LIMB)  # 활을 쥔 손목의 모양. 시위가 팔목에 닿지 않게 조금 기울인다.


def vec(*parts):
    return np.stack(np.broadcast_arrays(*parts), -1)


def low_bow(c, side, front, drop, pitch, out, give=.35):
    """걷기와 달리기: 활을 몸 왼쪽에 낮게 눕혀 든다. 손은 어깨에서 옆(side), 앞(front), 아래(drop)로 떨어진 곳에 둔다.

    손목이 굽은 모양은 바탕의 달리기를 따르고, 아래팔을 축으로 돌려 엄지와 활 위쪽이 앞을 보게 한다.
    바탕은 엄지가 뒤를 보아 공격으로 이어질 때 손이 반 바퀴 돌았다. give는 남은 각도를 손목이 맞추는 비율이다."""
    wrist = c.P["upperarm_l"] * (0, 0, 1) + c.P["upperarm_l"].mean(0) * (1, 1, 0) + vec(side, -front, -drop)
    pole = vec(.4 + 0 * pitch, 1, -.1)
    c.arm("l", wrist, pole)
    p, o = np.radians(pitch), np.radians(out)
    tip = vec(np.cos(p) * np.sin(o), -np.cos(p) * np.cos(o), np.sin(p))
    axis = unit(head("hand_l") - head("lowerarm_l"))
    held = HELD @ LIMB
    want = np.einsum("nji,nj->ni", c.R["lowerarm_l"], tip)
    flat = held - axis * (held @ axis)
    roll = np.unwrap(np.arctan2((want * np.cross(axis, flat)).sum(-1), (want * flat).sum(-1)))
    hand = c.R["lowerarm_l"] @ rotvec(roll[:, None] * axis) @ HELD
    c.arm("l", wrist, pole, between(hand, point(hand, LIMB, tip), np.full(len(c.F), give)))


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


def idle():
    """공격의 첫 자세와 같은 자리에 발을 두고, 활을 내린 채 숨을 쉬며 무게를 옮긴다."""
    c, shot = clips["Idle"], clips["Attack"]
    wave = waves(c.T)
    n = len(c.F)
    for name in ("pelvis", "thigh_l", "calf_l", "foot_l", "thigh_r", "calf_r", "foot_r"):
        c.R[name] = np.repeat(shot.R[name][:1], n, 0)
        c.P[name] = np.repeat(shot.P[name][:1], n, 0)
    c.turn([m for m in c.names if m.startswith("hem")], shot.R["pelvis"][0] @ clips["Idle"].R["pelvis"][0].T)
    c.P["pelvis"] = c.P["pelvis"] + vec(wave(.014, .30), wave(.006, .55), -.030 + wave(.006, .42))
    c.turn(["pelvis"], turn(wave(1.2, .35), 0, wave(1.0, .30)))
    # 활을 든 왼쪽 어깨를 목표로 내밀되 고개는 앞을 본다.
    c.turn(["Abdomen"], turn(-9 + wave(1, .4), wave(.6, .45)))
    c.turn(CHEST, turn(-16 + wave(1.6, .45), wave(1.5, .5)))
    c.turn(["neck_01"], turn(-6))
    c.turn(["head", "hair"], turn(wave(3.0, .10) + wave(1.2, .3, 2), wave(1.0, .6)))
    c.turn(["hair"], turn(0, wave(1.4, .62), wave(2.0, .50, 1, 2.5)))
    for s, late in (("l", .56), ("r", .60)):
        c.turn(["clavicle_" + s], turn(0, 0, wave(1.4, .48) * (1 if s == "r" else -1)))
        c.turn(["hem_" + s], turn(0, wave(1.2, late), wave(1.6, late - .12)))
    c.legs()
    drift = vec(wave(.006, .62), wave(.008, .55), wave(.012, .58))
    # 바탕은 왼팔이 완전히 펴져 뻣뻣하다. 손을 어깨 쪽으로 당겨 팔꿈치를 굽힌다.
    bow = c.P["upperarm_l"] + .94 * (c.P["hand_l"] - c.P["upperarm_l"])
    c.arm("l", bow + drift, vec(.7 + 0 * c.T, .5, -.6), turn(wave(1.5, .6), wave(2.0, .62)) @ c.R["hand_l"])
    c.arm("r", c.P["hand_r"] + drift * (-.6, 1, .8), vec(-.8 + 0 * c.T, .8, -.2), None)
    c.store("Idle")


def walk():
    c = clips["Walk"]
    wave = waves(c.T)
    # 왼발은 .27, 오른발은 .77 근처에서 가장 앞에 있다(오른발이 먼저 .27에 뒤에서 앞으로 온다).
    # 디딘 다리가 내내 굽어 있지 않도록 몸이 발 위를 지날 때 골반을 올린다. 더 올리면 보폭이 길어 몸이 출렁인다.
    c.P["pelvis"][:, 2] += wave(.008, .01, 2, .008)
    c.legs(.987)
    c.turn(["Abdomen"], turn(wave(1.5, .74)))
    c.turn(CHEST, turn(wave(2.5, .74), wave(1.2, .1, 2)))
    c.turn(["hair"], turn(wave(2.0, .85), wave(2.5, .20, 2), wave(3.0, .90)))
    for s, sign in (("l", 1), ("r", -1)):
        c.turn(["hem_" + s], turn(0, wave(2.5, .15, 2), wave(1.5, .9)))
    c.place()
    low_bow(c, .20, wave(.070, .27, 1, .080), .335 + wave(.008, .05, 2), wave(3.0, .85, 1, 20), wave(2.5, .7, 1, -10))
    swing(c, "r", wave(3, .26, 1, -3), wave(9, .30, 1, 17))
    c.store("Walk")


def run():
    """기사 달리기를 좌우로 뒤집어 옮긴다. 활은 뒤로 뺀 왼손에 낮게 눕혀 앞을 겨누고, 오른손은 앞으로 뻗어 균형을 잡는다."""
    c = clips["Run"]
    wave = waves(c.T)
    c.charge(knight_run(c.T, mirror=True), bpy.data.objects["archer"])
    c.turn(["neck_01"], turn(0, -4))
    c.turn(["head"], turn(0, -9))
    c.turn(["hair"], turn(wave(5.0, .95), 26 + wave(6.0, .18, 2), wave(4.0, .02)))
    for s in "lr":
        c.turn(["hem_" + s], turn(wave(2.0, .9), 16 + wave(6.0, .12, 2)))
    c.place()
    low_bow(c, .20, wave(.060, .30, 1, -.060), .385 + wave(.012, .10, 2), wave(4.0, .42, 1, -10), wave(3.0, .30, 1, 2))
    c.store("Run")


def attack():
    """당길 때 두 손과 시위는 그대로 두고 오른쪽 팔꿈치만 화살과 같은 높이로 든다. 놓은 뒤에는 손을 한 바퀴 돌리지 않고 거둔다."""
    c = clips["Attack"]
    f = c.F
    n = len(f)
    hold = f <= 16.01
    # 놓은 손은 화살의 반대쪽으로 밀려 귀 뒤로 갔다가 팔꿈치부터 내려온다.
    last = np.flatnonzero(hold)[-1]
    after = {16: c.P["hand_r"][last], 17.5: (-.315, .325, 1.285), 19.5: (-.385, .360, 1.235), 22: (-.420, .290, 1.125),
             25: (-.385, .120, 1.060), 28: (-.315, -.035, 1.110), 31: c.P["hand_r"][0]}
    wrist = np.where(hold[:, None], c.P["hand_r"], through(after, np.maximum(f, 16)))
    c.turn(["hair"], turn(0, through({1: 0, 9: 0, 13: -2, 17: 1, 20: 7, 24: -3, 28: 1, 31: 0}, f)))
    c.place()
    # 팔은 비틀리지 않은 첫 자세에서 가슴을 따라 옮긴 뒤 맞춘다.
    turned = c.R["spine_03"] @ c.R["spine_03"][0].T
    for name in ("upperarm_r", "lowerarm_r"):
        c.R[name] = turned @ c.R[name][0]
    pole = through({1: (-.75, .85, -.30), 5: (-.95, .35, -.15), 8: (-.95, .55, .10), 11: (-.66, 1, .22), 13.5: (-.60, 1, .20), 16: (-.42, 1, .20),
                    19: (-.45, 1, -.10), 23: (-.60, 1, -.35), 27: (-.70, 1, -.35), 31: (-.75, .85, -.30)}, f)
    held = c.R["hand_r"].copy()
    c.arm("r", wrist, pole, hinge=1)
    # 놓은 뒤의 손은 아래팔을 따라가며 첫 자세의 손목으로 풀린다.
    grip = np.swapaxes(c.R["lowerarm_r"], -1, -2) @ held
    let = np.repeat(grip[last:last + 1], n, 0)
    ease = through({16: 0, 17: .10, 20: .75, 23: 1.02, 31: 1}, np.maximum(f, 16))
    loose = c.R["lowerarm_r"] @ between(let, np.repeat(grip[:1], n, 0), ease)
    c.arm("r", wrist, pole, np.where(hold[:, None, None], held, loose), hinge=1)
    c.store("Attack")


wanted = sys.argv[sys.argv.index("--") + 2:] if "--" in sys.argv else []
for make in (idle, walk, run, attack):
    if not wanted or make.__name__ in wanted:
        make()
for action in base.values():
    bpy.data.actions.remove(action)
save()
