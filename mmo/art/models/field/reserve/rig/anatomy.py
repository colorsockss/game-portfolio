"""지역 몬스터의 관절 기준점. 가장 긴 축을 100으로 놓고 -Y를 정면으로 쓴다."""
from mathutils import Vector

SIDES = ((1, "_L"), (-1, "_R"))
YAW = {"ReefCrusher": 167, "BriarStag": 90, "Rimefang": 90, "OrbitHound": 90, "CopperCrawler": 180}

# 골반, 어깨, 팔꿈치, 손목, 손끝, 무릎, 발목, 목의 높이, 공격 종류.
PEOPLE = {
    "MillBandit": ((8,2,48),(13,2,79),(29,1,75),(40,-5,72),(47,-6,70),(10,-1,27),(14,2,6),85,"hook"),
    "MossRanger": ((8,2,47),(13,2,80),(27,3,71),(38,-1,61),(43,-4,53),(12,-5,28),(14,1,6),85,"hex"),
    "VeinBreaker": ((10,4,41),(18,6,67),(31,4,59),(40,-4,56),(48,-11,53),(14,0,24),(15,4,7),72,"hammer"),
    "DrownedCorsair": ((7,1,47),(13,4,77),(26,4,66),(35,-1,56),(40,-3,48),(10,-1,29),(12,5,7),84,"rake"),
    "ThornPrior": ((8,2,45),(15,2,77),(29,3,72),(41,-4,67),(49,-7,63),(10,-2,25),(14,2,6),84,"hammer"),
    "PetalWidow": ((5,1,53),(9,1,77),(19,-1,66),(28,-4,59),(33,-5,54),(5,-1,27),(3,1,6),84,"curse"),
    "MireOracle": ((8,12,45),(19,-1,69),(33,7,61),(43,1,39),(45,-1,23),(15,0,27),(13,18,6),70,"curse"),
    "GlacierYeti": ((12,3,42),(21,2,75),(33,2,60),(40,-5,49),(44,-10,36),(16,-5,25),(19,3,7),80,"slam"),
    "JackalGuard": ((7,3,40),(12,4,68),(24,4,66),(34,0,63),(41,-2,60),(9,0,23),(10,4,5),74,"hook"),
    "CinderGolem": ((10,2,43),(21,4,76),(31,1,57),(35,-7,41),(37,-7,32),(15,-5,24),(16,2,7),84,"slam"),
    "ZenithWarden": ((8,1,46),(16,2,77),(30,3,71),(40,-5,68),(46,-6,65),(11,-2,26),(15,1,6),82,"nova"),
}

# 목 밑과 머리의 전후·높이, 앞뒤 다리의 시작점·중간 관절·발목, 꼬리 뿌리와 끝.
BEASTS = {
    "SheafRavager": ((-23,51),(-37,47),((10,-16,39),(10,-16,19),(10,-18,5)),((10,26,42),(10,35,19),(10,34,5)),(38,51),(46,19)),
    "BriarStag": ((-22,59),(-30,65),((7,-13,43),(7,-12,24),(8,-14,4)),((8,24,43),(8,33,21),(8,31,4)),(34,51),(41,45)),
    "Rimefang": ((-24,43),(-34,46),((9,-19,35),(9,-19,18),(9,-25,5)),((10,19,36),(10,30,17),(11,26,5)),(24,40),(48,20)),
    "SlagMastiff": ((-25,47),(-38,51),((11,-19,38),(10,-18,21),(11,-23,5)),((11,24,40),(11,36,18),(12,32,5)),(30,46),(49,54)),
    "OrbitHound": ((-26,55),(-33,63),((7,-25,43),(8,-24,23),(8,-28,5)),((10,12,41),(10,23,21),(11,22,5)),(18,47),(49,28)),
    "BogDrake": ((-30,19),(-40,19),((9,-23,19),(17,-23,12),(16,-26,3)),((9,3,19),(15,6,12),(13,6,3)),(9,20),(49,21)),
}
# 등딱지 중심과 좌우 세 쌍의 다리 관절.
SHELLS = {
    "CopperCrawler": ((0,0,26), [((13,-14,24),(23,-20,24),(31,-29,6)),((14,0,21),(31,2,19),(45,4,4)),((12,12,17),(22,19,16),(30,27,4))]),
    "ScarabDrone": ((0,0,30), [((16,-21,28),(22,-30,23),(22,-45,4)),((20,-1,25),(34,2,24),(38,7,4)),((17,17,26),(30,25,28),(36,41,4))]),
    "ReefCrusher": ((0,0,31), [((16,-12,23),(29,-24,25),(32,-34,10)),((20,1,21),(37,-2,31),(48,-9,6)),((17,13,23),(34,27,28),(31,34,7))]),
}


def skeleton(key):
    bones = {}
    legs = []

    def add(name, parent, head, tail, radius):
        bones[name] = (parent, Vector(head), Vector(tail), radius)

    def limbs(label, parent, joints, pole, phase, toe):
        for sign, side in SIDES:
            hip, knee, ankle = [Vector((sign*x,y,z)) for x,y,z in joints]
            # 네발 원본에서 서로 다른 위치에 디딘 발은 좌우 대칭으로 복제하지 않는다.
            if key == "BriarStag" and label == "Hind":
                knee.y += sign * 3
                ankle.y += sign * 6
            if key == "SheafRavager" and label == "Front":
                knee.y -= sign * 2
                ankle.y -= sign * 3
                ankle.x -= 2
            if key == "ReefCrusher" and sign < 0:
                # 왼쪽과 오른쪽의 보행 다리가 각각 다른 위치에 뻗어 있다.
                knee, ankle = [Vector(v) for v in (
                    ((-33,-12,28),(-47,-16,6)),
                    ((-33,10,26),(-42,11,8)),
                    ((-23,25,22),(-19,30,11))
                )[int(label)]]
            name = label + side
            a,b,c = ("Upper"+name, "Lower"+name, "Foot"+name)
            add(a, parent, hip, knee, 0.96)
            add(b, a, knee, ankle, 1)
            add(c, b, ankle, ankle + Vector((sign*toe[0],toe[1],toe[2])), 1.1)
            legs.append((a,b,c,Vector((sign*pole[0],pole[1],pole[2])), (phase + (sign<0)*.5)%1))

    add("Root", None, (0,0,0), (0,0,5), 0)
    if key in PEOPLE:
        hip, shoulder, elbow, wrist, tip, knee, ankle, neck, style = PEOPLE[key]
        pelvis = (0,hip[1],hip[2])
        waist = (0,hip[1],hip[2]+10)
        apex = (0,-1,neck)
        add("Pelvis","Root",pelvis,waist,1.32)
        add("Spine","Pelvis",waist,apex,1.22)
        add("Head","Spine",apex,(0,-7 if key=="MireOracle" else -3,neck+11),1.25)
        limbs("Leg","Pelvis",(hip,knee,ankle),(0,-1,0),0,(1,-9,-4))
        for sign,side in SIDES:
            s,e,w,t = [(sign*x,y,z) for x,y,z in (shoulder,elbow,wrist,tip)]
            add("Clavicle"+side,"Spine",(0,shoulder[1],shoulder[2]-2),s,1.28)
            add("Arm"+side,"Clavicle"+side,s,e,1)
            add("Forearm"+side,"Arm"+side,e,w,1)
            add("Hand"+side,"Forearm"+side,w,t,1.08)
    elif key in BEASTS:
        neck, head, front, rear, tail, end = BEASTS[key]
        back = (0,rear[0][1],rear[0][2])
        shoulder = (0,front[0][1],front[0][2])
        add("Pelvis","Root",back,(0,*tail),1.08)
        add("Spine","Pelvis",back,shoulder,1.22)
        add("Neck","Spine",shoulder,(0,*neck),1.18)
        add("Head","Neck",(0,*neck),(0,*head),1.35)
        limbs("Front","Spine",front,(.55,1,0),0,(0,-7,-3))
        limbs("Hind","Pelvis",rear,(.48,1,0),.5,(0,-7,-3))
        mid = ((tail[0]+end[0])/2,(tail[1]+end[1])/2)
        add("Tail","Pelvis",(0,*tail),(0,*mid),.94)
        add("Tip","Tail",(0,*mid),(0,*end),.94)
    else:
        center, segments = SHELLS[key]
        add("Body","Root",center,(0,19,center[2]-4),1.3)
        add("Face","Body",center,(0,-20,center[2]+1),1.2)
        for i,j in enumerate(segments):
            limbs(str(i),"Body",j,(1,(i-1)*.4,1),i*.5,(4,(i-1)*3,-4))
        for s,side in SIDES:
            if key=="ReefCrusher":
                add("Pincer"+side,"Body",(17*s,-9,33),(31*s,-19,49),1.14)
                add("Grip"+side,"Pincer"+side,(31*s,-19,49),(17*s,-29,56),1.1)
            elif key=="CopperCrawler":
                add("Jaw"+side,"Face",(7*s,-13,41),(14*s,-34,60),1.22)
            else:
                add("Wing"+side,"Body",(13*s,-14,40),(30*s,35,62),1.32)
    return bones, legs
