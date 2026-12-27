"""기사 검토 기록의 사본에 누락과 잘못된 측정을 넣어 검사기가 거부하는지 확인한다."""

import csv
import math
import shutil
import sys
import tempfile
import unittest
from pathlib import Path


CLIENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(CLIENT / "Scripts"))
from check_animation_review import check, check_visible_pairs, write_points
from field_motions import (check_basic_sweep, check_cut_arm, check_diagonal_cut, check_gauntlet_stretch, check_grip_turn,
                           check_opening_guard, check_sweep_arms, check_sweep_release, check_windup_visibility, sweep_gripped)


class AnimationReviewTest(unittest.TestCase):
    def test_one_handed_cut_keeps_the_off_hand_free_and_strikes_once(self):
        folder = CLIENT.parent / "docs/animation/knight-ingame"
        with (folder / "playback.csv").open(encoding="utf-8-sig", newline="") as f:
            samples = list(csv.DictReader(f))
        tips = []
        for i, row in enumerate(samples):
            self.assertEqual(int(row["표본"]), i)
            check_cut_arm(1 + i / 8, float(row["손목 간격 m"]), float(row["오른팔 도달률"]))
            tips.append(tuple(float(row[f"검끝 {axis} m"]) for axis in "XYZ"))
        check_diagonal_cut(tips, 8)
        # 잘못된 준비 자세, 머리 위를 넘어간 검, 되돌아온 타격, 회수 중 다시 튀는 검
        for index, replacement in ((0, (.7, -1., .6)), (64, (.3, .6, 2.4)),
                                   (110, tips[106]), (180, tips[104])):
            with self.assertRaises(RuntimeError):
                check_diagonal_cut(tips[:index] + [replacement] + tips[index + 1:], 8)
        with self.assertRaises(RuntimeError):
            check_diagonal_cut(tips[:-1], 8)
        # 같은 궤적이라도 판정 시각에서 두 프레임 밀리면 거부한다.
        with self.assertRaises(RuntimeError):
            check_diagonal_cut([tips[0]] * 16 + tips[:-16], 8)
        for gap, reach in ((.1, .99), (.8, .70)):
            with self.assertRaises(RuntimeError):
                check_cut_arm(14, gap, reach)

    def test_first_strike_is_reviewed_from_both_sides(self):
        folder = CLIENT.parent / "docs/animation/knight-diagonal"
        for view in ("front", "back"):
            check(folder / view, 57)
            with (folder / view / "travel.csv").open(encoding="utf-8-sig", newline="") as f:
                rows = list(csv.DictReader(f))
            self.assertEqual(len(rows), 43 * 4)
            for point in ("자루", "검끝"):
                for space in ("화면", "허리"):
                    series = [r for r in rows if r["위치"] == point and r["좌표"] == space]
                    self.assertEqual([int(r["F"]) for r in series], list(range(43)))
                    for i, row in enumerate(series):
                        visible = bool(row["원본 X"])
                        adjacent = visible and i > 0 and bool(series[i - 1]["원본 X"])
                        for stage in ("원본", "이전", "현재", "필드"):
                            self.assertEqual(bool(row[stage + " X"]), visible)
                            self.assertEqual(bool(row[stage + " 거리"]), adjacent)

    def test_sweep_detaches_left_hand_reaches_at_impact_and_grips_again(self):
        for frame in (1, 11, 21, 31):
            self.assertTrue(sweep_gripped(frame))
            check_sweep_release(frame, .22, .60)
            with self.assertRaisesRegex(RuntimeError, "missing two-hand grip"):
                check_sweep_release(frame, .45, .80)
        for frame in (13, 13.5, 14):
            self.assertFalse(sweep_gripped(frame))
            check_sweep_release(frame, .56, .97)
            with self.assertRaisesRegex(RuntimeError, "left hand still locked"):
                check_sweep_release(frame, .23, .96)
            with self.assertRaisesRegex(RuntimeError, "folded"):
                check_sweep_release(frame, .53, .57)

    def test_sweep_release_survives_export_and_compression(self):
        path = CLIENT.parent / "docs/animation/knight-sweep/grip.csv"
        with path.open(encoding="utf-8-sig", newline="") as f:
            rows = list(csv.DictReader(f))
        for stage in ("블렌더", "FBX", "언리얼 원시", "언리얼 압축"):
            samples = [r for r in rows if r["단계"] == stage]
            self.assertEqual([int(r["표본"]) for r in samples], list(range(241)))
            for i, row in enumerate(samples):
                frame = 1 + i / 8
                with self.subTest(stage=stage, frame=frame):
                    self.assertEqual(float(row["블렌더 F"]), frame)
                    check_sweep_release(frame, float(row["양손목 간격 mm"]) / 1000,
                                        float(row["오른팔 도달률 %"]) / 100)
                    # 오른손 소켓부터 검 본까지의 거리는 왼손을 놓아도 일정하다.
                    self.assertAlmostEqual(float(row["오른손목~검 본 mm"]),
                                           float(samples[0]["오른손목~검 본 mm"]), delta=1)

    def test_sweep_rejects_crossed_arms_even_when_grip_is_fixed(self):
        left, right = ((.25, -.1), (.07, -.22)), ((-.18, -.12), (-.04, -.28))
        check_sweep_arms(left, right, "guard")
        with self.assertRaisesRegex(RuntimeError, "elbow inside torso"):
            check_sweep_arms(left, ((.02, -.13), right[1]), "elbow")
        with self.assertRaisesRegex(RuntimeError, "crossed or retracted"):
            check_sweep_arms((left[0], right[1]), (right[0], left[1]), "cross")
        with self.assertRaisesRegex(RuntimeError, "crossed or retracted"):
            check_sweep_arms(left, (right[0], (-.04, -.01)), "chest")

    def test_sweep_arm_clearance_in_blender_and_compressed_playback(self):
        path = CLIENT.parent / "docs/animation/knight-sweep/arms.csv"
        with path.open(encoding="utf-8-sig", newline="") as f:
            rows = [r for r in csv.DictReader(f) if r["비교 대상"] == "수정 후"]
        for stage in ("블렌더", "언리얼"):
            samples = [r for r in rows if r["단계"] == stage]
            self.assertEqual([int(r["시점"]) for r in samples], list(range(241)))
            for row in samples:
                with self.subTest(stage=stage, frame=row["블렌더 F"]):
                    self.assertGreater(float(row["팔 사이 최소 축 거리 mm"]), 100)
                    self.assertGreater(float(row["몸통과 팔 최소 축 거리 mm"]), 120)
                    self.assertGreater(float(row["왼팔꿈치 X mm"]), 100)
                    self.assertLess(float(row["오른팔꿈치 X mm"]), -100)
                    self.assertGreater(float(row["손목 좌우 간격 mm"]), 60)
                    for side in ("왼", "오른"):
                        self.assertGreater(float(row[side + "손목 앞 mm"]), 120)

    def test_sword_travel_covers_both_endpoints_and_every_adjacent_frame(self):
        folder = CLIENT.parent / "docs/animation/knight-sweep"
        with (folder / "travel.csv").open(encoding="utf-8-sig", newline="") as f:
            rows = list(csv.DictReader(f))
        with (folder / "blade.csv").open(encoding="utf-8-sig", newline="") as f:
            blade = list(csv.DictReader(f))
        self.assertEqual(len(rows), 33 * 4 * 2)
        for view in ("원본", "직전 필드", "블렌더", "필드"):
            poses = [[] for _ in range(33)]
            for point in ("자루", "검끝"):
                path = [r for r in rows if r["대상"] == view and r["표식"] == point]
                self.assertEqual([int(r["F"]) for r in path], list(range(33)))
                last = None
                for i, r in enumerate(path):
                    if view == "원본" and i >= 25:
                        self.assertFalse(r["상대 거리"] or r["상대 X"] or r["상대 Y"])
                        continue
                    pos = []
                    for axis_index, axis in enumerate("XY"):
                        screen = float(r["화면 " + axis])
                        if view != "직전 필드":
                            self.assertAlmostEqual(screen, float(blade[i][f"{view} {point} {axis} px"]), places=4)
                        pos.append(screen - float(r["허리 " + axis]))
                        self.assertAlmostEqual(pos[-1], float(r["상대 " + axis]), places=4)
                        if last:
                            self.assertAlmostEqual(pos[-1] - last[axis_index], float(r["상대 Δ" + axis]), places=4)
                    if last:
                        self.assertAlmostEqual(math.dist(pos, last), float(r["상대 거리"]), places=4)
                    last = pos
                    poses[i].extend(pos)
            if view != "직전 필드":
                with self.subTest(view=view):
                    check_opening_guard(poses[1:6])
                    # 허리를 기준으로 자루와 끝이 함께 뻗었다가 회수되는지 확인한다.
                    # 이동 방향만 검사하므로 실제 거리 차이는 검토표에서 별도로 본다.
                    for axis in (0, 2):
                        self.assertGreater(poses[13][axis], poses[12][axis])
                        self.assertLess(poses[14][axis], poses[13][axis])

    def test_guard_rejects_missing_frames_reversed_tip_and_stationary_grip(self):
        guard = [(-16, 0, 19, 62), (-15, -1, 17, 62), (-15, -1, 18, 62),
                 (-14, -2, 53, 66), (-51, -13, 17, 70)]
        check_opening_guard(guard)
        for bad in (guard[1:], [(-23, -2, 59, 66)] + guard[1:],
                    guard[:3] + [(-14, -2, -17, 66), guard[4]],
                    guard[:4] + [(-14, -2, 17, 70)], guard[:4] + [(-51, -13, 53, 66)]):
            with self.subTest(bad=bad), self.assertRaises(RuntimeError):
                check_opening_guard(bad)

    def test_knight_windup_shows_the_blade_instead_of_only_matching_its_direction(self):
        with (CLIENT.parent / "docs/animation/knight-sweep/windup.csv").open(encoding="utf-8-sig", newline="") as f:
            rows = list(csv.DictReader(f))
        self.assertEqual([float(row["F"]) for row in rows], [1 + i / 8 for i in range(73)])
        for row in rows:
            check_windup_visibility(int(row["수정 후 노출점"]) / 41, float(row["수정 후 날의 정면 비율"]), row["F"])
        for visible, facing in ((0, .8), (1, .12), (1, math.nan)):
            with self.subTest(visible=visible, facing=facing), self.assertRaisesRegex(RuntimeError, "concealed blade"):
                check_windup_visibility(visible, facing, "windup")

    def test_knight_gauntlet_rejects_a_displaced_thumb_even_when_the_grip_stays_fixed(self):
        check_gauntlet_stretch(.0158, "left")
        check_gauntlet_stretch(.023, "right")
        for extension in (.10057, .06513, math.nan):
            with self.subTest(extension=extension), self.assertRaisesRegex(RuntimeError, "stretched gauntlet"):
                check_gauntlet_stretch(extension, "left")

    def test_knight_basic_attack_stays_planted_and_cuts_at_waist_height(self):
        folder = CLIENT.parent / "docs/animation/knight-sweep"
        with (folder / "blade.csv").open(encoding="utf-8-sig", newline="") as file:
            frames = list(csv.DictReader(file))
        self.assertEqual([int(row["F"]) for row in frames], list(range(33)))
        # 검을 높이 들어 내리찍거나 타격 전에 방향이 바뀌면 실패해야 한다.
        cut = frames[12:15]
        self.assertAlmostEqual(float(cut[-1]["UE 초"]), 13 / 30)
        # F13에 화면 오른쪽으로 뻗은 뒤 F14에 허리 쪽으로 짧아지는지 세 화면에서 확인한다.
        for view in ("원본", "블렌더", "필드"):
            with self.subTest(view=view):
                reach = [float(row[f"{view} 검끝 X px"]) for row in cut]
                self.assertTrue(reach[0] < reach[2] < reach[1])
        self.assertTrue(all(750 < float(row["필드 검끝 Z mm"]) < 1200 for row in cut))
        # 필드 좌표를 블렌더의 축과 단위로 바꿔 내보내기 때와 같은 기준으로 검사한다.
        tips = [(float(row["필드 검끝 X mm"]) / 1000, -float(row["필드 검끝 Y mm"]) / 1000,
                 float(row["필드 검끝 Z mm"]) / 1000) for row in frames[1:32]]
        check_basic_sweep(tips, 1)
        # 첫 자세부터 첫 가로베기 끝까지 본다. 장갑 속 손 위치는 추정하지 않는다.
        for row in frames[1:20]:
            def side(view):
                return float(row[f"{view} 검끝 X px"]) - float(row[f"{view} 자루 X px"])

            for view in ("블렌더", "필드"):
                with self.subTest(frame=row["F"], view=view):
                    self.assertGreater(side(view) * side("원본"), 0)
        early = tips.copy()
        early[9] = tips[10]
        with self.assertRaisesRegex(RuntimeError, "wrong windup"):
            check_basic_sweep(early, 1)
        late = tips.copy()
        late[13] = (-.94, *tips[13][1:])
        with self.assertRaisesRegex(RuntimeError, "late sword recovery"):
            check_basic_sweep(late, 1)
        second = tips.copy()
        second[21] = (*tips[21][:2], .32)
        with self.assertRaisesRegex(RuntimeError, "second strike"):
            check_basic_sweep(second, 1)
        with (folder / "field-joints.csv").open(encoding="utf-8-sig", newline="") as file:
            joints = list(csv.DictReader(file))
        for name in ("foot_l", "foot_r", "ball_l", "ball_r"):
            points = [tuple(float(row[f"UE 필드 {axis} mm"]) for axis in "XYZ")
                      for row in joints if row["본"] == name]
            self.assertEqual(len(points), len(frames))
            self.assertLess(max(math.dist(p, points[1]) for p in points), 3)

    def test_one_visible_foot_cannot_establish_a_stance_width(self):
        source = {"F": "8", "화면 왼발목 X px": "85", "화면 왼발목 Y px": "121",
                  "화면 오른발목 X px": "", "화면 오른발목 Y px": ""}
        check_visible_pairs(source, {"발목 간격 px 후": ""})
        with self.assertRaisesRegex(ValueError, "source visibility"):
            check_visible_pairs(source, {"발목 간격 px 후": "0"})
        source["화면 오른발목 X px"] = "136"
        with self.assertRaisesRegex(ValueError, "incomplete landmark"):
            check_visible_pairs(source, {"발목 간격 px 후": ""})

    def test_relative_grip_twist(self):
        self.assertAlmostEqual(check_grip_turn([math.radians(x) for x in (171, 179, -175, 172)]), 14)
        # 끝에서 제자리로 돌아와도 중간에 한 손만 한 바퀴 돌면 실패해야 한다.
        with self.assertRaisesRegex(RuntimeError, "relative grip twist"):
            check_grip_turn([math.radians(x) for x in (135, 175, -145, -105, -65, -25, 15, 55, 95, 135)])

    def test_review_records(self):
        for name in ("knight-run", "knight-idle", "knight-attack", "knight-sweep"):
            with self.subTest(name=name):
                folder = CLIENT.parent / "docs/animation" / name
                rows = check(folder, 57, stride=name == "knight-run")
                with tempfile.TemporaryDirectory() as tmp:
                    path = Path(tmp) / "review-points.csv"
                    write_points(path, rows)
                    self.assertEqual(path.read_text(), (folder / path.name).read_text())
                if name == "knight-run":
                    self.assertIn(("전신", "오른무릎 굽힘 °", "최소", 45, 44, 46, 10.2794, 1), rows)
                    self.assertIn(("원본과 필드 차이", "양발 가로간격 px", "최대", 15, 14, 16, 9.3514, 1), rows)

    def test_plausible_angle_from_the_wrong_leg(self):
        # 빈칸 없이 반대편 무릎 값을 채워도 실제 좌표와 일치하지 않으면 실패해야 한다.
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            for file in (CLIENT.parent / "docs/animation/knight-idle").glob("*.csv"):
                shutil.copyfile(file, folder / file.name)
            path = folder / "body.csv"
            with path.open(encoding="utf-8-sig", newline="") as source:
                reader = csv.DictReader(source)
                rows = list(reader)
            rows[20]["왼무릎 굽힘 °"] = rows[20]["오른무릎 굽힘 °"]
            with path.open("w", encoding="utf-8-sig", newline="") as target:
                writer = csv.DictWriter(target, reader.fieldnames)
                writer.writeheader()
                writer.writerows(rows)
            with self.assertRaisesRegex(ValueError, "F20: inconsistent bend for calf_l"):
                check(folder, 57)

    def test_bad_records(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            for file in (CLIENT.parent / "docs/animation/knight-run").glob("*.csv"):
                shutil.copyfile(file, folder / file.name)
            for table, row, key, value, error in (
                ("coverage", 7, "오른팔", "", "missing observation"),
                ("coverage", 33, None, None, "missing"),
                ("field-joints", 55, None, None, "missing"),
                ("field-joints", 62, "UE 필드 X mm", "123", "inconsistent"),
                ("motion", 60, "블렌더 변위 mm", "0.75", "displacement"),
                ("subframes", 73, None, None, "missing"),
                ("subframes", 73, "구분", "키", "Inconsistent sample"),
                ("sampling", 17, None, None, "missing"),
                ("sampling", 17, "UE 원시→압축 최대차 mm", "6.62", "Playback deviation"),
                ("sampling", 20, "FBX", "보간", "Missing keys"),
                ("sampling", 33, "초", "0.14", "Invalid playback timestamp"),
                ("body", 40, "오른쪽 밑창 mm", "19", "different playback pose"),
                ("final-review", 8, "필드 캡처 번호", "119", "comparison frames"),
                ("body", 37, "오른팔꿈치 굽힘 °", "38.1", "stride angle"),
                ("extension", 40, "현재 필드 무릎 굽힘 °", "75.28", "stride angle"),
                ("extension", 41, "블렌더 전완과 손바닥 °", "17", "stride chain r"),
                ("extension", 90, "현재 필드 정강이와 발등 °", "66", "stride chain l"),
                ("extension", 91, "현재 필드 허벅지 후방 °", "20", "stride chain r"),
                ("feet", 30, "영상 초", "228.212443", "boot review timestamp"),
                ("body", 8, "상체 앞 기울기 °", "0", "forward lean"),
                ("body", 11, "상체 옆 기울기 °", "-1", "side lean"),
                ("body", 70, "골반 높이 cm", "94", "hip height"),
                ("body", 15, "검 본과 왼쪽 중지 뿌리 거리 mm", "82.78", "grip distance"),
                ("unobserved", 0, "미확인 사유", "", "unexplained missing"),
                ("field-vs-rom", 41, "양발 가로간격 px 차이", "0", "unexplained missing"),
                ("comparison", 15, "양발 가로간격 px 후", "", "unexplained missing"),
            ):
                with self.subTest(table=table, row=row, key=key):
                    path = folder / (table + ".csv")
                    with path.open(encoding="utf-8-sig", newline="") as source:
                        reader = csv.DictReader(source)
                        rows = list(reader)
                    if key is None:
                        del rows[row]
                    else:
                        rows[row][key] = value
                    with path.open("w", encoding="utf-8-sig", newline="") as target:
                        writer = csv.DictWriter(target, reader.fieldnames)
                        writer.writeheader()
                        writer.writerows(rows)
                    with self.assertRaisesRegex(ValueError, error):
                        check(folder, 57, stride=True)
                    shutil.copyfile(CLIENT.parent / "docs/animation/knight-run" / path.name, path)


if __name__ == "__main__":
    unittest.main()
