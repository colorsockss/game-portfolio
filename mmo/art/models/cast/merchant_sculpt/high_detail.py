"""상인의 하이폴리 전용 단면과 장식. 게임용 리깅과 분리해 원화의 전면·측면·후면을 함께 검수한다."""
from types import SimpleNamespace
import sys, json
import numpy as np
from numpy import pi, sin, cos, exp
import bpy
from mathutils import Vector

def vec(*args):
    return np.stack(np.broadcast_arrays(*args),axis=-1)
def unit(a):
    return a/np.maximum(1e-9,np.linalg.norm(a,axis=-1,keepdims=True))
def sat(a):
    return np.clip(a,0,1)
def ramp(a):
    f=sat(a)
    return f*f*(3-2*f)
def mix(a,b,t):
    return a+(b-a)*np.asarray(t)[...,None]
def grid(w,h):
    return np.meshgrid(np.linspace(0,1,w),np.linspace(0,1,h))
def signed(x,k):
    return np.sign(x)*abs(x)**k
def axes(g):
    return np.moveaxis(g,-1,0)
def local(g):
    x,z,y=axes(g)
    return vec(x,1015-y,z)
def world(g):
    x,y,z=axes(g)
    return vec(x,z,1015-y).astype('f')
def interp(t,rows):
    # 간격이 짧은 밑창과 장식 단면에서 보간 곡선이 키의 범위를 벗어나지 않도록 한다.
    keys=np.asarray(rows)
    x=keys[:,0]
    a=keys[:,1:]
    d=np.diff(a,axis=0)/np.diff(x)[:,None]
    slope=np.zeros_like(a,dtype=float)
    slope[1:-1]=np.where(d[1:]*d[:-1]>0,2*d[1:]*d[:-1]/np.where(abs(d[1:]+d[:-1])<1e-8,1,d[1:]+d[:-1]),0)
    slope[0]=d[0];slope[-1]=d[-1]
    i=np.clip(np.searchsorted(x,t)-1,0,len(x)-2)
    dx=x[i+1]-x[i]
    u=sat((t-x[i])/dx)[...,None]
    return axes(mix(a[i],a[i+1],ramp(u[...,0]))+dx[...,None]*u*(1-u)*((1-u)*slope[i]-u*slope[i+1]))
def tint(rgb,fac):
    return np.array(rgb)*np.array(fac)[...,None]
def goldmask(rgb):
    r,g,b=axes(rgb)
    return ramp((r-b-.08)*6)*ramp((g-b-.012)*13)*ramp((g-.18)*4.9)

brass=np.array([.78,.548,.255])
bright=np.array([.96,.771,.415])
ebony=np.array([.099,.055,.035])
wine=np.array([.352,.046,.061])
leather=np.array([.245,.12,.071])
cream=np.array([.88,.783,.651])
teal=np.array([.041,.137,.156])
skin=np.array([.66,.414,.311])

class Studio:
    def __init__(self,parts,sheet,portrait):
        self.parts=parts
        self.sheet=sheet
        self.portrait=portrait
        self.rng=np.random.default_rng(3141)
    def surface(self,name,g,rgb,rough=.65,metal=0,wrap=True,flip=True,relief=0):
        g=np.array(g,'f')
        rgb=np.broadcast_to(rgb,g.shape)
        if relief is not None and np.ndim(relief):
            n=unit(np.cross(np.gradient(g,axis=1),np.gradient(g,axis=0)))
            g+=n*relief[...,None]*(-1 if flip else 1)
        if wrap:g[:,-1]=g[:,0]
        a=np.empty((*g.shape[:2],5),'f')
        a[:,:,:3]=sat(rgb)
        a[:,:,3]=rough
        a[:,:,4]=metal
        self.parts.append(SimpleNamespace(key=name,hi=world(g),s=a,wrap=wrap,flip=flip))
        return g
    def tube(self,name,points,radius,color,rough=.49,metal=0,n=9,flat=1):
        path=np.array(points,dtype=float)
        tangent=unit(np.gradient(path,axis=0))
        ref=np.eye(3)[np.argmin(np.max(abs(tangent),axis=0))]
        side=unit(np.cross(tangent,ref))
        up=np.cross(tangent,side)
        phi=np.linspace(0,2*pi,n+1)[None,:,None]
        g=path[:,None,:]+np.broadcast_to(radius,(len(path),))[:,None,None]*(cos(phi)*side[:,None]+flat*sin(phi)*up[:,None])
        return self.surface(name,g,color,rough,metal,flip=False)
    def bead(self,name,pos,rad,color,rough=.37,metal=.76,n=16):
        a,b=grid(2*n+1,n+1)
        u=2*pi*a;v=(b-.5)*3.138
        return self.surface(name,np.array(pos)+vec(sin(u)*cos(v),sin(v),-cos(u)*cos(v))*rad,color,rough,metal)
    def ring(self,name,center,rx,ry,thick,color=brass,theta=0,tilt=0,steps=48):
        u=np.linspace(0,2*pi,steps+1)
        x=cos(u)*rx;y=sin(u)*ry
        return self.tube(name,center+vec(x*cos(theta)-y*sin(theta),y*cos(theta)+x*sin(theta),tilt*cos(u)),thick,color,.38,.79)
    def medal(self,x,y,z,r):
        self.bead('황동 브로치',(x,y,z),(r,r,3.4),brass*.68,.49)
        for k,dep,th in [(.95,1,.81),(.81,2.6,.43),(.37,3.3,.6)]:
            self.ring('조각 테두리',(x,y,z-dep),r*k,r*k,th,bright)
        u=np.linspace(0,2*pi,201)
        rr=(.593+.178*cos(13*u))*r
        self.tube('꽃잎 세공',vec(x+rr*cos(u),y+rr*sin(u),z-3.2+.38*sin(u*13)),.56,brass*1.13,.32,.82)
        self.bead('중앙 장식',(x,y,z-3.9),(r*.261,r*.261,1.73),bright)
    def trim(self,name,path,r=.67,color=brass):
        self.tube(name,path,r,color,.47,.61)
    def cloth(self,name,g,base,wrap=True,flip=True,rich=1.0):
        # 실의 높이와 금속 반사를 분리하고 바탕 천에 잔결을 만든다.
        u,t=grid(g.shape[1],g.shape[0])
        ink=goldmask(base)
        light=base.mean(2)
        detail=light-(np.roll(light,2,0)+np.roll(light,-2,0)+np.roll(light,2,1)+np.roll(light,-2,1))*.25
        thread=cos(2014*u+18*sin(t*10))*sin(1183*t+cos(u*23)*9)
        relief=rich*(.64*ink+.78*detail+.047*thread)
        return self.surface(name,g,tint(base,1+.048*thread),.79-.27*ink,.456*ink,wrap,flip,relief)
    def base(self,old):
        for q in old:
            if q.key in ('얼굴','귓바퀴','목','바지','바지 밑단','안감','통가죽 허리띠','사각 버클','조끼 아래단','비단 조끼와 재킷','리넨 주름단','손목 소매','주름 소매'):
                g=local(q.hi)
                rgb=q.s[:,:,:3]
                x,y,z=axes(g)
                u,t=grid(g.shape[1],g.shape[0])
                a=(u-.5)*2*pi
                if q.key in ('비단 조끼와 재킷','조끼 아래단'):
                    if q.key=='비단 조끼와 재킷':
                        pattern=self.sheet(286+7*sin(x*.18),262+108*t)
                        rgb=mix(rgb,pattern,ramp((34-abs(x))/9)*ramp((-z-5)/12))
                    if q.key=='조끼 아래단':
                        g[:,:,2]+=14*ramp((y-466)/71)
                        g[:,:,2]+=6.3*ramp((abs(x)-22)/10)
                    self.cloth(q.key,g,rgb,q.wrap,q.flip,.55)
                    continue
                if q.key=='안감':
                    q.s[:,:,:3]*=.44
                    q.hi[:,:,1]+=5+86*ramp((y-523)/64)*ramp((-z+4)/51)
                if q.key=='목':
                    rgb=self.portrait(np.clip(448+5*x,350,556),np.clip(758+3.4*(y-147),756,839))
                    q.s[:,:,:3]=mix(rgb,skin,.51)*.765
                if q.key=='얼굴':
                    q.s[:,:,:3]*=.921
                    q.hi[:,:,0]*=1-.078*ramp((y-115)/26)
                    q.s[:,:,3]=.61
                if q.key in ('통가죽 허리띠','사각 버클'):
                    q.s[:,:,:3]*=.85
                    if q.key=="사각 버클":q.hi[:,:,1]=np.maximum(-78,q.hi[:,:,1])
                if q.key in ('주름 소매','손목 소매'):
                    s=np.sign(x.mean())
                    fold=1.26*cos(13*a-1.8*t+sin(5*t))+1.62*sin(9*a+.493*cos(t*7))+1.3*cos(a*21+1.67*t)
                    fold*=ramp((y-226)/89)*ramp((410-y)/35)
                    # 소맷단
                    g=vec(x+fold*sin(a),y,z-fold*cos(a))
                    motif=self.sheet(1231+66*sin(a*2.2),427+222*t)
                    dye=mix(motif,wine*.66,.12)
                    dye=tint(dye,.94+.18*cos(8*a+t*2)+.099*cos(19*a-1.44*t))
                    if q.key=='손목 소매':
                        strip=self.sheet(148+10*sin(a),np.clip(y,405,481))
                        dye=mix(dye,strip,ramp((y-462)/9))
                    self.cloth(q.key,g,dye)
                    if q.key=='손목 소매':
                        for k in (-1,-7,-12):
                            self.trim('소매 금사',g[k],.87)
                        self.trim('소매 세로선',g[:,int((.5+.107*s)*g.shape[1])],1.17)
                        self.trim('소매 세로선',g[:,int((.5+.139*s)*g.shape[1])],.56,bright)
                    continue
                if q.key=='리넨 주름단':
                    d=1.4*cos(a*26)*t
                    q.hi=world(vec(x+d*sin(a),y+t**2*1.27*sin(a*26),z-d*cos(a)))
                    self.trim('리넨 가장자리',local(q.hi)[-1],.57,cream)
                if q.key in ('바지 밑단','바지'):
                    d=(2.1*sin(y*.28+1.37*sin(3*a))+.974*cos(y*.39+cos(a*2)))*ramp((y-773)/62)
                    tuck=ramp((y-838)/22)
                    q.hi=world(vec(x+d*sin(a)+tuck*(np.sign(x)*6-5*sin(a)),y,z-d*cos(a)+tuck*(2+5*cos(a))))
                    q.s[:,:,:3]=self.sheet(237+20*sin(a*2),np.clip(y,780,851))*1.26
                    q.s[:,:,3]=.87
                self.parts.append(q)
    def mantle(self):
        u,t=grid(1377,350)
        # 어깨를 덮는 천의 양끝이 V자 형태로 벌어지고 안쪽에 셔츠와 조끼가 보인다.
        w,d,y=interp(t,[(0,43,52,154),(.18,86,68,177),(.41,121,82,201),(.69,137,93,230),(1,154,103,276)])
        gap=33+5*t+11*t**3+26*t**12
        a0=np.arcsin(gap/w)
        a=a0+u*(2*pi-2*a0)
        edge=np.minimum(u,1-u)
        fold=(2.32*sin(17*a+.8*t)+1.94*cos(12*a-1.45*t)+.85*sin(24*a+3*t))*(.38+t)
        pleat=fold+3.6*exp(-((edge-.015)/.008)**2)
        x=(w+pleat)*sin(a)
        z=-(d+pleat)*cos(a)-11*cos(a)**7-3
        y=y+14*t**3*(1-cos(a))*.5+5*t**2*cos(16*a)-15*t**8*exp(-(edge/.023)**2)
        g=vec(x,y,z)
        pos=abs(x)
        front=self.sheet(305+np.clip(pos,41,145),np.minimum(272,176+t*94))
        back=self.sheet(1235-np.clip(x,-28-118*t,28+118*t),157+132*t)
        grain=self.sheet(1236+69*sin(4*a+1.6*t),np.clip(191+12*cos(8*a-2*t)+69*t,180,249))
        grain=np.minimum(grain,[.102,.168,.192])
        front=mix(grain,front,ramp((t-.493)/.24))
        back=mix(grain,back,ramp((1.14-abs(a-pi))/.44))
        side=self.sheet(1234+107*sin(4*a),np.clip(150+141*t,169,289))
        back=mix(back,side,ramp((abs(a-pi)-.88)/.31)*ramp((t-.56)/.24))
        front=mix(front,side,ramp((abs(cos(a))-.52)/-.41)*ramp((t-.56)/.24))
        cloth=mix(front,back,ramp((1.69-abs(a-pi))/.562))
        cloth=mix(cloth,teal,.105)
        cloth=tint(cloth,.98+.134*cos(15*a+3*t)+.084*cos(41*a+2.7*t))
        # 둘레를 따라 잎 자수와 금사를 올린다.
        gap2=(1-t)*138
        freq=32*a
        leaf=exp(-((gap2-9-5*sin(freq*.5))/.91)**2)
        leaf+=exp(-((gap2-18-6*cos(freq))/.92)**2)*exp(-((sin(freq*.5))/.51)**2)
        leaf+=exp(-((gap2-25)/4.1)**2)*exp(-(sin(8*a)/.107)**2)
        cloth=mix(cloth,bright*.89,sat(leaf))
        self.cloth('앞이 열린 벨벳 망토',g,cloth,False)
        for i,k in enumerate([-1,-6,-12]):
            self.trim('망토 가장자리',g[k],(1.43,.86,.37)[i],(ebony,bright,brass)[i])
        self.tube('망토 목선',g[0],1.56,teal*.58)
        for k in (0,-1):
            self.trim('망토 앞단',g[:,k],1.65,wine*.49)
            self.trim('망토 금사',g[:,k]+[0,0,-1.1],.48,brass)
        for s in (-1,1):
            self.medal(46*s,216,-101,12)
            self.bead("브로치 받침",(46*s,216,-91),(10,10,10),brass*.58)
            self.coat(s)
            self.ornaments(s)
        self.collar()
        u=np.linspace(0,1,230)
        x=(u-.5)*91
        y=216+28*sin(pi*u)**.905
        for i in range(0,224,9):
            j=i+5
            slope=np.arctan2(y[j+1]-y[j-1],x[j+1]-x[j-1])
            self.ring('황동 사슬',(x[j],y[j],-105-3*sin(pi*u[j])),3.66,1.74 if i%2 else .86,.62,bright,slope,1.5 if i%2 else 0,22)
        for y,z in [(209,-86),(232,-87),(257,-87),(280,-85),(307,-82),(335,-77),(361,-72)]:
            self.bead('단추 받침',(2,y,z+4),(4.71,4.71,6.62),ebony,.71,0)
            self.bead('조끼 단추',(2,y,z),(5.13,5.13,3.5),brass*.92)
            for k in (-1,1):
                self.tube('매듭 단춧구멍',[(2,y+k*1.66,z+1),(7,y+k*1.48,z+2),(13,y+k*.83,z+3),(16,y,z+3.3)],.68,brass*.68)
            self.ring('단추 음각',(2,y,z-2.6),3.2,3.2,.39,bright,steps=26)
    def ornaments(self,s):
        # 허리띠가 닿는 부분은 바느질과 금속 아일렛으로 구분한다.
        a=np.linspace(0,2*pi,250)
        for yy in (377,401) if s>0 else ():
            self.tube('허리띠 박음질',vec(84.6*cos(a),yy,3+72.6*sin(a)),.51,leather*1.75,.7)
        for i in (31,46,60,71):
            self.ring('허리띠 구멍',(s*i,390,3-73*np.sqrt(1-(i/85)**2)),2,2,.63,brass,tilt=s*1.1,steps=23)
        for layer in (0,2) if s>0 else ():
            r=19.7-layer
            self.trim('버클 테두리',vec(s*r*signed(cos(a),.21),393+(16.6-layer)*signed(sin(a),.21),-81),.93,bright)
        if s==1:
            u,t=grid(181,145)
            g=vec(36*(u-.5),379+t*28,-80+.53*cos(11*u)*sin(19*t))
            col=self.sheet(289+30*u,381+25*t)
            self.surface('버클 양각 무늬',g,col,.46,.78,False,relief=goldmask(col)*.7)
            for sx in (-1,1):
                for sy in (-1,1):
                    self.bead('버클 못',(sx*16.8,393+sy*13.4,-81),(1.36,1.36,1.4),bright)
        # 팔을 모을 때 생기는 리본의 매듭과 두 갈래 끝
        x=s*163
        for k in (-1,1):
            t=np.linspace(0,1,58)
            self.tube('팔꿈치 매듭',vec(x+k*6*sin(t*2*pi),389-5*(1-cos(t*2*pi)), -23-5*sin(pi*t)),1.63,wine)
            self.tube('팔꿈치 리본',vec(x+5*k*t+2*sin(5*t),388+(17+6*k)*t,-23-9*t),1.54-t*.49,wine*.81)
    def boots(self,s):
        u,t=grid(382,245)
        a=(u-.5)*2*pi
        y=856+110*t
        w,d,center=interp(y,[(856,33,37,6),(895,36,39,6),(899,35,39,6),(901,29,34,6),(929,26,31,4),(951,26,33,1),(973,28,33,1),(998,28,30,1)])
        fold=(1.28*sin(y*.225+1.44*sin(a*3))+.85*cos(9*a+y*.265)+1.1*cos(.47*y-3*a))*ramp((y-906)/21)*ramp((979-y)/25)
        xcenter=s*(74+3*ramp((y-886)/95))
        w-=5*ramp((y-943)/25)
        d-=5*ramp((y-943)/25)
        g=vec(xcenter+(w+fold)*sin(a),y,center-(d+fold)*cos(a))
        grain=self.rng.normal(0,.032,y.shape)
        dye=tint(self.sheet(228+np.clip(20*sin(a),-17,17),np.clip(y,861,960)),1.15+grain)
        self.surface('주름 가죽 장화',g,mix(dye,leather*.79,.32),.56,relief=grain*1.35)
        for i in (1,82,87):
            self.tube('장화 시접',g[i],.89,leather*.74)
        for k in (90,290):
            self.tube('가죽 솔기',g[:,k],.85,leather*.71)
        def shoe(y0,rows,title,color,rough=.52):
            u,t=grid(357,126)
            y=y0+(rows[-1][0]-y0)*t
            a=2*pi*(u-.5)
            w,d,c=interp(y,rows)
            z=c-d*signed(cos(a),.78)
            x=s*(77-.153*z)+w*signed(sin(a),.841)
            y-=4.21*ramp((-z-70)/38)**2
            if title=='발등 가죽':
                y+=.45*sin(z*.426-abs(x)*.079)*ramp((-z-16)/35)*ramp((y-965)/19)*ramp((1000-y)/14)
            noise=self.rng.normal(0,.039,y.shape)
            g=vec(x,y,z)
            dye=tint(color,1+noise+.074*cos(4*a+t))
            if title=='발등 가죽':
                tex=self.sheet(np.clip(762+z,666,796),np.clip(y,952,1000))
                dye=mix(dye,np.minimum(tex,[.34,.25,.22]),.594)
            self.surface(title,g,dye,rough,relief=noise)
            return g
        g=shoe(936,[(936,20,25,3),(949,24,30,1),(960,27,40,-7),(973,28,51,-16),(984,29.5,67,-27),(991,30,74,-32),(1004,30,75,-33)],'발등 가죽',leather*.855)
        self.tube('앞코 시접',g[-2],1.62,leather*.65)
        for sign in (-1,1):
            rows=np.arange(35,122)
            steps=178+sign*(62+25*sin(rows*.039)).astype(int)
            self.tube('구두 박음선',g[rows,steps],.68,leather*1.23)
        self.tube('구두 앞코 장식',g[93,107:250],.52,leather*1.17)
        for side in (-1,1):
            t=np.linspace(0,1,92)
            rows=(105+3*sin(t*pi)).astype(int)
            steps=(178+side*70*t).astype(int)
            self.tube('앞코 가장자리',g[rows,steps],.41,leather*1.36)
        g=shoe(1002,[(1002,31,76,-33),(1004,32,77,-33),(1009,32,77,-33),(1011,31,76,-33)],'이중 밑창',ebony)
        self.tube('밑창 테두리',g[42],.98,leather)
        shoe(1009,[(1009,28,23,19),(1015,27,22,19)],'뒤축',ebony)
        shoe(1009,[(1009,30,40,-67),(1015,28,39,-67)],'앞축',ebony)
    def cap(self):
        u,t=grid(692,235)
        a=(u-.5)*2*pi
        w,d,c=interp(t,[(0,.24,.24,0),(.19,40,43,-5),(.45,59,59,-8),(.704,63,63,-11),(.85,63,63,-11),(1,49,55,-8)])
        # 왼쪽에 모인 벨벳과 두 겹의 말린 챙
        fold=2.4*cos(11*a+5*t)+1.82*cos(17*a-4*t)+.78*sin(33*a+3*t)+.77*sin(64*a+6*t)
        f=fold*.72*ramp(t*6)+1.1*cos(18*t-3*a)
        x=c+(w+f)*sin(a)+5.5*sin(t*pi)
        y=29+55*t-8*sin(pi*t)-.271*x+f*.48+2.5*sin(5*a+1)*t-18*np.maximum(0,cos(a))**2*t**2
        g=vec(x+3.8*sin(4*a)*sin(t*pi),y-2.75*cos(a*5+1.6)*sin(pi*t)+3.6*cos(t*5+a*4),-3-(d+f)*cos(a))
        k=self.sheet(np.clip(296+x*.68,255,325),np.clip(47+24*t-x*.236,39,69))
        color=mix(k,wine*.614,.64)
        color=tint(color,.78+.17*cos(14*a+6*t)+.15*cos(33*a-t*6)+.07*cos(68*a-5*t))
        seam=sin(17*a+7*t+1.8*sin(4*t))+sin(29*a+5*t)
        ridge=cos(8*a+22*t+sin(4*a+7*t)*2)
        color=tint(color,1+.14*seam+.196*ridge)
        g[:,:,1]+=ridge*1.59
        g[:,:,1]=29+(g[:,:,1]-29)*ramp(t*10)
        g[:,:,0]*=ramp(t*10)
        g[:,:,2]=-3+(g[:,:,2]+3)*ramp(t*10)
        g=g[1:]
        color=color[1:]
        seam=seam[1:]
        self.surface('비대칭 벨벳 모자',g,color,.825,relief=.36*seam)
        self.bead('모자 속단',(0,57,-2),(34,17,44),wine*.33,.8,0)
        for i in (-1,-5,-11):
            self.tube('접은 모자 챙',g[i],1.3,wine*.472,.81)
        self.bead('깃털 고정구',(34,55,-49),(11,9,13),ebony)
        self.medal(34,55,-61,12)
        self.ring('모자 핀 테두리',(34,55,-62),12.37,12.37,.67,brass*.77)
    def plume(self):
        # 깃대의 양옆에서 길이가 다른 깃가지를 수백 가닥으로 분리한다.
        t=np.linspace(0,1,100)
        def path(t):
            x,y,z,r=interp(t,[(0,35,55,-53,2),(.18,51,25,-26,10),(.41,78,18,23,15),(.61,106,26,70,12),(.86,124,56,109,6),(1,123,96,116,.14)])
            return vec(x,y,z),r
        self.tube('깃대 고정핀',[(34,55,-58),(37,51,-49),(39,47,-45),(39,44,-41)],[1.55,1.49,1.22,.85],brass,.55,.55)
        self.tube('깃대',path(t)[0],1.52*(1-t)+.09,cream*.842)
        for k in (-1,1):
            for f in np.linspace(.007,.993,214):
                base,r=path(np.array([f]))
                t=np.linspace(0,1,19)
                ahead=f+min(.17,(1-f)*.74)*t
                curve,ww=path(ahead)
                axis=unit(np.gradient(curve,axis=0))
                normal=unit(np.cross(axis,[0,0,1]))
                tuft=(.97+.11*sin(f*103)+self.rng.normal(0,.055))
                line=curve+normal*(k*ww*tuft*t**.91)[:,None]
                line[:,2]+=self.rng.uniform(-1.27,1.27)*t+1.85*sin(f*19)*t+4.21*k*t
                line[:,1]+=(1.25*sin(179*f)+1.03*cos(f*68))*t**4
                self.tube('깃가지',line,.77*(1-t**3)+.061,cream*self.rng.uniform(.75,1.06),.78,n=5)
    def coat(self,s):
        u,t=grid(813,626)
        y=389+376*t
        w,d,back=interp(y,[(389,79,62,2),(429,88,70,4),(497,102,83,4),(629,127,99,8),(765,152,117,10)])
        gap=24+13*ramp(t*2.1)
        a=np.arcsin(gap/w)*(1-u)+u*pi
        fold=(sin(10*a+.246*sin(5*t)+s*.31)+.41*sin(17*a+.176*cos(7*t)+s*.645))*ramp((pi-a)/.21)
        x=(w+fold*(2.8+3.91*t))*sin(a)
        z=back-(d+fold*(3.21+3.19*t))*cos(a)-3.2*exp(-((a-.37)/.39)**2)
        yy=y+(1.34*cos(9*a)+1.2*sin(a*4)-3.55*sin(a)**2)*t**3
        g=vec(x*s,yy,z)
        # 금사 띠와 옆자락을 호의 길이에 따라 펼친다.
        dist=(w+d)*.5*u*(pi-.235)
        source=1236+76*(2*abs((dist/151+.5)%2-1)-1)
        brocade=self.sheet(source,413+292*t)
        brocade=tint(brocade,.946+.102*cos(16*a+t*2))
        hem=self.sheet(source,721+46*sat((y-716)/49))
        base=mix(brocade,hem,ramp((y-713)/6))
        back=self.sheet(1235-s*np.minimum(x*.95,73+71*t),410+359*t)
        base=mix(base,back,ramp((a-1.87)/.52))
        tx=267-np.minimum(42,dist)+3*(1-t)
        braid=self.sheet(tx,np.clip(y-2,409,760))
        base=mix(braid,base,ramp((dist-35)/5))
        self.cloth('다마스크 겉자락',g,base,False,s>0,1.23)
        for k in (0,6):
            self.trim('옷섶 심지',g[:,k],.72 if k else 1.34,brass)
        for ix in (-2,-7,-72,-77):
            self.trim('도련 금사',g[ix],.83 if ix!=-2 else 1.41,brass)
        i=np.argmin(abs(dist-36),axis=1)
        self.trim('자수 테두리',g[np.arange(len(i)),i],.85)
        if s==1:self.tube('뒤트임 시접',g[:,-1],1.74,wine*.51)
    def collar(self):
        a,t=grid(492,102)
        angle=1.26+(2*pi-2.52)*a
        rad=1.14*cos(56*angle+4*t)
        g=vec((32+t*1.25+rad)*sin(angle),141+31*t+2*cos(angle),-5-(36+2*t)*cos(angle))
        self.surface('셔츠 뒷깃',g,tint(cream,.812+.07*cos(56*angle+4*t)),.77,wrap=False)
        self.tube('셔츠 뒤 시접',g[0],1.14,cream)
        for s in (-1,1):
            u,t=grid(58,170)
            # 뒤쪽 깃에서 목 아래까지 말려 내려오는 리넨의 안팎을 분리한다.
            x,z,y,r=interp(t,[(0,31,-13,144,3),(.21,32,-35,148,4),(.43,25,-54,159,4),
                 (.649,14,-72,180,3.74),(.901,4,-83,199,2.6),(1,.8,-85,207,1.8)])
            w=2*u-1
            curl=.67*sin(16*u+3*t)+.32*sin(32*u-12*t)
            g=vec(s*(x+w*r+curl),y+5*u,z+w*2+curl)
            self.surface('리넨 셔츠 깃',g,tint(cream,.82+.09*cos(16*u+3*t)),.77,wrap=False,flip=s>0)
            self.tube('셔츠 가장자리',g[:,0],.74,cream)
            u,t=grid(136,320)
            yc=157+231*t
            lead=np.interp(yc,[157,173,193,208,388],[31,22,10,2,2])
            x=lead+(32-lead)*u
            z=np.interp(yc,[157,171,192,208,245,268,308,361,388],[-49,-56,-72,-81,-84,-82,-79,-67,-65])
            g=vec(s*x,yc,z+3*u**2)
            color=self.sheet(286+9*sin(u*3.71-.754),256+117*t)
            self.cloth('비단 앞여밈',g,color,False,s>0)
            self.tube('앞여밈 단',g[:,0],.86,ebony)
            self.trim('금사 파이핑',g[:,-3]+[0,0,-2.37],.73)
            self.trim('금사 파이핑',g[:,-11]+[0,0,-2.38],.53)
            # 안감과 바지 앞주름은 자락 안쪽에서도 빛을 받는 별도 면이다.
            u,t=grid(181,147)
            x=s*(.01+54*u)
            y=526+t*230
            z=-62-6*sin(pi*u)-3.9*t+2.6*cos(u*10+t)
            col=self.sheet(220+32*u,778+60*t)
            self.surface('바지 앞주름',vec(x,y,z),tint(col,1.42),.82,wrap=False,flip=s>0)
    def locks(self,name,points,radius,colors,sides=5):
        # 한 묶음 안에서도 각 가닥의 단면을 독립적으로 닫는다.
        path=np.array(points,dtype='f')
        tangent=unit(np.gradient(path,axis=1))
        axis=np.eye(3)[np.argmin(np.max(abs(tangent),axis=1),axis=1)]
        side=unit(np.cross(tangent,axis[:,None]))
        up=np.cross(tangent,side)
        phi=np.linspace(0,2*pi,sides+1)[None,None,:,None]
        g=path[:,:,None,:]+np.broadcast_to(radius,path.shape[:2])[:,:,None,None]*(cos(phi)*side[:,:,None]+sin(phi)*up[:,:,None])
        rgb=np.broadcast_to(np.asarray(colors)[:,:,None,:],g.shape)
        self.surface(name,g.reshape(-1,sides+1,3),rgb.reshape(-1,sides+1,3),.63,flip=False)
        self.parts[-1].rows=path.shape[1]
    def hair(self,old):
        rng=self.rng
        def hue(n):
            f=rng.random((n,1,1))
            return (.62+f*1.19)*np.array([.234,.156,.109])+np.where(f>.921,.186,0)
        # 두상 표면에서 자라는 방향을 따르는 잔털
        for q in old:
            if q.key not in ('콧수염','얼굴'):continue
            g=local(q.hi)
            if q.key=='얼굴':
                # 하관을 따라 수염의 방향과 흰 수염의 비율을 바꾼다.
                m,n=g.shape[:2]
                i,j=np.where((g[:,:,1]>113)&(g[:,:,2]<-13)&(g[:,:,1]>139-.48*abs(g[:,:,0])+1.7*cos(g[:,:,0])) & (abs(g[:,:,0])<32))
                sel=rng.choice(len(i),4700)
                i,j=i[sel],j[sel]
                p=g[i,j]
                x,y,z=axes(p)
                normal=local(q.n[i,j]+[0,0,1015])
                t=np.linspace(0,1,5)[None,:]
                step=vec(-x*.051+rng.normal(0,.46,len(p)),rng.uniform(1.52,3.83,len(p)),.58+rng.normal(0,.5,len(p)))
                line=p[:,None]+step[:,None]*t[...,None]+normal[:,None]*(1.18*sin(2.1*t)-.25)[...,None]
                col=hue(len(p))+(rng.random(len(p))<.21+.28*(y>143))[:,None,None]*.29
                self.locks('턱수염',line,.081*(1-t*.88),col,4)
                continue
            q.s[:,:,:3]*=.72
            g[:,:,1]=120+(g[:,:,1]-120)*.88
            q.hi=world(g)
            self.parts.append(q)
            count=248
            t=np.linspace(0,1,35)[None,:]
            a=rng.uniform(0,1,(count,1))+.017*sin(6*t+rng.uniform(0,2*pi,(count,1)))
            h=np.minimum(.999,t*rng.uniform(.73,1.17,(count,1)))
            i=(h*(len(g)-1)).astype(int)
            j=((a%1)*(g.shape[1]-1)).astype(int)
            p=g[i,j]
            for _ in range(3):
                p[:,1:-1]=.5*p[:,1:-1]+.25*(p[:,:-2]+p[:,2:])
            mid=g.mean(1)[i]
            length=.72
            w=rng.uniform(-.44,length,(count,1))
            strands=p+unit(p-mid)*(w*sin(2.9*t))[...,None]
            self.locks('콧수염 결',strands,.088*(1-.89*t**3),hue(count)*.81)
        from anatomy import groom
        groom(self,old)

    def features(self,old):
        # 채색을 꺼도 눈꺼풀의 접힘과 눈동자가 남도록 두상 위에 곡면을 보강한다.
        face=next(q for q in old if q.key=='얼굴')
        g=local(face.hi)
        x,y,z=axes(g)
        a=abs(x)
        u=(a-17)/8.22
        rise=np.maximum(0,1-u*u)
        center=91.24-.26*u
        front=ramp((-z-18)/12)
        recess=ramp((rise-.012)/.122)*ramp((rise**.73*2.52-abs(y-center)+.32)/.64)
        z+=3.14*recess*front
        # 미간과 콧방울의 주름을 얕게 만든다.
        z+=front*(.53*exp(-((y-86.73-.032*(a-17)**2)/.54)**2)*exp(-((a-17)/8.4)**2)
                 +.64*exp(-((a-2.6-.19*(84-y))/.63)**2)*exp(-((y-81)/4.6)**2)
                 +.58*exp(-((a-12-.46*(y-114))/.86)**2)*exp(-((y-118)/7.4)**2)
                 +.47*exp(-((y-131-.014*a*a)/.61)**2)*exp(-(a/7)**2))
        z-=front*(.77*exp(-((a-6)/3.1)**2-((y-110)/2.27)**2)+.46*exp(-((a-3)/3.7)**2-((y-128)/1.04)**2))
        depth=z.copy()+(-3.14*recess*front)
        face.hi=world(g)
        def skin_z(px,py):
            # 두상 격자에서 정면 깊이를 보간한다.
            col=np.interp(px,x[248,212:597],np.arange(212,597))
            row=(py-34)*(len(g)-1)/121
            j=col.astype(int)
            i=row.astype(int)
            fx=col-j;fy=row-i
            return (1-fy)*((1-fx)*depth[i,j]+fx*depth[i,j+1])+fy*((1-fx)*depth[i+1,j]+fx*depth[i+1,j+1])
        for s in (-1,1):
            u,t=grid(124,43)
            q=u*2-1
            xx=s*(17+q*8.22)
            cy=91.24-.26*q
            high=np.maximum(0,1-q*q)**.73
            yy=cy+high*(t*4.62-2.35)
            zz=skin_z(xx,yy)
            bulge=np.maximum(0,1-q*q-((yy-cy)/8.2)**2)
            dz=.715*bulge+.088
            dye=self.portrait(450+xx*6.27,351+(yy-91)*6.27)
            self.surface('눈의 곡면',vec(xx,yy,zz-dz),dye,.247,0,False,s>0)
            for k in (0,-1):
                px=xx[k];py=yy[k];pz=zz[k]-dz[k]
                radius=(.092+(.346 if k==0 else .213)*high[k])
                shade=self.portrait(450+px*6.27,351+(py-91+(1 if k else -1)*.61)*6.27)
                self.tube('눈꺼풀',vec(px,py,pz+.196),radius,shade[:,None],.58,n=10)
                # 눈꺼풀에서 눈두덩이와 눈 밑으로 부드럽게 이어지는 살을 덧댄다.
                b=np.linspace(0,1,21)[:,None]
                side=1 if k else -1
                x1=px+np.zeros_like(b)
                y1=py+side*b*(2.1+1.05*high[k])
                off=(dz[k]+.123*high[k])*(1-ramp(b))-.27*b
                z1=skin_z(x1,y1)-off
                pigment=self.portrait(450+6.27*x1,351+6.27*(y1-91))
                self.surface('눈꺼풀 주름',vec(x1,y1,z1),pigment,.607,0,False,s*side>0)
                if k==0:
                    self.tube('속눈썹 선',vec(px,py+.139,pz-.122),.088*high[k]+.006,ebony,.52,n=6)
            count=131
            t=np.linspace(0,1,9)[None,:]
            d=self.rng.uniform(0,1,(count,1))
            px=s*(6+19*d+3.7*t)
            py=85.4-3.49*sin(d*2.76)+self.rng.normal(0,.79,(count,1))-.76*sin(pi*t)+(.84*d-.7)*t
            pz=skin_z(px,py)-.45*sin(2.6*t)
            self.locks('눈썹',vec(px,py,pz),.103*(1-.76*t),tint(ebony,self.rng.uniform(.69,2.1,(count,1))),4)
def join_hands(original):
    # 손가락의 뿌리와 손바닥을 복셀로 합쳐 손등과 손가락 사이의 각진 이음새를 없앤다.
    from mathutils import kdtree
    for s in (-1,1):
        group=[]
        for ob in original:
            if ob.name.split('.')[0] not in ('손등과 장심','손가락','엄지'):continue
            if ob.data.vertices[0].co.x*s>0:group.append(ob)
        assert len(group)==6
        import bmesh
        kd=kdtree.KDTree(sum(len(ob.data.vertices) for ob in group))
        colors=[]
        bpy.ops.object.select_all(action='DESELECT')
        for ob in group:
            c=ob.data.color_attributes['원색'].data
            for vert in ob.data.vertices:
                kd.insert(vert.co,len(colors))
                colors.append(c[vert.index].color_srgb[:3])
            bm=bmesh.new()
            bm.from_mesh(ob.data)
            bmesh.ops.holes_fill(bm,edges=[e for e in bm.edges if e.is_boundary])
            bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
            bm.to_mesh(ob.data)
            bm.free()
            ob.select_set(True)
            original.remove(ob)
        kd.balance()
        ob=group[0]
        bpy.context.view_layer.objects.active=ob
        bpy.ops.object.join()
        ob.name='왼손' if s==1 else '오른손'
        ob.data.remesh_voxel_size=.00056
        bpy.ops.object.voxel_remesh()
        mod=ob.modifiers.new('관절 이음매','SMOOTH')
        mod.iterations=12
        mod.factor=.8
        bpy.ops.object.modifier_apply(modifier=mod.name)
        data=ob.data
        count=len(data.vertices)
        data.polygons.foreach_set('use_smooth',np.ones(len(data.polygons),bool))
        c=data.color_attributes.get('원색')
        if c is None:c=data.color_attributes.new(name='원색',type='BYTE_COLOR',domain='POINT')
        co=np.empty(3*count,'f')
        data.vertices.foreach_get('co',co)
        xyz=local(co.reshape(-1,3)*998/1.86)
        x,y,z=axes(xyz)
        base=np.asarray([colors[kd.find(v.co)[1]] for v in data.vertices])
        # 복셀에 색을 옮긴 뒤 손가락 뿌리 근처에서만 이웃한 정점 사이의 경계를 푼다.
        edges=np.empty(len(data.edges)*2,dtype='i')
        data.edges.foreach_get('vertices',edges)
        i,j=edges.reshape(-1,2).T
        mask=(np.abs(y[i]-534)<13)&(np.abs(y[j]-534)<13)
        left=np.r_[i[mask],j[mask]]
        right=np.r_[j[mask],i[mask]]
        degree=np.bincount(left,minlength=count)
        weight=.81*ramp((12-abs(y-534))/5)*(degree>0)
        for _ in range(31):
            mean=np.stack([np.bincount(left,weights=c[right],minlength=count) for c in base.T],axis=1)
            base=mix(base,mean/np.maximum(1,degree[:,None]),weight)
        grain=.041*np.sin(x*11+z*3)*np.cos(7*y-z)
        color=tint(mix(skin,base,.87),.987+grain*.59)
        c.data.foreach_set('color_srgb',np.column_stack([color,np.ones(count)]).astype('f').ravel())
        for key,value in [('거칠기',.58),('금속',0)]:
            attr=data.attributes.get(key) or data.attributes.new(key,'FLOAT','POINT')
            attr.data.foreach_set('value',np.full(count,value,'f'))
        data.update()
        original.append(ob)
        bpy.ops.object.select_all(action='DESELECT')

def fit_profile(parts):
    # 정면에서 맞춘 너비를 보존하면서 옆면의 목선과 등, 허리, 도련의 깊이를 교정한다.
    for q in parts:
        x,z,h=axes(q.hi)
        y=1015-h
        if q.key in ('깃대','깃가지'):continue
        if getattr(q,'group',None)=='Head' or q.key in ('콧수염 결','턱수염','옆머리 결','뒷머리 결','뒷머리 다발'):continue
        if y.max()<138:continue
        if q.key in ('손가락','손등과 장심','엄지','손톱','리넨 주름단','리넨 가장자리','주름 소매','손목 소매','소매 금사','소매 세로선','팔꿈치 매듭','팔꿈치 리본'):
            z+=np.interp(y,[211,261,330,380,460,509,583],[2,0,9,13,-2,-16,-22])
            x*=1-.037*ramp((y-238)/55)*ramp((395-y)/38)
        elif q.key in ('바지','바지 밑단','주름 가죽 장화','장화 시접','가죽 솔기','발등 가죽','앞코 시접','구두 박음선','구두 앞코 장식','앞코 가장자리','이중 밑창','밑창 테두리','뒤축','앞축'):
            z+=np.interp(y,[587,765,839,925,994],[0,3,5.7,6,7.5])
            x+=np.sign(x)*ramp((y-793)/167)*2
        else:
            depth=np.interp(y,[124,148,164,195,218,251,286,313,353,390,425,488,531,583,762],
                              [1,.83,.764,.709,.74,.806,.94,1,1.049,.964,.939,.929,.97,1.041,1.041])
            axis=np.interp(y,[119,143,165,200,240,286,315,353,390,422,506,585,765],
                             [0,0,3,7,4,1,-5,-12,-10,-6,-6,-12,-13])
            z[:]=z*depth+axis
            x*=1-.108*ramp((y-145)/23)*ramp((214-y)/35)


def refine(parts,sheet,portrait):
    old=parts[:]
    parts.clear()
    atelier=Studio(parts,sheet,portrait)
    atelier.base(old)
    atelier.mantle()
    head_start=len(parts)
    atelier.cap()
    head_parts=parts[head_start:]
    for side in (-1,1):
        atelier.boots(side)
    head_start=len(parts)
    atelier.plume()
    for q in head_parts+parts[head_start:]:q.group="Head"
    parts.extend(q for q in old if q.group.startswith("Fist") or q.key in ("옆머리","후두부 물결"))
    head_start=len(parts)
    atelier.features(old)
    atelier.hair(old)
    fit_profile(parts)
    for q in parts[head_start:]:q.group="Head"
    print("Detail count",len(parts),flush=True)

def finish(sc,lights,mat,shot,work,original):
    join_hands(original)
    # 세부 부위별로 묶어 블렌더 아웃라이너에서 숨기거나 따로 확인할 수 있게 한다.
    groups={}
    classes=[
        ('01 얼굴과 머리카락','얼굴 눈의 눈꺼풀 속눈썹 눈썹 귓바퀴 귀 목 목덜미 웨이브 턱수염 옆머리 후두부 뒷머리 콧수염'),
        ('02 모자와 깃털','모자 깃대 깃가지 깃털'),
        ('03 셔츠와 망토','망토 셔츠 칼라 깃'),
        ('04 옷과 소매','소매 팔꿈치 리넨 앞여밈 도련 옷섶 재킷 조끼 자락 자수 안감 파이핑 뒤트임'),
        ('05 허리띠','허리띠 버클'),
        ('06 장화와 바지','장화 가죽 구두 뒤축 앞축 밑창 앞코 발등 바지'),
        ('07 손','왼손 오른손 손톱')]
    for obj in original:
        part=obj.name.split('.')[0]
        name=next((label for label,keys in classes if any(k in part for k in keys.split())), '08 금속 장식')
        if name not in groups:
            groups[name]=bpy.data.collections.new(name)
            sc.collection.children.link(groups[name])
        groups[name].objects.link(obj)
        sc.collection.objects.unlink(obj)
    bpy.ops.outliner.orphans_purge(do_recursive=True)
    bpy.context.view_layer.update()
    count=sum(len(o.data.loop_triangles) for o in original)
    print("Final faces",count,flush=True)
    shader=mat.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Specular IOR Level'].default_value=.128
    sc.world.use_nodes=True
    env=sc.world.node_tree.nodes.get('Background')
    env.inputs[0].default_value=(.196,.193,.19,1)
    env.inputs[1].default_value=.96
    # 울·벨벳·가죽 표면의 섬유 요철을 조형 위에 얹는다.
    nodes=mat.node_tree.nodes
    noise=nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value=1301
    noise.inputs['Detail'].default_value=2.65
    bump=nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=.29
    bump.inputs['Distance'].default_value=.00027
    noise.location=(-602,-349);bump.location=(-206,-334)
    mat.node_tree.links.new(noise.outputs['Fac'],bump.inputs['Height'])
    mat.node_tree.links.new(bump.outputs['Normal'],shader.inputs['Normal'])
    for o,fac in zip(lights,[.742,.442,.438,.426]):
        o.data.energy*=fac
        o.data.size=2.85
    sc.cycles.samples=7
    sc.view_settings.look='AgX - Medium High Contrast'
    if '--save' in sys.argv:sc.cycles.samples=21
    if '--save' not in sys.argv:shot('Front',0,w=773,h=1546)
    shot('Side',pi/2,w=773,h=1546)
    shot('Back',pi,w=773,h=1546)
    shot('Face',-.29,(0,125,0),269,959,923)
    shot('Hand',1.02,(111,478,-42),281,723,760)
    shot('Ear',1.53,(0,103,0),151,921,921)
    shot('Hands',1.48,(140,536,-39),136,837,968)
    shot('Hair',2.63,(0,101,6),191,880,960)
    shot('Profile',pi/2,(0,122,0),255,813,766)
    shot('Boot',.97,(0,899,0),292,841,760)
    shot('Oblique',-.64,w=714,h=1140)
    if '--save' in sys.argv:
        shot('Hero',.481,w=1088,h=1800)
        shot('Upper',.47,(0,301,0),609,1170,1414)
        shot('HeadSide',pi/2,(0,122,0),256,967,959)
        shot('Portrait',0,(0,128,0),262,965,977)
        shot('Front',0,w=928,h=1856)
        sc.render.filepath='//Merchant.png'
        for screen in bpy.data.screens:
            for area in screen.areas:
                if area.type=='VIEW_3D':
                    sp=area.spaces.active
                    sp.region_3d.view_rotation=Vector((-.22,1,-.038)).to_track_quat('-Z','Y')
                    sp.region_3d.view_distance=3.29
                    sp.overlay.show_overlays=False
        bpy.ops.object.select_all(action='DESELECT')
        bpy.ops.wm.save_as_mainfile(filepath=str(work/'Merchant_High.blend'),compress=True)
        # 단색 검수 렌더는 파일을 저장한 뒤 적용해 원본 재질을 보존한다.
        clay=bpy.data.materials.new('점토 검수')
        clay.use_nodes=True
        shader=clay.node_tree.nodes.get('Principled BSDF')
        shader.inputs['Base Color'].default_value=(.358,.325,.291,1)
        shader.inputs['Roughness'].default_value=.74
        bpy.context.view_layer.material_override=clay
        sc.cycles.samples=12
        shot('Clay',.422,w=985,h=1650)
        shot('ClayFace',-.44,(0,127,-8),274,945,966)
    (work/'report.json').write_text(json.dumps(dict(high=count,objects=len(original))))
