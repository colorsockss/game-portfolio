"""몬스터 장비용 UV, 색상·노멀·ORM과 단일 골격에 바인딩한 장비 메시."""
import math
import bmesh
import bpy
import numpy as np
from mathutils import Vector as V, Matrix


def stock(palette):
    # 목재, 황동, 청록 보석, 가죽, 빛줄기, 뿔 장식을 한 장에 모은다.
    n = 256
    y, x = np.mgrid[:n, :n] / n
    band = (6*y).astype(int)
    v = y*6-band
    metal = palette is not None
    if palette is None:
        palette = np.array([(92,49,34), (235,167,76), (37,208,184),
                        (72,40,30), (168,247,223), (231,206,149)])/255
    else:
        palette = np.array(palette)/255
    grain = np.sin(81*x+2*np.sin(12*v)+.6*np.sin(178*x))
    edge = np.abs(v-.5)>.35
    pattern = np.cos(8*math.pi*x+4*np.sin(v*math.tau))
    wrap = np.cos(2*math.pi*(v*9+x))
    shade = .94+.055*grain+.04*pattern+.018*np.random.default_rng(31).normal(size=x.shape)
    shade += np.where(band==3,.24*wrap,0)
    shade -= np.where((band==1)&(np.abs(pattern)<.23)&~edge,.42,0)
    rgb = np.where(((band==0)&edge)[...,None],palette[1],palette[band])*shade[...,None]
    orm = np.stack([np.minimum(1,shade+.06),np.choose(band,[.57,.34,.2,.76,.33,.48]),
                    np.choose(band,[.05,.79,.36,.04,.1,.06])],axis=-1)
    if metal:
        # 띠 하나가 한 가지 재질이다. 고른 원색이면 장난감 블록으로 보이므로 때, 닳은 모서리, 녹을 재질마다 달리 얹는다.
        def cloud(seed, cells):
            # 이음매 없는 값 노이즈. cells는 가로와 세로의 칸 수다.
            field = np.random.default_rng(seed).random(cells[::-1])
            gx, gy = x*cells[0], y*cells[1]
            ix, iy = gx.astype(int), gy.astype(int)
            fx, fy = (t*t*(3-2*t) for t in (gx-ix, gy-iy))
            at = lambda dx, dy: field[(iy+dy)%cells[1], (ix+dx)%cells[0]]
            return (at(0,0)*(1-fx)+at(1,0)*fx)*(1-fy)+(at(0,1)*(1-fx)+at(1,1)*fx)*fy
        grime = .5*cloud(1,(8,18))+.3*cloud(2,(20,42))+.2*cloud(3,(52,96))
        streak = .6*cloud(4,(6,84))+.4*cloud(5,(14,150))
        rim = np.clip((np.abs(v-.5)-.30)/.16,0,1)**1.5
        scratch = (np.abs(np.sin(47*x+7*v+np.sin(x*15)))<.05)*(cloud(6,(24,24))>.55)
        # 첫 띠가 갈색이면 쇠가 아니라 나무다(트롤의 곤봉). 쇠로 두면 하늘을 거울처럼 비춰 플라스틱으로 보인다.
        timber = (band==0)&bool(palette[0][0]-palette[0][2] > .08)
        groove = (band==0)&(np.abs(v-.5)>.27)&~timber
        alloy, gem, hide, bone = np.isin(band,(0,1,5))&~timber, band==2, band==3, band==4
        shade = np.choose(band,[.86,.72,0,0,0,.78])+.55*(grime-.5)+.06*grain
        shade = np.where(alloy,shade+.50*rim*(.35+grime)-.16*scratch+.10*(streak-.5),shade)
        shade = np.where(hide,.66+.5*(grime-.5)+.10*wrap-.28*rim,shade)
        shade = np.where(bone,.58+.7*(streak-.5)+.35*(grime-.5)-.22*rim,shade)
        shade = np.where(timber,.86+1.0*(streak-.5)+.7*(grime-.5)-.30*rim,shade)
        # 결정은 가장자리가 어둡게 잠기고 안쪽의 깨진 면이 밝다.
        facet = np.abs(((x*22+1.7*v+2.2*cloud(7,(16,12)))%1)-.5)*2
        shade = np.where(gem,.22+.90*(1-rim)*(.50+.50*facet)*(.45+1.1*grime),shade)
        rgb = np.where(groove[...,None],palette[4]*.8,palette[band])*np.clip(shade,.05,1.35)[...,None]
        # 황동에는 푸른 녹이, 쇠에는 붉은 녹이 우묵한 곳부터 앉는다.
        for mask, rust, amount in ((band==1,(.20,.33,.27),.55),(((band==0)&~timber)|(band==5),(.24,.12,.06),.45)):
            stain = np.where(mask,amount*np.clip((grime-.52)*5,0,1)*(1-rim),0)[...,None]
            rgb = rgb*(1-stain)+np.array(rust)*stain
        orm[...,0] = np.clip(.55+.7*grime,0,1)
        orm[...,1] = np.clip(np.choose(band,[.44,.40,.12,.74,.62,.50])+.45*(grime-.5)-.16*np.where(alloy,rim,0),.08,.92)
        orm[...,1] = np.where(timber,np.clip(.80+.3*(grime-.5),.6,.95),orm[...,1])
        orm[...,2] = np.choose(band,[.85,.80,.05,.03,.02,.82])*~timber*np.where(alloy,1-.6*np.clip((grime-.52)*5,0,1),1)
    dy, dx = np.gradient(shade)
    normal = np.stack([-dx,-dy,np.ones_like(dx)],axis=-1)
    normal = .5+.5*normal/np.linalg.norm(normal,axis=-1,keepdims=True)
    return rgb, normal, orm


def pigment(folder, name, palette=None, *, layers=None):
    rgb, normal, orm = stock(palette) if layers is None else layers
    n = rgb.shape[0]
    if not all(plane.shape == (n,n,3) and np.isfinite(plane).all() for plane in (rgb,normal,orm)):
        raise ValueError(f"Unexpected weapon texture dimensions or values for {name}")
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    link = mat.node_tree.links.new
    bs = nodes.get('Principled BSDF')
    def texture(key, values, pos):
        path = folder/(name+'_'+key+'.png')
        image = bpy.data.images.new(path.stem,n,n,alpha=False)
        image.colorspace_settings.name = 'Non-Color'
        pixels = np.ones((n,n,4),'f')
        pixels[:,:,:3] = values.clip(0,1)
        image.pixels.foreach_set(pixels.ravel())
        temp = path.with_suffix(".tmp.png")
        image.filepath_raw = str(temp)
        image.file_format = 'PNG'
        image.save()
        temp.replace(path)
        bpy.data.images.remove(image)
        image = bpy.data.images.load(str(path),check_existing=False)
        if key!='BaseColor':
            image.colorspace_settings.name = 'Non-Color'
        image.pack()
        image.filepath = '//'+path.name
        node = nodes.new('ShaderNodeTexImage')
        node.image = image
        node.location = (-860,pos)
        return node.outputs[0]
    link(texture('BaseColor',rgb,400),bs.inputs['Base Color'])
    norm = nodes.new('ShaderNodeNormalMap')
    norm.location = (-440,50)
    link(texture('Normal',normal,50),norm.inputs['Color'])
    link(norm.outputs[0],bs.inputs['Normal'])
    channels = nodes.new('ShaderNodeSeparateColor')
    channels.location = (-440,-300)
    link(texture('ORM',orm,-300),channels.inputs[0])
    link(channels.outputs[1],bs.inputs['Roughness'])
    link(channels.outputs[2],bs.inputs['Metallic'])
    return mat


def equip(arm, height, folder, name, keys, anchor, carry, design, palette=None, spark_origin=None, mirror=None, *, layers=None):
    verts, faces, uvs, groups = [], [], [], {}
    world = arm.matrix_world
    bones = {}
    if mirror:
        keys = (*keys,mirror)
    for key in keys:
        bone = arm.pose.bones[key]
        bones[key] = world@bone.bone.matrix_local@bone.matrix.inverted()@world.inverted()

    def strip(rows, sides, color, sign=1, ribbon=False, spark=False, offset=(0,0,0), rotation=None, angle=0):
        start = len(verts)
        for i,(z,y,width,depth) in enumerate(rows):
            key = keys[1] if ribbon and i==1 else keys[0]
            if spark:
                key = keys[2]
            for j in range(sides):
                a = math.tau*j/sides+angle
                p = V((width*math.cos(a),y+depth*math.sin(a),sign*z))
                groups.setdefault(key,[]).append(len(verts))
                if rotation is not None:
                    p = rotation@p
                point = spark_origin+p if spark else anchor+carry@(p+V(offset))
                verts.append(bones[key]@(point*height))
        def face(indices, tex):
            faces.append(indices)
            uvs.extend((.04+.92*u,(color+.09+.82*v)/6) for u,v in tex)
        for i in range(len(rows)-1):
            v, w = i/(len(rows)-1),(i+1)/(len(rows)-1)
            for j in range(sides):
                a = start+i*sides+j
                b = start+i*sides+(j+1)%sides
                l,r = j/sides,(j+1)/sides
                face((a,b,b+sides,a+sides),[(l,v),(r,v),(r,w),(l,w)])
        for i in (0,len(rows)-1):
            face([start+i*sides+j for j in range(sides)],
                 [(.5+.36*math.cos(math.tau*j/sides),.5+.36*math.sin(math.tau*j/sides)) for j in range(sides)])

    design(strip)
    if mirror:
        # 좌우 손은 서로 다른 뼈를 따른다. 대기 자세에서 대칭을 잡은 뒤 각 손 기준으로 저장한다.
        count = len(verts)
        reflected = bones[mirror]@Matrix.Diagonal((-1,1,1,1))@bones[keys[0]].inverted()
        verts.extend([reflected@v for v in verts])
        groups[mirror] = list(range(count,2*count))
        faces.extend([tuple(i+count for i in f) for f in faces])
        uvs.extend(uvs[:])
    data = bpy.data.meshes.new(name)
    data.from_pydata(verts,[],faces)
    data.uv_layers.new().data.foreach_set('uv',np.array(uvs,'f').ravel())
    bm = bmesh.new()
    bm.from_mesh(data)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bmesh.ops.triangulate(bm,faces=list(bm.faces))
    bm.to_mesh(data)
    bm.free()
    data.update()
    obj = bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(obj)
    for key,indices in groups.items():
        obj.vertex_groups.new(name=key).add(indices,1,'REPLACE')
    obj.parent = arm
    obj.matrix_parent_inverse = world.inverted()
    obj.modifiers.new('Rig','ARMATURE').object = arm
    data.materials.append(pigment(folder,name,palette,layers=layers))
    return obj
