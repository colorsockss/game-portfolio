"""스킬 이름과 독립적인 필드 동작. 프레임 번호는 Blender 첫 프레임을 1로 센다."""

import math

# 양손을 고정하고 칼날과 검끝 궤적이 일치해야 하는 구간.
CUTS = {"LowDrive": (12, 14), "CrossReturn": (22, 24), "StepCleave": (68, 70), "PassCut": (20, 22)}
# 왼손이 자루를 쥐고 있어야 하는 프레임. 스킬은 대기 자세에서 한 손으로 시작해 검을 들며 왼손을 얹고, 거둘 때 놓는다.
TWO_HANDS = {"Skill": (4, 16.4), "Bash": (3.4, 16.6), "Aegis": (6.4, 36.4), **dict.fromkeys(CUTS, (1, math.inf))}
# 오른손으로 시위를 잡아당기는 첫 프레임과 떠나기 직전 프레임.
SHOTS = {"RiseRelease": (8, 15), "Reaim": (10, 17), "CloseSnap": (6, 13), "TrackLow": (7, 14), "DeepDraw": (11, 18)}
MOTIONS = {
    "knight": ("DrawCut", "OpenFinish", *CUTS),
    "archer": tuple(SHOTS),
    "mage": ("Halo", "SideReach", "Focus", "Offhand", "Recall", "SkyArc", "StormBrace", "ThunderLift", "LungeCast"),
}


def check_cut_arm(frame, gap, reach):
    """한손 내려베기의 양손 간격(m)과 오른팔의 도달 비율을 본다."""
    if not (1 <= frame <= 31 and .44 <= gap <= 1.7 and 0 <= reach <= 1.0001):
        raise RuntimeError(f"Knight Attack F{frame}: invalid one-hand stance")
    if 14 <= frame <= 15 and reach < .93:
        raise RuntimeError(f"Knight Attack F{frame}: incomplete extension")


def check_diagonal_cut(tips, parts):
    """검끝은 오른쪽에서 뒤로 넘어갔다가 정면에서 가장 빠르게 한 번 지나고 낮게 돌아온다. 좌표는 m, 앞은 -Y다."""
    if parts < 1 or len(tips) != 30 * parts + 1 or not all(math.isfinite(x) for tip in tips for x in tip):
        raise RuntimeError("Knight Attack: incomplete trajectory")
    x, y, z = zip(*tips)
    # 대기는 오른다리 옆에서 앞쪽 아래를 가리킨다.
    if not (x[0] < -.2 and 0 < z[0] < .4 and y[0] < -.4):
        raise RuntimeError("Knight Attack: invalid opening")
    # 준비 중 검이 머리 위를 가로질러 왼쪽으로 돌면 두 번 휘두르는 것처럼 보인다.
    ready = 12 * parts
    if max(x[:ready]) >= 0 or max(y[:ready]) < .1 or max(z[:ready]) < 2.2:
        raise RuntimeError("Knight Attack: windup must stay on the sword side")
    # 게임 판정(0.43초 = 12.9)에 검이 정면을 지나고 그때 가장 빨라야 한다.
    speed = [math.dist(a, b) * 30 * parts for a, b in zip(tips, tips[1:])]
    peak = (speed.index(max(speed)) + .5) / parts  # 두 시각 사이의 속도라 가운데 시각으로 잰다
    front = next((i for i in range(ready, len(x)) if x[i] >= 0), 0)
    if not (12.4 <= peak <= 13.4 and 12.4 <= front / parts <= 13.4 and y[front] < -1.5 and max(speed) < 70):
        raise RuntimeError(f"Knight Attack: impact out of sync, peak {peak:.2f}, front {front / parts:.2f}")
    start, end = 12 * parts, 15 * parts
    if not (all(a > b for a, b in zip(z[start + parts // 2:end], z[start + parts // 2 + 1:end + 1])) and x[end] > .25 and z[end] < .8):
        raise RuntimeError("Knight Attack: expected right-to-left descending cut")
    if min(z) < 0 or max(z[17 * parts:]) > .8 or max(speed[17 * parts:]) > 15 or math.dist(tips[0], tips[-1]) > .05:
        raise RuntimeError("Knight Attack: expected low recovery without another hit")


def sweep_gripped(frame):
    # 이전 가로베기 검토표의 조건이다. 원본의 가려진 손가락 접촉 시각은 추정 범위로 남긴다.
    return frame <= 11 or frame >= 21


def check_sweep_release(frame, wrist_gap, reach):
    """손목 간격은 m, 오른팔의 도달 비율은 어깨와 손목의 직선거리를 두 뼈 길이의 합으로 나눈 값이다."""
    if not (1 <= frame <= 31 and 0 <= wrist_gap <= 1.4 and 0 <= reach <= 1.0001):
        raise RuntimeError(f"Knight Attack F{frame}: invalid arm sample")
    if sweep_gripped(frame) and wrist_gap > .30:
        raise RuntimeError(f"Knight Attack F{frame}: missing two-hand grip")
    if 13 <= frame <= 17 and wrist_gap < .32:
        raise RuntimeError(f"Knight Attack F{frame}: left hand still locked")
    if 13 <= frame <= 14 and reach < .90:
        raise RuntimeError(f"Knight Attack F{frame}: right arm folded at strike")


def check_sweep_arms(left, right, label):
    """첫 가로베기에서 양 팔꿈치와 손목이 가슴을 가로질러 뒤집히지 않아야 한다."""
    # 어깨 중점을 원점으로 삼는다. 가슴의 왼쪽이 +X, 앞이 -Y이며 단위는 m다.
    # 이 경로는 기사의 첫 가로베기에만 해당한다. 화면의 좌우는 상체가 돌면 뒤바뀐다.
    (elbow_l, wrist_l), (elbow_r, wrist_r) = left, right
    if any(not math.isfinite(v) for point in (*left, *right) for v in point):
        raise RuntimeError(f"{label}: invalid arm position")
    if elbow_l[0] < .10 or elbow_r[0] > -.10:
        raise RuntimeError(f"{label}: elbow inside torso")
    # 어깨, 팔꿈치, 손목 순서로 왼팔과 오른팔의 경로를 따로 검사한다.
    if wrist_l[0] - wrist_r[0] < .06 or max(wrist_l[1], wrist_r[1]) > -.12:
        raise RuntimeError(f"{label}: crossed or retracted wrists")


def check_windup_visibility(visible, facing, label):
    """준비 중 망토 뒤에 숨거나 날이 선으로만 보이는 자세를 거른다."""
    if not .8 <= visible <= 1 or not .45 <= facing <= 1:
        raise RuntimeError(f"{label}: concealed blade ({visible:.2f} visible, {facing:.2f} facing)")


def check_opening_guard(samples):
    """첫 가로베기 F1~5의 허리 기준 자루와 검끝을 검사한다. 화면 높이는 300px다."""
    if len(samples) != 5 or any(len(row) != 4 or not all(map(math.isfinite, row)) for row in samples):
        raise RuntimeError("Knight Attack: missing guard samples")
    # 리니지W A에서 직전 타격이 끝날 때의 준비 자세도 포함한다. 두 끝점은 따로 움직인다.
    for grip_x, grip_y, tip_x, tip_y in samples[:3]:
        if math.hypot(grip_x + 16, grip_y) > 12 or math.hypot(tip_x - 18, tip_y - 62) > 12:
            raise RuntimeError("Knight Attack: wrong initial guard")
    for a, b in zip(samples[:2], samples[1:3]):
        if any(abs(x - y) > 4 for x, y in zip(a, b)):
            raise RuntimeError("Knight Attack: premature sword movement")
    third, opened, sweep = samples[2:]
    if math.dist(opened[:2], third[:2]) > 5 or not 25 <= opened[2] - third[2] <= 45:
        raise RuntimeError("Knight Attack: tip must open to the right before the hands move")
    if not 27 <= opened[0] - sweep[0] <= 47 or not 26 <= opened[2] - sweep[2] <= 46:
        raise RuntimeError("Knight Attack: grip and tip must travel left together")


def check_basic_sweep(tips, parts):
    """1초짜리 기사 기본 공격에서 검끝이 한 번만 가로로 베고 멈추는지 검사한다. 좌표는 블렌더 기준 m다."""
    if parts < 1 or len(tips) != 30 * parts + 1 or not all(math.isfinite(x) for tip in tips for x in tip):
        raise RuntimeError("Knight Attack: incomplete sword path")
    # 비교 영상의 F1이 클립 시작이다. F10까지 준비하고 F11~12에서 반대쪽으로 넘긴다.
    x = [tip[0] for tip in tips[::parts]]
    if not (max(x[:10]) < 0 and min(x[10:12]) > .4 and max(x[12:]) < -.4):
        raise RuntimeError("Knight Attack: wrong windup or strike direction")
    if sum(a[0] >= 0 > b[0] for a, b in zip(tips, tips[1:])) != 1:
        raise RuntimeError("Knight Attack: expected one sweep")
    # 팔을 뻗어 호의 끝을 돌 때 X만으로는 역방향처럼 보인다. 몸 앞을 도는 방위각도 확인한다.
    cut = tips[11 * parts:13 * parts + 1]
    angle = [math.atan2(px, -py) for px, py, _ in cut]
    heights = [p[2] for p in cut]
    # F12~13은 정면을 지나 옆으로 뻗는다. F13은 옆으로 벌어진 만큼 전방 깊이는 작아진다.
    # F14에는 가로 회전을 계속하면서 검을 거두므로 검끝과 몸 사이의 거리도 줄어야 한다.
    before, strike, follow = cut[0], cut[parts], cut[-1]
    radius = [math.hypot(px, py) for px, py, _ in (before, strike, follow)]
    if strike[0] >= -.9 or follow[0] - strike[0] < .25 or radius[1] - radius[2] < .25:
        raise RuntimeError("Knight Attack: late sword recovery")
    if not (min(radius[:2]) > 1.15 and before[1] < -1 and strike[1] < -.55 and follow[1] > 0
            and all(a > b for a, b in zip(angle, angle[1:]))
            and .75 < min(heights) <= max(heights) < 1.2 and max(heights) - min(heights) < .15):
        raise RuntimeError("Knight Attack: expected a waist-level arc")
    recovery = tips[18 * parts:]
    if (max(p[2] for p in tips) > 1.15 or min(p[2] for p in tips[14 * parts:]) < .5
            or max(math.dist(p, recovery[0]) for p in recovery) > .35
            or max(math.dist(a, b) for a, b in zip(recovery, recovery[1:])) * parts > .2):
        raise RuntimeError("Knight Attack: second strike or excessive recovery")
    if max(math.dist(a, b) for a, b in zip(tips, tips[1:])) * parts >= 1.6:
        raise RuntimeError("Knight Attack: discontinuous sword tip")


def check_gauntlet_stretch(extension, label):
    # 기사 장갑에서 한 마디보다 더 늘어나는 모서리는 손바닥과 손가락 사이가 벌어진 경우다.
    if not math.isfinite(extension) or extension > .03:
        raise RuntimeError(f"{label}: stretched gauntlet edge by {extension * 1000:.1f} mm")


def check_grip_turn(angles):
    """손바닥 사이 각도의 경계를 풀어 양손이 자루를 놓지 않고 서로를 감는 오류를 검사한다."""
    if len(angles) < 2 or not all(math.isfinite(angle) for angle in angles):
        raise RuntimeError("Knight Attack: missing grip rotation")
    low = high = position = 0.0
    for previous, current in zip(angles, angles[1:]):
        position += math.remainder(current - previous, math.tau)
        low = min(low, position)
        high = max(high, position)
    span = math.degrees(high - low)
    if span > 90:
        raise RuntimeError(f"Knight Attack: relative grip twist {span:.2f} deg")
    return span
