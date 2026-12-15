from pathlib import Path
import bpy,sys,json,numpy as np
from collections import Counter,defaultdict
root=Path(sys.argv[sys.argv.index('--')+1])
out=root/'game'
info=json.loads((root/'summary.json').read_text())
bpy.ops.wm.open_mainfile(filepath=str(root/'Merchant_High.blend'),load_ui=False)
meshes=[o for o in bpy.context.scene.objects if o.type=='MESH']
assert sum(len(o.data.loop_triangles) for o in meshes)==info['stats']['high']
assert not any(o.name.startswith(('가방','새들백')) for o in meshes)
assert all('원색' in o.data.color_attributes for o in meshes)
print('High verified',len(meshes),info['stats'])
def check_hands(obj):
    # 손바닥과 네 손가락 사이가 이어져 있고 손끝과 물갈퀴에 열린 모서리가 없는지 확인한다.
    graph=defaultdict(set)
    edges=Counter()
    for face in obj.data.polygons:
        for a,b in face.edge_keys:
            graph[a].add(b)
            graph[b].add(a)
            edges[a,b]+=1
    for side in ('.L','.R'):
        group=obj.vertex_groups['Fist'+side].index
        seed={v.index for v in obj.data.vertices if any(g.group==group and g.weight>.99 for g in v.groups)}
        pieces=[]
        while seed:
            start=seed.pop()
            todo=[start]
            seen={start}
            while todo:
                for pt in graph[todo.pop()]-seen:
                    seen.add(pt)
                    todo.append(pt)
            seed.difference_update(seen)
            rim=[(a,b) for (a,b),n in edges.items() if a in seen and n==1]
            assert all(n<=2 for (a,b),n in edges.items() if a in seen)
            pieces.append((len(seen),len(rim)))
        # 열린 단면은 소매에 가려진 손목과 장심 안에 묻은 엄지 뿌리만 허용한다.
        assert sorted(pieces)==[(42,6),(207,12)],(side,pieces)
    print('Hand topology verified')


def inspect(packed):
    obs=list(bpy.context.scene.objects)
    print([o.name for o in obs])
    assert len(obs)==2
    obj=next(o for o in obs if o.type=='MESH')
    arm=next(o for o in obs if o.type=='ARMATURE')
    assert len(arm.data.bones)==32 and 'Body1' in arm.data.bones
    assert any(m.type=='ARMATURE' and m.object==arm for m in obj.modifiers)
    d=obj.data
    assert len(d.loop_triangles)==info['stats']['low']==6380 and len(d.materials)==1
    check_hands(obj)
    assert all(p.area>0 for p in d.polygons)
    assert all(abs(sum(g.weight for g in pt.groups)-1)<1e-4 and len(pt.groups)<=4 for pt in d.vertices)
    tex=np.empty(2*len(d.loops),'f')
    d.uv_layers[0].data.foreach_get('uv',tex)
    assert tex.min()>0 and tex.max()<1
    uv=tex.reshape(-1,3,2)
    u=uv[:,1]-uv[:,0];v=uv[:,2]-uv[:,0]
    area=abs(u[:,0]*v[:,1]-u[:,1]*v[:,0])*.5
    assert area.min()>0 and abs(area.sum()-info['uv'])<.0001
    d.calc_tangents(uvmap=d.uv_layers[0].name)
    assert all(l.tangent.length>.96 for l in d.loops)
    print('UV',area.sum(),'max weights',max(len(pt.groups) for pt in d.vertices))
    if packed:
        nodes=d.materials[0].node_tree.nodes
        maps=[n.image for n in nodes if n.type=='TEX_IMAGE']
        assert len(maps)==3
        for img in maps:
            assert img.packed_file and img.packed_file.data==(out/Path(img.filepath).name).read_bytes()
            assert img.size[:]==(2048,2048)
        assert all(nodes.get('Principled BSDF').inputs[k].is_linked for k in ('Base Color','Normal','Metallic','Roughness'))
    return np.array([obj.matrix_world@pt.co for pt in d.vertices]),{b.name:b.parent.name if b.parent else None for b in arm.data.bones}
bpy.ops.wm.open_mainfile(filepath=str(out/'Merchant_LOD0.blend'),load_ui=False)
p,b=inspect(True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(out/'Merchant.fbx'),use_anim=False)
q,c=inspect(False)
print('Max delta',abs(p-q).max())
assert abs(p-q).max()<.0001 and b==c
print('PASS')
