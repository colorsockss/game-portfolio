"""청록 목걸이를 단 고등어 무늬 고양이. 길이와 관절 위치는 cm 단위다."""
from math import cos, sin, pi, sqrt, tau

import numpy as np
from mathutils import Quaternion, Vector

from forms import add, parts, roundel, section, shell, sides, span, sweep

durations={"Idle":108,"Walk":10}
tail=[(0,17,26),(0,23,27),(0,29,28),(0,35,30),(0,40,33),(0,43,38),(0,44,43),(0,43,46)]
bones={
    "Root":(None,(0,0,0),(0,0,6)),
    "Pelvis":("Root",(0,13,24),(0,4,24)),
    "Spine":("Pelvis",(0,4,24),(0,-7,24)),
    "Chest":("Spine",(0,-7,24),(0,-14,26)),
    "Neck":("Chest",(0,-14,26),(0,-21,33)),
    "Head":("Neck",(0,-21,33),(0,-29,37)),
    "Bell":("Neck",(0,-23.5,28.3),(0,-24,25)),
}
for i,(start,end) in enumerate(zip(tail,tail[1:])):
    bones[f"Tail{i}"]=("Pelvis" if not i else f"Tail{i-1}",start,end)
legs=[]
for s in sides:
    side="_L" if s==1 else "_R"
    bones["Ear"+side]=("Head",(s*5,-24,40),(s*7,-23,47))
    for front in (True,False):
        label=("Front" if front else "Hind")+side
        plan=[(-14,24),(-9.2,14.7),(-14,4.1),(-14.7,2.5),(-18,2)] if front else [(13,25.2),(6.4,16.2),(15.2,10.1),(13,2.5),(10,2)]
        pts=[(s*(4.85 if front else 5.15),y,z) for y,z in plan]
        chain=[prefix+label for prefix in ("Upper","Lower","Ankle","Foot")]
        parent="Chest" if front else "Pelvis"
        for k,start,end in zip(chain,pts,pts[1:]):
            bones[k]=(parent,start,end)
            parent=k
        legs.append((chain,front,s,pts))


def smooth(x):
    t=np.clip(x,0,1)
    return t*t*(3-2*t)


def pelage(zone):
    def paint(g,u,v,rgb,relief,rough,shine,strength):
        x,y,z=np.moveaxis(g,2,0)
        a=np.abs(x)
        # 가는 털은 결을 따라서, 폭이 넓은 줄무늬는 몸통 좌표에서 부위 사이를 잇는다.
        stroke=u*31+2.6*np.sin(4*u+3*v)+.73*np.sin(9*u-v*9)
        tuft=np.sin(stroke+.73*np.cos(stroke*.21+v*29))*np.cos(9*u-v*19)
        hair=tuft+.65*np.cos(u*61+11*v+np.sin(stroke*.34+v*22))+.27*np.sin(88*u-21*v)
        cloud=.43*np.sin(.52*y+.75*z)+.41*np.cos(.81*y-.46*z)+.16*np.sin(1.3*x+z)
        wave=1.139*y+.56*z+.0084*(z-22)**2+1.17*np.sin(.39*a+.46*z)+.25*cloud+.24*hair
        ribbon=np.cos(wave)+.31*np.cos(1.51*wave+cloud)+.23*cloud
        stripe=smooth((ribbon-.23)*1.31)*smooth((z-16+.92*cloud)*.123)*.81
        white=smooth((21.86-z+.46*cloud+.32*hair)*.34)*.82
        if zone=="head":
            cheek=2.05*(z-.23*y)+.7*np.cos(.76*y-1.4)+.23*hair
            stripe=smooth((np.cos(cheek)-.08)*1.38)*smooth((a-3.6)*.61)
            stripe=np.maximum(stripe,smooth((np.cos(a*2.32+.39*(z-38)+.42*np.sin(z)+.26*hair)-.16)*1.58)*smooth((z-37)*.69))
            white=smooth((36.05-z+.28*hair)*.61)*.88+smooth(1.24-a+.12*(z-36)+.23*hair)*smooth(40-z)*.59
            lid=np.exp(-((a-3.45)/2.13)**2-((z-37.26-.19*(a-3.45))/1.36)**2)*smooth(-y-27)
            stripe=np.maximum(stripe,1.22*lid)
            white+=.72*np.exp(-((a-3.25)/1.69)**2-((z-38.86-.08*a)/.57)**2)*smooth(-y-27)
        elif zone=="leg":
            band=smooth((np.cos(z*1.86+.9*np.cos(.73*a)+.45*cloud+.23*hair)-.32)*1.24)
            stripe+=band*.52*smooth((17-z)*.27)*smooth((z-6.4)*.31)
            white=.19+.77*smooth((8.43-z+.5*np.sin(3*u)+.34*hair)*.35)-.19*smooth((z-12)*.13)
        elif zone=="tail":
            stripe=smooth((np.cos(v*49+1.8*np.sin(v*12)+.33*np.sin(u*3+v*7)+.29*hair)+.13*cloud-.06)*1.23)
            white=.09+.85*smooth((v-.907+.012*hair)*17)
        elif zone=="bib":
            white=.61+.33*smooth((-y-19)*.72)
        elif zone=="throat":
            white=smooth((-y-19)*.61)*smooth((4.7-a)*.7)
        elif zone=="ear":
            d=np.cos(u)*np.sin(pi*v)
            stripe=.34+.49*smooth(.5-3*d)
            white=smooth((d-.52)*2.99+.26*hair)*.47
        elif zone=="cream":
            white=.93
        warm=np.array([.687,.418,.204])
        chestnut=np.array([.323,.166,.075])
        cream=np.array([.831,.752,.611])
        ink=warm+(chestnut-warm)*stripe[...,None]
        rgb[:]=ink+(cream-ink)*np.expand_dims(np.minimum(white,1.),-1)
        if zone=="ear":
            blush=smooth((d-.49)*2.78+.17*hair)
            rgb[:]+=(np.array([.64,.358,.284])-rgb)*blush[...,None]
        relief[:]=relief*.21+.006*hair
        rough[:]=.715+.048*hair
        strength[:]=1+(strength-1)*.24+.106*hair+.064*cloud
    parts[-1].paint=paint


def torso():
    rings=[(20.9,25.7,1.4,1.5),(18.6,24.3,6.0,6.7),(13,23.9,6.91,8.35),
           (6,23,6.1,7.27),(-1,22.7,6.21,7.62),(-8,22.9,7.21,8.71),
           (-13.6,23.8,6.85,8.45),(-17.5,24.9,6.4,7.4),(-20.1,25.9,4.2,5.1),(-21.5,27,1.2,1.9)]
    def trunk(u,v):
        y,z,w,h=[section(v,a) for a in zip(*rings)]
        w*=1-.18*np.maximum(-np.cos(u),0)
        return np.stack([-w*np.sin(u),y,z+h*np.cos(u)],2)
    add("Spine","ash",trunk,16,20,weight=14,fine=2.5)
    pelage("body")
    sweep("Neck","ash",[(0,-12,24),(0,-16,28),(0,-19.4,31.7),(0,-21.7,35.5),(0,-23,37)],
          [6.8,7.75,6.51,6.25,4.1],16,r=8,fine=1.7,weight=7)
    pelage("throat")
    shell("Chest","snow",[(16.8,.94,.57,0),(18,3,2,-.48),(23,4.8,3,-1.5),(26,5.3,2.8,-3.3),(29,4.1,2.4,-4.15)],
          0,-17,12,r=7,fine=1.25)
    pelage("bib")
    # 사선의 목걸이와 황동 고리, 목에서 따로 움직이는 방울.
    for material,t,width in [("teal",0,2.54),("gold",-1.3,.22),("gold",1.3,.22)]:
        def band(u,v,t=t,width=width):
            f=t+(v-.5)*width
            r=7.42-.31*f+(.06 if width<1 else 0.)
            return np.stack([r*np.sin(u),-18.9-.58*f-.823*r*np.cos(u),31.85+.82*f-.574*r*np.cos(u)],2)
        add("Neck",material,band,4 if width>1 else 2,20,weight=4)
    roundel("Bell","brass",(0,-24.37,26.6),(1.25,1.03,1.45),10)
    roundel("Bell","gold",(0,-24.75,25.2),(2.02,1.09,1.96),14,weight=4)
    roundel("Bell","gem",(0,-25.65,25.3),(.77,.33,.84),9)

def portrait():
    head="Head"
    def mask(g,u,v):
        x,y,z=np.moveaxis(g,2,0)
        eye=np.exp(-((abs(x)-3.28)/1.81)**2-((z-37.3)/1.24)**2)
        ridge=np.exp(-(x/1.37)**2-((z-36)/3.86)**2)
        y+=np.maximum(np.cos(u),0)**2*(1.37*eye-1.58*ridge)
    shell(head,"ash",[(29.4,.89,1.82,1),(30.4,4.4,5.35,-.3),(32.5,6.72,6.61,-.58),
        (34.7,7.95,7.21,-.23),(36.6,8.39,7.68,.07),(38.8,7.76,6.83,.07),
        (41.3,6.55,5.51,.18),(42.4,4.27,4.45,.45),(42.85,1.68,1.9,.6)],
        0,-24,32,r=17,cut=mask,fine=2.35,weight=21)
    pelage("head")
    roundel(head,"snow",(0,-30.6,31.5),(2.54,2.52,1.22),12)
    pelage("cream")
    for s in sides:
        ear="Ear"+("_L" if s==1 else "_R")
        # 귀의 앞쪽이 안으로 오목해지며 연분홍 귓바퀴 가장자리만 밝게 남긴다.
        def outline(g,u,v,s=s):
            g[:,:,0]+=s*(3.64*v-1.87*v*v)
            g[:,:,1]+=.86*v+1.65*np.maximum(np.cos(u),0)**3*np.sin(v*pi)
        shell(ear,"ash",[(37.46,2.86,2.8,0),(40.05,3.61,2.74,.11),(42.9,2.57,1.95,.17),
              (45.38,1.39,1.1,.46),(47.66,.25,.32,.68)],s*5.04,-23.58,16,r=9,cut=outline,weight=6,fine=1.63)
        pelage("ear")
        # 1층의 안와, 2층의 홍채와 동공을 눈꺼풀 기울기에 맞춘다.
        def tilt(g,u,v,s=s):
            offset=g[:,:,0]*s-3.45
            g[:,:,1]+=.35*offset+.065*offset**2
            g[:,:,2]+=.161*offset-.064*offset**2
        roundel(head,"black",(3.45*s,-29.85,37.09),(2.07,.76,1.32),17,r=7,cut=tilt,weight=6)
        roundel(head,"amber",(3.41*s,-30.12,37.03),(1.65,.77,1.134),16,r=7,cut=tilt,weight=6)
        def iris(g,u,v,rgb,relief,rough,shine,strength):
            x,y,z=np.moveaxis(g,2,0)
            r=((np.abs(x)-3.41)/1.57)**2+((z-37.06)/1.1)**2
            rgb[:]=[.71,.617,.287]
            rgb[:]*=(1-.63*smooth(r-.31)-.28*smooth((z-37.02)*1.51))[...,None]
            rough[:]=.23
            relief[:]*=.24
        parts[-1].paint=iris
        roundel(head,"black",(3.36*s,-30.88,37.04),(.502,.21,.98),10,cut=tilt,weight=3)
        roundel(head,"silver",(3.39*s-.33,-31.038,37.46),(.227,.172,.21),7,cut=tilt)
        roundel(head,"snow",(1.57*s,-31.23,33.21),(2.51,2.34,1.65),14,weight=3)
        pelage("cream")
        for i in range(3):
            sweep(head,"snow",[(2.11*s,-33.45,33.52-.4*i),(4.71*s,-33.88,33.65-.46*i),
                  ((8.1+i*.71)*s,-33.18,33.33-.89*i)],[.063,.048,.015],5,fine=.57)
    shell(head,"hide",[(33.39,.13,.23,0),(34.28,1.24,.5,0),(34.89,1.41,.6,.17),(35.05,.95,.34,.36)],0,-33.48,10)
    span(head,"black",(0,-33.48,33.66),(0,-33.13,32.18),.17,.12,6)


def shape():
    torso()
    portrait()
    for chain,front,s,pts in legs:
        joint,elbow,wrist,ankle,toe=map(np.array,pts)
        # 견갑에서 발목까지 한 덩어리로 만들고 관절을 공유하는 고리의 가중치를 이어 준다.
        x,y,_=joint
        def muscle(g,u,v,s=s):
            g[:,:,0]-=s*.89*smooth((v-.51)*2.3)
        if front:
            rings=[(2.91,1.48,1.64,-.35),(4.3,1.68,1.79,.22),(8.84,2.02,2.2,2.11),
                   (12.3,2.43,2.66,3.51),(14.65,2.76,3.03,4.38),(17,3.06,3.6,3.82),
                   (21,3.67,4.35,1.66),(24.56,3.82,4.18,.1),(27.79,3.16,3.53,.17),
                   (29.52,1.87,2.79,.21),(30.44,.68,1.53,.38)]
        else:
            rings=[(2.41,1.54,1.69,.11),(4.13,1.62,1.71,.44),(7.32,1.68,1.87,1.4),
                   (9.26,1.96,2.4,1.76),(10.44,2.24,3,.69),(11.71,2.41,4.03,-.98),
                   (13.4,2.63,4.67,-3.11),(15.19,3.11,4.82,-4.66),(16.54,3.57,5.53,-4.87),
                   (19.37,4.48,6.16,-3.26),(23.02,4.8,6.06,-1.52),(26.18,4.81,5.89,-.13),
                   (29.54,3.89,4.92,.72),(31.49,2.21,3.03,.98),(32.11,.65,1.48,.87)]
        shell(chain[0],"ash",rings,x,y,16,r=17 if front else 22,cut=muscle,weight=11,fine=2.61)
        pelage("leg")
        x,y,_=ankle
        shell(chain[3],"snow",[(.09,1.42,2.59,-.68),(.54,2.12,3.28,-.92),(1.8,2.44,3.42,-.94),
              (3.01,1.6,2.42,-.38),(3.58,.99,1.61,0)],x,y,11,weight=4)
        pelage("cream")
        for j in (-1,0,1):
            roundel(chain[3],"snow",(x+j*1.31,y-3.41+.35*j*j,1.23),(.95,1.47,1.05),6,fine=.72)
            pelage("cream")
    sweep("Tail0","ash",tail,[2.57,2.71,2.59,2.42,2.23,2.13,1.76,.18],11,r=24,weight=10,fine=2.6)
    pelage("tail")


def skin(game):
    # 몸통은 허리와 어깨 사이로, 꼬리는 각 관절 전후로 가중치를 연속 보간한다.
    for key in bones:
        if not game.vertex_groups.get(key):
            game.vertex_groups.new(name=key)
    for vertex in game.data.vertices:
        x,y,z=vertex.co
        key=game.vertex_groups[vertex.groups[0].group].name
        if key=="Spine":
            w=smooth((y-1)/13)
            v=smooth((-y+1)/12)
            game.vertex_groups["Spine"].add([vertex.index],1-w-v,"REPLACE")
            for joint,p in [("Pelvis",w),("Chest",v)]:
                if p>0:game.vertex_groups[joint].add([vertex.index],float(p),"REPLACE")
        elif key.startswith("Upper"):
            # 다리의 앞뒤 윤곽을 따라 접힘 축도 기울인다. 가장 높은 고리는 어깨와 골반에 고정한다.
            label=key[5:]
            front=label.startswith("Front")
            top=smooth((z-22.2)/8.61)*.91
            knee=smooth((z-11.53)/6.71) if front else smooth((z-12.83+(y-7)*.32)/6.4)
            heel=smooth((z-2.52)/3.62) if front else smooth((z-7.41-(y-15.2)*.59)/5.14)
            for group,w in [(bones[key][0],top),(key,(1-top)*knee),("Lower"+label,(1-knee)*heel),("Ankle"+label,(1-knee)*(1-heel))]:
                if w>1e-6:game.vertex_groups[group].add([vertex.index],float(w),"REPLACE")
                elif group==key:game.vertex_groups[key].remove([vertex.index])
        elif key=="Tail0":
            # 관절 사이의 중심선을 따라 가장 가까운 구간을 찾는다.
            dists=[]
            p=np.array(vertex.co)
            for i in range(len(tail)-1):
                vec=np.subtract(tail[i+1],tail[i])
                f=np.clip((p-tail[i])@vec/(vec@vec),0,1)
                dists.append((np.linalg.norm(p-tail[i]-f*vec),i+f))
            u=min(6.,max(0.,min(dists)[1]-.5))
            k=int(u)
            if k:game.vertex_groups["Tail0"].remove([vertex.index])
            for j,weight in [(k,1-u+k),(k+1,u-k)]:
                if weight<1e-7:continue
                g=game.vertex_groups.get("Tail"+str(j)) or game.vertex_groups.new(name="Tail"+str(j))
                g.add([vertex.index],float(weight),"REPLACE")

def rx(x):
    return Quaternion((1,0,0),x)


def rz(z):
    return Quaternion((0,0,1),z)


def pose(clip,f):
    phase=f*tau
    running=clip=="Walk"
    turn=.024*sin(phase) if running else .32*sin(phase)*(.69+.31*cos(phase*2))
    bow=.085*sin(phase*2) if running else .026*sin(phase*3)
    breath=.21*sin(phase*2)
    rot={"Head":rz(turn)@rx(bow-.052 if running else bow),
         "Neck":rx(.36+.056*cos(phase) if running else -.026*cos(2*phase)),
         "Bell":rx(-.4+.29*cos(phase*2) if running else .051*sin(phase*2))}
    anchors={}
    for i in range(7):
        rot["Tail"+str(i)]=rz(.16*sin(phase-i*.4) if running else .39*sin(phase-i*.36))@rx(
            -.16-.092*i+.24*cos(phase-i*.56) if running else .14*sin(phase-i*.3))
    for s in sides:
        flutter=.35*max(0,cos(4*phase+s))**18 if not running else .24
        rot["Ear"+("_L" if s==1 else "_R")]=rot["Head"]@rx(-flutter)
    if running:
        # 앞발과 뒷발이 차례로 체중을 받는다. 두 구간 사이에 척추가 굽었다가 펴진다.
        rot["Pelvis"]=rx(.15*cos(phase))
        rot["Spine"]=rx(.076*sin(phase))
        rot["Chest"]=rx(-.17*cos(phase))
        anchors["Pelvis"]=Vector((0,13+1.53*sin(phase),21+2.02*cos(phase)))
        anchors["Spine"]=Vector((0,4,22+1.35*sin(phase)))
        anchors["Chest"]=Vector((0,-7-1.22*sin(phase),21.45-1.64*cos(phase)))
        anchors["Neck"]=anchors["Chest"]+Vector((0,-7.,2.9))
    else:
        anchors["Chest"]=Vector((0,-7,24+breath))
    for chain,front,s,pts in legs:
        upper,lower,ankle,paw=chain
        a,b,c,d,_=map(Vector,pts)
        shift=0.
        bounce=0.
        arc=0.
        if running:
            # 6 m/s로 달릴 때 접지 구간의 발은 몸통 기준으로 초당 600 cm 뒤로 간다.
            t=(f-(0 if front else .49)+.054*s+.5)%1-.5
            u=max(0.,abs(t)-.086)
            arc=sin(pi*.5*u/.414)**1.65
            shift=t*200 if not u else (1 if t>0 else -1)*(17.2+2.79*(1-np.exp(-52*u)))*cos(pi*.5*u/.414)
            bounce=arc*(6.52 if front else 7.24)
            # 앞발은 턱 쪽을 향해 회수하고 뒷발은 몸 바깥으로 접어 서로 지나가게 한다.
            shift+=(-9.24 if front else 6.68)*arc
            rot[paw]=rx(arc*(.42+.11*sin(phase)))
            rot[ankle]=rx((-.47 if not front else -.32)*sin(tau*t))
        else:
            rot[paw]=rot[ankle]=Quaternion()
        base="Chest" if front else "Pelvis"
        hip=anchors.get(base,Vector(bones[base][1]))+rot.get(base,Quaternion())@(a-Vector(bones[base][1]))
        if running:
            hip+=Vector((s*.27*arc,shift*(.29 if front else .2),.73*arc))
        foot=d+Vector((s*(-.73 if front else 2.5)*sin(phase)**2,shift,bounce))
        wrist=foot+rot[ankle]@(c-d)
        # 위팔과 아래팔의 원래 길이로 각도를 구한다. 남는 보폭은 어깨와 골반의 미끄럼으로 흡수한다.
        length1,length2=(b-a).length,(c-b).length
        diff=wrist-hip
        if diff.length>length1+length2-.08:
            hip=wrist-diff.normalized()*(length1+length2-.08)
            diff=wrist-hip
        length=max(.01,diff.length)
        forward=diff.normalized()
        distance=(length1**2-length2**2+length**2)/(2*length)
        axis=Vector((0,-forward.z,forward.y)).normalized()
        elbow=hip+forward*distance+axis*((1 if front else -1)*sqrt(max(0.,length1**2-distance**2)))
        anchors[upper]=hip
        rot[upper]=(b-a).rotation_difference(elbow-hip)
        rot[lower]=(c-b).rotation_difference(wrist-elbow)
    return rot,anchors

