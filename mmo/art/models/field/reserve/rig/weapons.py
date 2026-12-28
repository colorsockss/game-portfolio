"""지역별 한손 장비. 오른손의 쥐는 축에 맞추고 실제 공격 자세에서 잔상을 추출한다."""
import json
from math import pi, tau, radians, cos, sin
from pathlib import Path
import sys

import bpy
import numpy as np
from mathutils import Vector as V, Matrix

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "cast/tripo"))
import gear
import trails
from armament import BLADES, paint

WEAPONS = json.loads((HERE/"weapons.json").read_text())

# 펼친 원본 손바닥의 중앙과 손가락이 향하는 방향. 손등은 세 번째 벡터로 결정된다.
PALM = {
    "MillBandit": ((-43.6,-5.4,72.2),(-1,-.12,-.28)),
    "MossRanger": ((-41.1,-2.8,57.5),(-.5,-.13,-1)),
    "VeinBreaker": ((-44.2,-8,56.4),(-.8,-.9,-.45)),
    "DrownedCorsair": ((-37.3,-2.1,53),(-.7,-.33,-1)),
    "ThornPrior": ((-45.2,-4.1,64.1),(-1,-.16,-.47)),
    "PetalWidow": ((-30.1,-5.1,57.5),(-1,-.12,-.62)),
    "MireOracle": ((-44.6,-.6,32.8),(-.14,-.04,-1)),
    "GlacierYeti": ((-43,-7.5,43),(-.22,-.46,-1)),
    "JackalGuard": ((-37.1,-.35,63.7),(-1,-.19,-.4)),
    "CinderGolem": ((-37.8,-5.7,36.9),(-.08,-.29,-1)),
    "ZenithWarden": ((-43.2,-2,66.8),(-1,-.12,-.32))
}
CASTERS = {"PetalWidow","MireOracle"}


def axes(direction, thumb):
    y = V(direction).normalized()
    x = y.cross(V(thumb)).normalized()
    return Matrix((x, y, x.cross(y))).transposed()


def grip(key):
    center, d = PALM[key]
    from anatomy import PEOPLE
    elbow, wrist = PEOPLE[key][2:4]
    axis = V(wrist)-V(elbow)
    axis.x *= -1
    cant = 29 if key in BLADES else 17 if key in CASTERS else 26
    basis = axes(axis,(0,-1,0)) @ Matrix.Rotation(radians(-cant),3,'X')
    spec = WEAPONS[key]
    return V(center) - basis.col[0]*(spec["radius"]*1.32), basis


def close_hand(key, pts, weights, bones):
    # 손바닥에서 먼 부분일수록 자루 둘레로 말아 쥔다. 손목 쪽의 피부 가중치는 유지한다.
    p, basis = grip(key)
    radius = WEAPONS[key]["radius"]
    idx = list(bones).index("Hand_R")
    local = (pts-np.array(p)) @ np.array(basis)
    x,y,z = local.T.copy()
    mask = (np.abs(z)<radius*4.9) & (abs(x)<radius*4.8) & (y>-2.1*radius) & (y<radius*8)
    mask &= (pts[:,0] < -29) & (weights[:,idx]>.015)
    k = np.clip((y/radius+1.95)*.74,0.,1.)*mask
    k = k*k*(3.-2.*k)
    curl = np.clip((y/radius+.02)*.76, 0., 3.56)
    thumb = np.clip((z/radius-1.45)/1.2, 0., 1.) * np.clip(1.-abs(y/radius-.4)*.41,0,1)
    curl *= 1.-.73*thumb
    dist = radius*np.clip(1.64+.61*(x/radius-1.32),1.,2.65)
    local[:,0] = dist*np.cos(curl)
    local[:,1] = dist*np.sin(curl)+np.minimum(0.,y)
    local[:,2] = z*(1.-.2*thumb)
    pts += k[:,None]*(local@np.array(basis).T+np.array(p)-pts)
    weights *= (1.-k[:,None])
    weights[:,idx] += k
    if mask.sum() < 10:
        raise RuntimeError(f"Insufficient palm samples: {key}")


def forge(key, strip):
    # 세로축은 자루, +Y는 날과 타격면이다. 길이는 캐릭터 기준 크기 100에 대한 비율이다.
    spec = WEAPONS[key]
    r, h = spec["radius"], spec["length"]
    bottom = -19 if key in CASTERS else (-13 if r>1.6 else -10)
    def ring(z, width, rad, color=1):
        strip([(z-width,0,.87*rad,.87*rad),(z-.57*width,0,rad,rad),
               (z+.57*width,0,rad,rad),(z+width,0,.87*rad,.87*rad)],8,color)
    def gem(z, a, color=2, center=0):
        strip([(z-1.27*a,center,.14*a,.14*a),(z-.24*a,center,a,a),
               (z+.46*a,center,.87*a,.87*a),(z+1.39*a,center,.06*a,.06*a)],6,color)
    def flourish(rows, color, angle=0, n=5):
        strip(rows,n,color,rotation=Matrix.Rotation(angle,3,'Z'))
    def cross(rows,z,n=8,color=0):
        strip(rows,n,color,rotation=Matrix.Rotation(-pi/2,3,'X'),offset=(0,0,z),angle=pi/n)
    strip([(bottom,0,1.21*r,1.21*r),(-6,0,r,r),(6,0,r,r),(9,0,1.27*r,1.27*r)],9,3)
    ring(bottom+1.1,1,1.56*r)
    gem(bottom-.85,1.33*r,5)
    ring(7.6,1,1.48*r)
    if key in BLADES:
        # 휘어진 중심선에 맞춰 양쪽 경사면과 혈조를 함께 그린다.
        line = {
            "MillBandit":[(8,0,2),(14,0,3.2),(29,0,3.7),(39,-1,4.8),(43,-2.6,3),(47,-6,.13)],
            "MossRanger":[(8,0,1.5),(21,0,2),(30,-2,3.8),(37,0,5),(41,4.8,4.2),(44,11,2.4),(43.5,17,.14)],
            "DrownedCorsair":[(8,0,2),(15,0,2.4),(28,-1,2.7),(42,-4,3.6),(47,-7,2.5),(51,-12,.11)],
            "JackalGuard":[(8,0,2.1),(22,0,2.2),(26,-1,3.7),(32,-6,4.4),(40,-7,4.8),(46,-5.2,3.3),(51,2,.17)],
            "ZenithWarden":[(8,0,2.4),(15,0,5.1),(19,0,3.7),(39,0,3.3),(47,0,4.1),(58,0,.15)]
        }[key]
        strip([(z,y,min(1.22,w*.4),w) for z,y,w in line],6,0,angle=pi/2)
        strip([(z,y-w*.24,min(1.29,.46*w),.18*w) for z,y,w in line[:-1]],6,1 if key!="ZenithWarden" else 2)
        for angle in (0,pi):
            span=10 if key=="ZenithWarden" else 6
            flourish([(7,0,1.5,2),(8,span*.45,1.8,span*.64),(10,span,1.4,1.8),
                      (14 if key=="ZenithWarden" else 11,1.3*span,.2,.25)],1,angle)
        if key=="DrownedCorsair":
            strip([(-8,0,.75,.9),(-6,5,.9,1.1),(-3,7,.9,1),(5,8,2.2,1.5),(9,6,3,2)],6,1)
        if key in ("MossRanger","ZenithWarden"):
            for j in range(3):
                z=13+4*j
                strip([(z,0,.75,1.25),(z+1,-4.3,1,1.62),(z+3.6,-7.3,.1,.1)],5,1)
        gem(9,2.55)
        return
    strip([(6,0,r,r),(11,0,r*1.22,r*1.22),(h-13,0,r*.96,r*.96),(h-5,0,r*1.52,r*1.52)],9,5)
    ring(h-14,1.3,1.64*r)
    if key=="VeinBreaker":
        cross([(-19,4,.24,.24),(-11,1.5,2.2,2.5),(-4,0,3.4,3.1),(4,0,3.4,3.1),
               (12,1.3,2.6,2.1),(19,3.7,4.2,.42)],h-5,8)
        ring(h-5,4.7,5)
        gem(h-1,2.6)
    elif key=="CinderGolem":
        cross([(-12,0,6,6),(-11,0,7,7),(-8,0,7,7),(-6,0,5.6,5.6),
               (6,0,5.6,5.6),(8,0,7,7),(11,0,7,7),(12,0,6,6)],h-7)
        for y in (-8,8):
            cross([(y-.8,0,7.2,7.2),(y+.8,0,7.2,7.2)],h-7,8,2)
        ring(h-7,6.7,6.45)
        gem(h-.6,2.15)
    elif key=="GlacierYeti":
        strip([(h-23,0,3.5,4),(h-16,0,5,5),(h-6,0,6.4,7),(h,0,4,4)],8,0)
        for j in range(6):
            z=h+4*sin(5*j)
            flourish([(h-18,2,2,2),(h-9,5,3.5,3.6),(z-4,6,3,3),(z+4,8,.14,.15)],2 if j%2 else 4,j*tau/6)
        ring(h-17,2,5.7)
    elif key=="ThornPrior":
        gem(h-8,6.8)
        for j in range(6):
            flourish([(h-16,0,1,1),(h-12,4,1.4,3.4),(h-8,6,1.75,4),
                      (h-5,5.7,1.22,2.1),(h+1,8,.18,.1)],0 if j%2 else 1,j*tau/6)
        ring(h-17,1,2.8)
    else:
        # 지팡이 가운데 보석은 초승달 또는 갈라지는 나뭇가지 사이에 고정한다.
        count = 2 if key=="PetalWidow" else 4
        for j in range(count):
            flourish([(h-20,0,1.5,1.7),(h-15,3.7,1.6,2.4),(h-10,7,1.7,1.8),
                      (h-5,7,1.5,1.5),(h,4.7,1.1,1.05),(h+3,2.5,.1,.12)],
                     1 if count==2 else 5, j*tau/count+.54)
        gem(h-8,4.75)
        ring(h-18,1.9,2.8)
        for j in range(3):
            flourish([(h-23,1,.4,.6),(h-16,4,.8,1.05),(h-13,7,.12,.08)],1,j*tau/3)


def assemble(key, arm, mesh, folder, scale):
    spec = WEAPONS[key]
    point, basis = grip(key)
    # 무기 전체에 손 본의 가중치 1을 부여한다. 손목에서 한 번만 변환한다.
    obj = gear.equip(arm,scale,folder,spec["name"],("Hand_R",),point,basis,
                     lambda strip: forge(key,strip),layers=paint(key,spec))
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    mesh.select_set(True)
    bpy.context.view_layer.objects.active=mesh
    bpy.ops.object.join()
    arm.select_set(True)
    assert len(mesh.data.materials)==2


# 베기 평면의 기울기, 준비·접촉·마무리에서 무기가 정면과 이루는 각, 타격 후 정점 프레임.
SWINGS = {
    "MillBandit": (39,125,7,-45,13),
    "MossRanger": (21,113,11,-61,12),
    "VeinBreaker": (76,143,16,-18,12),
    "DrownedCorsair": (12,106,5,-63,13),
    "ThornPrior": (58,138,14,-28,12),
    "PetalWidow": (53,113,34,11,11),
    "MireOracle": (73,119,41,19,11),
    "GlacierYeti": (65,144,17,-22,12),
    "JackalGuard": (27,118,12,-56,13),
    "CinderGolem": (78,135,19,-20,12),
    "ZenithWarden": (49,142,13,-39,13),
}


def lay(key, along, shaft, tilt=0.):
    """쓰러지는 손의 회전. 자루가 shaft를 향하고 손가락 쪽은 아래팔을 따른다. tilt만큼 자루 끝을 바닥으로 기울인다."""
    z=V(shaft).normalized()
    side=V((z.y,-z.x,0))
    if side.length>.01:
        z=Matrix.Rotation(-tilt,3,side.normalized())@z
    y=(V(along)-z*z.dot(V(along))).normalized()
    return (Matrix((y.cross(z),y,z)).transposed()@grip(key)[1].transposed()).to_quaternion()


def armed_pose(key, bones, poses, clip, frame, count, swing, breathe, hit):
    """세 축이 함께 움직이게 한다. 베는 면의 접선이 날이고 반지름 방향이 자루다."""
    from motion import ease, rot, target
    heavy = key in ("MireOracle","GlacierYeti","CinderGolem","VeinBreaker")
    caster = key in CASTERS
    blade = key in BLADES
    tilt, load, touch, finish, through = SWINGS[key]
    plane = V((-cos(radians(tilt)),0,sin(radians(tilt))))
    forward = V((0,-1,0))
    def ray(deg):
        return forward*cos(radians(deg))+plane*sin(radians(deg))

    _, rest = grip(key)
    arm = bones["Arm_R"]
    fore = bones["Forearm_R"]
    bind = arm[2]-arm[1]
    bind_fore = fore[2]-fore[1]

    def set_arm(u,v,basis):
        up = target(bind,V(u))
        hand = (basis @ rest.transposed()).to_quaternion()
        arc = target(hand@bind_fore,V(v))
        if arc.angle > radians(28):
            arc = arc.slerp(type(arc)(), 1-radians(28)/arc.angle)
        lower = arc @ hand
        return up,lower,hand

    # 큰 각도 이동에서도 손목이 반전되지 않게 전완의 비틀림을 손과 함께 분배한다.
    d = V((-.13,-1.,-.58 if not heavy else -.49)).normalized()
    if caster:
        d = V((-.18,-1.,.05)).normalized()
    z = V((-.19,-.1,1))
    ready = axes(d,z)
    ready = ready @ Matrix.Rotation(radians(-24 if blade else -15),3,'X')
    # 아래팔이 흔들리는 보폭은 장비의 길이에 따라 줄인다.
    # 맞으면 무기를 든 팔이 바깥 위로 튕겨 나간다.
    drift = rot(8*swing+1.8*breathe-38*hit,14*hit,-3*swing-34*hit)
    ready = drift.to_matrix() @ ready
    guard = set_arm((-.58 if heavy else -.39,.04-.31*swing,-1) if not hit else V((-.58 if heavy else -.39,.04,-1)).lerp(V((-.9,.25,-.5)),hit),
                    drift@d,ready)

    def mix(a,b,t):
        return tuple(q.slerp(r,t) for q,r in zip(a,b))

    def reach(a,b,phi):
        # 손잡이 쪽 손목이 과하게 꺾이지 않도록 전완도 같은 원호를 따른다.
        axis = ray(phi)
        tangent = ray(phi-90)
        basis = Matrix((tangent.cross(axis),tangent,axis)).transposed()
        # 준비 때 팔꿈치를 바깥에 두고, 타격 순간에는 어깨 폭만큼 안으로 모은다.
        across = ease((load-phi)/(load-touch))
        upper = ray(a) + V((-.35+.67*across,0,-.19*across))
        lower = ray(b) + V((-.12+.32*across,0,0))
        return set_arm(upper, lower, basis)

    current = guard
    if clip=="Attack" and not caster:
        # 빈손은 반대편으로 균형을 잡고 타격할 때 몸 옆으로 회수한다.
        t=ease(frame/5)*(1-ease((frame-5)/6))
        w=ease((frame-4)/6)*(1-ease((frame-12)/11))
        upper=bones["Arm_L"][2]-bones["Arm_L"][1]
        lower=bones["Forearm_L"][2]-bones["Forearm_L"][1]
        a=target(upper,(.45+.27*w,-.52*t+.56*w,-1+.42*t))
        b=target(a@lower,(.06-.62*t+.45*w,-1+.54*w,-.52+.75*t-.42*w))@a
        recovery=ease(frame/4)*(1-ease((frame-13)/(count-13)))
        for label,q in (("Arm_L",a),("Forearm_L",b),("Hand_L",b)):
            poses[label]=poses[label].slerp(q,recovery)
    if clip=="Attack":
        a = 110 if not caster else 76
        wind = reach(a,load-58,load)
        if frame<=5:
            current=mix(guard,wind,ease(frame/5))
        elif frame<=through:
            # 9프레임(300 ms)에 서버의 공격 판정이 난다. 이후에도 감속하며 날을 통과시킨다.
            if frame<=9:
                x=(frame-5)/4
                t=x*x*(1.76-.76*x)
                phi=load+(touch-load)*t
                upper=a+(3-a)*t
                lower=load-58+(-24-load+58)*t
            else:
                x=(frame-9)/(through-9)
                t=1-(1-x)**3
                phi=touch+(finish-touch)*t
                upper=3-23*t
                lower=-24+(-38 if not blade else -49)*t
            current=reach(upper,lower,phi)
        else:
            end=reach(-20,-62 if not blade else -73,finish)
            current=mix(end,guard,ease((frame-through)/(count-through)))
    for name,q in zip(("Arm_R","Forearm_R","Hand_R"),current):
        poses[name]=q


def bake_trail(key, mesh, arm, attack, folder, first, scale):
    # 보간된 실제 손 본으로 장비의 정점을 옮긴다. 캐릭터와 동일한 원점·센티미터 단위이다.
    config = WEAPONS[key]
    arm.animation_data.action=attack
    coords = np.array([v.co[:] for v in mesh.data.vertices[first:]])
    anchor, basis = grip(key)
    local = (coords/scale-np.array(anchor))@np.array(basis)
    assert len(local)>80
    h=config["length"]
    def mean(mask):
        assert mask.any(), key
        return coords[mask].mean(0)
    y,z = local[:,1],local[:,2]
    if key in BLADES:
        root = mean((z>9)&(z<h*.56))
        tip = mean(y>y.max()-.8) if key=="MossRanger" else mean(z>z.max()-.28)
        pairs = [(root,tip)]
    elif key in ("VeinBreaker","CinderGolem"):
        pairs=[]
        for s in (-1,1):
            cap = coords[y*s>max(y*s)-1.2]
            mid=cap.mean(0)
            extent=config['radius']*(2.85 if key=="CinderGolem" else 2.15)
            side=np.array(basis.col[0])*scale*extent
            pairs.append((mid-side,mid+side))
            long=np.array(basis.col[2])*scale*extent*.85
            pairs.append((mid-long,mid+long))
    else:
        stem = mean((z>h-20)&(z<h-10))
        top = mean(z>z.max()-2.0)
        center=stem*.4+top*.6
        side=np.array(basis.col[0])*scale*(4.8 if key in CASTERS else 6.2)
        pairs=[(stem,top),(center-side,center+side)]
    scene=bpy.context.scene
    bone=arm.pose.bones["Hand_R"]
    inverse=bone.bone.matrix_local.inverted()
    points,faces,uvs=[],[],[]
    stride=2*len(pairs)
    steps=4
    segments=(config["end"]-config["start"])*steps
    for j in range(segments+1):
        t=config["start"]+j/steps
        scene.frame_set(1+int(t),subframe=t-int(t))
        delta=bone.matrix @ inverse
        for a,b in pairs:
            k=len(points)
            points.extend([delta@V(a),delta@V(b)])
            if j:
                faces.append((k-stride,k,k+1,k+1-stride))
                u,v=(j-1)/segments,j/segments
                uvs.extend([(u,1),(v,1),(v,0),(u,0)])
    trails.save_mesh(folder,config["name"]+"Trail",points,faces,uvs)
    arm.animation_data.action=bpy.data.actions[key+"_Idle"]
    scene.frame_set(1)
