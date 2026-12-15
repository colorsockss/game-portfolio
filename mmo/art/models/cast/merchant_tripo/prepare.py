"""상인 3면도에서 생성한 Tripo GLB를 게임용 상인으로 변환한다."""
from pathlib import Path
import hashlib, os, sys
import bpy
import numpy as np
from mathutils import Vector

sys.dont_write_bytecode=True
root=Path(__file__).resolve().parent
args=sys.argv[sys.argv.index('--')+1:]
out=Path(args[0]).resolve()
out.mkdir(parents=True,exist_ok=False)
quick='--preview' in args
size=2048
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
sc=bpy.context.scene
sc.render.engine='CYCLES'
sc.world=bpy.data.worlds.new('Studio')
sc.world.color=(.36,.36,.36)
sc.cycles.use_denoising=True
sc.cycles.samples=5 if quick else 14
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

def shot(label,angle=0,focus=(0,0,1.28),scale=2.79,wh=(700,1220)):
    if '--review' not in args:return
    temp=[]
    def aim(o):
        o.rotation_euler=(Vector(focus)-o.location).to_track_quat('-Z','Y').to_euler()
        temp.append(o)
    for pos,power,radius in [((-2.5,-3.8,4.3),390,3),((3,-2,2.6),194,2.7),((1.3,1.8,3.7),300,2.4)]:
        bpy.ops.object.light_add(type='AREA',location=pos)
        light=bpy.context.object
        light.data.energy=power
        light.data.size=radius
        aim(light)
    bpy.ops.object.camera_add(location=Vector(focus)+Vector((5*np.sin(angle),-5*np.cos(angle),0)))
    sc.camera=c=bpy.context.object
    aim(c)
    c.data.type='ORTHO'
    c.data.ortho_scale=scale
    sc.render.resolution_x,sc.render.resolution_y=wh
    sc.render.resolution_percentage=100
    sc.render.filepath=str(out/(label+'.png'))
    bpy.ops.render.render(write_still=True)
    for obj in temp:bpy.data.objects.remove(obj,do_unlink=True)
    activate(game)

glb=root/'Merchant.glb'
# 이 GLB의 축과 손가락 삼각형에 맞춘 변환이므로 다른 원본에 적용하지 않는다.
assert hashlib.sha256(glb.read_bytes()).hexdigest()=='38c3bea8b5ad8720260cbfc8cd3f8180861abaa1a6e2ee08c3879eea200d54e0'
bpy.ops.import_scene.gltf(filepath=str(glb))
high,=[o for o in sc.objects if o.type=='MESH']
activate(high)
# 내보낸 상인의 시선은 +X이며 게임의 정면은 블렌더 -Y이다.
from mathutils import Matrix
world=high.matrix_world.copy()
high.parent=None
high.matrix_world=world
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
turn=Matrix(((0,1,0,0),(-1,0,0,0),(0,0,1,0),(0,0,0,1)))
points=np.array([v.co[:] for v in high.data.vertices])
lo,hi=points.min(0),points.max(0)
center=(lo+hi)/2
center[2]=lo[2]
scale=2.56/(hi[2]-lo[2])
high.location=-Vector(center)*scale
high.scale=(scale,)*3
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
original=len(high.data.loop_triangles)
game=high.copy()
game.data=high.data.copy()
sc.collection.objects.link(game)
game.name='Low_Merchant'
game.data.name='Merchant_LOD0'
game.data.materials.clear()
game['source_triangles']=original
game['source_asset']=glb.name
activate(game)
# GLB의 UV 절개부에서 중복된 정점을 다시 잇고 면을 줄인다.
import bmesh
bm=bmesh.new()
bm.from_mesh(game.data)
bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=1e-6)
bm.to_mesh(game.data)
bm.free()
if game.data.has_custom_normals:bpy.ops.mesh.customdata_custom_splitnormals_clear()
target=6386
group=game.vertex_groups.new(name='Budget')
for v in game.data.vertices:
    x,y,z=v.co/2.56
    fine=z>.84 or (.42<z<.53 and abs(y)>.109)
    group.add([v.index],.11 if fine else 1.,'REPLACE')
mod=game.modifiers.new('Budget','DECIMATE')
mod.ratio=(target+.25)/len(game.data.loop_triangles)
mod.use_collapse_triangulate=True
mod.vertex_group=group.name
mod.vertex_group_factor=4.0
bpy.ops.object.modifier_apply(modifier=mod.name)
game.vertex_groups.clear()
for p in game.data.polygons:p.use_smooth=True
print('Decimated',original,len(game.data.loop_triangles),flush=True)
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=np.radians(62),island_margin=.002,margin_method='FRACTION',area_weight=.25)
bpy.ops.object.mode_set(mode='OBJECT')
for obj in (high,game):
    obj.data.transform(turn)
    obj.data.update()
# 긴 삼각형에서 접선이 사라지는 경우 해당 면의 꼭짓점만 이웃 쪽으로 살짝 완화한다.
for step in range(4):
    game.data.calc_tangents()
    invalid={l.index//3 for l in game.data.loops if l.tangent.length<.98}
    game.data.free_tangents()
    # 오른쪽 화면의 손가락 주름은 바인드 자세로 회전할 때 접선이 퇴화한다.
    if step==0:
        assert game.data.polygons[6039].center.z<1.25
        invalid.add(6039)
    if not invalid:break
    print('Tangent repair',invalid)
    bm=bmesh.new()
    bm.from_mesh(game.data)
    bm.faces.ensure_lookup_table()
    verts={v for i in invalid for v in bm.faces[i].verts}
    for v in verts:
        others=[e.other_vert(v).co for e in v.link_edges]
        move=sum(others,Vector())/len(others)-v.co
        v.co+=move.normalized()*min(.0003,move.length*.08)
    bm.to_mesh(game.data)
    bm.free()
    game.data.update()
low=game
low.hide_render=True
game=high
shot('Original')
shot('OriginalSide',np.pi/2)
shot('OriginalBack',np.pi)
shot('OriginalFace',.29,(0,0,2.21),.956,(780,780))
game=low
game.hide_render=False
activate(game)
count=mesh_check(game.data)
assert count==target,count
# 기존 상인의 재질 슬롯 이름을 유지해 다시 가져올 때 슬롯 중복을 막는다.
mat=bpy.data.materials.new('Raiment')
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
    if quick:return 1.
    im=bpy.data.images.new('AO',width=size,height=size,alpha=False,float_buffer=True)
    im.colorspace_settings.name='Non-Color'
    tx=nodes.new('ShaderNodeTexImage')
    tx.image=im
    nodes.active=tx
    sc.cycles.samples=24
    sc.world.light_settings.distance=.16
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
                        use_selected_to_active=True,cage_extrusion=cage,max_ray_distance=cage*2.5)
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
albedo.image.colorspace_settings.name='Non-Color'
base=project('EMIT',albedo)
orm=project('EMIT',rm)
tangent=project('NORMAL')
# 옷 주름이 깊어서 광선이 빗나간 픽셀만 더 넓은 범위에서 다시 굽는다.
wide=project('EMIT',rm,.055)
missing=(orm[...,0]<.01)&(wide[...,0]>.5)
print('Extra projection hits',missing.sum())
orm[missing]=wide[missing]
base[missing]=project('EMIT',albedo,.055)[missing]
tangent[missing]=project('NORMAL',cage=.055)[missing]
# 접힌 옷감의 반대편을 향한 법선이 검은 얼룩을 만들지 않도록 기울기를 제한한다.
xy=tangent[...,:2]*2-1
length=np.linalg.norm(xy,axis=2,keepdims=True)
xy*=np.minimum(1.,.66/np.maximum(length,1e-6))
tangent[...,:2]=.5+.5*xy
tangent[...,2]=.5+.5*np.sqrt(1.-np.sum(xy*xy,axis=2))
bpy.data.objects.remove(high,do_unlink=True)
activate(game)
orm[...,0]=occlusion()
sc.cycles.samples=5 if quick else 14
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

# 상용 장면과 분리한 원본 팩에서 골격 및 점검할 클립만 남긴다.
pack=next((Path(os.environ.get('MMO_ART_SOURCE',Path.home()/'.cache/mmo-art-sources'))/'character-pack').rglob('OldClassy_Male.fbx'))
prev=set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=str(pack),use_anim=True)
added=set(bpy.data.objects)-prev
arm=next(o for o in added if o.type=='ARMATURE')
for ob in added:
    if ob!=arm:bpy.data.objects.remove(ob,do_unlink=True)
arm.animation_data_clear()
for b in arm.pose.bones:b.matrix_basis.identity()
arm.data.display_type='STICK'
bpy.context.view_layer.update()
# 상인 전용 골격의 팔 길이와 어깨 위치를 기존 클립의 회전축에 맞춘다.
bpy.context.view_layer.objects.active=arm
arm.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
bones=arm.data.edit_bones
for sign,side in ((1,'.L'),(-1,'.R')):
    chain=[bones[k+side] for k in ('UpperArm','LowerArm','Fist')]+[bones['Fist'+side+'_end']]
    axes=[b.vector.normalized() for b in chain]
    pivot=Vector((sign*.274,-.004,1.958))
    shoulder=bones['Shoulder'+side]
    shoulder.translate(pivot-shoulder.tail)
    for b,axis,length in zip(chain,axes,(.358,.279,.225,.225)):
        b.use_connect=False
        b.head=pivot
        b.tail=pivot+axis*length
        pivot=b.tail.copy()
bpy.ops.object.mode_set(mode='OBJECT')
bpy.context.view_layer.update()

def play(action,t):
    ad=arm.animation_data_create()
    ad.action=action
    ad.action_slot=action.slots[0]
    sc.frame_set(round(action.frame_range[0]+t*(action.frame_range[1]-action.frame_range[0])))
    bpy.context.view_layer.update()

def smooth(x):
    t=min(1,max(0,x))
    return t*t*(3-2*t)

def regions(z):
    adj={v.index:[] for v in game.data.vertices if v.co.z<z*2.56}
    for e in game.data.edges:
        i,j=e.vertices
        if i in adj and j in adj:adj[i].append(j);adj[j].append(i)
    while adj:
        stack=[next(iter(adj))]
        group=set()
        while stack:
            i=stack.pop()
            if i not in adj:continue
            group.add(i)
            stack.extend(adj.pop(i))
        yield group

# 손과 옷자락의 거리가 가까워도 팔뚝에 연결된 부분만 손목을 따라간다.
sleeves=set()
for part in regions(.641):
    if min(game.data.vertices[i].co.z for i in part)>2.56*.4:
        sleeves.update(part)
assert 600<len(sleeves)<730

def weights(v):
    x,y,z=v.co/2.56
    side='.L' if x>0 else '.R'
    if v.index in sleeves or (.641<=z<.8 and abs(x)>.082):
        elbow=smooth((.686-z)/.078)
        wrist=smooth((.54-z)/.05)
        arm_weight=1 if v.index in sleeves else smooth((.784-z)/.104)*smooth((abs(x)-.082)/.038)
        return {'Torso':1-arm_weight,'UpperArm'+side:arm_weight*(1-elbow),
                'LowerArm'+side:arm_weight*(elbow-wrist),'Fist'+side:arm_weight*wrist}
    if z>.806:
        a=smooth((z-.806)/.041)
        b=smooth((z-.837)/.036)
        return {'Torso':1-a,'Neck':a*(1-b),'Head':a*b}
    if z>.47:
        a=smooth((z-.47)/.115)
        b=smooth((z-.585)/.121)
        return {'Hips':1-a,'Abdomen':a-b,'Torso':b}
    # 소스는 옷단과 바지가 연결된 한 장의 메시라 무릎과 옷자락이 함께 굽도록 한다.
    heel=smooth((.084-z)/.05)
    shin=smooth((.248-z)/.066)
    stride=smooth((.452-z)/.225)*(1-.15*smooth((z-.19)/.052))
    outside=smooth((abs(x)-.002)/.061)
    share=.5+.5*outside
    other='.R' if side=='.L' else '.L'
    leg=stride*(1-shin)
    return {'Hips':(1-stride)*(1-shin),'UpperLeg'+side:leg*share,
            'UpperLeg'+other:leg*(1-share),'LowerLeg'+side:shin-heel,'Foot'+side:heel}

actions={a.name.split('|')[-1]:a for a in bpy.data.actions if a.slots}
play(actions['Idle'],.38)
# 대기 자세에서 원본 실루엣이 정확히 복원되도록 각 정점의 혼합 변환을 역산한다.
bones={b.name:np.array(b.matrix@b.bone.matrix_local.inverted(),dtype='d') for b in arm.pose.bones}
coords=np.array([v.co[:] for v in game.data.vertices])
assign=[{k:w for k,w in weights(v).items() if w>1e-7} for v in game.data.vertices]
game.vertex_groups.clear()
groups={k:game.vertex_groups.new(name=k) for k in sorted(set().union(*assign))}
transforms=np.array([sum(w*bones[k] for k,w in row.items()) for row in assign])
d=game.data
normals=np.array([n.vector for n in d.corner_normals])
indices=np.array([l.vertex_index for l in d.loops])
for v,row,matrix in zip(d.vertices,assign,transforms):
    assert abs(sum(row.values())-1)<1e-5 and len(row)<=4
    v.co=np.linalg.solve(matrix,np.r_[v.co[:],1])[:3]
    for k,w in row.items():groups[k].add([v.index],w,'REPLACE')
d.update()
normals=np.einsum('ni,nij->nj',normals,transforms[indices,:3,:3])
normals/=np.maximum(np.linalg.norm(normals,axis=1,keepdims=True),1e-9)
d.normals_split_custom_set(normals.tolist())
game.parent=arm
game.modifiers.new('Rig','ARMATURE').object=arm
bpy.context.view_layer.update()
def evaluated():
    obj=game.evaluated_get(bpy.context.evaluated_depsgraph_get())
    a=np.empty(3*len(d.vertices),'f')
    obj.data.vertices.foreach_get('co',a)
    return a.reshape(-1,3)
delta=abs(evaluated()-coords).max()
print('Idle delta',delta)
assert delta<.0001
shot('Front')
shot('Side',np.pi/2)
shot('Other',-np.pi/2)
shot('Back',np.pi)
shot('Hero',.5)
shot('Face',.29,(0,0,2.21),.956,(780,780))
for key in ('Walk','PickUp','SitDown'):
    play(actions[key],.38)
    pos=evaluated()
    shot(key,.72,(pos.min(0)+pos.max(0))/2,3.05,(940,1190))
arm.animation_data_clear()
for bone in arm.pose.bones:bone.matrix_basis.identity()
bpy.context.view_layer.update()
shot('Bind',0,(0,0,1.28),2.97,(960,960))

# 원본 팩의 모든 동작에서 메시 좌표가 유효한지 확인한다.
frames=0
for name,action in actions.items():
    play(action,0)
    for frame in range(int(action.frame_range[0]),int(action.frame_range[1])+1):
        sc.frame_set(frame)
        pos=evaluated()
        assert np.isfinite(pos).all() and np.max(abs(pos))<8,(name,frame)
        frames+=1
print('Motion checks',len(actions),frames)
assert len(actions)==11 and frames==406
arm.animation_data_clear()
for bone in arm.pose.bones:bone.matrix_basis.identity()
arm.data.bones['Body'].name='Body1'
for act in list(bpy.data.actions):bpy.data.actions.remove(act)
bpy.context.view_layer.update()
sc.name='Merchant LOD0'
sc.render.filepath='//Merchant.png'
activate(game)
arm.select_set(True)
assert len(arm.data.bones)==32
assert len(sc.objects)==2
assert mesh_check(game.data)==count
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            view=area.spaces.active
            view.overlay.show_overlays=False
            view.shading.type='MATERIAL'
            view.region_3d.view_distance=4.24
            view.region_3d.view_location=(0,0,1.28)
            view.region_3d.view_perspective='ORTHO'
            view.region_3d.view_rotation=Vector((-.21,1,-.05)).to_track_quat('-Z','Y')
bpy.ops.outliner.orphans_purge(do_recursive=True)
assert all(n.image.packed_file for n in nodes if n.type=='TEX_IMAGE')
if not quick:
    bpy.ops.wm.save_as_mainfile(filepath=str(out/'Merchant.blend'),compress=True,relative_remap=False)
print('Verified',original,count,'triangles')
