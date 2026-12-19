"""미터 단위의 표면 설계. 한 패치는 고밀도 격자로 만든 다음 모서리 꼭짓점만 로우폴리에 남긴다."""
from math import cos, sin, pi, tau
from random import Random

from mathutils import Vector
from outcrops import ROCKS, fault

models = {}
rng = Random(13748)
Z = Vector((0,0,1))
X = Vector((1,0,0))
Y = Vector((0,1,0))
sides = (-1,1)


def start(key):
    global patches
    patches = models[key] = []
    rng.seed('Westgate/' + key)


def quad(mat,a,b,c,d,uv=(0,0,1,1)):
    patches.append((mat, tuple(map(Vector,(a,b,c,d))),uv))


def box(mat,center,w,d,h,angle=0):
    p=Vector(center)
    u=Vector((cos(angle),sin(angle),0))*w*.5
    v=Vector((-sin(angle),cos(angle),0))*d*.5
    z=Z*h*.5
    for a,b,c in [(u,v,z),(v,z,u),(u,z,-v)]:
        for t in sides:
            r=p+c*t
            quad(mat,r-a-b*t,r+a-b*t,r+a+b*t,r-a+b*t)


def bar(mat,start,end,radius,tip=None,n=6,cap=None):
    p,q=Vector(start),Vector(end)
    axis=(q-p).normalized()
    u=axis.cross(X if abs(axis.x)<.85 else Y).normalized()
    v=axis.cross(u)
    def ring(loc,r):
        return [loc+(cos(tau*i/n)*u+sin(tau*i/n)*v)*r for i in range(n)]
    a,b=ring(p,radius),ring(q,tip if tip is not None else radius)
    for i in range(n):
        quad(mat,a[i-1],a[i],b[i],b[i-1],((i%3)/3,0,(i%3+1)/3,1))
        if cap:
            quad(cap,b[i-1],b[i],q,q)
            quad(cap,a[i],a[i-1],p,p)


def lathe(x,y,profile,n=12,scale=1.,off=0.):
    prev=None
    for z,r,mat in profile:
        cur=[(x+cos(tau*i/n+off)*r,y+sin(tau*i/n+off)*r*scale,z) for i in range(n)]
        if prev:
            repeat=3 if n<15 else 6
            for i in range(n):
                quad(mat,prev[i-1],prev[i],cur[i],cur[i-1],((i%repeat)/repeat,0,(i%repeat+1)/repeat,1))
        prev=cur


def jewel(x,y,z,r,mat='bronze',n=7,stretch=1):
    lathe(x,y,[(z+r*h*stretch,r*w,mat) for h,w in [(-1,0),(-.43,.88),(.4,.93),(1,0)]],n)


def spire(x,y,z,r,h,roof):
    lathe(x,y,[(z,.05,'iron'),(z,r,'walnut'),(z+.09,r*1.02,'bronze'),(z+.15*h,r*.67,roof),
               (z+.50*h,r*.34,roof),(z+.55*h,r*.35,'gold'),(z+h,r*.041,roof),(z+h+.14,0,'gold')],10)
    jewel(x,y,z+h-.04,.104,'gold')


def arch(x,y,z,w,h,fill,frame='limestone',sign=-1):
    # 창 아래와 반원 부분은 연속 UV를 쓴다.
    rad=w/2
    spring=z+h-rad
    def p(dx,dz,depth=.023):
        return x-sign*dx,y+depth*sign,dz
    top=(h-rad)/h
    quad(fill,p(-rad,z),p(rad,z),p(rad,spring),p(-rad,spring),(0,0,1,top))
    for side in sides:
        box(frame,p((rad+.054)*side,(z+spring)/2,.046),.105,.16,spring-z)
        box('basalt',p((rad+.054)*side,spring,.05),.178,.206,.119)
    box(frame,p(0,z,.05),w+.38,.28,.12)
    for i in range(9):
        a,b=i*pi/9,(i+1)*pi/9
        def at(t,r=rad,dep=.023):
            return p(cos(t)*r,spring+sin(t)*r,dep)
        r=rad+(.185 if i==4 else .117)
        quad('bronze' if i==4 else frame,at(a,rad,.126),at(a,r,.126),at(b,r,.126),at(b,rad,.126))
        quad('basalt',at(a,rad,.126),at(b,rad,.126),at(b),at(a))
        quad(frame,at(a,r,.126),at(a,r,-.015),at(b,r,-.015),at(b,r,.126))
        # 창 상부도 아래쪽과 같은 유리 무늬가 이어져야 한다.
        u,v=.5+.5*cos(b),.5+.5*cos(a)
        quad(fill,p(rad*cos(b),spring),p(rad*cos(a),spring),at(a),at(b),
             ((u,top),(v,top),(v,top+sin(a)*(1-top)),(u,top+sin(b)*(1-top))))
    if fill=='door':
        for side in sides:
            jewel(x+side*.12,y+sign*.10,z+.93,.067,'gold')
        box('iron',p(0,z+.775,.044),.032,.043,1.55)
    else:
        box('bronze',p(0,z+h/2,.035),.047,.042,h)
        box('bronze',p(0,spring,.037),w,.045,.052)


def roof(x,y,z,w,d,h,kind):
    # 기와의 폭이 건물 크기에 따라 늘어나지 않게 용마루를 따라 나눠 붙인다.
    bays=max(1,round(w/3.15))
    l,r=x-w/2,x+w/2
    for s in sides:
        edge=y+s*d/2
        for i in range(bays):
            a=x-s*w*(i/bays-.5)
            b=a-s*w/bays
            quad(kind,(a,edge,z),(b,edge,z),(b,y,z+h),(a,y,z+h))
        box('walnut',(x,edge,z-.069),w+.05,.16,.17)
        box('bronze',(x,edge,z+.033),w+.065,.164,.032)
        for side in sides:
            xx=x+side*(w*.5-.19)
            quad('plaster',(xx,y,z-.11),(xx,edge-s*.19,z-.11),(xx,y,z+h-.04),(xx,y,z+h-.04))
            bar('oak',(xx+side*.15,edge,z),(xx+side*.15,y,z+h+.035),.104,n=7)
    bar('bronze',(l-.1,y,z+h),(r+.1,y,z+h),.109,n=8,cap='gold')
    for xx in (l,r):
        jewel(xx,y,z+h+.093,.13,'gold',stretch=1.52)


def wall(material,w,d,base,top):
    # 회랑과 집의 벽은 수평으로만 나눠 돌과 회벽의 밀도를 일정하게 한다.
    for normal,tangent,width,depth in [(X,Y,d,w),(Y,-X,w,d)]:
        n=max(1,round(width/2.8))
        for side in sides:
            p=side*(normal*depth-tangent*width)*.5+Z*base
            for i in range(n):
                q=p+side*width/n*tangent
                quad(material,p,q,q+Z*(top-base),p+Z*(top-base))
                p=q


def turret(x,y):
    # 본채 모서리는 탑 안에 넣고 처마보다 위에서 첨탑 지붕을 시작한다.
    lathe(x,y,[(0,1.075,''),(.28,1.075,'basalt'),(.45,.984,'limestone'),
               (.51,.95,'bronze'),(2.71,.95,'masonry'),(2.78,1.,'basalt'),(2.94,1.,'frieze'),
               (3.03,.946,'limestone'),(5.23,.946,'ashlar'),(5.32,.985,'bronze'),
               (5.97,.985,'masonry'),(6.09,1.085,'limestone'),(6.35,1.085,'frieze'),
               (6.43,1.16,'bronze')],16,off=pi/16)
    for a in (-pi/2,0 if x>0 else pi):
        dx,dy=cos(a),sin(a)
        for z in (1.67,4.16):
            center=Vector((x+.948*dx,y+.948*dy,z))
            box('basalt',center,.081,.425,1.21,a)
            box('lattice',center+Vector((dx,dy,0))*.048,.039,.264,.98,a)
            for t in sides:
                box('limestone',center+Z*(t*.55),.18,.51,.113,a)
    spire(x,y,6.395,1.32,2.94,'verdigris')


def dormer(x,edge,h,skin):
    # 경사 지붕에 박힌 돌출창. 뒤쪽은 용마루에 닿기 전에 지붕 밑으로 들어간다.
    y=edge+.35
    z=h+.19
    top=z+.96
    box('walnut',(x,y+.54,z+.45),1.04,1.08,.94)
    box('lattice',(x,y-.026,z+.43),.77,.044,.76)
    box('limestone',(x,y-.055,z+.016),1.25,.27,.125)
    box('bronze',(x,y-.079,z+.39),.049,.045,.78)
    box('bronze',(x,y-.077,z+.54),.78,.046,.053)
    quad('plaster',(x-.52,y-.009,top-.058),(x+.52,y-.009,top-.058),(x,y-.009,top+.51),(x,y-.009,top+.51))
    for s in sides:
        a=Vector((x+s*.66,y-.182,top-.065))
        b=Vector((x,y-.182,top+.62))
        quad(skin,a,b,b+Y*2.13,a+Y*1.58)
        bar('cedar',a,b,.082,n=6)
        bar('bronze',a-Y*.052,b-Y*.052,.03,n=6)
        bar('oak',(x+s*.439,y-.016,z),(x+s*.439,y-.016,top+.07),.064,n=5)
    bar('copper',b,b+Y*2.04,.059,n=6)
    jewel(x,y-.203,top+.66,.098,'gold',stretch=1.62)


def masonry_details(w,d,h,large):
    y=-d/2
    for x in ([-1.78,0,1.78] if large else [0]):
        dormer(x,y-.265,h,'slate' if large else 'tile')
    # 처마 받침과 빗물받이. 탑이 붙는 앞쪽 모퉁이는 비운다.
    for side in sides:
        span=w*.31 if large and side<0 else w*.468
        for i in range(9 if large else 7):
            x=span*(2*i/(8 if large else 6)-1)
            bar('cedar',(x,side*(d/2-.04),h-.42),(x,side*(d/2+.255),h-.097),.068,n=5)
        bar('copper',(-span-.127,side*(d/2+.338),h-.043),(span+.127,side*(d/2+.338),h-.043),.064,n=6,cap='bronze')
        for s in sides:
            x=s*span
            bar('verdigris',(x,side*(d/2+.142),.29),(x,side*(d/2+.142),h-.24),.056,n=6)
            bar('copper',(x,side*(d/2+.142),h-.24),(x,side*(d/2+.338),h-.043),.068,n=6)
            for z in (.47, h-1.14):
                box('gold',(x,side*(d/2+.148),z),.148,.155,.073)
    if large:
        # 정문 위 발코니. 석재 받침, 깃발 색의 전면, 황동 난간.
        box('basalt',(0,y-.43,2.89),2.66,.93,.178)
        box('frieze',(0,y-.901,2.922),2.73,.103,.185)
        box('limestone',(0,y-.439,3.006),2.81,1.052,.083)
        for s in sides:
            bar('limestone',(s*.91,y,2.405),(s*.91,y-.782,2.828),.137,n=6)
            bar('bronze',(s*1.23,y-.91,3.726),(s*1.23,y,3.726),.055,n=6)
            jewel(s*1.23,y-.91,3.823,.087,'gold')
            for j in (.22,.53):
                bar('iron',(s*1.23,y-j,3.027),(s*1.23,y-j,3.726),.034,n=5)
        for j in range(-5,6):
            bar('bronze' if j%5==0 else 'iron',(j*.246,y-.91,3.037),(j*.246,y-.91,3.74),.055 if j%5==0 else .027,n=5)
        bar('bronze',(-1.32,y-.91,3.726),(1.32,y-.91,3.726),.065,n=6,cap='gold')
        box('heraldry',(0,y-.993,3.37),.67,.047,.637)
    else:
        # 나무틀 옆 쇠고리에 건 길드 간판.
        bar('iron',(-2.28,y-.101,2.729),(-2.28,y-1.25,2.729),.046,n=6)
        for t in (.52,1.06):
            bar('bronze',(-2.28,y-t,2.731),(-2.28,y-t,2.42),.026,n=5)
        box('bronze',(-2.28,y-.79,2.144),.085,.80,.63)
        box('heraldry',(-2.28,y-.79,2.144),.112,.701,.546)


def clock_faces():
    for s in sides:
        y=s*1.29
        # 종탑의 양옆 돌출된 청동 시계와 유리 시각 눈금.
        for r,k,t in [(.766,'basalt',0),(.707,'gold',.083),(.628,'night',.139)]:
            bar(k,(0,y+s*t,4.486),(0,y+s*(t+.102),4.486),r,n=16,cap=k)
        for j in range(12):
            a=tau*j/12
            jewel(.523*cos(a),y+s*.261,4.486+.523*sin(a),.049,'light',n=4)
        for a,r in [(.64,.427),(2.44,.317)]:
            bar('gold',(0,y+s*.297,4.486),(r*cos(a),y+s*.297,4.486+r*sin(a)),.056,.019,n=5)
        jewel(0,y+s*.318,4.486,.081,'bronze')


def market_trim(big):
    d=1.78 if big else .93
    for s in sides:
        # 바깥으로 휘어진 등걸이와 등불의 철제 갓.
        x=s*1.46
        y=-d*.5-.252
        bar('bronze',(s*1.36,-d*.41,2.21),(x,y,2.007),.033,n=5)
        lathe(x,y,[(1.44,.018,''),(1.52,.134,'bronze'),(1.79,.119,'light'),(1.875,.173,'iron'),(1.98,.031,'copper'),(2.04,0,'gold')],6)
        for a in (0,pi):
            bar('iron',(x+.12*cos(a),y,1.51),(x+.116*cos(a),y,1.81),.017,n=4)
    for i in range(3):
        x=(i-1)*.874
        box('walnut',(x,-d/2-.021,.475),.783,.052,.526)
        box('leather' if i!=1 else 'heraldry',(x,-d/2-.062,.477),.674,.051,.408)
        for s in sides:
            jewel(x+s*.339,-d/2-.10,.478,.037,'gold',4)


def building(large):
    w,d,h=(9.28,5.39,5.27) if large else (5.67,3.78,3.51)
    y=-d*.5
    masonry_details(w,d,h,large)
    wall('masonry',w,d,0,2.79 if large else .53)
    wall('ashlar' if large else 'plaster',w,d,2.79 if large else .53,h)
    # 입구를 가로지르지 않도록 기단 전면만 좌우로 나눈다.
    for z,r,k in [(.14,.28,'basalt'),(.38,.16,'limestone')]:
        box(k,(0,.09,z),w+.14,d-.02,r)
        width=w/2-.93
        for side in sides:
            box(k,(side*(1.+width/2),y,z),width,.19,r)
    for z,k,depth in [(h-.13,'walnut',.24)]+([(2.79,'oak',.17)] if large else []):
        box(k,(0,0,z),w+.13,d+.13,depth)
    for side in sides:
        for sign in sides:
            if large and sign<0:
                continue
            px,py=side*(w*.5-.053),sign*d/2
            box('cedar',(px,py,(h+1.255)*.5),.27,.26,h-1.255)
            box('ashlar',(px,py,.65),.45,.41,1.14)
            box('basalt',(px,py,1.24),.52,.45,.17)
        for sign in sides:
            # 탑이 있는 앞면과 평평한 뒷면에 창 간격을 따로 둔다.
            centers=([1.86] if sign<0 else [1.77,3.46]) if large else [1.81]
            for j in centers:
                arch(side*j,sign*d*.5,.77,.79,1.59,'lattice',sign=sign)
                if large:
                    arch(side*j,sign*d*.5,3.18,.74,1.48,'lattice',sign=sign)
                else:
                    for dx in sides:
                        box('walnut',(side*j+dx*.591,sign*(d*.5+.047),1.49),.184,.13,1.28)
                        for z in (1.04,1.89):
                            box('iron',(side*j+dx*.591,sign*(d*.5+.121),z),.205,.028,.065)
        # 측벽에는 들보와 박공을 붙이고 창 양쪽에 틀을 돌린다.
        xx=side*(w*.5+.033)
        box('walnut',(xx,0,h-.05),.184,d-.03,.19)
        box('oak',(xx,0,h+.78),.18,.137,1.72)
        for j in sides:
            box('oak',(xx,j*d*.24,(h+.25)/2),.22,.158,h-.25)
            bar('cedar',(xx,0,h+.08),(xx,j*d*.262,h+.82),.085,n=5)
            for sill in ([.79,3.25] if large else [.88]):
                box('walnut',(xx,j*.49,sill+.64),.13,.764,1.37)
                box('lattice',(xx+side*.056,j*.49,sill+.64),.082,.585,1.13)
                box('limestone',(xx,j*.49,sill),.39,.85,.126)
        xx=side*1.09
        box('cedar',(xx,y-.04,h*.5+.09),.173,.23,h-.18)
        box('bronze',(xx,y-.194,1.94),.23,.33,.096)
        lathe(xx,y-.321,[(1.98,.128,''),(2.04,.156,'bronze'),(2.268,.115,'light'),
                          (2.34,.057,'iron'),(2.39,0,'gold')],6)
        if large:
            px=side*2.804
            box('basalt',(px,y-.045,2.68),.26,.279,4.88)
            bar('gold',(px-.351,y-.237,4.77),(px+.351,y-.237,4.77),.046,n=6,cap='bronze')
            quad('pennant',(px-.274,y-.276,2.49),(px+.274,y-.276,2.49),
                 (px+.274,y-.237,4.77),(px-.274,y-.237,4.77))
        else:
            bar('cedar',(side*2.53,y-.06,2.41),(side*1.46,y-.06,3.33),.068,n=5)
    arch(0,y,.19,1.44,2.26,'door')
    box('limestone',(0,y-.143,.156),1.94,.356,.124)
    box('basalt',(0,y-.467,.068),2.14,.322,.136)
    roof(0,0,h,w+.48,d+.53,2.37 if large else 1.88,'slate' if large else 'tile')
    for x in ([-3.12,3.12] if large else [-1.76]):
        box('brick',(x,.47,h+2.219),.62,.66,1.67)
        for z in (2.71,3.07):
            box('basalt',(x,.47,h+z),.78,.83,.16)
        box('coal',(x,.47,h+3.16),.44,.47,.036)
    if large:
        for s in sides:
            turret(w*.48*s,y+.118)
        arch(0,y,3.073,.975,1.642,'lattice')
    else:
        # 문 위에 벽부터 처마까지 이어지는 외쪽 지붕과 지지대를 둔다.
        quad('slate',(-1.287,y-.94,2.64),(1.287,y-.94,2.64),(1.287,y,3.17),(-1.287,y,3.17))
        box('oak',(0,y-.92,2.579),2.6,.108,.14)
        for x in (-1.09,1.09):
            bar('oak',(x,y-.122,2.21),(x,y-.86,2.61),.064)
            bar('oak',(x,y-.94,2.62),(x,y,3.124),.076)
    for side in sides:
        for j in range(4 if large else 3):
            p=Vector((side*(w*.5+.162),d*.37+.12*sin(j*2),.18+.79*j))
            tip=p+Vector((side*.028,-.16,1.14))
            quad('ivy',p-side*.53*Y,p+side*.53*Y,tip+side*.53*Y,tip-side*.53*Y)


def tower():
    clock_faces()
    for x in sides:
        for y in sides:
            box('ashlar',(x*1.06,y*1.06,2.82),.43,.43,5.65)
            for z in (.42,3.28,5.46):
                box('frieze',(x*1.06,y*1.06,z),.59,.59,.19)
    for z,d,w,k in [(.17,2.93,.42,'basalt'),(1.7,2.23,2.81,'masonry'),(3.19,2.85,.28,'limestone'),
                     (3.39,2.87,.16,'frieze'),(5.69,2.75,.35,'cedar')]:
        box(k,(0,0,z),d,d,w)
    arch(0,-1.12,.436,1.08,2.374,'door')
    for s in sides:
        box('pennant',(s*1.143,0,1.87),.10,1.30,2.16)
        bar('cedar',(s*1.05,-1.05,4.61),(s*.32,-1.05,5.51),.069,n=5)
        bar('cedar',(s*1.05,1.05,4.61),(s*.32,1.05,5.51),.069,n=5)
    bar('oak',(-1.08,0,5.38),(1.08,0,5.38),.12)
    lathe(0,0,[(4.05,.71,''),(4.18,.71,'gold'),(4.39,.5,'bronze'),(5.06,.37,'bronze'),
               (5.16,.16,'gold'),(5.41,.12,'iron')],16)
    jewel(0,0,3.96,.149,'gold')
    spire(0,0,5.81,1.95,3.64,'verdigris')


def well():
    lathe(0,0,[(0,1.,''),(.17,1.,'basalt'),(.21,.92,'limestone'),(.85,.89,'ashlar'),
               (.91,.99,'frieze'),(1.,.97,'limestone'),(1.,.72,'marble'),(.4,.72,'basalt'),(.4,0,'water')],16)
    for side in sides:
        bar('oak',(side*.84,0,.84),(side*.84,0,2.59),.103)
        for z in (1.08,1.91,2.31):
            box('bronze',(side*.84,0,z),.24,.23,.094)
        bar('cedar',(side*.84,0,1.76),(side*.84,side*.62,2.3),.068)
    bar('oak',(-1.03,0,1.94),(1.16,0,1.94),.102,n=9,cap='gold')
    bar('rope',(-.25,0,1.94),(.21,0,1.94),.142,n=9)
    bar('rope',(.06,-.115,1.95),(.06,-.115,1.04),.024)
    lathe(.06,-.115,[(.87,.143,''),(1.17,.174,'boards'),(1.22,.179,'iron')],9)
    roof(0,0,2.39,2.39,1.78,.71,'verdigris')
    # 도르래의 손잡이와 물동이 테두리.
    bar('bronze',(1.127,0,1.934),(1.127,.289,1.747),.057,n=6)
    bar('walnut',(1.088,.289,1.747),(1.315,.289,1.747),.069,n=6,cap='gold')
    for s in sides:
        bar('bronze',(.06+s*.16,-.115,1.17),(.06,-.115,1.38),.019,n=6)
    for j in range(8):
        a=tau*j/8
        jewel(.863*cos(a),.863*sin(a),1.023,.067,'gold',5)


def valance(big, d):
    # 한 천 폭의 세 갈래가 같은 곡선을 지나며 지붕 가장자리로 갈수록 주름이 깊어진다.
    count = 9 if big else 7
    span = 3.12/count
    for j in range(count):
        border = j in (0,count-1)
        stripe = ('wine' if big else 'canvas') if j%2==0 else ('linen' if big else 'sack')
        left = -1.56 + j*span
        for side in sides:
            def edge(u, t):
                x = left+span*u
                drop = (.724 if big else .647)*t + .127*sin(pi*t)
                drop += (.088 if big else .043)*t*(1.-(x/1.56)**2)
                pleat = sin(pi*u) * (.018 + t*.047)
                return Vector((x,side*((d/2+.235)*t+.016*t*sin(x*5.)),3.147-drop+pleat*t))

            def cloth(mat, a, b, c, e, rect=(0,0,1,1)):
                if side>0:
                    quad(mat,a,b,c,e,rect)
                else:
                    quad(mat,b,a,e,c,rect)

            for i in range(3):
                a,b=i/3.,(i+1)/3.
                for start,end in zip((0.,.21,.48,.79,.831),(.21,.48,.79,.831,1.)):
                    color='frieze' if start==.79 else stripe
                    cloth(color,edge(a,start),edge(b,start),edge(b,end),edge(a,end),(a,1.-end,b,1.-start))
                p,q=edge(a,1.),edge(b,1.)
                # 직선으로 자른 끝 대신 겹친 테두리와 부채꼴로 마감한다.
                def hem(v):
                    depth=.146+(.226 if border else .158)*(sin(pi*v)**.83)
                    return edge(v,1.) + Vector((0.,side*.028,-depth))
                r,s=hem(b),hem(a)
                cloth(stripe,p,q,r+Z*.037,s+Z*.037)
                cloth('gold',s+Z*.037,r+Z*.037,r,s)
            if border or j==count//2:
                pin = edge(.5,1.)-Z*(.366 if border else .308)+Y*side*.03
                jewel(*pin,.04,'gold',6)
                bar('wine' if big else 'canvas',pin-Z*.015,pin-Z*.142,.019,.051,n=6)
    # 양 끝의 작은 금속 꽃봉오리와 등걸이로 실루엣을 구분한다.
    for end in sides:
        lathe(1.52*end,0,[(3.1,.05,''),(3.225,.065,'bronze'),(3.26,.113,'gold'),
                           (3.394,.067,'bronze'),(3.52 if big else 3.45,0,'gold')],8)


def market_goods(big, d):
    if big:
        # 염료 상인의 세라믹 병과 묶은 필목. 위아래 단의 색과 끝면을 구분한다.
        box('boards',(0,.478,1.221),2.46,.542,.315)
        box('oak',(0,.48,1.404),2.515,.574,.073)
        for i,(mat,r) in enumerate(zip(('copper','verdigris','glass','wine','bronze','verdigris'),(.17,.143,.202,.181,.165,.15))):
            x, y = -1.+i*.4,.466
            def profile(h, w, skin):
                return (1.433+h*r,w*r,skin)
            lathe(x,y,[profile(*p) for p in [(0,.49,''),(.34,.86,mat),(1.28,1.,mat),
                  (1.48,.98,'gold'),(1.99,.42,mat),(2.54,.311,mat),(2.68,.411,'gold'),
                  (2.79,.375,'bronze'),(2.82,.22,'gold'),(3.02,.24,'endgrain'),(3.04,0,'endgrain')]],8)
        for pile in range(3):
            center = (pile-1)*.812
            box('leather',(center,-.368,1.097),.784,.87,.069)
            for j in range(5):
                r=.113 if j<3 else .111
                x=center+((j-1) if j<3 else (j-3.5))*.233
                h=1.235+(.196 if j>2 else .0)
                mat=('canvas','wine','linen','pennant','heraldry')[(j+2*pile)%5]
                end = -.75 + rng.uniform(-.045,.042)
                bar(mat,(x,end,h),(x,.054,h),r,n=8,cap='endgrain')
                for y in (end+.084,-.114):
                    bar('gold',(x,y,h),(x,y+.037,h),r+.004,n=8)
                bar('walnut',(x,end-.024,h),(x,end+.007,h),.032,n=7,cap='leather')
    else:
        # 과일은 금속 장식과 구분되도록 비금속 표면만 쓰고, 바구니는 아래가 좁은 형태다.
        for i in range(4):
            x = (i-1.5)*.643
            color=('wine','hay','moss','pennant')[i]
            lathe(x,0.,[(1.061,.241,''),(1.105,.273,'oak'),(1.239,.307,'rope'),
                          (1.267,.316,'oak'),(1.296,.309,'rope'),(1.301,.274,'sack'),
                          (1.16,.252,'walnut'),(1.153,0,'walnut')],10,1.18)
            for j in range(13):
                a=j*tau/9+(i+j)*.063
                r=.197 if j<9 else (.095 if j<12 else .0)
                bx=x+cos(a)*r
                by=sin(a)*r*1.16
                z=1.265+rng.uniform(-.018,.018)+(.134 if j==12 else .069 if j>=9 else 0.)
                size = rng.uniform(.068,.081)
                lathe(bx,by,[(z+a*size,radius*size,color) for a,radius in
                             [(-.94,0),(-.55,.79),(.24,1.),(.78,.68),(.81,0.)]],7)
                if j in (9,11,12):
                    bar('walnut',(bx,by,z+.045),(bx+.025,by,z+.096),.008,n=4)

    for sign in sides:
        # 가판대 측면에는 손으로 맞춘 널빤지와 모서리 철띠를 따로 두른다.
        box('walnut',(sign*1.442,0,.508),.063,d*.92,.54)
        for side in sides:
            box('bronze',(sign*1.479,side*d*.398,.505),.045,.065,.56)
            jewel(sign*1.508,side*d*.398,.695,.041,'gold',6)
            jewel(sign*1.508,side*d*.398,.33,.041,'gold',6)
        box('heraldry',(sign*1.482,0,.5),.033,d*.583,.449)
    # 상인이 서는 쪽에도 판재와 철제 고리를 두어 뒤에서 봐도 상자 하나로 보이지 않게 한다.
    for j in (-1,0,1):
        x=j*.882
        box('oak',(x,d*.5+.021,.478),.805,.055,.486)
        box('leather',(x,d*.5+.054,.478),.731,.023,.408)
        box('frieze',(x,d*.5+.073,.478),.518,.023,.105)
        for side in sides:
            jewel(x+side*.319,d*.5+.071,.479,.043,'bronze',6)



def stand(big):
    market_trim(big)
    d=1.78 if big else .93
    box('boards',(0,0,.48),2.86,d,.98)
    for z in (.13,.82,1.):
        box('oak',(0,0,z),3.,d+.09,.14)
    for x in (-1.36,1.36):
        for y in (-d*.41,d*.41):
            height=2.422 if big else 2.501
            bar('cedar',(x,y,0),(x,y,height),.069,n=6)
            jewel(x,y,height,.068,'bronze')
    valance(big,d)
    for x in (-1.36,1.36):
        for sign in sides:
            # 휘어진 천막 안쪽으로 뼈대를 넣고 기둥 위의 받침과 잇는다.
            mid = (x,sign*(d/2+.226)*.56,2.539 if big else 2.584)
            end = (x,sign*(d/2+.216),2.303 if big else 2.391)
            bar('walnut',(x,0,3.072),mid,.05,n=7)
            bar('walnut',mid,end,.05,n=7)
            bar('cedar',(x,sign*d*.41,2.229),mid,.043,n=5)
    bar('walnut',(-1.67,0,3.17),(1.67,0,3.17),.069,n=6,cap='gold')
    market_goods(big,d)


def keg(x=0,y=0,z=0,r=.49):
    lathe(x,y,[(z,.81*r,''),(z+.055,.88*r,'iron'),(z+.53,r,'boards'),(z+1.,.88*r,'boards'),
               (z+1.075,.88*r,'iron'),(z+1.076,0,'endgrain')],12)
    for a in (.19,.86):
        lathe(x,y,[(z+a-.04,r*.96,''),(z+a+.04,r*.96,'iron')],12)


def props():
    start('barrel')
    keg()
    start('crate')
    box('boards',(0,0,.49),.9,.9,.93)
    for i in sides:
        for j in sides:
            box('oak',(i*.44,j*.44,.49),.10,.10,1.)
            box('iron',(i*.44,j*.44,.89),.14,.14,.17)
        box('oak',(0,0,.09 if i<0 else .9),1.01,1.01,.102)
        bar('oak',(-.41,i*.48,.13),(.41,i*.48,.88),.073,n=4)
    start('fence')
    for x in (-1.83,0,1.83):
        box('ashlar',(x,0,.52),.34,.49,1.12)
        box('limestone',(x,0,1.07),.44,.58,.15)
        jewel(x,0,1.25,.139,'bronze',5,1.52)
    for z in (.31,.82):
        box('walnut',(0,0,z),3.82,.17,.147)
    for i in range(12):
        x=i*.299-1.64
        bar('iron',(x,0,.23),(x,0,1.05),.03,n=4)
        jewel(x,0,1.08,.06,'bronze',4,2.)
    start('cart')
    box('boards',(0,.24,.62),1.46,1.98,.18)
    for x in sides:
        for z in (.76,1.,1.24):
            box('oak',(.71*x,.26,z),.087,2.,.174)
        for y in (-.61,1.12):
            box('iron',(.74*x,y,.95),.14,.135,.89)
        bar('walnut',(.58*x,-1.96,.37),(.58*x,1.33,.57),.073)
        hub=Vector((x*.884,.35,.573))
        for i in range(14):
            a,b=tau*i/14,tau*(i+1)/14
            p,q=[hub+.557*(cos(t)*Y+sin(t)*Z) for t in (a,b)]
            bar('iron',p,q,.071,n=5)
            if i%2==0:bar('oak',hub,p,.043,n=4)
        bar('bronze',hub-.17*X,hub+.17*X,.126,cap='gold')
    keg(-.18,.68,.67,.41)
    box('sack',(.18,-.28,.89),.79,.62,.46)
    start('bench')
    for side in sides:
        box('ashlar',(.743*side,0,.27),.237,.61,.54)
        bar('iron',(.743*side,.21,.28),(.743*side,.39,1.16),.063)
    for j in range(3):
        box('oak',(0,(j-1)*.223,.576),2.,.212,.11)
    for z in (.83,1.046):box('walnut',(0,.325,z),2.,.103,.19)
    bundle()
    start('bags')
    for x,y,h in [(-.24,.14,.71),(.18,.21,.85),(.04,-.17,.56)]:
        lathe(x,y,[(0,.16,''),(h*.23,.24,'sack'),(h*.58,.214,'sack'),(h*.83,.074,'sack'),
                   (h*.90,.081,'rope'),(h,.126,'sack'),(h-.023,0,'walnut')],8)
    start('cauldron')
    lathe(0,0,[(.1,.21,''),(.35,.51,'iron'),(.61,.526,'iron'),(.75,.413,'bronze'),
               (.83,.467,'iron'),(.84,.39,'silver'),(.68,.367,'iron'),(.68,0,'water')])
    for i in range(3):
        d=cos(tau*i/3)*X+sin(tau*i/3)*Y
        bar('iron',d*.43,d*.36+Z*.27,.047)
    for s in sides:jewel(s*.519,0,.57,.081,'bronze')
    start('bonfire')
    for i in range(11):
        t=tau*i/11
        jewel(.80*cos(t),.8*sin(t),.11,rng.uniform(.149,.265),'gneiss',6,.84)
        bar('coal',(.62*cos(t),.62*sin(t),.08),(.17*cos(t),.17*sin(t),.59),.088,.07,6,'fire')
        jewel(.29*cos(t),.29*sin(t),.47,.118,'fire' if i%2 else 'light',5,rng.uniform(2.1,4.2))


def spray(mat,p,q,w,twist=0,bent=True):
    # 교차 평면 한 장마다 잎이 여러 장 달린 가지를 그린다.
    p,q=Vector(p),Vector(q)
    axis=(q-p).normalized()
    u=axis.cross(Z if abs(axis.z)<.97 else X).normalized()
    side=(u*cos(twist)+axis.cross(u)*sin(twist))*w*.5
    if bent:
        mid=(q+p)*.5+Z*w*.096
        quad(mat,p-side,p+side,mid+side,mid-side,(0,0,1,.5))
        quad(mat,mid-side,mid+side,q+side,q-side,(0,.5,1,1))
    else:
        quad(mat,p-side,p+side,q+side,q-side)


def tree(style,index):
    pine=style=='pine'
    dead=style=='dead'
    birch=style=='birch'
    bark='birch' if birch else 'cedar' if pine else 'walnut'
    r=.129 if birch else .22 if pine else .274
    stem=Vector((0.,0.,0.))
    knots=[stem]
    skew=rng.uniform(-.28,.28)
    for j in range(6):
        nxt=Vector((skew*j*.45+.114*sin(j*1.73),.13*sin(j*2.32),j+1.))
        bar(bark,stem,nxt,r*(1.-.133*j)*(1.43 if j==0 else 1.),r*(.925-.136*j),8,'endgrain')
        stem=nxt
        knots.append(stem)
    for j in range(6):
        t=tau*j/6+.23
        foot=Vector((cos(t),sin(t),0))
        # 뿌리는 같은 나무껍질을 쓰고 끝이 흙 속으로 가늘어지게 한다.
        elbow=foot*rng.uniform(.27,.46)+Z*.082
        bar(bark,Z*rng.uniform(.32,.59),elbow,r*.64,.064,6)
        bar(bark,elbow,foot*rng.uniform(.5,.78)-Z*.024,.065,.009,5)
    count=31 if pine else 12 if dead else 18
    for j in range(count):
        f=j/count
        angle=2.39996*j+index*.8
        reach=rng.uniform(1.32,1.82)
        reach*=1-.81*f if pine else (1.-.47*f)*(.83 if birch else 1)
        radial=Vector((cos(angle),sin(angle),0))
        tangent=radial.cross(Z)
        z=(1.33 if pine else 1.89 if dead else 2.14)+f*(4.5 if pine else 3.48)
        p=knots[int(z)].lerp(knots[int(z)+1],z%1)
        q=p+radial*reach*.67+Z*(.09 if pine else .57)
        end=p+radial*reach+Z*(-.18 if pine else rng.uniform(.83,1.61))
        bar(bark,p,q,r*.41*(1-.51*f),.048,5)
        bar(bark,q,end,.053,.014,4)
        if not pine:
            for side in sides:
                out=q+(end-q)*.64+side*tangent*.382
                bar(bark,q,out,.044,.012,4)
                if dead:
                    bar(bark,out,out+.21*radial+Z*.342,.021,.004,4)
            if dead:continue
        palette=['oakleaf','beech','oakleaf','goldleaf','bush']
        leaf='pine' if pine else ('beech' if index==1 else 'goldleaf') if birch else palette[index%5]
        # 끝이 같은 크기로 겹치지 않게 수관의 층을 나누고 잔가지가 외곽으로 드러나게 한다.
        length=((.77+.71*(1-f)) if pine else (1.21 if birch else 1.72))*(.89+.085*sin(4.1*j+index))
        if not j%2:
            spur=end+radial*(.55 if pine else .74)+tangent*.24+Z*(-.34 if pine else .36)
            bar(bark,end,spur,.029,.008,4)
            spray(leaf,end-Z*.071,spur+.21*radial,length*.54,angle+.42)
            spray(leaf,spur-.18*radial,spur-.29*tangent+Z*.29,length*.38,angle-.7,False)
        for s in (-1,0,1):
            a=p.lerp(q,.35) if pine else q.lerp(end,.14)
            mid=end+tangent*s*.36+radial*.31
            if pine:
                tip=mid-Z*(.32*abs(s))
                spray(leaf,a+Z*.22,tip,length*1.09,s*.77)
                spray(leaf,a+Z*.11,tip+Z*.35,length*.91,1.44+s*.74,False)
            else:
                aim=(mid-a+Z*.27).normalized()
                spray(leaf,a-.23*aim,a+aim*length,length*1.04,s*.92+rng.uniform(-.39,.39))
                lean=tangent*rng.uniform(-.38,.38)+radial*rng.uniform(.24,.49)
                spray(leaf,mid-(Z*.34+lean)*length,mid+(Z*.54+lean)*length,length*1.12,angle+1.11*s,False)
    if pine:
        for j in range(6):spray('pine',stem-Z*.69,stem+Z*.84,1.13,j*.524)


def crag(x,y,z,width,depth,h,k,sides=8):
    """엇갈리는 층리와 균열이 있는 바위 덩어리."""
    skew=rng.uniform(-.34,.28)
    offset=rng.random()
    angles=[(i+offset+rng.uniform(-.21,.21))*tau/sides for i in range(sides)]
    radii=[rng.uniform(.72,1.19) for _ in angles]
    prev=None
    for t,factor in [(-.02,.91),(.18,1.),(.69,.86),(.91,.64),(1.,.32),(1.03,0)]:
        cur=[]
        for a,m in zip(angles,radii):
            r=m*factor*rng.uniform(.86,1.08)
            cur.append((x+width*(cos(a)*r+skew*t),y+depth*sin(a)*r,z+h*(t+.11*sin(a)*t*factor)))
        if prev:
            for i in range(sides):
                mat=k
                if k in ('granite','gneiss','shale') and t<.4 and i%3==0:mat='moss'
                # 암반의 층리를 정점 고리에 이어서 면마다 무늬가 끊기지 않게 한다.
                u=(i%4)*.25
                if factor==0:
                    # 정상은 위에서 투영해 한 점으로 빨려 들어가는 무늬를 없앤다.
                    def top_uv(point):
                        return (.5+(point[0]-x-skew*width)*.67/width,.5+(point[1]-y)*.67/depth)
                    quad(mat,prev[i-1],prev[i],cur[i],cur[i-1],tuple(map(top_uv,(prev[i-1],prev[i],cur[i],cur[i-1]))))
                else:
                    quad(mat,prev[i-1],prev[i],cur[i],cur[i-1],(u,last,u+.25,(t+.02)/1.05))
        prev=cur
        last=(t+.02)/1.05


def stones(n,huge=False,ore=None):
    mat=['granite','shale','gneiss','moss','basalt'][n%5]
    if huge:
        for i in range(8):
            a=tau*i/8
            crag(3.13*cos(a),3.13*sin(a),0,1.87,2.41,rng.uniform(3.71,8.07),mat)
        crag(0,0,0,3.41,3.48,8.77+n*.89,'gneiss',10)
    else:
        crag(0,0,0,1.01,.766,rng.uniform(1.03,1.58),mat)
    for i in range(6):
        a=tau*i/6
        r=rng.uniform(.17,.54)*(2.51 if huge else 1.)
        x,y=(4.3 if huge else .79)*cos(a),(4.03 if huge else .69)*sin(a)
        crag(x,y,0,r,r*.8,r*rng.uniform(.6,2.04),mat,6)
    # 바위 밑동에는 낮은 부서진 돌을 엇갈려 배치한다.
    state=rng.getstate()
    for j in range(4):
        a=tau*(j+.42)/4
        k=4.12 if huge else .83
        s=.11+.04*cos(a+n)
        crag(k*cos(a),k*sin(a)*.91,0,k*s*1.6,k*s,k*s*1.77,'shale',5)
    rng.setstate(state)
    if ore:
        for j in range(9):
            a=2.4*j
            p=Vector((.51*cos(a),.46*sin(a),.63))
            q=p*1.67+Z*rng.uniform(.14,.72)
            bar(ore,p,q,.147,.119,5)
            bar('silver' if ore=='ore' else 'bronze',q,q+(q-p)*.19,.119,.003,5)


def clump(leaf,n):
    for j in range(n):
        a=tau*j/n
        r=rng.uniform(.04,.33)
        height=rng.uniform(.57,1.08)
        d=X*cos(a)+Y*sin(a)
        p=r*d
        q=d*r*1.73+height*Z
        width=rng.uniform(.48,.86)
        twist=rng.uniform(-.71,.71)
        spray(leaf,p,q,width*.87,twist,True)
        if j%2==0:
            spray(leaf,p*.75,q*.61+Z*.12+d*.32,width*.59,twist+1.35,False)


SHRUBS = ('bush_1','bush_2','berries')


def shrub(key,leaf):
    # 줄기에서 잎자루가 갈라지고 가지 끝으로 가며 잎 무리가 살짝 처진다.
    def sprig(p,a,length,rise,width,roll,pieces):
        d = X*cos(a)+Y*sin(a)
        edge = d.cross(Z)
        arch = rng.uniform(.103,.205)
        for j in range(pieces+1):
            t = j/pieces
            center = p+d*length*t + Z*(rise*t+4*arch*t*(1-t))
            tip = roll*(.31+.69*t)
            half = (edge*cos(tip)+Z*sin(tip))*(.5*width*(1.12-.23*t))
            l,r = center-half,center+half
            if j:
                quad(leaf,left,right,r,l,(0,(j-1)/pieces,1,t))
            left,right = l,r

    berries = key=='berries'
    wide = key=='bush_2'
    count = 9 if wide else 8
    for j in range(count):
        a = j*2.399963+rng.uniform(-.11,.11)
        d = X*cos(a)+Y*sin(a)
        level = (j+.5)/count
        reach = (.51 if wide else .41)*(1.-.68*level)
        rise = .244+level*(.52 if wide else .68)
        start = d*.068
        fork = d*reach+Z*rise
        bar('cedar',start,fork,.029,.009,5)
        for side in (-1,1):
            q = start.lerp(fork,rng.uniform(.58,.91))
            spread = a+side*rng.uniform(.59,1.21)
            sprig(q,spread,rng.uniform(.326,.51),rng.uniform(.049,.265),
                  rng.uniform(.317,.509),side*rng.uniform(.27,.79),2)
        sprig(fork,a,rng.uniform(.41,.63)*(1.-level*.32),rng.uniform(.07,.268),
              rng.uniform(.461,.673),rng.uniform(-.31,.31),3)
        if j%2 or j==0:
            # 낮은 곳의 곁가지는 지면을 향해 비스듬히 뻗는다.
            sprig(start.lerp(fork,.43),a-.81,.57,.044,.502,.23,3)
        if j in (3,5,7):
            sprig(start.lerp(fork,.73),a+2.08,.36,.322,.51,-.32,3)
        if berries and j!=0:
            # 열매 자루가 끝나는 지점에 열매를 모아 바람에 잎이 움직여도 공중에 뜨지 않는다.
            end = fork+d*.195-Z*.042
            bar('cedar',fork,end,.009,.006,3)
            for n in range(2):
                offset = d.cross(Z)*(.054*(n-.5))+Z*(.027*n)
                first = len(patches)
                jewel(*(end+offset),.042,'wine',6)
                # 포도주색 천 타일 가운데만 써서 가장자리의 금색 자수가 열매에 섞이지 않게 한다.
                for k in range(first,len(patches)):
                    mat,points,(l,_,r,_) = patches[k]
                    patches[k] = mat,points,(.23+.19*l,.28,.23+.19*r,.57)


def wild():
    for style,n in [('oak',5),('birch',2),('pine',3),('dead',3)]:
        for j in range(n):
            start(('tree' if not j else f'tree_{j+1}') if style=='oak' else f'tree_{style}_{j+1}')
            tree(style,j)
    for key,n in [('mountain',3),('rock',5),('rock_large',4)]:
        for j in range(n):
            name = key if not j else f'{key}_{j+1}'
            start(name)
            if name in ROCKS:
                fault(name,rng,quad,patches)
            else:
                stones(j+(key=='rock_large'),key=='mountain')
    for key,leaf in zip(['grass','grass_2','grass_3','flower','flower_2'],['grass','rush','herb','poppy','lavender']):
        start(key)
        clump(leaf,5)
    for key,leaf in [('bush_1','bush'),('bush_2','oakleaf'),('plant_1','fern'),('plant_3','foxglove'),
                     ('plant_4','ivy'),('meadow','daisy'),('wheat','wheat'),('berries','beech')]:
        start('foliage/'+key)
        if key in SHRUBS:
            shrub(key,leaf)
        else:
            clump(leaf,5)
    start('flower_planter')
    lathe(0,0,[(0,.34,''),(.088,.36,'basalt'),(.135,.265,'limestone'),(.38,.41,'marble'),
               (.444,.433,'frieze'),(.467,.41,'bronze'),(.457,.344,'limestone'),(.44,0,'walnut')],12)
    for i in range(12):
        a=i*tau/12
        d=X*cos(a)+Y*sin(a)
        spray(('poppy','fern','lavender','daisy')[i%4],d*.085+Z*.423,
              d*(.256 if i%2==0 else .421)+Z*rng.uniform(.72,1.04),.39,a*.24)
    start('foliage/stump')
    bar('walnut',(0,0,0),(.05,0,.63),.46,.34,9,'endgrain')
    for j in range(5):bar('cedar',(.64*cos(tau*j/5),.64*sin(tau*j/5),0),(0,0,.42),.089,.12,5)
    start('foliage/log')
    bar('cedar',(-1.17,0,.25),(1.13,.1,.19),.252,.192,9,'endgrain')
    bar('walnut',(-.24,0,.21),(-.43,-.41,.48),.093,.05,5,'endgrain')
    start('foliage/pebble')
    for j in range(3):jewel(j*.16,cos(j)*.05,.05,.076+.062*j,'granite',5,.57)
    start('foliage/twig')
    for j in range(3):
        bar('cedar',(0,0,0),(.28*cos(j*2),.18*sin(j*2),.71),.037,.013,4)
        spray('thorns',(0,0,.31),(.44*cos(j*2),.29*sin(j*2),.93),.53,j,False)
    for name in ['pine','oak','copper','iron','mugwort','ginseng']:
        start('entities/gather_'+name)
        if name in ('pine','oak'):tree(name,1)
        elif name in ('copper','iron'):stones(2,False,'rust' if name=='copper' else 'ore')
        else:clump('herb' if name=='mugwort' else 'foxglove',9)
    spoils()


def bundle():
    """한 칸 안에 들어가는 곡식 단. 조여진 허리에서 밑동과 이삭 쪽으로 줄기가 벌어진다."""
    start('hay')
    count=24
    # 중심부는 비뚤어진 타원 단면이다. 마디의 UV는 높이를 따라 이어진다.
    rings=[]
    for j,(h,r) in enumerate(((0,.392),(.12,.376),(.46,.267),(.72,.209),(.842,.205),(.99,.246),(1.054,.175),(1.1,.077))):
        ring=[]
        for i in range(count):
            a=i*tau/count
            stem=r*(1+.038*cos(5*a+.64)+.034*sin(7*a)+.018*cos(2*a+j))
            height=h + (.053*sin(5*a)+rng.uniform(-.046,.045) if j>=6 else .012*sin(a*4) if j else 0.)
            ring.append(Vector((stem*cos(a)+.025*(h-.75),stem*sin(a)*.945,height)))
        rings.append(ring)
    for i in range(count):
        k=(i+1)%count
        for j,(low,high) in enumerate(zip(rings,rings[1:])):
            quad('hay',low[i],low[k],high[k],high[i],((i%6)/6,j/7,(i%6+1)/6,(j+1)/7))
        cap=(.021,.0,1.158)
        quad('hay',rings[-1][i],rings[-1][k],cap,cap)
    # 3줄을 조이고 옆으로 짧은 매듭을 늘어뜨린다.
    for row in (-1,0,1):
        for i in range(16):
            def at(a):
                return (.228*cos(a),.215*sin(a),.78+.032*row+.022*sin(2*a+row*.52))
            bar('leather' if row==0 else 'rope',at(i*tau/16),at((i+1)*tau/16),.021,n=5)
    jewel(.083,-.206,.759,.052,'rope',stretch=1.31)
    for side in sides:
        prev=(.083,-.206,.759)
        for step in range(3):
            end=(.083+side*(step+1)*.028,-.235-.035*step,.692-.068*step+.024*side)
            bar('rope',prev,end,.015,.014 if step<2 else .005,n=4)
            prev=end
    # 바깥쪽에 가늘게 갈라진 밑동을 드리워 둥근 윤곽이 한 줄이 되지 않게 한다.
    for i in range(83):
        a=(i+rng.random())*tau/83
        drift=rng.uniform(-.079,.079)
        width=rng.uniform(.004,.015)
        end=rng.uniform(.001,.085)
        u=Vector((cos(a),sin(a),0))
        v=Vector((-sin(a),cos(a),0))
        foot=.426*u+end*Z+drift*v
        mid=.317*u+Z*rng.uniform(.29,.49)+drift*v*.64
        top=.195*u+Z*.732
        mat=rng.choice(('hay','hay','hay','rope','sack'))
        quad(mat,foot-width*v,foot+width*v,mid+width*v,mid-width*v,(.33,.12,.39,.62))
        quad(mat,mid-width*v,mid+width*v,top,top,(.33,.62,.39,.98))
    # 겉은 이삭이 선명한 공용 시트를 겹쳐 놓고 중심에는 작은 곡립을 남긴다.
    for i in range(29):
        a=i*2.399963
        u=Vector((cos(a),sin(a),0))
        v=Vector((-sin(a),cos(a),0))
        radius=(i/29)**.69
        bottom=(.03+.11*radius)*u+.792*Z
        crest=(.065+.226*radius)*u+Z*(1.43-.138*radius+rng.uniform(-.066,.068))+X*.016
        width=rng.uniform(.128,.199)
        cross=v*width
        drift=Z*rng.uniform(-.082,.082)
        quad('wheat',bottom-v*.072,bottom+v*.072,crest+cross+drift,crest-cross-drift)
    for i in range(54):
        a=i*2.399963
        u=Vector((cos(a),sin(a),0))
        v=Vector((-sin(a),cos(a),0))
        radius=(i/54)**.57
        base=u*.155*radius+Z*.869
        head=u*(.046+.257*radius)+Z*(1.226-.162*radius+rng.uniform(-.047,.089))+X*.023
        tip=head+(head-base).normalized()*rng.uniform(.084,.178)
        width=rng.uniform(.004,.011)
        quad('hay',base-v*width,base+v*width,head+v*.006,head-v*.006,(.42,.23,.49,.98))
        bar(rng.choice(('hay','rope','sack')),head,tip,.014,.006,n=3)
        for side in sides:
            mid=head.lerp(tip,.53)
            point=mid+side*v*.024
            quad('sack',head,point,tip,tip,(.62,.31,.66,.8))
    for i in range(19):
        a=rng.uniform(0,tau)
        p=.427*Vector((cos(a),sin(a),.087))
        u=.157*Vector((-sin(a),cos(a),.046))
        v=.008*Vector((cos(a),sin(a),.28))
        quad('hay',p-u-v,p-u+v,p+u+v,p+u-v,(.12,.32,.19,.78))


def spoils():
    """바닥에 떨어졌을 때 위에서 읽히는 주름, 조임끈과 금화 가장자리."""
    start('entities/ground_item')
    count=24

    def cord(p,q,a,b):
        # 굴곡마다 공통 단면을 연결해 끈이 꺾이는 곳에 틈을 남기지 않는다.
        rings=[]
        for step in range(6):
            t=step/5
            c=1-t
            center=p*c**3+a*(3*t*c*c)+b*(3*t*t*c)+q*t**3
            tangent=((a-p)*c*c+(b-a)*(2*t*c)+(q-b)*t*t).normalized()
            axis=tangent.cross(Y).normalized()
            other=tangent.cross(axis)
            section=[center+.0125*(axis*cos(tau*j/5)+other*sin(tau*j/5)) for j in range(5)]
            if rings:
                for j in range(5):
                    quad('rope',rings[j-1],rings[j],section[j],section[j-1])
            rings=section

    def pleat(t,z,ripple,r):
        angle=t*tau/count
        rr=r*(1+ripple*cos(6*angle+z*3)+.016*sin(3*angle+z*5))
        return Vector((cos(angle)*rr,sin(angle)*rr*.9,z))

    def stitch(a,b,mat,repeat=6):
        for j in range(count):
            k=(j+1)%count
            u=j%repeat
            quad(mat,a[j],a[k],b[k],b[j],(u/repeat,0,(u+1)/repeat,1))

    # 아래쪽 가죽과 바이어스 띠, 목의 자주색 천은 같은 단면을 이어 쓴다.
    sections=[
        (.003,.00,.00,''),(.008,.197,.02,'leather'),(.044,.245,.02,'leather'),
        (.064,.26,.018,'bronze'),(.102,.277,.028,'leather'),(.191,.288,.05,'canvas'),
        (.208,.291,.05,'gold'),(.248,.287,.06,'leather'),(.273,.278,.072,'bronze'),
        (.308,.258,.092,'canvas'),(.386,.172,.135,'canvas'),(.411,.137,.111,'wine'),
        (.456,.139,.10,'wine'),(.537,.16,.168,'wine'),(.548,.167,.172,'gold'),
        (.55,.146,.172,'rope'),(.486,.052,.105,'wine'),(.437,.023,.06,'leather'),(.421,0,0,'leather')]
    for i,(z,r,amplitude,mat) in enumerate(sections):
        ring=[]
        for j in range(count):
            p=pleat(j,z,amplitude,r)
            p.z+=max(0,z-.459)*(.15*sin(6*tau*j/count+.4)+.138*sin(3*tau*j/count)+.167*cos(2*tau*j/count))
            if i in range(3,11):
                p.z+=(.01+.004*cos(2*tau*j/count))*sin(3*tau*j/count+z)
            ring.append(p)
        if i:
            stitch(prev,ring,mat)
        prev=ring
    # 두 바퀴 감은 조임끈의 바깥쪽만 노출된다.
    lathe(0,0,[(.4,.123,''),(.409,.161,'bronze'),(.425,.167,'rope'),(.435,.155,'rope'),
               (.444,.169,'gold'),(.46,.161,'rope'),(.472,.138,'rope')],16,.93)
    for sign in sides:
        u=Vector((sign,0,0))
        v=Vector((0,sign,0))
        origin=u*.158+Z*.433
        jewel(*origin,.045,'rope',6,.86)
        for branch in sides:
            p=origin+v*.014*branch
            end=u*(.293+.014*branch)+Z*(.177+.047*branch)+v*.117*branch
            cord(p,end,u*.269+Z*.432+v*.103*branch,u*.315+Z*.34+v*.112*branch)
            bar('gold',end+Z*.012,end-Z*.029,.025,.021,6,'bronze')
            bar('wine',end-Z*.024,end-Z*.074,.018,.033,7,'gold')
        # 양면 가죽 한복판에 방패 모양 봉인을 박는다.
        for r,base,metal in [(.087,.254,'bronze'),(.072,.275,'gold'),(.052,.293,'wine')]:
            pts=[v*base+u*(r*x)+Z*(.224+r*y) for x,y in [(0,-1.08),(-.84,-.26),(-.81,.7),(0,.98),(.81,.7),(.84,-.26)]]
            mid=v*(base+.019)+Z*.224
            for j in range(len(pts)):
                quad(metal,pts[j-1],pts[j],mid,mid)
                quad(metal,pts[j],pts[j-1],pts[j-1]-v*.049,pts[j]-v*.049)
        jewel(*(v*.31+Z*.224),.029,'gold',6,1.15)

    start('entities/SM_GoldPile')
    # 동전 한 닢의 옆면은 두 톤으로 나누고 더미 위에만 돌출 테두리와 인장을 둔다.
    def stack(x,y,n,angle):
        count=10
        for i in range(n):
            z=i*.0165
            dx,dy=x+.004*sin(angle+i*1.98),y+.004*cos(angle+i*1.98)
            profile=[(z,.082,''),(z+.004,.088,'bronze'),(z+.014,.088,'gold')]
            if i==n-1:
                profile.extend([(z+.02,.083,'gold'),(z+.021,.073,'gold'),
                                (z+.017,.068,'bronze'),(z+.017,0,'gold')])
            else:
                profile.extend([(z+.0165,.084,'bronze'),(z+.0165,.073,'gold')])
            lathe(dx,dy,profile,count,1.,angle+.03*i)
        # 다이아몬드 인장과 둘레의 문양이 돌출된다.
        z=(n-1)*.0165+.0168
        lathe(dx,dy,[(z,.05,''),(z+.006,.04,'bronze'),(z+.008,0,'gold')],4,.86,angle)
    for entry in [(-.093,.067,5,.4),(.091,.131,3,.8),(.063,-.06,3,1.3),(-.129,-.125,1,1.8),(.224,-.158,1,-.4)]:
        stack(*entry)


def chapel():
    start('Rotunda')
    # 캐릭터의 발바닥이 원점인 회랑과 원경. 카메라 방향에 관계없이 전체가 이어진다.
    lathe(0,0,[(-.51,6.8,''),(-.19,6.8,'ashlar'),(-.19,6.52,'bronze')],48)
    lathe(0,0,[(-.19,1.79,''),(-.13,1.79,'basalt'),(-.11,1.73,'gold'),(-.06,1.62,'marble'),
               (-.04,1.57,'bronze'),(-.025,1.52,'basalt'),(-.025,1.43,'gold'),
               (-.024,1.17,'frieze'),(-.024,1.11,'bronze'),(-.024,1.08,'basalt')],48)
    # 바닥을 평면 UV로 분할하여 중심에서 무늬가 조이지 않게 한다.
    for i in range(-4,4):
        for j in range(-4,4):
            if i*i+j*j>24:continue
            def point(dx,dy):
                return (i+dx)*1.61,(j+dy)*1.61,-.192
            quad('paving',point(0,0),point(1,0),point(1,1),point(0,1))
    quad('basalt',(-1.1,-1.1,-.028),(1.1,-1.1,-.028),(1.1,1.1,-.028),(-1.1,1.1,-.028))
    for j in range(16):
        a=tau*j/16
        def p(t,r):
            return r*cos(a+t),r*sin(a+t),-.016
        quad('gold',p(0,.21),p(-.111,.55),p(0,1.083 if j%2==0 else .87),p(.111,.55))
    for j in range(12):
        a=tau*(j+.5)/12
        e=X*cos(a)+Y*sin(a)
        along=Z.cross(e)
        pos=e*5.41
        x,y=pos.xy
        lathe(x,y,[(-.2,.53,''),(.21,.52,'basalt'),(.33,.47,'frieze'),(.92,.37,'ashlar'),
                   (.99,.431,'bronze'),(1.1,.331,'marble'),(3.43,.258,'limestone'),(3.49,.34,'gold'),
                   (3.82,.502,'frieze'),(4.19,.47,'basalt')],9)
        if not j%2:
            bottom=pos-e*.52+Z*.42
            quad('pennant',bottom-along*.394,bottom+along*.394,bottom+along*.394+Z*2.98,bottom-along*.394+Z*2.98)
        next_pos=Vector((cos(a+pi/6),sin(a+pi/6),0))*5.41
        mid=(pos+next_pos)*.5
        along=(next_pos-pos).normalized()
        normal=mid.normalized()
        for k in range(10):
            def arc(t,r):
                return mid-along*(r*cos(t))+Z*(2.37+r*sin(t))-normal*.10
            b,c=k*pi/10,(k+1)*pi/10
            for left,right,material in [(1.07,1.135,'bronze'),(1.135,1.38,'limestone'),(1.38,1.44,'frieze')]:
                quad(material,arc(b,left),arc(c,left),arc(c,right),arc(b,right))
            # 아치의 뒷면과 안쪽 곡면까지 막아 비스듬히 봐도 두께가 보이게 한다.
            for r in (1.07,1.44):
                quad('basalt',arc(b,r),arc(c,r),arc(c,r)+normal*.24,arc(b,r)+normal*.24)
            quad('limestone',arc(b,1.07)+normal*.24,arc(b,1.44)+normal*.24,
                 arc(c,1.44)+normal*.24,arc(c,1.07)+normal*.24)
        box('ashlar',mid+Z*.11,2.54,.39,.57,a+pi/2+pi/12)
        box('frieze',mid+Z*4.083,2.54,.57,.31,a+pi/2+pi/12)
        box('bronze',mid+Z*3.92,2.51,.54,.076,a+pi/2+pi/12)
        box('marble',mid+Z*.45,2.5,.57,.12,a+pi/2+pi/12)
        if not j%3:
            x,y=(e*3.71).xy
            lathe(x,y,[(-.21,.34,''),(.14,.33,'basalt'),(.84,.137,'bronze'),(1.01,.317,'gold'),
                       (1.1,.3,'coal'),(1.59,.039,'fire')],8)
        x,y=(e*rng.uniform(12,16)).xy
        h=rng.uniform(1.38,3.27)
        lathe(x,y,[(-4,1.87,''),(h,1.74,'ashlar'),(h+.4,2.01,'frieze')],8)
        spire(x,y,h+.4,2.19,3.39,'slate')
    for i in range(32):
        a=i*tau/32
        crag(21*cos(a),21*sin(a),-4.,5.1,4.8,rng.uniform(3.5,6.4),'gneiss',6)
    lathe(0,0,[(-6,32,''),(21,32,'sky')],48)


def design():
    start('house_small')
    building(False)
    start('house_large')
    building(True)
    start('bell_tower')
    tower()
    start('well')
    well()
    for name in ('market_stand','market_stall'):
        start(name)
        stand(name=='market_stand')
    props()
    wild()
    chapel()
    return models
