"""미터 단위의 표면 설계. 한 패치는 고밀도 격자로 만든 다음 모서리 꼭짓점만 로우폴리에 남긴다."""
from math import cos, sin, pi, tau
from random import Random

from mathutils.bvhtree import BVHTree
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


def turned(mat,rows,repeat=3):
    """물레로 돌린 면. rows는 아래에서 위로 쌓은 고리이고, 둘레와 높이를 따라 노멀이 이어져 각이 보이지 않는다."""
    n,top=len(rows[0]),len(rows)-1
    def facing(j,k):
        around=rows[j][(k+1)%n]-rows[j][k-1]
        return around.cross(rows[min(j+1,top)][k]-rows[max(j-1,0)][k]).normalized()
    for j in range(top):
        for k in range(n):
            four=((j,k-1),(j,k),(j+1,k),(j+1,k-1))
            patches.append((mat,tuple(rows[a][b] for a,b in four),((k%repeat)/repeat,j/top,(k%repeat+1)/repeat,(j+1)/top),
                            [(facing(a,b%n),1.) for a,b in four]))


def ring(x,y,z,r,n=16,wave=lambda a:1.):
    return [Vector((x+cos(tau*k/n)*r*wave(tau*k/n),y+sin(tau*k/n)*r*wave(tau*k/n),z)) for k in range(n)]


def lid(mat,edge,size=.46):
    """고리의 안쪽을 덮는 평평한 면. 무늬가 가운데로 빨려 들지 않게 위에서 투영한다."""
    center=sum(edge,Vector())/len(edge)
    reach=max((p-center).length for p in edge)/size
    at=lambda p:(.5+(p.x-center.x)/reach,.5+(p.y-center.y)/reach)
    for p,q in zip(edge,edge[1:]+edge[:1]):
        quad(mat,p,q,center,center,(at(p),at(q),(.5,.5),(.5,.5)))


def plank(mat,start,end,half,thick,sag=0.):
    """모를 죽인 널. 나뭇결이 길이를 따라 흐르고 가운데가 살짝 처진다. half와 thick은 너비와 두께의 절반."""
    p,q=Vector(start),Vector(end)
    cut=.35*thick.length
    w,t=half*(1-cut/half.length),thick*(1-cut/thick.length)
    edge=[half+t,w+thick,-w+thick,-half+t,-half-t,-w-thick,w-thick,half-t]
    if half.cross(thick).dot(q-p)<0:edge.reverse()
    size=[(edge[k]-edge[k-1]).length for k in range(8)]
    whole=sum(size)
    # 가운데에서 되짚어 이음새가 없다. 어두운 칸 가장자리는 쓰지 않는다.
    along=(.10,.50,.90,.50,.10)
    rows=[[p.lerp(q,k/4)-Z*sag*(1-(k/2-1)**2)+e for e in edge] for k in range(5)]
    for k in range(4):
        far=0.
        for i in range(8):
            quad(mat,rows[k][i-1],rows[k][i],rows[k+1][i],rows[k+1][i-1],(far,along[k],far+size[i]/whole,along[k+1]))
            far+=size[i]/whole
    for row,s in ((rows[0],-1),(rows[4],1)):
        at=lambda v:(.5+(v-center).dot(half)/half.length_squared*.42,.5+(v-center).dot(thick)/half.length_squared*.42)
        center=sum(row,Vector())/8
        for i in range(8):
            a,b=(row[i-1],row[i])[::s]
            quad('endgrain',a,b,center,center,(at(a),at(b),(.5,.5),(.5,.5)))


def carved(mat,x,y,rows,cut):
    """모서리를 딴 네모 단면을 (높이, 너비, 깊이)대로 쌓은 돌."""
    def loop(z,w,d):
        w,d=w/2,d/2
        return [Vector((x+a,y+b,z)) for a,b in ((w,-d+cut),(w,d-cut),(w-cut,d),(-w+cut,d),(-w,d-cut),(-w,-d+cut),(-w+cut,-d),(w-cut,-d))]
    for low,high in zip(rows,rows[1:]):
        a,b=loop(*low),loop(*high)
        far=0.
        for i in range(8):
            span=(a[i]-a[i-1]).length/.6
            v=low[0]/.6%1.
            quad(mat,a[i-1],a[i],b[i],b[i-1],(far%1.,v,min(far%1.+span,1.),min(v+(high[0]-low[0])/.6,1.)))
            far+=span
    for k,i in enumerate(range(1,7)):
        top=loop(*rows[-1])
        quad(mat,top[0],top[i],top[i+1],top[i+1])


def keg(x=0,y=0,z=0,r=.49):
    # 배가 부른 통널, 네 줄의 쇠테, 테두리보다 낮게 들어간 뚜껑.
    belly=lambda t:r*(.80+.20*(1-(2*t-1)**2)**.8)
    turned('boards',[ring(x,y,z+1.08*t,belly(t)) for t in (0,.16,.34,.5,.66,.84,1.)],4)
    rim=ring(x,y,z+1.08,belly(1.))
    inner=ring(x,y,z+1.08,belly(1.)-.042)
    well=ring(x,y,z+1.02,belly(1.)-.042)
    for k in range(16):
        quad('oak',rim[k-1],rim[k],inner[k],inner[k-1])
        quad('walnut',inner[k-1],inner[k],well[k],well[k-1])
    lid('boards',well)
    for t in (.05,.27,.73,.95):
        turned('iron',[ring(x,y,z+1.08*(t+d),belly(t+d)+.013) for d in (-.034,.034)],4)


def pouch(x,y,z,h,i):
    """제 무게로 주저앉은 자루. 위로 갈수록 묶인 자리로 모이는 주름이 깊어진다."""
    def fold(t,a):
        return 1+.045*cos(2*a+i*1.7)+(.02+.15*t*t)*cos(7*a+i+1.6*t)
    lean=Vector((cos(i*2.3),sin(i*2.3),0))*.03
    def row(t,r,n=16,wave=lambda a:1.,drift=1.):
        return ring(x+lean.x*drift,y+lean.y*drift,z+h*t,r,n,wave)
    turned('sack',[row(t,r*(.86+.28*h),16,lambda a,t=t:fold(t,a),t) for t,r in
                   ((0,.205),(.05,.262),(.22,.292),(.44,.268),(.62,.205),(.74,.118),(.80,.066))],4)
    turned('rope',[row(t,r,8) for t,r in ((.785,.066),(.81,.086),(.835,.066))],4)
    frill=[row(t,r,16,lambda a,t=t:1+1.2*(t-.8)*cos(5*a+i)) for t,r in ((.82,.060),(.90,.092),(1.,.142))]
    turned('sack',frill,4)
    turned('sack',[line[::-1] for line in frill],4)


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
    # 들판의 울타리: 도끼로 다듬은 굵은 말뚝에 쪼갠 가로대를 밧줄로 동여매고 밑동에 돌을 괸다.
    posts=(-1.80,.03,1.80)
    for k,x in enumerate(posts):
        lean=Vector((rng.uniform(-.05,.05),rng.uniform(-.04,.04),0))
        girth,top=rng.uniform(.135,.155),rng.uniform(1.06,1.20)
        hewn=lambda a:1+.07*cos(4*a+k)+.04*cos(3*a+2*k)
        rows=[[p+lean*(z/1.1) for p in ring(x,0,z,girth*r,12,hewn)] for z,r in ((-.06,1.16),(.16,1.02),(.52,.97),(.86,.95),(top-.07,.93),(top,.74))]
        turned('oak',rows,4)
        lid('endgrain',rows[-1])
        for z in (.41,.83):
            wound=[[p+lean*(z/1.1) for p in ring(x,0,z+dz,girth*r,12,hewn)] for dz,r in ((-.062,1.0),(-.045,1.19),(-.014,1.13),(.014,1.21),(.045,1.17),(.062,1.0))]
            turned('rope',wound,4)
        for q in range(3):
            a=k*1.7+q*2.1
            size=rng.uniform(.17,.25)
            crag(x+cos(a)*.22,sin(a)*.20,-.04,size,size*.86,size*.92,'moss' if q==1 else 'granite',7)
    for i,(a,b) in enumerate(zip(posts,posts[1:])):
        for z in (.41,.83):
            lift,side=rng.uniform(-.035,.035),.115*(-1)**i
            wide,thick=Vector((0,.018,.082)),Vector((0,.040,-.008))
            if i==1 and z>.5:
                # 한쪽 끝이 빠져 땅으로 내려앉은 가로대.
                plank('oak',(a-.22,side,z+.02),(b-.24,side+.17,.10),wide,thick,.02)
                continue
            plank('oak',(a-.24,side,z+lift),(b+.24,side,z-lift),wide,thick,.035)
    start('cart')
    box('boards',(0,.24,.62),1.46,1.98,.18)
    for x in sides:
        for z in (.76,1.,1.24):
            box('oak',(.71*x,.26,z),.087,2.,.174)
        for y in (-.61,1.12):
            box('iron',(.74*x,y,.95),.14,.135,.89)
        bar('walnut',(.58*x,-1.96,.37),(.58*x,1.33,.57),.073)
        hub=Vector((x*.884,.35,.573))
        # 나무 바퀴테에 얇은 쇠테를 두르고, 바퀴살은 테 안쪽까지 박는다.
        def tyre(r,dx):
            return [hub+dx*X+r*(cos(tau*k/20)*Y+sin(tau*k/20)*Z) for k in range(20)]
        for mat,shape in (('oak',((.60,-.062),(.49,-.062),(.49,.062),(.60,.062))),('iron',((.60,.068),(.632,.068),(.632,-.068),(.60,-.068)))):
            for a,b in zip(shape,shape[1:]):
                turned(mat,[tyre(*a),tyre(*b)],4)
        for i in range(8):
            d=cos(tau*i/8)*Y+sin(tau*i/8)*Z
            limb('oak',[hub+d*.08,hub+d*.30,hub+d*.52],[.042,.034,.040],6,1)
        limb('walnut',[hub-.16*X,hub,hub+.16*X],[.092,.128,.092],10,1)
        for s in sides:
            end=[hub+s*.16*X+.092*(cos(tau*k/10)*Y+s*sin(tau*k/10)*Z) for k in range(10)]
            for k in range(10):quad('iron',end[k-1],end[k],hub+s*.16*X,hub+s*.16*X)
    keg(-.18,.68,.67,.41)
    for i,(x,y,h) in enumerate(((-.30,-.36,.56),(.28,-.42,.64),(.02,-.02,.52),(.42,.12,.50))):
        pouch(x,y,.70,h,i)
    start('bench')
    # 통돌을 깎은 다리 둘에 널 세 장을 얹고, 휘어 올린 무쇠 받침에 등받이 두 장을 박는다.
    for side in sides:
        x = .70*side
        carved('granite',x,0,[(0,.31,.60),(.07,.31,.60),(.12,.235,.50),(.36,.205,.44),(.43,.26,.56),(.52,.26,.58)],.035)
        limb('iron',[(x,.17,.50),(x,.34,.60),(x,.375,.84),(x,.445,1.20)],[.030,.034,.030,.022],7,2)
    for j in range(3):
        y = (j-1)*.205
        plank('oak',(-1.,y,.555),(1.,y,.555),Y*.096,Z*.040,.012)
        for side in sides:
            box('iron',(.70*side,y,.601),.036,.036,.014)
    for z,y,w in ((.86,.345,.085),(1.075,.385,.095)):
        plank('oak',(-.97,y,z),(.97,y,z),(Z*.98+Y*.19)*w,(Y*.98-Z*.19)*.027,.010)
        for side in sides:
            box('iron',(.70*side,y-.032,z),.034,.012,.034)
    bundle()
    start('bags')
    for i,(x,y,h) in enumerate([(-.25,.14,.71),(.20,.21,.85),(.03,-.20,.56)]):
        pouch(x,y,0,h,i)
    start('cauldron')
    # 무쇠 솥: 둥근 배, 오므린 목, 밖으로 말린 전, 양쪽의 고리 손잡이와 굽은 세 발.
    turned('iron',[ring(0,0,z,r) for z,r in ((.13,.10),(.16,.27),(.26,.42),(.42,.515),(.56,.518),(.68,.455),(.74,.415))],4)
    turned('bronze',[ring(0,0,z,r) for z,r in ((.735,.418),(.76,.440),(.785,.420))],4)
    turned('iron',[ring(0,0,z,r) for z,r in ((.78,.415),(.83,.462),(.86,.468),(.875,.440),(.86,.408))],4)
    turned('iron',[ring(0,0,z,r) for z,r in ((.86,.408),(.76,.392),(.70,.40))],4)
    lid('water',ring(0,0,.735,.394))
    for i in range(3):
        d=cos(tau*i/3+.5)*X+sin(tau*i/3+.5)*Y
        limb('iron',[d*.36+Z*.27,d*.47+Z*.13,d*.45-Z*.01],[.062,.046,.034],7,2)
    for s in sides:
        limb('iron',[X*s*.50-Y*.11+Z*.56,X*s*.60-Y*.085+Z*.60,X*s*.63+Z*.60,X*s*.60+Y*.085+Z*.60,X*s*.50+Y*.11+Z*.56],[.024]*5,6,2)
    start('bonfire')
    state=rng.getstate()
    # 둘러 놓은 돌, 달아오른 숯 바닥, 서로 기대 세운 장작. 불꽃은 맵이 붙이는 이펙트(Hearth)가 그린다.
    for i in range(11):
        t=tau*(i+rng.uniform(-.2,.2))/11
        size=rng.uniform(.16,.225)
        crag(.76*cos(t),.76*sin(t),-.03,size,size*rng.uniform(.74,.95),size*rng.uniform(1.0,1.35),('gneiss','shale','granite')[i%3],7)
    lid('fire',ring(0,0,.045,.47,14,lambda a:1+.07*cos(3*a+1)+.05*cos(7*a)))
    for i in range(10):
        t=2.4*i+rng.uniform(-.3,.3)
        far=.12+.40*((i+.5)/10)**.6
        size=rng.uniform(.085,.125)
        crag(far*cos(t),far*sin(t),-.01,size,size*rng.uniform(.7,1.),size*rng.uniform(1.0,1.5),'coal',5)
    for i in range(7):
        t=tau*i/7+rng.uniform(-.16,.16)
        d,e=X*cos(t)+Y*sin(t),Y*cos(t)-X*sin(t)
        foot=d*rng.uniform(.46,.55)+Z*.05
        tip=d*-.07+e*rng.uniform(-.07,.07)+Z*rng.uniform(.56,.74)
        thick=rng.uniform(.062,.082)
        # 바깥쪽 끝은 아직 나무이고 불에 닿는 위쪽은 숯이 되었다.
        half=foot.lerp(tip,.42)+e*rng.uniform(-.03,.03)
        limb('walnut',[foot,foot.lerp(half,.5),half],[thick,thick*1.02,thick*.96],8,1)
        limb('coal',[half,half.lerp(tip,.5),tip],[thick*.97,thick*.86,thick*.5],8,1)
        side=(half-foot).normalized()
        u=side.orthogonal().normalized();v=side.cross(u)
        end=[foot+(u*cos(tau*k/8)+v*sin(tau*k/8))*thick for k in range(8)]
        for k in range(8):quad('endgrain',end[k],end[k-1],foot,foot)
    for t,z in ((.4,.10),(2.5,.13)):
        d,e=X*cos(t)+Y*sin(t),Y*cos(t)-X*sin(t)
        limb('coal',[d*-.44+e*.16+Z*z,e*.12+Z*(z+.03),d*.46+e*.05+Z*z],[.07,.072,.06],8,1)
    rng.setstate(state)
    for _ in range(22):
        rng.random()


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


def limb(mat,points,radii,n,steps=3,ribs=0.):
    """이어진 관으로 휘는 줄기와 가지. 마디마다 끊기지 않고 빛도 둥글게 받는다. ribs는 밑동의 골."""
    points=[Vector(p) for p in points]
    ends=[points[0]*2-points[1],*points,points[-1]*2-points[-2]]
    path=[]
    for i in range(len(points)-1):
        a,b,c,d=ends[i:i+4]
        for k in range(steps):
            t=k/steps
            path.append((.5*(2*b+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3),radii[i]+(radii[i+1]-radii[i])*t))
    path.append((points[-1],radii[-1]))
    side=(path[1][0]-path[0][0]).orthogonal().normalized()
    prev=None
    for i,(center,r) in enumerate(path):
        axis=(path[min(i+1,len(path)-1)][0]-path[max(i-1,0)][0]).normalized()
        side=(side-axis*side.dot(axis)).normalized()
        other=axis.cross(side)
        ring=[]
        for k in range(n):
            t=tau*k/n
            out=cos(t)*side+sin(t)*other
            ring.append((center+out*r*(1+ribs*cos(5*t)*max(0.,1-i/3)),out))
        if prev:
            for k in range(n):
                four=prev[k-1],prev[k],ring[k],ring[k-1]
                v=(.10,.90) if i%2 else (.90,.10)
                patches.append((mat,tuple(p for p,_ in four),(.08+.28*(k%3),v[0],.36+.28*(k%3),v[1]),[(o,1.) for _,o in four]))
        prev=ring


def bole(mat,points,radii,reaches,turn,n=15):
    """뿌리가 밑동에서 이어져 나오는 줄기. 땅에 닿는 고리는 뿌리마다 바깥으로 뻗고 위로 갈수록 둥글어진다."""
    points=[Vector(p) for p in points]
    ends=[points[0]*2-points[1],*points,points[-1]*2-points[-2]]
    def at(z):
        # 높이가 z인 가운데 줄기의 자리와 굵기
        for i in range(len(points)-1):
            if z<=points[i+1].z or i==len(points)-2:
                break
        a,b,c,d=ends[i:i+4]
        t=min(1.,max(0.,(z-b.z)/(c.z-b.z)))
        return .5*(2*b+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3),radii[i]+(radii[i+1]-radii[i])*t
    foot,r0=points[0].z,radii[0]
    tall=points[-1].z
    levels=[foot,foot+r0*.16,foot+r0*.42,foot+r0*.95,foot+r0*1.9]
    levels+=[levels[-1]+(tall-levels[-1])*k/7 for k in range(1,8)]
    roots=len(reaches)
    rings=[]
    for z in levels:
        center,r=at(z)
        low=max(0.,1-(z-foot)/(r0*1.9))
        ring=[]
        for k in range(n):
            a=turn+tau*k/n
            lobe=max(0.,cos(roots*tau*k/n))
            near=reaches[round(k*roots/n)%roots]
            # 뿌리의 등은 땅에서 멀리 나가고 골은 줄기에 붙는다. 끝은 흙 속으로 내려간다.
            out=r*(1+.10*lobe*low)+(near-r)*lobe**1.6*low**3.2
            ring.append(Vector((center.x+cos(a)*out,center.y+sin(a)*out,z)))
        rings.append(ring)
    def facing(j,k):
        up=rings[min(j+1,len(rings)-1)][k]-rings[max(j-1,0)][k]
        return (rings[j][(k+1)%n]-rings[j][k-1]).cross(up).normalized()
    for j in range(len(rings)-1):
        for k in range(n):
            four=((j,k-1),(j,k),(j+1,k),(j+1,k-1))
            # 껍질의 결은 위아래로 되짚어 이어진다. 타일의 어두운 가장자리는 쓰지 않는다.
            v=(.10,.90) if j%2 else (.90,.10)
            patches.append((mat,tuple(rings[a][b] for a,b in four),(.08+.28*(k%3),v[0],.36+.28*(k%3),v[1]),
                            [(facing(a,b%n),1.) for a,b in four]))


def smooth(a,b,x):
    t=min(1.,max(0.,(x-a)/(b-a)))
    return t*t*(3-2*t)


def crown(leaf,lobes,size,density):
    """잎 덩어리마다 가지 판을 겉면에 둘러 붙인다. 판의 노멀은 덩어리의 바깥을 보고, 밝기는 덩어리의 아래와 속으로 갈수록 준다."""
    top,low=max(c.z+r.z for c,r in lobes),min(c.z-r.z for c,r in lobes)
    def dress(p,face,center,r):
        q=p-center
        out=Vector((q.x/r.x**2,q.y/r.y**2,q.z/r.z**2))
        far=Vector((q.x/r.x,q.y/r.y,q.z/r.z)).length
        out=(out.normalized()+face*.22+Z*.12).normalized()
        light=(.16+.84*smooth(-.55,.85,out.z))*smooth(.15,1.05,far)*(.50+.50*smooth(low,top,p.z))
        for other,s in lobes:
            if other is not center:
                d=p-other
                light*=.42+.58*smooth(.62,1.05,Vector((d.x/s.x,d.y/s.y,d.z/s.z)).length)
        return out,light
    for center,r in lobes:
        count=max(7,round(density*(r.x*r.y+r.x*r.z+r.y*r.z)/size**2))
        turn=rng.random()*tau
        for i in range(count):
            # 덩어리의 아래 끝은 비워 가지가 드러나게 한다.
            z=1.-1.62*(i+.5)/count
            a=turn+2.39996*i
            n=Vector((cos(a)*(1-z*z)**.5,sin(a)*(1-z*z)**.5,z))
            at=center+Vector((n.x*r.x,n.y*r.y,n.z*r.z))*rng.uniform(.74,.96)
            # 가지 끝은 덩어리의 겉을 따라 바깥 아래로 흐른다. 셋 중 하나는 바깥으로 뻗어 윤곽을 깬다.
            flow=(n*(n.z)-Z+Vector((rng.gauss(0,.55),rng.gauss(0,.55),rng.gauss(0,.35)))).normalized()
            stick=i%3==2
            axis=(flow*(.35 if stick else 1.)+n*(1. if stick else rng.uniform(.10,.55))).normalized()
            wide=axis.cross(n).normalized() if axis.cross(n).length>.05 else axis.orthogonal().normalized()
            wide=(wide+n*rng.uniform(-.55,.55)).normalized()
            w=size*rng.uniform(.84,1.18)
            face=axis.cross(wide).normalized()
            if face.dot(n)<0:face=-face
            root=at-axis*w*.52
            tip=at+axis*w*.50-n*w*.05
            half=wide*w*.5
            four=root-half,root+half,tip+half,tip-half
            patches.append((leaf,four,(0,0,1,1),[dress(p,face,center,r) for p in four]))


# 활엽수 다섯과 자작 둘의 생김새: 갈라지는 높이, 줄기의 휨, 큰 가지 수, 퍼지는 너비, 끝의 높이, 큰 덩어리의 반지름.
SHAPES={'oak':[(2.25,.42,5,1.50,4.25,1.16),(2.60,-.34,4,1.22,4.70,1.10),(2.05,.55,6,1.78,3.95,1.14),(2.30,-.50,5,1.42,4.20,1.14),(2.80,.30,5,1.30,4.85,1.06)],
        'birch':[(2.9,.36,5,.92,4.6,.80),(3.2,-.42,6,.98,4.9,.78)]}


def broadleaf(style,index):
    birch=style=='birch'
    fork,bend,count,spread,rise,bulk=SHAPES[style][index]
    bark='birch' if birch else 'walnut'
    r=.125 if birch else .25
    skew=rng.random()*tau
    lean=Vector((cos(skew),sin(skew),0))*bend
    knee=lean*.85+Z*fork*.52
    top=lean*.25+Z*fork
    bole(bark,[(0,0,-.06),lean*.38+Z*fork*.2,knee,top],[r*1.42,r*1.10,r*.90,r*.80],[r*rng.uniform(3.1,4.3) for _ in range(5)],.2)
    lobes=[]
    boughs=[(skew+2.1+tau*j/count+rng.uniform(-.28,.28),rng.uniform(.80,1.12),rng.uniform(-.45,.30),1.) for j in range(count)]
    # 가운데로 솟는 큰 가지.
    boughs.append((skew+3.6,.10,.98 if not birch else 1.25,1.22))
    for j,(angle,out,up,big) in enumerate(boughs):
        d=Vector((cos(angle),sin(angle),0))
        side=d.cross(Z)
        start=knee.lerp(top,rng.uniform(.55,.95)) if j%2 and not birch else top-Z*(.10+.18*j if birch else 0.)
        end=lean*.2+d*spread*out+Z*(rise+up)
        mid=start.lerp(end,.5)+d*spread*.16*out-Z*.10+side*rng.uniform(-.18,.18)
        limb(bark,[start-(mid-start)*.12,start.lerp(mid,.55)+Z*.05,mid,end],[r*.56,r*.44,r*.30,r*.10],6,2)
        scale=big*rng.uniform(.88,1.12)
        radius=Vector((bulk,bulk*rng.uniform(.88,1.08),bulk*(.74 if not birch else .95)))*scale
        lobes.append((end+Z*radius.z*.18,radius))
        for turn in sides:
            # 큰 덩어리 곁의 작은 덩어리는 조금 낮게 물러나 층을 만든다.
            tip=mid.lerp(end,.62)+side*turn*bulk*rng.uniform(.80,1.12)+d*rng.uniform(-.20,.34)-Z*rng.uniform(-.12,.30)
            limb(bark,[mid,mid.lerp(tip,.6)+Z*.12,tip],[r*.22,r*.14,.012],4,1)
            small=bulk*rng.uniform(.54,.74)
            lobes.append((tip+Z*small*.2,Vector((small,small,small*(.76 if not birch else 1.)))))
    palette=['oakleaf','beech','oakleaf','goldleaf','bush']
    crown(('beech' if index else 'goldleaf') if birch else palette[index],lobes,.72 if birch else .96,2.3 if birch else 3.0)


def snag(index):
    """잎이 없는 고목. 비틀린 줄기가 갈라지고 가지 끝이 꺾인다."""
    skew=rng.random()*tau
    lean=Vector((cos(skew),sin(skew),0))*(.45,.7,.3)[index]
    knots=[Vector((0,0,-.05)),lean*.5+Z*.9,lean*-.1+Z*2.0,lean*.55+Z*3.05,lean*.2+Z*4.2]
    bole('walnut',knots,[.40,.27,.23,.16,.05],[rng.uniform(.85,1.2) for _ in range(5)],.2)
    for j in range(8):
        f=j/8
        a=skew+2.39996*j
        d=Vector((cos(a),sin(a),0))
        side=d.cross(Z)
        at=1.75+f*2.1
        i=min(3,int(at/1.05))
        base=knots[i].lerp(knots[i+1],min(1.,max(0.,(at-knots[i].z)/(knots[i+1].z-knots[i].z))))
        reach=(1.75-.75*f)*rng.uniform(.8,1.1)
        elbow=base+d*reach*.42+Z*rng.uniform(.10,.35)+side*rng.uniform(-.14,.14)
        tip=base+d*reach+Z*rng.uniform(.55,1.05)+side*rng.uniform(-.25,.25)
        limb('walnut',[base,elbow,elbow.lerp(tip,.55)+side*rng.uniform(-.12,.12),tip],[.115*(1-.45*f),.075*(1-.4*f),.042,.008],6,2)
        for turn in sides:
            start_=elbow.lerp(tip,rng.uniform(.15,.55))
            out=start_+(d*.45+side*turn*.55)*rng.uniform(.5,.85)+Z*rng.uniform(.20,.55)
            limb('walnut',[start_,start_.lerp(out,.5)+Z*.07,out],[.034,.022,.005],4,1)


def conifer_dress(first):
    """침엽수의 잎은 원뿔의 바깥을 보고 층의 끝이 밝다."""
    for i in range(first,len(patches)):
        mat,points,uv,*_=patches[i]
        if mat!='pine':continue
        extra=[]
        for p in points:
            out=Vector((p.x,p.y,0))
            far=out.length/max(.35,1.95*(1-p.z/7.6))
            extra.append(((out.normalized()+Z*.62).normalized(),(.20+.80*smooth(.25,1.05,far))*(.62+.38*smooth(1.,6.4,p.z))))
        patches[i]=mat,points,uv,extra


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
        stem=Vector((skew*j*.45+.114*sin(j*1.73),.13*sin(j*2.32),j+1.))
        knots.append(stem)
    bole(bark,[-Z*.06,*knots[1:]],[r*1.36]+[r*(1.-.140*j) for j in range(1,7)],[rng.uniform(.62,.95) for _ in range(5)],.23)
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


def stones(n,huge=False):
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


def lode(ore):
    """채집 광맥. 갈라진 바위의 겉을 따라 광석 덩어리가 박혀 있고, 굵은 곳에서 결정이 비스듬히 자라 나온다."""
    base='rock_2' if ore=='rust' else 'rock_4'
    # 접힘 검사를 통과한 들판의 바위와 같은 난수를 쓴다.
    fault(base,Random('Westgate/'+base),quad,patches)
    shell=[p for _,p,_ in patches]
    rock=BVHTree.FromPolygons([v for p in shell for v in p],[tuple(range(4*i,4*i+4)) for i in range(len(shell))])
    high=max(v.z for p in shell for v in p)
    metal,crust=('bronze','rust') if ore=='rust' else ('silver','ore')
    # 잿빛 철광은 바위와 색이 가까워 더 굵게 드러낸다.
    bold=1. if ore=='rust' else 1.3
    def lump(p,n,r,mat):
        u=n.orthogonal().normalized()
        v=n.cross(u)
        turn,count=rng.random()*tau,6
        def ring(up,wide):
            return [p+n*r*(up+rng.uniform(-.09,.09))+(u*cos(turn+tau*k/count)+v*sin(turn+tau*k/count))*r*wide*rng.uniform(.78,1.2) for k in range(count)]
        low,mid,crown=ring(-.35,1.),ring(.30,.92),ring(.68,.46)
        for a,b,t in ((low,mid,.1),(mid,crown,.5)):
            for k in range(count):
                quad(mat,a[k-1],a[k],b[k],b[k-1],(.1+.4*(k%2),t,.5+.4*(k%2),t+.4))
        for k in range(1,count-1):
            quad(mat,crown[0],crown[k],crown[k+1],crown[k+1],(.25,.25,.75,.75))
    def shard(p,d,length,r):
        # 끝을 한쪽으로 비스듬히 깎은 육각 결정.
        u=d.orthogonal().normalized()
        v=d.cross(u)
        turn=rng.random()*tau
        ring=lambda t,w:[p+d*length*t+(u*cos(turn+tau*k/6)+v*sin(turn+tau*k/6))*r*w*(1.18 if k%3==0 else .88) for k in range(6)]
        low,mid=ring(-.12,1.),ring(.70,.86)
        tip=p+d*length+u*r*.30
        for k in range(6):
            quad(crust,low[k-1],low[k],mid[k],mid[k-1],(.12+.38*(k%2),.1,.50+.38*(k%2),.9))
            quad(metal,mid[k-1],mid[k],tip,tip,(.2,.2,.8,.8))
    for i in range(3):
        a=tau*i/3+rng.uniform(-.3,.3)
        climb=rng.uniform(-1.,1.)
        for j in range(8):
            t=j/7
            angle=a+(t-.5)*1.05*(1 if i%2 else -1)
            out=X*cos(angle)+Y*sin(angle)
            level=high*(.16+.62*t if climb>0 else .74-.56*t)
            hit,n,_,_=rock.ray_cast(out*4+Z*level,-out)
            if not hit:
                continue
            thick=1.-abs(2*t-1)
            lump(hit,(n+Z*.25).normalized(),high*bold*(.050+.075*thick)*rng.uniform(.8,1.2),crust if j%(3 if ore=='rust' else 2) else metal)
            if j in (3,4):
                for k in range(2):
                    d=(n*.55+Z*.8+out.cross(Z)*rng.uniform(-.75,.75)).normalized()
                    shard(hit+out.cross(Z)*high*rng.uniform(-.10,.10),d,high*bold*rng.uniform(.24,.42),high*bold*rng.uniform(.050,.080))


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


TUFTS = ('plant_3','meadow','wheat')


def tuft(key,leaf):
    """한 뿌리에서 자란 포기. 가운데를 가로지르는 세 장이 속을 채우고, 바깥 다섯 장이 사방으로 눕는다."""
    own = Random(key)
    for j in range(3):
        a = pi*j/3+own.uniform(-.2,.2)
        d = X*cos(a)+Y*sin(a)
        lean = Vector((own.uniform(-.09,.09),own.uniform(-.09,.09),0))
        width = own.uniform(.74,.90)
        side = d*width*.5
        height = own.uniform(.90,1.08)
        quad(leaf,lean*-.4-side,lean*-.4+side,lean+side+Z*height,lean-side+Z*height)
    for j in range(5):
        a = tau*(j+.5)/5+own.uniform(-.25,.25)
        d = X*cos(a)+Y*sin(a)
        spray(leaf,d*.05,d*own.uniform(.40,.56)+Z*own.uniform(.62,.84),own.uniform(.56,.74),own.uniform(-.3,.3),True)
    for _ in range(20):
        # 예전 다발이 쓰던 만큼 넘겨 뒤에 만드는 모델의 모양을 지킨다.
        rng.random()


# 밑동에서 잎줄기가 사방으로 휘어 퍼지는 풀: (잎줄기 수, 길이, 솟는 높이, 너비, 끝이 처지는 정도)의 고리를 바깥부터 쌓는다.
ROSETTES = {'plant_1': ((9,.92,.62,.50,.60),(6,.62,.76,.40,.32)),
            'plant_4': ((8,.86,.34,.62,.34),(5,.52,.46,.54,.20))}
SHRUBS = ('bush_1','bush_2','berries')


def rosette(key,leaf):
    own = Random(key)
    first = 0.
    for count,length,rise,width,droop in ROSETTES[key]:
        first += .41
        for j in range(count):
            a = first+tau*j/count+own.uniform(-.21,.21)
            d = X*cos(a)+Y*sin(a)
            edge = d.cross(Z)
            size = own.uniform(.80,1.12)
            tilt = own.uniform(-.34,.34)
            for k in range(5):
                t = k/4
                # 솟았다가 바깥으로 휘어 끝이 처진다.
                center = d*size*length*(.05+.95*t**1.12)+Z*size*(rise*sin(t*2.3)/.92-droop*.62*t**3)
                center.z = max(center.z,.03+.02*j/count)
                roll = tilt*t
                half = (edge*cos(roll)+Z*sin(roll))*(.5*size*width)
                l,r = center-half,center+half
                if k:
                    quad(leaf,left,right,r,l,(0,(k-1)/4,1,t))
                left,right = l,r
    for _ in range(20):
        # 예전 다발이 쓰던 만큼 넘겨 뒤에 만드는 모델의 모양을 지킨다.
        rng.random()


def ginseng():
    """인삼. 줄기 끝에서 잎 다섯 갈래가 우산처럼 퍼지고, 그 한가운데로 솟은 꽃대에 붉은 열매가 뭉쳐 달린다."""
    for j in range(4):
        a=tau*j/4+rng.uniform(-.3,.3)
        d=X*cos(a)+Y*sin(a)
        root=d*.05
        tip=d*rng.uniform(.22,.32)+Z*rng.uniform(.40,.70)
        bar('cedar',root,tip,.018,.012,5)
        turn=rng.random()*tau
        for k in range(5):
            b=turn+tau*k/5
            out=X*cos(b)+Y*sin(b)
            edge=out.cross(Z)
            length=rng.uniform(.25,.32)
            for n in range(3):
                t=n/2
                center=tip+out*length*(.03+.97*t)+Z*(.10*sin(t*2.2)-.21*t*t)
                half=edge*.5*length*.86
                l,r=center-half,center+half
                if n:
                    quad('beech',left,right,r,l,(0,(n-1)/2,1,t))
                left,right=l,r
        head=tip+Z*rng.uniform(.17,.24)
        bar('cedar',tip,head,.010,.008,4)
        first=len(patches)
        for k in range(9):
            # 황금각으로 고르게 놓은 공 모양의 열매송이
            h=1-2*(k+.5)/9
            w=(1-h*h)**.5
            p=head+Vector((cos(k*2.39996)*w,sin(k*2.39996)*w,h))*.056
            jewel(*p,.031,'wine',6)
        for k in range(first,len(patches)):
            mat,points,(l,_,r,_)=patches[k]
            patches[k]=mat,points,(.23+.19*l,.28,.23+.19*r,.57)


def mugwort():
    """쑥. 한 뿌리에서 곧게 선 줄기마다 갈라진 잎이 층층이 어긋나게 달리고, 위로 갈수록 잎이 작아진다."""
    own = Random('mugwort')
    for j in range(8):
        a = j*2.399963
        d = X*cos(a)+Y*sin(a)
        lean = .05+.27*(j/7)**.6
        height = own.uniform(.86,1.04)-.30*(j/7)
        foot = d*lean*.30
        head = d*lean+Z*height
        bar('cedar',foot,head,.013,.006,4)
        for k in range(7):
            t = min(.16+.80*k/5,.93)
            b = a+k*2.4+own.uniform(-.25,.25)
            out = X*cos(b)+Y*sin(b)
            size = (.36-.20*t)*own.uniform(.9,1.1)
            p = foot.lerp(head,t)
            # 잎은 줄기에서 비스듬히 올라갔다가 끝이 처진다. 맨 위의 두 장은 엇갈려 곧게 서서 줄기 끝을 감싼다.
            rise = .35 if k<5 else 1.5
            edge = out.cross(Z)*size*.46
            for n in range(3):
                s = n/2
                center = p+out*size*s+Z*size*(rise*s-.42*s*s)
                l,r = center-edge,center+edge
                if n:
                    quad('oakleaf',left,right,r,l,(0,(n-1)/2,1,s))
                left,right = l,r
    for _ in range(36):
        # 예전 다발이 쓰던 만큼 넘겨 뒤에 만드는 모델의 모양을 지킨다.
        rng.random()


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
            if style in SHAPES:
                broadleaf(style,j)
            elif style=='dead':
                snag(j)
            else:
                tree(style,j)
                conifer_dress(0)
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
        elif key in ROSETTES:
            rosette(key,leaf)
        else:
            tuft(key,leaf)
    start('flower_planter')
    lathe(0,0,[(0,.34,''),(.088,.36,'basalt'),(.135,.265,'limestone'),(.38,.41,'marble'),
               (.444,.433,'frieze'),(.467,.41,'bronze'),(.457,.344,'limestone'),(.44,0,'walnut')],12)
    for i in range(12):
        a=i*tau/12
        d=X*cos(a)+Y*sin(a)
        spray(('poppy','fern','lavender','daisy')[i%4],d*.085+Z*.423,
              d*(.256 if i%2==0 else .421)+Z*rng.uniform(.72,1.04),.39,a*.24)
    start('foliage/stump')
    limb('walnut',[(0,0,-.05),(.01,0,.24),(.05,.01,.60)],[.52,.37,.335],10,2,.16)
    # 비스듬히 잘린 단면과 뜯겨 남은 가장자리.
    face=[Vector((.05+.338*cos(tau*k/10),.01+.338*sin(tau*k/10),.60+.05*cos(tau*k/10+.7))) for k in range(10)]
    for k in range(10):
        quad('endgrain',face[k-1],face[k],(.05,.01,.61),(.05,.01,.61))
        if k in (2,3,7):quad('walnut',face[k-1],face[k],face[k]*1.02+Z*.10,face[k-1]*1.02+Z*.05)
    for j in range(5):
        d=Vector((cos(tau*j/5+.2),sin(tau*j/5+.2),0))
        limb('walnut',[d*.26+Z*.30,d*.48+Z*.10,d*rng.uniform(.68,.86)-Z*.05],[.12,.085,.012],6,2)
    start('foliage/log')
    ends=[Vector((-1.17,0,.24)),Vector((-.42,.05,.21)),Vector((.42,-.02,.20)),Vector((1.13,.10,.18))]
    limb('walnut',ends,[.255,.232,.214,.188],10,2)
    for p,q,r in ((ends[0],ends[1],.255),(ends[3],ends[2],.188)):
        axis=(p-q).normalized()
        side=axis.orthogonal().normalized()
        other=axis.cross(side)
        ring=[p+(side*cos(tau*k/10)+other*sin(tau*k/10))*r for k in range(10)]
        for k in range(10):quad('endgrain',ring[k-1],ring[k],p+axis*.012,p+axis*.012)
    # 부러진 가지와 껍질에 앉은 이끼 돌기.
    limb('walnut',[(-.30,-.10,.26),(-.42,-.30,.42),(-.46,-.44,.60)],[.095,.066,.022],6,2)
    limb('walnut',[(.48,.08,.24),(.62,.26,.34),(.80,.37,.36)],[.07,.045,.014],5,2)
    crag(-.62,.02,.36,.24,.17,.10,'moss',7)
    crag(.18,.0,.33,.30,.15,.085,'moss',7)
    start('foliage/pebble')
    for x,y,r,k in ((-.17,.03,.085,'shale'),(0,-.03,.13,'gneiss'),(.21,.05,.185,'granite'),(.07,.16,.06,'gneiss')):
        crag(x,y,-.02,r,r*rng.uniform(.74,.92),r*1.12,k,7)
    start('foliage/twig')
    for j in range(3):
        bar('cedar',(0,0,0),(.28*cos(j*2),.18*sin(j*2),.71),.037,.013,4)
        spray('thorns',(0,0,.31),(.44*cos(j*2),.29*sin(j*2),.93),.53,j,False)
    for name in ['pine','oak','copper','iron','mugwort','ginseng']:
        start('entities/gather_'+name)
        if name=='oak':broadleaf(name,0)
        elif name=='pine':
            tree(name,1)
            conifer_dress(0)
        elif name in ('copper','iron'):
            lode('rust' if name=='copper' else 'ore')
        elif name=='ginseng':ginseng()
        else:mugwort()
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
