"""늪의 배치와 게임용 메시에서 고정 카메라용 반사 지도를 높이별로 굽는다."""
from pathlib import Path
from math import sin, cos, radians, sqrt, tan
import sys

import bpy
from mathutils.bvhtree import BVHTree
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from layout import placements_with_yaw, ground

PROPS = ('SM_BattleWillow', 'SM_BattleHut', 'SM_BattleWispCage', 'SM_BattleFenJetty')
SLOPE = 1. / (sqrt(2.) * tan(radians(41.5)))
SIZE = 512


def source(name):
    path = ground.parent / 'field_props' / name
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path / (name+'.fbx')), use_anim=False)
    obj, = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    mesh = obj.data
    mesh.calc_loop_triangles()
    pos = np.asarray([(obj.matrix_world @ v.co)[:] for v in mesh.vertices])
    uv = np.asarray([v.uv[:] for v in mesh.uv_layers.active.data])
    indices = np.asarray([t.vertices[:] for t in mesh.loop_triangles])
    texcoords = uv[np.asarray([t.loops[:] for t in mesh.loop_triangles])]
    tex = bpy.data.images.load(str(path / 'BaseColor.png'))
    w,h = tex.size
    rgb = np.empty(h*w*4,dtype='f')
    tex.pixels.foreach_get(rgb)
    rgb = rgb.reshape(h,w,4)
    if name == 'SM_BattleWillow':
        # 잎 뒷면은 하늘보다 어둡다. 반사상의 녹색 잎이 등불에 쓰는 밝기까지 올라가지 않게 한다.
        foliage = rgb[:,3*w//4:,:3]
        foliage *= np.minimum(.81,.54/np.maximum(.001,foliage[:,:,1:2]))
    return pos,indices,texcoords,rgb


def pigment(shape, triangles, uv, rgb, hits, face):
    # BVH의 교차점에서 삼각형의 무게중심 좌표로 원본 텍스처를 찾는다.
    a,b,c = shape[triangles[face]].transpose(1,0,2)
    s,t,p = b-a,c-a,hits-a
    def dot(left,right):
        return np.einsum('ij,ij->i',left,right)
    n = np.cross(s,t)
    scale = np.maximum(dot(n,n),1.e-24)
    u = dot(np.cross(p,t),n) / scale
    v = dot(np.cross(s,p),n) / scale
    weights = np.stack((1.-u-v,u,v),axis=1)
    coords = np.einsum('ij,ijk->ik',weights,uv[face])
    i,j = np.floor(coords*rgb.shape[1::-1]).astype('i').T
    return rgb[j % rgb.shape[0], i % rgb.shape[1]]


def trace(image, depth, bottom, top, shape, triangles, uv, rgb, tree, x, z):
    # (x,z)는 점유 중심이다. 카메라 방향을 수면에서 반사해 모델의 낮은 면부터 찾는다.
    direction = (SLOPE,SLOPE,1.)
    projected = shape[:,:2] - shape[:,2:] * SLOPE + (x,z)
    size = len(depth)
    low = np.maximum(0, np.floor((.5+projected.min(axis=0)/60.)*size).astype('i'))
    high = np.minimum(size, np.ceil((.5+projected.max(axis=0)/60.)*size).astype('i'))
    if np.any(low >= high):
        return
    length = (top-bottom)*sqrt(1.+2.*SLOPE**2)
    coords, hits, indices = [], [], []
    for j in range(low[1],high[1]):
        pz = ((j+.5)/size-.5)*60.-z+bottom*SLOPE
        for i in range(low[0],high[0]):
            px = ((i+.5)/size-.5)*60.-x+bottom*SLOPE
            point, _, face, _ = tree.ray_cast((px,pz,bottom),direction,length)
            if point is not None and point.z < depth[j,i]:
                coords.append((j,i))
                hits.append(point[:])
                indices.append(face)
    # 투명한 잎 사이로는 한 겹 뒤의 잎이나 줄기를 찾는다. 화면과 같은 알파 경계를 쓴다.
    for _ in range(12):
        if not hits:
            break
        j,i = np.asarray(coords).T
        points = np.asarray(hits)
        colors = pigment(shape,triangles,uv,rgb,points,indices)
        solid = colors[:,3] >= .35
        depth[j[solid],i[solid]] = points[solid,2]
        image[j[solid],i[solid],:3] = colors[solid,:3]
        image[j[solid],i[solid],3] = 1.
        coords,hits,indices = [],[],[]
        for row,col,p in zip(j[~solid],i[~solid],points[~solid]):
            start = p+np.asarray(direction)*.0006
            if start[2] >= top:
                continue
            point, _, face, _ = tree.ray_cast(start,direction,length)
            if point is not None and point.z < min(top,depth[row,col]):
                coords.append((row,col))
                hits.append(point[:])
                indices.append(face)


def bake(out):
    # 높이별로 실제 실루엣을 투영한다. 타일은 위에서부터 왼쪽→오른쪽 순서이고 저장은 아래 행부터다.
    bands = ((.025,1.),(1.,2.3),(2.3,4.48),(4.48,7.5))
    layers = np.zeros((4,2*SIZE,2*SIZE,4),dtype='f')
    depth = np.full(layers.shape[:3],np.inf,dtype='f')
    instances = list(placements_with_yaw(6))
    for name in PROPS:
        pos,triangles,uv,rgb = source(name)
        selected = [item for item in instances if item[0]==name]
        for yaw in sorted({item[-1] for item in selected}):
            a = radians(yaw)
            # 블렌더의 (X,-Y)는 언리얼의 (X,Y)이고 맵 좌표로는 (z,x)다.
            shape = pos @ np.array(((sin(a),cos(a),0.),(-cos(a),sin(a),0.),(0.,0.,1.)))
            tree = BVHTree.FromPolygons(shape.tolist(),triangles.tolist(),all_triangles=True)
            for _,x,z,_,_,_,angle in selected:
                if yaw == angle:
                    for k,(lo,hi) in enumerate(bands):
                        if lo < shape[:,2].max():
                            trace(layers[k],depth[k],lo,hi,shape,triangles,uv,rgb,tree,x,z)
    tiles = layers.reshape(4,SIZE,2,SIZE,2,4).mean(axis=(2,4))
    atlas = np.concatenate((np.hstack(tiles[2:]),np.hstack(tiles[:2])),axis=0)
    if not np.isfinite(atlas).all() or min(tiles[:,:,:,3].mean(axis=(1,2))) < .005:
        raise RuntimeError("Missing marsh reflection layer")
    out.mkdir(parents=True,exist_ok=True)
    result = bpy.data.images.new('Marsh', width=2*SIZE,height=2*SIZE,alpha=True,is_data=True)
    result.alpha_mode = 'CHANNEL_PACKED'
    result.pixels.foreach_set(atlas.ravel())
    result.file_format = 'PNG'
    result.filepath_raw = str(out / 'T_MarshMirror.tmp.png')
    result.save()
    Path(result.filepath_raw).replace(out / 'T_MarshMirror.png')
    print("Marsh mirrors",sum(k in PROPS for k,*_ in instances),tiles[:,:,:,3].mean(axis=(1,2)))


if __name__ == '__main__':
    bake(Path(sys.argv[sys.argv.index('--')+1]).resolve())
