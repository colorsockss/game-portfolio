"""수리부엉이. 접힌 날개에서 긴 바깥깃과 짧은 덮깃을 따로 펼친다."""
from math import cos, pi, sin, tau

import numpy as np
from mathutils import Matrix, Quaternion, Vector

from forms import add, parts, roundel, section, shell, sides, sweep

durations={"Idle":120,"Walk":11}
bones={
    "Root":(None,(0,0,0),(0,0,4)),
    "Trunk":("Root",(0,0,22),(0,-2,31)),
    "Head":("Trunk",(0,-2,31),(0,-4,39)),
    "Tail":("Trunk",(0,5,16),(0,13,5)),
}
panels=[]
wing_axes={}


def basis(vector,normal):
    axis=Vector(vector).normalized()
    right=axis.cross(Vector(normal)).normalized()
    up=right.cross(axis)
    return Matrix((up,right,axis)).transposed()


for s in sides:
    side="_L" if s==1 else "_R"
    bones["Foot"+side]=("Trunk",(s*4,0,10),(s*4,-1,2))
    bones["Tuft"+side]=("Head",(s*6,-5,41),(s*11,-3,47))
    joint=(s*7.72,-3.63,28.91)
    wrist=(s*8.28,11.57,7.72)
    bones["Wing"+side]=("Trunk",joint,wrist)
    rest=basis(np.subtract(wrist,joint),(s,0,.07))
    extended=basis((s*31.7,-3.96,.76),(0,0,1))
    wing_axes[s]=(rest,(extended@rest.transposed()).to_quaternion())
    # 접혔을 때와 폈을 때의 깃뿌리·끝을 정한다. 각 깃의 길이는 날 때도 그대로다.
    for row,count in enumerate((14,8,6)):
        for i in range(count):
            t=i/(count-1)
            key=f"Vane{row}_{i}"+side
            if row==0:
                start=(s*(6.25+4.6*sin(pi*t*.93)),6-10*t,24+2*sin(pi*t))
                stop=(s*(4.62+5*t),16-9.5*t,7.45-3.7*sin(t*pi*.92)-1.2*t)
                root=(s*(4.8+32*t),3.5-8.5*t,2.15*sin(pi*t))
                tip=(s*(7+51*t),22.5+1.8*sin(t*7)-23*t**3,-1.9)
                width=3.42-.31*t
            else:
                start=(s*(6.6+4.54*sin(pi*t*.91)),6.14-11*t,28.1+.96*row-.99*t)
                stop=(s*(7.15+5.7*sin(pi*t*.89)),10-12.25*t,10.3+4.74*row-1.26*sin(t*pi))
                root=(s*(4.5+26.1*t),-3.76-4*t,.97+.62*row+1.61*sin(pi*t)-1.16*t**3)
                tip=(s*(6.72+33*t),13.4-4.01*row-4*t**3,.72*row)
                width=4.11-.19*row
            start,stop,root,tip=map(Vector,(start,stop,root,tip))
            surf=basis(stop-start,(s,.73-1.31*t,.18))
            target=basis(tip-root,(0,0,1))
            bones[key]=("Wing"+side,tuple(start),tuple(stop))
            panels.append((key,s,row,i,t,width,start,stop,root,surf,(target@surf.transposed()).to_quaternion()))


def smooth(a):
    v=np.clip(a,0,1)
    return v*v*(3-2*v)


def plumage(zone,seed=0):
    def paint(g,u,v,rgb,relief,rough,shine,strength):
        x,y,z=np.moveaxis(g,2,0)
        angle=u*16+.32*np.sin(3*u+9*v)
        fiber=np.sin(4*angle-17*v+np.sin(11*u+6*v))*.5+np.sin(32*u-9*v+np.cos(angle*.5+v*19))
        mottle=np.sin(9*u+v*27)*np.cos(6*u-7*v)+.26*np.cos(11*u-18*v+seed)
        brown=np.array([.41,.284,.182])
        ink=np.array([.124,.101,.096])
        buff=np.array([.844,.733,.543])
        snow=np.array([.94,.894,.756])
        tone=.26*mottle+.33*np.cos(angle)
        shade=.12*fiber+.13*mottle
        carve=.0053*fiber
        if zone in ("cape","crown","ankle","tuft","wing"):
            # 아래 행의 깃과 엇갈리는 비늘 모양. 배쪽에 길고 짙은 세로 반점이 남는다.
            chest=zone=="cape"
            n=13 if chest else 9
            f=v*n+.41*np.cos(5*u+4*v)+.11*mottle+.062*fiber
            phase=(17 if chest else 22)*u+1.31*np.sin(4*u+v*7)+.7*np.sin(9*u+5*v)
            core=smooth((np.cos(phase+.42*mottle)+.18*fiber-.33)*1.63)
            band=f+.34*np.cos(phase)+.13*mottle
            line=smooth((np.cos(tau*band)-.13)*1.19)
            fleck=smooth((np.cos(phase*2+.49*np.cos(tau*f)+.21*fiber)-.23)*1.44)
            breast=smooth((np.cos(u)-.13)*1.48) if chest else (.61 if zone=="ankle" else .09)
            cream=.72*breast+.19*line+.19*tone+.17*fleck
            body=brown+(buff-brown)*np.expand_dims(cream,-1)
            eye=core*(.47+.28*mottle+.29*np.sin(3*band))+.31*line+.16*fleck
            rgb[:]=body+(ink-body)*np.expand_dims(smooth(eye),-1)
            carve+=.006*(line+.61*fleck)-.004*eye
            if zone=="cape":
                tie=smooth((np.cos(u)-.56)*4)*smooth((z-24.2+.78*mottle)*.39)
                rgb[:]+=(snow-rgb)*tie[...,None]*.75
        elif zone=="disk":
            a=np.abs(x)
            d=np.sqrt(((a-4.09)/5.41)**2+((z-36.41)/6.18)**2)
            ray=np.arctan2(z-36.4,a-4.09)
            flick=.63*np.sin(44*ray+d*3)+.39*np.cos(61*ray-d*7)
            ring=d+.018*flick+.018*fiber
            cream=.24+.57*smooth((ring-.26)*3)
            dark=.82*smooth((ring-.74)*7)+.75*smooth((.51-ring)*6)
            rgb[:]=brown+(snow-brown)*cream[...,None]
            rgb[:]+=(ink-rgb)*dark[...,None]
            shade=.087*flick+.047*fiber
            carve=.005*flick
        elif zone=="brow":
            rgb[:]=buff+(snow-buff)*(.5+.24*mottle)[...,None]
        elif zone=="iris":
            rgb[:]=[.984,.646,.138]
            shade=.047*fiber-.35*smooth(z-36.93)
            rough[:]=.19
            relief[:]*=.23
            strength[:]=1+shade
            return
        rgb[:]*=np.clip(1+shade,.54,1.44)[...,None]
        rough[:]=.691+.048*fiber
        strength[:]=1
        relief[:]=carve
    parts[-1].paint=paint

def plume(key,start,stop,axes,width,row,index):
    up,right,_=(np.array(c) for c in axes.col)
    delta=np.subtract(stop,start)
    def panel(u,v):
        outline=section(v,[.49,.84,1,.982,.91,.32])
        x=width*outline*np.sin(u)
        r=(.206 if row==0 else .5)*outline*np.cos(u)
        arch=.71*np.sin(v*pi)+.36*np.cos(u)**2-.18*x*x/width
        return start+delta*v[...,None]+right*x[...,None]+up*(arch+r)[...,None]
    add(key,"feather",panel,6,7,weight=1.4 if row else 2.2,fine=1.16 if row else 1.57)
    def paint(g,u,v,rgb,relief,rough,shine,strength):
        edge=np.abs(np.sin(u))
        core=np.exp(-(edge/.076)**2)
        barbs=83*v+edge*12+.36*np.sin(15*v+u*3)
        groom=np.sin(barbs)*np.cos(12*v+u*2)+.6*np.cos(2.3*barbs)
        vein=v+.093*edge**2+.025*cos(index*.98)+.019*groom
        pale=smooth((np.cos(vein*(25 if not row else 15))-.12)*1.57)
        tip=smooth((vein-.891)*12)
        trim=smooth((edge-.877)*7.9)
        dark=np.array([.198,.141,.114])
        light=np.array([.687,.485,.307])
        cream=np.array([.847,.702,.532])
        weight=np.clip(.118+.21*row+.13*cos(index*2.26)+pale*(.43 if not row else .24),0,1)
        rgb[:]=dark+(light-dark)*weight[...,None]
        rgb[:]+=(cream-rgb)*np.clip(.35*core+.38*tip+.23*trim,0,1)[...,None]
        strength[:]=.81+.23*v+.13*groom
        relief[:]=.016*core+.004*groom+.004*pale
        rough[:]=.519+.09*edge+.052*groom
    parts[-1].paint=paint


def mask():
    shell("Head","feather",[(29.3,4.31,5.8),(30.3,8.8,7.47),(33.21,10.43,8.13),
          (37.1,10.51,8.72),(40.03,10.07,8.61),(42.1,8.54,7.42),(43.7,5.17,5.21),(44.16,.21,.22)],
          0,-1.85,24,r=13,weight=13,fine=2.73,box=.87)
    plumage("crown")
    for s in sides:
        key="Tuft"+("_L" if s==1 else "_R")
        sweep(key,"feather",[(5.32*s,-4.1,40.9),(7.76*s,-4.47,43.19),(11.42*s,-2.72,48.14)],
              [2.6,2.31,.16],9,r=5,aspect=.51,weight=2)
        plumage("tuft")
        sweep(key,"dark",[(7.19*s,-5.6,41.2),(9.24*s,-4,43.01),(12.21*s,-2.62,45.61)],
              [1.63,1.49,.06],6,aspect=.39)
        plumage("tuft")
        def plane(g,u,v,s=s):
            amount=s*g[:,:,0]-4.03
            g[:,:,1]+=.182*amount+.044*amount**2
            g[:,:,2]+=.11*amount
        roundel("Head","feather",(s*4.03,-9.14,36.06),(5.59,2.61,6.34),21,r=10,weight=13,fine=2.48,cut=plane)
        plumage("disk")
        roundel("Head","black",(s*4.02,-11.12,37.05),(2.38,1.02,2.28),14,r=6,cut=plane,weight=5)
        roundel("Head","amber",(s*4.01,-11.69,37.06),(1.92,.79,1.92),14,r=6,cut=plane,weight=5)
        plumage("iris")
        roundel("Head","black",(s*4.01,-12.38,37.07),(1.16,.44,1.27),12,cut=plane,weight=4)
        roundel("Head","silver",(s*4.02-.44,-12.75,37.69),(.37,.19,.33),7,cut=plane)
        sweep("Head","snow",[(.37*s,-11.8,36.97),(2.49*s,-11.92,39.51),(5.93*s,-10.85,40.22),
              (9.74*s,-7.51,41.83)],[.43,1.04,1.05,.08],8,r=6,aspect=.88,weight=5)
        plumage("brow")
        sweep("Head","snow",[(1.48*s,-11.42,36.5),(1.34*s,-12.1,34.37),(2.45*s,-11.51,31.34)],
              [.95,1.16,.21],7,aspect=.66)
        plumage("brow")
    shell("Head","black",[(30.68,.12,.21,-.31),(32.54,1.11,1.11,-.71),(34.52,1.53,1.57,-.31),
          (35.84,1.14,1.11,.33),(36.47,.51,.63,.71)],0,-12.21,11,r=7,weight=4)


def mantle(s,side):
    key="Wing"+side
    _,joint,wrist=bones[key]
    outward,across,_=map(np.array,wing_axes[s][0].col)
    def surface(u,v):
        center=joint+np.subtract(wrist,joint)*v[...,None]
        height=section(v,[1.88,3.34,3.51,3.01,2.35,1.42,.35])
        width=section(v,[3.8,6.53,7.62,7.11,5.68,4.16,.74])
        arch=.4+.96*np.sin(pi*v)
        return center+outward*(arch+height*np.cos(u))[...,None]+across*(width*np.sin(u))[...,None]
    add(key,"feather",surface,10,14,weight=7,fine=2.5)
    plumage("wing")


def shape():
    shell("Trunk","feather",[(5.15,2.4,4,1.85),(7.3,6.61,6.34,1.51),(12,8.49,9.04,.71),
          (20,10.17,11.03,.31),(25.2,10.28,10.48,0),(29.4,9.33,9.22,-.31),(33.26,7.1,7.13,-.74)],
          0,0,24,r=16,weight=16,fine=3.7)
    plumage("cape")
    mask()
    for s in sides:
        side="_L" if s==1 else "_R"
        mantle(s,side)
        key="Foot"+side
        x=s*4.28
        roundel(key,"snow",(x,0,7.28),(3.61,3.77,5.73),10,r=6,weight=3)
        plumage("ankle")
        for i in (-1,0,1):
            toe=x+1.41*i
            sweep(key,"bone",[(x,-1.2,3.48),(toe,-3.07,1.53),(toe+.88*i,-5.51+.91*i*i,1.34)],
                  [1.61,1.11,.74],6,r=4,weight=2)
            sweep(key,"black",[(toe+.63*i,-4.49+.72*i*i,1.53),(toe+.88*i,-5.68+.84*i*i,1.41),
                  (toe+i,-6.27+.81*i*i,.19)],[.67,.54,.05],6,r=4)
    for i in range(-3,4):
        base=(i*1.13,4.21,16.6)
        tip=(i*2.38,16.04-.29*i*i,1.32+.29*i*i)
        plume("Tail",base,tip,basis(np.subtract(tip,base),(0,1,1)),2.33,0,i)
    for key,s,row,i,t,width,start,stop,root,surf,turn in panels:
        plume(key,tuple(start),tuple(stop),surf,width,row,i)


def skin(game):
    # 한 깃은 한 본을 따라가서 펼쳐도 깃대 길이가 바뀌지 않는다.
    for key in bones:
        if not game.vertex_groups.get(key):
            game.vertex_groups.new(name=key)

def pose(clip,f):
    t=f*tau
    flying=clip=="Walk"
    def rx(angle):return Quaternion((1,0,0),angle)
    def ry(angle):return Quaternion((0,1,0),angle)
    def rz(angle):return Quaternion((0,0,1),angle)
    rot={}
    anchors={}
    # 날개를 내려치는 동안 등과 머리는 살짝 떠오른다. 시선은 비행 방향을 유지한다.
    rot["Trunk"]=rx(1.23+.065*cos(t) if flying else .018*sin(2*t))
    height=71+4.47*sin(t-.58) if flying else 22+.32*sin(2*t)
    anchors["Trunk"]=Vector((0,0,height))
    scan=.91*sin(t)*(.94-.31*cos(2*t))
    rot["Head"]=rz(.041*cos(t) if flying else scan)@rx(.16+.024*sin(t) if flying else -.051*cos(3*t))
    rot["Tail"]=rx(.55+.13*sin(t-.61) if flying else .032*sin(t*2))
    for s in sides:
        side="_L" if s==1 else "_R"
        rot["Foot"+side]=rx(1.08) if flying else Quaternion()
        if not flying:anchors["Foot"+side]=Vector(bones["Foot"+side][1])
        rot["Tuft"+side]=rot["Head"]@ry(-s*.09*cos(t*3))
        if flying:
            phase=t-.21
            rise=.105+.761*cos(phase)+.085*sin(2*phase)
            rotate=rz(s*.16*max(0,-sin(phase))**2)@ry(-s*rise)
            rot["Wing"+side]=rotate@rx(.11*sin(phase))@wing_axes[s][1]
            anchors["Wing"+side]=Vector((s*5.86,-9.88,height+4.04))
    if flying:
        for key,s,row,i,u,width,start,stop,root,surf,turn in panels:
            # 날개 끝은 어깨보다 늦게 뒤집히며 위로 회수될 때만 뒤로 접힌다.
            phase=t-.47*u-.023*row
            recovery=max(0,-sin(phase))
            flap=.105+.761*cos(phase)+.085*sin(2*phase)
            sweep_angle=.28*recovery**2*u
            turn_up=ry(-s*flap)
            fan=rz(s*sweep_angle)
            shoulder=Vector((s*5.8,-5.2,height+3.21))
            anchors[key]=shoulder+fan@turn_up@(root-Vector((5.8*s,0,0)))
            rot[key]=fan@turn_up@rx(.18*sin(phase))@turn
    return rot,anchors

