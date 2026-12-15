"""Tripo 원본에서 게임용 메시와 재질을 만들고 기존 동작으로 검사한다."""
from pathlib import Path
import os,sys,json
import bmesh,bpy
import numpy as np
from mathutils import Vector,Matrix

sys.dont_write_bytecode=True
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root))
import relics
args=sys.argv[sys.argv.index('--')+1:]
out=Path(args[0]).resolve()
role=args[1]
src=Path(args[2]).resolve() if len(args)>2 and not args[2].startswith('--') else root/'source'
preview='--original' in args
out.mkdir(parents=True,exist_ok=False)
pack_root=Path(os.environ.get('MMO_ART_SOURCE',Path.home()/'.cache/mmo-art-sources'))
# 팩의 대기 자세 기준 높이와 원본 애니메이션 파일
rigs={
    'Keeper':('character-pack','Worker_Male',2.56),
    'Guard':('character-pack','Knight_Male',2.76),
    'Crafter':('character-pack','Viking_Male',2.55),
    'QuestGiver':('character-pack','Wizard',2.84),
    'Goblin':('character-pack','Goblin_Male',2.54),
    'GoblinArcher':('character-pack','Goblin_Female',2.54),
    'Orc':('ultimate-monsters','Orc',2.55),
    'Skeleton':('monster-pack','Skeleton',4.27),
    'Troll':('cute-monsters','Cyclops',1.76),
    'StoneGiant':('cute-monsters','Yeti',1.83),
    'Boar':('ultimate-animals','Bull',4.95),
    'Wolf':('ultimate-animals','Wolf',2.82),
    'Slime':('monster-pack','Slime',1.97),
    'Mushroom':('ultimate-monsters','Mushnub',2.94),
}
folder,stem,height=rigs[role]
pack=next((pack_root/folder).rglob(stem+'.fbx'))
glb=src/(role+'.glb')
beast=role in ('Boar','Wolf')
giant=role in ('Troll','StoneGiant')
size=2048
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
    span=extent if extent is not None else max(height,depth if angle else width)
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
    bpy.ops.object.camera_add(location=focus+Vector((np.sin(angle),-np.cos(angle),.06))*span*2)
    sc.camera=c=bpy.context.object
    aim(c)
    c.data.type='ORTHO'
    c.data.ortho_scale=span*1.14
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
# GLB는 정면을 +X로 내보낸다. 게임에서 쓰는 정면은 블렌더 -Y이다.
angle=-np.pi/2
high.data.transform(Matrix.Rotation(angle,4,'Z'))
points=np.array([v.co[:] for v in high.data.vertices])
lo,hi=points.min(0),points.max(0)
center=(lo+hi)/2
center[2]=lo[2]
scale=height/(hi[2]-lo[2])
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
if preview:
    print('Preview complete')
    sys.exit(0)
game=high.copy()
game.data=high.data.copy()
sc.collection.objects.link(game)
game.name='Low_'+role
game.data.name=role+'_LOD0'
game.data.materials.clear()
game['source_triangles']=original
game['source_asset']=glb.name
activate(game)
bm=bmesh.new()
bm.from_mesh(game.data)
bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=1e-6)
bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
bm.to_mesh(game.data)
bm.free()
if game.data.has_custom_normals:bpy.ops.mesh.customdata_custom_splitnormals_clear()
# 삼각형은 단순화 입력값이다. 최종 예산은 장비를 합친 언리얼 LOD 0 정점 수로 검사한다.
limit={"Boar":5210,"Skeleton":5940,"StoneGiant":6030}.get(role,6386)
target=6380 if role in ("Guard","Crafter") else limit
group=game.vertex_groups.new(name='Budget')
for v in game.data.vertices:
    x,y,z=v.co/height
    if beast:
        fine=y < -.24*depth/height or z<.16
    elif role in ('Mushroom','Slime'):
        fine=y<0 and .21<z<.68
    else:
        fine=z>.78 or (.26<z<.52 and abs(x)>.31*width/height)
    group.add([v.index],.28 if fine else 1.,'REPLACE')
mod=game.modifiers.new('Budget','DECIMATE')
mod.use_collapse_triangulate=True
mod.vertex_group=group.name
mod.vertex_group_factor=2.85 if role=='Orc' else 3.
tris=len(game.data.loop_triangles)
for n in range(6):
    mod.ratio=(target+.2)/tris
    bpy.context.view_layer.update()
    result=game.evaluated_get(bpy.context.evaluated_depsgraph_get())
    actual=len(result.data.loop_triangles)
    if actual<=limit:break
    target-=actual-limit
bpy.ops.object.modifier_apply(modifier=mod.name)
game.vertex_groups.clear()
def detach(mesh,side,inner,outer,low,top,back):
    # 장갑이 옷에 붙은 경우 두 부위 사이에서 가장 좁은 연결부를 찾는다.
    from collections import deque,defaultdict
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bm.verts.ensure_lookup_table()
    verts={v.index:v for v in bm.verts if v.co.z<height*top}
    graph=defaultdict(dict)
    start,end=-1,-2
    for i,v in verts.items():
        x,y,z=v.co/height
        for e in v.link_edges:
            j=e.other_vert(v).index
            if j in verts:graph[i][j]=1
        if side*x>outer and z>low+.02 and y<back:
            graph[start][i]=1000
            graph[i][start]=0
        if side*x<inner or z<low or y>back:
            graph[i][end]=1000
            graph[end][i]=0
    for flow in range(200):
        queue=deque([start])
        parent={start:None}
        while queue and end not in parent:
            i=queue.popleft()
            for j,c in graph[i].items():
                if c and j not in parent:
                    parent[j]=i
                    queue.append(j)
        if end not in parent:break
        i=end
        while i!=start:
            j=parent[i]
            graph[j][i]-=1
            graph[i][j]+=1
            i=j
    selected={v for i,v in verts.items() if i in parent}
    bridge=[e for e in bm.edges if all(v.index in verts for v in e.verts) and sum(v in selected for v in e.verts)==1]
    print('Bridge',side,flow,len(selected),len(bridge),flush=True)
    if bridge:
        assert flow<100
        rings=set()
        for e in bridge:
            for f in e.link_faces:
                rings.update(t for t in f.edges if not t in bridge)
        bmesh.ops.delete(bm,geom=bridge,context='EDGES')
        for hand in (True,False):
            boundary=[e for e in rings if e.is_valid and e.is_boundary and (e.verts[0] in selected)==hand]
            # 오목한 경계는 가운데 정점을 넣어 막고 기존 삼각형과 겹치지 않게 한다.
            while boundary:
                ring=[boundary.pop()]
                vertices=set(ring[0].verts)
                for _ in range(len(boundary)):
                    add=[e for e in boundary if any(v in vertices for v in e.verts)]
                    if not add:break
                    for e in add:
                        ring.append(e)
                        boundary.remove(e)
                        vertices.update(e.verts)
                center=sum((v.co for v in vertices),Vector())/len(vertices)
                center.x+=side*(.001 if hand else -.001)*height
                middle=bm.verts.new(center)
                for e in ring:
                    loop=e.link_loops[0]
                    f=bm.faces.new((loop.link_loop_next.vert,loop.vert,middle))
                    f.smooth=True
        openings=[e for e in bm.edges if e.is_boundary]
        if openings:
            caps=bmesh.ops.holes_fill(bm,edges=openings,sides=8)['faces']
            bmesh.ops.triangulate(bm,faces=caps)
        for v in selected:
            if v.is_valid:v.co.x+=side*height*.008*smooth_offset(v.co.z/height,top)
        bm.normal_update()
        bm.to_mesh(mesh)
        mesh.update()
    bm.free()

def smooth_offset(z,top):
    return min(1,max(0,(top-z)/.12))

if role=='Guard':
    detach(game.data,1,.117,.176,.331,.564,.085)
if role=='Crafter':
    detach(game.data,1,.174,.248,.298,.545,.055)

# 장갑과 옷의 경계를 막을 때 생길 수 있는 겹친 면을 FBX 내보내기 전에 제거한다.
game.data.validate()
bm=bmesh.new()
bm.from_mesh(game.data)
print('Boundary',sum(e.is_boundary for e in bm.edges))
bm.free()
game.data.update()
for p in game.data.polygons:p.use_smooth=True
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=np.radians(62),island_margin=.0022,margin_method='FRACTION',area_weight=.25)
bpy.ops.object.mode_set(mode='OBJECT')
def repair(mesh):
    for step in range(6):
        mesh.calc_tangents()
        invalid={l.index//3 for l in mesh.loops if l.tangent.length<.98}
        mesh.free_tangents()
        if not invalid:break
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
assert limit-36<=count<=limit and original>count
# 기존 캐릭터의 재질 슬롯 이름을 유지해 다시 가져올 때 슬롯 중복을 막는다.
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

    im=bpy.data.images.new('AO',width=size,height=size,alpha=False,float_buffer=True)
    im.colorspace_settings.name='Non-Color'
    tx=nodes.new('ShaderNodeTexImage')
    tx.image=im
    nodes.active=tx
    sc.cycles.samples=24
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
def play(action,t):
    ad=arm.animation_data_create()
    ad.action=action
    ad.action_slot=action.slots[0]
    sc.frame_set(round(action.frame_range[0]+t*(action.frame_range[1]-action.frame_range[0])))
    bpy.context.view_layer.update()

def smooth(x):
    t=min(1,max(0,x))
    return t*t*(3-2*t)

def arm_mask(coords,edges):
    # 팔꿈치 아래의 연결 성분을 찾는다. 손가락과 옷의 간격은 폭으로 구분하기 어렵다.
    mask=np.zeros(len(coords))
    span=width/height
    for sign in (-1,1):
        found=False
        for z in np.arange(.66,.385,-.0125):
            adj={i:[] for i,(x,y,h) in enumerate(coords) if h<z}
            for a,b in edges:
                if a in adj and b in adj:
                    adj[a].append(b)
                    adj[b].append(a)
            while adj:
                todo=[next(iter(adj))]
                part=set()
                while todo:
                    j=todo.pop()
                    if j in adj:
                        part.add(j)
                        todo.extend(adj.pop(j))
                ids=list(part)
                q=coords[ids]
                low=q[:,2].min()
                if (len(ids)>18 and .165<low<.47 and z-low>.105 and
                        q[:,0].mean()*sign>.27*span and q[:,2].max()>z-.055):
                    mask[ids]=1
                    found=True
                    print('Hand',sign,round(z,3),len(part),round(low,3))
                    break
            if found:break
        cutoff=z if found else .36
        for i,(x,y,h) in enumerate(coords):
            if x*sign<0 or h>=.825:continue
            sx=abs(x)/span
            inner={'Keeper':.307,'Crafter':.301,'Guard':.29,'QuestGiver':.31,'Goblin':.232,
                   'GoblinArcher':.272,'Orc':.27,'Skeleton':.251}[role]
            if h>=cutoff:
                mask[i]=smooth((sx-inner+.02)/.079)*smooth((.809-h)/.112)
                if role in ('Keeper','GoblinArcher'):
                    mask[i]*=1-smooth((y-.018)/.099)
    return mask

# 각 골격의 관절 이름과 정규화한 높이를 기준으로 부위별 영향을 만든다.
def blend(name,other,amount):
    return {name:1-amount,other:amount}

def region(x,y,z,sleeve):
    side='.L' if x>0 else '.R'
    x=abs(x)
    span=width/height
    if role=='Slime':
        return blend('Body','Neck',smooth((z-.23)/.4)) if z<.63 else blend('Neck','Head',smooth((z-.63)/.22))
    if role=='Mushroom':
        if z<.32:return blend('Body','Head',smooth((z-.08)/.24))
        if z<.66:return blend('Head','Head2',smooth((z-.34)/.29))
        return blend('Head2','Head3',smooth((z-.66)/.18))
    if beast:
        rear=y>0
        t=y*height/depth
        if role=='Boar':
            # 낮게 내려온 코와 엄니를 앞발에서 분리하고 꼬리 끝이 뒷발에 끌리지 않게 한다.
            if t<-.247:
                return blend('Neck2','Head',smooth((-.247-t)/.09))
            if t>.37 or (t>.315 and z>.50):
                return blend('Back','Tail1',smooth((t-.315)/.11))
        elif role=='Wolf':
            # 길게 내려오는 꼬리 끝과 배의 털에 다리뼈가 섞이지 않게 한다.
            if t>.31 or (t>.265 and z>.44 and x<.086):
                tail=.34*smooth((t-.265)/.105)
                tip=smooth((.61-z)/.39)
                return {'Back':1-tail,'Tail1':tail*(1-tip),'Tail2':tail*tip}
            if abs(t)<.112 and z>.30:
                return blend('Torso3','Back',smooth((t+.13)/.27))
        if t<-.245 and z>.35:
            return blend('Neck2','Head',smooth((-.245-t)/.115))
        spine='Back' if rear else 'Torso3'
        if z<.55:
            upper=('BackUpperLeg' if rear else 'FrontUpperLeg')+side
            lower=('BackLowerLeg' if rear else 'FrontLowerLeg')+side
            if z<.37:return blend(lower,upper,smooth((z-.21)/.15))
            return blend(upper,spine,smooth((z-.38)/.17))
        if t<-.13:return blend('Torso3','Neck2',smooth((-.13-t)/.115))
        return blend('Torso3','Back',smooth((t+.13)/.27))
    skeleton=role=='Skeleton'
    skirt=role=='QuestGiver'
    torso='Torso'
    # 안내인의 소매와 망토는 하나로 연결되어 있다. 천이 손에 끌려가지 않게 손과
    # 소매 앞쪽에만 팔의 움직임을 작게 더하고 등과 옆자락은 몸통을 따르게 한다.
    if skirt and .10<z<.80:
        body=smooth((z-.28)/.32)
        lift=.19*smooth((x-.085)/.075)*smooth((z-.28)/.116)*smooth((.78-z)/.20)*(1-smooth((y+.117)/.081))
        if z>.29:
            return {'Hips':(1-body)*(1-lift),'Torso':body*(1-lift),'LowerArm'+side:lift}
        shin=smooth((.29-z)/.19)
        return blend('Hips','LowerLeg'+side,shin)
    if sleeve>.001:
        if skeleton:
            prefix='R.' if side=='.L' else 'L.'
            upper,lower=prefix+'UpperLeg.001',prefix+'DownLeg.001'
            hand=lower
        else:
            upper,lower='UpperArm'+side,'LowerArm'+side
            hand=lower if role=='Orc' else 'Fist'+side
        elbow=smooth((.661-z)/.099)
        wrist=0 if hand==lower else smooth((.504-z)/.073)
        a={torso:1-sleeve,upper:sleeve*(1-elbow),lower:sleeve*(elbow-wrist)}
        if hand!=lower:a[hand]=sleeve*wrist
        return a
    if z>.76:
        return blend('Torso','Neck',smooth((z-.76)/.064)) if z<.824 else blend('Neck','Head',smooth((z-.824)/.052))
    if z>.45:
        if skeleton:return blend('Hips','Torso',smooth((z-.45)/.18))
        return blend('Hips','Abdomen',smooth((z-.45)/.099)) if z<.55 else blend('Abdomen',torso,smooth((z-.55)/.102))
    if skeleton:
        prefix='R.' if side=='.L' else 'L.'
        upper,lower=prefix+'UpperLeg',prefix+'DownLeg'
        foot=lower
    else:
        upper,lower,foot='UpperLeg'+side,'LowerLeg'+side,'Foot'+side
    shin=smooth((.285-z)/.117)
    stride=smooth((.45-z)/.138)
    if role in ("Keeper","Crafter","Guard"):stride=smooth((.41-z)/.157)
    if skirt:
        share=.5+.35*smooth(x/.11)
        other='.L' if side=='.R' else '.R'
        return {'Hips':1-stride,upper:stride*(1-shin)*share,'UpperLeg'+other:stride*(1-shin)*(1-share),lower:shin}
    if z>.29:return blend('Hips',upper,stride)
    if z<.099 and foot!=lower:return blend(lower,foot,smooth((.099-z)/.067))
    return blend(upper,lower,shin)

def skin(coords):
    keys=[bone.name for bone in arm.data.bones]
    values=np.zeros((len(coords),len(keys)))
    edges=np.array([e.vertices[:] for e in game.data.edges])
    arms=arm_mask(coords,edges) if not (beast or giant or role in ('Mushroom','Slime')) else np.zeros(len(coords))
    for i,pos in enumerate(coords):
        for k,w in region(*pos,arms[i]).items():
            values[i,keys.index(k)]=w
    # 인접 정점 가중치를 완화하고 게임 메시의 정점당 영향 수를 4개로 제한한다.
    a,b=np.concatenate([edges,edges[:,::-1]]).T
    divisor=np.maximum(1,np.bincount(a,minlength=len(coords)))[:,None]
    for _ in range(6):
        adjacent=np.zeros_like(values)
        np.add.at(adjacent,a,values[b])
        values=.48*values+.52*adjacent/divisor
    if role=='Skeleton':
        import skeleton_arm
        skeleton_arm.bind(coords,arms,keys,values)
    result=[]
    for row in values:
        best=np.argsort(-row)[:4]
        picked={keys[i]:float(row[i]) for i in best if row[i]>.005}
        result.append({k:w/sum(picked.values()) for k,w in picked.items()})
    return result

if giant:
    import giants
    d=game.data
    coords=np.array([v.co[:] for v in d.vertices])
    actions=giants.build(role,game,arm,height)
    if role=='Troll':
        # 기존 손 가중치에 맞춰 손가락을 말고 손등의 법선도 함께 갱신한다.
        assign=[{game.vertex_groups[g.group].name:g.weight for g in v.groups} for v in d.vertices]
        hand_normals=relics.grasp(role,coords,assign,height)
        normals=np.array([n.vector for n in d.corner_normals])
        indices=np.array([l.vertex_index for l in d.loops])
        d.vertices.foreach_set('co',coords.astype('f').ravel())
        d.update()
        d.normals_split_custom_set(np.einsum('nij,nj->ni',hand_normals[indices],normals).tolist())
        bpy.context.view_layer.update()
else:
    actions={a.name.split('|')[-1]:a for a in bpy.data.actions if a.slots}
    play(next(a for k,a in actions.items() if k.endswith('Idle')),.38)
    # 대기 자세에서 원본 실루엣이 정확히 복원되도록 각 정점의 혼합 변환을 역산한다.
    # 해골처럼 골격 원점과 메시 원점이 다른 경우도 같은 월드 좌표계에서 계산한다.
    world=arm.matrix_world.copy()
    bones={b.name:np.array(world@b.matrix@b.bone.matrix_local.inverted()@world.inverted(),dtype='d') for b in arm.pose.bones}
    coords=np.array([v.co[:] for v in game.data.vertices])
    assign=skin(coords/height)
    if role=='GoblinArcher':
        import archer
        hand_normals=archer.grasp(coords,assign,height)
    elif role in relics.RIG:
        hand_normals=relics.grasp(role,coords,assign,height)
    game.vertex_groups.clear()
    groups={k:game.vertex_groups.new(name=k) for k in sorted(set().union(*assign))}
    transforms=np.array([sum(w*bones[k] for k,w in row.items()) for row in assign])
    d=game.data
    normals=np.array([n.vector for n in d.corner_normals])
    indices=np.array([l.vertex_index for l in d.loops])
    for v,row,matrix in zip(d.vertices,assign,transforms):
        assert abs(sum(row.values())-1)<1e-5 and len(row)<=4
        v.co=np.linalg.solve(matrix,np.r_[coords[v.index],1])[:3]
        for k,w in row.items():groups[k].add([v.index],w,'REPLACE')
    d.update()
    if role=='GoblinArcher' or role in relics.RIG:
        normals=np.einsum('nij,nj->ni',hand_normals[indices],normals)
    normals=np.einsum('ni,nij->nj',normals,transforms[indices,:3,:3])
    normals/=np.maximum(np.linalg.norm(normals,axis=1,keepdims=True),1e-9)
    d.normals_split_custom_set(normals.tolist())
    game.parent=arm
    game.matrix_parent_inverse=world.inverted()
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
equipment=None
if role=='GoblinArcher':
    equipment=archer.equip(arm,height,out)
elif role in relics.RIG:
    equipment=relics.equip(role,arm,height,out)
if equipment:
    assert mesh_check(equipment.data)>0
    print('Gear bounds',role,min(v.co.z for v in equipment.data.vertices),max(v.co.z for v in equipment.data.vertices))
    assert min(v.co.z for v in d.vertices)<=min(v.co.z for v in equipment.data.vertices)
    assert max(v.co.z for v in d.vertices)>=max(v.co.z for v in equipment.data.vertices)
shot('Front')
shot('Side',np.pi/2)
shot('Back',np.pi)
shot('Hero',.58)
import monster_motion
custom = role in monster_motion.CLIPS
if custom:
    actions = monster_motion.build(role,arm,game,height,coords)
walk=next(a for k,a in actions.items() if k.endswith(('Walk','Running')))
attack=next(a for k,a in actions.items() if k=={'GoblinArcher':'Shoot_OneHanded','Slime':'Slime_Attack',
    'Skeleton':'Skeleton_Attack','Troll':'Bite_InPlace','StoneGiant':'Bite_InPlace','Mushroom':'Bite_Front',
    'Wolf':'Attack','Boar':'Attack_Headbutt'}.get(role,'Punch'))
for key,action in [('Move',walk),('Act',attack)]:
    if custom and key=='Act':
        play(action,9/action.frame_range[1])
    elif giant and key=='Act':
        play(action,(12 if role=='StoneGiant' else 9)/action.frame_range[1])
    else:
        play(action,.41)
    pos=evaluated()
    shot(key,.74,(pos.min(0)+pos.max(0))/2,max(height,np.ptp(pos,axis=0).max()))
    if beast or giant:
        shot(key+'Side',np.pi/2,(pos.min(0)+pos.max(0))/2,max(height,np.ptp(pos,axis=0).max()))
frames=0
for key,action in actions.items():
    play(action,0)
    for frame in range(int(action.frame_range[0]),int(action.frame_range[1])+1):
        sc.frame_set(frame)
        pos=evaluated()
        assert np.isfinite(pos).all() and np.max(abs(pos))<height*6,(key,frame)
        if equipment:
            prop=equipment.evaluated_get(bpy.context.evaluated_depsgraph_get())
            points=np.array([v.co[:] for v in prop.data.vertices])/height
            assert np.isfinite(points).all() and np.max(abs(points))<3
            if role in relics.RIG:
                # 사망도 바닥을 검사하되, 쓰러진 자세를 유지하므로 반복 경계는 검사하지 않는다.
                assert points[:,2].min()>0,(role,key,frame)
                if frame==int(action.frame_range[0]):
                    first=points
                if key!='Death' and frame==int(action.frame_range[1]):
                    assert np.max(abs(points-first))<.001,(role,key)
        frames+=1
print('Motion checks',role,len(actions),frames)
arm.animation_data_clear()
for bone in arm.pose.bones:bone.matrix_basis.identity()
if folder=='character-pack':arm.data.bones['Body'].name='Body1'
if not (giant or custom):
    for act in list(bpy.data.actions):bpy.data.actions.remove(act)
bpy.context.view_layer.update()
sc.name=role+' LOD0'
sc.render.filepath='//'+role+'.png'
activate(game)
arm.select_set(True)
assert len(sc.objects)==(3 if equipment else 2)
repair(game.data)
if role=='Orc':
    # 등 쪽 옷 주름의 한 모서리는 FBX 반올림 뒤 접선이 사라져 해당 면의 노멀을 쓴다.
    mesh=game.data
    i=6797
    assert mesh.loops[i].vertex_index==1149
    custom=[n.vector[:] for n in mesh.corner_normals]
    custom[i]=mesh.polygons[i//3].normal[:]
    mesh.normals_split_custom_set(custom)
    mesh.update()
assert mesh_check(game.data)==count
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            view=area.spaces.active
            view.overlay.show_overlays=False
            view.shading.type='MATERIAL'
            view.region_3d.view_distance=height*1.7
            view.region_3d.view_location=(0,0,height*.5)
            view.region_3d.view_perspective='ORTHO'
            view.region_3d.view_rotation=Vector((-.21,1,-.05)).to_track_quat('-Z','Y')
bpy.ops.outliner.orphans_purge(do_recursive=True)
assert all(n.image.packed_file for n in nodes if n.type=='TEX_IMAGE')
bpy.ops.wm.save_as_mainfile(filepath=str(out/(role+'.blend')),compress=True,relative_remap=False)
print('Verified',role,original,count,'triangles',len(arm.data.bones),'bones')
