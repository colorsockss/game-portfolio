"""게임용 메시의 대기 자세를 기준으로 몬스터 이동과 일반 공격을 굽는다."""
import math
from pathlib import Path
import sys
import bpy
from mathutils import Matrix, Vector
import archer
import skeleton_arm
import relics
import trails
from giants import pivot, rotate, smooth, translate
sys.path.append(str(Path(__file__).resolve().parents[2]/'field/reserve/rig'))
from motion import flinch, pounce
import reaction

# 팩 파일 이름, 이동 클립, 공격 클립, 키(m), 이동 속도(m/s), 한 주기와 공격의 프레임 수.
CLIPS = {
    'Slime': ('Slime', 'Slime_Walk', 'Slime_Attack', .7, 2.5, 15, 24),
    'Mushroom': ('Mushnub', 'Walk', 'Bite_Front', 1., 2.5, 16, 24),
    'Boar': ('Bull', 'Walk', 'Attack_Headbutt', 1.1, 3.5, 15, 25),
    'Wolf': ('Wolf', 'Walk', 'Attack', 1.1, 4., 14, 23),
    'Goblin': ('Goblin_Male', 'Walk', 'Punch', 1.3, 3., 16, 23),
    'GoblinArcher': ('Goblin_Female', 'Walk', 'Shoot_OneHanded', 1.3, 3., 17, 27),
    'Orc': ('Orc', 'Walk', 'Punch', 2., 3., 21, 27),
    'Skeleton': ('Skeleton', 'Skeleton_Running', 'Skeleton_Attack', 1.8, 3.5, 18, 24),
}
SIDES = ((1,'.L'),(-1,'.R'))
FPS = 30
V = Vector


def strike(t, duration):
    # 30fps의 9번째 프레임에서 서버의 타격 또는 투사체 발사 시점과 만난다.
    prepare = smooth(t/.16)
    impact = smooth((t-.16)/.14)
    recover = smooth((t-.355)/(duration-.39))
    return prepare-impact, impact-recover, smooth((t-.3)/.085)-recover


def soft_body(slime, u):
    # 아래쪽은 접지를 유지하고 상단은 관성에 의해 뒤늦게 따라온다.
    angle = math.tau*u
    air = max(0.,math.sin(math.pi*(u-.17)/.61))**2
    lift = (.122 if slime else .168)*air
    extension = .077*math.sin(angle-.55)-.053*math.cos(2*angle)
    sway = .04*math.sin(angle)
    bend = .035+.096*math.sin(angle-1.)
    reach = .077*math.sin(angle-.72)
    m = {'Body': translate((0,-reach*.18,lift))}
    if slime:
        for k,f in [('Neck',.6),('Head',1.)]:
            m[k] = translate((sway*f,-reach*f,lift+extension*f)) @ pivot(V((0,0,.54)),rotate(.37*bend*f))
    else:
        for k,f in [('Head',.38),('Head2',.8),('Head3',1.)]:
            m[k] = translate((sway*f,-reach*f,lift+extension*f*.71)) @ pivot(V((0,0,.58)),rotate(bend*f,.4*sway))
    return m


def step(u, distance, support):
    # 지지 구간의 발은 서버가 전진한 거리만큼 뒤로 이동한다.
    swing = max(0.,(u-support)/(1-support))
    lift = math.sin(math.pi*swing)**2
    return distance*(u-.5*support-smooth(swing)), lift, lift*math.sin(math.tau*swing)


def leg(hip,knee,ankle,body,offset,bend,sole=None,hoof=False):
    # 두 관절의 길이를 유지하며 앞 무릎과 뒷무릎의 접힘 방향을 분리한다.
    a = body@hip
    c = ankle+offset
    axis = c-a
    length = axis.length
    axis.normalize()
    pole = V((hip.x*.6,bend,0))
    pole = (pole-axis*pole.dot(axis)).normalized()
    l, r = (hip-knee).length,(knee-ankle).length
    along = (l*l-r*r+length*length)/(2*length)
    b = a+along*axis+math.sqrt(max(0.,l*l-along*along))*pole
    def align(start,end,new,target):
        return translate(new)@(end-start).rotation_difference(target-new).to_matrix().to_4x4()@translate(-start)
    thigh = align(hip,knee,a,b)
    shin = align(knee,ankle,b,c)
    if hoof:
        # 네발짐승은 별도의 발목이 없으므로 발끝이 과도하게 들리지 않게 한다.
        q = shin.to_quaternion()
        q = q.slerp(Matrix.Identity(3).to_quaternion(),.43-.15*smooth(offset.z/.086))
        shin = translate(c)@q.to_matrix().to_4x4()@translate(-ankle)
    if sole:
        # 발목이 없는 팩은 발바닥의 가장 낮은 점을 기준으로 정강이의 접지를 보정한다.
        height = min((shin@p).z for p in sole)
        shin.translation.z += offset.z-height
    return thigh,shin


def humanoid(role, u, stride, hit, soles):
    skeleton = role=='Skeleton'
    orc = role=='Orc'
    ranged = role=='GoblinArcher'
    goblin = role in ('Goblin','GoblinArcher')
    phase = math.tau*u
    center = .052 if role=='Goblin' else .006
    hip = V((0,center,.458))
    chest = V((0,center,.545))
    arms,targets = {},{}
    shift = V()
    if hit:
        if ranged:
            aim, draw, release, settle = archer.phase(u)
            hipturn = -.31*aim
            twist = -.91*aim-.14*draw+.12*settle
            tilt = -.04*aim+.062*settle
            shift = V((.009*aim,-.018*aim,-.039*aim))
        elif skeleton:
            # 타격 프레임(9)을 대각선의 중간에 둔다. 골반, 가슴, 팔 순으로 반대편까지 돌아간다.
            frame = u*CLIPS[role][-1]

            def arc(start, end):
                return smooth((frame-start)/(end-start))

            contact = arc(5,9)-arc(9,13)
            wind = arc(0,5)-arc(4,14)
            cross = arc(4,14)-arc(15,24)
            carry = arc(0,5)-arc(13,23)
            body = arc(3,13)-arc(14,23)
            hipturn = -.31*(arc(0,4)-arc(4,9))+.445*body
            twist = -.76*(arc(0,5)-arc(3,13))+.98*body
            tilt = -.105*wind+.219*cross-.049*contact
            shift = V((-.042*wind+.046*cross,.014*wind-.073*cross,-.005*wind-.105*cross))
            arms['.L'] = (-.76*wind+.39*cross,.34*carry+.18*cross,-.9*wind-.79*cross,0.,.12*cross)
        else:
            # 손의 호는 골반보다 늦게 끝난다. 서버의 타격 시각은 9프레임으로 유지한다.
            duration = CLIPS[role][-1]/FPS
            sec = u*duration
            # 준비 동작과 복귀에 몬스터마다 다른 시간을 배정한다.
            pivot_time = .121 if orc else .17
            pause = .348 if orc else .326
            # 오크는 타격 프레임을 지나며 감속한다. 몸통과 팔이 동시에 멈추지 않게 한다.
            end = .322 if orc else .30
            h = smooth((sec-pivot_time)/(end-pivot_time))-smooth((sec-pause)/(duration-pause-.02))
            w = smooth(sec/pivot_time)-smooth((sec-pivot_time)/(end-pivot_time))
            lead = smooth(sec/.14)-smooth((sec-.14)/(end-.13))
            drive = smooth((sec-.14)/(end-.14))-smooth((sec-.36)/(duration-.39))
            follow = .26 if orc else .265
            trail = smooth((sec-follow)/(.421-follow))-smooth((sec-.421)/(duration-.441))
            if orc:
                hipturn = -.39*lead+.29*drive
                twist = -.66*lead+.42*drive+.13*trail
                tilt = -.13*w+.33*h+.12*trail
                shift = V((-.033*w+.039*h,.036*w-.165*h,-.055*w-.082*h-.034*trail))
                arms['.R'] = (-1.92*w-1.25*h+.36*trail,.61*w+.26*h+.25*trail,-.88*w-.10*h-.25*trail,0.,.11*w-.02*h)
                arms['.L'] = (-.63*w+.68*h,.54*w+.55*h,-.54*w-.36*h,0.,-.18*h)
            else:
                hipturn = -.32*lead+.38*drive
                twist = -.61*lead+.68*drive+.24*trail
                tilt = .13*w+.26*h
                shift = V((-.04*w+.042*h,.028*w-.148*h,-.078*w-.063*h))
                arms['.R'] = (.12*w-1.28*h+.25*trail,.92*w+.28*h+.10*trail,-1.21*w-.19*h,-.26*w+.155*h,.32*w-.23*trail)
                arms['.L'] = (-.96*w+.81*h,.42*w+.38*h,-.9*w-.16*h,.12*w,-.25*h)
        for sign,s in SIDES:
            targets[s] = V(),0.
    else:
        shift.x = .024*math.sin(phase-.25)
        shift.z = -.061-.029*math.cos(phase*2-.33)
        hipturn = -.15*math.cos(phase)
        tilt = (.157 if goblin else .113)+.026*math.cos(2*phase-.62)
        twist = .18*math.cos(phase-.29)
        for sign,s in SIDES:
            travel,lift,pitch=step((u+(0 if sign>0 else .5))%1,stride,.427 if not orc else .47)
            targets[s] = V((sign*.009*lift,travel,(.115 if orc else .154)*lift)),.55*pitch
            pump = sign*math.cos(phase-.38)
            arms[s] = (.12+.55*pump,.122,-(.51 if orc else .77)+.265*pump,-.104*pump,0.)
        if not ranged:
            # 낮게 든 장비의 흔들림은 줄이고 빈손은 보폭에 맞춰 움직인다.
            swing = math.cos(phase-.57)
            if skeleton:
                arms['.R'] = (-.048-.26*swing,.21,-.53-.075*swing,0.,-.065)
            elif orc:
                arms['.R'] = (.10-.27*swing,.29,-.40-.095*swing,0.,-.07)
            else:
                arms['.R'] = (.12-.27*swing,.21,-.48-.078*swing,.012,-.07)
    turn = pivot(hip,rotate(z=hipturn))
    legs = {}
    for sign,s in SIDES:
        a = V((sign*.089,center,.451))
        b = V((sign*.104,center-.054,.246))
        c = V((sign*(.142 if orc else .111),center+.019,.07))
        legs[s] = a,b,c
        delta = turn@a+shift-c-targets[s][0]
        reach = (a-b).length+(b-c).length-.0008
        shift.z -= max(0.,delta.z-math.sqrt(max(0.,reach**2-delta.x**2-delta.y**2)))
    pelvis = translate(shift)@turn
    spine = translate(shift)@pivot(chest,rotate(tilt,shift.x*.8,twist))
    head = spine@pivot(V((0,center,.804)),rotate(-.69*tilt,0,-.76*twist))
    m = {'Hips':pelvis,'Torso':spine,'Head':head,'Neck':head}
    if not skeleton:
        m['Abdomen'] = translate(shift)@pivot(chest,rotate(tilt*.58,0,(twist+hipturn)*.5))
    for sign,s in SIDES:
        prefix = 'R.' if sign>0 else 'L.'
        a,b,c = legs[s]
        offset,pitch = targets[s]
        upper,lower = leg(a,b,c,pelvis,offset,-1,soles.get(s))
        if skeleton:
            m[prefix+'UpperLeg'],m[prefix+'DownLeg'] = upper,lower
        else:
            m['UpperLeg'+s],m['LowerLeg'+s] = upper,lower
            m['Foot'+s] = translate(offset)@pivot(c,rotate(pitch))
        if ranged:
            continue
        shoulder = V((sign*(.196 if orc else .145),center+.012,.748))
        elbow = V((sign*(.267 if orc else .194),center+.036,.591))
        wrist = V((sign*(.284 if orc else .21),center-.027,.447))
        if skeleton and s=='.R':
            if hit:
                m.update(skeleton_arm.slash(spine,frame))
                continue
            shoulder,elbow = skeleton_arm.SHOULDER,skeleton_arm.ELBOW
        sweep,spread,bend,flex,yaw = arms[s]
        up = spine@pivot(shoulder,rotate(sweep,-sign*spread,sign*yaw))
        fore = up@pivot(elbow,rotate(bend))
        if skeleton:
            if s=='.R':
                m[skeleton_arm.HAND] = fore
            m[prefix+'UpperLeg.001'],m[prefix+'DownLeg.001'] = up,fore
        else:
            if hit and s=='.R' and orc:
                # 팔꿈치와 손바닥을 잇는 축을 유지해 망치의 면을 진행 방향에 맞춘다.
                f = u*CLIPS[role][-1]
                axis = fore.to_3x3()@(V(relics.RIG[role][2])-elbow)
                roll = -.23*smooth((f-2)/3)+.48*smooth((f-5)/4)-.25*smooth((f-10)/5)
                fore = pivot(fore@elbow,Matrix.Rotation(roll,4,axis))@fore
            m['UpperArm'+s],m['LowerArm'+s] = up,fore
            if not orc:
                hand = fore@pivot(wrist,rotate(flex))
                if hit and s=='.R' and role=='Goblin':
                    # 곡도는 검등이 뒤따르도록 손과 장비를 함께 돌린다.
                    f = u*CLIPS[role][-1]
                    roll = .17*smooth((f-2)/3)-.31*smooth((f-6)/3)-.34*smooth((f-9)/2)+.48*smooth((f-11)/6)
                    axis = relics.carry_basis(role).to_3x3().col[2]
                    hand = hand@pivot(V(relics.RIG[role][2]),Matrix.Rotation(roll,4,axis))
                m['Fist'+s] = hand
    if ranged:
        archer.pose(m,u,hit)
    return m


def beast(wolf, u, stride, soles):
    phase = math.tau*u
    front = V((.018*math.sin(phase),0,-.06-.031*math.cos(2*phase-.42)))
    rear = V((-.021*math.sin(phase),0,-(.034 if wolf else .058)-(.022 if wolf else .032)*math.cos(2*phase+.39)))
    angle = .086*math.sin(phase*2-.74)
    tail = .24*math.sin(phase-.48)
    m = {'Torso3':translate(front),'Back':translate(rear)}
    pivot_neck = V((0,-.302,.617))
    m['Neck2'] = translate(front)@pivot(pivot_neck,rotate(.54*angle))
    m['Head'] = translate(front)@pivot(pivot_neck,rotate(angle))
    for i in range(1,3 if wolf else 2):
        m['Tail'+str(i)] = m['Back']@pivot(V((0,.428,.638)),rotate((.174 if wolf else .04)+.102*math.sin(phase),0,tail*i))
    offsets = {}
    for sign,s in SIDES:
        for part in ('Back','Front'):
            # 대각선 발을 묶고 후지의 이탈을 약간 앞당긴다.
            v = (u+(.5 if sign<0 else 0)+(.55 if part=='Back' else 0))%1.
            travel,lift,_ = step(v,stride,.344 if wolf else .38)
            offsets[part+s] = V((sign*.012*lift,travel,.146*lift))
    return limbs(wolf,m,offsets,soles)


def limbs(wolf, m, offsets, soles):
    for sign,s in SIDES:
        for hind in [False,True]:
            part = 'Back' if hind else 'Front'
            y = (.36 if wolf else .454) if hind else (-.255 if wolf else -.269)
            x = (.13 if hind else .106) if wolf else .149
            a = V((sign*x,y-(.093 if hind else 0),.556))
            b = V((sign*x,y+(-.048 if hind else .063),.271))
            c = V((sign*x,y,.061))
            up,down = leg(a,b,c,m['Back' if hind else 'Torso3'],offsets[part+s],-1 if hind else 1,soles[part+s],True)
            m[part+'UpperLeg'+s],m[part+'LowerLeg'+s] = up,down
    return m


def gore(wolf, frame, frames, soles):
    """늑대는 덮쳐 물어뜯고, 멧돼지는 엄니를 낮춰 들이받은 뒤 쳐올린다. 지역 몬스터의 네발짐승과 같은 동작표를 쓴다."""
    return prowl(wolf,pounce('Rimefang' if wolf else 'SheafRavager',frame if frame<9 else 9+(frame-9)*16/(frames-9)),soles)


def prowl(wolf, table, soles):
    body,turns,feet = table
    size = .0152  # 동작표는 몸길이가 100이고 여기서는 키가 1이다.
    m = {}
    m['Back'] = translate(body*size)@pivot(V((0,.3,.58)),turns['Pelvis'].to_matrix().to_4x4())
    def joint(name, parent, at, turn):
        m[name] = translate(m[parent]@V(at))@turns[turn].to_matrix().to_4x4()@translate(-V(at))
    joint('Torso3','Back',(0,.08,.6),'Spine')
    joint('Neck2','Torso3',(0,-.29,.62),'Neck')
    joint('Head','Neck2',(0,-.43,.69),'Head')
    joint('Tail1','Back',(0,.46,.7),'Tail')
    if wolf:
        joint('Tail2','Tail1',(0,.55,.66),'Tip')
    offsets = {part+s:V((0,a,b))*size for s in ('.L','.R') for part,key in (('Front','UpperFront'),('Back','UpperHind'))
               for a,b,_ in (feet[key+s.replace('.','_')],)}
    return limbs(wolf,m,offsets,soles)


def build(role, arm, game, height, coords, react=False):
    # 소스 팩의 대기 자세와 게임용 메시의 바인딩을 유지한다. react면 이동과 공격 대신 피격과 사망을 굽는다.
    _,walk,attack,meters,speed,cycle,length = CLIPS[role]
    scene = bpy.context.scene
    world = arm.matrix_world.copy()
    basis = {b.name:world@b.matrix for b in arm.pose.bones}
    body = None
    if react and role in reaction.DEATHS:
        body = reaction.Humanoid(role,game,next(o for o in bpy.data.objects if o.type=='MESH' and o!=game and o.find_armature()==arm),height)
    rest = {b.name:b.matrix_local.copy() for b in arm.data.bones}
    soles = {}
    if role in ('Skeleton','Wolf','Boar'):
        for x,y,z in coords/height:
            if z<.09 and not (role=='Wolf' and y>.465):
                side = '.L' if x>0 else '.R'
                part = '' if role=='Skeleton' else ('Back' if y>0 else 'Front')
                soles.setdefault(part+side,[]).append(V((x,y,z)))
    scene.render.fps = FPS
    scene.render.fps_base = 1
    arm.animation_data_clear()
    # FBX 가져오기에서 연결된 뼈는 로컬 이동을 무시한다. 부모와 기준 좌표는 유지한다.
    bpy.context.view_layer.objects.active = arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for b in arm.data.edit_bones:
        b.use_connect = False
    bpy.ops.object.mode_set(mode='OBJECT')
    for action in list(bpy.data.actions):
        bpy.data.actions.remove(action)
    actions = {}
    clips = [(walk,cycle),(attack,length)]
    if react:
        clips = [(reaction.HITS[role],reaction.HIT)]
        if role in reaction.DEATHS:
            clips.append((reaction.DEATHS[role],reaction.DEATH))
    for name,frames in clips:
        action = bpy.data.actions.new(name)
        action.use_fake_user = True
        arm.animation_data_create().action = action
        previous = {}
        # 무기를 쓰는 공격은 잔상과 같은 간격으로 풀어 키 사이의 경로도 유지한다.
        spec = trails.SETTINGS.get(role) if name==attack else None
        steps = spec['samples'] if spec else 1
        for sample in range(frames*steps+1):
            frame = sample/steps
            u = frame/frames
            hit = strike(frame/FPS,frames/FPS) if name==attack else None
            distance = speed*cycle/(FPS*meters)
            if react:
                transforms = (reaction.jolt(role=='Slime',frame) if role in ('Slime','Mushroom') else
                              prowl(role=='Wolf',flinch('Rimefang' if role=='Wolf' else 'SheafRavager',frame),soles) if role in ('Wolf','Boar') else
                              body.pose(name,frame))
            elif role in ('Slime','Mushroom') and hit:
                transforms = (reaction.leap if role=='Slime' else reaction.butt)(frame)
            elif role in ('Slime','Mushroom'):
                transforms = soft_body(role=='Slime',u)
            elif role in ('Wolf','Boar'):
                transforms = gore(role=='Wolf',frame,frames,soles) if hit else beast(role=='Wolf',u,distance,soles)
            else:
                transforms = humanoid(role,u,distance,hit,soles)
            assert all(group.name in transforms for group in game.vertex_groups)
            # 골격마다 루트 위치가 다르므로 월드 좌표에서 변환하고 부모의 움직임을 뺀다.
            current, delta = {}, {}
            for bone in arm.pose.bones:
                key = bone.name
                parent = bone.parent.name if bone.parent else None
                if key in transforms:
                    matrix = transforms[key].copy()
                    matrix.translation *= height
                else:
                    matrix = delta.get(parent,Matrix.Identity(4))
                delta[key] = matrix
                current[key] = matrix@basis[key]
                local = rest[key].inverted()@rest.get(parent,Matrix.Identity(4))@current.get(parent,world).inverted()@current[key]
                q = local.to_quaternion()
                if key in previous and previous[key].dot(q)<0:
                    q.negate()
                previous[key] = q
                bone.rotation_mode = 'QUATERNION'
                bone.rotation_quaternion = q
                bone.location = local.translation
                bone.scale = local.to_scale()
                for prop in ('rotation_quaternion','location','scale'):
                    bone.keyframe_insert(prop,frame=frame,group=key)
        actions[name] = action
    scene.frame_start,scene.frame_end = 0,cycle
    arm.animation_data_clear()
    for bone in arm.pose.bones:
        bone.matrix_basis.identity()
    bpy.context.view_layer.update()
    return actions
