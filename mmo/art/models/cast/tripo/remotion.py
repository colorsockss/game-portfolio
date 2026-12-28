"""보관한 블렌더 파일을 열어 이동과 공격만 다시 굽고 FBX로 내보낸다. 메시와 텍스처는 그대로 둔다.

    blender -b --factory-startup --python-exit-code 1 -P remotion.py -- <출력 폴더> [--save] [--react] <이름 ..>

--save를 붙이면 새 동작을 블렌더 파일에도 저장한다. --react는 이동과 공격 대신 피격과 사망을 굽는다.
"""
from pathlib import Path
import sys

import bpy
import numpy as np

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
bpy.context.preferences.filepaths.save_version = 0
sys.path[:0] = [str(HERE)]
import giants
import monster_motion as motion

output, *roles = sys.argv[sys.argv.index("--") + 1:]
save, react = "--save" in roles, "--react" in roles
for role in (r for r in roles if not r.startswith("--")):
    source = HERE.parent/(role + ".blend")
    bpy.ops.wm.open_mainfile(filepath=str(source), load_ui=False)
    game = bpy.data.objects["Low_" + role]
    arm = game.find_armature()
    giant = {"Troll": "Cyclops", "StoneGiant": "Yeti"}.get(role)
    if giant and not react:
        raise ValueError(f"{role}: use build.py for its walk and attack")
    prefix, walk, attack, *_ = (giant, None, None) if giant else motion.CLIPS[role]
    if role in motion.trails.SETTINGS and not react:
        raise ValueError(f"{role}: use build.py, its weapon trail must be baked too")
    # 저장할 때 걸려 있던 동작의 자세를 지우고 대기 자세에서 시작한다.
    arm.animation_data_clear()
    for bone in arm.pose.bones:
        bone.matrix_basis.identity()
    if react and not giant:
        # 사람형은 뼈의 기본 자세가 팔을 벌린 자세다. 공격의 0프레임에 대기 자세가 남아 있다.
        data, action = arm.animation_data_create(), bpy.data.actions[attack]
        data.action, data.action_slot = action, action.slots[0]
        bpy.context.scene.frame_set(0)
        arm.animation_data_clear()
    bpy.context.view_layer.update()
    coords = motion.reaction.stand(game)
    height = coords[:, 2].max()
    if giant:
        bones = giants.anatomy(role == "StoneGiant")
        clips = [(motion.reaction.HITS[role], motion.reaction.HIT), (motion.reaction.DEATHS[role], motion.reaction.DEATH)]
        for clip, _ in clips:
            if clip in bpy.data.actions:
                bpy.data.actions.remove(bpy.data.actions[clip])
        weapon = next(o for o in bpy.data.objects if o.type == "MESH" and o != game and o.find_armature() == arm)
        actions = giants.animate(arm, None, bones, height, clips, motion.reaction.Giant(role, bones, game, weapon, height))
    else:
        actions = motion.build(role, arm, game, height, coords, react)
    folder = Path(output).resolve()/role
    folder.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    for clip, action in actions.items():
        data = arm.animation_data_create()
        data.action, data.action_slot = action, action.slots[0]
        bpy.context.scene.frame_start, bpy.context.scene.frame_end = map(int, action.frame_range)
        bpy.context.scene.frame_set(0)
        bpy.ops.export_scene.fbx(filepath=str(folder/f"{prefix}_Anim_{arm.name}_{clip}.fbx"), use_selection=True,
            object_types={"ARMATURE"}, apply_scale_options="FBX_SCALE_NONE", add_leaf_bones=False, bake_anim=True,
            bake_anim_use_all_bones=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
            bake_anim_simplify_factor=0., bake_anim_step=1.)
    arm.animation_data_clear()
    print("REMOTION", role, {k: tuple(a.frame_range) for k, a in actions.items()}, flush=True)
    if save:
        bpy.ops.wm.save_as_mainfile(filepath=str(source))
