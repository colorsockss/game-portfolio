"""설원의 전나무 잎 덩어리를 따라 아래로 처지는 잔가지를 단다."""
from math import atan2, cos, sin
from random import Random

import bpy
from mathutils import Vector
import numpy as np


def crown(mesh, texture, limit):
    # 원본 메시의 녹색 잎과 눈 위에만 앵커를 둔다. 뿌리와 줄기에는 잔가지를 달지 않는다.
    image = bpy.data.images.load(str(texture))
    w,h = image.size
    colors = np.empty(w*h*4, dtype='f')
    image.pixels.foreach_get(colors)
    bpy.data.images.remove(image)
    coords = np.asarray([t.uv[:] for t in mesh.uv_layers.active.data])
    sample = coords.reshape(-1,3,2).mean(axis=1)
    r,g,b,_ = colors.reshape(h,w,4)[(sample[:,1]*h).astype(int)%h,
                                     (sample[:,0]*1536).astype(int)%1536].T
    points = [v.co.copy() for v in mesh.vertices]
    faces = [f.vertices[:] for f in mesh.polygons]
    uv = [(x*.75,y) for x,y in coords]
    anchors = []
    for i in np.flatnonzero(((b>r*1.24)&(g>r*1.14)&(b>.016)) | ((g>.29)&(b>.32))):
        poly = mesh.polygons[int(i)]
        root = poly.center.copy()
        if root.z > .6 and root.xy.length > .082 and poly.normal.z > -.85:
            anchors.append((root, poly.normal.copy(), g[i]>.26))
    rng = Random(73931)
    rng.shuffle(anchors)
    rand = rng.uniform
    bins = set()
    count = 0
    for root, axis, icy in anchors:
        key = tuple(round(c/d) for c,d in zip(root, (.131, .131, .128)))
        if key in bins:
            continue
        if len(faces)+12 > limit:
            break
        bins.add(key)
        height = root.z/8.
        # 아래 가지는 길게 처지고 꼭대기의 가지는 짧고 수평에 가깝다.
        angle = atan2(root.y,root.x)+rand(-.95,.95)
        lift = rand(.045,.176)
        reach = rand(.39,.79)*(1.-.53*height)
        droop = min(root.z-.32, reach*rand(.29,.79))*(1.-height*.94)
        width = reach*rand(.29,.53)
        slant = rand(-.78,.78)
        turn = rand(-.36,.36)
        ice = icy or axis.z>.32 and rng.random()<.5
        slot = rng.choice((1,2,2,3) if ice else (0,0,1,1,2))
        start = len(points)
        for j in range(4):
            t = j/3.
            a = angle+turn*t
            sweep = Vector((cos(a),sin(a),0.))
            across = Vector((-sin(a),cos(a),slant))
            mid = root-axis*(.026*(1.-t))+sweep*reach*t
            mid.z += lift*sin(t*3.14159) - droop*t**1.55
            for k in range(3):
                tip = mid+across*((k-1)*width)
                tip.z -= abs(k-1)*width*rand(.28,.54)
                for n in (0,1):
                    # 자른 듯한 실루엣을 피하면서 기존 충돌 범위 바깥으로 뻗는 길이를 줄인다.
                    delta = tip[n]-root[n]
                    if delta:
                        room = max(0., 2.5-(root[n] if delta>0. else -root[n]))
                        tip[n] = root[n]+delta*min(1.,room/(abs(delta)+.12))
                points.append(tip)
            if j:
                for k in range(2):
                    m = (j-1)*3+k
                    for tri in ((m,m+3,m+1),(m+1,m+3,m+4)):
                        faces.append(tuple(start+i for i in tri))
                        uv.extend((.75+(.006+.494*(i%3))*.25, 1.-(slot+.004+(i//3)*.33)*.25) for i in tri)
        count += 1
    if count < 650 or len(faces)>limit:
        raise RuntimeError(f"Invalid fir branch count or geometry: {count}, {len(faces)}")
    mesh.clear_geometry()
    mesh.from_pydata(points, [], faces)
    layer = mesh.uv_layers.active if mesh.uv_layers else mesh.uv_layers.new(name='UV0')
    for loop, coord in zip(layer.data,uv):
        loop.uv = coord
    for poly in mesh.polygons:
        poly.use_smooth = True
    mesh.update()
    print("Fir sprays, triangles", count, len(faces), flush=True)


