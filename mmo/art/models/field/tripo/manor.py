"""붉은 지붕 저택의 원본 UV와 세부 재질을 하나의 2K 아틀라스에 배치한다."""
import bmesh
import numpy as np
from mathutils import Vector

# 원본은 왼쪽 위, 넓은 가로 면은 아래, 세로 장식은 오른쪽을 쓴다.
regions = {
    'tile': (0,0,1184,456), 'stone': (1184,0,864,456),
    'band': (0,456,1536,184), 'brass': (1536,456,512,184),
    'glass': (1408,640,320,512), 'gate': (1728,640,320,512),
    'sun': (1408,1152,640,528), 'shutter': (1408,1680,208,368),
    # 기단 교체로 비워진 옛 보수용 UV 띠를 사용한다.
    'ashlar': (0,640,896,160), 'cut': (896,640,224,160),
    'shaft': (1120,640,144,160), 'grille': (1264,640,144,160),
    'oak': (1616,1680,192,368), 'copper': (1808,1680,240,368),
}
border=10

def paint(base,orm,normal):
    rng=np.random.default_rng(773)
    # 기초와 돌계단을 포함한 원본 PBR을 한꺼번에 축소한다.
    t=(np.arange(1408)+.5)*2048/1408-.5
    i=t.astype(int)
    w=(t-i)[:,None,None]
    for image in (base,orm,normal):
        a=image[i]*(1-w)+image[i+1]*w
        image[640:,:1408]=a[:,i]*(1-w.transpose(1,0,2))+a[:,i+1]*w.transpose(1,0,2)
    for name,(x0,y0,width,height) in regions.items():
        y,x=np.mgrid[0:height-2*border,0:width-2*border]
        u=(x+.5)/x.shape[1]
        v=(y+.5)/y.shape[0]
        def noise(a,b):
            g=rng.standard_normal((b+2,a+2))
            xx,yy=u*a,v*b
            j,k=xx.astype(int),yy.astype(int)
            dx,dy=xx-j,yy-k
            dx*=dx*(3-2*dx)
            dy*=dy*(3-2*dy)
            return (1-dy)*((1-dx)*g[k,j]+dx*g[k,j+1])+dy*((1-dx)*g[k+1,j]+dx*g[k+1,j+1])
        coarse=noise(16,10)
        fine=noise(74,65)
        grain=rng.standard_normal(x.shape)
        weather=.038*coarse+.025*fine+.022*grain
        wood=noise(70,5)+.5*np.sin(350*u+coarse*2)
        color=np.zeros((*x.shape,3))
        rough=np.full(x.shape,.76)
        metal=np.zeros_like(rough)
        h=np.zeros_like(rough)
        ao=np.ones_like(rough)
        def layer(mask,col,z,r=.7,m=0,shade=1.):
            color[mask]=col
            rough[mask]=r
            metal[mask]=m
            ao[mask]=shade
            h[mask]=z
        gold=(.765,.562,.263)
        dark=(.125,.084,.06)
        def gild(mask,z=2.):
            layer(mask,gold,z,.34,.76)
        def dist(t):
            return abs((t+.5)%1-.5)
        if name in ('tile','stone'):
            tile=name=='tile'
            # 줄눈을 반 장씩 엇갈리게 하고 기와 아래 가장자리에 곡률을 준다.
            row=v*(17 if tile else 13)+.021*fine
            col=u*(37 if tile else 15)+.018*fine
            if tile:row-=.085*np.cos(2*np.pi*(col+.5*np.floor(row+.1)))
            band=np.floor(row)
            col+=.5*band
            block=rng.normal(size=(40,70))[band.astype(int),col.astype(int)]
            f=row%1
            q=col%1
            seam=np.minimum(dist(row)*18,dist(col)*24)
            bevel=np.clip(seam,0,1)
            if tile:
                color[:]=(.51,.205,.135)
                weather+=.111*block-.32*f**5+.12*np.cos(np.pi*(q-.5))-.45*(1-bevel)
                h=bevel*1.65+2.4*(1-f)+.45*np.sin(q*np.pi)
                rough[:]=.64
                ao=.66+.34*bevel
            else:
                color[:]=(.755,.661,.518)
                weather+=.051*block-.104*(1-bevel)-.20*(1-v)**7
                h=.72*bevel+.22*block
                ao=.88+.12*bevel
        elif name in ('ashlar','cut','shaft','grille'):
            # 작은 패임과 거친 결정은 노멀에, 석재별 색차와 지면의 물때는 바탕색에 반영한다.
            pits=np.clip((-grain-1.38)*.22,0,.44)
            grit=noise(180,36) if name=='ashlar' else noise(49,62)
            weather+=.038*grit-pits*.47
            h=.13*grit+.12*coarse-pits
            color[:]=(.653,.572,.46)
            rough[:]=.79
            if name=='ashlar':
                row=3*v+.008*grit+.009*coarse
                course=np.floor(row)
                col=u*15.0+course*.48+.009*grit+.06*noise(9,2)
                piece=rng.standard_normal((6,22))[course.astype(int),np.floor(col).astype(int)]
                edge=np.minimum(dist(row)*43,dist(col)*56)
                bevel=np.clip((edge-.8)/2.4,0,1)
                color[:]=(.54,.46,.375)
                weather+=.09*piece+.035*coarse-.27*(1-bevel)-.32*(1-v)**3
                h+=1.36*bevel+.24*piece
                ao=.66+.34*bevel-.14*(1-v)**3
                color[...,1]+=.024*np.clip(coarse+.75,0,1)*(1-v)**3
            elif name=='shaft':
                joint=dist(v*6+.012*coarse)*23
                bevel=np.clip((joint-.38)/1.45,0,1)
                weather+=.043*np.cos(2*np.pi*np.floor(v*6)/3)-.25*(1-bevel)
                h+=bevel*1.35
                fade=.13*(v**8+(1-v)**9)
                weather+=.032*noise(5,17)-fade
                ao=.79+.21*bevel-fade
            elif name=='grille':
                # 지하 환기구의 틀과 쇠창살은 석축과 같은 아틀라스를 쓴다.
                edge=np.minimum(.61*np.minimum(v,1-v),np.minimum(u,1-u))
                layer(edge<.107,(.355,.288,.219),.4,.82)
                layer(edge<.079,(.648,.552,.407),1.9,.78)
                layer(edge<.009,(.26,.21,.16),.1,.86)
                layer(edge>.103,(.084,.074,.063),-2.3,.9,0,.45)
                bars=(dist((u-.5)*7)<.092)|(abs(v-.5)<.029)
                layer((edge>.102)&bars,(.28,.265,.224),.52,.54,.58)
                layer((edge>.102)&(dist((u-.5)*7)<.061)&(abs(v-.5)<.019),(.65,.478,.26),1,.48,.45)
        elif name=='glass':
            # 납선과 유리는 금속성과 거칠기를 분리한다.
            a=abs(u-.5)
            rim=np.minimum((.5-a)*.64,np.minimum(v,1-v))
            lead=np.minimum(dist(u*3+v*4.4),dist(u*3-v*4.4))
            color[:]=(.205,.26,.272)
            warm=v<.68
            color[warm]=(.645,.409,.187)
            weather+=.27*np.cos(3*v)+.11*noise(6,9)-.36*abs(u-.5)
            rough[:]=.22
            layer(lead<.048,(.09,.083,.065),.41,.45,.57)
            bars=(a<.032)|(abs(v-.685)<.021)|(rim<.061)
            layer(bars,dark,1.7,.53,.11)
            gild((a<.009)|(abs(v-.685)<.005)|((rim>.026)&(rim<.039)))
            gild(((a-.254)**2+((v-.684)*1.5)**2)<.00089)
            ao*=.61+.39*np.clip(rim*8,0,1)
        elif name in ('oak','shutter','gate'):
            color[:]=(.34,.172,.084)
            weather+=.075*wood
            h+=.10*wood
            joints=dist(u*(6 if name=='shutter' else 10))
            layer(joints<.041,dark,-.86,.74)
            if name=='shutter':
                color[joints>=.041]=(.109,.287,.278)
                layer((abs(v-.84)<.043)|(abs(v-.16)<.043),(.072,.122,.105),1.7)
                gild((dist(u*4)<.092)&(abs(abs(v-.5)-.34)<.015))
            if name=='gate':
                # 양개문에 황동 고리와 경첩을 새긴다.
                a=abs(u-.5)
                lip=np.minimum(dist(u*2)*.30,dist(v*3)*.25)
                layer(lip<.018,(.215,.099,.053),1.3)
                gild((lip>.022)&(lip<.026))
                layer((abs(v-.17)<.021)|(abs(v-.831)<.021),(.12,.105,.081),2,.44,.6)
                gild((dist(u*10)<.104)&(abs(abs(v-.5)-.331)<.009),2.3)
                ring=np.hypot(a-.103,(v-.461)*1.54)
                gild((ring<.054)&(ring>.03),2.8)
                layer(a<.011,dark,-1.)
        elif name=='sun':
            # 삼각 박공의 해 문장과 금테.
            a=u-.5
            b=(v-.335)*.91
            angle=np.arctan2(b,a)
            radius=np.hypot(a,b)
            edge=np.minimum(v,(.5-abs(a))*2-v)
            color[:]=(.074,.236,.241)
            weather+=.05*wood
            layer(edge<.107,dark,1.1)
            gild((edge>.044)&(edge<.062)|(edge>.118)&(edge<.13))
            rays=.169+.123*(1-abs(np.sin(8*angle))**.55)*(.78+.22*np.cos(8*angle))
            gild((radius<rays)&(radius>.135))
            gild((radius<.119)&(radius>.091))
            gild((radius<.067)|(np.abs(radius-.244)<.004))
            h+=.62*np.clip(1-(radius/.068)**2,0,1)
            gild((abs(a)<.014)&(v>.49)&(v<.78))
            gild((np.hypot(abs(a)-.287,b+.13)<.027))
        elif name=='band':
            color[:]=(.285,.152,.085)
            weather+=.06*noise(7,90)
            r=abs(v-.5)
            layer(r>.251,dark,.6)
            gild((abs(r-.34)<.045)|(abs(r-.47)<.016))
            layer(dist(32*u)<.07,(.135,.09,.06),-.77)
            gild((dist(u*32)*2+abs(v-.5)*2)<.33,1.6)
        elif name=='brass':
            color[:]=gold
            rough[:]=.38
            metal[:]=.72
            weather+=.043*noise(5,42)
            h+=.24*np.cos(v*np.pi*6)
        else:
            color[:]=(.126,.397,.368)
            rough[:]=.52
            metal[:]=.36
            weather+=.057*noise(26,4)
            h+=.8*np.clip(1-32*dist(u*4),0,1)
        dy,dx=np.gradient(h+.048*grain+.094*fine)
        n=np.stack((-dx,-dy,np.ones_like(dx)),axis=-1)
        n=.5+.5*n/np.linalg.norm(n,axis=2,keepdims=True)
        orm_patch=np.stack((ao,rough+.04*fine,metal),axis=-1)
        for tex,values in [(normal,n),(orm,orm_patch),(base,color*(1+weather[...,None]))]:
            tex[y0:y0+height,x0:x0+width]=np.pad(np.clip(values,0,1),((border,border),(border,border),(0,0)),mode='edge')

def detail(mesh,base,orm,normal):
    paint(base,orm,normal)
    bm=bmesh.new()
    bm.from_mesh(mesh)
    uv=bm.loops.layers.uv.active

    def coord(name,u,v):
        x,y,a,b=regions[name]
        return ((x+border+u*(a-2*border))/2048,(y+border+v*(b-2*border))/2048)
    # 처마에서 용마루까지, 건물 모서리에서 모서리까지 같은 줄눈을 공유한다.
    for face in bm.faces:
        x,y,z=face.calc_center_median()
        y+=.5
        nx,ny,nz=face.normal
        mat=None
        if z>.605 and abs(x)<.426 and nz>.25 and abs(ny)>.20 and abs(nx)<.35 and (abs(x)<.36 or .36<y<.815):
            mat='tile'
            axis=1 if y<.59 else -1
            def project(x,y,z):
                return .5+axis*x*1.10, min(.998,max(.002,(z-.59)*2.98))
        elif .104<z<.585 and max(abs(nx),abs(ny))>.985 and face.calc_area()>.008:
            mat='stone'
            def project(x,y,z):
                return .5+(-ny*x if abs(ny)>.8 else nx*(y-.575)),(z-.06)*1.78
        if mat:
            points=[Vector(project(v.co.x,v.co.y+.5,v.co.z)) for v in face.verts]
            if abs((points[1]-points[0]).cross(points[2]-points[0]))<1e-7 or any(min(a)<0 or max(a)>1 for a in points):
                mat=None
        if mat:
            for loop,p in zip(face.loops,points):loop[uv].uv=coord(mat,*p)
        else:
            for loop in face.loops:
                u,v=loop[uv].uv
                loop[uv].uv=(u*.6875,.3125+v*.6875)

    # 모서리 받침과 부서진 기단을 대체한다. 계단과 문, 긴 외벽, 탑은 남긴다.
    discard=[]
    for face in bm.faces:
        points=[(v.co.x,v.co.y+.5,v.co.z) for v in face.verts]
        x,y,z=zip(*points)
        corner=(min(x)>.347 or max(x)<-.347) and (max(y)<.369 or min(y)>.774)
        base_piece=max(z)<.113 and (min(x)>.074 or max(x)<-.074 or min(y)>.249)
        stair=min(y)<.216 and max(x)<.108 and min(x)>-.108 and max(z)<.116
        trim=all(.048<abs(a)<.090 and .164<b<.213 and .089<c<.31 for a,b,c in points)
        # 돌림띠 밖으로 튀어나온 원본 받침의 잔여 조각도 제거한다.
        knob=all(-.055<a<-.028 and b<.108 and .33<c<.356 for a,b,c in points)
        if (corner and max(z)<.592) or (base_piece and not stair) or trim or knob:
            discard.append(face)
    bmesh.ops.delete(bm,geom=discard,context='FACES')
    print('Replaced stone faces',len(discard))

    def surface(points,name,coords=None):
        f=bm.faces.new([bm.verts.new((x,y-.5,z)) for x,y,z in points])
        f.smooth=False
        for loop,pt in zip(f.loops,coords or [(0,0),(1,0),(1,1),(0,1)]):
            loop[uv].uv=coord(name,*pt)
        if len(points)>3:bmesh.ops.triangulate(bm,faces=[f])
    def block(x0,x1,y0,y1,z0,z1,mat,side=None):
        a,b,c,e=(x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0)
        A,B,C,E=[(x,y,z1) for x,y,_ in [a,b,c,e]]
        for i,q in enumerate([[a,b,B,A],[c,e,E,C],[e,a,A,E],[b,c,C,B],[A,B,C,E],[e,c,b,a]]):
            surface(q,mat if i<2 or not side else side)
    # 돌의 수평 단면을 둘러 층별로 잇는다. 실제 폭과 깊이의 비율을 반영한다.
    def pier(x,y,profile,cut=.22):
        def ring(z,r):
            a=1-cut
            return [(x+u*r,y+v*r*1.6,z) for u,v in
                    [(-a,-1),(a,-1),(1,-a),(1,a),(a,1),(-a,1),(-1,a),(-1,-a)]]
        for (z,r),(top,r2) in zip(profile,profile[1:]):
            lo,hi=ring(z,r),ring(top,r2)
            for k in range(8):
                mat='shaft' if top-z>.083 else 'cut'
                span=.23 if k%2==0 else 1.
                # 모따기와 얇은 띠에서는 돌무늬가 지나치게 압축되지 않게 한다.
                if mat=='shaft':
                    width=span*.45
                    rect=[(0,0),(width,0),(width,1),(0,1)]
                else:
                    t=.12+.7*min(1.,(top-z+abs(r2-r))*1.45/r)
                    rect=[(0,.06),(span,.06),(span,t),(0,t)]
                surface([lo[k-1],lo[k],hi[k],hi[k-1]],mat,rect)

    # 3단 석축. 정면만 계단 폭만큼 끊어 원본 진입부와 겹치지 않게 한다.
    def course(x0,x1,y0,y1,z,top,mat):
        a,b,c,e=(x0,y0,z),(x1,y0,z),(x1,y1,z),(x0,y1,z)
        A,B,C,E=[(x,y,top) for x,y,_ in [a,b,c,e]]
        # 긴 윗돌은 실제 길이에 따라 나누고 윗면과 옆면의 석재 입자 크기를 맞춘다.
        def dress(q):
            def meters(p):
                return Vector((p[0]*9.92,p[1]*5.95,p[2]*8.75))
            length=(meters(q[1])-meters(q[0])).length
            width=(meters(q[3])-meters(q[0])).length
            count=max(1,round(length/.76))
            du=min(.96,length/count/.98)
            dv=min(.95,width/.67)
            def edge(i,j,fraction):
                return tuple(Vector(q[i]).lerp(Vector(q[j]),fraction))
            for j in range(count):
                l,r=j/count,(j+1)/count
                v0=(.98-dv)*((j*7)%11)/11
                surface([edge(0,1,l),edge(0,1,r),edge(3,2,r),edge(3,2,l)],
                        'cut',[(0,v0),(du,v0),(du,v0+dv),(0,v0+dv)])
        for i,q in enumerate([[a,b,B,A],[c,e,E,C],[e,a,A,E],[b,c,C,B]]):
            span=(x1-x0) if i<2 else (y1-y0)*.6
            if mat=='cut':
                dress(q)
            else:
                offset=.08 if x0<0 else .52
                length=min(span,1-offset)
                surface(q,mat,[(offset,0),(offset+length,0),(offset+length,1),(offset,1)])
        if mat=='cut':
            dress([A,B,C,E] if x1-x0>y1-y0 else [B,C,E,A])
        else:
            surface([A,B,C,E],'cut')
    for sign in (-1,1):
        x0,x1=sorted((sign*.078,sign*.432))
        course(x0,x1,.206,.288,0,.089,'ashlar')
        course(x0,x1,.196,.28,.086,.099,'cut')
        course(x0,x1,.209,.28,.099,.107,'cut')
        a,b=sorted((sign*.411,sign*.445))
        course(a,b,.233,.918,0,.089,'ashlar')
        a,b=sorted((sign*.412,sign*.451))
        course(a,b,.233,.918,.086,.10,'cut')
        a,b=sorted((sign*.416,sign*.441))
        course(a,b,.233,.918,.10,.121,'cut')
    course(-.43,.43,.862,.94,0,.089,'ashlar')
    course(-.43,.43,.862,.952,.086,.099,'cut')
    course(-.43,.43,.862,.935,.099,.107,'cut')
    for sign in (-1,1):
        for y in (.204,.942):
            x=.305*sign
            a,b=sorted((x-.038,x+.038),reverse=y>.5)
            surface([(a,y,.017),(b,y,.017),(b,y,.068),(a,y,.068)],'grille')
        for y in (.254,.907):
            # 네 모서리는 주춧돌, 몸통, 층 사이의 돌림띠와 처마 받침으로 나눈다.
            pier(sign*.427,y,[
                (0,.056),(.018,.056),(.026,.05),(.081,.05),(.085,.054),
                (.098,.054),(.109,.04),(.113,.04),(.119,.034),
                (.307,.034),(.313,.039),(.32,.039),(.325,.045),
                (.333,.051),(.35,.051),(.358,.042),(.365,.042),
                (.371,.036),(.542,.036),(.55,.043),(.557,.043),
                (.574,.055),(.59,.055),(.6,.041)],.28)
        # 현관 양옆의 기둥은 계단 난간 뒤에서 발코니까지 이어진다.
        pier(sign*.066,.211,[
            (.0,.014),(.07,.014),(.076,.019),(.098,.019),(.107,.015),(.112,.013),
            (.19,.013),(.197,.017),(.205,.019),(.216,.019),
            (.218,.017),(.275,.017),(.29,.02),(.303,.02),(.323,.024),(.34,.024)])
    # 아치 안쪽의 채광창은 문 위부터 이맛돌 안쪽까지만 채운다.
    def pane(t):
        return (.047*np.cos(t),.214,.201+.084*np.sin(t))
    for k in range(12):
        a,b=k*np.pi/12,(k+1)*np.pi/12
        points=[(0,.214,.201),pane(a),pane(b)]
        surface(points,'glass',[(.5+x/.095,.046+(z-.201)*7.4) for x,y,z in points])
    block(-.05,.05,.206,.24,.199,.208,'oak')
    # 아치의 쐐기돌을 나누고 중앙의 이맛돌을 더 앞으로 내민다.
    def arch(t,outer,depth):
        half=.046+outer
        return (half*np.cos(t),depth,.204+(.081+outer)*np.sin(t))
    for i in range(11):
        t0,t1=i*np.pi/11+.006,(i+1)*np.pi/11-.006
        outer=.031 if i==5 else .022
        depth=.167 if i==5 else .178
        faces=[]
        for y,pad in ((.223,0),(depth+.005,0),(depth,.002)):
            faces.append([arch(t0+pad,-.001+pad,y),arch(t0+pad,outer-pad,y),
                          arch(t1-pad,outer-pad,y),arch(t1-pad,-.001+pad,y)])
        surface(faces[-1],'cut')
        for back,front in zip(faces,faces[1:]):
            for k in range(4):
                surface([back[k-1],back[k],front[k],front[k-1]],'cut')

    # 창살, 경첩, 유리는 같은 면에 그리고 창턱과 덧창에만 두께를 준다.
    for front in (True,False):
        for upper in (True,False):
            if front:
                centers=[-.310,-.152,.146,.308] if upper else [-.308,-.151,.145,.303]
                y=.227 if upper else .226
            else:
                centers=[-.307,-.139,.001,.138,.300] if upper else [-.307,.001,.300]
                y=.923
            z0,z1=(.429,.54) if upper else (.161,.285)
            for x in centers:
                depth=(y,y+.022) if front else (y-.024,y)
                block(x-.035,x+.035,*depth,z0,z1,'glass','oak')
                if front and abs(x)>.23:
                    for sign in (-1,1):
                        mid=x+sign*.061
                        block(mid-.014,mid+.014,.225,.245,z0-.003,z1+.003,'shutter','oak')
                block(x-.048,x+.048,depth[0]-.006,depth[1]+.006,z0-.011,z0+.001,'oak')
                block(x-.045,x+.045,depth[0]-.004,depth[1]+.004,z1,z1+.006,'brass')
    for x,y,z in [(-.309,.264,.635),(-.148,.302,.646),(.148,.302,.646),(.309,.264,.635)]:
        block(x-.024,x+.024,y,y+.045,z,z+.068,'glass','oak')
        block(x-.03,x+.03,y-.006,y+.047,z-.01,z,'oak')
    for x in (-.31,-.145,.007,.177,.302):
        block(x-.021,x+.021,.857,.896,.648,.715,'glass','oak')
    block(-.045,.043,.236,.259,.082,.203,'gate','oak')
    block(-.04,.04,.232,.26,.371,.552,'gate','oak')
    # 외벽을 따라 얇은 목재와 황동 띠를 둘러 층 사이에 실제 그림자를 남긴다.
    for y0,y1 in [(.177,.233),(.921,.982)]:
        block(-.431,.431,y0,y1,.58,.61,'band','oak')
        for z in (.581,.606):
            block(-.43,.43,y0-.002,y1+.002,z,z+.0035,'brass')
    for y0,y1 in [(.204,.253),(.902,.947)]:
        block(-.426,.426,y0,y1,.334,.355,'band','oak')
    for sign in (-1,1):
        x=sign*.424
        block(x-.015,x+.015,.237,.929,.333,.355,'oak')
        block(x-.016,x+.016,.237,.929,.349,.353,'brass')
    # 박공과 발코니
    surface([(-.098,.205,.611),(.098,.205,.611),(0,.205,.816)],'sun',[(0,0),(1,0),(.5,1)])
    for sign in (-1,1):
        a,b=sign*.098,sign*.088
        corners=[(a,.204,.611),(0,.204,.816),(0,.259,.816),(a,.259,.611)]
        surface(corners if sign>0 else corners[::-1],'oak')
        corners=[(a,.201,.611),(0,.201,.816),(0,.201,.8),(b,.201,.611)]
        surface(corners if sign>0 else corners[::-1],'brass')
    block(-.102,.102,.198,.254,.610,.622,'oak')
    block(-.096,.096,.089,.135,.338,.361,'oak')
    block(-.098,.098,.087,.133,.356,.362,'brass')
    for x in np.linspace(-.088,.088,9):
        block(x-.0024,x+.0024,.093,.103,.36,.401,'copper')
    block(-.1,.1,.087,.112,.4,.406,'brass')
    # 측벽의 창과 수직 기둥은 건물의 옆선을 따라 배치한다.
    for sign in (-1,1):
        for yy in (.409,.767):
            x0,x1=sorted((sign*.425,sign*.435))
            for lo,hi in ((.161,.285),(.429,.54)):
                x=sign*.4355
                a,b=sorted((yy-.056,yy+.056),reverse=sign<0)
                block(x0,x1,yy-.054,yy+.054,lo,hi,'oak')
                surface([(x,a,lo),(x,b,lo),(x,b,hi),(x,a,hi)],'glass')
                block(x0,x1,yy-.071,yy+.071,lo-.009,lo+.001,'oak')
                block(x0,x1,yy-.071,yy+.071,hi,hi+.009,'oak')
        x=sign*.424
        a,b=sorted((.546,.646),reverse=sign<0)
        surface([(x,a,.646),(x,b,.646),(x,b,.761),(x,a,.761)],'glass')
        for yy in (.315,.591,.859):
            a,b=sorted((sign*.419,sign*.437))
            block(a,b,yy-.013,yy+.013,.096,.58,'oak')
        for z in (.118,.326,.568):
            a,b=sorted((sign*.421,sign*.441))
            block(a,b,.275,.88,z,z+.006,'brass')
    # 네 첨탑은 모서리에 얇은 금속 마감과 뾰족한 꼭지를 더한다.
    for x,y in [(-.421,.262),(.420,.262),(-.423,.916),(.423,.916)]:
        rings=[(.744,.056),(.75,.069),(.758,.066),(.768,.044)]
        tip=[(.866,.014),(.886,.017),(.895,.01),(.912,.007),(.921,.012),(.935,.007),(.977,.0008)]
        for profile in [rings,tip]:
            def pos(ring,index):
                z,r=ring
                angle=np.pi*index/5
                return x+r*np.cos(angle),y+r*1.24*np.sin(angle),z
            for j,(lo,hi) in enumerate(zip(profile,profile[1:])):
                for k in range(10):
                    surface([pos(lo,k),pos(lo,k+1),pos(hi,k+1),pos(hi,k)],
                            'copper' if profile is rings and j!=1 else 'brass')
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
