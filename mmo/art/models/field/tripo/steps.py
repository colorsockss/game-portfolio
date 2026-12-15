"""건물의 계단을 검사하고 이전 P2 모델에만 보수 작업을 적용한다."""
import bpy,bmesh,numpy as np
from mathutils import Vector,Matrix
from mathutils.bvhtree import BVHTree

# 아래쪽 띠만 복구 면에 할당한다. 윗부분은 기존 UV의 좌우·상하 배치를 유지한다.
rows=248
def surfaces(role,base,orm,normal):
    rng=np.random.default_rng(52)
    v,u=np.mgrid[:rows,:512]
    def noise(period):
        grid=rng.standard_normal((rows//period+2,512//period+2))
        y,x=v//period,u//period
        a,b=(v%period)/period,(u%period)/period
        a,b=a*a*(3-2*a),b*b*(3-2*b)
        return (1-a)*((1-b)*grid[y,x]+b*grid[y,x+1])+a*((1-b)*grid[y+1,x]+b*grid[y+1,x+1])
    palette={
        'hall':[(.54,.46,.35),(.56,.484,.365),(.358,.414,.46),(.24,.15,.105)],
        'cottage':[(.79,.676,.506),(.45,.4,.33),(.594,.30,.183),(.26,.148,.084)],
        'manor':[(.66,.56,.37),(.37,.31,.244),(.41,.163,.10),(.21,.123,.08)],
    }
    colors=palette.get(role,palette['hall'])
    for i,tint in enumerate(colors):
        coarse= noise(39)
        grain=noise(3)
        fine=noise(1)
        field=.05*coarse+.035*noise(12)+.03*grain+.027*fine
        relief=field*2
        if i in (1,2):
            pitch=27 if i==1 else 230/14
            span=63 if i==1 else 27
            y=v-8+.8*noise(10)
            ix=np.floor(y/pitch)
            x=u+ix*span*.48+noise(8)
            r=y%pitch
            q=x%span
            seam=np.clip(1.-np.minimum.reduce([r,pitch-r,q,span-q])/1.6,0,1)
            stone=rng.normal(size=(64,96))[ix.astype(int),(x//span).astype(int)]
            field+=stone*.063-seam*.27
            relief=relief+stone*.11-seam*.68
            if i==2:field+=.06-.24*(r/pitch)**5+.045*np.sin(q/span*3.14159)
        if i==3:field+=.04*np.sin(.72*u+coarse)
        block=np.s_[:rows,512*i:512*(i+1)]
        base[block]=np.clip((1.+field[...,None])*tint,.008,.95)
        orm[block]=(.93,.8,.01)
        dy,dx=np.gradient(relief)
        n=np.stack((-dx,-dy,np.ones_like(dx)),axis=-1)
        normal[block]=.5+.5*n/np.linalg.norm(n,axis=2,keepdims=True)

def mend(game,role):
    m=game.data
    bm=bmesh.new()
    bm.from_mesh(m)
    uv=bm.loops.layers.uv.active
    def panel(coords,kind,rect=(0,0,1,1)):
        # 복구 면이 원래 외피를 덮지 않게 벽 두께만큼 안쪽에 둔다.
        verts=[bm.verts.new(p) for p in coords]
        face=bm.faces.new(verts)
        face.smooth=False
        a,b,c,d=rect
        for loop,(u,v) in zip(face.loops,[(a,b),(c,b),(c,d),(a,d)]):
            loop[uv].uv=((512*kind+10+492*u)/2048,(9+v*(rows-18))/2048)
        bmesh.ops.triangulate(bm,faces=[face])
    def wall(l,r,f,b,z,t,kind):
        panel([(l,f,z),(r,f,z),(r,f,t),(l,f,t)],kind)
        panel([(r,b,z),(l,b,z),(l,b,t),(r,b,t)],kind)
        panel([(l,b,z),(l,f,z),(l,f,t),(l,b,t)],kind)
        panel([(r,f,z),(r,b,z),(r,b,t),(r,f,t)],kind)
        panel([(l,f,t),(r,f,t),(r,b,t),(l,b,t)],kind)
        panel([(l,b,z),(r,b,z),(r,f,z),(l,f,z)],kind)
    def roof(l,r,f,b,z,ridge,peak,along_x):
        if along_x:
            panel([(l,f,z),(r,f,z),(r,ridge,peak),(l,ridge,peak)],2)
            panel([(r,b,z),(l,b,z),(l,ridge,peak),(r,ridge,peak)],2)
        else:
            panel([(l,b,z),(l,f,z),(ridge,f,peak),(ridge,b,peak)],2)
            panel([(r,f,z),(r,b,z),(ridge,b,peak),(ridge,f,peak)],2)
    def reflect(face,axis,midpoint):
        # 같은 건물 반대쪽에 온전히 남은 기와와 창의 UV를 함께 복사한다.
        loops=list(reversed(face.loops))
        points=[]
        for loop in loops:
            x,y,z=loop.vert.co
            if axis=='Y':
                y=midpoint*2-y
                z=.537+.852*(y-.20)-.013*x
            else:
                x=midpoint*2-x
                y-=.058
                z-=.009
            points.append(bm.verts.new((x,y,z)))
        f=bm.faces.new(points)
        for a,b in zip(f.loops,loops):a[uv].uv=b[uv].uv
    if role=='hall':
        bm.normal_update()
        for face in list(bm.faces):
            x,y,z=face.calc_center_median()
            nx,ny,nz=face.normal
            if .58<y<.995 and abs(x)<.461 and abs(nx)<.24 and ny>.45 and nz>.49 and abs(z-(1.35-.825*y))<.025:
                reflect(face,'Y',.597)
            if all(-.227<v.co.x<-.156 and .242<v.co.y<.27 and .581<v.co.z<.666 for v in face.verts):
                reflect(face,'X',.010)
        # 하단 석조 띠가 끊긴 부분을 석재로 잇는다.
        wall(-.39,-.228,.265,.288,.074,.158,1)
        wall(-.029,.394,.264,.288,.074,.158,1)
        wall(.161,.261,.185,.302,.529,.568,0)
        wall(.171,.25,.211,.27,.561,.65,3)
        wall(-.211,-.05,.257,.303,.05,.069,1)
        wall(-.089,-.077,.151,.29,.423,.436,3)
        wall(-.405,.405,.280,.87,.006,.346,1)
        wall(-.403,.402,.275,.87,.341,.545,0)
        roof(-.461,.457,.236,.968,.544,.578,.839,True)
        # 계단에 연결된 상단 돌참의 뒤쪽 경계만 문 아래까지 연장한다.
        for v in bm.verts:
            x,y,z=v.co
            if -.245<x<-.02 and .257<y<.267 and .064<z<.074:v.co.z=.060
            if -.248<x<-.024 and .182<y<.236 and z<.072:
                if z>.057:v.co.z=.069
                v.co.y+=.071*min(1.,(y-.182)/.017)
    if role=='cottage':
        wall(-.382,.38,.251,.942,.081,.509,0)
        wall(-.368,.366,.261,.927,.005,.101,1)
        # 원본 처마와 용마루에 맞춰 양쪽 지붕의 끊긴 기와 열을 잇는다.
        for side in (-1,1):
            f,b=(.183,.985) if side==1 else (.985,.183)
            for i in range(14):
                t=i/14
                x=.009+side*(.482-.458*t)
                u=.009+side*(.482-.458*(i+1)/14)
                z=.551+.368*t
                h=.551+.368*(i+1)/14-.006
                rect=(0,i/14,1,(i+1)/14)
                panel([(x,f,z),(x,b,z),(u,b,h),(u,f,h)],2,rect)
                panel([(x,f,z-.009),(x,b,z-.009),(x,b,z),(x,f,z)],2,(0,.113,1,.124))
                for y,r in [(f,1),(b,-1)]:
                    edge=[(x,y,z-.023),(x,y,z),(u,y,h),(u,y,h-.023)]
                    panel(edge if r==1 else edge[::-1],2,(.16,.13,.24,.16))
        for v in bm.verts:
            x,y,z=v.co
            if y<.036 and z<.008:v.co.z=max(0.,z-.0057)

    if role=='manor':
        wall(-.429,.429,.254,.889,0,.091,1)
    if role=='lodge':
        wall(-.405,.415,.236,.92,0,.039,1)
        # 단 사이의 벌어진 모서리와 지면에서 떠 있는 기단 밑변을 맞춘다.
        for v in bm.verts:
            x,y,z=v.co
            if .03<x<.262 and y<.202 and z<.012:v.co.z=0.
            if .085<x<.203 and .094<y<.096 and .0285<z<.03:v.co.y=.102
    if role=='belfry':
        for v in bm.verts:
            x,y,z=v.co
            # 원본 네 단의 모서리를 따라 기울어진 디딤면을 정리한다.
            if abs(x)<.111 and y<.31 and z<.027:
                if y<.08:
                    if y>.051 and z>.0006:v.co.z=.0055
                    else:v.co.z=0.
                elif y<.135 and z>.002:
                    v.co.z=.0055 if z<.0079 else .0115
                elif y<.18 and z>.002:
                    v.co.z=.0115 if z<.0135 else .0175
                elif y<.24 and z>.002:
                    v.co.z=.0175 if z<.0202 else .0235
                elif y>.28:
                    if z>.018:v.co.z=.0235
                    if z>.018 or z<.001:v.co.y=.382
        wall(-.24,.24,.286,.82,0,.022,1)
        wall(-.17,.17,.38,.82,.021,.109,1)
    # GLB 양자화에서 한 선으로 퇴화한 삼각형을 제거한다.
    flat=[p for p in bm.faces if p.calc_area()<5e-8]
    if flat:bmesh.ops.delete(bm,geom=flat,context='FACES')
    bm.normal_update()
    bm.to_mesh(m)
    bm.free()
    m.update()
    repair_uv(m)

def repair_uv(m):
    # 양자화나 UV 전개로 넓이가 사라진 면만 한 텍셀 안에서 펼친다.
    data=m.uv_layers.active.data
    for p in m.polygons:
        i,j,k=(data[n].uv for n in p.loop_indices)
        if abs((j-i).cross(k-i))<2.e-11:
            if (j-i).length>(k-i).length:
                j,k=k,j
            if (k-i).length<.25/2048:
                k.x+=.4/2048
            j[:]=j+Vector((i.y-k.y,k.x-i.x)).normalized()*(.4/2048)

def source_treads(high,building,width,depth,height):
    # 종탑 두 단의 단차는 큰 편이라 같은 위치의 원본 높이를 미터 단위로 보관한다.
    center,start,stop,limit=building['entrance']
    result={}
    for x in (center-.04,center,center+.04):
        values=[]
        for y in np.linspace(start,stop,81):
            hit,p,_,_=high.ray_cast((x*width,(y-.5)*depth,limit*height),(0,0,-1))
            assert hit and p.z>0,(building['mesh'],x,y)
            values.append(p.z*building['size'][2]/height)
        result[x]=np.array(values)
    return result

def verify(mesh,building,reference=None):
    w,d,h=building['size']
    tree=BVHTree.FromPolygons([v.co[:] for v in mesh.vertices],[p.vertices[:] for p in mesh.polygons])
    # 각 계단의 좌·중·우에서 첫 단부터 문 앞까지 표면의 단절과 높이 차를 검사한다.
    legacy={
        'SM_TownCottage':(.01,.041,.211,.108),
        'SM_TownLodge':(.138,.031,.17,.08),
        'SM_TownManor':(0.,.022,.244,.094),
        'SM_TownHall':(-.14,.025,.258,.089),
        'SM_TownBelfry':(0.,.064,.359,.037),
    }
    # HD 원본마다 다른 문 중심, 첫 단, 문턱, 검사 시작 높이는 건물 규격에서 읽는다.
    center,start,stop,limit=building['entrance'] if building.get('hdSource') else legacy[building['mesh']]
    for x in (center-.04,center,center+.04):
        tread=[]
        for y in np.linspace(start,stop,81):
            point=tree.ray_cast(((y-.5)*d,-x*w,limit*h),(0,0,-1))[0]
            assert point and point.z>0,(building['mesh'],x,y)
            tread.append(point.z)
        print('Entry',x,round(tread[0],3),round(tread[-1],3),min(np.diff(tread)),max(np.diff(tread)))
        delta=np.diff(tread)
        assert delta.min()>-.037
        if reference is None:
            assert delta.max()<.192
        else:
            # 높이가 큰 단 하나만 허용하고, 원본과 다른 단이나 누락된 디딤면은 거부한다.
            error=np.abs(np.array(tread)-reference[x])
            print('Tread deviation',x,error.max(),error.mean())
            original_delta=np.diff(reference[x])
            assert np.array_equal(delta>.192,original_delta>.192)
            assert np.max(np.abs(delta-original_delta))<.03
            assert error.max()<.02 and error.mean()<.005
