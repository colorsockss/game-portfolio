"""꽃비의 수도원 벚나무. 트리포의 뿌리와 몸통에 이어 가지를 갈라 꽃자루를 붙인다."""
from math import cos, sin, pi, tau
from random import Random

import bmesh
from mathutils import Vector


def crown(mesh, limit):
    # 뿌리에서 첫 꽃이 나오기 전까지의 줄기만 남긴다. 윗면 둘레를 따라 주지의 밑동을 잇는다.
    cut = 2.13
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.bisect_plane(bm, geom=[*bm.verts,*bm.edges,*bm.faces], dist=.00001,
                            plane_co=(0,0,cut), plane_no=(0,0,1), clear_outer=True)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(mesh)
    bm.free()
    points = [v.co.copy() for v in mesh.vertices]
    faces = [f.vertices[:] for f in mesh.polygons]
    uv = [(.75*t.uv.x,t.uv.y) for t in mesh.uv_layers.active.data]
    rand = Random(1771)
    roll = rand.uniform
    up = Vector((0,0,1))

    def edge(point):
        points.append(point)
        return len(points)-1

    def tex(tile,u,v):
        return .75+.25*(.012+.976*u), 1.-.25*(tile+.012+.976*(1.-v))

    def strip(vertices,tile,coords):
        for j in range(1,len(vertices)-1):
            for i in (0,j,j+1):
                uv.append(tex(tile,*coords[i]))
            faces.append((vertices[0],vertices[j],vertices[j+1]))

    def join(low,high,a,b):
        n=len(low)
        for j in range(n):
            k=(j+1)%n
            strip((low[j],low[k],high[k],high[j]),0,((j/n,a),((j+1)/n,a),((j+1)/n,b),(j/n,b)))

    def cap(ring,tip):
        v=edge(tip)
        for j,i in enumerate(ring):
            strip((i,ring[(j+1)%len(ring)],v),0,((.28,.1),(.32,.1),(.3,.17)))

    foot=[i for i,p in enumerate(points) if abs(p.z-cut)<.00002]
    center = sum((points[i] for i in foot),Vector())/len(foot)
    for j,(dx,dy,h,shrink) in enumerate([(-.05,-.09,.18,.94),(-.12,-.19,.47,.78),(-.13,-.21,.76,.46)]):
        axis=center+Vector((dx,dy,h))
        rim={i:edge(axis+(points[i]-center)*shrink) for i in foot}
        if j == 0:
            # 절단면의 경계를 이루는 변을 아래쪽 면과 반대 방향으로 따라간다.
            links = {}
            for tri in faces:
                for a,b in zip(tri,(*tri[1:],tri[0])):
                    if a in rim and b in rim: links[b]=a
            order=[foot[0]]
            for _ in range(1,len(foot)):order.append(links[order[-1]])
            assert len(set(order)) == len(foot) and links[order[-1]]==order[0]
            old=order
        new=[rim[i] for i in order]
        join(old,new,j/3,(j+1)/3)
        old=new
    cap(old,axis+up*.137)

    def radial(a):
        return Vector((cos(a),sin(a),0))

    def stem(path,r,tip,n):
        # 수직으로 선 가지에서 단면 축이 뒤집히지 않도록 앞 고리의 방향을 옮긴다.
        last=None
        length=len(path)-1
        for k,p in enumerate(path):
            d=(path[min(k+1,length)]-path[max(k-1,0)]).normalized()
            u=d.orthogonal().normalized() if not k else (u-d*u.dot(d)).normalized()
            v=d.cross(u)
            f=k/length
            radius=tip+(r-tip)*(1.-f)**1.25
            ring=[edge(p+radius*roll(.94,1.06)*(u*cos(i*tau/n)+v*sin(i*tau/n))) for i in range(n)]
            if last is not None:join(last,ring,(k-1)/length,f)
            last=ring
        cap(last,p+d*tip)

    def fan(p,d,length,tile):
        # 십자판이 반복되지 않게 꽃자루마다 솟는 각과 접히는 정도를 바꾼다.
        normal=(up*roll(.61,1.19)+radial(roll(0,tau))*roll(.45,1.17))
        u=d.cross(normal).normalized()
        n=u.cross(d).normalized()
        r=u*length*roll(.41,.53)
        q=p+d*length
        a=p-r
        b=p+r
        c=q+r+n*(length*.097)
        e=q-r+n*(length*.067)
        m=edge((p+q)*.5+n*length*.127)
        corners=[edge(v) for v in (a,b,c,e)]
        square=[(0,0),(1,0),(1,1),(0,1)]
        for i in range(4):
            j=(i+1)%4
            strip((corners[i],corners[j],m),tile,(square[i],square[j],(.5,.5)))

    def curve(p,q,bend,count,noise):
        result=[p]
        for k in range(1,count):
            f=k/count
            wobble=radial(roll(0,tau))*noise+up*roll(-noise,noise)
            result.append(p.lerp(q,f)+bend*sin(f*pi)+wobble)
        return result+[q]

    # 아래쪽 주지는 옆으로 길게 펼치고 높은 가지에서는 하늘로 짧게 세운다.
    origin = center+Vector((-.112,-.18,.528))
    sprays=0
    for j,(span,z) in enumerate(((2.32,3.56),(2.27,3.61),(2.15,3.49),(2.,3.82),(1.86,4.38),
                                  (1.75,4.52),(1.65,4.47),(1.25,4.87),(1.1,5.07),(.44,5.67))):
        a=j*2.399+.45+roll(-.24,.24)
        outward=radial(a)
        side=radial(a+pi/2.)
        base=origin-up*(.34-.042*j)
        end=outward*span+up*z
        path=curve(base,end,-up*.26+side*roll(-.38,.38),10,.063)
        stem(path,.19 if j<5 else .14,.019,10)
        for k in range(7):
            b=a+(1 if k%2 else -1)*roll(.53,1.29)
            shoulder=path[4+k]
            outer=shoulder+.22*outward+radial(b)*roll(.38,.82)+up*roll(.17,.75)
            arm=curve(shoulder,outer,up*roll(-.17,.13),6,.047)
            stem(arm,.046 if k<4 else .033,.009,6)
            for l in range(8):
                f=1.+l*4.95/7
                tip=arm[int(f)].lerp(arm[int(f)+1],f%1.)
                heading=b+(-1 if l%2 else 1)*roll(.54,1.63)
                point=tip+radial(heading)*roll(.19,.49)+up*roll(-.26,.39)
                twig=curve(tip,point,up*roll(-.061,.089),3,.023)
                stem(twig,.014,.004,4)
                for m in range(6):
                    f=roll(.18,.95)+m//2
                    p=twig[int(f)].lerp(twig[int(f)+1],f%1.)
                    d=radial(heading+(-1 if m%2 else 1)*roll(.31,1.6))+up*roll(-.81,.96)
                    size=roll(.257,.417)
                    shade=rand.choice((1,1,2,3,3))
                    # 짧은 안쪽 가지에는 싹을 남기고 햇빛을 받는 끝에 꽃을 모은다.
                    if (m<3 and k<3) or (k==0 and l<5) or (m<2 and l<4):
                        continue
                    fan(p,d.normalized(),size,shade)
                    sprays+=1
    # 외곽이 통행 경계를 넘지 않게 수관에만 폭 보정을 섞는다.
    radius=max(max(abs(p.x),abs(p.y)) for p in points)
    height=max(p.z for p in points)
    print('Cherry radius, height',radius,height)
    width=min(1.,3.48/radius)
    rise=min(1.,(6.7-cut)/(height-cut))
    for p in points:
        if p.z > cut:
            t=min(1.,(p.z-cut)/1.41)
            p.x*=1.-(1.-width)*t
            p.y*=1.-(1.-width)*t
            p.z=cut+(p.z-cut)*rise
    mesh.clear_geometry()
    mesh.from_pydata(points,[],faces)
    layer=mesh.uv_layers.new(name='UV0') if not mesh.uv_layers else mesh.uv_layers.active
    for loop,coord in zip(layer.data,uv):
        loop.uv=coord
    for f in mesh.polygons: f.use_smooth=True
    mesh.update()
    print('Cherry sprays, faces, seam',sprays,len(faces),len(foot),flush=True)
    assert len(faces)<=limit and len(layer.data)==len(uv)==3*len(faces)
    assert all(max(abs(p.x),abs(p.y))<3.5 and p.z<7. for p in points)
    assert not mesh.validate()

