"""원본 시각별 검토표와 양쪽 관절 기록의 누락을 검사한다. 동작의 품질은 육안으로 판단한다."""

import argparse
import csv
import math
import tempfile
from pathlib import Path


def read(folder, name, keys, expected=None):
    with (folder / f"{name}.csv").open(encoding="utf-8-sig", newline="") as file:
        reader = csv.DictReader(file)
        rows = {}
        for row in reader:
            key = tuple(row[k] for k in keys)
            if None in row or None in row.values() or not all(key) or key in rows:
                raise ValueError(f"{name}:{reader.line_num}: malformed or duplicate row {key}")
            rows[key] = row
    if expected is not None and rows.keys() != expected:
        raise ValueError(f"{name}: missing {sorted(expected - rows.keys())[:3]}, extra {sorted(rows.keys() - expected)[:3]}")
    return rows


def point(row, stage):
    return tuple(float(row[f"{stage} {axis} mm"]) for axis in "XYZ")


def check_visible_pairs(source, comparison):
    # 두 표식이 같은 화면에 모두 보일 때만 두 지점 사이의 차이를 계산할 수 있다.
    def seen(*labels):
        for label in labels:
            for pattern in ("{} {} px", "{}{}"):
                keys = [pattern.format(label, axis) for axis in "XY"]
                if not any(key in source for key in keys):
                    continue
                if not all(key in source for key in keys) or bool(source[keys[0]]) != bool(source[keys[1]]):
                    raise ValueError(f"F{source['F']}: incomplete landmark {label}")
                if not source[keys[0]]:
                    return False
                if not all(math.isfinite(float(source[key])) for key in keys):
                    raise ValueError(f"F{source['F']}: invalid landmark {label}")
                return True
        raise ValueError(f"F{source['F']}: missing landmark column {labels}")

    for metric, first, second in (
        ("양발 가로간격 px", ("왼장화",), ("오른장화",)),
        ("발목 간격 px", ("화면 왼발목", "왼발목"), ("화면 오른발목", "오른발목")),
        ("머리 허리축 °", ("머리",), ("허리",)),
        ("검 각도 °", ("검손",), ("검끝",)),
        ("검 방향 °", ("자루 부근",), ("검끝",)),
        ("허리 기준 검끝 px", ("허리",), ("검끝",)),
        ("검손에서 검끝 방향 °", ("검손",), ("검끝",)),
        ("검손에서 검끝까지 벡터 px", ("검손",), ("검끝",)),
    ):
        if metric + " 후" in comparison:
            a, b = seen(*first), seen(*second)
            if (a and b) != bool(comparison[metric + " 후"]):
                raise ValueError(f"F{source['F']}: source visibility disagrees with {metric}")


def bend(a, b, c):
    length = math.dist(a, b) * math.dist(b, c)
    if not length > 0:
        raise ValueError("Degenerate joint chain")
    cosine = sum((y - x) * (z - y) for x, y, z in zip(a, b, c)) / length
    return math.degrees(math.acos(max(-1, min(1, cosine))))


def check_pose(frame, field, body, legs):
    def joint(name, stage="UE 필드"):
        return point(field[frame, name], stage)

    def compare(value, table, key, label, tolerance=.001):
        if not math.isclose(value, float(table[key]), abs_tol=tolerance):
            raise ValueError(f"F{frame}: inconsistent {label} ({key})")

    # 체간은 블렌더 좌표, 팔꿈치와 무릎 및 양손 거리는 필드 좌표로 기록한다.
    left, right, hips = (joint(name, "블렌더") for name in ("upperarm_l", "upperarm_r", "pelvis"))
    x, y, z = ((a + b) / 2 - c for a, b, c in zip(left, right, hips))
    compare(math.degrees(math.atan2(y, z)), body, "상체 앞 기울기 °", "forward lean")
    compare(math.degrees(math.atan2(x, z)), body, "상체 옆 기울기 °", "side lean")
    compare(hips[2] / 10, body, "골반 높이 cm", "hip height")
    for side, label in (("l", "왼"), ("r", "오른")):
        grip_key = f"검 본과 {label}쪽 중지 뿌리 거리 mm"
        if grip_key in body:
            compare(math.dist(joint("weapon_r"), joint(f"middle_01_{side}")), body, grip_key, "grip distance")
        for stage, prefix in (("UE 필드", "현재 필드"), ("블렌더", "블렌더")):
            arm, elbow, hand, thigh, knee, foot = (
                joint(f"{name}_{side}", stage)
                for name in ("upperarm", "lowerarm", "hand", "thigh", "calf", "foot")
            )
            arm_angle = bend(arm, elbow, hand)
            leg_angle = bend(thigh, knee, foot)
            if stage == "UE 필드":
                compare(arm_angle, body, f"{label}팔꿈치 굽힘 °", f"bend for lowerarm_{side}")
                compare(leg_angle, body, f"{label}무릎 굽힘 °", f"bend for calf_{side}")
            if legs:
                leg = legs[frame, label + "쪽"]
                finger = joint(f"middle_01_{side}", stage)
                toe = joint(f"ball_{side}", stage)
                back = math.degrees(math.atan2(thigh[1] - knee[1], thigh[2] - knee[2]))
                for key, value in (("허벅지 후방", back), ("무릎 굽힘", leg_angle),
                                   ("정강이와 발등", bend(knee, foot, toe)), ("팔꿈치 굽힘", arm_angle),
                                   ("전완과 손바닥", bend(elbow, hand, finger))):
                    compare(value, leg, f"{prefix} {key} °", f"stride chain {side}", .002)


def check_sampling(folder, rig, subframes):
    # 같은 시간에도 블렌더, FBX, 언리얼의 키가 다르다. 중간 표본은 별도의 측정으로 검사한다.
    last = 2 * (len(subframes) - 1)
    dense = read(folder, "sampling", ["표본"], {(str(i),) for i in range(last + 1)})
    for stage in ("블렌더", "FBX", "UE 시퀀스"):
        keys = [i for i in range(last + 1) if dense[str(i),][stage] == "키"]
        # 균등하게 구운 파일에서 중간 키가 빠진 경우를 찾는다. 블렌더 원본은 비균등할 수 있다.
        steps = {b - a for a, b in zip(keys, keys[1:])}
        if not keys or keys[0] != 0 or keys[-1] != last or (stage != "블렌더" and len(steps) != 1):
            raise ValueError(f"Missing keys: {stage}")
    for (key,), row in dense.items():
        index = int(key)
        if not math.isclose(float(row["초"]), index / 240, abs_tol=1e-6):
            raise ValueError(f"Invalid playback timestamp at {key}")
        if any(row[stage] not in ("키", "보간") for stage in ("블렌더", "FBX", "UE 시퀀스")):
            raise ValueError(f"Missing key classification at {key}")
        for pair in ("블렌더→FBX", "블렌더→UE 원시", "UE 원시→압축", "블렌더→UE 압축"):
            if (row[pair + " 본"],) not in rig or not 0 <= float(row[pair + " 최대차 mm"]) <= .5:
                raise ValueError(f"Playback deviation at {key}: {pair}")
        if index % 2 == 0:
            sample = subframes[str(index // 2),]
            if sample["구분"] != row["블렌더"] or not math.isclose(float(row["초"]), float(sample["초"]), abs_tol=1e-6):
                raise ValueError(f"Inconsistent sample at {key}")
            for label, pair in (("FBX", "블렌더→FBX"), ("UE", "블렌더→UE 원시")):
                if not math.isclose(float(row[pair + " 최대차 mm"]), float(sample[f"최대 {label} 위치차 mm"]), abs_tol=.001):
                    raise ValueError(f"Inconsistent sample error at {key}")


def review_points(body, motion, comparison, projected, rig, hidden):
    # 위치마다 전신을 육안 검사한 뒤 재대조할 시점을 뽑는다. 굽힘과 변위는 방향을 따로 본다.
    count = len(body)
    ordered = [(str(i),) for i in range(count)]

    def extremes(part, metric, series, *, both=False):
        if not all(math.isfinite(v) for v in series.values()):
            raise ValueError(f"Invalid measurement: {part} {metric}")
        events = [("최대", max(series.values()))]
        if both and min(series.values()) != events[0][1]:
            events.append(("최소", min(series.values())))
        for label, value in events:
            matches = [i for i, v in series.items() if v == value]
            index = matches[0]
            yield (part, metric, label, index, max(0, index - 1), min(count - 1, index + 1), value, len(matches))

    for metric in body[("0",)]:
        if metric not in ("F", "원본 검토 초", "블렌더 프레임", "필드 초"):
            yield from extremes("전신", metric, {i: float(body[key][metric]) for i, key in enumerate(ordered)}, both=True)
    for name, in rig:
        for metric in ("직전 대비 필드 회전 °", "필드 변위 mm", "블렌더와 필드 위치 차이 mm"):
            first = 0 if metric.startswith("블렌더") else 1
            yield from extremes(name, metric, {i: float(motion[str(i), name][metric]) for i in range(first, count)})
    excluded = set()
    for metric in comparison[("0",)]:
        if not metric.endswith(" 후"):
            continue
        before = metric.removesuffix(" 후") + " 전"
        name = metric.removesuffix(" 후")
        after = {}
        field = {}
        worse = {}
        for i, key in enumerate(ordered):
            row = comparison[key]
            screen = projected[key]
            distance = screen.get(name, screen.get(name + " 차이"))
            if distance is None:
                raise ValueError(f"F{i}: missing field measurement for {name}")
            if not all((row[metric], row[before], distance)):
                pair = (str(i), name)
                if (any((row[metric], row[before], distance)) or pair not in hidden or
                        hidden[pair]["미확인 사유"].strip() in ("", "-", "미확인", "가림")):
                    raise ValueError(f"F{i}: unexplained missing measurement for {name}")
                excluded.add(pair)
                continue
            field[i] = float(distance)
            after[i] = float(row[metric])
            delta = after[i] - float(row[before])
            if not math.isfinite(delta):
                raise ValueError(f"F{i}: invalid change for {metric}")
            if delta > 0:
                worse[i] = round(delta, 6)
        if after:
            yield from extremes("원본과 블렌더 차이", name, after)
            yield from extremes("원본과 필드 차이", name, field)
        if worse:
            yield from extremes("수정 후 차이 증가량", name, worse)
    if excluded != hidden.keys():
        raise ValueError(f"Unexpected exclusions: {sorted(hidden.keys() - excluded)[:3]}")


def write_points(path, rows):
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8-sig", newline="", dir=path.parent, delete=False) as out:
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(("부위", "항목", "기준", "F", "앞", "뒤", "값", "같은 값의 위치 수"))
        writer.writerows(rows)
    Path(out.name).replace(path)


def check(folder, bone_count, stride=False):
    # 원본 조사표를 기준으로 삼아 여러 파일에서 같은 프레임이 통째로 빠져도 잡는다.
    sources = read(folder, "sources", ["실제 플레이", "시작 초"])
    source, = [row for row in sources.values() if row["용도"] == "주기 분석"]
    count = int(source["본 구간 위치 수"])
    fps = float(source["재생 위치 간격 기준 fps"])
    start, end = float(source["시작 초"]), float(source["끝 초(포함)"])
    if count < 2 or not fps > 0 or not math.isclose(start + (count - 1) / fps, end, abs_tol=.001):
        raise ValueError("Invalid source timing")
    frames = {(str(i),) for i in range(count)}
    source_frames = read(folder, "source-frames", ["F"], frames)
    review = read(folder, "coverage", ["F"], frames)
    final = read(folder, "final-review", ["F"], frames)
    comparison = read(folder, "comparison", ["F"], frames)
    projected = read(folder, "field-vs-source" if (folder / "field-vs-source.csv").exists() else "field-vs-rom", ["F"], frames)
    body = read(folder, "body", ["F"], frames)
    legs = {}
    if stride or (folder / "extension.csv").exists() or (folder / "feet.csv").exists():
        feet = read(folder, "feet", ["F", "쪽"], {(f, s) for f, in frames for s in ("왼발", "오른발")})
        legs = read(folder, "extension", ["F", "쪽"], {(f, s) for f, in frames for s in ("왼쪽", "오른쪽")})
        for key, leg in legs.items():
            if not feet[key[0], key[1].replace("쪽", "발")]["ROM 확대 육안"].strip():
                raise ValueError(f"{key}: missing boot observation")
            if feet[key[0], key[1].replace("쪽", "발")]["영상 초"] != final[key[:1]]["원본 최종 확인 초"]:
                raise ValueError(f"{key}: boot review timestamp mismatch")
            for stage in ("블렌더", "현재 필드"):
                for joint in ("허벅지 후방", "무릎 굽힘", "정강이와 발등", "팔꿈치 굽힘", "전완과 손바닥"):
                    if not math.isfinite(float(leg[f"{stage} {joint} °"])):
                        raise ValueError(f"{key}: invalid angle for {joint}")
            side = key[1].removesuffix("쪽")
            for joint in ("무릎", "팔꿈치"):
                angle = float(leg[f"현재 필드 {joint} 굽힘 °"])
                if not math.isclose(angle, float(body[key[:1]][f"{side}{joint} 굽힘 °"]), abs_tol=.01):
                    raise ValueError(f"{key}: inconsistent stride angle for {joint}")
    rig = read(folder, "rig", ["본"])
    if len(rig) != bone_count:
        raise ValueError(f"Expected {bone_count} bones, found {len(rig)}")
    samples, = {int(bone["표본 수"]) for bone in rig.values()}
    if samples < 2:
        raise ValueError("Insufficient interpolation samples")
    subframes = read(folder, "subframes", ["표본"], {(str(i),) for i in range(samples)})
    for (index,), sample in subframes.items():
        if (sample["UE 위치차 본"],) not in rig:
            raise ValueError(f"Unknown bone at sample {index}")
        if not all(math.isfinite(float(value)) for key, value in sample.items() if key not in ("구분", "UE 위치차 본")):
            raise ValueError(f"Invalid interpolation data at sample {index}")
    check_sampling(folder, rig, subframes)
    pairs = {(f, name) for f, in frames for name, in rig}
    field = read(folder, "field-joints", ["F", "본"], pairs)
    motion = read(folder, "motion", ["F", "본"], pairs)
    parts = ("전신·하중", "머리·척추·골반", "왼팔", "오른팔", "왼다리", "오른다리", "왼쪽 발목·발",
             "오른쪽 발목·발", "무기·장비", "접지·연결", "원본 판독 한계", "블렌더·필드 재대조", "육안 차이·사유")
    start_sample = round(float(body["0",]["필드 초"]) * 120)
    for key, row in review.items():
        i = int(key[0])
        for part in parts:
            if row[part].strip() in {"", "-", "미확인", "미검사", "보류", "완료", "통과"}:
                raise ValueError(f"F{i}: missing observation or reason for {part}")
        at = float(source_frames[key]["원본 초"])
        if not math.isclose(at, start + i / fps, abs_tol=.001) or at != float(comparison[key]["원본 초"]):
            raise ValueError(f"F{i}: source timestamp mismatch")
        direct = final[key]
        pose, frame, overlay = body[key], comparison[key], projected[key]
        if (pose["원본 검토 초"] != frame["원본 초"] or overlay.get("ROM 초", overlay.get("원본 초")) != frame["원본 초"]
                or not pose["필드 초"] == frame["UE 초"] == direct["필드 초"] == overlay["UE 초"]
                or not pose["블렌더 프레임"] == direct["블렌더 프레임"] == frame["블렌더 프레임"]
                or direct["필드 캡처 번호"] != frame["필드 촬영 파일 번호"]):
            raise ValueError(f"F{i}: inconsistent comparison frames")
        if not all(math.isfinite(float(value)) for value in pose.values()):
            raise ValueError(f"F{i}: invalid body measurements")
        check_pose(str(i), field, pose, legs)
        tick = round(float(pose["필드 초"]) * 120)
        if (tick - start_sample - round(i * 120 / fps)) % (samples - 1) or not 0 <= tick < samples:
            raise ValueError(f"F{i}: skipped or repeated playback pose")
        sample = subframes[str(tick),]
        if not math.isclose(float(pose["블렌더 프레임"]), 1 + tick / 4, abs_tol=.0001) or pose["필드 초"] != sample["초"]:
            raise ValueError(f"F{i}: inconsistent playback time")
        for column, label in (("상체 앞 기울기 °", "상체 앞 기울기 °"), ("상체 옆 기울기 °", "옆 기울기 °"),
                              ("골반 높이 cm", "골반 높이 cm"), ("왼쪽 밑창 mm", "왼밑창 mm"), ("오른쪽 밑창 mm", "오른밑창 mm")):
            if not math.isclose(float(pose[column]), float(sample[label]), abs_tol=.001):
                raise ValueError(f"F{i}: different playback pose for {column}")
        if not direct["직접 대조"].strip() or not direct["원본 판독 범위"].strip():
            raise ValueError(f"F{i}: missing visual comparison")
        if not abs(at - float(direct["원본 최종 확인 초"])) < .5 / fps:
            raise ValueError(f"F{i}: final review offset exceeds half a frame")
        if "SHA256" in source_frames[key] and source_frames[key]["SHA256"] != direct["대조용 화면 SHA256"]:
            raise ValueError(f"F{i}: source image mismatch")
        if i:
            prev = final[(str(i - 1),)]
            duplicate = direct["대조용 화면 SHA256"] == prev["대조용 화면 SHA256"]
            if int(direct["직전과 동일한 화면 바이트"]) != duplicate:
                raise ValueError(f"F{i}: incorrect duplicate flag")
        if int(comparison[key]["본 수"]) != bone_count:
            raise ValueError(f"F{i}: incomplete rig")
    for key, bone in field.items():
        frame = comparison[(key[0],)]
        step = motion[key]
        parent = step["부모 본"]
        if parent != motion["0", key[1]]["부모 본"] or (parent and ((parent,) not in rig or parent == key[1])):
            raise ValueError(f"{key}: invalid parent")
        if bone["원본 초"] != frame["원본 초"] or bone["게임 초"] != frame["UE 초"]:
            raise ValueError(f"{key}: joint timestamp mismatch")
        visibility = bone.get("원본 육안 판독 범위", bone.get("ROM 육안 판독 범위", ""))
        if not visibility.strip() or visibility != step["원본 판독 범위"]:
            raise ValueError(f"{key}: missing or conflicting visibility")
        for metric in ("블렌더 X mm", "블렌더 Y mm", "블렌더 Z mm", "UE 필드 X mm", "UE 필드 Y mm",
                       "UE 필드 Z mm", "거리 mm", "시작 기준 회전차 °"):
            if not math.isfinite(float(bone[metric])):
                raise ValueError(f"{key}: invalid joint measurement")
        distance = math.dist(point(bone, "블렌더"), point(bone, "UE 필드"))
        if not all(math.isclose(distance, float(v), abs_tol=.001)
                   for v in (bone["거리 mm"], step["블렌더와 필드 위치 차이 mm"])):
            raise ValueError(f"{key}: inconsistent position error")
        i = int(key[0])
        if i:
            previous = field[str(i - 1), key[1]]
            for stage, label in (("블렌더", "블렌더"), ("UE 필드", "필드")):
                displacement = math.dist(point(previous, stage), point(bone, stage))
                if not math.isclose(displacement, float(step[f"{label} 변위 mm"]), abs_tol=.001):
                    raise ValueError(f"{key}: inconsistent {stage} displacement")
                if not 0 <= float(step[f"직전 대비 {label} 회전 °"]) <= 180:
                    raise ValueError(f"{key}: invalid rotation")
    hidden = read(folder, "unobserved", ["F", "항목"]) if (folder / "unobserved.csv").exists() else {}
    points = list(review_points(body, motion, comparison, projected, rig, hidden))
    for key, row in source_frames.items():
        check_visible_pairs(row, comparison[key])
    print(f"Coverage and consistency: {count} frames, {len(pairs)} joint samples, {len(parts)} review fields per frame")
    return points


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    parser.add_argument("--bones", required=True, type=int)
    parser.add_argument("--stride", action="store_true")
    parser.add_argument("--points", action="store_true", help="Write review-points.csv beside the review tables")
    args = parser.parse_args()
    points = check(args.folder, args.bones, args.stride)
    if args.points:
        write_points(args.folder / "review-points.csv", points)
