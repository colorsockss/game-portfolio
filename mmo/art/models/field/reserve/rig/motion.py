"""제자리 이동과 공격·피격·사망 클립의 자세를 계산한다. 회전은 바인드 자세에 대한 월드 회전이다."""
from math import cos, sin, tau, radians, sqrt
from mathutils import Vector, Quaternion
from anatomy import PEOPLE, BEASTS, SIDES


def ease(t):
    t = min(1., max(0.,t))
    return t*t*(3.-2.*t)


def pulse(t, begin, peak, end):
    return ease((t-begin)/(peak-begin)) * ease((end-t)/(end-peak))


def rot(x=0, y=0, z=0):
    return Quaternion((0,0,1),radians(z)) @ Quaternion((0,1,0),radians(y)) @ Quaternion((1,0,0),radians(x))


def target(v, w):
    return v.rotation_difference(Vector(w).normalized())


def step(phase):
    # 지지기에는 이동 속도를 상쇄하고 회수기에는 발끝을 들어 다음 발자국까지 보낸다.
    if phase < .45:
        return phase-.225, 0.
    u = (phase-.45)/.55
    return .225+.55*u-ease(u), sin(u*tau/2)**2


def trot(t, duration):
    # 대각선 한 쌍이 지면을 딛는 동안 월드 이동량을 상쇄한다.
    # 발끝은 밀어낼 때 아래로, 회수 후 착지하기 전에는 위로 돌린다.
    if t < duration:
        return t-duration*.5, 0., 0.
    u = (t-duration)/(1-duration)
    lift = sin(u*tau/2)**2
    # 발을 뗀 직후와 착지 직전의 관성을 짧게 잡아 같은 쪽 앞뒤 발이 서로 지나치지 않게 한다.
    carry = ease(u) + 5*u*u*(1-u)**2*(1-2*u)
    return t-duration*.5-carry, lift, 19*sin(tau*u)*lift


def ik(start, goal, pole, upper, lower):
    a,b = upper.length, lower.length
    axis = (goal-start).normalized()
    length = min(a+b-.01,max(abs(a-b)+.01,(goal-start).length))
    f = (length*length+a*a-b*b)/(2*length)
    middle = axis*f + (pole-axis*pole.dot(axis)).normalized()*sqrt(max(0.,a*a-f*f))
    return target(upper,middle), target(lower,axis*length-middle)


def strike(style, s, follow):
    # 상박과 전완의 목표 방향을 분리해 팔꿈치가 반대로 꺾이지 않도록 한다.
    if style in ("hex","curse","nova"):
        power = (1 if s<0 or style!="hex" else .42)
        return ((.78*s,-.33,.6 if style=="nova" else .28),(.4*s,-.7,.77),
                (.39*s,-1,.07),(.08*s,-1,.08 if style!="curse" else .24),power)
    if style in ("slam","hammer"):
        return ((.6*s,-.5,1),(-.16*s,-.2,1),(.44*s,-1,-.49),
                (-.25*s,-1,-.52),1 if style=="slam" or s<0 else .32)
    if s>0:
        return ((.35,-.7,-.45),(-.4,-.88,.25),(.62,.15,-1),(.12,-1,-.3),.76)
    if style=="rake":
        return ((-1,.1,.58),(-.78,-.51,.51),(.05+follow*.38,-1,-.12),(.48,-.92,-.4),1)
    return ((-.8,.4,-.37),(-.26,-.63,.79),(.07,-1,.16),(.16+follow*.35,-1,.14),1)


def scuttle(key, leg, home, hip, travel, lift, roll, toe):
    # 여섯 다리 중 세 발을 번갈아 딛는다. 좌우 길이와 발톱이 향한 각도가 달라 착지점을 따로 잡는다.
    if key == "CopperCrawler":
        side = 1 if home.x > 0 else -1
        dx = -side*(5., 1., 7.7)[leg]
        dy = (9., -2.6, -.5)[leg] if side > 0 else (4., -.4, -2.)[leg]
    elif key == "ScarabDrone":
        dx = (hip.x - home.x)*.24
        dy = (5., -2.5, -3.)[leg]
    else:
        dx = (hip.x - home.x)*.21
        dy = (hip.y - home.y)*.27
    return home + Vector((dx, dy + travel, 5.*lift - toe)), .36*roll


def posture(key, bones, legs, clip, i, count, speed, scale, stance=None, tips=None):
    t=i/count
    phase=t*tau
    walking=clip=="Walk"
    breathe=sin(phase) if clip=="Idle" else 0.
    swing=sin(phase+.15) if walking else 0.
    bounce=cos(2*phase+.3) if walking else 0.
    wind=pulse(i,0,5,9) if clip=="Attack" else 0.
    impact=pulse(i,5,9,count-1) if clip=="Attack" else 0.
    follow=pulse(i,8,12,count) if clip=="Attack" else 0.
    hit=pulse(i,0,4,count) if clip=="Hit" else 0.
    fall=ease((t-.14)/.68) if clip=="Death" else 0.
    buckle=pulse(t,0,.23,.69) if clip=="Death" else 0.
    humanoid=key in PEOPLE
    beast=key in BEASTS
    root="Pelvis" if humanoid or beast else "Body"
    lean=-wind+impact
    offset=Vector((.95*swing,3*wind-5*impact+2.7*hit,-.3+.42*breathe-1.2*wind-1.2*impact-2*hit-6*buckle))
    if walking:
        offset.z=-(3.3 if humanoid else 2.2)+1.22*bounce
    if walking and stance:
        # 발을 내딛은 뒤 무게가 실릴 때 몸통이 내려가고 좌우 앞다리와 뒷다리가 엇갈린다.
        bounce = -cos(2*tau*(t-stance*.5))
        swing = sin(phase - tau*stance*.5)
        offset.z = -4.6+.86*bounce
        offset.x = .42*sin(phase)
    if humanoid:
        style=PEOPLE[key][-1]
        twist=0 if style in ("slam","curse","nova") else -18*wind+18*impact+6*follow
        poses={"Pelvis":rot(2*lean+3*buckle,2*swing,4*swing+.25*twist),
               "Spine":rot(4+1.5*breathe+2*bounce+13*lean+3*follow-14*hit+19*buckle-5*fall,-3*swing+6*hit,-5*swing+twist),
               "Head":rot(-1+.8*breathe+1.9*bounce+5*lean-18*hit+1*fall,3*hit,twist*.27)}
        if style in ("curse","nova"):
            offset.z+=3.6*wind
        for s,side in SIDES:
            upper,lower,hand="Arm"+side,"Forearm"+side,"Hand"+side
            poses["Clavicle"+side]=poses["Spine"] @ rot(0,-s*(8*wind+4*impact),-s*8*impact)
            a,b,c,d,power=strike(style,s,follow)
            heavy=key in ("VeinBreaker","GlacierYeti","CinderGolem","MireOracle")
            spread=.58 if heavy else .33
            if key=="PetalWidow":
                spread=.72
            pendulum=s*(.71*cos(phase+.15) if walking else .11)
            ra=Vector((s*(spread+.025*breathe),.17+pendulum,-1))
            rb=Vector((s*.045,(-.84 if not heavy else -.54)+pendulum,-.62))
            if heavy:
                rb.x=.16*s
            def blend(idle, anticipate, contact, recoil, down):
                return idle.lerp(Vector(anticipate),wind*power).lerp(Vector(contact),impact*power).lerp(
                    Vector(recoil),hit*.83).lerp(Vector(down),fall)
            u=blend(ra,a,c,(s*.64,.53,-.67),(s*.58,.08,-1))
            v=blend(rb,b,d,(s*.22,-.34,.6),(s*.34,-.12,-1))
            bind=bones[upper][2]-bones[upper][1]
            fore=bones[lower][2]-bones[lower][1]
            q=target(bind,u)
            poses[upper]=q
            poses[lower]=target(q@fore,v) @ q
            poses[hand]=rot(5*wind-7*impact+3*breathe,0,6*s*follow) @ poses[lower]
        from weapons import WEAPONS, armed_pose
        if key in WEAPONS:
            armed_pose(key,bones,poses,clip,i,count,swing,breathe,hit,fall)
    elif beast:
        horned=key in ("BriarStag","SheafRavager")
        offset.y+=wind-2*impact
        offset.z-=3.5*wind+1.8*hit
        poses={"Pelvis":rot(-3*lean+2*hit,1.5*swing,3*swing),
               "Spine":rot(1.4*breathe-1.6*bounce+3*lean-4*hit+10*fall,2*swing,3*swing),
               "Neck":rot(1.5*breathe-2*bounce+(-6 if horned else -16)*wind+15*impact-12*hit+19*fall,0,-3*swing-6*wind),
               "Head":rot(2*breathe-2*bounce+(25 if horned else -21)*wind+(33 if horned else 10)*impact-10*follow-18*hit+15*fall,0,5*breathe+3*swing+8*hit),
               "Tail":rot(5*breathe+10*impact+9*swing,0,9*breathe+12*swing),
               "Tip":rot(10*breathe-6*impact+12*swing,0,15*breathe+20*swing)}
        if walking and stance:
            poses["Pelvis"]=rot(0,1.2*swing,-5*swing)
            poses["Spine"]=rot(-.6*bounce,-1.2*swing,5*swing)
        if key=="BogDrake":
            offset*=.6
    else:
        offset*=.66
        if walking and stance:
            # 굴착충의 배가 발끝보다 먼저 땅에 닿지 않게 하고, 집게왕은 다리에 무게를 싣는다.
            center, amplitude = {"CopperCrawler": (.48, .49), "ReefCrusher": (-4., 1.15),
                                 "ScarabDrone": (-6.8, 1.15)}[key]
            offset.z = center + amplitude*bounce
        poses={"Body":rot(1.8*breathe+8*lean-12*hit,3*swing,3*swing),
               "Face":rot(2*breathe+15*lean-16*hit,2*swing,-5*lean)}
        for s,side in SIDES:
            if key=="ReefCrusher":
                poses["Pincer"+side]=rot(4*s*breathe+6*s*swing-17*wind+61*impact-7*hit,-6*s*wind,s*7*wind)
                poses["Grip"+side]=rot(7*s*breathe+9*s*swing-34*wind+93*impact+6*follow,-s*13*wind,s*13*impact)
            elif key=="CopperCrawler":
                poses["Jaw"+side]=rot(2*breathe+13*lean-10*hit,s*(3*breathe+17*wind-8*impact),s*6*wind)
            else:
                poses["Wing"+side]=rot(3*breathe+8*swing+19*wind-7*impact,-s*(3*breathe+6*swing+13*wind-4*impact),s*5*hit)
    parents={"Root":Quaternion()}
    starts={"Root":Vector((0,0,0))}
    for name,(parent,head,tail,_) in bones.items():
        if not parent:
            continue
        starts[name]=head+offset if name==root else starts[parent]+parents[parent]@(head-bones[parent][1])
        parents[name]=poses.get(name,parents[parent])
    for i_leg,(a,b,c,pole,delay) in enumerate(legs):
        h,k,f=bones[a][1],bones[b][1],bones[c][1]
        stride=speed*count/30/scale
        if walking and stance:
            advance,lift,roll=trot((t+delay)%1,stance)
            # 각 발목의 앞뒤 편차를 줄여 접지 구간을 다리의 도달 범위에 맞춘다.
            if beast:
                front = a.startswith("UpperFront")
                span = .94 if front else .62
                height = 6.1 if front else 4.95
                goal=f+Vector((0,span*(h.y-f.y)+advance*stride,height*lift))
            else:
                goal,roll = scuttle(key, i_leg//2, f, h, stride*advance, lift, roll, tips[c])
        else:
            advance,lift=step((t+delay)%1) if walking else (0,0)
            if not humanoid:
                stride=min(stride, 41 if beast else 29)
            goal=f+Vector((0,advance*stride,(7 if humanoid else 5)*lift))
            roll=-17*lift if humanoid else -7*lift
        qa,qb=ik(starts[a],goal,pole,k-h,f-k)
        side=1 if a.endswith("_L") else -1
        if humanoid:
            folded=(rot(-12-6*side),rot(27+7*side),rot(18))
        elif key=="BogDrake":
            folded=(rot(-15,-34*side),rot(16,-25*side),rot(9))
        elif beast:
            folded=(rot(27,10*side),rot(-47,-6*side),rot(26))
        else:
            folded=(rot(0,52*side),rot(0,89*side),rot(0,120*side))
        poses[a]=qa.slerp(folded[0],fall)
        poses[b]=qb.slerp(folded[1],fall)
        poses[c]=rot(roll).slerp(folded[2],fall)
    if fall:
        if humanoid:
            down=rot(-88*fall,4*fall)
        elif beast:
            down=rot(3*fall,95*fall)
            if key=="BriarStag":
                # 넓은 뿔 끝에 몸이 매달리지 않도록 목부터 돌린다.
                poses["Neck"]=rot(0,-42*fall)@poses["Neck"]
                poses["Head"]=rot(0,-72*fall)@poses["Head"]
            if key=="SheafRavager":
                # 바깥 뿔이 지렛대처럼 몸을 들지 않도록 넘어지는 쪽으로 턱을 접는다.
                poses["Neck"]=rot(0,-23*fall)@poses["Neck"]
                poses["Head"]=rot(0,-49*fall)@poses["Head"]
            if key=="BogDrake":
                down=rot(2*fall,12*fall)
        else:
            if key=="ReefCrusher":
                for sign,side in SIDES:
                    poses["Pincer"+side]=rot(84*fall,sign*23*fall)
                    poses["Grip"+side]=rot(134*fall,sign*13*fall)
            if key=="CopperCrawler":
                for sign,side in SIDES:
                    poses["Jaw"+side]=rot(38*fall,sign*4*fall)
            if key=="ScarabDrone":
                for sign,side in SIDES:
                    poses["Wing"+side]=rot(-18*fall,sign*14*fall)
            down=rot(0,172*fall)
        poses={n:down@q for n,q in poses.items()}
    return root,offset,poses
