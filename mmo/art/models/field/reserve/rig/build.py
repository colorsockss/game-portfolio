"""지역 몬스터의 스킨, 30 fps 클립, 블렌더 검수 장면 및 언리얼 FBX를 만든다."""
import json
import math
from pathlib import Path
import sys

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE))
from anatomy import BEASTS, PEOPLE, SHELLS, SIDES, YAW, skeleton
from motion import posture
from weapons import WEAPONS, assemble, close_hand, bake_trail

CAST = json.loads((HERE/"cast.json").read_text())
BAKED = {m["key"] for m in json.loads((HERE.parent/"models.json").read_text())["models"] if m.get("rebake")}
FPS = 30


def skin(mesh, points, bones, key):
    # UV 경계의 짝 정점은 같은 가중치를 공유한다. 골격까지의 거리로 시작해 표면을 따라 완화한다.
    p, indices = np.unique(points, axis=0, return_inverse=True)
    indices = indices.ravel()
    edges = indices[np.array([e.vertices[:] for e in mesh.edges])]
    src,dst = np.concatenate((edges,edges[:,::-1])).T
    degree = np.bincount(src, minlength=len(p)).clip(1)
    labels = list(bones)
    distances = np.full((len(p),len(labels)), 1.e6)
    x,y,z = p.T
    for j,(name,(_,a,b,radius)) in enumerate(bones.items()):
        if not radius:
            continue
        v = np.array(b-a)
        proj = np.clip(((p-np.array(a)) @ v) / (v@v),.06,.94)
        d = np.linalg.norm(p-np.array(a)-proj[:,None]*v,axis=1)/radius
        if name.endswith(("_L","_R")):
            side = 1 if name.endswith("_L") else -1
            d += np.clip(-x*side,0,10)*1.6
        if key in PEOPLE:
            if name.startswith(("Arm","Forearm","Hand")):
                d += np.maximum(0,abs(a.x)*.71-abs(x))*2.8
            if name.startswith(("UpperLeg","LowerLeg","Foot")):
                d += np.maximum(0,z-PEOPLE[key][0][2]-3)*2
            if name=="Head":
                d -= np.clip((z-a.z)*.42,0,3.)
            if key=="PetalWidow" and "Leg" in name:
                d += np.minimum(np.maximum(0,z-15),12)*.30
        elif key in BEASTS:
            if name=="Head" and key=="BriarStag":
                d -= np.maximum(z-65,0)
            if name.startswith(("Upper","Lower","Foot")):
                d += np.maximum(0,z-a.z-2)*1.2
            if name in ("Tail","Tip"):
                d += np.maximum(0,BEASTS[key][4][0]-y)*2
        elif name.startswith(("Upper","Lower","Foot")):
            d += np.maximum(0,z-29)*2
        elif name.startswith(("Wing","Pincer","Grip","Jaw")):
            d += np.maximum(0,37-z)*2
        distances[:,j]=d
    distances -= distances.min(1)[:,None]
    w = np.exp(-distances / (1.04 if key in PEOPLE else .76))
    w /= w.sum(1)[:,None]
    for _ in range(5):
        blended = np.column_stack([np.bincount(src,weights=col[dst],minlength=len(p))/degree for col in w.T])
        w = .47*w+.53*blended
    order = np.argsort(-w,axis=1)[:,:4]
    weights = np.take_along_axis(w,order,axis=1)
    weights[weights<.024]=0
    weights /= weights.sum(1)[:,None]
    result = np.zeros_like(w)
    np.put_along_axis(result, order, weights, axis=1)
    assert np.isfinite(result).all() and np.max(abs(result.sum(1)-1))<1e-6
    return result[indices]


def surface(mesh, points, source, rotation, center, units):
    # 경량화로 사라진 눈썹·갑옷·뿔의 볼륨을 원본 삼각형에 수직 투영한다.
    from mathutils.bvhtree import BVHTree
    bpy.ops.import_scene.gltf(filepath=str(source))
    obj, = [o for o in bpy.context.selected_objects if o.type=='MESH' and o.data!=mesh]
    obj.data.transform(rotation @ obj.matrix_world)
    high=np.array([v.co[:] for v in obj.data.vertices])
    high=(high-center)*units
    surface=BVHTree.FromPolygons(high.tolist(),[tuple(f.vertices) for f in obj.data.polygons],all_triangles=True)
    bpy.data.objects.remove(obj,do_unlink=True)
    bpy.ops.object.select_all(action='DESELECT')
    # 동일 위치의 UV 분할점은 같은 위치와 법선을 공유한다. 바로 옆 반대편 면을 잡지 않는다.
    raw,index=np.unique(points,return_inverse=True,axis=0)
    index=index.ravel()
    faces=index[np.array([f.vertices[:] for f in mesh.polygons])]
    a,b,c=faces.T
    def area(p):
        return np.cross(p[b]-p[a],p[c]-p[a])
    def unit(v):
        return v/np.maximum(1.e-10,np.linalg.norm(v,axis=1,keepdims=True))
    ref=area(raw)
    avg=np.zeros_like(raw)
    for ids in (a,b,c):
        np.add.at(avg,ids,ref)
    avg=unit(avg)
    nearest=[surface.find_nearest(pt) for pt in raw]
    axis=np.array([v[1][:] for v in nearest])
    same=np.clip(((axis*avg).sum(1)-.6)*3,0,1)[:,None]
    delta=np.array([v[0][:] for v in nearest])-raw
    shift=delta*same*.68
    shift[(np.linalg.norm(delta,axis=1)>.59)|(raw[:,2]<.5)|(raw[:,2]>raw[:,2].max()-.28)] = 0
    for _ in range(8):
        bad=(area(raw+shift)*ref).sum(1)<.70*(ref*ref).sum(1)
        if not bad.any():
            break
        shift[faces[bad]]=0
    assert not bad.any()
    points[:]=(raw+shift)[index]
    # 매끄러운 부분은 원래 윤곽을 따르고 금속 모서리에는 원본 면의 방향을 일부 복원한다.
    return unit(avg+(axis-avg)*same*.42)[index]


def rigged(key, spec, directory):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.render.fps=FPS
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    bpy.ops.import_scene.gltf(filepath=str(directory/"optimized"/(key+".glb")))
    mesh,=[o for o in scene.objects if o.type=='MESH']
    data=mesh.data
    rotation=Matrix.Rotation(math.radians(-90+YAW.get(key,0)),4,'Z')
    if key == "ReefCrusher":
        # 집게가 위로 들린 원본의 발끝들이 이루는 지지면을 수평으로 맞춘다.
        rotation = Matrix.Rotation(math.radians(32),4,'X') @ rotation
    data.transform(rotation @ mesh.matrix_world)
    mesh.parent=None
    mesh.matrix_world=Matrix.Identity(4)
    coords=np.array([v.co[:] for v in data.vertices])
    center=(coords.max(0)+coords.min(0))*.5
    center[2]=coords[:,2].min()
    units=100/np.ptp(coords,axis=0).max()
    points=(coords-center)*units
    if key == "ReefCrusher":
        # 발목 위까지 부드럽게 분산해 여섯 발톱이 바닥에 닿게 한다.
        tips = np.array([(-47,-16),(-40,9),(-19,30),(32,-34),(46,-8),(29,31)])
        region = np.linalg.norm(points[:,None,:2]-tips[None,:,:],axis=2).argmin(1)
        for i in range(6):
            mask = (region==i) & (points[:,2]<22)
            z = points[mask,2]
            points[mask,2] -= z.min()*np.clip((22-z)/(22-z.min()),0,1)**2
    scale=100*spec["height"]/points[:,2].max()
    if key in BAKED:
        # 새 UV에 구운 접선 노멀을 유지하도록 베이크 당시의 표면과 정점 법선을 그대로 둔다.
        normals = np.array([v.normal[:] for v in data.vertices])
    else:
        normals=surface(data,points,directory/"standard"/(key+".glb"),rotation,center,units)
    data.vertices.foreach_set("co",np.asarray(points*scale,"f").ravel())
    data.normals_split_custom_set_from_vertices(normals.tolist())
    data.update()
    mesh.name=data.name=key
    bones,legs=skeleton(key)
    weights=skin(data,points,bones,key)
    if key in WEAPONS:
        close_hand(key,points,weights,bones)
        data.vertices.foreach_set("co",np.asarray(points*scale,'f').ravel())
        # 새로 감은 손가락은 변형한 표면의 법선을 사용한다.
        hand=weights[:,list(bones).index("Hand_R")]>.05
        normals[hand]=0
        data.normals_split_custom_set_from_vertices(normals.tolist())
        data.update()
    arm=bpy.data.objects.new("Armature",bpy.data.armatures.new(key+"_Rig"))
    scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active=arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for name,(parent,head,tail,_) in bones.items():
        bone=arm.data.edit_bones.new(name)
        bone.head=head*scale
        bone.tail=tail*scale
        if parent:
            bone.parent=arm.data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    arm.data.display_type='STICK'
    for name,col in zip(bones,weights.T):
        group=mesh.vertex_groups.new(name=name)
        for idx in np.flatnonzero(col):
            group.add([int(idx)],float(col[idx]),'REPLACE')
    mod=mesh.modifiers.new("Skin","ARMATURE")
    mod.object=arm
    mesh.parent=arm
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    mesh.select_set(True)
    return arm,mesh,bones,legs,points,weights,scale


def verify_trot(key, spec, legs, bones, points, weights, frames):
    # 반복 끝의 중복 표본을 제외하고, 연속한 접지 프레임에서 발바닥이 밀린 거리를 cm로 잰다.
    count = len(frames)-1
    step = spec["speed"]*100/FPS
    soles = {}
    for _, _, foot, _, delay in legs:
        mask = weights[:, list(bones).index(foot)] > .2
        low = points[mask, 2].min()
        sole = frames[:, mask & (points[:, 2] < low+1.5)]
        contact = (np.arange(count)/count+delay)%1 < spec["stance"]
        supported = contact & np.roll(contact, -1)
        shift = np.diff(sole[:, :, :2].mean(axis=1), axis=0) - [0, step]
        drift = np.linalg.norm(shift[supported], axis=1)
        if not len(drift) or drift.max() > 1 or sole[:-1, :, 2].min(axis=1)[contact].max() > 4:
            raise ValueError(f"Invalid trot contact: {key} {foot} {drift}")
        soles[foot] = sole[:, :, 1]
    if key in SHELLS:
        # 발톱 경로가 옆에서 겹쳐도 바깥 다리가 안쪽을 돌아갈 수 있어 세 축의 실제 거리를 잰다.
        for _, side in SIDES:
            previous = None
            for i in range(3):
                indices = [list(bones).index(part+str(i)+side) for part in ("Lower", "Foot")]
                limb = frames[:, weights[:, indices].sum(axis=1) > .66]
                if previous is not None:
                    for a, b in zip(previous, limb):
                        if np.min(np.sum((a[:, None] - b[None, :])**2, axis=2)) < 2.**2:
                            raise ValueError(f"Adjacent legs too close: {key} {i} {side}")
                previous = limb
        return
    for _, side in SIDES:
        gap = soles["FootHind"+side].min(axis=1) - soles["FootFront"+side].max(axis=1)
        if gap.min() <= 0:
            raise ValueError(f"Overlapping soles: {key} {side} {gap.min()}")


def skin(bones,weights,points,root,delta,poses):
    """자세를 입힌 정점, 뼈의 시작점, 뼈의 회전."""
    moved=np.zeros_like(points)
    heads={"Root":Vector((0,0,0))}
    rotations={"Root":Quaternion()}
    for j,(name,(parent,head,tail,_)) in enumerate(bones.items()):
        if parent is None:
            continue
        q=rotations[name]=poses.get(name,rotations[parent])
        h=heads[name]=head+delta if name==root else heads[parent]+rotations[parent]@(head-bones[parent][1])
        mask=weights[:,j]>0
        moved[mask]+=weights[mask,j,None]*((points[mask]-np.array(head))@np.array(q.to_matrix()).T+np.array(h))
    return moved,heads,rotations


def animate(key,spec,arm,mesh,bones,legs,points,weights,scale,out):
    scene=bpy.context.scene
    rests={b.name:b.matrix_local.to_quaternion() for b in arm.data.bones}
    host=arm.animation_data_create()
    actions={}
    ranges={}
    durations={"Idle":72+spec["id"]%4*6, "Walk":spec["frames"], "Attack":25, "Hit":13, "Death":35}
    tips = {}
    if key in SHELLS:
        # 기본 자세에서 발톱의 최저점은 여섯 다리가 서로 다르다.
        for _, _, foot, _, _ in legs:
            tips[foot] = points[weights[:,list(bones).index(foot)] > .2, 2].min()
    # 바닥에 따로 얹는 부위: 몸통, 두 다리의 무릎 아래, 두 팔의 팔꿈치 아래.
    parts={"Torso":("Pelvis","Spine","Head","Clavicle_L","Clavicle_R")}
    if key in PEOPLE:
        parts.update({leg[0]:leg[1:3] for leg in legs})
        parts.update({"Arm"+side:("Forearm"+side,"Hand"+side) for _,side in SIDES})
    parts={part:weights[:,[n for n,name in enumerate(bones) if name in names]].sum(1)>.5 for part,names in parts.items()}
    weapon=np.array([v.co[:] for v in mesh.data.vertices[len(points):]])/scale
    tilt=0.

    def pose(clip,frame,count):
        ground={}
        def at():
            return posture(key,bones,legs,clip,frame,count,spec["speed"]*100,scale,spec.get("stance"),tips,ground,tilt)
        if clip=="Death" and key in PEOPLE:
            # 몸통을 먼저 얹고 팔다리를 그 자세에 맞춘다. 팔다리는 올린 만큼 각도가 바뀌므로 몇 번 되풀이한다.
            for names in (("Torso",),)+(tuple(parts),)*6:
                moved,heads,rotations=skin(bones,weights,points,*at())
                for part in names:
                    low=moved[parts[part],2].min()
                    if part=="Arm_R" and len(weapon):
                        low=min(low,heads["Hand_R"].z-below(rotations))
                    ground[part]=max(0.,ground.get(part,0.)-low)
        return at()

    def below(rotations):
        # 손목에서 손에 든 무기의 가장 낮은 점까지의 깊이.
        return -((weapon-np.array(bones["Hand_R"][1]))@np.array(rotations["Hand_R"].to_matrix()).T)[:,2].min()

    if len(weapon) and key in PEOPLE:
        # 자루의 양쪽 끝이 함께 바닥에 닿아 손이 가장 낮아지는 기울기를 찾는다.
        depth={}
        for tilt in np.radians(np.arange(-30,30.5,.5)):
            depth[tilt]=below(skin(bones,weights,points,*posture(key,bones,legs,"Death",durations["Death"],durations["Death"],0.,scale,tilt=tilt))[2])
        tilt=min(depth,key=depth.get)
    for clip,count in durations.items():
        action=bpy.data.actions.new(key+"_"+clip)
        action.use_fake_user=True
        actions[clip]=action
        host.action=action
        prev={}
        frames=[]
        scene.frame_start,scene.frame_end=1,count+1
        for frame in range(count+1):
            root,delta,poses=pose(clip,frame,count)
            transformed,_,rotations=skin(bones,weights,points,root,delta,poses)
            for name,(parent,_,_,_) in bones.items():
                if parent is None:
                    continue
                # 부모의 회전 변화량을 제외하고 바인드 축 기준으로 변환한다.
                local=rests[name].inverted() @ rotations[parent].inverted() @ rotations[name] @ rests[name]
                if name in prev and local.dot(prev[name])<0:
                    local.negate()
                prev[name]=local
                pb=arm.pose.bones[name]
                pb.rotation_quaternion=local
                pb.keyframe_insert("rotation_quaternion",frame=1+frame,group=name)
            # 발 또는 쓰러질 때 먼저 닿는 갑주를 바닥에 맞춘다.
            correction=-transformed[:,2].min()
            delta.z+=correction
            transformed[:,2]+=correction
            pb=arm.pose.bones[root]
            pb.location=rests[root].inverted()@(delta*scale)
            pb.keyframe_insert("location",frame=frame+1,group=root)
            frames.append(transformed*scale)
        frames=np.array(frames)
        if clip=="Walk" and "stance" in spec:
            verify_trot(key,spec,legs,bones,points,weights,frames)
        movement=np.linalg.norm(frames-frames[:1],axis=2)
        seam=movement[-1].max()
        if not np.isfinite(frames).all() or (clip!="Death" and seam>.02) or movement.max()<.3:
            raise ValueError(f"Motion QA failed {key} {clip} {movement.max()} {seam}")
        ranges[clip]=[count,round(float(movement.max()),2),round(float(seam),4)]
        scene.frame_set(1)
        bpy.ops.object.select_all(action='DESELECT')
        arm.select_set(True)
        f=out/(key+"_Anim_Armature_"+clip+".fbx")
        tmp=f.with_suffix(".tmp.fbx")
        bpy.ops.export_scene.fbx(filepath=str(tmp),use_selection=True,object_types={"ARMATURE"},
            apply_scale_options='FBX_SCALE_NONE',add_leaf_bones=False,bake_anim=True,
            bake_anim_use_all_bones=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,
            bake_anim_simplify_factor=0.,bake_anim_step=1.)
        tmp.replace(f)
    host.action=actions["Idle"]
    scene.frame_end=durations["Idle"]+1
    scene.frame_set(1)
    return actions,ranges


def inspect(key,mesh,arm,actions,spec,shots):
    # 같은 카메라와 배율로 주요 프레임의 실제 스킨 결과를 나란히 확인한다.
    scene=bpy.context.scene
    span=spec["height"]*100
    deps=bpy.context.evaluated_depsgraph_get()
    poses=[("Idle",1),("Walk",1),("Walk",1+spec['frames']//2),("Attack",6),("Attack",10),("Hit",5),("Death",34)]
    row=[]
    for clip,frame in poses:
        arm.animation_data.action=actions[clip]
        scene.frame_set(frame)
        deps.update()
        evaluated=mesh.evaluated_get(deps)
        data=bpy.data.meshes.new_from_object(evaluated,depsgraph=deps)
        pts=np.array([v.co[:] for v in data.vertices])
        if abs(pts[:,2].min())>.2 or not np.isfinite(pts).all():
            raise ValueError(f"Invalid evaluated ground contact {key} {clip}: {pts[:,2].min()}")
        ob=bpy.data.objects.new(clip,data)
        scene.collection.objects.link(ob)
        ob.rotation_euler.z=math.radians(-30 if key in PEOPLE else -48)
        row.append(ob)
    mesh.hide_render=True
    spacing=max(span*1.21,max(max(o.dimensions) for o in row)*1.15)
    if key in WEAPONS:
        spacing=max(span*1.24,max(o.dimensions.x for o in row)*1.1)
    if key not in PEOPLE and key not in BEASTS:
        spacing*=1.25
    for j,o in enumerate(row):
        o.location.x=(j-3)*spacing
    bpy.ops.mesh.primitive_plane_add(size=spacing*100)
    floor=bpy.context.object
    mat=bpy.data.materials.new("Slate")
    mat.use_nodes=True
    mat.node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value=(.036,.057,.088,1)
    floor.data.materials.append(mat)
    scene.world=bpy.data.worlds.new("Studio")
    scene.world.use_nodes=True
    sky=scene.world.node_tree.nodes.get("Background")
    sky.inputs[0].default_value=(.46,.54,.68,1)
    sky.inputs[1].default_value=1.0
    scene.view_settings.exposure=.45
    for angle,power,color in [((1.05,-.55,.26),4.2,(1,.85,.7)),((-.83,.41,.22),2.2,(.65,.8,1))]:
        bpy.ops.object.light_add(type='SUN', rotation=angle)
        light=bpy.context.object.data
        light.energy=power
        light.color=color
        light.angle=.24
    bpy.ops.object.camera_add(location=(0,-5*spacing,span*.49+1.24*spacing))
    scene.camera=cam=bpy.context.object
    cam.rotation_euler=(Vector((0,0,span*.49))-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.type='ORTHO'
    cam.data.ortho_scale=7.1*spacing
    if key in WEAPONS:
        # 들어 올린 창끝부터 발밑 그림자까지 포함한다.
        cam.location.z+=span*.32
    cam.data.clip_end=100*spacing
    scene.render.engine='CYCLES'
    scene.cycles.samples=4
    scene.cycles.max_bounces=2
    scene.cycles.use_denoising=True
    scene.render.resolution_x,scene.render.resolution_y,scene.render.resolution_percentage=2240,342,100
    if key in WEAPONS:
        scene.render.resolution_x=2800
        scene.render.resolution_y=706
    scene.render.filepath=str(shots/(key+".png"))
    bpy.ops.render.render(write_still=True)


def build(key,source,out):
    folder=out/"fbx"/key
    folder.mkdir(exist_ok=True,parents=True)
    spec=CAST[key]
    arm,mesh,bones,legs,pts,w,scale=rigged(key,spec,source)
    first=len(pts)
    if key in WEAPONS:
        assemble(key,arm,mesh,folder,scale)
    tmp=folder/(key+".tmp.fbx")
    bpy.ops.export_scene.fbx(filepath=str(tmp),use_selection=True,object_types={"ARMATURE","MESH"},
        apply_scale_options='FBX_SCALE_NONE',add_leaf_bones=False,bake_anim=False,mesh_smooth_type='FACE',
        use_tspace=True,path_mode="STRIP")
    tmp.replace(folder/(key+".fbx"))
    actions,ranges=animate(key,spec,arm,mesh,bones,legs,pts,w,scale,folder)
    if key in WEAPONS:
        bake_trail(key,mesh,arm,actions["Attack"],folder,first,scale)
    bpy.context.scene.render.fps=FPS
    bpy.context.preferences.filepaths.save_version=0
    for img in bpy.data.images:
        if img.source=='FILE' and img.users and not img.packed_file:
            img.pack()
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.region_3d.view_distance=spec["height"]*192
            space.region_3d.view_location.z=spec["height"]*47
            space.region_3d.view_rotation=Quaternion((1,0,0),math.radians(78))
            space.region_3d.view_perspective='ORTHO'
            space.overlay.show_overlays=False
            space.shading.type='MATERIAL'
    bpy.ops.wm.save_as_mainfile(filepath=str(out/"blend"/(key+".blend")),compress=True)
    inspect(key,mesh,arm,actions,spec,out/"review")
    info=dict(key=key,bones=len(bones),vertices=len(mesh.data.vertices),clips=ranges)
    (out/"review"/(key+".json")).write_text(json.dumps(info,indent=2)+"\n")
    print("VERIFIED",key,len(bones),ranges,flush=True)


if __name__=="__main__":
    source,output,*names=sys.argv[sys.argv.index("--")+1:]
    out=Path(output).resolve()
    for part in ("blend","review"):
        (out/part).mkdir(parents=True,exist_ok=True)
    for name in names or CAST:
        build(name,Path(source).resolve(),out)
