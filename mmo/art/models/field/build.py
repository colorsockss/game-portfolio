"""Blender 백그라운드 제작. 원본 부조 → 고밀도 조립 → 공용 지도 베이크 → 모서리 추출과 접촉 음영 → 게임 FBX."""
from pathlib import Path
import sys
import math
import json

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT=Path(__file__).resolve().parent
sys.dont_write_bytecode=True
sys.path.insert(0,str(ROOT))
from forms import design, SHRUBS, ROSETTES, TUFTS
from outcrops import ROCKS
from surfaces import NAMES, SIZE, ATLAS, TILE, mesh_grid, bake

DEST=ROOT.parents[1]/'environment'
model_list=design()
targets = set()
if '--loot' in sys.argv:
    targets.update(('entities/ground_item','entities/SM_GoldPile'))
if '--harvest' in sys.argv:
    targets.add('hay')
if '--market' in sys.argv:
    targets.update(('market_stand','market_stall'))
if '--shrubs' in sys.argv:
    targets.update('foliage/'+key for key in SHRUBS)
if '--rosettes' in sys.argv:
    targets.update('foliage/'+key for key in (*ROSETTES,*TUFTS))
if '--rocks' in sys.argv:
    targets.update(ROCKS)
if '--trees' in sys.argv:
    targets.update(key for key in model_list if key.startswith(('tree','entities/gather_oak','entities/gather_pine')))
if '--lodes' in sys.argv:
    targets.update(('entities/gather_copper','entities/gather_iron','entities/gather_ginseng'))
if '--herb' in sys.argv:
    targets.add('entities/gather_mugwort')
if '--rustic' in sys.argv:
    targets.update(('fence','foliage/stump','foliage/log','foliage/pebble'))
if '--wares' in sys.argv:
    targets.update(('barrel','cart','bags','cauldron','bonfire','bench'))
bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Reliefs.blend'),load_ui=False)
bpy.context.preferences.filepaths.save_version=0
fields={}
for key in NAMES:
    mesh=bpy.data.objects[key].data
    data=np.empty((SIZE,SIZE,3),'f')
    mesh.vertices.foreach_get('co',data.ravel())
    ink=np.empty((SIZE,SIZE,4),'f')
    mesh.color_attributes['Pigment'].data.foreach_get('color',ink.ravel())
    fields[key]=(data[:,:,2].copy(),ink[:,:,3].copy())

# 고밀도 조립본의 모서리 네 점은 변형하지 않는다. 이 점들이 나중에 로우폴리의 기준이 된다.
def detailed(key,patches):
    points=[]
    quads=[]
    cages=[]
    st=[]
    dress=[]
    offset=0
    for mat,(p,q,r,s),rect,*extra in patches:
        w=max((q-p).length,(s-r).length)
        h=max((s-p).length,(r-q).length)
        if w<1e-6 or h<1e-6:continue
        slot=NAMES.index(mat)
        cut=40<=slot<56
        if isinstance(rect[0],tuple):
            texcoords=rect
            a,b,c,d=0,0,1,1
        else:
            a,b,c,d=rect
            texcoords=((a,b),(c,b),(c,d),(a,d))
        nx,ny=[max(3,min(44,int(l*10)+3)) for l in (w,h)]
        if cut:nx,ny=32,int(33*(d-b))+1
        # 나무는 잎 판이 많다. 가림만 재므로 성긴 격자로 충분하다.
        if cut and extra:nx,ny=12,12
        if key=='Rotunda':nx,ny=min(nx,10),min(ny,12)
        nx+=1
        ny+=1
        u,v=np.meshgrid(np.linspace(0,1,nx,dtype='f'),np.linspace(0,1,ny,dtype='f'))
        # 아치처럼 삼각형으로 좁아지는 패치도 실제 UV에서 높이를 읽는다.
        def interpolate(axis):
            m,n,o,p=(uv[axis] for uv in texcoords)
            return (m+(n-m)*u)*(1-v)+(p+(o-p)*u)*v
        tx,ty=interpolate(0),interpolate(1)
        indices=(np.rint(ty*240).astype(int),np.rint(tx*240).astype(int))
        grid,opacity=fields[mat]
        z=grid[indices]
        amount=z*min(w/(c-a),h/(d-b),2.8)*np.minimum(1,np.minimum(u*(1-u),v*(1-v))*15)
        norm=(q-p).cross(s-p)
        if norm.length<.00001:norm=(q-p).cross(r-p)
        norm.normalize()
        p,q,r,s,n=map(lambda pt:np.asarray(pt,dtype='f'),(p,q,r,s,norm))
        u,v=u[...,None],v[...,None]
        xyz=(p+(q-p)*u)*(1-v)+(s+(r-s)*u)*v+n*amount[...,None]
        points.append(xyz.reshape(-1,3))
        ids=np.arange(nx*ny,dtype='i').reshape(ny,nx)
        idx=ids[:-1,:-1].ravel()
        if cut:
            alpha=opacity[indices].ravel()
            idx=idx[(alpha[idx]+alpha[idx+nx]+alpha[idx+1]+alpha[idx+nx+1])>=2]
        quads.append(idx[:,None]+np.array([0,1,nx+1,nx],dtype='i')+offset)
        cages.append([offset,offset+nx-1,offset+nx*ny-1,offset+nx*(ny-1)])
        st.append([((slot%8*TILE+7.5+240*uu)/ATLAS,(slot//8*TILE+7.5+240*vv)/ATLAS)
                   for uu,vv in texcoords])
        dress.append(extra[0] if extra else None)
        offset+=nx*ny
    verts=np.concatenate(points)
    faces=np.concatenate(quads)
    obj=mesh_grid(key.replace('/','_'),verts,faces)
    obj['source_patches']=len(cages)
    return obj,np.asarray(cages),st,dress


def position(i):
    return (i%8*14,(i//8)*14,0) if i<len(model_list)-1 else (46,159,0)


def simplify(obj,indices,uv,dress):
    mesh=obj.data
    verts=np.empty((len(mesh.vertices),3),'f')
    mesh.vertices.foreach_get('co',verts.ravel())
    tree=BVHTree.FromPolygons(verts.tolist(),[tuple(f.vertices) for f in mesh.polygons])
    corners=[]
    polygons=[]
    mapping=[]
    occlusion=[]
    normals=[]
    for points,st,extra in zip(verts[indices],uv,dress):
        coords=[Vector(pt) for pt in points]
        center=sum(coords,Vector())*.25
        n=(coords[1]-coords[0]).cross(coords[3]-coords[0])
        if n.length<1e-7:n=(coords[1]-coords[0]).cross(coords[2]-coords[0])
        n.normalize()
        tangent=(coords[1]-coords[0]).normalized()
        side=n.cross(tangent)
        dirs=[(n*.77+tangent*math.cos(i*math.tau/7)+side*math.sin(i*math.tau/7)).normalized() for i in range(7)]
        ids=[]
        for k,(pt,uvpair) in enumerate(zip(coords,st)):
            if any((pt-corners[i]).length<.00001 for i in ids):continue
            ids.append(len(corners))
            corners.append(pt)
            mapping.append(uvpair)
            origin=pt.lerp(center,.125)+n*.024
            hits=[tree.ray_cast(origin,d,.62)[3] for d in dirs]
            dark=sum(1.-d/.62 for d in hits if d is not None)/len(dirs)
            val=max(.45,1.-.67*dark)
            # 초록 칸은 수관의 밝기다. 셰이더가 sRGB로 옮겨진 값을 그대로 읽으므로 미리 되돌려 둔다.
            occlusion.append((val,extra[k][1]**2.2 if extra else val,val,1.))
            normals.append(extra[k][0] if extra else n)
        if len(ids)<3:raise RuntimeError(f'Degenerate face on {obj.name}')
        polygons.append(ids)
    return corners,polygons,mapping,occlusion,normals


def signed_area(points):
    return .5 * sum(p.cross(q) for p, q in zip(points, points[1:] + points[:1]))


def clipped_area(points, boundary):
    """볼록한 면의 변마다 안쪽만 남겨 두 면이 공유하는 넓이를 잰다."""
    if signed_area(boundary) < 0:
        boundary = boundary[::-1]
    for a, b in zip(boundary, boundary[1:] + boundary[:1]):
        if not points:
            break
        edge = b - a
        inside = []
        for p, q in zip(points, points[1:] + points[:1]):
            u, v = edge.cross(p - a), edge.cross(q - a)
            if u >= 0:
                inside.append(p)
            if (u >= 0) != (v >= 0):
                inside.append(p.lerp(q, u / (u - v)))
        points = inside
    return abs(signed_area(points))


def check_planes(mesh):
    """같은 평면에 포개져 깜박이는 면을 FBX 내보내기 전에 검사한다."""
    planes = {}
    for face in mesh.polygons:
        points = [mesh.vertices[i].co.copy() for i in face.vertices]
        n = face.normal.copy()
        axis = max(range(3), key=lambda i: abs(n[i]))
        if n[axis] < 0:
            n.negate()
        h = n.dot(points[0])
        if any(abs(n.dot(p) - h) > .0001 for p in points):
            continue
        key = tuple(round(v, 5) for v in (*n, h))
        flat = [(p.yz, p.xz, p.xy)[axis] for p in points]
        group = planes.setdefault(key, [])
        for previous, polygon in group:
            # 변만 닿는 경우와 부동소수점 오차를 제외한다.
            if clipped_area(flat, polygon) > .00008:
                raise RuntimeError(f"Coplanar overlap on {mesh.name}: {previous} and {face.index}")
        group.append((face.index, flat))


def export(key,geometry,i):
    p,f,st,ao,facing=geometry
    name=key.split('/')[-1]
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(p,[],f)
    mesh.update()
    check_planes(mesh)
    if key in ROCKS or key in ('hay','market_stand','market_stall'):
        # UV가 나뉜 같은 점의 기울기도 맞춘다. 깊은 틈과 날카로운 단차는 섞지 않는다.
        by_point = {}
        normals = [None]*len(mesh.vertices)
        for face in mesh.polygons:
            direction = face.normal.copy()
            for j in face.vertices:
                by_point.setdefault(tuple(mesh.vertices[j].co),[]).append((j,direction))
        for adjacent in by_point.values():
            for j,n in adjacent:
                blend = sum((v*max(.0,v.dot(n)-.56) for _,v in adjacent),Vector())
                normals[j] = n.lerp(blend.normalized(),.74).normalized()
        mesh.polygons.foreach_set("use_smooth",np.ones(len(mesh.polygons),dtype=bool))
        mesh.normals_split_custom_set_from_vertices(normals)
    if any(face.normal.angle(facing[face.vertices[0]],0)>.001 for face in mesh.polygons):
        # 휘는 줄기와 잎 덩어리처럼 노멀을 직접 정한 모델(forms.py의 limb, crown).
        mesh.polygons.foreach_set("use_smooth",np.ones(len(mesh.polygons),dtype=bool))
        mesh.normals_split_custom_set_from_vertices(facing)
    if name in SHRUBS or name in ROSETTES or name in TUFTS or name=='gather_mugwort':
        # 여러 면으로 접은 잎의 경계가 광원 아래에서 잘려 보이지 않도록 수관의 바깥 방향과 섞는다.
        normals = [None]*len(mesh.vertices)
        fruit = {}
        for face in mesh.polygons:
            direction = face.normal.copy()
            for j in face.vertices:
                n = direction
                if 5. < st[j][1]*8. < 7.:
                    x,y,z = mesh.vertices[j].co
                    outward = Vector((x*.76,y*.76,.34+z*.66)).normalized()
                    n = direction.lerp(outward,.72).normalized()
                if 3. < st[j][1]*8. < 4.:
                    fruit.setdefault(tuple(mesh.vertices[j].co),[]).append(j)
                normals[j] = n
        for ring in fruit.values():
            direction = sum((normals[j] for j in ring),Vector()).normalized()
            for j in ring:
                normals[j] = direction
        mesh.polygons.foreach_set("use_smooth",np.ones(len(mesh.polygons),dtype=bool))
        mesh.normals_split_custom_set_from_vertices(normals)
    layer=mesh.uv_layers.new(name='UVMap')
    layer.data.foreach_set('uv',np.asarray(st,dtype='f').ravel())
    pigment=mesh.color_attributes.new(name='Occlusion',domain='CORNER',type='BYTE_COLOR')
    pigment.data.foreach_set('color',np.asarray(ao,dtype='f').ravel())
    mesh.materials.append(export_slot)
    ob=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(ob)
    bpy.context.view_layer.objects.active=ob
    ob.select_set(True)
    output=(DEST.parent if key.startswith('entities/') else DEST)/(key+'.fbx')
    bpy.ops.export_scene.fbx(filepath=str(output),use_selection=True,object_types={'MESH'},mesh_smooth_type='FACE',
                             bake_anim=False,axis_forward='-Z',axis_up='Y',path_mode='STRIP',colors_type='SRGB')
    mesh.materials[0]=mat
    ob.select_set(False)
    ob.location=position(i)
    return len(mesh.loop_triangles)


def reopen(level):
    """기존 배경의 조각과 공용 텍스처는 유지하고 요청한 메시만 교체한다."""
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/f'{level}.blend'),load_ui=False)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.object.select_all(action='DESELECT')
    for key in targets:
        name=key.replace('/','_') if level=='High' else key.split('/')[-1]
        obj=bpy.data.objects.get(name)
        if obj:
            data=obj.data
            bpy.data.objects.remove(obj,do_unlink=True)
            if not data.users:
                bpy.data.meshes.remove(data)


high={}
if targets:
    reopen('High')
for i,(name,patches) in enumerate(model_list.items()):
    if targets and name not in targets:
        continue
    high[name]=detailed(name,patches)
    high[name][0].location=position(i)
    print('Sculpt',name,len(high[name][0].data.polygons),flush=True)
if not targets:
    bake(DEST/'textures')
    for name in NAMES:
        bpy.data.objects.remove(bpy.data.objects[name],do_unlink=True)
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'High.blend'),compress=True)
stats=json.loads((ROOT/'triangles.json').read_text()) if targets else {}
low={}
for name,(obj,indices,uv,dress) in high.items():
    low[name]=simplify(obj,indices,uv,dress)
    stats[name]={'high':len(obj.data.polygons)*2}
    print('Reduce',name,flush=True)
if targets:
    reopen('Low')
    mat=bpy.data.materials['Frontier']
    export_slot=bpy.data.materials.get('Surface') or bpy.data.materials.new('Surface')
else:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version=0
    export_slot=bpy.data.materials.new('Surface')
    mat=bpy.data.materials.new('Frontier')
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    links=mat.node_tree.links
    bsdf=nodes.get('Principled BSDF')
    for channel in ('BaseColor','Normal','ORME'):
        node=nodes.new('ShaderNodeTexImage')
        node.image=bpy.data.images.load(str(DEST/'textures'/f'T_Frontier_{channel}.png'))
        if channel!='BaseColor':node.image.colorspace_settings.name='Non-Color'
        if channel=='BaseColor':
            node.location=(-800,280)
            links.new(node.outputs[0],bsdf.inputs['Base Color'])
            links.new(node.outputs[1],bsdf.inputs['Alpha'])
        elif channel=='Normal':
            node.location=(-800,0)
            normal=nodes.new('ShaderNodeNormalMap')
            normal.location=(-460,0)
            links.new(node.outputs[0],normal.inputs['Color'])
            links.new(normal.outputs[0],bsdf.inputs['Normal'])
        else:
            node.location=(-800,-340)
            split=nodes.new('ShaderNodeSeparateColor')
            split.location=(-460,-340)
            links.new(node.outputs[0],split.inputs[0])
            links.new(split.outputs[1],bsdf.inputs['Roughness'])
            links.new(split.outputs[2],bsdf.inputs['Metallic'])
for name,data in low.items():
    stats[name]['low']=export(name,data,list(model_list).index(name))
    if stats[name]['high']<=stats[name]['low']:raise RuntimeError(name)
for im in bpy.data.images:
    if im.filepath and not im.packed_file:im.pack()
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Low.blend'),compress=True)
stats={key:stats[key] for key in model_list}
temp=ROOT/'triangles.tmp'
temp.write_text(json.dumps(stats,indent=2)+'\n')
temp.replace(ROOT/'triangles.json')
print('Finished',len(stats),sum(s['high'] for s in stats.values()),sum(s['low'] for s in stats.values()))
