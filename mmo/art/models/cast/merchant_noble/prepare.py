"""복사한 Noble Man의 UV와 복장을 유지하고 상인 전용 애니메이션에 맞춘다."""
from pathlib import Path
import os, sys
import bpy
import numpy as np
from mathutils import Vector

sys.dont_write_bytecode=True
root=Path(__file__).resolve().parent
args=sys.argv[sys.argv.index('--')+1:]
out=Path(args[0]).resolve()
out.mkdir(parents=True,exist_ok=False)
source=root/'source'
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

fbx=next(source.glob('*.fbx'))
bpy.ops.import_scene.fbx(filepath=str(fbx),use_anim=False)
game=next(o for o in sc.objects if o.type=='MESH')
activate(game)
game.modifiers.clear()
game.parent=None
game.name='Low_Merchant'
game.data.name='Merchant_LOD0'
for obj in list(sc.objects):
    if obj!=game:bpy.data.objects.remove(obj,do_unlink=True)
game.data.materials.clear()
original=mesh_check(game.data)
game['source_triangles']=original
game['source_asset']=fbx.name
game.scale=(2.56,)*3
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
for p in game.data.polygons:p.use_smooth=True

def pixels(tag):
    im=bpy.data.images.load(str(next(source.glob('*.fbm/*_'+tag+'.jpg'))),check_existing=False)
    im.colorspace_settings.name='Non-Color'
    assert im.size[:]==(size,size)
    data=np.empty(size*size*4,'f')
    im.pixels.foreach_get(data)
    bpy.data.images.remove(im)
    return data.reshape(size,size,4)[...,:3].copy()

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

# 합본의 색 번짐을 피하려고 거칠기와 금속성은 개별 흑백 맵에서 가져온다.
orm=np.stack([np.ones((size,size),'f'),pixels('roughness')[...,0],pixels('metallic')[...,0]],axis=-1)
orm[...,0]=occlusion()
color=add_texture('BaseColor',pixels('basecolor'))
normal=add_texture('Normal',pixels('normal'))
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

shot('Original')
# 얼굴과 손, UV 경계는 접힘 비용을 높여 보호한다.
# 제공된 FBX의 뒤판 가장자리를 메우고, 바깥에서 안감이 보이는 두 삼각형의 방향을 바로잡는다.
def mend(mesh):
    import bmesh
    bm=bmesh.new()
    bm.from_mesh(mesh)
    uv=bm.loops.layers.uv.active
    bm.faces.ensure_lookup_table()
    bm.verts.ensure_lookup_table()
    # 두 면이 이웃 면과 포개져 생긴 틈을 원래 정점 여섯 개 안에서 다시 잇는다.
    assert {v.index for v in bm.faces[433].verts}=={3766,3770,3672}
    assert {v.index for v in bm.faces[437].verts}=={3712,3766,3665}
    bmesh.ops.delete(bm,geom=[bm.faces[433],bm.faces[437]],context='FACES_ONLY')
    faces=[bm.faces.new([bm.verts[i] for i in ids]) for ids in [(3770,3766,3726),(3726,3766,3712)]]
    for face in faces:
        face.normal_update()
        if face.normal.y<0:face.normal_flip()
        face.smooth=True
        for loop in face.loops:
            x,y,z=loop.vert.co/2.56
            loop[uv].uv=(.58-(x+.04)*.38,.592+(z-.515)*.4)
    for face in bm.faces:
        if {v.index for v in face.verts} in ({171,270,2708},{171,2708,2805}):
            if face.normal.x<0:face.normal_flip()
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
mend(game.data)

head_count=sum(v.co.z>2.56*.8346 for v in game.data.vertices)
target=6386
if original>target:
    group=game.vertex_groups.new(name='Simplify')
    uv={}
    seam=set()
    for l in game.data.loops:
        i=l.vertex_index
        t=tuple(game.data.uv_layers.active.data[l.index].uv)
        if uv.setdefault(i,t)!=t:seam.add(i)
    for v in game.data.vertices:
        x,y,z=v.co/2.56
        protected=z>.835 or (.408<z<.531 and abs(x)>.116) or (abs(x)<.023 and z>.55)
        group.add([v.index],0. if protected else (.06 if v.index in seam else 1.),'REPLACE')
    mod=game.modifiers.new('Budget','DECIMATE')
    mod.ratio=(target+.2)/len(game.data.loop_triangles)
    mod.use_collapse_triangulate=True
    mod.vertex_group=group.name
    mod.vertex_group_factor=30
    bpy.ops.object.modifier_apply(modifier=mod.name)
    game.vertex_groups.remove(game.vertex_groups['Simplify'])
# 옷자락 양옆과 뒤의 일부 면이 회색 바탕을 가리킨다. 같은 원단의 안쪽으로 UV를 옮긴다.
def repair_coat(mesh):
    tex=pixels('basecolor')
    layer=mesh.uv_layers.active.data
    used=0
    for face in mesh.polygons:
        x,y,z=face.center/2.56
        if not (.222<z<.547 and (abs(x)>.092 or y>.059)):continue
        if z<.294 and abs(x)<.116:continue
        if z>.422 and x>.128:continue
        if x<-.11 and z>.42:continue
        if abs(x)<.091 and y<0:continue
        if y<-.049:continue
        ids=face.loop_indices
        a=np.array([layer[j].uv[:] for j in ids])
        probes=np.vstack([a.mean(0),(a+a.mean(0))*.5,.85*a+.15*a.mean(0),.45*(a+np.roll(a,1,0))+.1*a.mean(0)])
        rgb=tex[(probes[:,1]*size).astype(int),(probes[:,0]*size).astype(int)]
        blank=(np.ptp(rgb,axis=1)<.077)|(rgb.max(1)<.128)
        if not ((.092<x<.129 and .382<z<.54 and -.022<y<.034)
                or (x>.092 and -.026<y<.031 and z<.54 and blank.sum()>=1)
                or (y>.058 and abs(x)<.076 and .32<z<.52 and blank.sum()>=1)
                or blank.sum()>=5):continue
        world=np.array([mesh.vertices[j].co[:] for j in face.vertices])/2.56
        u=world[:,1] if abs(face.normal.x)>abs(face.normal.y) else world[:,0]
        v=world[:,2]
        # 2K 원단 중 단색 배경이 섞이지 않은 다마스크 무늬를 쓴다.
        replacement=np.column_stack([.58+.186*(u-u.mean()),.592+.189*(v-v.mean())])
        if np.linalg.det(replacement[1:]-replacement[0])<0:
            replacement[:,0]=1.16-replacement[:,0]
        if abs(np.linalg.det(replacement[1:]-replacement[0]))<1e-7:continue
        for j,point in zip(ids,replacement):layer[j].uv=point
        used+=1
    print('Remapped coat triangles',used)
    mesh.update()
repair_coat(game.data)

count=mesh_check(game.data)
assert target-10<=count<=target
print("Head",head_count,sum(v.co.z>2.56*.8346 for v in game.data.vertices))
assert sum(v.co.z>2.56*.8346 for v in game.data.vertices)==head_count
shot('Reduced')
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

def weights(v):
    x,y,z=v.co/2.56
    side='.L' if x>0 else '.R'
    # 원본 스킨으로 팔과 소매를 분리하고 손가락은 기존 손 뼈로 통합한다.
    source={game.vertex_groups[g.group].name:g.weight for g in v.groups}
    sleeve=sum(w for k,w in source.items() if k.startswith(('upperarm','lowerarm','hand','thumb','index','middle','ring','pinky')))
    if sleeve>.4 and z>.398 and abs(x)>.076:
        elbow=smooth((.695-z)/.083)
        wrist=smooth((.543-z)/.045)
        arm_weight=smooth((.799-z)/.101)*smooth((sleeve-.4)/.45)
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
    shin=smooth((.277-z)/.105)
    stride=smooth((.452-z)/.225)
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
