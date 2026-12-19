"""성문 동쪽 탑과 기존 방벽 사이를 돌로 쌓는다. 두 충돌 상자 밖에는 돌을 놓지 않는다."""
from math import cos, sin, tau
from random import Random

from mathutils import Vector
import numpy as np


def join_rampart(mesh, budget):
    # 맵의 가로 좌표가 블렌더의 -Y다. 동쪽 방벽은 탑보다 1.5 m 남쪽에 있다.
    rng = Random(7531)
    rand = rng.uniform
    points = [v.co.copy() for v in mesh.vertices]
    triangles = [f.vertices[:] for f in mesh.polygons]
    mapping = [loop.uv[:] for loop in mesh.uv_layers.active.data]
    split = [n.vector[:] for n in mesh.corner_normals]
    old = len(points)
    corner = len(split)
    assert max(u for u,v in mapping) < 1.5

    def piece(x0, x1, bottom, top, radius, snow=False, offset=0.):
        # 반듯한 돌의 모서리를 잘라 내고 면마다 채석흔이 남는 폭을 다르게 한다.
        lip = min((top-bottom)*.21,rand(.034,.056))
        chamfer = min(rand(.074,.145),radius*.38)
        tone = (4. if snow else 2.) + rand(.351,.671)
        start = len(points)
        pitch = (rand(-.066,.061) if snow else rand(-.026,.023))
        taper = rand(-.098,.098)
        def face(a,b,c):
            vs = [points[i] for i in (a,b,c)]
            normal = (vs[1]-vs[0]).cross(vs[2]-vs[0]).normalized()
            assert normal.length > .999
            # 면의 주축에서 평면 투영한다. UV 첫 칸은 원본, 2번은 돌, 4번은 쌓인 눈이다.
            main = max(range(3),key=lambda j:abs(normal[j]))
            for p in vs:
                mapping.append((tone+.044*p[(main+1)%3],.5+.058*p[(main+2)%3]))
                split.append(normal[:])
            triangles.append((a,b,c))

        profile = [(bottom, lip), (bottom+lip, 0.), (top-lip, 0.), (top, lip)]
        if snow:
            profile = [(bottom,.028), (bottom+.056,0.), (top-.043,.066), (top,.163)]
        for j,(z,s) in enumerate(profile):
            l,r = x0+s,x1-s
            w = radius-s
            for x,side in [(l+chamfer,-w),(r-chamfer,-w),(r,-w+chamfer),(r,w-chamfer),
                           (r-chamfer,w),(l+chamfer,w),(l,w-chamfer),(l,-w+chamfer)]:
                shift = rand(-.026,.026)+offset+taper*(x-(l+r)*.5)
                depth = -.59-.335*(x-3.55)+side+shift
                height = z+pitch*(x-(l+r)*.5)+(rand(-.021,.023) if snow else rand(-.012,.012))
                points.append(Vector((depth,-x,max(0.,height))))
            if j:
                for k in range(8):
                    m = start+(j-1)*8
                    a,b = m+k,m+(k+1)%8
                    face(a,b,b+8)
                    face(a,b+8,a+8)
        for i in range(1,7):
            face(start,start+i+1,start+i)
            face(start+24,start+24+i,start+25+i)

    # 심재를 좁게 두어 줄눈 안으로 반대편 하늘이 비치지 않게 한다.
    piece(3.41,6.56,.002,5.36,.338)
    tiers = [0.,.48,.91,1.49,1.94,2.51,3.,3.48,4.04,4.49,5.01,5.44,5.69]
    for i,(z,top) in enumerate(zip(tiers,tiers[1:])):
        width = .494 + (.137 if i==0 else .086 if i in (1,10,11) else .0)
        left = 3.33+max(.0,1.02-.175*z)
        right = 6.54
        n = 3 if i%2==0 or i==11 else 4
        cuts = [left]+[left+(right-left)*(j+rand(-.21,.21))/n for j in range(1,n)]+[right]
        for l,r in zip(cuts,cuts[1:]):
            piece(l-.002,r+.002,z-.003,top+.003,width+rand(-.049,.046))
    # 위쪽 두 돌 사이로 성가퀴의 선이 이어진다. 눈은 가장자리 아래를 조금 덮는다.
    for l,r in [(3.52,4.4),(5.38,6.46)]:
        piece(l,r,5.66,6.16,.526)
        piece(l-.036,r+.036,6.071,6.283,.568,True)
    piece(4.31,5.49,5.61,5.79,.61,True)

    # 볕이 잘 닿지 않는 벽돌 턱에 남은 눈과 처마 아래 매달린 고드름.
    for l,r,z,side in [(4.16,5.01,.82,-1), (5.43,6.25,1.87,-1), (4.46,5.18,3.41,-1),
                       (5.13,5.95,5.32,-1), (4.51,5.26,.84,1), (5.01,5.89,3.94,1)]:
        piece(l,r,z,z+rand(.159,.214),.283,True,side*rand(.257,.334))

    def icicle(x, side, span):
        y0 = -.59-.335*(x-3.55)+side*.545
        size = rand(.043,.09)
        offset = side*rand(.035,.116)
        start = len(points)
        count = 6
        for z,scale,shift in [(5.578,1.,0.),(5.349-offset,.66,offset*.54)]:
            for j in range(count):
                a = j*tau/count
                points.append(Vector((y0+size*scale*cos(a)+shift,-x+size*scale*sin(a),z)))
        points.append(Vector((y0+offset,-x+offset*.62,5.29-span)))
        for j in range(count):
            k = (j+1)%count
            for a,b,c in ((j,j+count,k),(k,j+count,k+count),(j+count,2*count,k+count)):
                triangles.append((start+a,start+b,start+c))
                for n in (a,b,c):
                    rad = (j+.5 if n==2*count else n%count)*tau/count
                    split.append(Vector((cos(rad),sin(rad),-.148)).normalized()[:])
                    mapping.append((6.15+.63*((j+.5 if n==2*count else j if n%count==j else j+1)/count),
                                    (1.,.66,.03)[n//count]))
    for x in (4.06,4.296,4.41,4.59,4.84,5.38,5.53,5.74,5.89,6.05):
        icicle(x,-1.,rand(.087,.527))
    for x in (4.67,4.84,5.37,5.6,5.74):
        icicle(x,1.,rand(.13,.39))

    # 충돌 상자 경계는 맵 x=6 m다. 옆 방벽과 겹치는 부분은 그 방벽 안에 있어야 한다.
    for x,y,z in points[old:]:
        assert -6.75 <= y <= 0. and -2.5 <= x <= (2.5 if y>=-6. else -.5) and 0. <= z < 6.4
    assert len(triangles) <= budget
    mesh.clear_geometry()
    mesh.from_pydata(points, [], triangles, shade_flat=False)
    mesh.update()
    if not mesh.uv_layers.active:
        mesh.uv_layers.new(name="UVMap")
    mesh.uv_layers.active.data.foreach_set("uv", np.asarray(mapping, np.float32).ravel())
    # 돌의 평면은 남기고 깎인 모서리와 눈이 얼어붙은 부분의 광택만 부드럽게 이어 준다.
    for i in range(corner, len(split)):
        u = mapping[i][0]
        if u < 5.5:
            shared = mesh.vertices[mesh.loops[i].vertex_index].normal
            split[i] = Vector(split[i]).lerp(shared, .74 if u>3.5 else .41).normalized()[:]
    mesh.normals_split_custom_set(split)
    mesh.update()
    assert not mesh.validate() and len(mesh.loops)==len(mapping)
    print("Gate masonry",len(points)-old,len(triangles),flush=True)

