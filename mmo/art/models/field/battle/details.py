"""블렌더에서 구역별 지피식물, 조각, 불티를 한 메시로 묶는다. 가벼운 장식이라 충돌은 만들지 않는다."""
from functools import partial
from math import atan2, cos, sin, tau, hypot
import argparse
from pathlib import Path
import random
import sys
import numpy as np

root = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(root))
from layout import zones, ground

rand = random.uniform
pick = random.choice


def tint(s, k=1.):
    return tuple(min(1., (v/255)**2.2*k) for v in bytes.fromhex(s))+(1.,)


def face(points, col, motion=0., phase=0., base=1.):
    idx = len(verts)
    verts.extend((z, -x, y) for x,z,y in points)
    if motion == 1 and len(points) == 5:
        # 뿌리에서 끝까지 가로질러 삼각 분할하면 접힌 잎 사이에 넓은 면이 생긴다.
        faces.extend([(idx, idx+1, idx+2), (idx, idx+2, idx+4), (idx+4, idx+2, idx+3)])
    else:
        faces.append(tuple(range(idx, idx+len(points))))
    for j in range(len(points)):
        colors.append(tint(col, base if j < 2 else 1.))
        attrs.append((0 if motion==1 and j<2 else motion, phase))


def fractured(foot, edge, cap, origin, angle, height, radius, color, region):
    if footprints is not None:
        # 지면을 구울 때에는 지표 위로 드러나는 돌의 밑면만 모은다.
        cx, cz, base = origin
        if base+height > .009:
            sx = max(abs(v[0]-cx) for v in foot)
            sz = max(abs(v[1]-cz) for v in foot)
            footprints.append((cx, cz, sx, sz, base+height))
        return
    # 큰 돌만 윗면이 깨진 턱을 만들고, 파편은 같은 수의 면에 명암을 나눈다.
    # 배치용 난수를 더 쓰지 않아 다른 자갈과 잎, 불티의 위치가 바뀌지 않는다.
    tag = {3: 7., 4: 8., 9: 9., 10: 10.}[region]
    if region == 3 and radius > .092 and height > .049 and sin(angle*3.32) > .34:
        tag += .32
    n = len(foot)
    x, z, base = origin
    size = radius > .116 and height > .058
    crystal = .88+.24*sin(7.32*angle)

    def belt(lo, hi, low, high):
        for j in range(n):
            # 옆면의 결은 아래에서 위로 이어지고 돌마다 다른 방향으로 기운다.
            face([lo[j-1],lo[j],hi[j],hi[j-1]], color)
            facet = crystal*(1.+.103*sin(angle+j*4.7))
            for k, (u, v, gain) in enumerate(((-1,0,low),(1,0,low),(1,1,high),(-1,1,high))):
                attrs[k-4] = (tag+.12*u, v)
                colors[k-4] = tint(color, facet*gain)

    if radius > .09:
        belt(foot, edge, .17, .62)
    if size:
        # 외곽을 가파르게, 윗면을 비스듬히 잘라 빛 받는 폭이 모서리마다 달라지게 한다.
        flank, crest = [], []
        for j, ((tx,tz,ty), (ex,ez,ey)) in enumerate(zip(cap,edge)):
            chip = .16+.09*sin(angle+4.57*j)
            flank.append((tx+(ex-tx)*chip, tz+(ez-tz)*chip, ty+(ey-ty)*.31))
            crest.append((tx+(x-tx)*chip*.88, tz+(z-tz)*chip*.88, ty))
        belt(edge, flank, .62, .86)
        belt(flank, crest, .86, 1.19)
        apex = (sum(v[0] for v in crest)/n, sum(v[1] for v in crest)/n, base+height*1.046)
        for j in range(n):
            face([crest[j-1],crest[j],apex], color)
            for k, (u,v) in enumerate(((-1.,0.),(1.,0.),(0.,1.))):
                attrs[k-3] = (tag+.12*u,v)
                colors[k-3] = tint(color, crystal*(1.02+.108*sin(angle+2.46*j)-.234*v))
    else:
        belt(edge if radius > .09 else foot, cap, .62 if radius > .09 else .2, .99)
        face(cap, color)
        for j in range(n):
            theta = tau*j/n
            attrs[j-n] = (tag+.12*cos(theta), .5+.44*sin(theta))
            colors[j-n] = tint(color,crystal*(1.+.174*cos(theta+angle)))


def stone(x,z,h,w,color,base=-.025,mode=0,phase=0,*,region=None,slab=None):
    # 땅에 붙는 어두운 밑동, 좁은 경사면과 깨진 윗면을 구분한다.
    a = rand(0,tau)
    slope = rand(.46,1.12)
    count = 6 if w > .15 else 5
    rim = [(a+(j+rand(-.16,.16))*tau/count, w*rand(.72,1.15)) for j in range(count)]
    if slab is not None:
        # 천연 절리를 따라 떨어진 큰 판석은 암벽의 기울기를 따른다.
        a = slab + rand(-.47,.47)
        slope = 1.
        def corner(u,v):
            return a+atan2(v,u), w*hypot(u,v)*rand(.85,1.03)
        rim = [corner(u,v) for u,v in ((1.,-.41),(.71,.67),(-.35,.68),(-1.,.19),(-.84,-.44),(.44,-.81))]
    foot = [(x+cos(t)*r, z+sin(t)*r*slope, base) for t,r in rim]
    dx,dz = w*rand(-.19,.19), w*rand(-.12,.12)
    edge,cap = [],[]
    for t,r in rim:
        height = h*(.97 + .21*cos(t+a) + rand(-.08,.08))
        edge.append((x+cos(t)*r*.94, z+sin(t)*r*slope*.94, base+height*rand(.42,.72)))
        cut = rand(.69,.87) if slab is not None else rand(.42,.79)
        cap.append((x+dx+cos(t)*r*cut, z+dz+sin(t)*r*slope*cut, base+height))
    if mode == 0:
        fractured(foot, edge, cap, (x,z,base), a, h, w, color, region)
        return foot, edge, cap
    for j in range(count):
        face([foot[j-1],foot[j],cap[j],cap[j-1]],color,mode,phase,.36)
    face(cap,color,mode,phase,.88)


def dune_grass(x,z,dunes):
    palette = ['c4ad58','92a445','717e2d']
    h = .39
    samples = []
    for _ in range(16):
        a = rand(0,tau)
        r = h*rand(.14,.7)
        lean = rand(.27,.89)*h
        width = rand(.017,.043)*h
        y = h*rand(.44,1.15)
        # 긴 잎은 끝이 처지게 하고 양쪽을 다르게 휘어 같은 색의 면이 겹치지 않게 한다.
        bend = rand(-.29,.29)
        dye = pick(palette)
        samples.append((a,r,lean,width,y,bend,dye))
    dunes.plants.append((x,z,samples))


def luminous(vertices, shade, mode, angle):
    # 장식과 같은 정점 버퍼를 쓴다. UV의 정수부는 종류, 소수부는 폭, 알파는 불꽃의 높이다.
    for x,z,h,u,v in vertices:
        verts.append((z,-x,h))
        colors.append(tint(shade)[:3]+(v,))
        attrs.append((mode+u*.5,angle))


def tongue(x,z):
    # 같은 위치에서 타오르되 높이와 휘어지는 방향이 다른 열린 곡면이다.
    dx,dz=rand(-.19,.19),rand(-.19,.19)
    tall=rand(.41,.82)-hypot(dx,dz)*.67
    width=rand(.085,.17)
    a=rand(0,tau)
    tilt=rand(.28,.85)
    start=len(verts)
    points=[]
    for i,w in enumerate((.8,1.,.84,.71,.49,.35,.14,.035)):
        v=i/7.
        for j in range(4):
            u=j/3.
            theta=a+v*tilt+(u-.5)*2.8
            along=width*w
            px=dx*(1.-.72*v)+along*(cos(theta)-.5*cos(a))+.13*v*v
            pz=dz*(1.-.72*v)+along*(sin(theta)-.5*sin(a))+.052*v*sin(a+7*v)
            points.append((x+px,z+pz,.68+v*tall,u,v))
            if i and j:
                n=start+4*i+j
                luminous_faces.append(len(faces))
                faces.append((n-5,n-4,n,n-1))
    luminous(points,'ff7116',5,a)


def fleck(x,z,h,w,c,mode):
    a=rand(0,tau)
    d=w*rand(.28,.85)
    if mode==3.5:
        # 바람을 탄 모래알이 옆으로 길게 보인다. 가벼운 알갱이가 낮게 떠서 날아간다.
        face([(x-w,z-w*.46,h),(x+w,z+w*.46,h),(x,z,h+d)],c,mode,a,.93)
        return
    if mode==3:
        # 눈송이, 잎과 꽃잎은 비스듬히 접어 빛을 받는 방향을 바꾼다.
        r=sin(a)*w*.32
        b=(x-w,z-r,h-d*.5)
        e=(x+w,z+r,h+d*.5)
        k=(x,z,h-.34*w)
        face([b,(x-.45*w,z+d,h+d), (x+.55*w,z+.7*d,h+d*.8),e,k],c,mode,a,.74)
        face([e,(x+.33*w,z-d,h-d), (x-.55*w,z-.75*d,h-d*.87),b,k],c,mode,a,.62)
        return
    idx=len(verts)
    # 불티의 긴 축은 위로, 반딧불이는 둥근 빛으로 남긴다.
    r=w*(1.7 if mode==2 else .63)
    span=w*(1.68 if mode==2 else 1.86)
    luminous([(x-r,z-.45*d,h-span,0,0),(x+r,z-.45*d,h-span,1,0),
              (x+r,z+.45*d,h+span,1,1),(x-r,z+.45*d,h+span,0,1)],c,mode,a)
    luminous_faces.append(len(faces))
    faces.append((idx,idx+1,idx+2,idx+3))


def patch(i,x,z,dunes):
    u,v=(x-z)*.7071,(x+z)*.7071
    if i==4 and u+1.55+1.65*sin(v*.37)>-.3:
        return
    palette={3:['9c4822','643e2e','c96228','e68f45'],4:['f3dec2','ecd4b3','947761'],
             9:['241d1c','3a302b','453932'],10:['627196','87734d']}[i]
    if i==3 and abs(x-2)<1.7 or i==9 and min(abs(abs(u)-6),abs(abs(u)-18))<1.4:
        return
    for n in range(10):
        w=.03+.23*random.random()**3
        px,pz = x+rand(-.6,.6),z+rand(-.6,.6)
        layers = stone(px,pz,w*rand(.35,.94),w,pick(palette),region=i)
        if dunes is not None:
            dunes.avoid(px,pz,layers)
    if dunes is not None:
        dune_grass(x,z,dunes)


def decorate(i, terrain):
    random.seed(550+i)
    cx,cz=zones[i]
    leaf_faces = 0
    if i==1:
        from meadow import grow
        grow(verts,faces,colors,attrs,tint,anchors,footprints)
        if footprints is not None:
            return 0
        leaf_faces = len(faces)
    elif i==2:
        from grove import grow
        grow(verts,faces,colors,attrs,tint,anchors)
        leaf_faces = len(faces)
    elif i==5:
        from abbey import beds
        from wildflowers import grow
        from cloister import surround
        flowers = beds()
        if footprints is not None:
            surround(face, footprints, colors, attrs, tint)
            footprints.extend((x,z,.129*s,.129*s,.039) for x,z,s,_ in flowers)
            return 0
        # 풀은 부드럽게, 둥근 식재대는 석재별로 깎은 면을 드러낸다.
        grow(flowers,verts,faces,colors,attrs,tint,anchors,518)
        leaf_faces = len(faces)
        surround(face, footprints, colors, attrs, tint)
    elif i==7:
        from rime import grow
        leaf_faces = grow(verts,faces,colors,attrs,tint)
    elif i==8:
        from tomb import furnishings
        leaf_faces = furnishings(verts,faces,colors,attrs,tint,anchors)
    elif i==6:
        from marsh import grow
        grow(terrain,verts,faces,colors,attrs,tint)
        leaf_faces = len(faces)
    else:
        dunes = None
        if i==4:
            from dunes import Dunes
            from layout import placements
            dunes = Dunes(placements(i))
        for _ in range(240):
            extent=15 if random.random()<.54 else 27
            x,z=rand(-extent,extent),rand(-extent,extent)
            u=(x-z)*.7071
            if hypot(x,z)<3.8 or i in (9,10) and abs(u)<6.8:
                continue
            if i==10 and hypot(x,z)<12:
                continue
            patch(i,x,z,dunes)
        if dunes is not None:
            dunes.grow(verts,faces,colors,attrs,tint,anchors)
            if footprints is not None:
                # 바람에 흔들리는 잎 끝을 제외하고 뿌리에서만 좁은 그림자를 굽는다.
                footprints.extend((x,z,.083,.071,.043) for x,z in dunes.roots)
    crucibles = []
    foundry_size = {}
    for row in (ground.parents[1]/'shared/data/files/Map.tsv').read_text().splitlines():
        if i == 9 and row.startswith('kind'):
            kind = row.split()
            if kind[6] == 'SM_BattleCrucible':
                foundry_size[int(kind[1])] = tuple(map(int,kind[2:4]))
        if not row.startswith('object'):
            continue
        k,x,z,yaw=map(int,row.split()[1:])
        x-=cx
        z-=cz
        if max(abs(x),abs(z))>30:
            continue
        if k in foundry_size:
            w,d = foundry_size[k]
            if yaw%180:
                w,d = d,w
            crucibles.append((x+w*.5,z+d*.5))
        if k in (44,45):
            x+=.5
            z+=.5
            if k==44:
                for _ in range(12):
                    tongue(x,z)
            for _ in range(8):
                fleck(x+rand(-.5,.5),z+rand(-.5,.5),rand(.65,2.4),rand(.014,.052),'ccff29' if k==45 else 'ffbb40',4)
    if i==3:
        from railway import chips, extension, talus
        gravel = partial(stone, region=i)
        chips(gravel)
        # 파편의 수가 달라져도 광차 쐐기와 불티는 같은 위치에 둔다.
        state = random.getstate()
        talus(gravel)
        random.setstate(state)
        first = len(faces)
        extension(face,gravel)
        # 이 장식에서 UV의 첫 값은 재질 구분용이다. 각 면의 주축으로 펼친 좌표를
        # 같은 재질 구간 안에 넣어 수직 단면에서도 접선을 만들 수 있게 한다.
        for indices in faces[first:]:
            if attrs[indices[0]][0] > 6.5:
                continue
            p = np.asarray([verts[j] for j in indices])
            normal = np.cross(p[1]-p[0],p[-1]-p[0])
            flat = np.delete(p,np.argmax(np.abs(normal)),1)
            span = np.ptp(flat,axis=0)
            if span.min() < 1.e-7:
                raise ValueError("Invalid rail detail plane")
            tag = 5. if attrs[indices[0]][0] == 5 else -.15
            for j,(u,v) in zip(indices,(flat-flat.min(0))/span):
                attrs[j] = (tag+(u-.5)*.2,v)
    if i==9:
        from foundry import ironwork
        ironwork(face,partial(stone, region=i),fleck)
    if i==10:
        # 성좌궁 기둥의 수정은 본체에 포함된다. 따로 배치하면 가림 중 공중에 남는다.
        for j in range(48):
            a=tau*j/48
            stone(7.8*cos(a),7.8*sin(a),.056,.075,'fff3ab',.025,6,a)
    tone=['ffea95','fdf48e','ffb956','fff4ce','ff99c3','c6ff45','f9ffff','ffe282','ff7523','9abaff'][i-1]
    if i==8:
        for _ in range(830):
            fleck(rand(-23,23),rand(-23,23),rand(.12,1.11),rand(.017,.051),pick(('ffdc94','e5ab60','d6ba80')),3.5)
    for _ in range(260 if i in (5,7,9) else 0 if i==8 else 124):
        x,z=rand(-18,18),rand(-18,18)
        if i==9 and abs(abs((x-z)*.707)-6)>2.8:
            continue
        mode=3 if i in (1,5,7) else 4 if i in (3,9) else 2
        fleck(x,z,rand(.2,4.8),rand(.023,.088 if i==5 else .054),tone,mode)
    # 쇳물 높이에서 시작해 연소 입자의 기존 상승 운동을 따른다. 다른 장식의 난수 순서는 유지한다.
    for x,z in crucibles:
        for _ in range(18):
            r = rand(.11,1.13)
            angle = rand(0,tau)
            fleck(x+r*cos(angle)-.18,z+r*sin(angle),rand(5.06,5.47),rand(.014,.038),'ff9d34',4)
    return leaf_faces


def arrange(i, terrain=None, contacts=None):
    global verts, faces, colors, attrs, luminous_faces, anchors, footprints
    verts,faces,colors,attrs,luminous_faces=[],[],[],[],[]
    anchors={}
    footprints=contacts
    return decorate(i, terrain)


def ground_contacts(i):
    # 블렌더에서 쓴 난수 순서를 그대로 재생한다. 외부 호출자의 난수 상태는 건드리지 않는다.
    marks = []
    state = random.getstate()
    try:
        arrange(i, contacts=marks)
        return marks
    finally:
        random.setstate(state)


def stone_normals(mesh, region):
    # 정점 색과 UV가 달라 갈라진 같은 점끼리 면 법선을 모은다. 모래에 닳은 돌은 둥글게,
    # 쪼개진 광석·석판은 능선을 남겨서 같은 조명에서도 잘린 면을 읽을 수 있도록 한다.
    weight = {3: .66, 4: .91, 8: .58, 9: .61, 10: .52}.get(region)
    if weight is None:
        return
    first = np.asarray([f[0] for f in faces])
    tag = np.asarray(attrs)[first, 0]
    selected = tag > 6.5
    # 모래 언덕의 연속 법선과 야자 잎의 접힌 면은 보존한다.
    if region == 8:
        for index in np.flatnonzero(selected):
            mesh.polygons[int(index)].use_smooth = True
    else:
        mesh.polygons.foreach_set("use_smooth", selected | ((tag > 2.16) & (tag < 2.84)))
    mesh.update()
    normals = np.empty((len(faces),3), dtype='f')
    mesh.polygons.foreach_get("normal",normals.ravel())
    # 왕릉은 모서리를 공유한다. 이때 각 면에서 바라본 평균 법선은 루프마다 따로 적용한다.
    ids = np.flatnonzero(selected)
    indices = np.array([j for i in ids for j in faces[i]])
    n = np.repeat(normals[ids], [len(faces[i]) for i in ids], axis=0)
    _, group = np.unique(np.asarray(verts, dtype='f')[indices], axis=0, return_inverse=True)
    group = group.ravel()
    total = np.zeros((group.max()+1, 3))
    np.add.at(total, group, n)

    def unit(v):
        return v / np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1.e-7)

    gradient = unit(total)[group]
    # 뾰족하거나 접힌 각을 평균 내서 면 안으로 기울지 않게 한다.
    agreement = np.sum(gradient*n, axis=1, keepdims=True)
    blend = weight*np.clip((agreement+.18)*2.5, 0., 1.)
    result = unit(n*(1.-blend) + gradient*blend)
    if not np.isfinite(result).all() or (result*n).sum(axis=1).min() <= 0.:
        raise ValueError(f"Invalid rock normals in area {region}")
    if region == 8:
        custom = np.zeros((len(mesh.loops),3), dtype='f')
        custom[np.array([j for i in ids for j in mesh.polygons[int(i)].loop_indices])] = result
        mesh.normals_split_custom_set(custom.tolist())
        return
    custom = np.zeros((len(verts),3), dtype='f')
    custom[indices] = result
    mesh.normals_split_custom_set_from_vertices(custom.tolist())


def bank_normals(mesh, count):
    # 쌓인 눈이 바닥으로 스며드는 가장자리는 바닥과 같은 위쪽 법선을 쓴다. 비탈의 법선을 그대로 두면 밑변의 다각형이 밝기 차이로 드러난다.
    edge = np.unique([j for f in faces[:count] for j in f])
    lift = np.clip(np.asarray(verts)[edge,2]/.13, 0., 1.)[:,None]
    slope = np.empty((len(verts),3), dtype='f')
    mesh.vertices.foreach_get('normal', slope.ravel())
    custom = np.zeros((len(verts),3), dtype='f')
    blend = slope[edge]*lift + np.array([0.,0.,1.])*(1.-lift)
    custom[edge] = blend/np.linalg.norm(blend, axis=1, keepdims=True)
    mesh.normals_split_custom_set_from_vertices(custom.tolist())


def export(i, out, terrain):
    import bpy
    leaf_faces=arrange(i, terrain)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    name=f'SM_Detail{i:02}'
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    if leaf_faces:
        mesh.polygons.foreach_set("use_smooth", np.arange(len(faces)) < leaf_faces)
    mesh.materials.append(bpy.data.materials.new('Field'))
    if luminous_faces:
        mesh.materials.append(bpy.data.materials.new('Flame'))
        for index in luminous_faces:
            mesh.polygons[index].material_index=1
    if i in (7,8):
        mesh.materials.append(bpy.data.materials.new('Ground'))
        for index in range(leaf_faces):
            mesh.polygons[index].material_index=len(mesh.materials)-1
    mesh.update()
    stone_normals(mesh, i)
    if i == 7:
        bank_normals(mesh, leaf_faces)
    if not 0 < len(mesh.loop_triangles) <= 105000:
        raise ValueError(f"{name}: unexpected triangle count {len(mesh.loop_triangles)}")
    color=mesh.color_attributes.new(name='Pigment',type='BYTE_COLOR',domain='POINT')
    uv=mesh.uv_layers.new(name='Wind')
    indices = np.empty(len(mesh.loops), dtype=np.int32)
    mesh.loops.foreach_get('vertex_index', indices)
    uv.data.foreach_set('uv', np.asarray(attrs,dtype='f')[indices].ravel())
    if anchors:
        # 두 번째 UV는 뿌리에서 잎까지의 수평 거리다. 언리얼의 FBX 가져오기에서 V가 뒤집힌다.
        root_uv = mesh.uv_layers.new(name="PlantBase")
        offsets = np.full((len(verts),2),.5,dtype='f')
        for j,(x,z,y) in anchors.items():
            px,pz = -verts[j][1],verts[j][0]
            offsets[j] = (.5+pz-z,.5-px+x)
            colors[j] = (*colors[j][:3],max(0.,min(1.,y)))
        root_uv.data.foreach_set('uv', offsets[indices].ravel())
    color.data.foreach_set('color',np.asarray(colors,dtype='f').ravel())
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active=obj
    obj.select_set(True)
    temp=out/(name+'.tmp.fbx')
    bpy.ops.export_scene.fbx(filepath=str(temp),use_selection=True,object_types={'MESH'},
                             apply_scale_options='FBX_SCALE_NONE',mesh_smooth_type='FACE',colors_type='LINEAR',bake_anim=False)
    temp.replace(out/(name+'.fbx'))
    print(name,len(mesh.loop_triangles),len(luminous_faces),flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("out",type=Path)
    parser.add_argument("--ground",type=Path)
    parser.add_argument("--zone",type=int,choices=range(1,11))
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    out = args.out
    out.mkdir(exist_ok=True, parents=True)
    for area in ([args.zone] if args.zone else range(1,11)):
        export(area, out, args.ground or out)
