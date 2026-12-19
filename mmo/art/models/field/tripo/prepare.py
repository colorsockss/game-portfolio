"""Tripo P2 건물의 UV와 PBR을 유지하고 HD 건물과 소품은 게임용 사본에 재질을 굽는다. Blender 5.3에서 실행한다."""
from pathlib import Path
import json
import sys
import bmesh
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from relief import refine
import bpy
import numpy as np
from mathutils import Vector, Matrix

root=Path(__file__).resolve().parent
args=sys.argv[sys.argv.index('--')+1:]
role=args[0]
# 정면 폭, 깊이, 높이(m). 처마까지 서버의 점유 칸 안에 두고 문은 진입로 중앙을 향한다.
building=json.loads((root/'buildings.json').read_text()).get(role)
if building:
    name,limit=building['mesh'],building['budget']
    front,side,tall=building['size']
    size=2048
else:
    name,limit,size={
        'well':('SM_FieldWell',4900,2048),
        'log':('SM_FieldLog',760,1024),
        'rock':('SM_FieldCrag',1250,1024),
    }[role]
hd_source=building and building.get('hdSource')
glb=root/hd_source if hd_source else root/('p2' if building else 'source')/(role+'.glb')
out=Path(args[1]).resolve()/name
out.mkdir(parents=True,exist_ok=True)
preview='--original' in args
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
sc=bpy.context.scene
sc.render.engine='CYCLES'
sc.world=bpy.data.worlds.new('Studio')
sc.world.color=(.36,.36,.36)
sc.cycles.use_denoising=True
sc.cycles.samples=6
sc.cycles.max_bounces=4

def activate(obj):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj

def mesh_check(mesh):
    mesh.calc_loop_triangles()
    assert len(mesh.uv_layers)==1
    mesh.calc_tangents()
    uv=np.array([t.uv for t in mesh.uv_layers[0].data])
    i,j,k=uv[np.array([t.loops for t in mesh.loop_triangles])].transpose(1,0,2)
    a,b=j-i,k-i
    area=abs(a[:,0]*b[:,1]-a[:,1]*b[:,0])*.5
    print('Mesh',len(mesh.vertices),len(mesh.loop_triangles),'UV',area.sum(),area.min(),'zero',sum(area<1e-12),'tangents',min(l.tangent.length for l in mesh.loops))
    assert np.isfinite(uv).all() and all(p.area>0 for p in mesh.polygons)
    assert area.min()>1e-12 and min(l.tangent.length for l in mesh.loops)>.98
    mesh.free_tangents()
    return len(mesh.loop_triangles)

def shot(label,angle=0,center=None,extent=None):
    if '--review' not in args and not preview:return
    temp=[]
    span=extent if extent is not None else max(height,depth,width)
    focus=Vector(center if center is not None else (0,0,height*.5))
    def aim(o):
        o.rotation_euler=(focus-o.location).to_track_quat('-Z','Y').to_euler()
        temp.append(o)
    for pos,power,radius in [((-2.5,-3.8,4.3),350,3),((3,-2,2.6),180,2.7),((1.3,1.8,3.7),280,2.4)]:
        factor=span/2.56
        bpy.ops.object.light_add(type='AREA',location=focus+Vector(pos)*factor-Vector((0,0,span*.45)))
        light=bpy.context.object
        light.data.energy=power*factor**2
        light.data.size=radius*factor
        aim(light)
    bpy.ops.object.camera_add(location=focus+Vector((np.sin(angle),-np.cos(angle),.92))*span*2)
    sc.camera=c=bpy.context.object
    aim(c)
    c.data.type='ORTHO'
    c.data.ortho_scale=span*1.29
    sc.render.resolution_x=sc.render.resolution_y=800
    sc.render.resolution_percentage=100
    sc.render.filepath=str(out/(label+'.png'))
    bpy.ops.render.render(write_still=True)
    for obj in temp:bpy.data.objects.remove(obj,do_unlink=True)
    activate(game)

bpy.ops.import_scene.gltf(filepath=str(glb))
high,=[o for o in sc.objects if o.type=='MESH']
activate(high)
world=high.matrix_world.copy()
high.parent=None
high.matrix_world=world
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
# 출입구를 블렌더 -Y로 맞춘다. 필드 소품의 기본 정면은 +X이다.
rotation=building['rotation'] if building else -90
high.data.transform(Matrix.Rotation(np.radians(rotation),4,'Z'))
if not building and role!='well':
    # 길쭉한 바위와 통나무의 긴 축은 언리얼의 가로(Y)와 맞춘다.
    coords=np.array([v.co[:] for v in high.data.vertices])
    long_axis=np.linalg.eigh(np.cov(coords[:,:2].T))[1][:,-1]
    angle=np.pi/2-np.arctan2(long_axis[1],long_axis[0])
    high.data.transform(Matrix.Rotation(angle,4,'Z'))
if role=='log':
    # 부러진 가지가 아닌 양 끝 줄기의 아래쪽을 이어 지면에 눕힌다.
    coords=np.array([v.co[:] for v in high.data.vertices])
    y=coords[:,1]
    ends=[coords[y<np.quantile(y,.12)],coords[y>np.quantile(y,.88)]]
    a,b=[part[np.argmin(part[:,2])] for part in ends]
    high.data.transform(Matrix.Rotation(-np.arctan2(b[2]-a[2],b[1]-a[1]),4,'X'))
if role=='rock':
    # 가로 4m, 세로 3m인 충돌 칸 안에서 높이와 깊이를 정한다.
    coords=np.array([v.co[:] for v in high.data.vertices])
    x,y,z=coords.max(0)-coords.min(0)
    high.data.transform(Matrix.Diagonal((min(1.,.74*y/x),1.,min(1.,.66*y/z),1.)))
if hd_source:
    points=np.empty((len(high.data.vertices),3),np.float32)
    high.data.vertices.foreach_get('co',points.ravel())
else:
    points=np.array([v.co[:] for v in high.data.vertices])
lo,hi=points.min(0),points.max(0)
center=(lo+hi)/2
center[2]=lo[2]
scale=2.56/max(hi-lo)
height=(hi[2]-lo[2])*scale
high.location=-Vector(center)*scale
high.scale=(scale,)*3
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
width,depth,_=(hi-lo)*scale
original=len(high.data.loop_triangles)
print('Source',role,original,width,depth,height,flush=True)
game=high
shot('Original')
shot('OriginalSide',np.pi/2)
shot('OriginalBack',np.pi)
if building and preview:shot('OriginalLeft',-np.pi/2)
if preview:
    print('Preview complete')
    raise SystemExit(0)
game=high.copy()
game.data=high.data.copy()
sc.collection.objects.link(game)
game.name='Low_'+role
game.data.name=role+'_LOD0'
game.data.materials.clear()
game['source_triangles']=original
game['source_asset']=glb.name
activate(game)
if building:
    import runpy
    entry=runpy.run_path(str(root/'steps.py'))
    reference=entry['source_treads'](high,building,width,depth,height) if role=='belfry' and hd_source else None
if building and not hd_source:
    # 원본을 정규 좌표로 옮겨 해당 건물에 한정된 수정만 적용한다.
    stretch=Matrix.Diagonal((width,depth,height,1.))
    game.data.transform(Matrix.Translation((0,.5,0))@stretch.inverted())
    for loop in game.data.uv_layers.active.data:
        loop.uv.y=entry['rows']/size+loop.uv.y*(1.-entry['rows']/size)
    entry['mend'](game,role)
    game.data.transform(stretch@Matrix.Translation((0,-.5,0)))
    game.data.update()
else:
    if role=='log':
        # 나무껍질이 속살과 수백 개의 작은 구멍을 이루므로 외곽만 다시 표본화한다.
        game.data.remesh_voxel_size=.013
        bpy.ops.object.voxel_remesh()
    if hd_source or not building:
        # 정점 병합과 감축 전에 게임용 사본에서만 원본의 UV와 분할 법선을 비운다.
        while game.data.uv_layers:game.data.uv_layers.remove(game.data.uv_layers[0])
        if game.data.has_custom_normals:bpy.ops.mesh.customdata_custom_splitnormals_clear()
    bm=bmesh.new()
    bm.from_mesh(game.data)
    bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=1e-6)
    if not building:
        # 잘게 분리된 껍질과 자갈은 베이크에만 쓰고 게임 메시의 윤곽에 면을 배분한다.
        unseen=set(bm.verts)
        discard=[]
        while unseen:
            island=[unseen.pop()]
            for v in island:
                for edge in v.link_edges:
                    other=edge.other_vert(v)
                    if other in unseen:
                        island.append(other)
                        unseen.remove(other)
            bounds=np.array([v.co[:] for v in island])
            if np.ptp(bounds,axis=0).max() < (.048 if role=='well' else .115):
                discard.extend(island)
        bmesh.ops.delete(bm,geom=discard,context='VERTS')
    bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
    bm.to_mesh(game.data)
    bm.free()
    if game.data.has_custom_normals:bpy.ops.mesh.customdata_custom_splitnormals_clear()
    mod=game.modifiers.new('Budget','DECIMATE')
    mod.use_collapse_triangulate=True
    tris=len(game.data.loop_triangles)
    if hd_source:
        # 500만 면에 가까운 원본을 중복 평가하지 않고 상한에 약간의 여유를 둔다.
        mod.ratio=(limit-32)/tris
    else:
        target=limit
        for n in range(6):
            mod.ratio=(target+.2)/tris
            bpy.context.view_layer.update()
            result=game.evaluated_get(bpy.context.evaluated_depsgraph_get())
            actual=len(result.data.loop_triangles)
            if actual<=limit:break
            target-=actual-limit
    bpy.ops.object.modifier_apply(modifier=mod.name)
    game.data.validate()
    bm=bmesh.new()
    bm.from_mesh(game.data)
    if role=='belfry' and hd_source:
        # 종탑 처마에 겹쳐 남은 1cm 미만의 조각만 병합한다. 입구와 종은 건드리지 않는다.
        rim={v for e in bm.edges if not e.is_manifold for v in e.verts if .74*height<v.co.z<.78*height}
        if rim:
            bmesh.ops.remove_doubles(bm,verts=list(rim),dist=height*.0011)
            bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
            bm.to_mesh(game.data)
        assert not any(e.is_boundary for e in bm.edges)
    if role=='hall' and hd_source:
        # 감축 후 다른 면과 정점을 공유하지 않는 1cm 미만의 삼각형만 제거한다.
        scale_to_m=front/width
        isolated=[v for f in bm.faces if all(len(v.link_faces)==1 for v in f.verts)
                  and max(e.calc_length() for e in f.edges)*scale_to_m<.01 for v in f.verts]
        if isolated:
            bmesh.ops.delete(bm,geom=isolated,context='VERTS')
            bm.to_mesh(game.data)
        assert all(e.is_manifold for e in bm.edges)
    print('Boundary',sum(e.is_boundary for e in bm.edges))
    bm.free()
    game.data.update()
    for p in game.data.polygons:p.use_smooth=True
    if hd_source or not building:game.data.uv_layers.new(name='UVMap')
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=np.radians(70 if hd_source else 62),
        island_margin=.002 if hd_source else .0022,margin_method='FRACTION',area_weight=.25)
    bpy.ops.object.mode_set(mode='OBJECT')
    if hd_source:entry['repair_uv'](game.data)
    if role=='well':
        # 수면용 UV를 별도 재질 없이 아틀라스 아래쪽에 확보한다.
        for v in game.data.uv_layers.active.data:
            v.uv.y=.09+v.uv.y*.91

def repair(mesh):
    for step in range(6):
        mesh.calc_tangents()
        invalid={l.index//3 for l in mesh.loops if l.tangent.length<.98}
        mesh.free_tangents()
        if not invalid:break
        if building:
            # 이음매의 양자화된 법선이 접선과 겹친 면만 기하 법선을 복원한다.
            normals=[v.vector[:] for v in mesh.corner_normals]
            for index in invalid:
                p=mesh.polygons[index]
                for n in p.loop_indices:normals[n]=p.normal[:]
            mesh.normals_split_custom_set(normals)
            mesh.update()
            if step==0:continue
        bm=bmesh.new()
        bm.from_mesh(mesh)
        bm.faces.ensure_lookup_table()
        verts={v for i in invalid for v in bm.faces[i].verts}
        for v in verts:
            others=[e.other_vert(v).co for e in v.link_edges]
            move=sum(others,Vector())/len(others)-v.co
            v.co+=move.normalized()*min(height*.00016,move.length*.09)
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()
repair(game.data)
count=mesh_check(game.data)
assert 0<count<=limit,(count,limit)
# 소품과 건물 모두 같은 재질 슬롯을 쓴다.
mat=bpy.data.materials.new('FieldProp')
mat.use_nodes=True
game.data.materials.append(mat)
nodes=mat.node_tree.nodes
link=mat.node_tree.links.new
shader=nodes.get('Principled BSDF')
def add_texture(name,rgb):
    im=bpy.data.images.new(name,width=size,height=size,alpha=False)
    im.colorspace_settings.name='Non-Color'
    a=np.ones((size,size,4),'f')
    a[...,:3]=rgb
    im.pixels.foreach_set(a.ravel())
    im.update()
    path=out/(name+'.png')
    im.filepath_raw=str(path)
    im.file_format='PNG'
    im.save()
    bpy.data.images.remove(im)
    im=bpy.data.images.load(str(path),check_existing=False)
    if name!='BaseColor':im.colorspace_settings.name='Non-Color'
    im.pack()
    im.filepath='//'+path.name
    tx=nodes.new('ShaderNodeTexImage')
    tx.image=im
    return tx

def occlusion():

    im=bpy.data.images.new('AO',width=size,height=size,alpha=False,float_buffer=True)
    im.colorspace_settings.name='Non-Color'
    tx=nodes.new('ShaderNodeTexImage')
    tx.image=im
    nodes.active=tx
    sc.cycles.samples=12
    sc.world.light_settings.distance=.065*height
    bpy.ops.object.bake(type='AO',use_clear=True,margin=4,margin_type='EXTEND')
    a=np.empty(size*size*4,'f')
    im.pixels.foreach_get(a)
    nodes.remove(tx)
    bpy.data.images.remove(im)
    sc.cycles.samples=14
    ao=a.reshape(size,size,4)[...,0]
    print('AO',np.percentile(ao,[10,50,90]))
    assert ao.max()>.8
    return .25+.75*np.sqrt(np.clip(ao,0,1))

# 새 UV에 원본 재질과 접선 공간 노멀을 투영한다.
def project(kind,tex=None,cage=.017):
    activate(game)
    high.select_set(True)
    sc.cycles.samples=1
    im=bpy.data.images.new('Projection',width=size,height=size,alpha=False,float_buffer=True)
    im.colorspace_settings.name='Non-Color'
    tx=nodes.new('ShaderNodeTexImage')
    tx.image=im
    nodes.active=tx
    if tex:
        emit=src.nodes.new('ShaderNodeEmission')
        src.links.new(tex.outputs[0],emit.inputs[0])
        src.links.new(emit.outputs[0],output.inputs[0])
    bpy.ops.object.bake(type=kind,use_clear=True,margin=5,margin_type='EXTEND',
                        use_selected_to_active=True,cage_extrusion=cage*height/2.56,max_ray_distance=cage*height)
    a=np.empty(size*size*4,'f')
    im.pixels.foreach_get(a)
    nodes.remove(tx)
    bpy.data.images.remove(im)
    if tex:
        src.nodes.remove(emit)
        src.links.new(bsdf.outputs[0],output.inputs[0])
    rgb=a.reshape(size,size,4)[...,:3].copy()
    print(kind,np.percentile(rgb,[20,50,90],axis=(0,1)),flush=True)
    return rgb

src=high.data.materials[0].node_tree
bsdf=next(n for n in src.nodes if n.type=='BSDF_PRINCIPLED')
output=next(n for n in src.nodes if n.type=='OUTPUT_MATERIAL')
albedo=bsdf.inputs['Base Color'].links[0].from_node
rm=bsdf.inputs['Roughness'].links[0].from_node.inputs[0].links[0].from_node
assert rm.type==albedo.type=='TEX_IMAGE'
if building and not hd_source:
    # 생성한 원본의 PBR을 그대로 읽는다. 복구한 부분만 아래쪽 띠를 사용한다.
    def source_map(image):
        assert tuple(image.size)==(size,size)
        image.colorspace_settings.name='Non-Color'
        pixels=np.empty((size,size,4),'f')
        image.pixels.foreach_get(pixels.ravel())
        start=entry['rows']
        y=np.clip((np.arange(size-start)+.5)*size/(size-start)-.5,0,size-1)
        low=y.astype(int)
        t=(y-low)[:,None,None]
        rgb=np.empty((size,size,3),'f')
        rgb[start:]=pixels[low,:,:3]*(1-t)+pixels[np.minimum(low+1,size-1),:,:3]*t
        return rgb
    base=source_map(albedo.image)
    orm=source_map(rm.image)
    tangent=source_map(bsdf.inputs['Normal'].links[0].from_node.inputs['Color'].links[0].from_node.image)
    albedo.image.colorspace_settings.name='sRGB'
    entry['surfaces'](role,base,orm,tangent)
else:
    albedo.image.colorspace_settings.name='Non-Color'
    base=project('EMIT',albedo)
    orm=project('EMIT',rm)
    tangent=project('NORMAL')
    # 틈새가 깊어서 광선이 빗나간 픽셀만 더 넓은 범위에서 다시 굽는다.
    distance=.043 if hd_source else .055
    wide=project('EMIT',rm,distance)
    missing=(orm[...,0]<.01)&(wide[...,0]>.5)
    print('Extra projection hits',missing.sum())
    orm[missing]=wide[missing]
    if np.any(missing):
        base[missing]=project('EMIT',albedo,distance)[missing]
        tangent[missing]=project('NORMAL',cage=distance)[missing]
    # 얇은 면의 반대편을 향한 법선이 검은 얼룩을 만들지 않도록 기울기를 제한한다.
    xy=tangent[...,:2]*2-1
    length=np.linalg.norm(xy,axis=2,keepdims=True)
    xy*=np.minimum(1.,.66/np.maximum(length,1e-6))
    tangent[...,:2]=.5+.5*xy
    tangent[...,2]=.5+.5*np.sqrt(1.-np.sum(xy*xy,axis=2))
high.hide_render=True
high.hide_set(True)
activate(game)
orm[...,0]=occlusion()
if role=='manor' and not hd_source:
    details=runpy.run_path(str(root/'manor.py'))
    scale=Matrix.Diagonal((width,depth,height,1.))
    game.data.transform(scale.inverted())
    details['detail'](game.data,base,orm,tangent)
    game.data.transform(scale)
    game.data.update()
    repair(game.data)
    count=mesh_check(game.data)
    assert count<=limit
if role=='well':
    # 수면은 안쪽 돌벽을 살짝 파고든다. 가운데부터 낮은 물결을 굽는다.
    ring=32
    bm=bmesh.new()
    bm.from_mesh(game.data)
    uv=bm.loops.layers.uv.active
    verts=[bm.verts.new((.68*np.cos(t),.68*np.sin(t),.42)) for t in np.arange(ring)*np.pi*2/ring]
    center=bm.verts.new((0.,0.,.42))
    for i in range(ring):
        face=bm.faces.new((center,verts[i-1],verts[i]))
        for loop in face.loops:
            v=loop.vert.co
            loop[uv].uv=(.5+.05*v.x,.045+.05*v.y)
    bm.normal_update()
    bm.to_mesh(game.data)
    bm.free()
    game.data.update()
    repair(game.data)
    count=mesh_check(game.data)
    rows=int(size*.085)
    y,x=np.mgrid[:rows,:size]/size
    x,y=x-.5,y-.045
    radius=np.hypot(x,y)
    wave=np.sin(730*radius+np.sin(290*x))*.075
    base[:rows]=np.array((.075,.19,.205))*(1.04+wave[...,None])
    orm[:rows]=(.72,.16,.0)
    tangent[:rows]=np.dstack((.5+wave*x/(radius+.001),.5+wave*y/(radius+.001),np.sqrt(1.-4.*wave**2)*.5+.5))
sc.cycles.samples=7
color=add_texture('BaseColor',base)
normal=add_texture('Normal',tangent)
mixed=add_texture('ORM',orm)
color.location=(-930,410)
normal.location=(-930,50)
mixed.location=(-930,-310)
link(color.outputs[0],shader.inputs['Base Color'])
mapnode=nodes.new('ShaderNodeNormalMap')
mapnode.location=(-510,50)
link(normal.outputs[0],mapnode.inputs[1])
link(mapnode.outputs[0],shader.inputs['Normal'])
split=nodes.new('ShaderNodeSeparateColor')
split.location=(-510,-310)
link(mixed.outputs[0],split.inputs[0])
link(split.outputs[1],shader.inputs['Roughness'])
link(split.outputs[2],shader.inputs['Metallic'])


game.name=name
activate(game)
shot('Game',np.pi/7)
# 내보낼 때만 긴 축을 정해진 크기로 맞춘다. 원점은 바닥 중앙에 둔다.
pts=np.array([v.co[:] for v in game.data.vertices])
lo,hi=pts.min(0),pts.max(0)
center=(lo+hi)*.5
center[2]=lo[2]
if building:
    # FBX를 읽는 언리얼에서 로컬 -X가 출입구, Y가 가로 방향이다.
    factors=np.array((front,side,tall))/(hi-lo)
    if building.get('uniformScale'):
        # 점유 영역에 맞추되 입면과 측면의 비율을 바꾸지 않는다.
        factors[:]=min(factors[:2])
        assert np.allclose((hi-lo)*factors,building['size'],rtol=0,atol=.005),name
    model=Matrix.Rotation(-np.pi/2,4,'Z')@Matrix.Diagonal((*factors,1.))
else:
    span={'well':2.,'log':2.4,'rock':3.92}[role]
    factors=span/max((hi-lo)[:2])
    model=Matrix.Scale(factors,4)
for o in (high,game):
    o.data.transform(model@Matrix.Translation(-Vector(center)))
    o.data.update()
# 최종 미터 단위로 변환하면 가느다란 삼각형의 탄젠트 정밀도가 달라진다.
repair(game.data)
refine(game.data, name)
assert mesh_check(game.data)==count
if building:
    entry['verify'](game.data,building,reference)
print('Result',name,original,count,(hi-lo)*factors,flush=True)
bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,object_types={'MESH'},
    apply_scale_options='FBX_SCALE_NONE',mesh_smooth_type='FACE',bake_anim=False,path_mode='STRIP',use_tspace=True)
if hd_source:
    # 원본은 별도 GLB로 보관해 게임용 블렌더 파일의 크기를 줄인다.
    bpy.data.objects.remove(high,do_unlink=True)
bpy.ops.wm.save_as_mainfile(filepath=str(out/(name+'.blend')),compress=True)
