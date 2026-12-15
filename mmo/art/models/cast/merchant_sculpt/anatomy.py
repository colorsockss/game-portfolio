"""상인 시트 좌표로 손, 귓바퀴, 머리카락을 구성한다. 두 해상도에 같은 단면을 사용한다."""
import numpy as np
from numpy import pi, sin, cos, exp
from high_detail import axes, vec, grid, interp, unit, ramp, mix, tint, local

skin=np.array([.724,.503,.39])
chestnut=np.array([.197,.141,.112])


def build_hand(patch,s,bone,sheet,game):
    # 손가락마다 중수골두와 마디의 높이, 안쪽으로 쥐는 정도를 달리한다.
    fingers=[(149.8,-39.4,537,574,5.25,15),(149.4,-28.7,538,581,5.32,18),
             (146.8,-18.1,536,577,5.06,18.9),(142.6,-8.15,532,567,4.42,17.35)]
    u,t=grid(145,155)
    a=2*pi*u
    x,z,w,d=interp(t,[(0,147,-19,13.5,15),(.29,146.4,-21,13.1,17.5),
                      (.59,144,-22,12.25,20.2),(.8,143.2,-23,10.48,20.7),
                      (.91,143,-23,8.7,19.6),(1,143,-24,1.75,15.9)])
    depth=-d*sin(a)
    y=485+60*t-(1.66+.12*depth+.011*depth**2)*t**3
    z+=depth
    x+=w*cos(a)-.256*depth*ramp((t-.28)/.58)
    shade=.978+.042*sin(a+.2)
    dorsal=ramp(2.8*cos(a))
    for i,(_,dz,h,_,_,_) in enumerate(fingers):
        delta=z-(-21+(dz+21)*(.59+.41*t))
        tendon=exp(-(delta/1.64)**2)*ramp((t-.25)/.4)*ramp((h-y)/9)
        joint=exp(-(delta/4.2)**2-((y-h+3)/5.1)**2)
        x+=dorsal*(.86*tendon+2.65*joint)
        shade+=dorsal*(.09*tendon-.082*joint)
    x+=.53*cos(3*a+.09*y)*sin(pi*t)
    # 시안의 손등에서 힘줄과 마디에 걸린 색을 읽어 손목부터 잇는다.
    sample=sheet(np.clip(722+depth*.97+.26*(532-y),706,740),np.clip(535+(y-534)*.84,510,540))
    color=mix(tint(skin,shade),sample,.47*dorsal*ramp((539-y)/9))
    if game:
        # 4개 단면에 맞춰 손등의 힘줄과 마디 음영을 부드럽게 잇는다.
        color=mix(tint(skin,shade),sample,.314*dorsal*ramp((531-y)/12))
    palm=patch('손등과 장심',bone,vec(s*x,y,z),color,12,[0,.313,.536,.705,1],164,149,flip=s<0)

    digits=[]
    def digit(name,path,r,roll,thumb=False):
        u,t=grid(73,125)
        a=2*pi*u-(pi/6 if game else 0)
        x,y,z=interp(t,path)
        center=vec(x,y,z)
        tangent=unit(np.gradient(center,axis=0))
        side=unit(np.cross(tangent,[0,0,1]))
        across=np.cross(tangent,side)
        # 끝마디뼈의 진행 방향에 수직인 단면을 잡고, 손톱을 손끝 표면에 이어 붙인다.
        theta=a-roll
        k=cos(theta)
        widths=[(0,1.04),(.133,1.219),(.312,.938),(.412,.992),(.478,.923),(.594,.841),
                (.675,.889),(.739,.791),(.864,.778),(.917,.716),(.965,.506),(1,.054)]
        rad=r*interp(t,widths)[0]
        nail=(abs(sin(theta))/.692)**3.6+abs((t-.86)/.088)**3.6
        plate=ramp((1.18-nail)/.44)*ramp(k*4)
        edge=exp(-((nail-1.13)/.22)**2)*ramp(k*4)
        wrinkle=0
        for joint in ([.33,.622] if thumb else [.418,.678]):
            q=t-joint-.015*sin(theta)**2+.003*sin(5*a)
            wrinkle+=exp(-(q/.0074)**2)+.51*exp(-((q-.024)/.007)**2)+.35*exp(-((q+.022)/.007)**2)
        wrinkle*=abs(k)**3
        rad+=.11*plate-.135*edge-.124*wrinkle+.37*ramp(-k)*exp(-((t-.893)/.095)**2)
        rad+=.068*sin(a*3+.32*t)*sin(pi*t)
        g=center+(rad*cos(a))[...,None]*side+(rad*sin(a))[...,None]*across
        g[...,0]*=s
        shade=.952+.04*cos(2*a)-.188*wrinkle-.114*edge+.021*sin(3*a+8*t)
        shade+=.037*sin(a*3+7*t)+.02*cos(6*a+3*t)
        base=tint(skin,shade)
        base[:,:,0]+=.031*ramp((t-.39)/.6)+.019*sin(4*pi*t)**2
        rgb=mix(base,tint([.818,.586,.493],1+.114*ramp((t-.914)*56)),plate)
        # 뿌리와 두 관절, 손톱 밑과 손끝에 단면을 둔다. 손톱 끝은 별도의 면으로 막는다.
        finger=patch(name,bone,g,rgb,6,[0,.285,.416,.667,.813,.92,.975],73,125,.6-.18*plate,flip=s<0)
        if game:
            digits.append(finger)
            if thumb:
                root=finger.v[0,:-1].mean(0)
                finger.v[0]=mix(root,finger.v[0],.35)
                finger.v[1]=mix(finger.v[1,:-1].mean(0),finger.v[1],1.035)
            else:
                for row in (1,2,3,4,5):
                    finger.v[row]=mix(finger.v[row,:-1].mean(0),finger.v[row],1.04 if row<5 else .974)
    for i,(x,z,y,end,r,bend) in enumerate(fingers):
        l=end-y
        digit('손가락',[(0,x-2,y-10,z+.43),(.168,x+.55,y+1,z),(.41,x-bend*.092,y+l*.4,z-.48+i*.405),
             (.68,x-bend*.37,y+l*.754,z-.2+i*.6),(.88,x-bend*.73,y+l*.939,z+.45+i*.77),
             (1,x-bend,end,z+.81+i*.91)],r,.16+.112*i)
    digit('엄지',[(0,140,508,-28.2),(.175,135,514,-32.3),(.342,131,522,-37.5),
                 (.618,126.4,537,-41.8),(.868,124.3,548.3,-42.7),(1,123.6,554,-41.5)],6.46,1.71,True)


    if game:
        connect_palm(palm,digits[:4],s)


def connect_palm(palm,digits,s):
    # 손등과 손바닥의 경계 고리 12점을 네 개의 육각 단면으로 나눈다.
    # 이웃한 두 손가락은 물갈퀴를 이루는 세 정점과 두 모서리를 함께 쓴다.
    def point(x,y,z):
        return np.array([s*x,z,1015-y],dtype='f')
    back=[point(*v) for v in [(154.8,534,-43.3),(156.2,536,-34.2),(154.1,536.4,-23.2),
                               (150.7,534.6,-13),(146.2,531.5,-5.4)]]
    inside=[point(*v) for v in [(144.4,534,-43.3),(142.2,536,-34.2),(139.3,536,-23.2),
                                 (137.6,534.6,-13),(137.5,531.5,-5.4)]]
    web=[point(*v) for v in [(149,534.1,-45.6),(149.6,541.15,-34.1),(147.6,541,-23.3),
                              (144.8,538.85,-13.1),(141.9,531.6,-3.7)]]
    palm.v[-1]=[back[2],back[1],back[0],web[0],*inside,web[4],back[4],back[3],back[2]]
    # 손목부터 손등, 중수골을 지나 손가락까지 단면을 차례로 펼친다.
    palm.v[-2]=mix(palm.v[-2],palm.v[-1]+[0,0,10.3],.72)
    palm.v[-2,[11,0,1,2],0]+=s*.91
    palm.v[-3]=mix(palm.v[-3],palm.v[-2]+[0,0,10.4],.42)
    palm.v[:,-1]=palm.v[:,0]
    for i,q in enumerate(digits):
        q.v[0]=[back[i+1],back[i],web[i],inside[i],inside[i+1],web[i+1],back[i+1]]
        # 손가락 사이가 꺾여 보이지 않게 물갈퀴에서 첫 마디까지 굴곡을 분산한다.
        q.v[1]=mix(q.v[1],mix(q.v[0],q.v[2],.515),.24)
        # 손등에서 손가락으로 넘어가는 구간은 연결한 메시의 법선을 따른다.
        q.v[1,2,1]+= .41
        q.v[1,5,1]-= .41
        q.s[:33,:,:3]=mix(skin*.972,q.s[:33,:,:3],ramp(np.linspace(0,1,33)[:,None]))
    palm.s[-44:,:,:3]=mix(palm.s[-44:,:,:3],skin*.972,ramp(np.linspace(0,1,44)[:,None]))


def ear(patch,s,portrait):
    # 이전, 대이륜의 두 갈래, 이갑개와 귓불을 하나의 연속된 표면에 새긴다.
    u,t=grid(201,134)
    a=2*pi*u
    r=.006+.994*sin(t*pi*.631)
    v=r*sin(a)
    w=r*cos(a)
    y=103.7+15.18*v-1.35*w
    z=-1.62+w*(10.32-1.17*v-1.15*v*v)-2.83*v
    def bump(i,j,wi,hj):
        return exp(-((z-i)/wi)**2-((y-j)/hj)**2)
    lip=exp(-((r-.861)/.128)**2)*ramp((.66-v)/.36)
    bowl=bump(-3,105.1,4.95,5.02)
    fork=bump(3.28-.049*(y-102)**2,102,1.79,6.79)+.76*bump(1+.61*(y-98),97,1.39,3.71)
    fold=bump(-5-.96*(y-100),99,3.57,1.97)
    tragus=bump(-9,105,2.42,2.36)+.84*bump(-1.94,110.6,2.99,1.81)
    lobe=bump(-4,114.1,5.32,4.35)
    x=37.85+.224*z-.044*(y-102)+3.71*lip+2.52*fork+2.11*fold+2.53*tragus-1.35*bowl+3.83*lobe
    x+=.33*r*sin(a*3+.3)-10.45*ramp((t-.732)/.268)
    shade=.866+.137*lip+.122*fork+.104*tragus-.41*bowl-.27*bump(-6.7,104.9,1.99,2.27)+.077*lobe
    dye=tint([.772,.478,.352],shade)
    tex=portrait(1444+z*5.81,443+(y-103)*6.09)
    dye=mix(dye,tex,.59-.35*ramp((r-.73)/.2))
    x+=1.76*bump(-7.82,105.5,2.34,2.79)-1.18*bump(-5.12,104,2.13,2.14)
    x+=.66*bump(2-.81*(y-98),97,1.2,3.22)
    patch('귓바퀴','Head',vec(s*x,y,z),dye,10,[0,.233,.399,.522,.728,1],155,126,.59,flip=s<0)


def sweep(path,t):
    # 모발이 방향을 바꿀 때도 접선이 끊기지 않는 3차 보간
    p=np.asarray(path)
    v=np.gradient(p,axis=0)
    h=(len(path)-1)*t
    i=np.minimum(h.astype(int),len(path)-2)
    a=(h-i)[...,None]
    return mix(p[i],p[i+1],ramp(a[...,0]))+a*(1-a)*((1-a)*v[i]-a*v[i+1])


def lock(path,u,t,axis):
    center=sweep(path,t)
    mid=center[:,:,:3]
    radius=center[:,:,3]
    tangent=unit(np.gradient(mid,axis=0))
    a=unit(np.cross(tangent,axis))
    b=np.cross(a,tangent)
    phase=-2*pi*u+.37*sin(t*5)+t*.49
    rib=phase*7+.42*sin(2*phase-3*t)
    radius*=1+.049*sin(rib)+.031*cos(phase*4+t)
    points=mid+(radius*cos(phase)*.679)[...,None]*b-(radius*sin(phase))[...,None]*a
    sheen=.861+.128*cos(rib)+.097*sin(rib*3)+.085*cos(rib*7)+.135*cos(phase*3)
    return points,tint(chestnut,sheen)


def tuck(g):
    # 모자 밑으로 들어가는 뒷머리의 부피를 줄여 벨벳을 뚫지 않게 한다.
    x,y,z=axes(g)
    pinch=ramp((99-.24*x-y)/20)*ramp((z-10)/24)
    return vec(x*(1-.165*pinch),y,z*(1-.223*pinch))


def build_head(patch,portrait,sheet,game):
    for s in (-1,1):
        ear(patch,s,portrait)
        # 귀 위로 넘긴 앞머리, 관자놀이의 짧은 가닥, 귀 뒤와 목선을 감싸는 다발
        waves=[
          [(28,61,-34,6),(33,77,-26,8),(37,84,-13,7),(39,80,3,7.6),(39,87,20,8.7),(38,103,27,6),(32,109,22,.18)],
          [(30,68,-27,5),(34,83,-23,6.1),(36,90,-18,4.4),(36.8,94,-12,2.4),(34.8,101,-13,.09)],
          [(31,68,-7,7),(39,75,18,9.56),(41,87,32,10),(41,104,35,8),(36,112,27,6.1),(35,117,31,4.6),(38,116,39,.23)],
          [(34,83,11,6),(36,96,17,7.8),(37,106,15,7.67),(34,115,9,6),(39,124,16,8.2),(35,133,24,5.8),(29,135,18,.15)],
          [(32,94,29,7),(38,109,39,9),(36,121,33,10),(40,129,29,8.61),(38,141,38,7),(31,145,34,4.2),(30,139,30,.19)]]
        u,t=grid(155,203) if game else grid(85,114)
        for i,path in enumerate(waves):
            p=np.array(path,dtype=float)
            p[:,1]+=(1-s)*1.21*sin(np.arange(len(p))*2+i)
            p[:,2]+=(1-s)*1.09*cos(np.arange(len(p))+i)
            if game:
                swept_hair(patch,p,s,i,u,t,portrait)
                continue
            g,dye=lock(p,u,t,[1,0,0])
            g[...,0]*=s
            patch('옆머리','Head',tuck(g),dye,4,6 if i in (0,2,3) else 5,89,159,.58,flip=s<0)
    u,t=grid(308,191)
    a=(u-.5)*2*pi
    y=61+t*89
    z,w,d=interp(t,[(0,23,23,19),(.23,27,35,29),(.49,32,39,28),(.73,30,36,26),
                    (.884,28,34,24),(1,26,14,11)])
    flow=13*a+1.29*sin(t*14+sin(4*a))+.62*sin(a*4+t*3)
    ripple=1.36*cos(flow)+.77*sin(2*flow)
    g=vec((w+ripple)*sin(a),y+2.3*cos(a*7)*t,z-(d+ripple)*cos(a))
    if game:
        # 귀 뒤에서 잔머리 끝이 두상 안으로 들어가도록 목덜미를 완만하게 감싼다.
        w+=3.5*ramp((t-.47)/.39)
        d+=1.63*ramp((t-.63)/.27)
        ripple*=.49
        g=vec((w+ripple)*sin(a),y+.98*cos(a*7)*t,z-(d+ripple)*cos(a))
        base=hair_color(u+.015*sin(flow*.64)+.012*sin(flow*.41),t,5,4)
        rear=sheet(1236-g[:,:,0]*.848,np.clip(103+(.68*(y-101)),101,140))
        side=side_color(g,portrait)
        base=mix(base,mix(side,rear,ramp((-cos(a)-.23)*1.84)),.635)
        rows=[0,.32,.55,.758,.893,1]
    else:
        base=tint(chestnut,.761+.149*sin(flow*3)+.11*cos(flow*9))
        rows=5
    patch('후두부 물결','Head',tuck(g),base,14,rows,346,251,flip=True)


def side_color(g,portrait):
    # 옆모습 시안의 명암을 모발에 맞춘다. 피부와 귓바퀴는 투영하지 않는다.
    _,y,z=axes(g)
    px=1431+np.clip(z*5.2,-142,241)
    py=351+(y-91)*5.9
    py=np.minimum(py,311+388*ramp((px-1519)/49))
    sample=portrait(px,py)
    return tint(chestnut,np.clip(sample.mean(2)*6.4,.31,2.27))


def hair_color(u,t,index,density=1):
    # 굵기와 명도가 다른 가닥을 포갠다. 일부 가닥만 중간마다 빛을 받는다.
    rng=np.random.default_rng(2541+index)
    q=u*density+.052*sin(7*t+index+3*u)+.026*sin(15*t+4*u+index)
    grain=.78+.18*sin(27*q+t)+.14*cos(55*q-t*2.83)
    base=tint(chestnut,grain)
    for k in range(44*density):
        phase=rng.uniform(0,2*pi)
        center=(k+rng.random())/44+.024*sin(t*6+phase)+.008*sin(13*t+phase)
        width=rng.uniform(.004,.014)
        amount=exp(-((q-center)/width)**2)*(.39+.61*sin(3*t+phase)**2)
        value=rng.uniform(-.08,.16)+(.235 if rng.random()<.16 else 0)
        base+=tint([1,.86,.747],value*amount)
    return base


def swept_hair(patch,path,s,index,u,t,portrait):
    # 두피를 향한 안쪽 면 대신 바깥쪽 곡면과 흐름을 따라가는 단면을 늘린다.
    spans=[(4,11),(3,5),(4,10),(3,9),(3,8)]
    cols,rows=spans[index]
    p=path.copy()
    p[1:-1]=.226*p[:-2]+.548*p[1:-1]+.226*p[2:]
    if index>=2:
        p[1:-1]=.158*p[:-2]+.684*p[1:-1]+.158*p[2:]
        p[-2:,0]-=[2.65,5.62]
        p[-2:,2]-=[1.74,4.41]
    if index==4:
        p[-3:,0]-=[1.63,2.88,3.33]
        p[-3:,1]-=[1.4,2.69,3.54]
        p[-3:,2]-=[.42,1.6,1.9]
    p[-1]=.39*p[-2]+.61*p[-1]
    p[-1,3]=.55
    p[:,3]*=1.06
    p[:,0]-=1.61
    center=sweep(p,t)
    mid=center[:,:,:3]
    tangent=unit(np.gradient(mid,axis=0))
    across=unit(np.cross(tangent,[1,0,0]))
    outward=np.cross(across,tangent)
    phase=(u-.5)*4.67+.082*sin(5*t+index)
    r=center[:,:,3]*(1+.024*cos(phase*9+.55*sin(4*t)))
    g=mid+(.72*r*cos(phase))[...,None]*outward+(r*sin(phase))[...,None]*across
    g[...,0]*=s
    # 모발 가닥의 명암을 한 방향으로 모으고 뿌리와 다발 사이에 그늘을 둔다.
    shade=(.5+.55*ramp((cos(phase)+.67)*.9))*(.8+.2*sin(t*pi))
    dye=tint(mix(hair_color(u,t,index),side_color(g,portrait),.538),shade)
    dye+=tint([.11,.083,.065],ramp((cos(74*u+1.53*sin(8*t+index)+sin(24*u))-.83)*6)*shade)
    patch('옆머리','Head',tuck(g),dye,cols,rows,89,159,.625,flip=s<0,wrap=False)


def groom(studio,old):
    rng=studio.rng
    def fibers(g,count,name):
        t=np.linspace(0,1,44)[None,:]
        phi=rng.random((count,1))
        noise=rng.normal(0,1,(count,1))
        u=phi+.015*sin(5*t+noise)+.021*t*noise
        v=np.clip(t*rng.uniform(.861,1.062,(count,1)),0,1)
        a=(u%1)*(g.shape[1]-1)
        b=v*(g.shape[0]-1)
        i=np.minimum(b.astype(int),g.shape[0]-2)
        j=a.astype(int)
        def sample(k):
            return mix(g[k,j],g[k,j+1],a-j)
        surface=mix(sample(i),sample(i+1),b-i)
        mid=g[:,:-1].mean(1)
        axis=mix(mid[i],mid[i+1],b-i)
        fly=rng.random((count,1))**6
        offset=.13+.46*noise+.22*cos(t*8+phi*15)+fly*(2.1+.82*sin(t*6))
        path=surface+unit(surface-axis)*(sin(pi*t)*offset)[...,None]
        path[:,:,1]+=t**4*noise*2.15
        path[:,:,0]+=fly*sin(t*11+noise*4)*sin(pi*t)*1.6
        path[:,:,2]+=fly*sin(t*7+noise*4)*sin(pi*t)*1.5
        hue=rng.random((count,1,1))
        color=(.8+1.16*hue)*chestnut+np.where(hue>.885,.165,0)
        studio.locks(name,path,(.072+.079*rng.random((count,1)))*(1-.944*t**4),color,4)
    for q in old:
        if q.key=='옆머리':
            fibers(local(q.hi),196,'옆머리 결')
    # 뭉친 다발 사이로 가느다란 컬을 빼고 끝으로 갈수록 가닥을 흩는다.
    curls=[
        [(32,71,-27),(36,83,-23),(42,87,-13),(43,82,2),(45,89,21),(44,105,24),(40,109,14)],
        [(29,66,-32),(34,76,-29),(38,84,-25),(39,88,-16),(39,87,-5),(42,83,2)],
        [(33,86,17),(39,98,22),(41,111,17),(37,116,7),(40,124,13),(43,125,20),(44,120,23)],
        [(34,109,20),(37,114,13),(37,124,9),(43,133,19),(42,140,25),(36,144,23),(33,142,18)],
        [(36,92,30),(43,101,39),(41,113,36),(44,119,30),(46,123,39),(42,121,49)],
        [(34,97,42),(40,111,43),(38,120,54),(32,120,59),(28,115,60)]]
    for s in (-1,1):
        for path in curls:
            points=sweep(path,np.linspace(0,1,44))
            points[:,0]*=s
            n=51
            t=np.linspace(0,1,44)[None,:]
            roots=rng.normal(0,1.09,(n,1,3))
            p=points[None]+roots*(1-t[...,None]**3)
            p+=rng.normal(0,.75,(n,1,3))*sin(t*7+roots[:,:,1])[...,None]
            p+=rng.normal(0,2.22,(n,1,3))*(t**4)[...,None]
            colors=chestnut*(.81+1.71*rng.random((n,1,1)))
            studio.locks('옆머리 결',tuck(p),.13*(1-.92*t**3),colors,4)
    # 뒤통수의 곡률을 따라 위아래 층이 다른 각도로 겹치도록 한다.
    u,t=grid(45,65)
    for layer in range(2):
        for j in range(10):
            angle=(j-4.5)*.25+.119*layer+rng.uniform(-.04,.04)
            a=np.array([0,.18,.34,.51,.69,.87,1])
            phi=angle+.122*sin(a*9.8+angle*4.4+layer*2)+.094*a+.059*sin(a*13+angle*2)
            y0=65+31*layer
            end=114+layer*29+rng.uniform(-10,8)
            z=np.array([39,50,56,58,57,61,53]) if not layer else np.array([50,56,56,53,54,49,42])
            y=y0+(end-y0)*a
            y[-1]-=rng.uniform(0,5)
            z=z+rng.uniform(-1,2)-29
            rad=np.array([6,9,9.7,8.66,7.7,4.89,.18])*rng.uniform(.76,1.09)
            path=np.stack([(38+sin(angle*11))*sin(phi),y,29+z*cos(phi),rad],axis=-1)
            g,dye=lock(path,u,t,[sin(angle),0,cos(angle)])
            g=tuck(g)
            studio.surface('뒷머리 다발',g,dye,.599,flip=False)
            fibers(g,134,'뒷머리 결')
