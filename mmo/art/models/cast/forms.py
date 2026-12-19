"""뼈의 휴식 자세에 맞춰 정의한 고밀도 곡면과 리토폴로지 고리 수."""
from dataclasses import dataclass
from math import tau
from typing import Callable
import numpy as np
from numpy import sin,cos,exp,pi

heroes=("Mage",)
people=("Merchant","Keeper","Guard","Crafter","QuestGiver")
sides=(-1,1)
parts=[]

@dataclass
class Surface:
    bone: str
    mat: str
    shape: Callable
    loops: tuple
    weight: float
    region: tuple|None
    trim: str
    resolution: tuple
    paint: Callable | None = None

def add(b,m,fn,r,c,*,weight=1,region=None,trim="",fine=1):
    # 고해상도 표면은 게임용 삼각형 예산을 적용하기 전에 평가한다.
    res=(int(48*fine)+1,int(96*fine))
    parts.append(Surface(b,m,fn,(r,c),weight,region,trim,res))

def section(v,values):
    # 단면 사이의 기울기를 유지하는 3차 보간
    a=np.array(values,float)
    t=v*(len(a)-1)
    i=t.astype(int)
    d=t-i
    p,q,r,s=[a[np.clip(i+j,0,len(a)-1)] for j in (-1,0,1,2)]
    return q+.5*d*(r-p+d*(2*p-5*q+4*r-s+d*(3*(q-r)+s-p)))

def shell(b,m,rings,x=0,y=0,c=12,*,r=None,fold=0,flutes=12,cut=None,box=1,**kw):
    # 단면은 아래부터 높이, 반폭, 앞뒤 반경, 필요시 중심의 앞뒤 이동 순이다.
    def surface(u,v):
        z,w,d,oy=[section(v,[k[j] if j<len(k) else 0 for k in rings]) for j in range(4)]
        drape=1+fold*(.82-.51*v)*(cos(flutes*u+.36*sin(u*3+v*4))+.34*cos((flutes+3)*u-v))
        def corner(a):return np.sign(a)*abs(a)**box
        g=np.stack([x+w*drape*corner(sin(u)),y+oy-d*drape*corner(cos(u)),z],2)
        if cut is not None: cut(g,u,v)
        return g
    add(b,m,surface,r or len(rings),c,**kw)

def roundel(b,m,xyz,scale,c=8,**kw):
    x,y,z=xyz
    w,d,h=scale
    shell(b,m,[(z+h*s,w*f,d*f) for s,f in [(-.99,.15),(-.55,.85),(.1,1),(.68,.73),(.99,.15)]],x,y,c,**kw)

def sweep(b,m,points,radii,c=7,*,r=None,aspect=1,twist=0,**kw):
    # 중심 곡선에 수직인 타원 단면을 돌려 장갑과 근육, 머리 다발을 만든다.
    def surface(u,v):
        axis=np.stack([section(v,a) for a in zip(*points)],2)
        t=np.gradient(axis,axis=0)
        t/=np.maximum(1e-10,np.linalg.norm(t,axis=2,keepdims=True))
        ref=np.eye(3)[np.argmin(np.max(abs(t),axis=(0,1)))]
        a=np.cross(t,ref)
        a/=np.maximum(1e-8,np.linalg.norm(a,axis=2,keepdims=True))
        d=np.cross(t,a)
        k=u+v*twist
        return axis+section(v,radii)[...,None]*(a*cos(k)[...,None]+aspect*d*sin(k)[...,None])
    add(b,m,surface,r or len(points),c,**kw)

def span(b,m,a,z,w,d=None,c=7,**kw):
    p,q=np.array(a),np.array(z)
    d=w if d is None else d
    sweep(b,m,[p,p*.68+q*.32,q],[w,(w+d)*.54,d],c,**kw)

def brooch(b,x,y,z,w,h,stone="gem"):
    for i,m in enumerate(("gold",stone)):
        k=1-.21*i
        shell(b,m,[(z-k*h,w*.11,.055*w),(z,k*w,.62*w),(z+k*h,w*.11,.055*w)],x,y-i*w*.24,8,weight=.85)

def face(b,origin,w,d,h,region,mat="skin",monster=False):
    x,y,z=origin
    # 눈두덩, 안와, 콧날과 콧방울, 입술, 광대와 턱이 하나로 이어진다.
    def shape(u,v):
        a=sin(u)
        front=np.maximum(cos(u),0)
        xx=abs(a)
        width=section(v,[.33,.67,.85,.96,1,.96,.94,.81,.23])
        depth=section(v,[.37,.64,.83,.93,.97,1,.98,.84,.32])
        center=section(v,[-.57,-.29,-.135,-.074,-.033,.005,.013,.056,.04])
        def ridge(s,t,sw,th):
            return exp(-((xx-s)/sw)**2-((v-t)/th)**2)
        brow=.105*ridge(.413,.586+.047*xx,.375,.057)
        socket=-.151*ridge(.42,.493+.026*xx,.238,.062)
        bridge=.211*ridge(0,.431,.122,.162)+.226*ridge(0,.326,.162,.043)
        nostril=.121*ridge(.152,.316,.083,.032)-.074*ridge(.103,.298,.055,.015)
        lip=.071*ridge(0,.202,.339,.052)-.046*ridge(0,.209,.39,.01)
        jaw=.076*ridge(0,.082,.39,.076)+.098*ridge(.6,.386,.233,.096)
        expression=(brow+socket)*(1.65 if monster else 1)+bridge+nostril+lip+jaw
        return np.stack((x+w*width*a,y+d*(center-depth*cos(u)-front**2*expression),z+h*v),2)
    add(b,mat,shape,17,28,region=region,weight=30,fine=2.6)
    for s in sides:
        roundel(b,mat,(x+w*.965*s,y-.076*d,z+.41*h),(.153*w,.183*d,.137*h),6,r=4,fine=.59)

def locks(b,origin,w,d,h,mat="hair"):
    x,y,z=origin
    def scalp(g,u,v):
        g[:,:,2]+=h*((.254*cos(u)-.19)*(1-v)+.022*sin(5*u+v))
    shell(b,mat,[(z+h*.683,w*1.04,d*1.06),(z+h*.91,w*1.09,d*1.05),(z+h*1.07,w*.81,d*.842),(z+h*1.12,w*.19,d*.19)],x,y,c=20,fold=.038,cut=scalp)
    for s in sides:
        for i in range(8):
            u=.19+i*.376
            def point(a,t,k):
                return (x+s*w*k*np.sin(a),y-d*k*np.cos(a),z+h*t)
            end=.441+.238*cos(u)+.059*sin(i*2.6+s)
            sweep(b,mat,[point(u-.41,1.063,.57),point(u-.18,.988,1.09),point(u+.14,.816,1.125),point(u+.238,end,1.03)],
                  [w*.128,w*.232,w*.167,w*.014],5,aspect=.68,twist=.4,fine=.72)

def mage():
    t,h,p="Abdomen","head","pelvis"
    def paint(front,back=None):return ("Mage",front,back or front)
    # 얼굴의 높이 기준점은 턱, 입, 콧방울, 눈, 이마를 정면 시트에 맞춘다.
    face(h,(0,-.015,.872),.041,.052,.113,paint((311,311,144,34,29,38),(804,804,106,29,33,40)))
    locks(h,(0,-.015,.872),.043,.054,.116)
    for i in range(6):
        s=-1 if i<4 else 1
        u=i%4
        sweep(h,"hair",[(.009,-.043,.992),(.013*s,-.065,.982),((.012+.006*u)*s,-.072,.966),
                         ((.017+.007*u)*s,-.065,.954),((.009+.01*u)*s,-.068,.928+.005*u)],
              [.004,.006,.006,.004,.0004],6,fine=.76)
    shell(t,"skin",[(.788,.047,.043),(.856,.031,.037),(.908,.031,.035)],y=-.006,c=10)
    shell(t,"navy",[(.488,.096,.074),(.612,.082,.066),(.731,.122,.093),(.793,.142,.079),(.834,.048,.047)],
          c=22,box=.83,fold=.042,region=paint((313,313,451,169,70,78),(805,805,450,173,74,78)),fine=2)
    # 목을 감싸며 앞이 열리는 깃과 앞뒤의 뾰족한 견갑 덮개.
    def collar(g,u,v):
        g[:,:,2]-=(.011+.048*sin(pi*v*.83))*np.maximum(cos(u),0)**4
    shell(t,"navy",[(.808,.067,.053),(.861,.061,.052),(.897,.079,.076),(.896,.072,.071),(.844,.047,.042)],c=21,cut=collar,trim="both",
          region=paint((312,311,183,146,36,30),(804,805,167,114,66,52)))
    def mantle(g,u,v):
        g[:,:,2]-=.067*abs(cos(u))**3*(1-v)
    shell(t,"navy",[(.8,.146,.113),(.833,.119,.093),(.848,.063,.068)],c=26,cut=mantle,trim="hem",fold=.044,
          region=paint((313,313,238,171,105,61),(804,804,243,134,111,67)),fine=2)
    brooch(t,0,-.119,.767,.022,.034)
    brooch(t,0,.116,.767,.022,.034)
    shell(p,"boot",[(.538,.106,.087),(.561,.107,.084),(.586,.104,.083)],c=20,trim="both",
          region=paint((313,313,399,363,86,84),(805,805,395,366,77,78)))
    roundel(p,"brass",(0,-.089,.562),(.025,.008,.026),12,region=paint((313,313,402,363,16,16)))
    # 치맛단의 앞뒤 틈과 열여섯 주름을 허리까지 이어 조형한다.
    def hem(g,u,v):
        split=exp(-(sin(u)/.12)**2)
        g[:,:,2]+=(.022*abs(sin(u))+.031*split-.015*cos(8*u))*(1-v)**2
        g[:,:,1]+=.025*split*cos(u)*(1-v)
    shell(p,"navy",[(.126,.209,.19,-.032),(.219,.186,.174,-.026),(.368,.152,.156,-.011),(.479,.122,.101),(.567,.098,.078)],
          c=44,r=9,cut=hem,fold=.094,flutes=16,weight=24,trim="hem",fine=4.25,
          region=paint((313,313,839,397,179,83),(806,806,836,398,178,86)))
    def cloak(g,u,v):
        g[:,:,2]-=.073*abs(cos(u))**4*(1-v)
    shell(t,"navy",[(.64,.126,.046,.097),(.716,.151,.054,.079),(.813,.14,.062,.044)],c=21,
          fold=.066,trim="hem",cut=cloak,region=paint((805,805,341,189,92,97)),fine=1.8)
    for s in sides:
        a,f,k,l,n,o=[q+("_L" if s>0 else "_R") for q in ("arm_upper","arm_lower","palm","leg_upper","leg_lower","foot")]
        elbow=(s*.197,.029,.71)
        wrist=(s*.288,.012,.649)
        span(a,"navy",(s*.088,.016,.805),elbow,.044,.031,10,r=5)
        span(f,"iron",elbow,wrist,.034,.019,11,trim="both",region=paint((136,155,456,377,16,15)))
        # 중첩된 어깨 판 세 장은 팔과 함께 움직인다.
        for j in range(3):
            def edge(g,u,v,s=s):
                g[:,:,2]+=(.016*s*sin(u)-.012*cos(4*u))*(1-v)
            z=.734+.031*j
            w=.062-j*.004
            shell(a,"navy",[(z,w,.081),(z+.044,w*.832,.062),(z+.064,w*.346,.05)],(.158-j*.015)*s,.016,c=15,cut=edge,trim="hem",box=.8,
                  region=paint((188,210,300-31*j,239-28*j,47,28)),fine=1.65)
        span(k,"boot",wrist,(s*.335,.009,.61),.021,.019,8)
        for i in range(4):
            span(k,"boot",(s*.327,(i-1.5)*.011+.009,.619),(s*(.346-.002*i),.007+(i-1.5)*.011,.593),.006,.004,5,fine=.41)
        span(k,"boot",(s*.304,-.006,.635),(s*.33,-.017,.606),.008,.005,5,fine=.5)
        knee=(s*.088,0,.281)
        span(l,"ink",(s*.048,0,.525),knee,.041,.031,8)
        span(n,"boot",knee,(s*.118,.024,.046),.031,.024,9,r=5,trim="both")
        shell(n,"boot",[(.051,.026,.032),(.099,.032,.034),(.145,.036,.035)],s*.11,.019,c=9,trim="hem")
        shell(o,"boot",[(.004,.036,.079,-.021),(.032,.038,.081,-.019),(.057,.029,.047,.009),(.09,.024,.031,.022)],s*.118,c=10,trim="hem",box=.72)
        brooch(p,s*.079,-.061,.51,.009,.021)
    # 골격 단위로 환산한다.
    for part in parts:
        fn=part.shape
        part.shape=lambda u,v,fn=fn: fn(u,v)*4.2

def design(name):
    parts.clear()
    if name=="Mage":mage()
    else: cast(name)
    return parts.copy()

def guild(name):
    idx=people.index(name)
    merchant,keeper,guard,smith,sage=[idx==j for j in range(5)]
    t,a,p,h="Torso","Abdomen","Hips","Head"
    m=["wine","teal","navy","hide","plum"][idx]
    x=[181,491,781,1077,1373][idx]
    width=[.436,.412,.358,.441,.352][idx]
    depth=[.332,.31,.251,.303,.267][idx]
    def paint(lo,hi,d,e=None,cx=x,back=None):
        return ("GuildFront",(cx,cx,lo,hi,d,e or d),back or (cx,cx,lo,hi,d,e or d))
    # 인물별 눈높이와 턱선을 맞춘다. 뒤통수에는 머리 또는 모자가 겹친다.
    chin=[330,362,311,361,352][idx]
    top=[218,230,222,244,235][idx]
    w=[.191,.18,.161,.193,.158][idx]
    face(h,(0,-.055,2.085),w,.205,.449,paint(chin,top,24,32,back=(x-19,x-19,chin,top+42,6,7)))
    shell("Neck","skin",[(1.91,.157,.147),(2.115,.128,.129),(2.224,.119,.128)],c=10)
    if not guard:
        hair="silver" if sage else "beard" if smith else "dark"
        beard=[.227,.274,0,.323,.41][idx]
        shell(h,hair,[(2.17-beard,w*.233,.043,-.278),(2.212-beard*.5,w*.836,.103,-.222),
                       (2.192,w,.128,-.161),(2.266,w*.91,.098,-.172)],c=18,fold=.064,
              region=paint([330,370,0,392,366][idx],[291,314,0,312,304][idx],15,31),fine=1.5)
        for s in sides:
            sweep(h,hair,[(s*.009,-.272,2.226),(s*.082,-.271,2.215),(s*.13,-.245,2.165)],[.015,.028,.01],7)
            if smith or sage:
                for j in range(3):
                    k=s*(.056+j*.046)
                    sweep(h,hair,[(k,-.24,2.188),(k*1.23,-.286,2.08),(k*.91,-.303,1.868+j*.04)],[.042,.038,.008],6)
        shell(h,hair,[(2.09,.163,.104,.092),(2.33,.226,.183,.067),(2.493,.21,.218),(2.548,.076,.096)],c=15,fold=.1)
    if merchant:
        shell(h,"wine",[(2.39,.202,.216),(2.46,.283,.251),(2.547,.26,.243),(2.607,.102,.122)],c=20,trim="hem",region=paint(263,237,37,32))
        for i in range(4):
            sweep(h,"linen",[(.088,0,2.49),(.214,.036,2.663),(.399,.075,2.592-i*.029),(.47,.117,2.401-i*.038)],[.016,.05,.063,.004],6,aspect=.4)
    elif keeper:
        def hood(g,u,v):
            g[:,:,1]+=.138*np.maximum(cos(u),0)**1.8*np.sin(pi*v)
            g[:,:,2]+=.064*np.maximum(cos(u),0)**2*np.sin(pi*v)
        shell(h,"teal",[(1.96,.305,.169,.028),(2.188,.298,.309,.025),(2.448,.27,.346,-.034),(2.609,.122,.198,-.018),(2.662,.043,.068)],c=22,cut=hood,fold=.106)
        shell(t,"hide",[(1.207,.359,.169),(1.77,.42,.221),(2.06,.347,.18)],y=.39,c=12,box=.35,trim="both")
        for s in sides:
            span(t,"linen",(.357*s,.43,1.385),(.451*s,.414,2.391),.093,.082,10,trim="both")
    elif guard:
        def visor(g,u,v):g[:,:,2]+=.105*np.maximum(cos(u),0)**4*(1-v)
        shell(h,"steel",[(2.299,.215,.271),(2.473,.208,.238),(2.59,.123,.158),(2.641,.037,.112)],y=-.041,c=22,trim="hem",cut=visor)
        sweep(h,"wine",[(0,-.155,2.544),(0,-.084,2.747),(0,.157,2.735),(0,.364,2.506),(0,.375,2.224)],[.056,.105,.124,.094,.016],12,aspect=.62,r=8)
        for s in sides:
            span(h,"iron",(.173*s,-.104,2.385),(.177*s,-.147,2.092),.083,.038,7,trim="hem")
    elif sage:
        shell(h,"plum",[(2.366,.372,.389),(2.396,.386,.397),(2.444,.215,.23)],c=26,trim="hem",fold=.05)
        sweep(h,"plum",[(0,0,2.392),(.018,.027,2.541),(.054,.072,2.716),(.169,.099,2.757),(.332,.163,2.563)],[.221,.196,.145,.081,.006],14,r=8,trim="hem")
    else:
        for s in sides:
            roundel(h,"brass",(s*.105,-.222,2.432),(.091,.047,.089))
            roundel(h,"iron",(s*.105,-.258,2.432),(.074,.032,.071))
    # 허리띠 위쪽은 역할별로 복부와 흉곽의 폭이 다르다.
    shell(t,m,[(1.289,width*.92,depth),(1.49,width*1.012,depth*1.09),(1.651,width*1.116,depth*1.13),
            (1.863,width*1.18,depth),(2.005,.276,.221),(2.071,.17,.181)],c=24,box=.81,fold=.035,
            region=paint([479,473,451,494,451][idx],[316,361,327,361,343][idx],60,76),fine=2)
    shell(a,"boot",[(1.222,width*.98,depth),(1.306,width*1.03,depth*1.087),(1.397,width*1.023,depth*1.095)],c=18,
          trim="both",region=paint([499,506,473,522,485][idx],[474,469,448,493,454][idx],69))
    roundel(a,"brass",(0,-depth*1.102,1.313),(.085,.028,.082),10,box=.47,region=paint([496,501,470,518,476][idx],[477,474,449,491,457][idx],12))
    bottom=[.212,.645,.608,.586,.069][idx]
    hem=[.601,.507,.436,.511,.596][idx]
    def fringe(g,u,v):
        g[:,:,2]+=(.064*cos(4*u)+.039*cos(7*u))*(1-v)**2 if not smith else 0
    shell(p,m,[(bottom,hem,depth*1.32),(bottom*.56+.53,hem*.932,depth*1.21),(1.14,width*1.071,depth*1.048),(1.304,width,depth)],
          c=32,r=7,cut=fringe,box=.8,fold=.042 if smith else .083,trim="" if smith else "hem",fine=2.7,
          region=paint([750,646,649,669,786][idx],[497,503,477,521,476][idx],[133,99,88,102,103][idx],70))
    if smith:
        for s in sides:
            sweep(t,"boot",[(s*.234,-.312,1.472),(s*.24,-.326,1.784),(s*.294,-.229,1.944),(s*.268,.086,2.023)],
                  [.038,.041,.044,.036],8,trim="both")
            roundel(t,"brass",(s*.241,-.358,1.734),(.04,.021,.042))
        shell(t,"boot",[(1.43,.27,.054),(1.746,.222,.042)],0,-.314,c=12,box=.55,trim="both",region=paint(483,424,48))
    if not smith:
        def point(g,u,v):
            g[:,:,2]-=(.098*cos(u)**4+.096*sin(u)*guard)*(1-v)
        shell(t,"navy" if merchant or sage else "wine" if guard else "teal",[(1.766,.589,.404),(1.879,.546,.38),(2.032,.302,.266),(2.078,.196,.199)],
              c=28,trim="hem",cut=point,fold=.092,fine=1.96,
              region=paint([406,421,389,0,399][idx],[344,379,342,0,352][idx],29,21,[78,392,845,0,1319][idx]))
        brooch(t,0,-.413,1.796,.048,.072,"garnet" if guard else "brass")
        if sage or guard:
            shell(t,"navy" if sage else "wine",[(.374 if sage else .97,.479,.09,.316),(1.456,.456,.126,.299),(1.902,.386,.105,.26)],c=18,fold=.17,trim="hem")
    for s in sides:
        arm,f,k,l,n,o=[q+(".L" if s>0 else ".R") for q in ("UpperArm","LowerArm","Fist","UpperLeg","LowerLeg","Foot")]
        if keeper or smith or s==1 and merchant:
            shell(p,"boot",[(.935,.11,.073),(1.121,.126,.094),(1.216,.125,.084)],s*.294,-depth*.845,c=10,box=.46,trim="both")
            roundel(p,"gold",(s*.294,-depth*.845-.091,1.089),(.026,.013,.029),6,r=3)
        def line(x):return (s*x,.018,1.869)
        sweep(arm,"iron" if guard else m,[line(z) for z in (.248,.462,.716,.769,.888)],
              [.144,.18,.138,.161,.093],10,trim="both")
        if guard:
            for j in range(3):
                span(arm,"steel",line(.279+j*.124),line(.504+j*.122),.202-.017*j,.236-.017*j,10,trim="both")
        sweep(f,"steel" if guard else "skin" if smith else "linen" if keeper else m,
              [line(z) for z in (.795,.941,1.098,1.234,1.283)],
              [.09,.128,.107,.158 if sage else .084,.175 if sage else .081],10,trim="" if smith else "both")
        if not sage:span(f,"boot" if not guard else "steel",line(1.097),line(1.245),.108,.092,9,trim="both")
        hand="iron" if guard else "skin"
        span(k,hand,line(1.231),line(1.395),.074,.076,8,aspect=.7)
        for j in range(4):
            span(k,hand,(s*1.357,.022,(j-1.5)*.033+1.869),(s*(1.51-.012*j),-.025,(j-1.5)*.035+1.865),.021,.014,5,fine=.5)
        span(k,hand,(s*1.299,-.034,1.883),(s*1.402,-.071,1.939),.039,.018,6)
        px=.256*s
        span(l,"boot",(px,0,1.071),(px,0,.489),.128,.106,9)
        shell(n,"iron" if guard else "boot",[(.056,.092,.101),(.24,.093,.104),(.411,.133,.13),(.519,.117,.132),(.586,.139,.146)],px,c=11,trim="both")
        shell(o,"boot",[(.004,.121,.206),(.09,.124,.213),(.148,.11,.16,.047),(.196,.094,.111,.079)],px,-.089,c=10,box=.69,trim="hem")
        if guard:roundel(n,"steel",(px,-.104,.512),(.139,.081,.147),9,trim="hem")

def panel(x,y0,y1,w0,w1=None,back=None,page="HordeFront"):
    front=(x,x,y0,y1,w0,w1 or w0)
    return (page,front,back or front)

def kilt(b,m,y,z,w,d,region,length):
    def torn(g,u,v):
        g[:,:,2]+=(.16*abs(sin(u))-.14*cos(u)**8+.069*cos(13*u)+.031*sin(19*u))*(1-v)**3
    shell(b,m,[(z-length,w*1.23,d*1.1),(z-length*.61,w*1.16,d*1.08),(z-.117,w*1.07,d),(z,w,d)],
          y=y,c=36,r=6,cut=torn,fold=.136,region=region,fine=2.1,weight=10)
    shell(b,"boot",[(z-.074,w*1.063,d*1.143),(z+.039,w*1.041,d*1.12)],y=y,c=18,trim="both")
    roundel(b,"brass",(0,y-d*1.142,z-.007),(.104,.036,.084),10,box=.6)

def raider(name):
    orc=name=="Orc"
    hood=name=="GoblinArcher"
    t,h,p="Torso","Head","Hips"
    x=1356 if orc else 402 if hood else 148
    m="moss" if orc else "jade"
    y=.235 if orc else .021
    w=1.33 if orc else .92
    z=.981 if orc else 1.04
    # 복직근과 대흉근을 흉곽의 연속된 표면 위에 새긴다.
    def muscles(g,u,v):
        a=abs(sin(u))
        f=np.maximum(cos(u),0)
        chest=.087*exp(-((a-.427)/.34)**4-((v-.738)/.159)**4)
        belly=sum(.051*exp(-((a-.267)/.229)**2-((v-.166-i*.138)/.084)**2) for i in range(4))
        g[:,:,1]-=w*f**3*(chest+belly-.024*exp(-(a/.071)**2))
        g[:,:,2]+=.055*a*exp(-((v-.66)/.23)**2)
    shell(t,"boot" if hood else m,[(z-.106,.31*w,.231*w),(1.211,.272*w,.192*w),(1.403,.313*w,.214*w),
          (1.601,.413*w,.24*w),(1.789,.466*w,.256*w),(1.93,.373*w,.206*w),(2.053,.138*w,.144*w,-y*.46)],
          y=y,c=26,r=13,weight=17,cut=muscles,fine=2.7,region=panel(x,506,383,42 if not orc else 63,54 if not orc else 67))
    sweep("Neck",m,[(0,y,1.927),(0,y*.28,2.058),(0,-.048,2.243)],[.18*w,.139*w,.162*w],11)
    chin=350 if orc else 397 if hood else 385
    hairline=269 if orc else 310 if hood else 292
    fw=.201 if orc else .177
    face(h,(0,-.075,2.035),fw,.198,.481,panel(x,chin,hairline,26,29,(x+17,x+17,chin-19,hairline+22,5,5)),m,True)
    if hood:
        def hoodline(g,u,v):
            g[:,:,1]+=.125*np.maximum(cos(u),0)**1.4*sin(pi*v)
            g[:,:,2]+=.121*np.maximum(cos(u),0)**3*sin(pi*v)
        shell(h,"teal",[(1.958,.27,.173,.025),(2.117,.302,.287,-.036),(2.333,.311,.375,-.041),
            (2.538,.231,.392,-.075),(2.672,.068,.132)],c=23,fold=.094,cut=hoodline)
        shell(t,"teal",[(1.708,.536,.387),(1.833,.51,.369),(2.043,.238,.259)],c=24,trim="hem",fold=.153)
        span(t,"boot",(-.171,.348,1.196),(.511,.342,2.151),.11,.126,10,trim="both")
        for j in range(5):
            span(t,"hide",(.463,.341,2.083),(.518+j*.036,.34,2.289+.043*sin(j)),.014,.026,5,fine=.43)
    if hood:
        for s in sides:
            sweep(h,"teal",[(s*.101,-.36,2.469),(s*.23,-.314,2.309),(s*.243,-.328,2.09),(s*.163,-.354,1.927)],
                  [.052,.081,.084,.063],8)
        for j in range(5):
            u=(j-2)*.181
            shell(p,"boot",[(.786,.083,.078),(.974,.094,.082),(1.044,.081,.074)],u,-.26+.55*u*u,c=7,box=.52,trim="both")
    if orc:
        for j in range(11):
            u=j*.312
            sweep(h,"hair",[(0,.061,2.512),(.207*cos(u),.189*sin(u),2.384),(.233*cos(u),.264*sin(u),2.061),(.349*cos(u),.313*sin(u),1.862)],
                  [.053,.074,.048,.011],6,twist=1.7)
    kilt(p,"boot" if hood else "wine",y,z,.387*w,.324*w,panel(x,614,535,54 if not orc else 76,48),.526 if orc else .456)
    for s in sides:
        sweep(h,m,[(s*fw*.82,-.091,2.238),(s*(fw+.076),-.065,2.286),(s*(fw+.167),-.029,2.366),
                  (s*(.331 if orc else .53),.011,2.457)],[.076,.073,.041,.003],8,aspect=.48)
        if orc:
            sweep(h,"bone",[(s*.092,-.26,2.117),(s*.108,-.281,2.159),(s*.094,-.292,2.258)],[.026,.023,.001],7)
        if not hood or s==1:
            sweep(t,"boot",[(s*.243*w,y-.208*w,1.231),(0,y-.32*w,1.491),(-s*.322*w,y-.251*w,1.784),(-s*.337*w,y,1.944)],
                  [.049,.048,.052,.041],7,aspect=.48,trim="both")
        suffix=".L" if s>0 else ".R"
        a,f,l,n,o=[q+suffix for q in ("UpperArm","LowerArm","UpperLeg","LowerLeg","Foot")]
        hand=f if orc else "Fist"+suffix
        elbow=1.204 if orc else .847
        wrist=1.727 if orc else 1.272
        def line(v):return (v*s,y,1.829 if orc else 1.871)
        sweep(a,m,[line(j) for j in (.269*w,.409*w,.566*w,elbow*.827,elbow+.025)],
              [k*w for k in (.092,.171,.134,.146,.092)],11,aspect=.88)
        sweep(f,m,[line(j) for j in (elbow-.086,elbow+.089,wrist-.133,wrist)],
              [k*w for k in (.084,.129,.086,.072)],10)
        span(f,"iron" if orc else "boot",line(elbow+.091),line(wrist-.032),.135*w,.091*w,10,trim="both")
        span(hand,m,line(wrist-.053),line(wrist+.146*w),.072*w,.084*w,7)
        for j in range(4):
            sweep(hand,m,[(s*(wrist+.107*w),y+(j-1.5)*.044*w,1.852),(s*(wrist+.234*w),y+(j-1.5)*.049*w,1.813),
                          (s*(wrist+.249*w),y+(j-1.5)*.048*w,1.743)],[.026*w,.021*w,.007*w],5,fine=.48)
        if s>0 and not hood:
            for j in range(3):
                span(a,"iron" if orc else "hide",line((.259+.127*j)*w),line((.5+.127*j)*w),(.198-.019*j)*w,(.235-.019*j)*w,9,trim="both")
        px=s*(.347 if orc else .262)
        sweep(l,m,[(px,y,1.082),(px,y,.851),(px,y-.039,.621),(px,y-.022,.511)],
              [.142*w,.155*w,.119*w,.096*w],10)
        sweep(n,m if not hood and not orc else "boot",[(px,y,.61),(px,y+.043,.379),(px,y,.176),(px,y,.053)],
              [.095*w,.117*w,.064*w,.076*w],9,trim="both" if hood or orc else "")
        shell(o,"boot" if orc else m,[(.013,.121*w,.211*w),(.097,.119*w,.193*w),(.151,.076*w,.119*w,.063)],
              px,y-.089,c=9,box=.73)
        if not orc:
            for j in range(3):
                span(o,m,(px+.065*(j-1),y-.178,.074),(px+.068*(j-1),y-.324,.034),.041,.024,6,fine=.48)

def undead():
    t,h,p="Torso","Head","Hips"
    sweep(t,"bone",[(0,0,1.481),(0,.115,2.447),(0,.062,3.277),(0,-.023,3.876)],[.122,.067,.098,.082],10)
    for j in range(9):
        z=1.819+j*.108
        shell(t,"bone",[(z,.119,.125),(z+.065,.133,.133)],y=.089,c=8)
    shell(h,"bone",[(3.598,.128,.214,-.087),(3.731,.175,.249,-.063),(3.842,.218,.25,-.051),(3.94,.243,.263),
          (4.027,.228,.292),(4.162,.234,.244),(4.219,.133,.161)],c=24,r=11,fine=2.15,
          region=panel(641,365,287,17,23,(638,639,305,291,8,8)),box=.774)
    kilt(p,"ink",0,1.723,.538,.352,panel(644,634,542,48,44),.84)
    for s in sides:
        for j in range(7):
            z=2.333+j*.129
            w=.548-.021*(j-3)**2
            sweep(t,"bone",[(0,.208,z+.167),(s*w*.786,.18,z+.085),(s*w,.014,z),(s*w*.856,-.209,z-.052),
                  (s*.051,-.314,z+.133-.031*j)],[.037,.042,.044,.042,.029],7,aspect=.813)
        span(t,"bone",(0,-.28,2.559),(s*.024,-.308,3.21),.054,.059,6)
        span(t,"bone",(0,-.221,3.165),(.761*s,0,3.191),.061,.081,7)
        span(p,"bone",(s*.077,0,1.433),(s*.452,-.022,1.852),.139,.146,8)
        prefix="L." if s<0 else "R."
        for j,(start,end) in enumerate([((.492*s,0,1.486),(.54*s,0,.795)),((.54*s,0,.823),(.535*s,0,.143)),
                              ((.692*s,0,3.164),(1.531*s,0,3.16)),((1.481*s,0,3.16),(2.209*s,0,3.16))]):
            b=prefix+("UpperLeg" if j%2==0 else "DownLeg")+(".001" if j>=2 else "")
            p0,p1=np.array(start),np.array(end)
            axis=[p0*(1-u)+p1*u for u in (0,.091,.242,.696,.931,1)]
            sweep(b,"bone",axis,[.074,.11,.063,.056,.109,.082],9)
            if j in (1,3):
                span(b,"bone",p0+[.044*s,.048,-.026],p1+[.033*s,.072,-.016],.029,.024,6)
                for i in range(5):
                    a=(i-2)*.063
                    q=[(.54*s,0,.138),(.54*s+a,-.163,.078),(.54*s+a*1.246,-.304,.039)] if j==1 else [end,(s*2.369,a,3.143),(s*2.503,a*1.13,3.059)]
                    sweep(b,"bone",q,[.041,.032,.018],6,fine=.63)
        if s>0:
            shell(prefix+"UpperLeg.001","iron",[(3.101,.262,.291),(3.282,.218,.249),(3.419,.082,.146)],.761,0,c=12,trim="hem")

def beast(*args):
    return panel(*args,page="Beasts")

def giant(name):
    stone=name=="StoneGiant"
    b,t,h="Head","Head2","Head3"
    m="stone" if stone else "clay"
    def block(b,x,y,z,w,d,h,i):
        def fracture(g,u,v):
            g[:,:,0]+=w*(v-.5)*.64*sin(i*5)
            g[:,:,2]+=h*(.266*sin(u+i)+.147*sin(3*u*i+v))
        shell(b,m,[(z-h,w*.54,d*.66),(z-.56*h,w*.901,d),(z+.48*h,w,d*.789),(z+h,w*.69,d*.81)],
              x,y,c=8,cut=fracture,box=.493,region=beast(144,143,74,36,21),fine=.886)
    shell(b,m,[(.512,.384,.26),(.657,.428,.312),(.868,.461,.359),(.989,.409,.31),(1.246,.523,.328)],c=22,
          region=beast(284,247,166,45) if stone else panel(969,541,461,81),box=.627 if stone else .956)
    def chest(g,u,v):
        g[:,:,1]-=.109*np.maximum(cos(u),0)**3*exp(-((abs(sin(u))-.401)/.388)**4-((v-.427)/.223)**4)
    shell(t,m,[(.914,.39,.304),(1.077,.569,.366),(1.312,.705,.391),(1.52,.646,.436,.053),
          (1.698,.393,.29,.109),(1.761,.192,.154,.113)],c=25,r=10,cut=chest,box=.67 if stone else .926,fine=2,
          region=beast(281,219,85,76,45) if stone else panel(969,488,429,77))
    if stone:
        shell(h,m,[(1.505,.174,.191),(1.667,.239,.227),(1.833,.209,.222),(1.916,.141,.196)],y=-.329,
              c=14,box=.54,region=beast(282,69,11,25,29))
        brooch(t,0,-.509,1.216,.177,.286)
        for i in range(8):
            a=tau*i/8
            block(t,.263*sin(a),-.406,1.224+.289*cos(a),.102,.136,.126,i)
    else:
        shell(h,m,[(1.189,.137,.136,-.422),(1.284,.26,.222,-.394),(1.441,.267,.269,-.356),(1.566,.259,.258,-.337),
                   (1.693,.225,.197,-.319),(1.743,.091,.147,-.247)],c=24,r=13,fine=2.4,
              region=panel(970,437,316,39,37,(948,951,374,345,4,4)))
        roundel(h,"ink",(0,-.606,1.545),(.098,.041,.074),12)
        roundel(h,"amber",(0,-.638,1.546),(.059,.018,.055),12)
        roundel(h,"black",(0,-.655,1.546),(.024,.012,.036))
        kilt(b,"wine",0,.768,.447,.351,panel(970,646,564,65),.289)
    for s in sides:
        if stone:
            for j in range(3):
                block(t,s*(.454+j*.211),0,1.494-j*.129,.227,.429,.264,j+7)
                for k in range(3):
                    sweep(t,"moss",[(s*(.396+j*.193),-.096,1.736-j*.11),(s*(.449+j*.208),-.273,1.694-j*.122),
                          (s*(.464+j*.193),-.402,1.38-j*.11+.139*sin(k*4))],[.081,.066,.006],5,fine=.396)
            for j in range(3):
                block(b,s*(.281+.053*j),0,.194+.219*j,.227,.279,.179,j+8)
                block(t,s*(.858+.083*j),-.046,.982-.171*j,.21,.248,.207,j+3)
            block(b,s*.347,-.122,.112,.293,.347,.139,4)
            block(t,s*1.03,-.182,.429,.249,.27,.253,3)
            for j in range(3):
                block(t,s*(.872+.143*j),-.318,.307,.076,.166,.142,5+j)
                block(b,s*(.193+.126*j),-.389,.081,.084,.132,.093,j)
        else:
            sweep(h,m,[(s*.012,-.596,1.631),(s*.124,-.572,1.643),(s*.236,-.432,1.577)],[.033,.044,.038],8)
            span(h,m,(s*.193,-.324,1.487),(s*.364,-.296,1.658),.099,.009,8)
            sweep(h,"bone",[(s*.162,-.572,1.251),(s*.214,-.626,1.303),(s*.209,-.657,1.374),(s*.185,-.671,1.452)],
                  [.049,.048,.029,.002],9)
            px=s*.31
            shell(b,m,[(.088,.163,.179),(.343,.176,.178),(.472,.218,.246,-.033),(.655,.227,.232),(.765,.192,.194)],px,c=14)
            shell(b,"boot",[(.113,.184,.203),(.29,.189,.205)],px,c=11,trim="both")
            roundel(b,m,(px,-.096,.105),(.207,.293,.122),10)
            sweep(t,m,[(s*.448,0,1.351),(s*.677,0,1.373),(s*.829,-.049,1.172),(s*.87,-.061,.957),
                    (s*.986,-.127,.801),(s*1.031,-.167,.577)],[.216,.285,.243,.174,.229,.139],14,r=11,
                  region=panel(865,487,388,25,21))
            for i in range(3):
                shell(t,"boot",[(.509+i*.088,.191,.201),(.643+i*.09,.211,.224)],s*(1.033-i*.026),-.14,c=11,trim="both")
            roundel(t,m,(s*1.049,-.189,.467),(.21,.176,.221),12)
            for j in range(4):
                x=s*(.914+j*.091)
                sweep(t,m,[(x,-.227,.496),(x,-.312,.371),(x,-.249,.207),(x,-.186,.222)],[.053,.062,.054,.029],7)
                roundel(b,m,(s*(.164+j*.092),-.341,.082),(.067,.141,.076),7)

def wild(name):
    boar=name=="Boar"
    k=2.13 if boar else 1
    y0=-4.02 if boar else -1.882
    z0=3.58 if boar else 2.106
    fy,by=(-1.927,1.945) if boar else (-.944,.608)
    m="dark" if boar else "ash"
    n="beard" if boar else "snow"
    h="Head"
    # 앞가슴, 잘록한 배와 넓적다리 위쪽을 연결한 세로 단면.
    def trunk(b,path,radii):
        def fn(u,v):
            y,z,r,d=[section(v,field) for field in zip(*[(*x,*y) for x,y in zip(path,radii)])]
            return np.stack([r*k*sin(u),y,z+d*k*cos(u)],2)
        add(b,m,fn,7,15,weight=5,fine=1.6,region=beast(1106,759,606,27,14) if boar else beast(1423,727,635,18))
    spine=3.179 if boar else 1.772
    trunk("Torso2",[(by+.264*k,spine),(by,spine),(0,spine+.046*k),(fy*.641,spine+.053*k),(fy-.31*k,spine)],
          [(.255,.319),(.447,.512),(.426,.46),(.568,.651),(.362,.546)])
    trunk("Torso3",[(fy+.43*k,spine),(fy,spine+.018*k),(fy-.326*k,spine+.117*k),(fy-.59*k,spine+.166*k)],
          [(.392,.456),(.566,.651),(.504,.636),(.34,.391)])
    trunk("Neck2",[(fy+.093*k,spine),(fy-.379*k,spine+.183*k),(y0+.168*k,z0),(y0-.12*k,z0)],
          [(.456,.579),(.547,.584),(.426,.479),(.293,.344)])
    def muzzle(g,u,v):
        g[:,:,1]-=.133*k*np.maximum(cos(u),0)**6*exp(-((v-.356)/.218)**2)
    shell(h,m,[(z0+k*t,w*k,d*k,i*k) for t,w,d,i in [(-.381,.127,.23,-.184),(-.184,.322,.381,-.074),
              (.012,.422,.431,0),(.222,.376,.362,.012),(.388,.241,.196,.022),(.433,.094,.102,.093)]],
          y=y0,c=24,r=11,cut=muzzle,weight=12,fine=2.15,
          region=beast(1021,818,571,64,78,(951,961,681,607,18,12)) if boar else beast(1361,681,549,39,59,(1412,1394,676,582,11,14)))
    sweep(h,m if boar else n,[(0,y0+k*a,z0+k*d) for a,d in [(-.263,-.066),(-.437,-.086),(-.619,-.149),(-.723,-.169)]],
          [k*i for i in (.219,.162,.122,.109)],13)
    roundel(h,"hide" if boar else "black",(0,y0-.745*k,z0-.157*k),(.149*k,.079*k,.091*k),
             13,region=beast(1022,827,793,28) if boar else beast(1362,674,657,12))
    for s in sides:
        def pos(x,y,z):return (k*s*x,y0+k*y,z0+k*z)
        sweep(h,m,[pos(.194,.015,.191),pos(.271,.034,.343),pos(.32,.09,.529),pos(.353,.103,.679)],
              [k*i for i in (.139,.138,.083,.009)],9,aspect=.6,region=beast(964,654,604,16) if boar else beast(1327,582,541,11))
        if boar:
            sweep(h,"bone",[pos(.157,-.551,-.244),pos(.331,-.677,-.168),pos(.427,-.709,-.008),pos(.427,-.661,.167),pos(.369,-.601,.31)],
                  [.189,.154,.118,.066,.004],10,r=8)
        for j in range(13):
            y=.073+j*.083
            z=.319-.099*(j%4)
            tip=.487+.101*sin(j*2.75)
            sweep("Neck2" if j>4 else h,n if j%3==0 else m,
                  [pos(.23,y,z),pos(.393,y+.056,z-.143),pos(tip,y+.177,z-.358),pos(tip-.019,y+.267,z-.509)],
                  [k*i for i in (.101,.127,.068,.002)],6,aspect=.54,fine=.67)
        for front in (True,False):
            key="Front" if front else "Back"
            suffix=".L" if s>0 else ".R"
            a,b=[key+t+"Leg"+suffix for t in ("Upper","Lower")]
            x=s*((.601 if boar else .326) if front else (.569 if boar else .341))
            joint=(x,fy if front else by,spine)
            knee=(x,(-2.013 if front else 2.537) if boar else (-.836 if front else 1.241),
                  (1.178 if front else 1.325) if boar else (1.115 if front else .817))
            ankle=(x,(fy if front else by)-.05*k,.151*k)
            sweep(a,m,[joint,(x,joint[1]-.091*k,spine-.243*k),knee],[.274*k,.289*k,.123*k],10,r=5)
            sweep(b,m if boar else n,[knee,(x,knee[1],knee[2]-.166*k),ankle,(x,ankle[1]-.066*k,.078*k)],
                  [k*i for i in (.14,.108,.069,.109)],9)
            for j in range(2 if boar else 3):
                dx=(j-(.5 if boar else 1))*.106*k
                roundel(b,"boot" if boar else n,(x+dx,ankle[1]-.127*k,.075*k),(.076*k,.173*k,.076*k),7,box=.64)
    for j in range(15 if boar else 6):
        u=j/15
        y=y0+.196*k+u*(by-y0)
        z=spine+(.833-.4*u)*k
        sweep("Neck2" if u<.27 else "Torso2","beard" if boar else "ash",
              [(0,y,z-.293*k),(.033*k*sin(j*6),y+.082*k,z-.097*k),(.073*k*cos(j*4),y+.216*k,z+.062*k*sin(j*2))],
              [.133*k,.099*k,.004*k],6,aspect=.66,fine=.641)
    path=[(2.26,3.96),(2.71,4.12),(2.94,3.62),(2.88,3.13),(2.91,2.489)] if boar else [(.728,1.823),(1.117,1.94),(1.627,1.965),(2.065,1.93),(2.464,1.915),(2.749,1.992)]
    for i,(start,end) in enumerate(zip(path,path[1:])):
        span("Tail"+str(1+int(i*1.6)),n if i==4 else m,(0,start[0]-.067,start[1]),(0,*end),
              .096 if boar else .181,.029 if i==len(path)-2 else .166,8)

def cast(name):
    if name in people:guild(name)
    elif name in {"Goblin","GoblinArcher","Orc"}:raider(name)
    elif name=="Skeleton":undead()
    elif name in {"Troll","StoneGiant"}:giant(name)
    elif name in {"Wolf","Boar"}:wild(name)
    else:
        from familiars import catalog
        catalog[name].shape()
