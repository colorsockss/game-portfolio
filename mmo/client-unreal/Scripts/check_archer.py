"""언리얼로 다시 가져온 궁수의 동작과 시위 접촉, 발사 전후 화살 표시를 검사한다."""

import math

import unreal


def check_clip(clip, millimeters_per_unit):
    sequence = unreal.load_asset(f"/Game/Characters/Archer/archer_Anim_Armature_{clip}")
    if not isinstance(sequence, unreal.AnimSequence):
        raise RuntimeError(f"Missing archer animation: {clip}")
    shooting = clip in ("Attack", "Skill")
    # Blender의 1프레임은 언리얼의 0초다. 발사 시점은 시작 0.5초 뒤다.
    frames = (0, *range(7, 16), 17, 29) if shooting else (0,)
    options = unreal.AnimPoseEvaluationOptions()
    poses = unreal.AnimPoseExtensions
    for frame in frames:
        pose = poses.get_anim_pose_at_time(sequence, frame / 30.0, options)
        if frame == 0:
            names = {str(name).lower() for name in poses.get_bone_names(pose)}
            missing = {"weapon_l", "string", "middle_r", "nocked_arrow"} - names
            if missing:
                raise RuntimeError(f"{clip}: missing bones {sorted(missing)}")
        space = unreal.AnimPoseSpaces.WORLD
        string = poses.get_bone_pose(pose, "string", space)
        arrow = poses.get_bone_pose(pose, "nocked_arrow", space)
        # FBX의 공통 단위 배율을 제외해 화살 자체의 크기를 비교한다.
        scale = arrow.scale3d.x / string.scale3d.x
        if shooting and 7 <= frame <= 15:
            finger = poses.get_bone_pose(pose, "middle_r", space)
            gap = (finger.translation - string.translation).length() * millimeters_per_unit
            if not math.isfinite(gap) or gap > 15 or not 0.97 <= scale <= 1.03:
                raise RuntimeError(f"{clip} frame {frame}: gap {gap:.2f} mm, arrow scale {scale:.4f}")
        elif not abs(scale) < 0.01:
            raise RuntimeError(f"{clip} frame {frame}: unexpected arrow scale {scale:.4f}")
    unreal.log(f"Archer {clip}: checked {len(frames)} poses")


mesh = unreal.load_asset("/Game/Characters/Archer/archer")
# 표현 표를 만들 때와 같이 바인드 자세의 높이를 1.8 m에 맞춘다.
millimeters_per_unit = 1800.0 / (mesh.get_bounds().box_extent.z * 2.0)
for name in ("SelectionIdle", "Idle", "Run", "Walk", "Hit", "Death", "Gather", "Cast", "Attack", "Skill"):
    check_clip(name, millimeters_per_unit)
