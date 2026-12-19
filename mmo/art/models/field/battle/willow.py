"""버드나무의 기존 잎 덩어리에 뿌리를 둔 가는 잎자루와 표면 곡선."""
from math import atan2, cos, sin, tau
from random import Random

import bpy
import numpy as np
from mathutils import Vector


def drape(mesh, texture, limit):
    # 잎과 접하는 곳에서만 시작한다. 줄기와 등불을 분리할 때 텍스처의 세로 방향은 블렌더 기준이다.
    img = bpy.data.images.load(str(texture))
    w,h = img.size
    pixels = np.empty(w*h*4,dtype='f')
    img.pixels.foreach_get(pixels)
    bpy.data.images.remove(img)
    samples = np.array([t.uv[:] for t in mesh.uv_layers.active.data])
    centers = samples.reshape(-1,3,2).mean(axis=1)
    r,g,b,_ = pixels.reshape(h,w,4)[(centers[:,1]*h).astype(int)%h,
                                     (centers[:,0]*(w*.75)).astype(int)%int(w*.75)].T
    points = [v.co.copy() for v in mesh.vertices]
    faces = [p.vertices[:] for p in mesh.polygons]
    uv = [(.75*x,y) for x,y in samples]
    starts = []
    rng = Random(4231)
    rand = rng.uniform
    for i in np.flatnonzero((g>.234)&(g<.567)&(g>b*1.17)&(g>r*1.06)):
        f = mesh.polygons[int(i)]
        if f.center.z > 2.24:
            starts.append((f.center.copy(),f.normal.copy()))
    rng.shuffle(starts)
    bins = set()
    count = 0
    # 폭이 넓은 잎자루는 두 장으로 접고 줄기를 따라 네 구간으로 휜다.
    for root,axis in starts:
        key = tuple(int(round(c/d)) for c,d in zip(root,(.182,.182,.244)))
        if key in bins or axis.z < -.58:
            continue
        if len(faces)+16 > limit:
            break
        # 등불 두 개의 앞과 윗면을 열어 둔다. 사선에서도 등갓과 유리가 보이도록 한다.
        if any(abs(root.y-lamp)<.57 and abs(root.x-.18)<.91 and root.z<5.7
               for lamp in (2.43,-.28)):
            continue
        if root.z<3.57 and rng.random()<.26:
            continue
        bins.add(key)
        seed = rng.choice((0,1,1,2,3))
        angle = atan2(axis.y,axis.x) + rand(-.68,.68)
        if abs(axis.z)>.82:
            angle = rand(0,tau)
        sweep = rand(-.72,.72)
        drop = min(root.z-.43, rand(.59,1.46))
        span = rand(.146,.266)
        extend = rand(.22,.62)*(.64+.074*root.z)
        lift = rand(.18,.45)
        twist = rand(-1.1,1.1)
        curl = rand(-.32,.32)
        bend = rand(-.38,.38)
        # 아래로 처진 끝이 빛을 가리는 방향이면 짧은 잎만 남긴다.
        for x,y,h in ((.19,2.43,4.17),(.13,-.28,3.9)):
            if abs(root.y-y)<.67 and abs(root.x-x)<1.08 and root.z>h:
                drop = max(.38,min(drop,root.z-h-.62))
        start = len(points)
        for j in range(5):
            t = j/4.
            a = angle+curl*t
            u = Vector((cos(a),sin(a),0.))
            center = root - axis*(.021*(1.-t)) + u*(extend*(1.-(1.-t)**3))
            center.z += 4.*t*(1.-t)*lift - t*drop
            a += sweep+twist*t
            across = Vector((-sin(a),cos(a),bend))
            for k in range(3):
                q = center + across*((k-1)*span)
                q += u*span*min(t*4.,1.)*(.17 if k==1 else -.15)
                # 점유 사각형 끝에서는 납작하게 자르지 않고 잎끝의 휨을 줄인다.
                for n,edge in enumerate((3.47,3.97)):
                    delta = q[n]-root[n]
                    if delta:
                        room = edge-(root[n] if delta>0. else -root[n])
                        q[n] = root[n]+delta*min(1.,room/(abs(delta)+.12))
                points.append(q)
            if not j:
                continue
            for k in range(2):
                m = 3*(j-1)+k
                for tri in ((m,m+3,m+1),(m+1,m+3,m+4)):
                    faces.append(tuple(start+i for i in tri))
                    for i in tri:
                        uv.append((.75+((seed%2)+.012+.488*(i%3))*.125,
                                   1.-((seed//2)+.001+.2495*(i//3))*.5))
        count += 1
    mesh.clear_geometry()
    mesh.from_pydata(points,[],faces)
    coords = mesh.uv_layers.active if mesh.uv_layers else mesh.uv_layers.new(name='UV0')
    for v,coord in zip(coords.data,uv):
        v.uv = coord
    for f in mesh.polygons:
        f.use_smooth = True
    mesh.update()
    print('Willow fronds, anchors, triangles',count,len(starts),len(faces),flush=True)
    assert count>480 and len(faces)<=limit and len(coords.data)==len(uv)==len(faces)*3
    assert all(abs(p.x)<3.5 and abs(p.y)<4. and -.01<=p.z<7.1 for p in points)
    assert not mesh.validate()

