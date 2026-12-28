"""처음부터 있던 몬스터 열 종의 피격과, 사람형 여섯 종의 사망. 지역 몬스터의 동작표(flinch, collapse)를 이 골격으로 옮긴다. 위치 단위는 키의 배수다."""
from pathlib import Path
import sys
import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector as V
from giants import pivot, rotate, translate
import skeleton_arm
sys.path.append(str(Path(__file__).resolve().parents[2]/'field/reserve/rig'))
from motion import collapse, curve, ease, flinch, ik, target

SIDES = ((1,'.L','_L'),(-1,'.R','_R'))
# 원본 팩의 클립 이름과 프레임 수. 표현 표가 이 이름을 가리킨다.
HITS = {'Slime': 'Slime_Hit', 'Mushroom': 'HitRecieve', 'Boar': 'Idle_HitReact_Left', 'Wolf': 'Idle_HitReact_Left',
        'Goblin': 'RecieveHit', 'GoblinArcher': 'RecieveHit', 'Orc': 'HitReact', 'Skeleton': 'Skeleton_Hit',
        'Troll': 'HitRecieve', 'StoneGiant': 'HitRecieve'}
DEATHS = {'Goblin': 'Defeat', 'GoblinArcher': 'Defeat', 'Orc': 'Death', 'Skeleton': 'Skeleton_Death', 'Troll': 'Death', 'StoneGiant': 'Death'}
HIT, DEATH = 13, 35


def stand(obj):
    """지금 자세의 정점(월드)."""
    shown = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    return np.array([(obj.matrix_world@v.co)[:] for v in shown.data.vertices])


def at(point, turn):
    return pivot(point,turn.to_matrix().to_4x4())


def jolt(slime, i):
    """슬라임과 버섯: 맞은 쪽이 움푹 눌리며 뒤로 휘었다가 점점 잦아들며 출렁인다."""
    bend = curve({0: 0, 2: 1, 5: -.42, 8: .2, 11: -.07, 13: 0},i)
    press = curve({0: 0, 1.5: 1, 4: -.55, 7: .28, 10: -.1, 13: 0},i)
    size = 1.25 if slime else 1.
    m = {'Body': translate((0,.05*bend*size,0))}
    base = V((0,0,.54 if slime else .58))
    for name,f in (('Neck',.6),('Head',1.)) if slime else (('Head',.38),('Head2',.8),('Head3',1.)):
        m[name] = translate((.05*bend*f,.17*bend*f*size,-.13*press*f*size))@pivot(base,rotate(-.5*bend*f*size,.16*bend*f,.2*bend*f))
    return m


def leap(i):
    """슬라임의 공격: 납작하게 웅크렸다가 몸을 늘이며 튀어 올라 9프레임(0.3초)에 온몸으로 내리찍고, 튕겨 돌아온다."""
    high = curve({0: 1, 4: .66, 7: 1.34, 9: .56, 11: 1.16, 13.5: .90, 16: 1.10, 19: .84, 21: 1.04, 24: 1},i)
    wide = high**-.52
    ahead = curve({0: 0, 4: -.13, 7: .42, 9: .80, 13: .74, 19: .06, 24: 0},i)
    lift = curve({0: 0, 4: 0, 6.6: .46, 9: 0, 13.5: 0, 16: .15, 19: 0, 24: 0},i)
    bend = curve({0: 0, 4: -.42, 7: -.10, 9: .78, 12: .30, 16: -.16, 20: .10, 24: 0},i)
    m = {'Body': translate((0,-ahead,lift))@Matrix.Diagonal((wide,wide,high,1))}
    for name,f in (('Neck',.6),('Head',1.)):
        # 머리의 돌기와 등은 몸보다 한 박자 늦게 따라온다.
        m[name] = m['Body']@pivot(V((0,0,.54)),rotate(.62*bend*f))
    return m


def butt(i):
    """버섯의 공격: 뿌리는 땅을 붙든 채 줄기를 뒤로 젖혀 웅크렸다가 튀어 오르며 9프레임(0.3초)에 갓으로 내리찍고, 갓이 출렁이며 돌아온다."""
    bend = curve({0: 0, 4.5: -.62, 7: -.10, 9: 1.18, 12: .98, 16: -.16, 20: .07, 24: 0},i)
    late = curve({0: 0, 5.5: -.30, 8: -.34, 10: .46, 13: .10, 17: -.16, 21: .05, 24: 0},i)
    tall = curve({0: 0, 4.5: -.15, 7: .20, 9: -.02, 11: -.09, 16: .05, 20: -.02, 24: 0},i)
    ahead = curve({0: 0, 4.5: .09, 7: -.10, 9: -.24, 12: -.20, 17: .02, 24: 0},i)
    side = curve({0: 0, 4.5: .22, 9: -.10, 14: -.04, 24: 0},i)
    m = {'Body': translate((0,.25*ahead,0))}
    base = V((0,0,.16))
    # 줄기의 아래쪽부터 차례로 휘고, 갓은 한 박자 늦게 꺾인다.
    for name,f,g in (('Head',.40,0.),('Head2',.78,.45),('Head3',1.,1.)):
        m[name] = translate((0,ahead*f,tall*f))@pivot(base,rotate(.62*bend*f,side*f,.35*side*f))@pivot(V((0,0,.62)),rotate(.42*late*g))
    return m


class Humanoid:
    sink = 7
    def __init__(self, role, game, weapon, height):
        self.role = role
        self.bulky = role=='Orc'
        self.table = 'VeinBreaker' if self.bulky else 'MillBandit'
        center = .052 if role=='Goblin' else .006
        self.hip,self.chest,self.neck = (V((0,center,z)) for z in (.458,.545,.804))
        self.legs,self.arms = {},{}
        for sign,_,side in SIDES:
            self.legs[side] = [V((sign*.089,center,.451)),V((sign*.104,center-.054,.246)),V((sign*(.142 if self.bulky else .111),center+.019,.07))]
            self.arms[side] = [V((sign*(.196 if self.bulky else .145),center+.012,.748)),V((sign*(.267 if self.bulky else .194),center+.036,.591)),
                               V((sign*(.284 if self.bulky else .21),center-.027,.447))]
        if role=='Skeleton':
            self.arms['_R'][:2] = V(skeleton_arm.SHOULDER),V(skeleton_arm.ELBOW)
        self.names = {}
        for _,s,side in SIDES:
            p = 'R.' if side=='_L' else 'L.'
            self.names[side] = ((p+'UpperLeg',p+'DownLeg',None,p+'UpperLeg.001',p+'DownLeg.001',skeleton_arm.HAND if side=='_R' else None)
                                if role=='Skeleton' else ('UpperLeg'+s,'LowerLeg'+s,'Foot'+s,'UpperArm'+s,'LowerArm'+s,None if self.bulky else 'Fist'+s))
        self.tilt = 18. if self.bulky else 6.
        self.measure(game,weapon,height)

    def measure(self, game, weapon, height):
        """바닥에 닿는 높이를 재려고 정점과 가중치를 배열로 둔다. 장비는 손의 뼈만 따른다."""
        self.groups = groups = [g.name for g in game.vertex_groups]
        def load(obj):
            w = np.zeros((len(obj.data.vertices),len(groups)))
            for v in obj.data.vertices:
                for g in v.groups:
                    w[v.index,groups.index(obj.vertex_groups[g.group].name)] = g.weight
            return stand(obj)/height,w/w.sum(1,keepdims=True)
        self.points,self.weights = load(game)
        self.weapon,self.grip = load(weapon)
        held = groups[int(self.grip[0].argmax())]
        self.armed = next(side for side,n in self.names.items() if held in n)
        def part(names, weights=self.weights):
            return weights[:,[groups.index(n) for n in names if n in groups]].sum(1)>.5
        self.parts = {'Torso': part(('Hips','Abdomen','Torso','Spine','Skull','Clavicle_L','Clavicle_R'))}
        self.gear = {}
        for _,_,side in SIDES:
            self.parts['Leg'+side] = part(self.names[side][1:3])
            self.parts['Arm'+side] = part(self.names[side][4:])
            self.gear[side] = part([n for n in self.names[side][4:] if n],self.grip)
        self.roll = self.settle()

    def chain(self, body, turns, feet, arms, roll=0.):
        """몸통, 다리, 팔의 회전을 이어 뼈마다의 변환으로 만든다."""
        m = {'Hips': translate(body)@at(self.hip,turns['Pelvis'])}
        waist = m['Hips']@self.chest
        m['Torso'] = translate(waist)@turns['Spine'].to_matrix().to_4x4()@translate(-self.chest)
        m['Abdomen'] = translate(waist)@turns['Pelvis'].slerp(turns['Spine'],.5).to_matrix().to_4x4()@translate(-self.chest)
        m['Head'] = m['Neck'] = translate(m['Torso']@self.neck)@turns['Head'].to_matrix().to_4x4()@translate(-self.neck)
        for _,_,side in SIDES:
            thigh,shin,foot,upper,lower,hand = self.names[side]
            a,b,c = self.legs[side]
            goal,sole,pole = feet[side]
            start = m['Hips']@a
            reach = ((b-a).length+(c-b).length)*.999
            if (goal-start).length>reach:
                goal = start+(goal-start).normalized()*reach
            qa,qb = ik(start,goal,pole,b-a,c-b)
            knee = start+qa@(b-a)
            m[thigh] = translate(start)@qa.to_matrix().to_4x4()@translate(-a)
            m[shin] = translate(knee)@qb.to_matrix().to_4x4()@translate(-b)
            if foot:
                m[foot] = translate(knee+qb@(c-b))@sole.to_matrix().to_4x4()@translate(-c)
            a,b,c = self.arms[side]
            u,v = arms[side]
            start = m['Torso']@a
            qa,qb = u,v
            elbow = start+qa@(b-a)
            if side==self.armed and roll:
                qb = Quaternion((qb@(c-b)).normalized(),roll)@qb
            m[upper] = translate(start)@qa.to_matrix().to_4x4()@translate(-a)
            m[lower] = translate(elbow)@qb.to_matrix().to_4x4()@translate(-b)
            if hand:
                m[hand] = m[lower]
        return m

    def aim(self, side, u, v):
        a,b,c = self.arms[side]
        q = target(b-a,u)
        return q,target(q@(c-b),v)@q

    def hit(self, i):
        body,turns,feet = flinch(self.table,i)
        k = curve({0: 0, 2: 1, 4: 1, 9: .2, 12: 0, 13: 0},i)
        goals = {}
        for sign,_,side in SIDES:
            y,z,roll = feet['UpperLeg'+side]
            c = self.legs[side][2]
            goals[side] = c+V((sign*.24*abs(y),y,z))/100,Quaternion((1,0,0),np.radians(roll)),V((c.x*.6,-1,0))
        rest = Quaternion()
        arms = {}
        for sign,_,side in SIDES:
            # 장비를 든 팔은 바깥 위로 튕기고 빈손은 앞을 막는다.
            flung = self.aim(side,(sign*.9,.22,-.42),(sign*.62,-.5,.62)) if side==self.armed else self.aim(side,(sign*.86,.2,-.3),(sign*.55,-.62,.5))
            arms[side] = tuple(rest.slerp(q,k*(.75 if self.bulky else 1.)) for q in flung)
        return self.chain(body/100,{n: turns[n] for n in ('Pelvis','Spine','Head')},goals,arms)

    def fall(self, i, ground, roll):
        hip,knee,ankle = self.legs['_L']
        reach = (knee-hip).length+(ankle-knee).length
        body,turns,laid,arms,_ = collapse(self.table,i,hip*100,ankle*100,reach*100,self.tilt)
        into = ease(i/4)
        rest = Quaternion()
        turns = {n: rest.slerp(turns[n],into) for n in ('Pelvis','Spine','Head')}
        if self.role in ('Goblin','GoblinArcher'):
            # 귀가 넓어 고개를 옆으로 떨구면 귀가 몸을 받친다. 얼굴이 하늘을 보게 눕힌다.
            turns['Head'] = turns['Head'].slerp(turns['Spine'],ease((i-13)/6)*.9)
        body = body/100+V((0,0,ground.get('Torso',0.)))
        feet = {}
        for _,_,side in SIDES:
            goal,sole,pole = laid['UpperLeg'+side]
            feet[side] = goal/100+V((0,0,ground.get('Leg'+side,0.))),sole,pole
        m = self.chain(body,turns,feet,{side: (rest,rest) for _,_,side in SIDES})
        aimed = {}
        for _,_,side in SIDES:
            u,v = arms[side]
            a,b,c = self.arms[side]
            settle = ease((i-15)/8)
            high = (m['Torso']@a).z
            fallen = -(high-.02-ground.get('Arm'+side,0.))/((b-a).length+(c-b).length)
            u,v = (w.lerp(V((w.x,w.y,fallen)),settle) for w in (u,v))
            aimed[side] = tuple(rest.slerp(q,into) for q in self.aim(side,u,v))
        return self.chain(body,turns,feet,aimed,roll*ease((i-6)/14))

    def moved(self, m):
        shown = []
        for points,weights in ((self.points,self.weights),(self.weapon,self.grip)):
            out = np.zeros_like(points)
            for j,name in enumerate(self.groups):
                w = weights[:,j]
                mask = w>0
                if mask.any():
                    t = np.array(m[name])
                    out[mask] += w[mask,None]*(points[mask]@t[:3,:3].T+t[:3,3])
            shown.append(out)
        return shown

    def rest(self, i, roll):
        ground = {}
        for names in (('Torso',),)+(tuple(self.parts),)*6:
            body,weapon = self.moved(self.fall(i,ground,roll))
            for part in names:
                # 등의 화살통이나 옷자락은 몸에 가려지므로 조금 묻혀도 된다. 그것에 걸려 몸이 뜨지 않게 한다.
                low = np.percentile(body[self.parts[part],2],self.sink if part=='Torso' else 0)
                if part[:3]=='Arm' and self.gear[part[3:]].any():
                    low = min(low,weapon[self.gear[part[3:]],2].min())
                ground[part] = max(0.,ground.get(part,0.)-low)
        return self.fall(i,ground,roll)

    def settle(self):
        # 다 쓰러졌을 때 장비가 가장 납작하게 눕는 아래팔의 비틀림을 고른다.
        best = {}
        for roll in np.radians(np.arange(-150,151,5)):
            z = self.moved(self.fall(DEATH,{},roll))[1][:,2]
            best[roll] = np.ptp(z)+.0004*abs(np.degrees(roll))
        return min(best,key=best.get)

    def pose(self, clip, i):
        if clip!=HITS[self.role]:
            return self.rest(i,self.roll)
        m = self.hit(i)
        body,_ = self.moved(m)
        drop = translate((0,0,-body[:,2].min()))
        return {name: drop@matrix for name,matrix in m.items()}


class Giant(Humanoid):
    """트롤과 바위 거인. giants.py가 만든 골격을 쓴다. 가슴의 바위와 늘어진 머리까지 바닥 위에 눕힌다."""
    sink = .4
    def __init__(self, role, bones, game, weapon, height):
        self.role = role
        self.bulky = True
        self.table = 'VeinBreaker'
        self.hip,self.chest,self.neck = (bones[n][1] for n in ('Pelvis','Spine','Skull'))
        # 서 있을 때 이미 굽은 등의 각도
        spine = self.neck-self.chest
        self.tilt = float(np.degrees(np.arctan2(-spine.y,spine.z)))
        self.legs = {s: [bones['Thigh'+s][1],bones['Shin'+s][1],bones['Foot'+s][1]] for _,_,s in SIDES}
        self.arms = {s: [bones['UpperArm'+s][1],bones['Forearm'+s][1],bones['Hand'+s][1]] for _,_,s in SIDES}
        self.names = {s: tuple(n+s for n in ('Thigh','Shin','Foot','UpperArm','Forearm','Hand')) for _,_,s in SIDES}
        self.measure(game,weapon,height)

    def chain(self, *args):
        m = super().chain(*args)
        return {**m,'Pelvis': m['Hips'],'Spine': m['Torso'],'Skull': m['Head'],'Clavicle_L': m['Torso'],'Clavicle_R': m['Torso']}
