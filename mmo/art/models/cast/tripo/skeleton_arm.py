"""해골의 오른팔 관절과 정면 대각선 베기. 좌표는 대기 자세의 키 기준이다."""
import math
from mathutils import Matrix, Vector as V
import relics
from giants import smooth, translate

# 팩의 L.*.001은 해골의 오른팔이다. 말단 뼈를 손목으로 쓴다.
UPPER, LOWER, HAND = 'L.UpperLeg.001', 'L.DownLeg.001', relics.RIG['Skeleton'][1]
SHOULDER = V((-.125,.020,.775))
ELBOW = V((-.157,.045,.614))
WRIST = V((-.179,-.012,.455))


def bind(coords, arms, keys, weights):
    # 가는 뼈에는 이웃 평균이 반대편 관절까지 번진다. 관절 주변에서만 두 뼈를 섞는다.
    upper,lower,hand,torso = [keys.index(k) for k in (UPPER,LOWER,HAND,'Torso')]
    for (x,_,z),arm,row in zip(coords,arms,weights):
        if x<0 and (arm==1 or (x<-.112 and .60<z<.82)):
            row[:] = 0
            if z>ELBOW.z+.012:
                row[torso] = smooth((z-SHOULDER.z+.019)/.031)
                row[upper] = 1-row[torso]
            elif z>WRIST.z+.015:
                row[upper] = smooth((z-ELBOW.z+.012)/.024)
                row[lower] = 1-row[upper]
            else:
                row[lower] = smooth((z-WRIST.z+.015)/.030)
                row[hand] = 1-row[lower]
        else:
            row[torso] += row[upper]+row[lower]
            row[upper] = row[lower] = 0


def slash(spine, frame):
    # 손과 검의 길이 방향을 같은 평면에 가둔다. 깊이가 바뀌어도 정면 투영은 한 직선이다.
    t = smooth((frame-5)/8)
    start,finish = V((-.235,0,1.078)), V((.13,0,.38))
    diagonal = (finish-start).normalized()
    forward = V((0,-1,0))
    # 준비 자세의 손목 방향을 고정된 목표로 보간한다. 팔이 내려오기 시작하면 손목도 풀린다.
    windup = 1-smooth((frame-5.75)/3.75)
    angle = -1.13+1.77*t-.91*windup
    blade = math.cos(angle)*forward+math.sin(angle)*diagonal
    edge = math.sin(angle)*forward-math.cos(angle)*diagonal
    basis = Matrix((edge.cross(blade),edge,blade)).transposed()
    hand = basis@relics.carry_basis('Skeleton').to_3x3().transposed()
    anchor = V(relics.RIG['Skeleton'][2])
    wrist = start.lerp(finish,t)+hand@(WRIST-anchor)

    # 손목의 깊이와 팔꿈치 위치를 두 뼈의 길이로 풀어 어깨와 위팔이 떨어지지 않게 한다.
    shoulder = spine@SHOULDER
    arm,fore = ELBOW-SHOULDER,WRIST-ELBOW
    reach = .308+.024*math.sin(math.pi*t)+.005*windup
    radius2 = (wrist.x-shoulder.x)**2+(wrist.z-shoulder.z)**2
    wrist.y = shoulder.y-math.sqrt(max(0,reach**2-radius2))
    axis = (wrist-shoulder).normalized()
    # 들어 올릴 때 팔꿈치도 앞으로 보내 손목 한 곳에 회전이 몰리지 않게 한다.
    pole = V((-.85,-.42,.76)).lerp(V((-.85,-.65,-.35)),windup)
    bend = (pole-axis*axis.dot(pole)).normalized()
    along = (reach**2+arm.length_squared-fore.length_squared)/(2*reach)
    elbow = shoulder+along*axis+math.sqrt(arm.length_squared-along**2)*bend
    recovery = smooth((frame-14)/10)
    blend = smooth(frame/4.85)-recovery
    rest = spine.to_quaternion()
    # 복귀할 때 손이 골반을 통과하지 않도록 팔을 몸 앞에서 거둔다.
    lift = Matrix.Rotation(-.65*math.sin(math.pi*recovery),3,'X').to_quaternion()

    def joint(origin, target, rotation, raise_arm=True):
        q = rest.slerp(rotation,blend)
        if raise_arm:
            q = lift@q
        return translate(target)@q.to_matrix().to_4x4()@translate(-origin)

    up = joint(SHOULDER,shoulder,arm.rotation_difference(elbow-shoulder))
    down = joint(ELBOW,up@ELBOW,fore.rotation_difference(wrist-elbow))
    grip = joint(WRIST,down@WRIST,hand.to_quaternion(),False)
    center = grip@anchor
    if frame<=7:
        # 들어 올리는 동안 아래팔과 손목에서 손잡이로 향하는 선이 과도하게 꺾이지 않아야 한다.
        joint_pos = down@WRIST
        assert (joint_pos-up@ELBOW).angle(center-joint_pos)<math.radians(30)
    if 5<=frame<=13:
        assert (center-start.lerp(finish,t)).xz.length<1e-5
        if frame==5:
            # 정면은 -Y다. 들어 올린 검 끝이 손보다 뒤를 향해야 한다.
            axis = grip.to_3x3()@relics.carry_basis('Skeleton').to_3x3().col[2]
            assert center.z>1 and axis.y>0
    return {UPPER:up,LOWER:down,HAND:grip}
