"""고블린 궁수의 초승달 장식과 손동작. 좌표 단위는 캐릭터 키의 배수다."""
import math

import gear
import numpy as np
from mathutils import Vector as V, Matrix
from giants import rotate, smooth, translate

LEFT = V((.204, -.036, .359))
RIGHT = V((-.205, -.039, .36))
CARRY = rotate(1.44, .55, -.85)
MIDDLE = V((0, .132, 0))


def equip(arm,height,folder):
    return gear.equip(arm,height,folder,'Moonleaf',('Fist.L','Fist.L_end','Fist.R_end'),
                      LEFT,CARRY,design,spark_origin=RIGHT)


def design(strip):
    strip([(-.088,0,.016,.016),(.088,0,.016,.016)],8,3)
    for s in (1,-1):
        strip([(.065,0,.019,.018),(.094,-.015,.018,.022),(.13,-.035,.017,.026),
               (.17,-.043,.014,.022),(.21,-.041,.013,.019),(.255,-.023,.012,.017),
               (.302,.014,.011,.014),(.34,.062,.01,.012),(.37,.108,.009,.01),
               (.395,.13,.008,.009),(.416,.127,.007,.01)],6,0,s)
        strip([(.059,0,.021,.021),(.087,-.01,.021,.024)],5,1,s)
        strip([(.095,-.019,.021,.024),(.132,-.047,.027,.038),(.17,-.06,.021,.027),
               (.224,-.083,.003,.003)],6,1,s)
        strip([(.108,-.047,.01,.02),(.135,-.059,.032,.031),(.17,-.069,.004,.009)],4,2,s)
        strip([(.173,-.044,.014,.024),(.205,-.043,.014,.022)],5,1,s)
        strip([(.374,.113,.012,.014),(.401,.132,.013,.016),(.422,.124,.009,.012),
               (.449,.087,.002,.002)],5,5,s)
        strip([(.369,.106,.012,.015),(.383,.124,.014,.014)],5,1,s)
    strip([(-.401,.132,.0028,.0028),(0,MIDDLE.y,.0033,.0033),(.401,.132,.0028,.0028)],4,4,ribbon=True)
    # 오른손 안에 숨겨진 빛 조각은 발사 직전에만 길어진다.
    strip([(0,0,.00042,.00042),(.019,0,.00047,.00047),(.022,0,.00012,.00012)],4,4,spark=True)


def phase(u):
    frame = u*27
    aim = smooth(frame/6.7)*(1-smooth((frame-13)/13))
    draw = smooth((frame-4)/4)*(1-smooth((frame-8)/2))
    release = smooth((frame-8)/3)*(1-smooth((frame-12)/10))
    settle = smooth((frame-9)/4)*(1-smooth((frame-13)/8))
    return aim,draw,release,settle


def pose(m,u,hit):
    # 진행 방향은 -Y. 두 손의 목표와 팔꿈치 곡선을 분리해 가슴을 관통하지 않게 한다.
    t = u*math.tau
    if hit:
        aim,draw,release,settle = phase(u)
        bob = math.sin(math.pi*aim)
        grip = LEFT.lerp(V((-.014,-.482,.734)),aim)
        grip += V((.095*bob,-.146*bob+.038*settle,.06*bob-.022*settle))
        raised = rotate(.07*settle,.12,0)@CARRY.inverted()
        rot = Matrix.Identity(4).lerp(raised,aim)
        pull = RIGHT.lerp(V((.016,-.171,.751)),aim)
        pull += V((-.061*bob-.092*release,-.194*bob-.156*(aim-draw)+.24*release,.109*bob+.014*release))
        other = rotate(-1.21*aim+.23*settle,.22*aim,.23*aim+.49*release)
    else:
        aim = release = 0.
        grip = LEFT+V((.102,-.109+.059*math.cos(t),-.014-.04*math.cos(t*2)))
        rot = rotate(-.25-.08*math.cos(t),.13,.37)
        pull = RIGHT+V((-.065,-.084-.16*math.cos(t),-.006+.052*math.cos(t)))
        other = rotate(-.32-.61*math.cos(t),.1,.15)
    for sign,side,base,goal,r in [(1,'.L',LEFT,grip,rot),(-1,'.R',RIGHT,pull,other)]:
        shoulder = V((sign*.154,.025,.704))
        elbow = V((sign*.193,.043,.596))
        wrist = V((sign*.216,.001,.46))
        a = m['Torso']@shoulder
        c = goal+r@(wrist-base)
        axis = (c-a).normalized()
        l1,l2 = (elbow-shoulder).length,(wrist-elbow).length
        length = min((a-c).length,l1+l2-.0001)
        c = a+axis*length
        hand = translate(c)@r@translate(-wrist)
        # 대기 자세와 이어질 때 팔꿈치의 방향이 뒤집히지 않도록 한다.
        pole = V((sign*.47,.92,-.52))
        if sign<0:
            pole = pole.lerp(V((-.7,1.,.53)),aim)
        bend = (pole-axis*axis.dot(pole)).normalized()
        along = (length*length+l1*l1-l2*l2)/(2*length)
        b = a+axis*along+bend*math.sqrt(max(0,l1*l1-along*along))
        for key,src,dst,v,w in [('UpperArm',shoulder,a,elbow,b),('LowerArm',elbow,b,wrist,c)]:
            spin = (v-src).rotation_difference(w-dst).to_matrix().to_4x4()
            m[key+side] = translate(dst)@spin@translate(-src)
        m['Fist'+side] = hand
    left = m['Fist.L']
    middle = LEFT+CARRY@MIDDLE
    contact = left@middle
    link = 0.
    if hit:
        frame = u*27
        link = smooth((frame-4)/2)*(1-smooth((frame-8.5)/.5))
        # 시위가 돌아와도 빛 화살이 활의 정면을 벗어나지 않도록 같은 기준점을 쓴다.
        guide = left@(LEFT+CARRY@V((-.022,0,.033)))
        contact = contact.lerp(guide+left.to_3x3()@(CARRY@MIDDLE),aim)
        contact = contact.lerp(m['Fist.R']@RIGHT,link)
        contact.y += .022*math.sin((frame-9)*2.5)*math.exp(-.63*(frame-9)) if frame>9 else 0.
    m['Fist.L_end'] = translate(contact-left@middle)@left

    if link:
        direction = guide-contact
        spin = V((0,0,1)).rotation_difference(direction).to_matrix().to_4x4()
        size = 1+link*((direction.length+.085)/.022-1)
        m['Fist.R_end'] = translate(contact)@spin@Matrix.Scale(size,4)@translate(-RIGHT)
    else:
        m['Fist.R_end'] = m['Fist.R']


def grasp(coords,weights,height):
    # 손목 아래만 바꾸고 굽힌 손가락의 법선도 함께 돌린다.
    normals = np.tile(np.eye(3),(len(coords),1,1))
    for i,(p,row) in enumerate(zip(coords,weights)):
        x,y,z = p/height
        if row.get('Fist.L',0)>.45 and z<.44:
            blend = smooth((.44-z)/.072)
            thumb = smooth((.207-x)/.024)*smooth((-.044-y)/.034)
            curl = max(0.,(.367-z)*39)*(1-thumb)
            r = .029+(x-.223)*.66
            tip = V((r*math.cos(curl),y+.036,max(0.,z-.367)-r*math.sin(curl)))
            tip = tip.lerp(V((x-.21,y+.055,z-.347)),thumb)
            turn = rotate(.11,0,-.79)
            point = LEFT+turn@tip
            p[:] = (1-blend)*p+blend*height*np.array(point)
            normals[i] = np.array(Matrix.Identity(4).lerp(turn@rotate(y=curl),blend).to_3x3())
        elif row.get('Fist.R',0)>.45:
            f = smooth((.365-z)/.084)
            p[0] += height*f*.041
            p[2] += height*f*.03
            normals[i] = np.array(rotate(y=-1.12*f).to_3x3())
    return normals
