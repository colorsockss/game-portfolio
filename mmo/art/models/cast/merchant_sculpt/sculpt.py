"""전신과 두상 시트에서 단면을 설계하고 고밀도 원형과 게임용 의상을 제작한다."""
import bpy, sys, math, os, json, time
from pathlib import Path
from mathutils import Vector
import numpy as np
from numpy import pi,sin,cos,exp,sqrt
# 출력 폴더를 새로 만들어 기존 결과물과 검수본을 분리한다.
root=Path(__file__).resolve().parent
sys.dont_write_bytecode=True
sys.path.insert(0,str(root))
from anatomy import build_hand, build_head
work=Path(sys.argv[sys.argv.index('--')+1]).resolve()
work.mkdir(parents=True,exist_ok=False)
out=work/'game'
out.mkdir()
mode='high' if '--high' in sys.argv else 'final'
start=time.time()
def log(*a):print(round(time.time()-start,2),*a,flush=True)
K=1.86/998
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
high=bpy.context.scene
high.render.engine='CYCLES'
high.world=bpy.data.worlds.new('Atelier')
high.world.color=(.163,.173,.183)
high.view_settings.view_transform='AgX'
high.view_settings.look='AgX - Medium High Contrast'
def v(*a):return np.stack(np.broadcast_arrays(*a),axis=-1)
def norm(x):return x/np.maximum(np.linalg.norm(x,axis=-1,keepdims=True),1e-9)
def dot(x,y):return np.sum(x*y,axis=-1)
def smooth(x):
    z=np.clip(x,0,1)
    return z*z*(3-2*z)
def world(g):
    x,y,z=np.moveaxis(g,-1,0)
    return v(x,z,1015-y)
def local(g):
    x,z,y=np.moveaxis(g,-1,0)
    return v(x,1015-y,z)
def line(a):return np.linspace(0,1,a+1) if isinstance(a,int) else np.array(a)
def uv(w,h):return np.meshgrid(np.linspace(0,1,w),np.linspace(0,1,h))
def lerp(grid,u,t):
    x=np.clip(u,0,1)*(grid.shape[1]-1)
    y=np.clip(t,0,1)*(grid.shape[0]-1)
    i=np.minimum(x.astype(int),grid.shape[1]-2)
    j=np.minimum(y.astype(int),grid.shape[0]-2)
    a=(x-i)[...,None];b=(y-j)[...,None]
    return ((1-b)*((1-a)*grid[j,i]+a*grid[j,i+1])+b*((1-a)*grid[j+1,i]+a*grid[j+1,i+1])).astype('f')
def curve(x,keys):
    # 간격이 다른 단면 사이에서 기울기를 연속으로 유지한다.
    k=np.array(keys,float)
    t=k[:,0];values=k[:,1:]
    slopes=np.gradient(values,t,axis=0)
    i=np.clip(np.searchsorted(t,x)-1,0,len(t)-2)
    d=(t[i+1]-t[i])[...,None]
    a=np.clip((x-t[i])[...,None]/d,0,1)
    p=values[i]*(1-smooth(a))+values[i+1]*smooth(a)+d*a*(1-a)*((1-a)*slopes[i]-a*slopes[i+1])
    return np.moveaxis(p,-1,0)
def normal(g,flip,wrap):
    a=np.gradient(g,axis=1)
    if wrap:a[:,0]=a[:,-1]=g[:,1]-g[:,-2]
    return norm(np.cross(a,np.gradient(g,axis=0)))*(-1 if flip else 1)
def blur(a,n):
    a=a.copy()
    for _ in range(n):
        a[1:-1]=(a[:-2]+a[1:-1]*2+a[2:])*.25
        a[:,1:-1]=(a[:,:-2]+2*a[:,1:-1]+a[:,2:])*.25
    return a
def photo(name):
    im=bpy.data.images.load(str(root/(name+'.png')))
    im.colorspace_settings.name='Non-Color'
    w,h=im.size
    raw=np.empty(w*h*4,'f')
    im.pixels.foreach_get(raw)
    im=bpy.data.images.remove(im)
    tab=raw.reshape(h,w,4)[::-1,:,:3]
    return lambda x,y:lerp(tab,x/(w-1),y/(h-1))
sheet=photo('Turnaround')
portrait=photo('Face')
def mix(a,b,x):return a+(b-a)*np.asarray(x)[...,None]
def fabric(color,fac=1):
    return np.clip(np.asarray(color)*fac,0,1)
wine=np.array([.373,.089,.105])
blue=np.array([.057,.161,.182])
gold=np.array([.81,.581,.293])
leather=np.array([.282,.149,.09])
ivory=np.array([.852,.757,.642])
hair=np.array([.196,.128,.086])
skin=np.array([.715,.49,.373])
parts=[]
class Patch:
    def __init__(self,name,group,g,rgb,cols,rows,width,height,rough=.61,metal=0,flip=True,wrap=True,gilt=False,depth=0,offset=0,sm=2):
        self.key=name;self.group=group;self.flip=bool(flip);self.wrap=wrap
        self.u,self.t=line(cols),line(rows)
        self.w,self.h=width,height
        self.tris=2*(len(self.u)-1)*(len(self.t)-1)
        g=world(g).astype('f')
        if wrap:g[:,-1]=g[:,0]
        self.v=lerp(blur(g,sm),*np.meshgrid(self.u,self.t))
        n=normal(g,flip,wrap)
        if offset:self.v+=norm(lerp(n,*np.meshgrid(self.u,self.t)))*offset
        if wrap:self.v[:,-1]=self.v[:,0]
        rgb=np.broadcast_to(rgb,g.shape).astype('f').copy()
        lum=rgb.mean(2)
        mask=smooth((rgb[...,0]-rgb[...,2]-.08)*7)*smooth((lum-.25)*5)*smooth((rgb[...,1]-rgb[...,2]-.016)*12) if gilt else 0
        u,t=uv(g.shape[1],g.shape[0])
        detail=lum-blur(lum,5)
        grain=sin(u*width*2.39+sin(t*23))*cos(t*height*2.4+sin(u*28))
        r=depth*(detail*1.44+mask*.38+grain*.016)*np.minimum(1,18*sin(pi*t))
        g+=n*r[...,None]
        rough=rough*(1-mask)+.349*mask+.026*grain-.137*detail
        metal=metal+(1-metal)*.706*mask+0*lum
        self.s=np.clip(np.concatenate([rgb*(1+.029*grain[...,None]),v(rough,metal)],2),0,1).astype('f')
        self.hi=g
        self.n=normal(g,flip,wrap)
        parts.append(self)
def box(x,k):return np.sign(x)*abs(x)**k
def loft(name,group,keys,c,r,w,h,dye,*,warp=None,power=1,res=None,**params):
    u,t=uv(*(res or (max(53,int(w*.854)),max(29,int(h*.74)))))
    a=(u-.5)*2*pi
    y=keys[0][0]+(keys[-1][0]-keys[0][0])*t
    x,z,wide,deep=curve(y,keys)
    g=v(x+wide*box(sin(a),power),y,z-deep*box(cos(a),power))
    if warp:g=warp(g,a,t)
    rgb=dye(g,a,t) if callable(dye) else dye
    return Patch(name,group,g,rgb,c,r,w,h,**params)
def tube(name,group,keys,c,r,w,h,dye,aspect=1,spin=0,**params):
    u,t=uv(max(42,round(w*.7)),max(37,round(h*.84)))
    path=np.array(keys,float)
    steps=np.r_[0,np.cumsum(np.linalg.norm(np.diff(path[:,:3],axis=0),axis=1))]
    x,y,z,rad=curve(t,np.column_stack([steps/steps[-1],path]))
    mid=v(x,y,z)
    axis=norm(np.gradient(mid,axis=0))
    ref=np.eye(3)[np.argmin(np.max(abs(axis),axis=(0,1)))]
    one=norm(np.cross(axis,ref))
    two=norm(np.cross(axis,one))
    a=2*pi*u+spin*t
    g=mid+(cos(a)[...,None]*one+aspect*sin(a)[...,None]*two)*np.maximum(.088,rad)[...,None]
    return Patch(name,group,g,dye(g,a,t) if callable(dye) else dye,c,r,w,h,flip=False,**params)
def oval(name,group,pos,dims,c,r,w,h,dye,power=1,**kw):
    x,y,z=pos;rx,ry,rz=dims
    return loft(name,group,[(y+ry*t,x,z,rx*f,rz*f) for t,f in [(-.997,.117),(-.81,.594),(0,1),(.81,.594),(.997,.117)]],c,r,w,h,dye,power=power,**kw)
def strands(col):
    def color(g,a,t):
        q=a*21+5.6*sin(4*t+a*3)
        return col*(1+.34*cos(q)+.25*cos(q*1.95+t*3)+.33*cos(a*5+6*t))[...,None]
    return color
def expand(a):return np.concatenate([a,a[:,:1]],axis=1)


# 얼굴 시트의 눈높이와 측면 코끝, 턱 아래의 기준선을 전신 시트에 맞춘다.
H="Head"
u,t=uv(809,529)
a=(u-.5)*2*pi
a-=.435*sin(a)
y=34+121*t
width,front,back=curve(y,[(34,5,-9,14),(47,29,-37,34),(59,34,-47,43),(76,35,-54,46),(84,35,-55,46),(91,35,-50,45),(100,36,-52,42),(111,34,-52,37),(121,34,-55,29),(133,33,-54,16),(141,30,-56,2),(148,21,-59,-16),(153,12,-55,-29),(155,3,-47,-41)])
x=width*sin(a)
d=cos(a)
c=np.maximum(0,d)
z=front+.5*(back-front)*(1-box(d,.813))
def bump(x0,y0,w,h):return exp(-((abs(x)-x0)/w)**2-((y-y0)/h)**2)
def faceform():
    ridge=4.01*bump(14,85-.105*abs(x),13,4.2)-3.56*bump(16,91,9.8,5)
    globe=3.93*bump(16.6,91.3,6.44,3.35)
    line=91.5-.05*(abs(x)-15)
    top=line-2.54*exp(-((abs(x)-16)/6.91)**2)
    eye=1.27*bump(16,top,7.54,.93)+.883*bump(16,line+2.16,6.92,.92)-.59*bump(16,top-1.68,7.08,.68)
    nose=13.6*bump(0,103,5.42,16.1)+7.737*bump(0,109,5.26,4.89)+6.18*bump(6.22,110.1,3.55,3.39)-2.45*bump(5.2,112.1,2.48,1.07)
    cheek=4.69*bump(20.1,100,11.17,7.23)-2.03*bump(24,113,8.6,8.3)
    lip=4.33*bump(1.86,122,12.44,7.37)+1.69*bump(3.09,124.7,7.3,1.66)+2.85*bump(1.3,128,8.6,2.03)-1.53*bump(0,126.56,11.7,.623)
    return ridge+globe+eye+nose+cheek+lip+3.08*bump(5,143,15,6)
z-=faceform()*c**.7
yy=y-5*(1-c)**1.68*smooth((y-118)/32)
frontcol=portrait(450+x*6.27+smooth((y-100)/20)*3,351+(y-91)*6.27)
sidecol=portrait(np.clip(1424+z*6.19,1028,1560),351+(yy-91)*6.21)
# 두상 시트에 있던 귓불이 조형 아래에서 겹쳐 보이지 않도록 턱선의 피부색으로 잇는다.
earmask=smooth((z+14)/9)*smooth((yy-101)/9)*smooth((132-yy)/9)
sidecol=mix(sidecol,portrait(1310+z*1.4,396+(yy-91)*5.1)*.73,earmask)
col=mix(sidecol,frontcol,smooth((d-.147)/.537))
col=mix(col,hair,smooth((z-4)/13))
ang=np.array([0,6,14,22,32,44,58,76,101,136,180])
angles=np.r_[-ang[:0:-1],ang]
us=np.interp(angles,np.rad2deg(a[0]),u[0])
ys=np.array([34,57,76,82,86,89,91.4,94,98,103,108.3,111.4,114,119,124,127,131,141,150,155])
Patch('얼굴',H,v(x,yy,z),col,us,(ys-34)/121,987,678,.574,depth=.228,sm=1)
for s in (-1,1):
    def whisker(g,a,t):
        return np.array([.18,.124,.093])*(1+.36*cos(20*a+t*11)+.164*sin(76*a-t*9)+.21*cos(a*7+t))[...,None]
    tube('콧수염',H,[(s*.85,116,-64,1.06),(s*6,119,-64.39,3.1),(s*13,123,-60.8,3.04),(s*19.7,125,-55.4,1.57),(s*23.3,123,-52.8,.86),(s*24,120,-51,.116)],5,6,88,148,whisker,aspect=.82,spin=.49,depth=.79)
build_head(Patch,portrait,sheet,mode!='high')
def tilt(g,a,t):
    x,y,z=np.moveaxis(g,-1,0)
    f=1.26*sin(11*a+7*t)+.83*cos(19*a-6*t)+.54*sin(45*a+4*t)
    f*=smooth(t/.22)
    return v(x+f*sin(a),y-.254*x+f*.46+2.4*sin(3*a+.3)*t-16.7*np.maximum(0,cos(a))**2*t**2-6*t*exp(-(a/.51)**2),z-f*cos(a))
def velvet(g,a,t):
    x,y,z=np.moveaxis(g,-1,0)
    col=sheet(294+np.clip((x+9)*.633,-43,41),np.clip(34+28*t-.157*x,41,61))
    base=sheet(268+16*sin(3*a+t),60+9*sin(a*2+5*t))
    return mix(wine*.477,base,.593)*(.934+.25*cos(15*a+t*6)+.136*cos(41*a-t*12)+.074*sin(63*a-17*t))[...,None]
loft('왼쪽이 올라간 벨벳 모자',H,[(31,1,3,.18,.19),(37,-3,3,36,43),(49,-10,4,52,55),(62,-13,3,62,63),(76,-14,1,62,61),(84,-11,1,47,57)],20,[0,.135,.358,.667,.87,1],535,187,velvet,warp=tilt,depth=1.38)
def medal(name,group,x,y,z,r):
    def die(g,a,t):
        px,py,pz=np.moveaxis(g,-1,0)
        return sheet(260+(px-x)*10.8/r,216+(py-y)*10.2/r)*1.13
    oval(name,group,(x,y,z),(r,r*.967,r*.433),9,3,151,96,die,rough=.332,metal=.73,depth=2.45)
medal('모자 핀',H,37,56,-48,12)
# 휘어진 깃대를 따라 앞뒤 깃판의 결을 갈라 놓는다.
u,t=uv(173,421)
xx,yy,zz,rad=curve(t,[(0,35,55,-49,1),(.18,51,25,-26,10),(.41,78,18,23,15),(.61,106,26,70,12),(.86,124,56,109,6),(1,123,96,116,.14)])
mid=v(xx,yy,zz)
side=norm(np.cross(np.gradient(mid,axis=0),[0,0,1]))
p=2*pi*u
lines=t*304-abs(cos(p))*17+.887*sin(112*t+cos(p)*4)
g=mid+(rad*cos(p)*(1+.036*sin(lines)+.061*sin(1.63*lines)+.074*cos(17*p+5*t)))[...,None]*side+v(0,0,rad*.36*sin(p)+.318*sin(lines))
Patch("타조 깃털",H,g,ivory*(.83+.181*sin(lines)+.106*cos(3.1*lines)+.109*sin(t*33+cos(p)*10))[...,None],6,12,141,356,.69,flip=True,depth=.95)
loft('목','Neck',[(116,0,-7,24,25),(140,0,-8,26,27),(172,0,-4,34,35),(195,0,0,41,42)],8,2,164,81,skin*.91)


B='Torso'
P='Hips'
belt='Abdomen'
def linen(g,a,t):
    return ivory*(.924+.065*cos(a*31+t*4)+.054*cos(a*57+t*6))[...,None]
def band(g,a,t):
    x,y,z=np.moveaxis(g,-1,0)
    return v(x,y+52*exp(-(a/.605)**2)*(1-t)**2,z-12*exp(-(a/.853)**2))
loft('리넨 칼라',B,[(144,0,-4,34,39),(159,0,-4,38,42),(182,0,-3,38,45),(211,0,-3,49,51)],14,3,318,86,linen,warp=band,depth=1.2)
def jacket(g,a,t):
    x,y,z=np.moveaxis(g,-1,0)
    f=cos(a*15+sin(t*6))+.52*cos(a*26+t*6.73)
    return v(x+f*sin(a)*2,y+35*exp(-(a/.49)**2)*(1-t)**4,z-2.08*f*cos(a)-12*cos(a)**4*sin(pi*t))
def bodice(g,a,t):
    x,y,z=np.moveaxis(g,-1,0)
    front=sheet(306+np.clip(x,-76,71),np.clip(y,173,376))
    inner=sheet(303+np.clip(x,-26,26),np.clip(y,251,374))
    front=mix(front,inner,smooth((268-y)/17)*smooth((abs(x)-10)/22))
    back=sheet(1236-np.clip(x,-71,69),np.clip(y-9,294,376))
    side=sheet(1212+21*sin(4*a),310+61*t)
    return mix(mix(back,front,smooth((cos(a)-.05)/.371)),side,smooth((.59-abs(cos(a)))/.319))*1.08
loft('비단 조끼와 재킷',B,[(162,0,1,37,44),(191,0,0,90,55),(222,0,1,106,64),(265,0,0,96,69),(318,0,4,83,63),(368,0,4,78,62),(399,0,4,79,60)],19,6,704,357,bodice,warp=jacket,power=.871,gilt=True,depth=2.9)
def skirt(g,a,t):
    x,y,z=np.moveaxis(g,-1,0)
    return sheet(1232+np.clip(81*sin(a),-67,67),np.clip(y,407,697))*.681
loft('안감',P,[(385,0,3,72,52),(456,0,0,74,60),(626,0,1,94,71),(753,0,1,114,86)],8,2,158,273,skirt)
for s in (-1,1):
    u,t=uv(514,394)
    y=389+t*376
    w,d,back=curve(y,[(389,79,61,2),(429,91,71,4),(497,104,82,4),(629,129,97,8),(765,152,116,10)])
    gap=11+25*smooth((y-406)/161)
    a=np.arcsin(gap/w)*(1-u)+u*(pi+.008)
    fold=sin(9*a+.153*sin(6*t)+s*.4)+.42*sin(16*a+.14*cos(t*7)+.71*s)
    x=(w+fold*(2.68+t*3.91))*sin(a)
    z=back-(d+fold*(3.44+4.2*t))*cos(a)-3.38*exp(-(a-.37)**2/.135)
    yy=y+(3.4*cos(a*9)+2.13*sin(a*4)-5.8*sin(a)**2)*t**3
    pix=267-(1-smooth((y-423)/139))*11-(x-gap)*(.879-.114*t)
    fg=sheet(np.clip(pix,304-(72+62*t),271),np.clip(y-2,405,762))
    bg=sheet(1233-s*np.minimum(x*(.939+.023*t),76+72*t),402+368*t)
    flanks=sheet(1228+69*sin((a-1.61)*2.18),402+366*t)
    col=mix(mix(fg,flanks,smooth((a-.664)/.46)),bg,smooth((a-2.073)/.55))*1.019
    Patch('금사 겉자락',P,v(x*s,yy,z),col,26,6,648,686,.646,flip=s>0,wrap=False,gilt=True,depth=3.08,offset=1.6)
u,t=uv(127,218)
x=(u-.5)*(65+1.44*t)
Patch('조끼 아래단',P,v(x,391+164*t+8*(1-abs(2*u-1)), -65-31*t-2*cos(5*pi*u)),sheet(306+x,408+t*137)*1.19,5,3,147,252,.562,wrap=False,gilt=True,depth=1.97)
def cape(g,a,t):
    x,y,z=np.moveaxis(g,-1,0)
    pleat=3.88*cos(14*a+t*.86)+1.52*sin(21*a-1.2*t)
    return v(x+pleat*sin(a)*t,y+(15*(1-cos(a))*.5+4.7*cos(a*16)-10*sin(a)**2-28*exp(-(a/.329)**2))*t**2+61*exp(-(a/.497)**2)*(1-t)**3,z-pleat*cos(a)*t)
def capedye(g,a,t):
    x,y,z=np.moveaxis(g,-1,0)
    tx=abs(x)
    sy=np.clip(y-(4.7*cos(a*16)-10*sin(a)**2)*t**2,156,276)
    px=341+np.clip((tx-33),3,95)
    px=357+77*smooth((tx-39)/115)
    fg=sheet(px,172+94*t)
    fg=mix(blue*.67,fg,smooth((t-.546)/.111))
    fg=mix(fg,blue*.736,smooth((.22-t)/.16))
    fg=mix(fg,blue*.636,smooth((41-tx)/12))
    bx=1237-np.clip(x,-25-t*120,25+t*120)
    bg=sheet(bx,np.clip(151+136*t,157,286))
    bg=mix(blue*.66,bg,smooth((1.42-abs(abs(a)-pi))/.57))
    side=sheet(764+51*sin(4*a),188+75*t)
    f=mix(bg,fg,smooth((cos(a)+.209)/.457))
    f=mix(f,side,smooth((.589-abs(cos(a)))/.384))
    f=mix(f,gold*.874,.83*exp(-((t-.976)/.014)**2))
    return f*1.02*(1+.084*cos(a*19+t*7))[...,None]
loft('태양 문장 어깨망토',B,[(154,0,-1,40,47),(178,0,1,82,61),(199,0,0,115,78),(224,0,0,135,88),(249,0,-1,144,93),(275,0,-1,153,96)],37,6,957,282,capedye,warp=cape,depth=2.43,gilt=True,power=.861,offset=1.69)
for s in (-1,1):medal('금장 단추',B,s*45,216,-86,12.35)
def thread(g,a,t):
    return gold*(.81+.31*cos(t*46*pi+a*2))[...,None]
tube('가슴 사슬',B,[(-45,216,-86,2),(-31,231,-97,2),(-17,240,-102,2),(0,243,-104,2),(17,240,-102,2),(31,231,-97,2),(45,216,-86,2)],4,9,58,247,thread,rough=.34,metal=.717,depth=1.44)
def beltcol(g,a,t):return sheet(1230+74*sin(a),381+t*18)*1.19
loft('통가죽 허리띠',belt,[(373,0,3,81,68),(378,0,3,84,71),(402,0,3,85,73),(406,0,3,83,71)],22,3,641,83,beltcol,power=.898,depth=1.38,gilt=True,offset=1.24)
def buckle(g,a,t):return sheet(304+np.clip(g[...,0],-21,21),377+37*t)*1.214
loft('사각 버클',belt,[(372,0,-72,18,4),(376,0,-72,22,6),(408,0,-72,22,6),(412,0,-72,19,4)],12,3,201,109,buckle,power=.276,depth=2.42,rough=.381,metal=.67)
for s in (-1,1):
    side='.L' if s==1 else '.R'
    upper='UpperArm'+side;lower='LowerArm'+side;palm='Fist'+side
    leg='UpperLeg'+side;shin='LowerLeg'+side;foot='Foot'+side
    def keys(rows):return [(y,s*x,z,w,d) for y,x,z,w,d in rows]
    def sleeve(g,a,t):
        x,y,z=np.moveaxis(g,-1,0)
        amp=(1.14+3.06*sin(pi*t))*cos(11*a+sin(t*4))+.96*cos(17*a-.55*t)
        return v(x+amp*sin(a),y+2.08*sin(9*a)*smooth(t),z-amp*cos(a))
    def silk(g,a,t):
        x,y,z=np.moveaxis(g,-1,0)
        xx=np.interp(y,[224,290,327,354,383,399,455,488],[189,189,177,175,171,163,157,156])
        rx=np.interp(y,[240,295,337,356,381,390,410,465,487],[8,11,24,29,18,11,13,11,10])
        dye=sheet(xx+sin(a)*rx,np.where(y<302,302+(302-y)*.566,np.minimum(y,476)))
        contrast=smooth((dye[...,0]-dye[...,1]-.03)*15)
        patterned=sheet(178+21*sin(a),317+58*t)
        cuff=sheet(157+10*sin(a),404+69*t)
        dye=mix(patterned,cuff,smooth((y-384)/6))
        dye=mix(dye,sheet(1234+49*sin(2*a),415+223*t),.442)
        band=smooth((y-458)/9)*smooth((481-y)/6)
        return mix(mix(wine*.56,dye,.81),cuff,band)
    loft('주름 소매',upper,keys([(213,92,3,15,19),(246,104,3,28,32),(272,108,3,31,33),(301,120,5,38,42),(336,127,6,43,46),(362,130,5,42,47),(382,132,4,37,39),(397,133,3,22,25),(407,134,1,21,21)]),14,7,357,334,silk,warp=sleeve,depth=3.06,gilt=True)
    loft('손목 소매',lower,keys([(378,133,1,28,31),(396,134,1,29,31),(434,141,-7,22,25),(466,146,-14,18,21),(483,147,-17,21,21)]),10,4,243,179,silk,depth=1.72,gilt=True)
    cuff=loft('리넨 주름단',lower,keys([(474,147,-16,18,19),(480,147,-17,17,18),(493,147,-19,20,21),(503,147,-21,25,25)]),12,3,157,62,linen,warp=sleeve,depth=1.6)
    # 소매의 바깥 단면을 단순화해도 주름단 윗부분이 겉으로 튀어나오지 않게 한다.
    for i,factor in enumerate((.72,.81)):
        pivot=cuff.v[i,:-1].mean(0)
        cuff.v[i]=mix(pivot,cuff.v[i],factor)
    build_hand(Patch,s,palm,sheet,mode!='high')
    def pants(g,a,t):
        x,y,z=np.moveaxis(g,-1,0)
        return sheet(235+24*sin(a),779+abs((y-779+74)%148-74))*1.23
    loft('바지',leg,keys([(587,51,4,31,34),(636,62,4,32,38),(725,65,-2,32,34),(794,66,-2,29,30)]),7,2,136,200,pants)
    loft('바지 밑단',shin,keys([(743,65,-2,29,30),(797,66,2,34,37),(831,68,5,34,38),(855,70,6,29,31),(871,71,8,28,28)]),8,4,181,158,pants,warp=sleeve,depth=2.2)
    def boot(g,a,t):
        x,y,z=np.moveaxis(g,-1,0)
        dye=sheet(230+sin(a)*(18+8*smooth((896-y)/14)),np.clip(y,864,979))
        side=sheet(731+np.clip(z,-60,58),np.clip(y,887,1001))
        return mix(leather*.73,mix(dye,side,smooth((y-972)/24)*smooth((.94-abs(cos(a)))/.6)),.7)*.962
    loft('장화',shin,keys([(855,72,7,33,35),(885,73,6,34,36),(898,73,6,34,36),(903,73,6,28,30),(916,74,5,26,30),(941,76,4,25,30),(969,78,1,30,36),(988,79,0,24,26)]),10,[0,.235,.334,.389,.686,1],234,185,boot,depth=2.45)
    loft('구두',foot,keys([(947,77,1,23,25),(964,80,-7,29,43),(984,84,-29,33,72),(998,86,-32,35,76),(1008,86,-32,34,76)]),12,4,271,102,boot,power=.756,depth=1.73)
    loft('가죽 밑창',foot,keys([(1000,86,-33,36,78),(1013,86,-33,35,78),(1014,86,-33,.37,.79)]),10,[0,.92,1],214,33,leather*.53,power=.716)


sc=high
sc.cycles.samples=9 if mode!='final' else 18
sc.cycles.use_denoising=True
sc.cycles.max_bounces=4
sc.render.resolution_percentage=100
sc.render.image_settings.file_format='PNG'
def aim(ob,focus):
    ob.rotation_euler=(Vector(focus)-ob.location).to_track_quat('-Z','Y').to_euler()
cam=bpy.data.objects.new('제품 카메라',bpy.data.cameras.new('직교 투영'))
sc.collection.objects.link(cam)
cam.data.type='ORTHO'
sc.camera=cam
lights=[]
for i,(pos,energy,tint) in enumerate([((-1.46,-2.31,3.32),225,(1,.863,.73)),((1.72,-1.86,1.87),111,(.769,.884,1)),((1.52,1.41,3.16),312,(1,.856,.707)),((-1.4,1.64,2.41),144,(.74,.89,1))]):
    data=bpy.data.lights.new('Softbox','AREA')
    data.energy=energy;data.color=tint;data.size=2.2
    ob=bpy.data.objects.new(data.name,data)
    sc.collection.objects.link(ob)
    ob.location=pos
    aim(ob,(0,0,1.02))
    lights.append(ob)
def shot(label,yaw=0,center=(0,510,0),height=1067,w=654,h=1310,k=K):
    cam.location=Vector(world(np.array(center)+[sin(yaw)*2950,0,-cos(yaw)*2950])*k)
    aim(cam,world(np.array(center))*k)
    cam.data.ortho_scale=height*k*max(1,w/h)
    sc.render.resolution_x=w
    sc.render.resolution_y=h
    sc.render.filepath=str(work/(label+'.png'))
    bpy.ops.render.render(write_still=True)
def setup():
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                s=area.spaces.active
                s.overlay.show_overlays=False
                s.shading.type='MATERIAL'
                s.shading.studio_light='studio.exr'
                s.region_3d.view_location=(0,0,.94)
                s.region_3d.view_distance=2.81
                s.region_3d.view_perspective='ORTHO'
                s.region_3d.view_rotation=Vector((.245,1,-.044)).to_track_quat('-Z','Y')
if mode!='high':
    for light,scale in zip(lights,[.742,.442,.438,.426]):
        light.data.energy*=scale
        light.data.size=2.85
if mode=='high':
    from high_detail import refine, finish
    setup()
    refine(parts,sheet,portrait)


# 시트의 세로축은 아래쪽이 양수다. 두상 세부 조형과 게임용 베이크에 같은 단면을 사용한다.
def proportion(q,g):
    x,z,h=np.moveaxis(g,-1,0)
    y=1015-h
    if q.key=='목':
        # 귀 아래에서 시작해 쇄골까지 이어지게 하고 목의 앞면은 셔츠 안으로 내린다.
        x*=.92-.12*smooth((y-145)/42)
        z[:]=z*(.94-.15*smooth((y-139)/45))-1
        h+=13*smooth((185-y)/54)-12*smooth((y-153)/42)
        # 귓밑에서 쇄골로 이어지는 근육과 후두의 완만한 양감을 노멀맵에 옮긴다.
        side=exp(-((abs(x)-.289*(211-y))/5.4)**2)
        front=exp(-(x/6.4)**2-((y-159)/8.5)**2)
        mask=smooth(-z/18)*smooth((y-122)/24)*smooth((197-y)/21)
        z-=(1.63*side+1.86*front)*mask
        if g is q.hi:
            q.s[...,:3]*=(.92+.072*mask*side+.049*mask*front+.032*cos(.23*y+.35*x)*mask)[...,None]
    elif getattr(q,'group',None)=='Head':
        # 모자와 깃털 끝의 높이를 보존하고 아래턱의 각만 조금 더 좁힌다.
        x*=.907-.047*smooth((y-113)/27)
        z[:]=.916*z-4.5
        h+=.079*y
    elif q.key in ('바지','바지 밑단','장화','구두','가죽 밑창','주름 가죽 장화','장화 시접','가죽 솔기',
                   '발등 가죽','앞코 시접','구두 박음선','구두 앞코 장식','앞코 가장자리','이중 밑창','밑창 테두리','뒤축','앞축'):
        # 다리마다 중심축을 잡아 바짓단과 장화의 겹침, 발바닥 높이와 발 길이를 보존한다.
        axis=np.sign(x)*np.interp(y,[587,725,800,901,945,1000],[51,65,66,73,76,86])
        x[:]=axis+(x-axis)*(.872+.034*smooth((y-933)/47))
        z[:]=z*(.873+.127*smooth((y-921)/58))
    elif y.min()<249:
        # 뒷깃과 망토가 턱 옆을 가리지 않도록 목 둘레만 낮추고 바깥 어깨는 고정한다.
        drop=8*smooth((226-y)/65)*smooth((113-abs(x))/76)
        h-=drop
        if mode!='high':
            if q.key=='리넨 칼라':
                h+=4
            else:
                z*=1-.158*smooth((249-y)/77)
            x*=1-.086*smooth((218-y)/52)

for q in parts:
    proportion(q,q.hi)
    if mode!='high':
        proportion(q,q.v)
        q.n=normal(q.hi,q.flip,q.wrap)

if mode not in ('game','rig'):
    setup()
    mat=bpy.data.materials.new('상인 원형')
    mat.use_nodes=True
    nodes=mat.node_tree.nodes;link=mat.node_tree.links.new
    shader=nodes.get('Principled BSDF')
    for channel,key in [('원색','Base Color'),('거칠기','Roughness'),('금속','Metallic')]:
        nd=nodes.new('ShaderNodeAttribute')
        nd.attribute_name=channel
        nd.location=(-403,348-236*['원색','거칠기','금속'].index(channel))
        link(nd.outputs[0 if channel=='원색' else 2],shader.inputs[key])
    original=[]
    count=0
    for q in parts:
        g=q.hi
        m,n=g.shape[:2]
        cols=n-int(q.wrap)
        data=bpy.data.meshes.new(q.key)
        verts=g[:,:cols].reshape(-1,3)
        ids=np.arange(m*cols).reshape(m,cols)
        if q.wrap:ids=np.concatenate([ids,ids[:,:1]],axis=1)
        face=v(ids[:-1,:-1],ids[:-1,1:],ids[1:,1:],ids[1:,:-1]).reshape(-1,4)
        if hasattr(q,'rows'):
            face=face.reshape(m-1,n-1,4)[(np.arange(m-1)+1)%q.rows!=0].reshape(-1,4)
        if q.flip:face=face[:,::-1]
        data.vertices.add(len(verts))
        data.vertices.foreach_set('co',(verts*K).astype('f').ravel())
        data.loops.add(face.size)
        data.loops.foreach_set('vertex_index',face.astype(np.int32).ravel())
        data.polygons.add(len(face))
        data.polygons.foreach_set('loop_start',np.arange(0,face.size,4,dtype=np.int32))
        data.polygons.foreach_set('use_smooth',np.ones(len(face),bool))
        data.update(calc_edges=True)
        count+=len(face)*2
        rgb=q.s[:,:cols].reshape(-1,5)
        a=data.color_attributes.new(name='원색',type='BYTE_COLOR',domain='POINT')
        a.data.foreach_set('color_srgb',np.column_stack([rgb[:,:3],np.ones(len(rgb))]).astype('f').ravel())
        for idx,key in [(3,'거칠기'),(4,'금속')]:
            data.attributes.new(key,'FLOAT','POINT').data.foreach_set('value',rgb[:,idx].copy())
        data.materials.append(mat)
        o=bpy.data.objects.new(q.key,data)
        sc.collection.objects.link(o)
        original.append(o)
    log('High triangles',count)
    if mode=='high':
        finish(sc,lights,mat,shot,work,original)
        raise SystemExit(0)
    if mode=='face':
        shot('Head',0,(0,101,-10),210,845,795)
        shot('Profile',pi/2,(0,101,-10),210,845,795)
    else:
        shot('HighFront',0,w=850,h=1700)
        shot('HighSide',pi/2,w=850,h=1700)
        shot('HighBack',pi,w=850,h=1700)
        shot('HighFace',-.33,(0,155,-8),318,1040,996)
        if mode=='final':
            shot('HighHero',-.44,w=974,h=1712)
            shot('HighFront',0,w=850,h=1700)
            sc.render.filepath="//Merchant.png"
            bpy.ops.wm.save_as_mainfile(filepath=str(work/'Merchant_High.blend'),compress=True)
    for o in original:bpy.data.objects.remove(o,do_unlink=True)


size=2048
pad=7
def pack(mult):
    ht=np.zeros(size,int)
    for q in sorted(parts,key=lambda q:-q.h):
        w,h=round(q.w*mult)+pad*2,round(q.h*mult)+pad*2
        row=np.lib.stride_tricks.sliding_window_view(ht,w).max(1)
        x=row.argmin();y=row[x]
        if y+h>size:return False
        q.rect=[int(x+pad),int(y+pad),w-pad*2,h-pad*2]
        ht[x:x+w]=y+h
    return True
for factor in np.arange(1.1,.4,-.006):
    if pack(factor):break
assert pack(factor)
log('atlas',factor,sum(q.rect[2]*q.rect[3] for q in parts)/size**2)
def mesh():
    verts=[];tri=[];uvs=[];n=0
    caps=[];cap_uv=[]
    shared={}

    for p0 in parts:
        x,y,w,h=p0.rect
        m,k=p0.v.shape[:2]
        vs=p0.v[:,:k-int(p0.wrap)].reshape(-1,3)
        idx=np.arange(m*k).reshape(m,k)
        uvgrid=v(*np.meshgrid((x+(p0.u-p0.u[0])/(p0.u[-1]-p0.u[0])*w)/size,(y+(p0.t-p0.t[0])/(p0.t[-1]-p0.t[0])*h)/size))
        ids=v(idx[:-1,:-1],idx[:-1,1:],idx[1:,1:],idx[1:,:-1]).reshape(-1,4)
        ti=ids[:,[0,1,2,0,2,3]].reshape(-1,3)
        if p0.flip:ti=ti[:,::-1]
        faces=np.arange(len(vs)).reshape(m,-1)
        if p0.wrap:faces=expand(faces)
        # 손의 경계 정점만 합친다. UV는 모서리마다 보존한다.
        keep=[]
        indices=[]
        for j,pt in enumerate(vs):
            boundary=(p0.key=='손가락' and j<k-1) or (p0.key=='손등과 장심' and j>=len(vs)-k+1)
            key=tuple(pt)
            if boundary and key in shared:
                indices.append(shared[key])
            else:
                if boundary:shared[key]=n
                keep.append(j)
                indices.append(n)
                n+=1
        p0.indices=np.array(indices)
        p0.keep=np.array(keep)
        p0.vid=p0.indices[faces.ravel()[ti]]
        tri.append(p0.vid)
        verts.append(vs[p0.keep])
        uvs.append(uvgrid.reshape(-1,2)[ti])
        if p0.key in ('손가락','엄지'):
            # 끝 단면은 남은 UV 여백에 배치한다. 손가락 측면과 반대 순서로 공유 모서리를 돈다.
            fan=np.array([[0,1,2],[0,2,5],[5,2,3],[5,3,4]])
            if p0.flip:fan=fan[:,::-1]
            caps.append(p0.indices[-6:][fan])
            a=np.arange(6)*pi/3
            cap_uv.append((v(x+w*.5+2*cos(a),y+h+3.5+2*sin(a))/size)[fan])
    verts=np.concatenate(verts);tri=np.concatenate(tri+caps)
    uvs.extend(cap_uv)
    data=bpy.data.meshes.new("Merchant_LOD0")
    data.from_pydata((verts*K).tolist(),[],tri.tolist())
    data.update()
    data.polygons.foreach_set("use_smooth",np.ones(len(tri),bool))
    layer=data.uv_layers.new(name='UV0')
    layer.data.foreach_set("uv",np.concatenate(uvs).astype('f').ravel())
    ob=bpy.data.objects.new("Low_Merchant",data)
    high.collection.objects.link(ob)
    data.calc_tangents(uvmap="UV0")
    def arr(name,k=3):
        a=np.empty(len(data.loops)*k,'f')
        data.loops.foreach_get(name,a)
        return a.reshape(-1,3,k)
    tn=arr('tangent');nn=arr('normal');bb=np.cross(nn,tn)*arr('bitangent_sign',1)
    i=0
    for q in parts:
        q.basis=np.concatenate([tn[i:i+q.tris],bb[i:i+q.tris],nn[i:i+q.tris]],axis=2)
        i+=q.tris
    data.free_tangents()
    area=np.array([poly.area for poly in data.polygons])
    log("low",n,len(tri),area.min(),sum(area<1e-10))
    assert len(tri)==6380,len(tri)
    for q in parts:
        log(q.key,q.tris,q.rect)
    return ob
game=mesh()


def tile(q,w,h):
    u,t=np.meshgrid((np.arange(w)+.5)/w,(np.arange(h)+.5)/h)
    t=q.t[0]+t*(q.t[-1]-q.t[0])
    surf=lerp(q.s,u,t)
    hn=norm(lerp(q.n,u,t))
    def cell(xs,x):
        i=np.clip(np.searchsorted(xs,x)-1,0,len(xs)-2)
        return i,(x-xs[i])/(xs[i+1]-xs[i])
    i,fu=cell(q.u,u);j,fv=cell(q.t,t)
    tri=(j*(len(q.u)-1)+i)*2+(fv>fu)
    weights=v(1-np.maximum(fu,fv),np.where(fv>fu,fu,fu-fv),np.where(fv>fu,fv-fu,fv))
    if q.flip:weights=weights[...,::-1]
    base=sum(q.basis[tri,c]*weights[...,c:c+1] for c in range(3))
    nn=norm(base[...,6:]);tt=norm(base[...,:3]);bb=norm(base[...,3:6])
    if q.key=='손가락':
        hn=norm(mix(nn,hn,smooth((t-.1)/.22)*smooth((1-t)/.15)))
    elif q.key=='손등과 장심':
        hn=norm(mix(nn,hn,smooth((.928-t)/.32)))
    elif q.key=='옆머리':
        hn=norm(mix(nn,hn,.58))
    dz=dot(hn,nn)
    tang=norm(v(dot(hn,tt),dot(hn,bb),np.maximum(.12,dz)))
    return np.concatenate([surf[...,:3],.5+.5*tang,np.ones((h,w,1)),surf[...,3:]],axis=-1)
atlas=np.zeros((size,size,9),'f')
atlas[...,3:]=[.5,.5,1,1,.5,0]
for q in parts:
    x,y,w,h=q.rect
    data=tile(q,w,h)
    atlas[y-pad:y+h+pad,x-pad:x+w+pad]=np.pad(data,((pad,pad),(pad,pad),(0,0)),mode='edge')
    if q.key in ('손가락','엄지'):
        center=x+w//2
        atlas[y+h:y+h+pad,center-4:center+5,:3]=data[-1,:,:3].mean(0)
        atlas[y+h:y+h+pad,center-4:center+5,3:6]=[.5,.5,1]
log('atlas built')


for o in list(high.objects):
    if o!=game and o.type not in ('LIGHT','CAMERA'):o.hide_render=True
bpy.ops.object.select_all(action='DESELECT')
game.select_set(True)
bpy.context.view_layer.objects.active=game
mat=bpy.data.materials.new('Raiment')
mat.use_nodes=True
game.data.materials.append(mat)
nodes=mat.node_tree.nodes
link=mat.node_tree.links.new
bs=nodes.get("Principled BSDF")
bpy.context.preferences.filepaths.save_version=0
def ambient():
    im=bpy.data.images.new('Occlusion',width=size,height=size,alpha=False,float_buffer=True)
    im.colorspace_settings.name="Non-Color"
    tx=nodes.new("ShaderNodeTexImage")
    tx.image=im
    nodes.active=tx
    high.cycles.samples=20
    high.cycles.use_adaptive_sampling=False
    high.cycles.device='CPU'
    high.world.light_settings.distance=.125
    bpy.ops.object.bake(type='AO',use_clear=True,margin=pad,margin_type='EXTEND',use_selected_to_active=False)
    pixels=np.empty(size*size*4,'f')
    im.pixels.foreach_get(pixels)
    ao=pixels.reshape(size,size,4)[...,0]
    log('AO',np.percentile(ao,[0,10,25,50,75,95,100]))
    np.save(work/'ao.npy',ao)
    nodes.remove(tx)
    bpy.data.images.remove(im)
if mode in ['final','game','rig']:ambient()
if (work/'ao.npy').exists():
    ao=np.load(work/'ao.npy')
    for q in parts:
        x,y,w,h=q.rect
        px=ao[y:y+h,x:x+w].copy()
        px=blur(px,2)
        atlas[y-pad:y+h+pad,x-pad:x+w+pad,6]=np.pad(.23+.77*np.sqrt(np.clip(px,0,1)),pad,mode='edge')
imgs=[]
for i,nm in enumerate(['BaseColor','Normal','ORM']):
    img=bpy.data.images.new("Merchant_"+nm,width=size,height=size,alpha=False,float_buffer=False)
    img.colorspace_settings.name='Non-Color'
    rgba=np.ones((size,size,4),'f')
    rgba[...,:3]=np.clip(atlas[...,3*i:3*i+3],0,1)
    img.pixels.foreach_set(rgba.ravel())
    img.update()
    img.file_format='PNG'
    img.filepath_raw=str(out/(nm+'.png'))
    img.save()
    bpy.data.images.remove(img)
    img=bpy.data.images.load(str(out/(nm+'.png')),check_existing=False)
    img.name="Merchant_"+nm
    img.colorspace_settings.name='sRGB' if i==0 else 'Non-Color'
    imgs.append(img)
    tex=nodes.new('ShaderNodeTexImage')
    tex.image=img
    tex.location=(-885,383-i*330)
    if i==0:
        link(tex.outputs[0],bs.inputs['Base Color'])
    elif i==1:
        node=nodes.new('ShaderNodeNormalMap')
        node.location=(-512,0)
        link(tex.outputs[0],node.inputs[1])
        link(node.outputs[0],bs.inputs['Normal'])
    else:
        split=nodes.new("ShaderNodeSeparateColor")
        split.location=(-512,-253)
        link(tex.outputs[0],split.inputs[0])
        link(split.outputs[1],bs.inputs["Roughness"])
        link(split.outputs[2],bs.inputs["Metallic"])
log('maps')
sc.cycles.samples=15 if mode=='final' else 8
sc.cycles.use_adaptive_sampling=True
if mode!='rig':
    shot('GameHair',2.52,(0,101,5),202,776,811)
    shot('GameFingers',.44,(140,537,-22),146,717,819)
    shot('GameHand',1.37,(141,534,-23),171,664,762)
    shot('GameEar',1.571,(0,101,0),209,747,730)
    shot('Front',0,w=850,h=1700)
    shot('Side',pi/2,w=850,h=1700)
    shot('Back',pi,w=850,h=1700)
    shot('Face',-.33,(0,155,-8),318,1040,996)
    shot('Hero',-.44,w=974,h=1712)
    if mode=='final':
        clay=bpy.data.materials.new('면 구성')
        clay.use_nodes=True
        nd=clay.node_tree.nodes
        wf=nd.new('ShaderNodeWireframe')
        wf.use_pixel_size=True
        wf.inputs[0].default_value=1.07
        blend=nd.new('ShaderNodeMixRGB')
        blend.inputs[1].default_value=(.366,.31,.26,1)
        blend.inputs[2].default_value=(.016,.012,.011,1)
        clay.node_tree.links.new(wf.outputs[0],blend.inputs[0])
        clay.node_tree.links.new(blend.outputs[0],nd.get('Principled BSDF').inputs[0])
        game.data.materials[0]=clay
        shot('Wire',0,w=850,h=1700)
        game.data.materials[0]=mat


# 상용 장면과 분리한 원본 팩에서 골격 및 점검할 클립만 남긴다.
source=next((Path(os.environ.get('MMO_ART_SOURCE',Path.home()/'.cache/mmo-art-sources'))/'character-pack').rglob('OldClassy_Male.fbx'))
prev=set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=str(source),use_anim=True)
added=set(bpy.data.objects)-prev
arm=next(o for o in added if o.type=='ARMATURE')
for ob in added:
    if ob!=arm:bpy.data.objects.remove(ob,do_unlink=True)
arm.animation_data_clear()
arm.data.bones['Body'].name='Body1'
for b in arm.pose.bones:b.matrix_basis.identity()
arm.data.display_type='STICK'
bpy.context.view_layer.update()
J=2.5/985
# 시트의 어깨와 팔꿈치, 손목 기준선을 골격에 옮긴다. 원본 동작의 회전축은 보존한다.
bpy.context.view_layer.objects.active=arm
arm.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
bones=arm.data.edit_bones
for sign,side in ((1,'.L'),(-1,'.R')):
    chain=[bones[k+side] for k in ('UpperArm','LowerArm','Fist')]+[bones['Fist'+side+'_end']]
    axes=[b.vector.normalized() for b in chain]
    pivot=Vector((sign*.274,-.004,1.958))
    shoulder=bones['Shoulder'+side]
    shoulder.translate(pivot-shoulder.tail)
    for b,axis,length in zip(chain,axes,(.358,.279,.225,.225)):
        b.use_connect=False
        b.head=pivot
        b.tail=pivot+axis*length
        pivot=b.tail.copy()
bpy.ops.object.mode_set(mode='OBJECT')
bpy.context.view_layer.update()
names={}
def skinning(q,pt):
    x,y,z=pt
    tag=q.group
    s=1 if x>0 else -1
    side='.L' if s==1 else '.R'
    if tag.startswith(('UpperArm','LowerArm','Fist')):
        s=1 if tag.endswith('.L') else -1
        side=tag[-2:]
        # 손목과 주름단을 같은 관절에 붙이고 팔꿈치 주변에만 회전 가중치를 나눈다.
        ref=np.interp(y,[213,246,272,301,336,362,382,397,434,466,483,503,581],
                      [92,104,108,120,127,130,132,134,141,146,147,147,147])
        reach=np.interp(y,[208,246,385,492,581],[.182,.274,.632,.911,1.136])
        bend=smooth((y-348)/74)
        hand=smooth((y-483)/32)
        groups={'UpperArm'+side:1-bend,'LowerArm'+side:bend-hand,'Fist'+side:hand}
        # 동작의 안쪽 회전에 맞춰 팔의 단면을 연속적으로 돌려 엄지가 앞을 향하게 한다.
        twist=.57+.53*smooth((y-330)/155)
        radial=J*(s*x-ref)
        depth=J*(z-np.interp(y,[246,357,393,490,548],[3,5,2,-10,-13]))
        lateral=radial*cos(twist)-depth*sin(twist)
        forward=radial*sin(twist)+depth*cos(twist)
        plane=np.interp(y,[246,385,492,581],[-.004,.012,.003,-.007])
        axis=np.interp(y,[385,492],[1.958,1.952])
        return (s*reach,plane+forward,axis+lateral),groups
    xyz=world(np.array([x,y,z]))*J
    if tag in ('Hips','Abdomen') or tag=='Torso':
        if tag=='Torso':
            amt=smooth((y-276)/107)
            return xyz,{'Torso':1-amt,'Abdomen':amt}
        shift=smooth((y-401)/93)
        stride=smooth((y-529)/217)*(.096+.709*smooth(abs(x)/93))
        if y>522:xyz[1]*=1+.08*smooth((y-522)/170)
        return xyz,{'Abdomen':1-shift,'Hips':shift-stride,'UpperLeg'+side:stride}
    if tag.startswith(('UpperLeg','LowerLeg','Foot')):
        xyz[0]+=s*J*np.interp(y,[587,726,847,1015],[0,3,4,1])
        shin=smooth((y-742)/98)
        heel=smooth((y-924)/57)
        if tag.startswith('Foot'):heel=1
        if y<655:
            xyz[2]=min(xyz[2],1.028)

        return xyz,{'UpperLeg'+side:1-shin,'LowerLeg'+side:shin-heel,'Foot'+side:heel}
    if tag=='Neck':
        # 아랫단은 셔츠와 함께 회전시켜 몸을 기울일 때 깃 안쪽이 벌어지지 않게 한다.
        head=smooth((172-y)/52)
        torso=smooth((y-139)/58)
        return xyz,{'Torso':torso,'Neck':1-head-torso,'Head':head}
    return xyz,{tag:1}
for q in parts:
    points=q.v[:,:q.v.shape[1]-int(q.wrap)].reshape(-1,3)
    for idx,pt in zip(q.indices[q.keep],local(points[q.keep])):
        idx=int(idx)
        pos,weights=skinning(q,pt)
        game.data.vertices[idx].co=pos
        assert abs(sum(weights.values())-1)<1e-5 and min(weights.values())>=0
        for b,weight in weights.items():
            if weight<=1e-6:continue
            assert b in arm.data.bones
            if b not in names:names[b]=game.vertex_groups.new(name=b)
            names[b].add([idx],float(weight),'REPLACE')
game.data.update()
game.parent=arm
game.matrix_parent_inverse=arm.matrix_world.inverted()
game.modifiers.new('Rig','ARMATURE').object=arm
bpy.context.view_layer.update()
log('bound',len(arm.data.bones),len(names),game.dimensions[:])
bpy.ops.object.select_all(action='DESELECT')
for o in (game,arm):o.select_set(True)
bpy.context.view_layer.objects.active=game
assert len(game.data.polygons)<=6386
bpy.ops.export_scene.fbx(filepath=str(out/'Merchant.fbx'),use_selection=True,object_types={'ARMATURE','MESH'},apply_scale_options='FBX_SCALE_NONE',use_tspace=True,mesh_smooth_type="FACE",add_leaf_bones=False,bake_anim=False,path_mode='STRIP')
for img in imgs:
    img.pack()
    img.filepath='//'+Path(img.filepath).name
for o in lights:
    o.location*=J/K
    o.data.energy*=(J/K)**2
    o.data.size*=J/K
sc.cycles.samples=12 if mode=='final' else 6
shot('Bind',0,(0,509,0),1090,1190,904,J)
arm.data.bones['Body1'].name='Body'
# 자세를 바꾼 뒤에도 원형의 손끝·팔꿈치 높이를 유지하는지 허리띠 기준으로 잰다.
def select_parts(predicate):
    return np.concatenate([q.vid for q in parts if predicate(q)])
belt_vertices=np.unique(select_parts(lambda q:q.key=='통가죽 허리띠'))
hands=[np.unique(select_parts(lambda q:q.group=='Fist'+side)) for side in ('.L','.R')]
# 대기 동작 전체에서 턱이 셔츠에 묻히지 않는지 시트 좌표로 검사한다.
face_ids=select_parts(lambda q:q.key=='얼굴')
collar_ids=select_parts(lambda q:q.key=='리넨 칼라')
cuffs=[q.vid for q in parts if q.key=='바지 밑단']
proportions=[]
def check_idle(key,points):
    if key=='Idle':
        chin=points[face_ids,2].min()
        gap=(chin-points[collar_ids,2].max())/J
        width=np.ptp(points[face_ids,0])/J
        leg=max(np.ptp(points[ids,0]) for ids in cuffs)/J
        proportions.append((gap,width,leg))
        waist=points[belt_vertices,2].mean()
        for side,hand in zip(('.L','.R'),hands):
            elbow=arm.pose.bones['LowerArm'+side].head.z
            finger=points[hand,2].min()
            checks.append((abs(elbow-waist)/J,(waist-finger)/J))
checks=[]
actions={}
for act in bpy.data.actions:
    key=act.name.split('|')[-1]
    ad=arm.animation_data_create()
    ad.action=act
    ad.action_slot=act.slots[0]
    startframe,endframe=map(int,act.frame_range)
    for fr in range(startframe,endframe+1):
        sc.frame_set(fr)
        ev=game.evaluated_get(bpy.context.evaluated_depsgraph_get())
        xyz=np.empty(len(ev.data.vertices)*3,'f')
        ev.data.vertices.foreach_get('co',xyz)
        assert np.isfinite(xyz).all() and abs(xyz).max()<10
        check_idle(key,xyz.reshape(-1,3))
    actions[key]=endframe-startframe+1
    if key in ('Idle','Walk','PickUp','SitDown'):
        sc.frame_set(startframe+round(.38*(endframe-startframe)))
        assert np.isfinite(arm.pose.bones['Hips'].head[:]).all()
        points=[Vector(p) for p in game.evaluated_get(bpy.context.evaluated_depsgraph_get()).bound_box]
        focus=local(np.array(sum(points,Vector())/8)/J)
        if key=='Idle':
            shot('IdleFront',0,(0,510,0),1067,850,1700,J)
            shot('IdleSide',pi/2,(0,510,0),1067,850,1700,J)
            shot('IdleBack',pi,(0,510,0),1067,850,1700,J)
        height_px=1460 if mode=='final' else 945
        shot(key,-.39 if key=='Idle' else .873,focus,1130 if key in ('Idle','Walk') else 1379,round(height_px*.78),height_px,J)
log('motions',actions)
# 시트에서 허리띠 중앙은 390, 가장 긴 손가락 끝은 581 부근이다.
assert len(checks)==2*actions['Idle']
log('idle collar gap, face and calf width',np.min(proportions,axis=0),np.max(proportions,axis=0))
assert all(3<gap<16 and 61<width<67 and 57<leg<67 for gap,width,leg in proportions)
assert all(elbow<25 and abs(finger-191)<15 for elbow,finger in checks)
log('arm check',np.min(checks,axis=0),np.max(checks,axis=0),sum(actions.values()))
arm.animation_data_clear()
arm.data.bones['Body'].name='Body1'
for b in arm.pose.bones:b.matrix_basis.identity()
for act in list(bpy.data.actions):bpy.data.actions.remove(act)
for ob in lights+[cam]:bpy.data.objects.remove(ob,do_unlink=True)
sc.name='Merchant LOD0'
sc.render.filepath='//Merchant.png'
bpy.context.view_layer.update()
setup()
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            s=area.spaces.active
            s.region_3d.view_distance=4.67
            s.region_3d.view_location=(0,0,1.24)
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active=game
bpy.ops.outliner.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Merchant_LOD0.blend'),compress=True,relative_remap=False)
info=dict(high=sum(2*(len(q.hi)-1)*(q.hi.shape[1]-1) for q in parts),low=len(game.data.loop_triangles),equipment=0,resolution=size)
(work/'summary.json').write_text(json.dumps(dict(stats=info,verts=len(game.data.vertices),clips=actions,rig=len(arm.data.bones),uv=sum(q.rect[2]*q.rect[3] for q in parts)/size**2),indent=2))
log("saved",info)
