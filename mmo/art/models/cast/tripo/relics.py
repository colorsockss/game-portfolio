"""근접 몬스터의 장비 실루엣과 손 바인딩."""
import math
from mathutils import Vector as V, Matrix
import numpy as np
import gear
from giants import rotate, smooth

# 기존 골격의 오른손 또는 오른쪽 아래팔. 해골은 팩에서 팔에도 다리 이름을 사용한다.
RIG = {
    'Troll': ('Burl','Hand_R',(-.303,-.087,.244), .115, -.18),
    'StoneGiant': ('Geode','Hand_R',(-.415,-.158,.291), -math.pi/2, 0.),
    'Goblin': ('Briar', 'Fist.R', (-.212,-.01,.353), .99, -.37),
    'Orc': ('Ember', 'LowerArm.R', (-.283,-.069,.441), .68, -.095),
    'Skeleton': ('Vigil', 'L.DownLeg.001_end', (-.171,-.021,.398), .52, -.14),
}
COLORS = {
    'Troll': [(70,50,38),(181,107,52),(255,153,49),(89,50,31),(228,195,133),(96,95,90)],
    'StoneGiant': [(65,83,89),(129,147,143),(24,215,213),(102,121,81),(188,227,221),(56,65,76)],
    'Goblin': [(110,136,126),(188,119,55),(138,240,69),(85,43,33),(221,232,191),(72,65,45)],
    'Orc': [(80,81,89),(188,116,55),(255,78,24),(99,43,27),(203,183,147),(48,43,46)],
    'Skeleton': [(115,140,157),(166,137,81),(94,225,255),(56,40,42),(217,232,233),(66,79,87)],
}


def grasp(role,coords,weights,height):
    # 손가락 끝을 말고 엄지와 손등의 체적을 보존한다. 소매와 손목 바깥의 정점은 움직이지 않는다.
    _,bone,center,tilt,yaw = RIG[role]
    reach = {'Goblin':.089, 'Orc':.072, 'Skeleton':.064, 'Troll':.131}[role]
    rad = {'Goblin':.028, 'Orc':.026, 'Skeleton':.018, 'Troll':.054}[role]
    normals = np.tile(np.eye(3),(len(coords),1,1))
    turn = rotate(tilt,0,yaw)
    for i,(p,row) in enumerate(zip(coords,weights)):
        if row.get(bone,0)<.55:
            continue
        x,y,z = p/height-center
        mix = smooth((reach*.96-z)/(reach*.94))
        if not mix:
            continue
        thumb = smooth(x/.029)*smooth(-y/.029)
        arc = min(2.95,max(0.,(.005-z)/reach*3.15))*(1-thumb)
        radius = max(.012,rad-(x+.012)*.53)
        finger = V((-radius*math.cos(arc),y,max(0.,z-.005)-radius*math.sin(arc)))
        finger = finger.lerp(V((x-.004,y+.012,z+.013)),thumb)
        p[:] = (1-mix)*p+mix*height*(np.array(center)+np.array(turn@finger))
        normals[i] = np.array(Matrix.Identity(4).lerp(turn@rotate(y=-arc),mix).to_3x3())
    return normals


def burl(strip):
    # 울퉁불퉁한 나이테와 비대칭 뿌리, 가죽과 구리 띠, 옹이 속 호박색 결정.
    strip([(-.165,0,.035,.035),(-.135,0,.042,.042),(-.09,0,.031,.031),
           (.093,0,.033,.033),(.165,.006,.049,.046),(.218,.015,.058,.061)],6,3)
    strip([(.155,.006,.043,.042),(.217,.011,.072,.069),(.293,.014,.09,.096),
           (.368,.034,.102,.101),(.404,.03,.11,.114),(.467,.028,.095,.106),
           (.504,.033,.082,.082),(.528,.028,.04,.042)],7,3)
    for z,y,r,w,col in [(-.127,0,.048,.014,1),(.125,0,.046,.019,5),
                       (.217,.011,.079,.018,1),(.367,.03,.115,.023,5),(.459,.031,.114,.016,1)]:
        strip([(z-w,y,.9*r,.9*r),(z-.55*w,y,r,r),(z+.55*w,y,r,r),(z+w,y,.9*r,.9*r)],6,col)
    for i in range(3):
        angle=math.tau*i/3
        strip([(.265,-.061,.016,.023),(.353,-.089,.027,.029),(.445,-.092,.021,.031),
               (.507+.022*math.sin(angle),-.065,.007,.009)],5,0,offset=(0,.022,0),
              rotation=rotate(z=angle))
    for s in (-1,1):
        strip([(-.023,0,.036,.036),(.004,0,.052,.052),(.028,0,.026,.024)],5,2,
              offset=(s*.109,.032,.367),rotation=rotate(y=s*math.pi/2))
    strip([(.495,.036,.05,.045),(.533,.041,.046,.044),(.558,.02,.012,.014)],6,4)


def geode(strip):
    # 자연석 주먹 위의 흑요석 판, 청록색 결정과 돌출된 능선. 왼손은 대칭을 사용한다.
    strip([(-.098,-.034,.089,.107),(-.047,-.024,.148,.155),(.029,.004,.157,.166),
           (.079,.023,.14,.153)],8,0,angle=math.pi/8)
    strip([(.044,.014,.148,.168),(.071,.022,.164,.184),(.096,.036,.145,.164)],6,1,angle=math.pi/8)
    strip([(-.078,-.019,.103,.115),(-.052,-.022,.152,.161),(-.037,-.013,.146,.157)],6,5,angle=math.pi/8)
    for i in (-1,0,1):
        strip([(-.092,.031,.023,.032),(-.069,.086,.041,.052),(-.018,.135,.051,.059),
               (.035,.149,.029,.036)],5,1,offset=(i*.083,-.033*abs(i),0))
    for k,x,w in [(5,-.142,.101),(2,-.164,.079)]:
        strip([(-.029,0,w*.78,w*.74),(0,0,w,w),(.033,0,w*.57,w*.53)],
              5,k,offset=(x,-.006,.005),rotation=rotate(y=-math.pi/2))
    strip([(-.064,.015,.032,.038),(.018,.026,.043,.042),(.127,.063,.007,.008)],
          5,2,offset=(-.12,.045,.017))


def design(role,strip):
    if role=="Troll":
        return burl(strip)
    if role=="StoneGiant":
        return geode(strip)
    # 짙은 가죽 띠, 황동 테두리와 캐릭터마다 다른 보석을 한 장의 재질에 배치한다.
    orc = role=='Orc'
    goblin = role=='Goblin'
    r = .017 if orc else .014 if goblin else .011
    bottom = -.117 if orc else -.084
    top = .24 if orc else .077
    def band(z,w,rad,tint,sides=6):
        strip([(z-w,0,rad*.85,rad*.85),(z-w*.6,0,rad,rad),
               (z+w*.6,0,rad,rad),(z+w,0,rad*.85,rad*.85)],sides,tint)
    strip([(bottom,0,r,r),(top,0,r,r)],8,3)
    band(bottom,.014,r*1.54,1)
    band(.064,.011,r*1.4,1)
    strip([(bottom-.042,0,.005,.005),(bottom-.023,0,r*1.6,r*1.6),(bottom-.008,0,r,r)],6,2)
    if orc:
        # 넓은 팔각 머리, 양각 띠와 양쪽 잿불 문양.
        band(.178,.04,.025,5)
        band(.146,.008,.03,1)
        strip([(.185,0,.032,.032),(.215,0,.057,.059),(.32,0,.048,.052),(.344,0,.016,.016)],6,1)
        def panel(rows,tint):
            strip([(z,0,a,b) for z,a,b in rows],8,tint,offset=(0,0,.266),
                  rotation=rotate(-math.pi/2),angle=math.pi/8)
        panel([(-.126,.052,.052),(-.109,.072,.071),(-.089,.072,.071),(-.066,.059,.057),
               (.066,.059,.057),(.089,.072,.071),(.109,.072,.071),(.126,.052,.052)],0)
        for s in (-1,1):
            panel([(s*.062,.068,.066),(s*.076,.074,.072)],1)
            panel([(s*.098,.073,.072),(s*.107,.073,.072)],4)
            for tint,a,w in [(1,.061,.058),(2,.071,.037)]:
                strip([(-.012,0,w*.7,w*.7),(0,0,w,w),(.012,0,w*.61,w*.61)],4,tint,
                      offset=(s*a,0,.266),rotation=rotate(y=s*math.pi/2))
    else:
        # 곡도는 꺾인 등과 녹색 장식, 장검은 긴 능선과 푸른 장식으로 구분한다.
        if goblin:
            blade = [(.066,0,.011,.022),(.096,.006,.012,.031),(.138,.019,.011,.033),
                     (.161,.022,.01,.028),(.167,.014,.01,.036),(.204,.022,.01,.041),
                     (.235,.037,.009,.043),(.266,.055,.007,.036),(.295,.084,.004,.021),
                     (.316,.116,.001,.002)]
        else:
            blade = [(.071,0,.009,.024),(.111,0,.01,.034),(.142,0,.009,.028),
                     (.18,0,.008,.035),(.207,0,.008,.028),(.422,0,.006,.021),
                     (.489,0,.005,.016),(.558,0,.001,.001)]
        strip(blade,6,0)
        # 손 장식과 중심의 양면 보석.
        for s in (-1,1):
            strip([(0,0,.018,.019),(.045,0,.015,.012),(.079,-.012,.01,.011),
                   (.106,-.034,.002,.003)],6,1,sign=s,offset=(0,0,.078),rotation=rotate(-math.pi/2))
            for tint,x,w in [(1,.014,.037),(2,.023,.024)]:
                strip([(-.009,0,w*.65,w*.68),(0,0,w,w),(.009,0,w*.45,w*.52)],5,tint,
                      offset=(s*x,0,.085),rotation=rotate(y=s*math.pi/2))
            strip([(.113,.005,.003,.014),(.152,.018 if goblin else 0,.003,.006),
                   (.216 if goblin else .36,.028 if goblin else 0,.001,.001)],4,1 if goblin else 5,
                  offset=(s*.009,0,0))
        if not goblin:
            for k in range(3):
                for s in (-1,1):
                    strip([(-.011,0,.001,.001),(0,0,.002,.007),(.011,0,.001,.001)],4,2,
                          offset=(s*.011,0,.169+.032*k))


def carry_basis(role):
    _,_,_,tilt,yaw = RIG[role]
    # 공격 중 곡도의 넓은 면이 옆을 향하고 망치의 양쪽 끝이 회전면에 놓이도록 묶는다.
    roll = math.radians({'Goblin':88, 'Orc':26}.get(role,0))
    return rotate(math.pi/2+tilt,0,yaw)@rotate(z=roll)


def equip(role,arm,height,folder):
    name,bone,center,_,_ = RIG[role]
    carry = carry_basis(role)
    return gear.equip(arm,height,folder,name,(bone,),V(center),carry,
                      lambda strip: design(role,strip),COLORS[role],
                      mirror='Hand_L' if role=='StoneGiant' else None)
