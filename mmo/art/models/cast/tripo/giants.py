"""트롤과 바위 거인용 골격 및 제자리 동작. 위치 단위는 원본 키의 배수다."""
import math
from pathlib import Path
import bpy
import numpy as np
from mathutils import Matrix, Vector

SIDES = ((1, '_L'), (-1, '_R'))
FPS = 30


def smooth(x):
    x = max(0., min(1., x))
    return x*x*(3.-2.*x)


def anatomy(rock):
    # 원본 팩의 뼈는 그대로 두고 새 사슬을 Body 아래에 붙인다.
    bones = {}
    def add(key, parent, head, tail):
        bones[key] = parent, Vector(head), Vector(tail)
    hip = (0, .025, .468) if rock else (0, .125, .454)
    waist = (0, hip[1], .566)
    neck = (0, -.08, .842) if rock else (0, -.093, .817)
    add('Pelvis', 'Body', hip, waist)
    add('Spine', 'Pelvis', waist, neck)
    add('Skull', 'Spine', neck, (0, -.16, .98))
    for sign, side in SIDES:
        def point(x,y,z):
            return sign*x,y,z
        shoulder = point(.27,.015,.791) if rock else point(.196,.034,.776)
        elbow = point(.367,.007,.562) if rock else point(.302,.06,.553)
        wrist = point(.414,-.109,.369) if rock else point(.326,-.054,.365)
        hand = point(.414,-.19,.189) if rock else point(.317,-.105,.155)
        thigh = point(.139 if rock else .134, hip[1], hip[2])
        knee = point(.165,-.074,.272) if rock else point(.163,-.004,.259)
        ankle = point(.181,.045,.105) if rock else point(.18,.143,.091)
        add('Clavicle'+side,'Spine', (0,hip[1],.756),shoulder)
        add('UpperArm'+side,'Clavicle'+side,shoulder,elbow)
        add('Forearm'+side,'UpperArm'+side,elbow,wrist)
        add('Hand'+side,'Forearm'+side,wrist,hand)
        add('Thigh'+side,'Pelvis',thigh,knee)
        add('Shin'+side,'Thigh'+side,knee,ankle)
        add('Foot'+side,'Shin'+side,ankle,point(.18,ankle[1]-.19,.046))
    return bones


def weights(mesh, height, rock):
    coords=np.array([v.co[:] for v in mesh.vertices])/height
    edges=np.array([e.vertices[:] for e in mesh.edges])
    # 손과 무릎이 앞에서 겹친다. 겨드랑이 아래쪽의 실제 연결 성분으로 팔을 나눈다.
    cutoff=.667 if rock else .605
    links={i:[] for i,p in enumerate(coords) if p[2]<cutoff}
    for i,j in edges:
        if i in links and j in links:
            links[i].append(j)
            links[j].append(i)
    arms=set()
    while links:
        todo=[next(iter(links))]
        part=set()
        while todo:
            i=todo.pop()
            if i in links:
                part.add(i)
                todo.extend(links.pop(i))
        points=coords[list(part)]
        if abs(points[:,0].mean())>.245 and points[:,2].min()>.07:
            arms.update(part)
    assert len(arms)>650
    keys=list(anatomy(rock))
    data=np.zeros((len(coords),len(keys)))
    for i,(x,y,z) in enumerate(coords):
        side='_L' if x>0 else '_R'
        x=abs(x)
        def put(key,w):
            data[i,keys.index(key)]+=w
        arm=float(i in arms) if z<cutoff else smooth((x-(.17 if rock else .123))/(.116 if rock else .094))
        if arm:
            cuff=smooth((z-.325)/.091)
            elbow=smooth((z-.502)/.119)
            shoulder=smooth((z-.68)/.149)
            put('Hand'+side,arm*(1-cuff))
            put('Forearm'+side,arm*cuff*(1-elbow))
            put('UpperArm'+side,arm*(elbow-.59*shoulder))
            put('Clavicle'+side,arm*.59*shoulder)
        spine=smooth((z-.466)/.196)
        skull=smooth((z-.792)/.098)*(1-smooth((x-.07)/.075))
        if not rock:
            skull=smooth((z-.656)/.124)*(1-smooth((x-.105)/.062))*(1-smooth((y+.13)/.135))
        put('Skull',(1-arm)*spine*skull)
        put('Spine',(1-arm)*spine*(1-skull))
        leg=(1-spine)*(1-arm)
        leg*=1-smooth((z-.337)/.126)
        if not rock:
            # 천 자락은 양 무릎 사이에서 골반을 따라 움직인다.
            leg*=smooth((x-.05)/.073) if z>.135 else 1.
            if y>.26: leg*=.08
        put('Pelvis',(1-arm)*(1-spine)-leg)
        ankle=smooth((z-(.08 if rock else .063))/.083)
        knee=smooth((z-.201)/.124)
        put('Foot'+side,leg*(1-ankle))
        put('Shin'+side,leg*(ankle-knee))
        put('Thigh'+side,leg*knee)
    a,b=np.concatenate((edges,edges[:,::-1])).T
    degree=np.maximum(1,np.bincount(a,minlength=len(coords)))[:,None]
    for _ in range(3):
        adjacent=np.zeros_like(data)
        np.add.at(adjacent,a,data[b])
        data=.64*data+.36*adjacent/degree
    for i,row in enumerate(data):
        if coords[i,2]<.052:
            row[:]=0.
            row[keys.index('Foot_L' if coords[i,0]>0 else 'Foot_R')]=1.
        best=[j for j in np.argsort(-row)[:4] if row[j]>.003]
        total=sum(row[j] for j in best)
        yield {keys[j]:float(row[j]/total) for j in best}


def translate(v):
    return Matrix.Translation(v)


def pivot(point, rotation):
    return translate(point) @ rotation @ translate(-point)


def rotate(x=0.,y=0.,z=0.):
    return Matrix.Rotation(z,4,'Z') @ Matrix.Rotation(y,4,'Y') @ Matrix.Rotation(x,4,'X')


def pose(bones, rock, clip, t, duration):
    # 매 프레임의 기준 자세에서 계산해 루트 이동이나 누적 회전이 생기지 않게 한다.
    hip=bones['Pelvis'][1]
    phase=math.tau*t/duration
    dx=dy=dz=lean=twist=roll=hipturn=nod=0.
    arms={}
    feet={}
    for sign,s in SIDES:
        feet[s]=(Vector(),0.)
        arms[s]=(-.054,.065,.065,-.065,0.,0.)
    if clip=='Idle':
        breath=math.sin(phase)
        lean=-.022*breath
        dz=.004*breath
        nod=.02*math.sin(phase-.55)
        twist=.018*math.cos(phase)
        for sign,s in SIDES:
            arms[s]=(-.058+.027*math.sin(phase-.62),.065+.018*breath,.064,-.065,0.,0.)
    elif clip=='Walk':
        # 3 m/s. 착지 구간에서는 발이 캐릭터의 이동 거리만큼 반대로 움직인다.
        speed=3./(4.5 if rock else 2.6)
        support=.535
        dx=(.047 if rock else .037)*math.sin(phase-.09)
        dz=-(.023 if rock else .022)-.018*math.cos(2*phase-.43)
        hipturn=-.117*math.cos(phase)
        lean=.06+.037*math.cos(2*phase-.72)
        twist=.136*math.cos(phase-.24)
        roll=.055*math.sin(phase-.11)
        nod=-.63*lean
        for sign,s in SIDES:
            u=(t/duration+(0 if sign==1 else .5))%1.
            swing=max(0.,(u-support)/(1-support))
            travel=speed*duration*(u-.5*support-smooth(swing))
            lift=math.sin(math.pi*swing)**2
            pitch=.32*math.sin(math.tau*swing)*lift
            feet[s]=(Vector((sign*.039*lift,travel,.098*lift)),pitch)
            pump=sign*math.cos(phase-.37)
            arms[s]=(.02+(.288 if rock else .43)*pump,.128,-.047+.12*pump,-.087,-.077*pump,0.)
        if not rock:
            # 곤봉이 걸을 때 다리 앞으로 들어오지 않도록 손과 팔의 흔들림을 상쇄한다.
            pump=math.cos(phase-.37)
            arms['_R']=(-.046-.26*pump,.205,-.115-.088*pump,.017+.19*pump,.125,0.)
    elif clip=='Bite_InPlace':
        # 지연은 트롤 9프레임, 바위 거인 12프레임이다. 복귀 시 팔보다 골반이 먼저 돌아온다.
        hit=.4 if rock else .3
        prep=.195 if rock else .14
        def arc(lead):
            at=t+lead*smooth(t/.095)*(1-smooth((t-duration+.11)/.11))
            turn=smooth((at-prep)/(hit-prep))
            return smooth(at/prep)-turn,turn-smooth((at-hit-.06)/(duration-hit-.09))
        wind,drive=arc(0.)
        load,slam=arc(.034)
        trail=smooth((t-hit+.021)/.145)-smooth((t-hit-.124)/(duration-hit-.15))
        if rock:
            dz=.012*load-.068*slam-.015*trail
            lean=-.16*load+.713*slam+.05*trail
            dy=.018*load-.084*slam
            nod=.105*load-.42*slam
            twist=-.09*load+.035*slam
            hipturn=.4*twist
            for sign,s in SIDES:
                lift,drop=arc(sign*.014)
                arms[s]=(-.054-2.09*lift-1.15*drop+.13*trail,
                         .065+.36*lift-.09*drop+.079*trail,.065-.71*lift-.21*drop,
                         -.065-.15*lift+.223*drop,-.166*drop,.072*lift+.1*drop)
        else:
            dx=-.02*load+.038*slam
            dy=.035*load-.145*slam
            dz=-.048*load-.067*slam-.017*trail
            twist=-.58*load+.51*slam+.21*trail
            hipturn=twist*.43
            lean=.01*load+.268*slam+.05*trail
            nod=-.163*slam
            arms['_R']=(-.054-.29*wind-.995*drive+.22*trail,.065+.86*wind+.126*drive,
                        .065-.773*wind-.26*drive,-.065+.27*wind+.714*drive-.05*trail,
                        .53*wind-.019*drive-.276*trail,.077*drive)
            arms['_L']=(-.054-.62*wind+.54*drive,.065+.39*drive,.065-.5*wind-.2*drive,-.065,0.,0.)
    elif clip=='Quake':
        # 한 번 낮게 디뎠다가 등을 세운다. 팔이 정점을 지나기 전에 무게중심이 앞으로 내려간다.
        assert rock
        press = smooth(t/.19)-smooth((t-.19)/.27)
        lift = smooth((t-.092)/.411)-smooth((t-.48)/.297)
        drive = smooth((t-.492)/.283)-smooth((t-.89)/.61)
        recoil = smooth((t-.79)/.099)-smooth((t-.89)/.27)
        dz = -.066*press+.022*lift-.158*drive+.014*recoil
        dy = .046*press+.021*lift-.073*drive
        lean = .20*press-.19*lift+.820*drive-.046*recoil
        nod = -.11*press+.096*lift-.43*drive-.024*recoil
        hipturn = .054*press-.036*lift
        twist = -.12*lift+.037*drive
        for sign,s in SIDES:
            # 두 손을 들어올릴 때만 왼쪽에 미세한 지연을 준다. 바닥에 닿는 시각은 양쪽 모두 24프레임이다.
            airy = smooth((t-.075-sign*.022)/.466)
            crush = smooth((t-.562)/.238)
            rise = airy-crush
            hold = crush-smooth((t-.92)/.638)
            spread = smooth((t-.02)/.32)-smooth((t-.40)/.397)
            arms[s]=(-.069+.19*press-2.22*rise-1.08*hold+.082*recoil,
                     .065+.12*spread+.115*rise-.074*hold,.07-.49*rise-.16*hold,
                     -.065-.19*rise-.305*hold,-.126*hold,.136*rise+.131*hold)
    elif clip=='HitRecieve':
        w=smooth(t/.106)-smooth((t-.106)/(duration-.106))
        dz=-.052*w
        lean=-.25*w
        twist=-.19*w
        nod=-.11*w
        for sign,s in SIDES:
            arms[s]=(-.054-.35*w,.065+.19*w,.065-.16*w,-.065,0.,0.)
    elif clip=='Death':
        # 먼저 무릎이 접히고 어깨와 손이 뒤따라 바닥에 닿는다.
        drop=smooth((t-.06)/.66)
        fall=smooth((t-.32)/.69)
        dz=-(.21 if rock else .117)*drop
        dy=-.132*drop
        lean=.98*fall
        nod=-.25*fall
        for sign,s in SIDES:
            arms[s]=(-.054-(1.52 if rock else 1.571)*drop+.025*fall,.065+.362*drop,.065-.34*drop+.23*fall,-.065,0.,0.)
        if not rock:
            arms['_R']=(-.054-1.51*drop,.065+.54*drop,.065-.34*drop+.23*fall,
                        -.065+.31*drop,1.03*drop,0.)
    # 발목 목표에 양쪽 다리가 모두 닿도록 골반 높이를 제한한다.
    move=Vector((dx,dy,dz))
    turn=pivot(hip,rotate(z=hipturn))
    for sign,s in SIDES:
        _,thigh,knee=bones['Thigh'+s]
        _,_,ankle=bones['Shin'+s]
        reach=(knee-thigh).length+(ankle-knee).length-.001
        delta=turn@thigh+move-ankle-feet[s][0]
        move.z-=max(0.,delta.z-math.sqrt(max(0.,reach*reach-delta.x**2-delta.y**2)))
    pelvis=translate(move)@turn
    spine=translate(move)@pivot(hip.lerp(bones['Spine'][1],.41),rotate(lean,roll,twist))
    result={'Pelvis':pelvis,'Spine':spine,
            'Skull':spine@pivot(bones['Skull'][1],rotate(nod,0,-twist*.72))}
    for sign,s in SIDES:
        # 두 마디 역기구학. 무릎은 앞쪽과 바깥쪽으로 구부린다.
        _,a,b=bones['Thigh'+s]
        c=bones['Shin'+s][2]
        A=pelvis@a
        C=c+feet[s][0]
        axis=C-A
        d=axis.length
        axis.normalize()
        pole=Vector((sign*.19,-1,0))
        pole=(pole-axis*pole.dot(axis)).normalized()
        l=(b-a).length
        r=(c-b).length
        along=(l*l-r*r+d*d)/(2*d)
        B=A+axis*along+pole*math.sqrt(max(0,l*l-along*along))
        for key,start,stop,target,end in [('Thigh',a,b,A,B),('Shin',b,c,B,C)]:
            result[key+s]=translate(target)@(stop-start).rotation_difference(end-target).to_matrix().to_4x4()@translate(-start)
        result['Foot'+s]=translate(C)@rotate(feet[s][1])@translate(-c)
        swing,spread,bend,flex,yaw,reach=arms[s]
        clav=spine@pivot(bones['Clavicle'+s][1],rotate(0,-sign*abs(swing)*.061,-sign*reach))
        upper=clav@pivot(bones['UpperArm'+s][1],rotate(swing,-sign*spread,sign*yaw))
        fore=upper@pivot(bones['Forearm'+s][1],rotate(bend))
        result['Clavicle'+s]=clav
        result['UpperArm'+s]=upper
        result['Forearm'+s]=fore
        result['Hand'+s]=fore@pivot(bones['Hand'+s][1],rotate(flex))
    return result


def build(role, game, arm, height):
    scene=bpy.context.scene
    scene.render.fps=FPS
    scene.render.fps_base=1
    rock=role=='StoneGiant'
    bones=anatomy(rock)
    arm.animation_data_clear()
    for a in list(bpy.data.actions):
        bpy.data.actions.remove(a)
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    bpy.context.view_layer.objects.active=arm
    bpy.ops.object.mode_set(mode='EDIT')
    edit=arm.data.edit_bones
    for name,(parent,a,b) in bones.items():
        bone=edit.new(name)
        bone.head=a*height
        bone.tail=b*height
        bone.parent=edit[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    game.vertex_groups.clear()
    groups={k:game.vertex_groups.new(name=k) for k in bones}
    for i,values in enumerate(weights(game.data,height,rock)):
        assert 1<=len(values)<=4
        for key,val in values.items():
            groups[key].add([i],val,'REPLACE')
    game.parent=arm
    game.matrix_parent_inverse=arm.matrix_world.inverted()
    game.modifiers.new('Rig','ARMATURE').object=arm
    return animate(arm,rock,bones,height)


def animate(arm,rock,bones,height,clips=None):
    scene=bpy.context.scene
    arm.animation_data_create()
    actions={}
    for clip,count in clips or [('Idle',90),('Walk',30 if rock else 22),('Bite_InPlace',36 if rock else 28),('HitRecieve',13),('Death',37)]:
        action=bpy.data.actions.new(clip)
        action.use_fake_user=True
        arm.animation_data.action=action
        prev={}
        for frame in range(count+1):
            transforms=pose(bones,rock,clip,frame/FPS,count/FPS)
            for k,m in transforms.items():
                m.translation*=height
            for k,(parent,_,_) in bones.items():
                pb=arm.pose.bones[k]
                rest=pb.bone.matrix_local
                local=rest.inverted()@transforms.get(parent,Matrix.Identity(4)).inverted()@transforms[k]@rest
                q=local.to_quaternion()
                if k in prev and q.dot(prev[k])<0:
                    q.negate()
                prev[k]=q
                pb.rotation_mode='QUATERNION'
                pb.rotation_quaternion=q
                pb.keyframe_insert('rotation_quaternion',frame=frame,group=k)
                pb.location=local.translation
                pb.keyframe_insert('location',frame=frame,group=k)
        actions[clip]=action
        print('Motion',arm.name,clip,action.frame_range[:])
    arm.animation_data_clear()
    for bone in arm.pose.bones:
        bone.matrix_basis.identity()
    scene.frame_start=0
    scene.frame_end=int(actions["Walk" if "Walk" in actions else clip].frame_range[1])
    bpy.context.view_layer.update()
    return actions


def export_quake():
    """기존 게임 골격과 건틀릿으로 901만 굽는다. 원본 블렌드와 평타는 다시 저장하지 않는다."""
    root = Path(__file__).resolve().parent.parent
    bpy.ops.wm.open_mainfile(filepath=str(root/'StoneGiant.blend'), load_ui=False)
    scene = bpy.context.scene
    body = bpy.data.objects['Low_StoneGiant']
    gear = bpy.data.objects['Geode']
    arm = body.find_armature()
    bones = anatomy(True)
    height = arm.data.bones['Pelvis'].head_local.z / bones['Pelvis'][1].z
    scene.render.fps = FPS
    scene.render.fps_base = 1.
    clip = animate(arm, True, bones, height, [('Quake', 48)])['Quake']
    anim = arm.animation_data_create()
    anim.action = clip
    anim.action_slot = clip.slots[0]

    def evaluated(obj):
        current = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        return np.array([current.matrix_world @ v.co for v in current.data.vertices]) * (4.5/height)

    # 양손은 원본 정점의 좌우로 나눈다. 서로 교차해 반대로 넘어간 경우도 검사한다.
    scene.frame_set(0)
    start = evaluated(gear)
    initial = evaluated(body)
    right = start[:, 0] < 0
    floor = initial[:, 2].min()
    closest = []
    for frame in range(49):
        scene.frame_set(frame)
        obj = evaluated(gear)
        skin = evaluated(body)
        assert obj[right, 0].max() + .03 < obj[~right, 0].min(), frame
        assert abs(skin[:, 2].min() - floor) < .005, frame
        closest.append(obj[:, 2].min() - floor)
    assert np.allclose(obj, start) and np.allclose(skin, initial)
    assert np.argmin(closest) == 24 and 0 <= min(closest) < .025
    assert min(closest[14:18]) > 4.5
    print("Quake impact", closest[24], "frame", np.argmin(closest))

    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = arm
    arm.select_set(True)
    scene.frame_set(0)
    path = root.parents[1]/'characters/cast/StoneGiant'/f'Yeti_Anim_{arm.name}_Quake.fbx'
    staged = path.with_suffix('.tmp.fbx')
    bpy.ops.export_scene.fbx(filepath=str(staged), use_selection=True, object_types={"ARMATURE"},
                             apply_scale_options="FBX_SCALE_NONE", add_leaf_bones=False, bake_anim=True,
                             bake_anim_use_all_bones=True, bake_anim_use_all_actions=False,
                             bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0., bake_anim_step=.5)
    staged.replace(path)


if __name__ == "__main__":
    export_quake()
