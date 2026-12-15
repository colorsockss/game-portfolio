"""공격 클립에서 장비 표면의 움직임을 읽고 잔상용 띠를 만든다."""
import json
import os
from pathlib import Path

import bpy
import numpy as np

SETTINGS = json.loads(Path(__file__).with_suffix('.json').read_text())


def tracks(role, vertices):
    # 장비 생성 순서에 맞춰 단면 중심을 읽는다. 폭은 실제 단면 간의 거리로 결정한다.
    if role=='Goblin':
        # 손잡이, 두 개의 고리와 끝 장식 다음에 있는 6각 단면이 칼날이다.
        start = 2*8+2*4*6+3*6
        count = 10
        blade = vertices[start:start+6*count].reshape(count,6,3).mean(axis=1)
        return [(blade[1],blade[-1])]
    if role=='Orc':
        # 망치 양 끝의 팔각형 단면마다 짧은 불꽃을 남긴다.
        start = 2*8+2*4*6+3*6+2*4*6+3*8
        head = vertices[start:start+64].reshape(8,8,3)
        pairs = []
        for face in head[[1,6]]:
            center = face.mean(axis=0)
            offset = 1.65*(face[:4].mean(axis=0)-center)
            pairs.append((center-offset,center+offset))
        return pairs
    if role=='Troll':
        # 굵어지는 몸통부터 끝의 호박색 결정까지 이어지는 넓은 먼지 띠다.
        trunk = vertices[36:85].reshape(7,7,3).mean(axis=1)
        a,b = trunk[1],vertices[-6:].mean(axis=0)
        # 위에서 볼 때도 몽둥이의 두께가 보이도록 두 띠를 교차한다.
        center = a*.42+b*.58
        width = np.array((0.,0.,.38*np.linalg.norm(b-a)))
        return [(a,b),(center-width,center+width)]
    if role=='StoneGiant':
        # 손마다 바깥쪽의 결정을 향해 밝아지는 띠를 하나씩 만든다.
        pairs = []
        for fist in np.split(vertices,2):
            rim = fist[8:16]
            pairs.append((rim[[0,7]].mean(axis=0),rim[[3,4]].mean(axis=0)))
        return pairs
    raise ValueError(role)


def projectile(folder, name, trail):
    # 비행 중에는 화살촉이 원점이고 +X가 전방이다. 활의 PBR 아틀라스에서 각 부분의 색을 읽는다.
    points,faces,uvs = [],[],[]

    def strip(rows, sides, band, angle=0):
        base = len(points)
        for x,radius,depth,offset in rows:
            for j in range(sides):
                t = np.pi*2*j/sides
                y,z = radius*np.cos(t)+offset,depth*np.sin(t)
                points.append((x,y*np.cos(angle)-z*np.sin(angle),z*np.cos(angle)+y*np.sin(angle)))
        for i in range(len(rows)-1):
            for j in range(sides):
                a,b = base+i*sides+j,base+i*sides+(j+1)%sides
                faces.append((a,b,b+sides,a+sides))
                for u,v in ((j,i),(j+1,i),(j+1,i+1),(j,i+1)):
                    uvs.append((.05+.90*u/sides,(band+.1+.8*v/(len(rows)-1))/6))
        for end in (0,len(rows)-1):
            cap = [base+end*sides+j for j in range(sides)]
            faces.append(cap if end else cap[::-1])
            for j in range(sides):
                t = np.pi*2*j/sides
                uvs.append((.5+.3*np.cos(t),(band+.5+.3*np.sin(t))/6))

    # 멀리서도 나무 몸통과 황동 테두리, 청록색 깃이 구별되게 한다.
    strip([(-.78,.018,.018,0),(-.16,.018,.018,0)],8,5)
    for x in (-.775,-.53,-.225):
        strip([(x,.025,.025,0),(x+.035,.025,.025,0)],8,1)
    strip([(-.21,.022,.022,0),(-.174,.079,.038,0),(-.108,.058,.031,0),(0,.003,.003,0)],4,1)
    strip([(-.178,.033,.042,0),(-.126,.032,.039,0),(-.045,.005,.015,0)],4,4)
    for angle in np.arange(3)*np.pi*2/3:
        strip([(-.758,.032,.008,.046),(-.682,.029,.009,.043),(-.55,.005,.005,.02)],4,2,angle)
    save_mesh(folder,name,points,faces,uvs,smooth=False)

    # 양쪽에서 중앙으로 갈수록 밝아지는 교차 띠. 머리부터 뒤로 갈수록 폭과 밝기가 줄어든다.
    points,faces,uvs = [],[],[]
    for side in ((0,1,0),(0,-1,0),(0,0,1),(0,0,-1)):
        base = len(points)
        for x,width in ((-1.65,.006),(-.72,.068),(0,.112)):
            center = np.array((x,0.,0.))
            points.extend((center,center+width*np.array(side)))
        for k in (0,2):
            a = base+k
            faces.append((a,a+1,a+3,a+2))
            for j,v in ((a,.10),(a+1,.86),(a+3,.86),(a+2,.10)):
                uvs.append((1+points[j][0]*.56/1.65,v))
    save_mesh(folder,trail,points,faces,uvs)


def export(role, equipment, folder, name):
    scene = bpy.context.scene
    config = SETTINGS[role]
    if 'projectile' in config:
        projectile(folder,config['projectile'],name)
        return
    start,steps = config['start'],config['samples']
    segments = (config['end']-start)*steps

    def vertices(t):
        scene.frame_set(int(t),subframe=t-int(t))
        obj = equipment.evaluated_get(bpy.context.evaluated_depsgraph_get())
        return np.array([(obj.matrix_world@v.co)[:] for v in obj.data.vertices])

    if role=='Skeleton':
        import relics
        projection = vertices(0)@np.array(relics.carry_basis(role).to_3x3().col[2])
        tip = projection>projection.max()-.0001
        pommel = projection<projection.min()+.0001
        assert tip.sum()>=3 and pommel.sum()>=3
    points,faces,uvs = [],[],[]
    for i in range(segments+1):
        if role=='Skeleton':
            p = vertices(start+i/steps)
            a,b = p[pommel].mean(axis=0),p[tip].mean(axis=0)
            pairs = [(a+.33*(b-a),b)]
        else:
            pairs = tracks(role,vertices(start+i/steps))
        stride = 2*len(pairs)
        for a,b in pairs:
            assert np.linalg.norm(a-b)>1e-5
            k = len(points)
            points.extend([a,b])
            if i:
                faces.append((k-stride,k,k+1,k+1-stride))
                u,v = (i-1)/segments,i/segments
                uvs.extend([(u,1),(v,1),(v,0),(u,0)])
    save_mesh(folder,name,points,faces,uvs)


def save_mesh(folder, name, points, faces, uvs, smooth=True):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points,[],faces)
    mesh.uv_layers.new().data.foreach_set("uv",np.array(uvs,"f").ravel())
    for face in mesh.polygons:
        face.use_smooth = smooth
    ribbon = bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(ribbon)
    bpy.ops.object.select_all(action="DESELECT")
    ribbon.select_set(True)
    bpy.context.view_layer.objects.active = ribbon
    path = folder/(name+".fbx")
    tmp = path.with_suffix(".tmp.fbx")
    bpy.ops.export_scene.fbx(filepath=str(tmp),use_selection=True,object_types={"MESH"},
        apply_scale_options="FBX_SCALE_NONE",mesh_smooth_type="FACE",bake_anim=False)
    os.replace(tmp,path)
    bpy.data.objects.remove(ribbon,do_unlink=True)
    bpy.data.meshes.remove(mesh)
