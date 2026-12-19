"""동행 동물과 소환수의 전용 골격·동작을 같은 단위로 만든다."""
import bpy
import numpy as np
from mathutils import Quaternion, Vector
import tabby
import horned
import wisp

catalog={"Cat":tabby,"Owl":horned,"Spirit":wisp}


def rig(name):
    scene=bpy.context.scene
    scene.render.fps=30
    scene.unit_settings.system="METRIC"
    scene.unit_settings.scale_length=.01
    arm=bpy.data.objects.new("Armature",bpy.data.armatures.new(name+"_Rig"))
    scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active=arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    for key,(parent,start,end) in catalog[name].bones.items():
        b=arm.data.edit_bones.new(key)
        b.head=start
        b.tail=end
        if parent:
            b.parent=arm.data.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    arm.data.display_type="STICK"
    return arm


def animate(name,game,arm,folder):
    spec=catalog[name]
    scene=bpy.context.scene
    data=arm.animation_data_create()
    axes={b.name:b.matrix_local.to_quaternion() for b in arm.data.bones}
    points={b.name:b.head_local.copy() for b in arm.data.bones}
    # 전환할 때 이전 클립의 위치가 남지 않게 어느 한 쪽이라도 움직인 관절은 공통으로 기록한다.
    translated={key for clip in spec.durations for key in spec.pose(clip,0)[1]}
    actions={}
    for clip,count in spec.durations.items():
        action=bpy.data.actions.new(name+"_"+clip)
        action.use_fake_user=True
        data.action=action
        actions[clip]=action
        previous={}
        frames=[]
        scene.frame_start,scene.frame_end=1,count+1
        for i in range(count+1):
            rotations,anchors=spec.pose(clip,i/count)
            current={}
            # 월드에서 설계한 발 착지점과 절대 회전을 각 관절의 휴식 축으로 옮긴다.
            for key,(parent,start,end) in spec.bones.items():
                q=rotations.setdefault(key,rotations[parent] if parent else Quaternion())
                parent_q=rotations[parent] if parent else Quaternion()
                basis=axes[key].inverted()@parent_q.inverted()
                local=basis@q@axes[key]
                if key in previous and local.dot(previous[key])<0:local.negate()
                previous[key]=local
                joint=arm.pose.bones[key]
                joint.rotation_quaternion=local
                joint.keyframe_insert("rotation_quaternion",frame=i+1,group=key)
                base=current[parent]+parent_q@(points[key]-points[parent]) if parent else points[key]
                current[key]=anchors.get(key,base)
                joint.location=basis@(current[key]-base)
                if key in translated or key in anchors:
                    joint.keyframe_insert("location",frame=i+1,group=key)
            scene.frame_set(i+1)
            mesh=game.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
            vertices=np.empty(len(mesh.vertices)*3,dtype=np.float32)
            mesh.vertices.foreach_get("co",vertices)
            frames.append(vertices.reshape(-1,3))
        motion=np.array(frames)
        seam=np.linalg.norm(motion[-1]-motion[0],axis=1).max()
        travel=np.linalg.norm(motion-motion[:1],axis=2).max()
        if not np.isfinite(motion).all() or travel < .2 or (clip!="Death" and seam>.02):
            raise ValueError(f"Invalid {name} {clip}, motion={travel} seam={seam}")
        print("MOTION",name,clip,count,round(float(seam),4),motion.min(axis=(0,1)),motion.max(axis=(0,1)),flush=True)
        scene.frame_set(1)
        bpy.ops.object.select_all(action="DESELECT")
        arm.select_set(True)
        path=folder/(name+"_Anim_Armature_"+clip+".fbx")
        tmp=path.with_suffix(".tmp.fbx")
        bpy.ops.export_scene.fbx(filepath=str(tmp),use_selection=True,object_types={"ARMATURE"},
            apply_scale_options="FBX_SCALE_NONE",add_leaf_bones=False,bake_anim=True,
            bake_anim_use_all_bones=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,
            bake_anim_simplify_factor=0.,bake_anim_step=1.)
        tmp.replace(path)
    data.action=actions["Idle"]
    scene.frame_end=spec.durations["Idle"]+1
    scene.frame_set(1)

