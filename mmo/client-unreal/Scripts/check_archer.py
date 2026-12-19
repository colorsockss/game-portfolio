"""언리얼로 다시 가져온 궁수의 동작과 시위 접촉, 발사 전후 화살 표시를 검사한다."""

import math

import unreal


def check_clip(clip, millimeters_per_unit):
    sequence = unreal.load_asset(f"/Game/Characters/Archer/archer_Anim_Armature_{clip}")
    if not isinstance(sequence, unreal.AnimSequence):
        raise RuntimeError(f"Missing archer animation: {clip}")
    shooting = clip in ("Attack", "Skill", "Rain")
    # Blender의 1프레임은 언리얼의 0초다. 화살비의 첫 화살은 낙하보다 네 프레임 먼저 날아간다.
    drawn, release = (5, 11) if clip == "Rain" else (7, 15)
    frames = (0, *range(drawn, release + 1), release + 2, 29) if shooting else (0,)
    if clip == "Hawk":
        # 매의 눈은 활을 들어도 화살을 꺼내지 않는다.
        frames = range(round(sequence.get_play_length() * 30) + 1)
    options = unreal.AnimPoseEvaluationOptions()
    poses = unreal.AnimPoseExtensions
    for frame in frames:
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
            if not math.isfinite(gap) or gap > 15 or not 0.97 <= scale <= 1.03:
                raise RuntimeError(f"{clip} frame {frame}: gap {gap:.2f} mm, arrow scale {scale:.4f}")
            if frame == release:
                # Blender에서 잰 화살촉 중심과 발사 소켓의 거리다. UE의 메시 좌표는 전방이 +Y다.
                bow = poses.get_bone_pose(pose, "weapon_l", space)
                tip = bow.transform_location(socket.get_editor_property("relative_location")) * millimeters_per_unit
                sample = {
                    "Attack": (-46.82, 777.37, 1504.97),
                    "Skill": (-0.41, 715.13, 1571.78),
                    "Rain": (8.04, 450.93, 1968.97),
                }[clip]
                error = (tip - unreal.Vector(*sample)).length()
                unreal.log(f"{clip} arrow tip at release: {tip}, error {error:.2f} mm")
                if not math.isfinite(error) or error > 5:
                    raise RuntimeError(f"{clip} arrow gap at release: {error:.2f} mm")
        elif not abs(scale) < 0.01:
            raise RuntimeError(f"{clip} frame {frame}: unexpected arrow scale {scale:.4f}")
    unreal.log(f"Archer {clip}: checked {len(frames)} poses")


mesh = unreal.load_asset("/Game/Characters/Archer/archer")
socket, _ = mesh.find_socket_and_index("ArrowPoint")
# 표현 표를 만들 때와 같이 바인드 자세의 높이를 1.8 m에 맞춘다.
millimeters_per_unit = 1800.0 / (mesh.get_bounds().box_extent.z * 2.0)
for name in ("SelectionIdle", "Idle", "Run", "Walk", "Hit", "Death", "Gather", "Cast", "Attack", "Skill", "Rain", "Hawk"):
    check_clip(name, millimeters_per_unit)
