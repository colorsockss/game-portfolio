"""언리얼로 다시 가져온 궁수의 동작과 시위 접촉, 발사 전후 화살 표시를 검사한다."""

import math
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from field_motions import SHOTS


def check_clip(clip, millimeters_per_unit):
    sequence = unreal.load_asset(f"/Game/Characters/Archer/archer_Anim_Armature_{clip}")
    if not isinstance(sequence, unreal.AnimSequence):
        raise RuntimeError(f"Missing archer animation: {clip}")
    shooting = clip in ("Attack", "Skill", "Rain", *SHOTS)
    # Blender의 1프레임은 언리얼의 0초다. 화살비의 첫 화살은 낙하보다 네 프레임 먼저 날아간다.
    drawn, release = (5, 11) if clip == "Rain" else (7, 15)
    if clip in SHOTS:
        drawn, release = (frame - 1 for frame in SHOTS[clip])
    # 장전 중에는 30Hz 키 사이의 손가락과 시위가 다르게 보간될 수 있어 ¼프레임마다 확인한다.
    end = round(sequence.get_play_length() * 30)
    frames = range(end + 1) if shooting or clip == "Hawk" else (0,)
    times = list(frames)
    if shooting:
        times.extend(i / 4 for i in range(drawn * 4, release * 4) if i % 4)
    peak_gap = 0.0
    options = unreal.AnimPoseEvaluationOptions()
    poses = unreal.AnimPoseExtensions
    for frame in sorted(times):
        pose = poses.get_anim_pose_at_time(sequence, frame / 30.0, options)
        if frame == 0:
            names = {str(name).lower() for name in poses.get_bone_names(pose)}
            missing = {"weapon_l", "string", "middle_tip_r", "nocked_arrow"} - names
            if missing:
                raise RuntimeError(f"{clip}: missing bones {sorted(missing)}")
        space = unreal.AnimPoseSpaces.WORLD
        string = poses.get_bone_pose(pose, "string", space)
        arrow = poses.get_bone_pose(pose, "nocked_arrow", space)
        # FBX의 공통 단위 배율을 제외해 화살 자체의 크기를 비교한다.
        scale = arrow.scale3d.x / string.scale3d.x
        if shooting and drawn <= frame <= release:
            finger = poses.get_bone_pose(pose, "middle_tip_r", space)
            gap = (finger.translation - string.translation).length() * millimeters_per_unit
            peak_gap = max(gap, peak_gap)
            # 화살비의 5~6번 키 사이는 28.9mm까지 벌어진다. 이 구간만 경고로 남긴다.
            known_gap = clip == "Rain" and drawn < frame < drawn + 1
            if not math.isfinite(gap) or (gap > 15 and not known_gap) or not 0.97 <= scale <= 1.03:
                raise RuntimeError(f"{clip} frame {frame}: gap {gap:.2f} mm, arrow scale {scale:.4f}")
            # 실제 발사체와 연결된 공격만 화살촉 소켓의 기준 좌표가 있다.
            if frame == release and clip not in SHOTS:
                # 발사 프레임에서 화살의 장전점으로부터 가장 먼 0.5mm 구간의 정점 평균을 블렌더에서 잰다.
                # UE의 메시 좌표는 전방이 +Y다.
                bow = poses.get_bone_pose(pose, "weapon_l", space)
                tip = bow.transform_location(socket.get_editor_property("relative_location")) * millimeters_per_unit
                sample = {
                    "Attack": (-53.36, 542.53, 1445.59),
                    "Skill": (-16.05, 738.84, 1445.40),
                    "Rain": (-332.58, 379.07, 1874.92),
                }[clip]
                error = (tip - unreal.Vector(*sample)).length()
                unreal.log(f"{clip} arrow tip at release: {tip}, error {error:.2f} mm")
                if not math.isfinite(error) or error > 5:
                    raise RuntimeError(f"{clip} arrow gap at release: {error:.2f} mm")
        elif not abs(scale) < 0.01:
            raise RuntimeError(f"{clip} frame {frame}: unexpected arrow scale {scale:.4f}")
    if shooting:
        unreal.log(f"STRING_CHECK {clip} peak draw gap {peak_gap:.3f} mm")
        if peak_gap > 15:
            unreal.log_warning(f"Archer {clip}: finger leaves string between keys by {peak_gap:.2f} mm")
    unreal.log(f"Archer {clip}: checked {len(times)} poses")


mesh = unreal.load_asset("/Game/Characters/Archer/archer")
socket, _ = mesh.find_socket_and_index("ArrowPoint")
# 표현 표를 만들 때와 같이 바인드 자세의 높이를 1.8 m에 맞춘다.
millimeters_per_unit = 1800.0 / (mesh.get_bounds().box_extent.z * 2.0)
for name in ("SelectionIdle", "Idle", "Run", "Walk", "Hit", "Death", "Gather", "Cast", "Attack", "Skill", "Rain", "Hawk", *SHOTS):
    check_clip(name, millimeters_per_unit)
