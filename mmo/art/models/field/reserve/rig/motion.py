"""제자리 이동과 공격·피격·사망 클립의 자세를 계산한다. 회전은 바인드 자세에 대한 월드 회전이다."""
from math import atan2, cos, degrees, sin, tau, radians, sqrt
from mathutils import Vector, Quaternion
from anatomy import PEOPLE, BEASTS, SIDES


def ease(t):
    t = min(1., max(0.,t))
    return t*t*(3.-2.*t)


def pulse(t, begin, peak, end):
    return ease((t-begin)/(peak-begin)) * ease((end-t)/(end-peak))


def rot(x=0, y=0, z=0):
    return Quaternion((0,0,1),radians(z)) @ Quaternion((0,1,0),radians(y)) @ Quaternion((1,0,0),radians(x))


def target(v, w):
    return v.rotation_difference(Vector(w).normalized())


def step(phase):
    # 지지기에는 이동 속도를 상쇄하고 회수기에는 발끝을 들어 다음 발자국까지 보낸다.
    if phase < .45:
        return phase-.225, 0.
    u = (phase-.45)/.55
    return .225+.55*u-ease(u), sin(u*tau/2)**2


def trot(t, duration):
    # 대각선 한 쌍이 지면을 딛는 동안 월드 이동량을 상쇄한다.
    # 발끝은 밀어낼 때 아래로, 회수 후 착지하기 전에는 위로 돌린다.
    if t < duration:
        return t-duration*.5, 0., 0.
    u = (t-duration)/(1-duration)
    lift = sin(u*tau/2)**2
    # 발을 뗀 직후와 착지 직전의 관성을 짧게 잡아 같은 쪽 앞뒤 발이 서로 지나치지 않게 한다.
    carry = ease(u) + 5*u*u*(1-u)**2*(1-2*u)
    return t-duration*.5-carry, lift, 19*sin(tau*u)*lift


def ik(start, goal, pole, upper, lower):
    a,b = upper.length, lower.length
    axis = (goal-start).normalized()
    length = min(a+b-.01,max(abs(a-b)+.01,(goal-start).length))
    f = (length*length+a*a-b*b)/(2*length)
    middle = axis*f + (pole-axis*pole.dot(axis)).normalized()*sqrt(max(0.,a*a-f*f))
    return target(upper,middle), target(lower,axis*length-middle)


def strike(style, s, follow):
    # 상박과 전완의 목표 방향을 분리해 팔꿈치가 반대로 꺾이지 않도록 한다.
    if style in ("hex","curse","nova"):
        power = (1 if s<0 or style!="hex" else .42)
        return ((.78*s,-.33,.6 if style=="nova" else .28),(.4*s,-.7,.77),
                (.39*s,-1,.07),(.08*s,-1,.08 if style!="curse" else .24),power)
    if style in ("slam","hammer"):
        return ((.6*s,-.5,1),(-.16*s,-.2,1),(.44*s,-1,-.49),
                (-.25*s,-1,-.52),1 if style=="slam" or s<0 else .32)
    if s>0:
        return ((.35,-.7,-.45),(-.4,-.88,.25),(.62,.15,-1),(.12,-1,-.3),.76)
    if style=="rake":
        return ((-1,.1,.58),(-.78,-.51,.51),(.05+follow*.38,-1,-.12),(.48,-.92,-.4),1)
    return ((-.8,.4,-.37),(-.26,-.63,.79),(.07,-1,.16),(.16+follow*.35,-1,.14),1)


def curve(keys, i):
    """{프레임: 값 또는 튜플}을 지나는 곡선. 키마다 멈칫하지 않고, 두 키 사이의 값을 넘어가지 않는다."""
    at = sorted(keys)
    rows = [v if isinstance(v, tuple) else (v,) for v in (keys[k] for k in at)]
    if i <= at[0] or i >= at[-1]:
        found = rows[0] if i <= at[0] else rows[-1]
    else:
        n = max(k for k, f in enumerate(at) if f <= i)
        def slope(k, c):
            if k in (0, len(at) - 1):
                return 0.
            a, b = ((rows[k+j+1][c]-rows[k+j][c])/(at[k+j+1]-at[k+j]) for j in (-1, 0))
            return 0. if a*b <= 0 else 2*a*b/(a+b)
        h = at[n+1]-at[n]
        u = (i-at[n])/h
        found = tuple((1+2*u)*(1-u)**2*a + u*u*(3-2*u)*b + h*(u*(1-u)**2*slope(n, c) - u*u*(1-u)*slope(n+1, c))
                      for c, (a, b) in enumerate(zip(rows[n], rows[n+1])))
    return found if isinstance(keys[at[0]], tuple) else found[0]


def pounce(key, i):
    """네발짐승의 공격: 몸을 낮춰 모았다가 9프레임(0.3초)에 앞발과 이빨, 또는 뿔이 닿게 덮친다. 길이 단위는 몸의 가장 긴 축이 100이다.

    몸통 이동, 뼈의 (숙임, 기울임, 좌우), 발마다 (앞뒤, 높이, 발끝 숙임)을 돌려준다."""
    if key in ("BriarStag", "SheafRavager"):
        # 뿔을 땅으로 낮춰 겨누고 뒷발로 밀어 들이받은 뒤, 걸린 상대를 위로 쳐올린다.
        body = {0: (0, 0, 0), 5: (0, 8, -6), 7: (0, -5, -5), 9: (0, -19, -4), 12: (0, -17, -6), 17: (0, -9, -3), 25: (0, 0, 0)}
        turns = {"Pelvis": {0: (0, 0, 0), 5: (-3, 0, 0), 9: (3, 0, 0), 12: (-3, 0, 0), 18: (-1, 0, 0), 25: (0, 0, 0)},
                 "Spine": {0: (0, 0, 0), 5: (7, 0, 3), 9: (7, 0, -2), 12: (-8, 3, -5), 17: (-2, 1, -2), 25: (0, 0, 0)},
                 "Neck": {0: (0, 0, 0), 5: (24, 0, 5), 8: (28, 0, 0), 9: (20, 0, -3), 12: (-30, 6, -10), 17: (-6, 2, -4), 25: (0, 0, 0)},
                 "Head": {0: (0, 0, 0), 5: (44, 0, 5), 8: (48, 0, 0), 9: (38, 0, -4), 12: (-36, 12, -13), 17: (-5, 4, -5), 25: (0, 0, 0)},
                 "Tail": {0: (0, 0, 0), 5: (-14, 0, 8), 9: (26, 0, -6), 13: (6, 0, -16), 18: (4, 0, 6), 25: (0, 0, 0)},
                 "Tip": {0: (0, 0, 0), 6: (-22, 0, 12), 10: (36, 0, -8), 14: (4, 0, -24), 19: (6, 0, 9), 25: (0, 0, 0)}}
        feet = {"UpperFront_L": {0: (0, 0, 0), 5: (0, 0, 0), 7: (-11, 7, -10), 9: (-20, 0, 0), 15: (-20, 0, 0), 18: (-9, 5, -8), 21: (0, 0, 0), 25: (0, 0, 0)},
                "UpperFront_R": {0: (0, 0, 0), 4: (0, 0, 0), 6: (-7, 7, -10), 8: (-14, 0, 0), 18: (-14, 0, 0), 21: (-6, 5, -8), 24: (0, 0, 0), 25: (0, 0, 0)},
                "UpperHind_L": {0: (0, 0, 0), 7: (0, 0, 0), 9: (-6, 5, -8), 11: (-12, 0, 0), 18: (-12, 0, 0), 21: (-5, 4, -6), 24: (0, 0, 0), 25: (0, 0, 0)},
                "UpperHind_R": {0: (0, 0, 0), 6: (0, 0, 0), 8: (-6, 5, -8), 10: (-12, 0, 0), 15: (-12, 0, 0), 18: (-6, 4, -6), 21: (0, 0, 0), 25: (0, 0, 0)}}
    else:
        # 엉덩이로 물러앉았다가 앞발을 들고 뛰어들어 물고, 목을 좌우로 털어 뜯는다.
        body = {0: (0, 0, 0), 5: (0, 9, -6.5), 7: (0, -7, 2), 9: (0, -20, -7), 13: (0, -17, -6), 18: (0, -7, -2), 25: (0, 0, 0)}
        turns = {"Pelvis": {0: (0, 0, 0), 5: (3, 0, 0), 7: (-15, 0, 0), 9: (1, 0, 0), 13: (3, 0, 3), 18: (0, 0, 0), 25: (0, 0, 0)},
                 "Spine": {0: (0, 0, 0), 5: (8, 0, 4), 7: (-24, 0, 0), 9: (9, 0, -4), 11: (8, 3, -7), 14: (6, -3, 6), 19: (1, 0, 0), 25: (0, 0, 0)},
                 "Neck": {0: (0, 0, 0), 5: (-15, 0, 6), 7: (-30, 0, 2), 9: (24, 0, -6), 11: (20, 9, -19), 14: (16, -10, 17), 17: (4, 3, -5), 25: (0, 0, 0)},
                 "Head": {0: (0, 0, 0), 5: (-6, 0, 8), 7: (-40, 0, 4), 9: (27, 0, -8), 11: (18, 21, -27), 14: (14, -23, 25), 17: (2, 6, -7), 25: (0, 0, 0)},
                 "Tail": {0: (0, 0, 0), 5: (-16, 0, 10), 8: (30, 0, -5), 12: (10, 0, 20), 15: (8, 0, -20), 19: (2, 0, 8), 25: (0, 0, 0)},
                 "Tip": {0: (0, 0, 0), 6: (-26, 0, 16), 9: (44, 0, -8), 13: (8, 0, 32), 16: (6, 0, -30), 20: (2, 0, 12), 25: (0, 0, 0)}}
        feet = {"UpperFront_L": {0: (0, 0, 0), 5: (0, 0, 0), 7: (-15, 17, 26), 9: (-26, 0, 0), 14: (-26, 0, 0), 17: (-12, 5, -10), 20: (0, 0, 0), 25: (0, 0, 0)},
                "UpperFront_R": {0: (0, 0, 0), 5: (0, 0, 0), 7: (-10, 13, 26), 9.4: (-19, 0, 0), 17: (-19, 0, 0), 20: (-9, 5, -10), 23: (0, 0, 0), 25: (0, 0, 0)},
                "UpperHind_L": {0: (0, 0, 0), 6: (0, 0, 0), 8: (-6, 5, -10), 10: (-12, 0, 0), 18: (-12, 0, 0), 21: (-6, 4, -8), 24: (0, 0, 0), 25: (0, 0, 0)},
                "UpperHind_R": {0: (0, 0, 0), 7.5: (0, 0, 0), 9.5: (-6, 6, -10), 12: (-13, 0, 0), 15: (-13, 0, 0), 18: (-6, 4, -8), 21: (0, 0, 0), 25: (0, 0, 0)}}
    # 늪도마뱀은 배를 깔고 낮게 뻗는다. 다리가 짧아 덜 뛰어오른다.
    low = .55 if key == "BogDrake" else 1.
    return (Vector(curve(body, i))*low, {n: rot(*(low*v for v in curve(k, i))) for n, k in turns.items()},
            {n: tuple(low*v for v in curve(k, i)) for n, k in feet.items()})


def lunge(key, i):
    """사람형의 공격: 무기를 든 쪽으로 허리를 감았다가 왼발을 내디디며 풀어 9프레임(0.3초)에 온몸의 무게를 싣는다. 값의 뜻은 pounce와 같다."""
    heavy = key in ("VeinBreaker", "GlacierYeti", "CinderGolem")
    if key in ("PetalWidow", "MireOracle"):
        # 주술사는 지팡이를 치켜들며 몸을 젖혔다가 앞으로 쏟아 낸다. 발은 반걸음만 나간다.
        body = {0: (0, 0, 0), 5: (0, 5, -1), 9: (0, -9, -5), 13: (0, -8, -4), 19: (0, -3, -1), 25: (0, 0, 0)}
        turns = {"Pelvis": {0: (0, 0, 0), 5: (-5, 0, -12), 9: (6, 0, 8), 13: (5, 0, 9), 25: (0, 0, 0)},
                 "Spine": {0: (0, 0, 0), 5: (-15, -4, -26), 9: (21, 3, 16), 13: (19, 3, 19), 19: (6, 1, 7), 25: (0, 0, 0)},
                 "Head": {0: (0, 0, 0), 5: (-13, 0, -6), 9: (13, 0, 2), 13: (8, 0, 4), 25: (0, 0, 0)}}
        feet = {"UpperLeg_L": {0: (0, 0, 0), 4: (0, 0, 0), 6.5: (-8, 6, -14), 9: (-15, 0, 0), 16: (-15, 0, 0), 19.5: (-7, 4, -8), 23: (0, 0, 0), 25: (0, 0, 0)},
                "UpperLeg_R": {0: (0, 0, 0), 6: (0, 0, 0), 10: (0, 2, 24), 15: (0, 2, 22), 21: (0, 0, 0), 25: (0, 0, 0)}}
    else:
        body = {0: (0, 0, 0), 5: (-1, 6, -5), 9: (1, -17, -9), 13: (1, -17, -10), 19: (0, -7, -4), 25: (0, 0, 0)}
        turns = {"Pelvis": {0: (0, 0, 0), 5: (-2, 0, -26), 9: (5, 0, 17), 13: (6, 0, 23), 19: (2, 0, 9), 25: (0, 0, 0)},
                 "Spine": {0: (0, 0, 0), 5: (-9, -6, -46), 9: (20, 4, 27), 13: (27, 7, 42), 19: (9, 2, 15), 25: (0, 0, 0)},
                 "Head": {0: (0, 0, 0), 5: (-3, 0, -10), 9: (8, 0, 2), 13: (6, 0, 8), 19: (2, 0, 3), 25: (0, 0, 0)}}
        feet = {"UpperLeg_L": {0: (0, 0, 0), 4: (0, 0, 0), 6.5: (-12, 9, -18), 8.7: (-25, 0, 0), 16: (-25, 0, 0), 19.5: (-11, 5, -10), 23: (0, 0, 0), 25: (0, 0, 0)},
                "UpperLeg_R": {0: (0, 0, 0), 5: (0, 0, 0), 9: (0, 4, 34), 15: (0, 4, 32), 21: (0, 0, 0), 25: (0, 0, 0)}}
    # 덩치가 큰 몬스터는 다리가 짧다. 덜 내딛고 상체의 무게로 내리친다.
    short = .72 if heavy else 1.
    # 뒤꿈치를 들면 큰 발의 앞코가 바닥에 묻힌다. 발의 길이만큼 발목을 더 올린다.
    toe = {"CinderGolem": 3.7, "GlacierYeti": 4., "VeinBreaker": 1.2, "MireOracle": 5.7}.get(key, 0.)
    return (Vector(curve(body, i))*short, {n: rot(*curve(k, i)) for n, k in turns.items()},
            {n: (short*a, short*b + toe*max(c, 0)/34, c) for n, (a, b, c) in ((n, curve(k, i)) for n, k in feet.items())})


def collapse(key, i, hip, ankle, reach, tilt):
    """사람형이 쓰러지는 자세. 무릎이 꺾여 엉덩이부터 닿고 등이 넘어가거나, 덩치가 큰 쪽은 무릎을 꿇었다가 앞으로 엎어진다.

    hip과 ankle은 왼다리의 기본 위치, reach는 다리의 길이, tilt는 서 있을 때 등이 앞으로 굽은 각도다. 몸통이 바닥에 닿는 높이는 animate가 맞춘다.
    몸통 이동, 뼈의 회전, 다리마다 (발목 위치, 발의 회전, 무릎이 향하는 쪽), 팔마다 (위팔, 아래팔의 방향), 무기 자루의 방향을 돌려준다."""
    drop = lambda share: -hip.z*(1-share)
    heavy = key in ("CinderGolem", "GlacierYeti", "VeinBreaker", "MireOracle")
    if heavy:
        back = ankle.y-hip.y
        body = {0: (0, 0, -.3), 3: (0, 4, drop(.98)), 7: (0, back-10, drop(.78)), 11: (0, back-19, drop(.55)), 14: (0, back-19, drop(.52)),
                18: (0, back-26, drop(.42)), 23: (0, back-reach*.93, drop(.02)), 35: (0, back-reach*.93, drop(.02))}
        turns = {"Pelvis": {0: (0, 0, 0), 3: (-8, 0, -8), 7: (8, 0, 0), 11: (-4, 0, 4), 14: (8, 2, 6), 18: (38, 3, 4), 23: (88, 4, 2), 35: (88, 4, 2)},
                 "Spine": {0: (4, 0, 0), 3: (-16, 4, -20), 7: (14, -3, 4), 10: (12-.3*tilt, -3, 8), 14: (20-.3*tilt, -2, 10), 18: (50-.6*tilt, 0, 6),
                           23: (93-tilt, 3, 0), 26: (88-tilt, 3, 0), 29: (91-tilt, 3, 0), 35: (91-tilt, 3, 0)},
                 "Head": {0: (-1, 0, 0), 3: (-24, 0, -8), 7: (22, 0, 0), 10: (30, 0, 10), 14: (24, 4, 14), 18: (34, 10, 10), 23: (62, 38, 0),
                          26: (76, 46, 0), 35: (76, 46, 0)}}
        heel = {0: (0, 0), 6: (0, 0), 11: (3, 62), 17: (2, 70), 23: (-4, 146), 35: (-4, 146)}
        feet = {}
        for s, side in SIDES:
            up, roll = curve(heel, i)
            feet["UpperLeg"+side] = (Vector((s*ankle.x*1.12, ankle.y, ankle.z+up)), rot(roll, 0, s*8*ease((i-14)/9)),
                                     Vector((s*.12, -1, -ease((i-8)/12))))
        arms = {"_R": ({3: (-.85, .2, -.35), 7: (-.6, .35, -.8), 11: (-.55, -.2, -1), 16: (-.65, -.55, -.5), 23: (-.66, -.75, 0)},
                       {3: (-.5, -.8, .2), 7: (-.3, -.9, -.4), 11: (-.2, -.85, -.6), 16: (-.35, -.95, 0), 23: (-.15, -1, 0)}),
                "_L": ({3: (.9, .1, -.3), 7: (.6, .3, -.8), 11: (.55, 0, -1), 16: (.8, -.3, -.4), 22: (.97, -.12, 0)},
                       {3: (.5, -.6, .5), 7: (.3, -.7, -.6), 11: (.15, -.5, -.9), 16: (.4, -.9, 0), 22: (.32, -.95, 0)})}
        shaft = {3: (-.3, -.5, .8), 7: (.1, -.8, .5), 11: (.15, -.75, .6), 16: (.5, -.6, .6), 23: (.82, -.57, 0)}
    else:
        body = {0: (0, 0, -.3), 3: (0, 3, drop(.97)), 8: (0, 14, drop(.62)), 13: (0, 25, drop(.12)), 19: (0, 27, drop(.02)), 35: (0, 27, drop(.02))}
        turns = {"Pelvis": {0: (0, 0, 0), 3: (-8, 0, -10), 8: (-10, 0, -8), 13: (-36, 2, -4), 19: (-86, 4, 6), 35: (-86, 4, 6)},
                 "Spine": {0: (4, 0, 0), 3: (-21, 5, -24), 8: (4, 3, -14), 13: (-24, 2, -6), 19: (-92-tilt, 4, 8), 22: (-86-tilt, 4, 8),
                           25: (-90-tilt, 4, 8), 35: (-90-tilt, 4, 8)},
                 "Head": {0: (-1, 0, 0), 3: (-32, 0, -12), 8: (20, 0, -8), 13: (8, 0, 0), 18: (-62, 0, 6), 21: (-98, -22, 8), 24: (-88, -34, 8),
                          35: (-88, -34, 8)}}
        # 왼다리는 튕겨 올랐다가 뻗고, 오른다리는 무릎이 접힌 채 바깥으로 넘어간다.
        far = hip.y+27-reach*.97
        left = {0: (ankle.y, 0, 0), 13: (ankle.y, 0, 0), 18: ((ankle.y+far)*.5, 9, -30), 23: (far, -2.4, -64), 35: (far, -2.4, -64)}
        y, up, roll = curve(left, i)
        fold = ease((i-15)/10)
        feet = {"UpperLeg_L": (Vector((ankle.x*(1+.25*fold), y, ankle.z+up)), rot(roll, 14*fold, 0), Vector((.1, -1, .4))),
                "UpperLeg_R": (Vector((-ankle.x, ankle.y-2*fold, ankle.z-1.5*fold)), rot(-10*fold, -58*fold, -12*fold),
                               Vector((-.05-.95*fold, -1+.75*fold, .4)))}
        arms = {"_R": ({3: (-.8, -.3, -.3), 8: (-.8, -.65, .1), 13: (-.75, -.65, .35), 18: (-.9, 0, .5), 23: (-.95, .3, 0)},
                       {3: (-.35, -.9, .1), 8: (-.5, -.8, .5), 13: (-.45, -.55, .8), 18: (-.75, .2, .65), 23: (-.86, .5, 0)}),
                "_L": ({3: (.85, -.1, -.2), 8: (.7, -.75, .1), 13: (.65, -.8, .3), 18: (.9, -.2, .45), 22: (.88, -.47, 0)},
                       {3: (.4, -.8, .35), 8: (.3, -.95, .3), 13: (.3, -.75, .65), 18: (.75, -.4, .55), 22: (.45, -.9, 0)})}
        shaft = {3: (-.35, -.6, .75), 8: (-.2, -.7, .75), 13: (-.25, -.15, .95), 18: (-.2, .65, .7), 23: (.08, 1, 0)}
    # 앞으로 엎어지는 몬스터는 맞은 충격에 오른쪽으로 돌아, 앞에 선 상대를 덮치지 않고 옆으로 쓰러진다.
    spin = rot(0, 0, curve({0: 0, 3: -6, 11: -46, 16: -64, 35: -64} if heavy else {0: 0, 35: 0}, i))
    waist = Vector((0, hip.y, hip.z))
    return (spin@(waist+Vector(curve(body, i)))-waist, {n: spin@rot(*curve(k, i)) for n, k in turns.items()},
            {n: (spin@goal, spin@sole, spin@pole) for n, (goal, sole, pole) in feet.items()},
            {n: tuple(spin@Vector(curve(k, i)).normalized() for k in pair) for n, pair in arms.items()}, spin@Vector(curve(shaft, i)).normalized())


def flinch(key, i):
    """맞은 동작: 2프레임(0.07초)에 맞은 쪽 어깨와 머리가 뒤로 꺾이고, 한 발 밀려나 버틴 뒤 돌아온다. 값의 뜻은 pounce와 같다."""
    zero = (0, 0, 0)
    if key in PEOPLE:
        body = {0: zero, 2: (-1, 8, -4), 5: (-1, 10, -7), 8: (0, 4, -4), 12: zero, 13: zero}
        turns = {"Pelvis": {0: zero, 2: (-7, 0, -16), 5: (-3, 0, -18), 9: (4, 0, -4), 12: zero, 13: zero},
                 # 등이 젖혀졌다가 배를 감싸듯 앞으로 숙인다.
                 "Spine": {0: zero, 2: (-23, 8, -38), 4: (-15, 8, -36), 7: (13, 2, -16), 10: (7, 0, -4), 12: zero, 13: zero},
                 "Head": {0: zero, 1: (9, 0, 5), 3: (-31, 12, -22), 5: (-14, 9, -16), 8: (16, 0, -2), 12: zero, 13: zero}}
        feet = {"UpperLeg_L": {0: zero, 13: zero},
                "UpperLeg_R": {0: zero, 1: zero, 2.5: (8, 4, -10), 4: (14, 0, 0), 8: (14, 0, 0), 10: (6, 4, -8), 12: zero, 13: zero}}
        size = .7 if key in ("VeinBreaker", "GlacierYeti", "CinderGolem", "MireOracle") else 1.
    elif key in BEASTS:
        body = {0: zero, 2: (3, 6, -3), 5: (3, 7, -6), 8: (1, 2, -3), 12: zero, 13: zero}
        turns = {"Pelvis": {0: zero, 2: (-7, 0, -5), 5: (-5, 0, -6), 9: (2, 0, 0), 12: zero, 13: zero},
                 "Spine": {0: zero, 2: (-10, 5, 9), 5: (-3, 4, 9), 8: (4, 0, 2), 12: zero, 13: zero},
                 "Neck": {0: zero, 2: (-24, 8, 27), 4: (-17, 7, 25), 7: (11, -2, 5), 10: (4, 0, -3), 12: zero, 13: zero},
                 "Head": {0: zero, 1: (12, 0, -6), 3: (-32, 24, 42), 5: (-14, 17, 33), 8: (14, -6, 2), 10: (4, 2, -5), 12: zero, 13: zero},
                 "Tail": {0: zero, 3: (-22, 0, -14), 7: (12, 0, 12), 10: (-4, 0, -4), 12: zero, 13: zero},
                 "Tip": {0: zero, 4: (-34, 0, -24), 8: (18, 0, 20), 11: (-4, 0, -5), 13: zero}}
        # 맞은 쪽 앞발을 들어 물러서고 뒷발로 버틴다.
        feet = {"UpperFront_L": {0: zero, 2: (3, 8, 24), 4: (8, 0, 0), 8: (8, 0, 0), 10: (3, 4, -8), 12: zero, 13: zero},
                "UpperFront_R": {0: zero, 13: zero},
                "UpperHind_L": {0: zero, 1: zero, 3: (5, 4, -10), 5: (9, 0, 0), 9: (9, 0, 0), 11: (3, 3, -6), 12.5: zero, 13: zero},
                "UpperHind_R": {0: zero, 13: zero}}
        size = .7 if key == "BogDrake" else 1.
    else:
        body = {0: zero, 2: (2, 6, 1), 5: (2, 7, -2), 8: (0, 2, -3), 12: zero, 13: zero}
        turns = {"Body": {0: zero, 2: (-19, 7, 8), 4: (-14, 6, 8), 7: (6, -3, 2), 10: (-2, 1, 0), 12: zero, 13: zero},
                 "Face": {0: zero, 2: (-26, 9, 14), 4: (-17, 7, 12), 7: (10, -3, 2), 12: zero, 13: zero}}
        for s, side in SIDES:
            if key == "ReefCrusher":
                turns["Pincer"+side] = {0: zero, 2: (-24, s*26, s*20), 5: (-16, s*20, s*18), 9: (8, 0, 0), 12: zero, 13: zero}
                turns["Grip"+side] = {0: zero, 3: (-34, s*30, s*26), 6: (-18, s*20, s*18), 10: (9, 0, 0), 12: zero, 13: zero}
            elif key == "CopperCrawler":
                turns["Jaw"+side] = {0: zero, 2: (-24, s*24, s*10), 5: (-14, s*16, s*8), 8: (12, -s*6, 0), 12: zero, 13: zero}
            else:
                turns["Wing"+side] = {0: zero, 2: (-16, s*16, -s*14), 4: (-6, s*7, -s*6), 6: (-15, s*13, -s*12), 9: (3, 0, 0), 12: zero, 13: zero}
        still = {0: zero, 13: zero}
        lift = {0: zero, 2: (3, 9, 0), 4: (7, 0, 0), 8: (7, 0, 0), 10: (3, 4, 0), 12: zero, 13: zero}
        feet = {f"Upper{n}{side}": lift if (n+(side == "_L")) % 2 else still for n in range(3) for _, side in SIDES}
        size = 1.
    return (Vector(curve(body, i))*size, {n: rot(*(size*v for v in curve(k, i))) for n, k in turns.items()},
            {n: tuple(size*v for v in curve(k, i)) for n, k in feet.items()})


def crush(key, i):
    """갑각류의 공격. 굴착충은 앞몸을 들었다가 턱으로 내리찍어 물고, 풍뎅이는 날개를 펴며 뿔로 받아 올리고, 집게왕은 오른쪽 집게를 치켜들었다가 내리친다. 값의 뜻은 pounce와 같다."""
    zero = (0, 0, 0)
    if key == "CopperCrawler":
        body = {0: zero, 3: (0, 4, 6), 5: (0, 5, 8.5), 7: (0, 1, 10), 9: (0, -15, -3), 12: (0, -14, -3), 18: (0, -5, 0), 25: zero}
        turns = {"Body": {0: zero, 5: (-16, 0, 0), 7: (-20, 0, 0), 9: (13, 0, 0), 11: (10, 0, 7), 14: (9, 0, -7), 18: (3, 0, 0), 25: zero},
                 "Face": {0: zero, 5: (-31, 0, 0), 7: (-36, 0, 0), 9: (25, 0, 0), 11: (18, 0, 13), 14: (16, 0, -13), 18: (5, 0, 0), 25: zero}}
        for s, side in SIDES:
            turns["Jaw"+side] = {0: zero, 5: (-31, s*24, s*10), 7.5: (-30, s*31, s*12), 9: (27, -s*11, 0), 11: (20, -s*12, 13), 14: (18, -s*12, -13), 18: (5, s*3, 0), 25: zero}
        front = {0: zero, 2: zero, 5: (5, 17, 0), 7: (-6, 21, 0), 9: (-15, 0, 0), 15: (-15, 0, 0), 17.5: (-7, 5, 0), 20: zero, 25: zero}
        middle = {0: zero, 5: zero, 7: (-7, 4, 0), 9: (-13, 0, 0), 16: (-13, 0, 0), 18.5: (-6, 4, 0), 21: zero, 25: zero}
        rear = {0: zero, 6: zero, 7.5: (-5, 3, 0), 9: (-12, 0, 0), 17: (-12, 0, 0), 19.5: (-5, 3, 0), 22: zero, 25: zero}
    elif key == "ScarabDrone":
        body = {0: zero, 5: (0, 9, -5), 7: (0, 3, -5), 9: (0, -19, -4), 12: (0, -18, 0), 18: (0, -7, 0), 25: zero}
        turns = {"Body": {0: zero, 5: (9, 0, 0), 7: (12, 0, 0), 9: (4, 0, 0), 12: (-17, 0, 0), 18: (-5, 0, 0), 25: zero},
                 "Face": {0: zero, 5: (15, 0, 0), 7: (24, 0, 0), 9: (11, 0, 0), 12: (-34, 0, 0), 18: (-8, 0, 0), 25: zero}}
        for s, side in SIDES:
            turns["Wing"+side] = {0: zero, 5: (12, s*20, -s*8), 8: (16, s*34, -s*14), 12: (-7, s*21, -s*9), 18: (-3, s*6, 0), 25: zero}
        front = {0: zero, 5: zero, 7: (-9, 6, 0), 9: (-18, 0, 0), 16: (-18, 0, 0), 18.5: (-8, 5, 0), 21: zero, 25: zero}
        middle = {0: zero, 6: zero, 8: (-7, 5, 0), 10: (-13, 0, 0), 17: (-13, 0, 0), 19.5: (-6, 5, 0), 22: zero, 25: zero}
        rear = {0: zero, 8: zero, 10: (-3, 4, 0), 12: (-7, 0, 0), 18: (-7, 0, 0), 20.5: (-3, 4, 0), 23: zero, 25: zero}
    else:
        body = {0: zero, 5: (2, 7, 2), 7: (2, 3, 3), 9: (-2, -14, -5), 13: (-2, -14, -6), 19: (-1, -5, -2), 25: zero}
        turns = {"Body": {0: zero, 5: (-13, -7, -20), 7: (-14, -8, -19), 9: (12, 5, 15), 13: (14, 6, 19), 19: (4, 2, 6), 25: zero},
                 "Face": {0: zero, 5: (-14, -4, -8), 9: (15, 3, 8), 13: (14, 3, 10), 25: zero},
                 # 왼쪽 집게는 앞을 막는다.
                 "Pincer_L": {0: zero, 5: (13, 0, -26), 9: (-9, 10, 12), 13: (-7, 10, 16), 25: zero},
                 "Grip_L": {0: zero, 5: (26, 0, -33), 9: (-19, 14, 12), 13: (-16, 14, 17), 25: zero}}
        front = {0: zero, 5: zero, 7: (-7, 7, 0), 9: (-14, 0, 0), 16: (-14, 0, 0), 18.5: (-6, 5, 0), 21: zero, 25: zero}
        middle = {0: zero, 5: zero, 7: (-6, 5, 0), 9: (-11, 0, 0), 16: (-11, 0, 0), 18.5: (-5, 5, 0), 21: zero, 25: zero}
        rear = {0: zero, 5: zero, 7: (-6, 4, 0), 9: (-12, 0, 0), 17: (-12, 0, 0), 19.5: (-5, 4, 0), 22: zero, 25: zero}
        # 오른쪽 집게는 마디가 향할 방향으로 정한다. 머리 위로 곧게 치켜들었다가 앞의 땅까지 내리친다.
        aims = {"Pincer_R": {0: (-.6, -.42, .68), 5: (-.72, .22, .8), 7: (-.6, .2, .86), 9: (-.28, -.96, .1), 13: (-.22, -.96, -.02), 19: (-.5, -.66, .5), 25: (-.6, -.42, .68)},
                "Grip_R": {0: (.75, -.54, .38), 5: (.1, -.06, 1.), 7: (.16, .3, .94), 9: (.2, -.86, -.5), 13: (.26, -.74, -.66), 19: (.62, -.72, -.02), 25: (.75, -.54, .38)}}
        slam = {n: target(Vector(k[0]), Vector(curve(k, i))) for n, k in aims.items()}
    return (Vector(curve(body, i)), {n: rot(*curve(k, i)) for n, k in turns.items()} | (slam if key == "ReefCrusher" else {}),
            {f"Upper{n}{side}": curve(k, i) for n, k in enumerate((front, middle, rear)) for _, side in SIDES})


def scuttle(key, leg, home, hip, travel, lift, roll, toe):
    # 여섯 다리 중 세 발을 번갈아 딛는다. 좌우 길이와 발톱이 향한 각도가 달라 착지점을 따로 잡는다.
    if key == "CopperCrawler":
        side = 1 if home.x > 0 else -1
        dx = -side*(5., 1., 7.7)[leg]
        dy = (9., -2.6, -.5)[leg] if side > 0 else (4., -.4, -2.)[leg]
    elif key == "ScarabDrone":
        dx = (hip.x - home.x)*.24
        dy = (5., -2.5, -3.)[leg]
    else:
        dx = (hip.x - home.x)*.21
        dy = (hip.y - home.y)*.27
    return home + Vector((dx, dy + travel, 5.*lift - toe)), .36*roll


def posture(key, bones, legs, clip, i, count, speed, scale, stance=None, tips=None, ground=None, tilt=0.):
    ground=ground or {}  # 바닥에 묻힌 부위를 올리는 높이. 몸통, 다리, 팔마다 따로다.
    t=i/count
    phase=t*tau
    walking=clip=="Walk"
    breathe=sin(phase) if clip=="Idle" else 0.
    swing=sin(phase+.15) if walking else 0.
    bounce=cos(2*phase+.3) if walking else 0.
    wind=pulse(i,0,5,9) if clip=="Attack" else 0.
    impact=pulse(i,5,9,count-1) if clip=="Attack" else 0.
    follow=pulse(i,8,12,count) if clip=="Attack" else 0.
    hit=curve({0:0,2:1,4:1,9:.2,12:0,13:0},i) if clip=="Hit" else 0.
    fall=ease((t-.14)/.68) if clip=="Death" else 0.
    buckle=pulse(t,0,.23,.69) if clip=="Death" else 0.
    humanoid=key in PEOPLE
    beast=key in BEASTS
    root="Pelvis" if humanoid or beast else "Body"
    lean=-wind+impact
    offset=Vector((.95*swing,3*wind-5*impact,-.3+.42*breathe-1.2*wind-1.2*impact-6*buckle))
    if walking:
        offset.z=-(3.3 if humanoid else 2.2)+1.22*bounce
    if walking and stance:
        # 발을 내딛은 뒤 무게가 실릴 때 몸통이 내려가고 좌우 앞다리와 뒷다리가 엇갈린다.
        bounce = -cos(2*tau*(t-stance*.5))
        swing = sin(phase - tau*stance*.5)
        offset.z = -4.6+.86*bounce
        offset.x = .42*sin(phase)
    if humanoid:
        style=PEOPLE[key][-1]
        twist=0 if style in ("slam","curse","nova") else -18*wind+18*impact+6*follow
        poses={"Pelvis":rot(2*lean,2*swing,4*swing+.25*twist),
               "Spine":rot(4+1.5*breathe+2*bounce+13*lean+3*follow,-3*swing,-5*swing+twist),
               "Head":rot(-1+.8*breathe+1.9*bounce+5*lean,0,twist*.27)}
        if clip in ("Attack","Hit"):
            offset,bent,feet=(lunge if clip=="Attack" else flinch)(key,i)
            # 서 있을 때의 앞으로 숙인 각도에 더한다.
            poses={n:bent[n]@q for n,q in (("Pelvis",rot()),("Spine",rot(4)),("Head",rot(-1)))}
        for s,side in SIDES:
            upper,lower,hand="Arm"+side,"Forearm"+side,"Hand"+side
            poses["Clavicle"+side]=poses["Spine"] @ rot(0,-s*(8*wind+4*impact),-s*8*impact)
            a,b,c,d,power=strike(style,s,follow)
            heavy=key in ("VeinBreaker","GlacierYeti","CinderGolem","MireOracle")
            spread=.58 if heavy else .33
            if key=="PetalWidow":
                spread=.72
            pendulum=s*(.71*cos(phase+.15) if walking else .11)
            ra=Vector((s*(spread+.025*breathe),.17+pendulum,-1))
            rb=Vector((s*.045,(-.84 if not heavy else -.54)+pendulum,-.62))
            if heavy:
                rb.x=.16*s
            def blend(idle, anticipate, contact, recoil):
                return idle.lerp(Vector(anticipate),wind*power).lerp(Vector(contact),impact*power).lerp(
                    Vector(recoil),hit)
            u=blend(ra,a,c,(s*.86,.2,-.3))
            v=blend(rb,b,d,(s*.55,-.62,.5))
            bind=bones[upper][2]-bones[upper][1]
            fore=bones[lower][2]-bones[lower][1]
            q=target(bind,u)
            poses[upper]=q
            poses[lower]=target(q@fore,v) @ q
            poses[hand]=rot(5*wind-7*impact+3*breathe,0,6*s*follow) @ poses[lower]
        from weapons import WEAPONS, armed_pose, lay
        if key in WEAPONS:
            armed_pose(key,bones,poses,clip,i,count,swing,breathe,hit)
        if clip=="Death":
            thigh,shin,foot=(bones[n][1] for n in legs[0][:3])
            back=bones["Spine"][2]-bones["Spine"][1]
            offset,down,laid,arms,shaft=collapse(key,i,thigh,foot,(shin-thigh).length+(foot-shin).length,degrees(atan2(-back.y,back.z)))
            offset.z+=ground.get("Torso",0.)
            poses.update(down)
            for s,side in SIDES:
                poses["Clavicle"+side]=poses["Spine"]
                chest=thigh*Vector((0,1,1))+offset
                chest+=poses["Pelvis"]@(bones["Spine"][1]-bones["Pelvis"][1])
                high=(chest+poses["Spine"]@(bones["Arm"+side][1]-bones["Spine"][1])).z
                bind,fore=(bones[n+side][2]-bones[n+side][1] for n in ("Arm","Forearm"))
                u,v=arms[side]
                # 다 쓰러지면 손이 바닥에 닿을 만큼 팔을 내린다.
                rest=ease((i-15)/8)
                fallen=-(high-2-ground.get("Arm"+side,0.))/(bind.length+fore.length)
                u,v=(w.lerp(Vector((w.x,w.y,fallen)),rest) for w in (u,v))
                upper=target(bind,u)
                pair=(upper,target(upper@fore,v)@upper)
                into=ease(i/4)
                for name,q in zip(("Arm","Forearm"),pair):
                    poses[name+side]=poses[name+side].slerp(q,into)
                if side=="_R" and key in WEAPONS:
                    poses["Hand_R"]=poses["Hand_R"].slerp(lay(key,v,shaft,tilt*rest),into)
                else:
                    poses["Hand"+side]=poses["Hand"+side].slerp(pair[1],into)
    elif beast:
        horned=key in ("BriarStag","SheafRavager")
        offset.y+=wind-2*impact
        offset.z-=3.5*wind
        poses={"Pelvis":rot(-3*lean,1.5*swing,3*swing),
               "Spine":rot(1.4*breathe-1.6*bounce+3*lean+10*fall,2*swing,3*swing),
               "Neck":rot(1.5*breathe-2*bounce+(-6 if horned else -16)*wind+15*impact+19*fall,0,-3*swing-6*wind),
               "Head":rot(2*breathe-2*bounce+(25 if horned else -21)*wind+(33 if horned else 10)*impact-10*follow+15*fall,0,5*breathe+3*swing),
               "Tail":rot(5*breathe+10*impact+9*swing,0,9*breathe+12*swing),
               "Tip":rot(10*breathe-6*impact+12*swing,0,15*breathe+20*swing)}
        if walking and stance:
            poses["Pelvis"]=rot(0,1.2*swing,-5*swing)
            poses["Spine"]=rot(-.6*bounce,-1.2*swing,5*swing)
        if key=="BogDrake":
            offset*=.6
        if clip in ("Attack","Hit"):
            offset,poses,feet=(pounce if clip=="Attack" else flinch)(key,i)
    else:
        offset*=.66
        if walking and stance:
            # 굴착충의 배가 발끝보다 먼저 땅에 닿지 않게 하고, 집게왕은 다리에 무게를 싣는다.
            center, amplitude = {"CopperCrawler": (.48, .49), "ReefCrusher": (-4., 1.15),
                                 "ScarabDrone": (-6.8, 1.15)}[key]
            offset.z = center + amplitude*bounce
        poses={"Body":rot(1.8*breathe+8*lean,3*swing,3*swing),
               "Face":rot(2*breathe+15*lean,2*swing,-5*lean)}
        for s,side in SIDES:
            if key=="ReefCrusher":
                poses["Pincer"+side]=rot(4*s*breathe+6*s*swing-17*wind+61*impact,-6*s*wind,s*7*wind)
                poses["Grip"+side]=rot(7*s*breathe+9*s*swing-34*wind+93*impact+6*follow,-s*13*wind,s*13*impact)
            elif key=="CopperCrawler":
                poses["Jaw"+side]=rot(2*breathe+13*lean,s*(3*breathe+17*wind-8*impact),s*6*wind)
            else:
                poses["Wing"+side]=rot(3*breathe+8*swing+19*wind-7*impact,-s*(3*breathe+6*swing+13*wind-4*impact),0)
        if clip in ("Attack","Hit"):
            offset,poses,feet=(crush if clip=="Attack" else flinch)(key,i)
    parents={"Root":Quaternion()}
    starts={"Root":Vector((0,0,0))}
    for name,(parent,head,tail,_) in bones.items():
        if not parent:
            continue
        starts[name]=head+offset if name==root else starts[parent]+parents[parent]@(head-bones[parent][1])
        parents[name]=poses.get(name,parents[parent])
    for i_leg,(a,b,c,pole,delay) in enumerate(legs):
        h,k,f=bones[a][1],bones[b][1],bones[c][1]
        stride=speed*count/30/scale
        if walking and stance:
            advance,lift,roll=trot((t+delay)%1,stance)
            # 각 발목의 앞뒤 편차를 줄여 접지 구간을 다리의 도달 범위에 맞춘다.
            if beast:
                front = a.startswith("UpperFront")
                span = .94 if front else .62
                height = 6.1 if front else 4.95
                goal=f+Vector((0,span*(h.y-f.y)+advance*stride,height*lift))
            else:
                goal,roll = scuttle(key, i_leg//2, f, h, stride*advance, lift, roll, tips[c])
        else:
            advance,lift=step((t+delay)%1) if walking else (0,0)
            if not humanoid:
                stride=min(stride, 41 if beast else 29)
            goal=f+Vector((0,advance*stride,(7 if humanoid else 5)*lift))
            roll=-17*lift if humanoid else -7*lift
        if clip in ("Attack","Hit"):
            ahead,lift,roll=feet[a]
            # 사람형은 내딛거나 물러난 만큼 발을 바깥으로 벌려 앞에서 봐도 버티고 선 자세가 되게 한다.
            goal=f+Vector((.24*abs(ahead)*(1 if a.endswith("_L") else -1) if humanoid else 0,ahead,lift))
        if clip=="Death" and humanoid:
            goal,sole,pole=laid[a]
            goal=goal+Vector((0,0,ground.get(a,0.)))
            poses[a],poses[b]=ik(starts[a],goal,pole,k-h,f-k)
            poses[c]=sole
            continue
        qa,qb=ik(starts[a],goal,pole,k-h,f-k)
        side=1 if a.endswith("_L") else -1
        if key=="BogDrake":
            # 왼쪽으로 눕는다. 깔린 다리는 배 앞으로 뻗어 발을 땅에 눕히고, 위쪽 다리는 허공에 늘어진다.
            folded=(rot(24,64),rot(-26,22),rot(6,-84)) if side>0 else (rot(-18,-8),rot(20,-18),rot(12))
        elif beast:
            folded=(rot(27,10*side),rot(-47,-6*side),rot(26))
        else:
            folded=(rot(0,52*side),rot(0,89*side),rot(0,120*side))
        # 구르는 몸 아래로 다리가 버팀목처럼 남지 않게 먼저 접는다.
        tuck=ease((i-6)/7) if key=="BogDrake" and fall else fall
        poses[a]=qa.slerp(folded[0],tuck)
        poses[b]=qb.slerp(folded[1],tuck)
        poses[c]=rot(roll).slerp(folded[2],tuck)
    if fall and not humanoid:
        if beast:
            down=rot(3*fall,95*fall)
            if key=="BriarStag":
                # 넓은 뿔 끝에 몸이 매달리지 않도록 목부터 돌린다.
                poses["Neck"]=rot(0,-42*fall)@poses["Neck"]
                poses["Head"]=rot(0,-72*fall)@poses["Head"]
            if key=="SheafRavager":
                # 바깥 뿔이 지렛대처럼 몸을 들지 않도록 넘어지는 쪽으로 턱을 접는다.
                poses["Neck"]=rot(0,-23*fall)@poses["Neck"]
                poses["Head"]=rot(0,-49*fall)@poses["Head"]
            if key=="BogDrake":
                # 등지느러미가 땅에 닿을 때까지 구른다. 고개와 꼬리는 한 박자 늦게 떨어진다.
                down=rot(2*fall,curve({0: 0, 7: -9, 16: 66, 20: 88, 23: 80, 26: 84, 35: 84},i))
                late=curve({0: 0, 9: 0, 19: .4, 25: 1, 35: 1},i)
                writhe=curve({0: 0, 5: 1, 11: -.8, 17: 0, 35: 0},i)
                # 누운 뒤에는 몸의 x축 회전이 땅 위에서 좌우로 휘는 방향, z축 회전이 위아래다.
                poses["Neck"]=rot(-14*writhe-12*late,0,24*writhe+7*late)@poses["Neck"]
                poses["Head"]=rot(-26*writhe-26*late,16*late,34*writhe+12*late)@poses["Head"]
                poses["Tail"]=rot(16*late,0,-38*writhe-9*late)@poses["Tail"]
                poses["Tip"]=rot(44*late,0,-66*writhe-7*late)@poses["Tip"]
        else:
            if key=="ReefCrusher":
                for sign,side in SIDES:
                    poses["Pincer"+side]=rot(84*fall,sign*23*fall)
                    poses["Grip"+side]=rot(134*fall,sign*13*fall)
            if key=="CopperCrawler":
                for sign,side in SIDES:
                    poses["Jaw"+side]=rot(38*fall,sign*4*fall)
            if key=="ScarabDrone":
                for sign,side in SIDES:
                    poses["Wing"+side]=rot(-18*fall,sign*14*fall)
            down=rot(0,172*fall)
        poses={n:down@q for n,q in poses.items()}
    return root,offset,poses
