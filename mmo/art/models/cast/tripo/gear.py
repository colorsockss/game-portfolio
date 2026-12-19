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
        # 표면의 흠집과 금속 가장자리, 가죽의 주름을 작은 공용 띠에 그린다.
        patina = np.sin(x*19+np.sin(24*v))*np.sin(v*28+grain)
        lines = np.abs(np.sin(47*x+7*v+np.sin(x*15)))<.066
        groove = (band==0)&(np.abs(v-.5)>.27)
        shade += .095*patina-.2*lines
        rgb = np.where(groove[...,None],palette[4],palette[band])*shade[...,None]
        orm[...,1] = np.clip(np.choose(band,[.39,.32,.18,.73,.27,.54])+.07*patina,.14,.86)
        orm[...,2] = np.choose(band,[.8,.76,.37,.05,.82,.6])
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
