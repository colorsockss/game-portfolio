"""Blender에서 캐릭터별 하이폴리와 리깅한 저해상도 모델, 베이크 세 장을 만든다."""
import json
import os
import sys
from pathlib import Path

import bpy
import numpy as np

HERE=Path(__file__).resolve().parent
ART=HERE.parents[1]
OUT=ART/"characters/cast"
sys.dont_write_bytecode = True
sys.path.insert(0,str(HERE))
from forms import design, heroes, people
import familiars
from bake import bake, faces, sheets
sys.path.insert(0,str(HERE/"tripo"))
from monster_motion import CLIPS
import relics
import trails

packs=Path(os.environ.get("MMO_ART_SOURCE",Path.home()/".cache/mmo-art-sources"))
sources={n:ART/"characters"/(n.lower()+".fbx") for n in heroes}
sources.update({n:ART/"characters/townsfolk"/(n+".fbx") for n in people})
for folder,files in {
    "monster-pack":{"Slime":"Slime","Skeleton":"Skeleton"},
    "ultimate-monsters":{"Mushroom":"Mushnub","Orc":"Orc"},
    "ultimate-animals":{"Boar":"Bull","Wolf":"Wolf"},
    "cute-monsters":{"Troll":"Cyclops","StoneGiant":"Yeti"},
    "character-pack":{"Goblin":"Goblin_Male","GoblinArcher":"Goblin_Female"},
}.items():
    for name,stem in files.items():
        # 원본 팩은 이 골격을 실제로 불러올 때만 찾는다.
        sources[name]=(folder,stem)
sources.update(dict.fromkeys(familiars.catalog))


def rig(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if name in familiars.catalog:
        return familiars.rig(name),[]
    source=sources[name]
    if isinstance(source,tuple):
        folder,stem=source
        source=next((packs/folder).rglob(stem+".fbx"))
    bpy.ops.import_scene.fbx(filepath=str(source),use_anim=False)
    arm=next(o for o in bpy.context.scene.objects if o.type=="ARMATURE")
    equipment=[]
    for obj in list(bpy.context.scene.objects):
        if obj==arm:
            continue
        bpy.data.objects.remove(obj,do_unlink=True)
    if name.startswith("Goblin"):
        arm.data.bones["Body"].name="Body1"
    for b in arm.pose.bones:
        b.matrix_basis.identity()
    bpy.context.view_layer.update()
    if name=="Mage":
        import runpy
        attach=runpy.run_path(str(ART.parent/"client-unreal/Scripts/attach_equipment.py"))
        equipment.append(attach["attach_equipment"](arm,"Weapon_Staff"))
    return arm,equipment


def texture(name,values,path):
    h,w=values.shape[:2]
    img=bpy.data.images.new(name,width=w,height=h,alpha=False)
    img.colorspace_settings.name="Non-Color"
    pixels=np.ones((h,w,4),np.float32)
    pixels[:,:,:3]=values
    img.pixels.foreach_set(pixels.ravel())
    tmp=path.with_suffix(".tmp.png")
    img.filepath_raw=str(tmp)
    img.file_format="PNG"
    img.save()
    os.replace(tmp,path)
    bpy.data.images.remove(img)
    return bpy.data.images.load(str(path),check_existing=False)


def material(name,atlas,folder):
    mat=bpy.data.materials.new("Raiment")
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    link=mat.node_tree.links.new
    shader=nodes.get("Principled BSDF")
    for i,key in enumerate(("BaseColor","Normal","ORM")):
        img=texture(name+"_"+key,atlas[...,i*3:i*3+3],folder/(key+".png"))
        if i:
            img.colorspace_settings.name="Non-Color"
        tex=nodes.new("ShaderNodeTexImage")
        tex.image=img
        tex.location=(-930,400-340*i)
        if i==0:
            link(tex.outputs[0],shader.inputs["Base Color"])
        elif i==1:
            normal=nodes.new("ShaderNodeNormalMap")
            normal.location=(-535,0)
            link(tex.outputs[0],normal.inputs[1])
            link(normal.outputs[0],shader.inputs["Normal"])
        else:
            split=nodes.new("ShaderNodeSeparateColor")
            split.location=(-535,-253)
            link(tex.outputs[0],split.inputs[0])
            link(split.outputs[1],shader.inputs["Roughness"])
            link(split.outputs[2],shader.inputs["Metallic"])
    return mat


def mesh_object(name,grids):
    data=bpy.data.meshes.new(name)
    coords=np.concatenate([g.reshape(-1,3) for g in grids]).astype(np.float32)
    quads=[]
    caps=[]
    start=0
    for g in grids:
        rows,cols=g.shape[:2]
        quads.append(faces(rows,cols,start))
        caps.extend([np.arange(start,start+cols)[::-1],np.arange(start+(rows-1)*cols,start+rows*cols)])
        start+=rows*cols
    indices=np.concatenate([np.concatenate(quads).ravel(),*caps]).astype(np.int32)
    faces_count=sum(len(q) for q in quads)
    offsets=np.cumsum([0]+[4]*faces_count+[len(c) for c in caps[:-1]],dtype=np.int32)
    data.vertices.add(len(coords))
    data.vertices.foreach_set("co",coords.ravel())
    data.loops.add(len(indices))
    data.loops.foreach_set("vertex_index",indices)
    data.polygons.add(len(offsets))
    data.polygons.foreach_set("loop_start",offsets)
    data.polygons.foreach_set("use_smooth",np.arange(len(offsets))<faces_count)
    data.update(calc_edges=True)
    obj=bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(obj)
    return obj


def export_tripo(role,folder):
    # Tripo 원본 GLB의 면 수를 게임 메시와 함께 보관한다.
    bpy.ops.wm.open_mainfile(filepath=str(HERE/(role+".blend")), load_ui=False)
    game=bpy.data.objects["Low_"+role]
    high=int(game["source_triangles"])
    source=HERE/("merchant_tripo" if role=="Merchant" else "tripo/source")
    assert game["source_asset"]==role+".glb" and (source/game["source_asset"]).is_file()
    arm=game.find_armature()
    low=len(game.data.loop_triangles)
    assert arm and 0<low<high
    maps={Path(n.image.filepath).name:n.image for n in game.data.materials[0].node_tree.nodes
          if n.type=="TEX_IMAGE"}
    assert set(maps)=={"BaseColor.png","Normal.png","ORM.png"}
    assert all(i.packed_file and i.size[:]==(2048,2048) for i in maps.values())
    bpy.ops.object.select_all(action="DESELECT")
    accessory = "Moonleaf" if role=="GoblinArcher" else relics.RIG[role][0] if role in relics.RIG else None
    gear = [bpy.data.objects[accessory]] if accessory else []
    equipment = sum(len(obj.data.loop_triangles) for obj in gear)
    if role not in CLIPS and not gear:
        assert low<=6386
    for obj in gear:
        extra = {Path(n.image.filepath).name:n.image for n in obj.data.materials[0].node_tree.nodes
                 if n.type=="TEX_IMAGE"}
        assert set(extra)=={accessory+"_"+key+".png" for key in ("BaseColor","Normal","ORM")}
        assert obj.find_armature()==arm and all(i.packed_file and i.size[:]==(256,256) for i in extra.values())
        maps.update(extra)
    for obj in (game,arm,*gear):
        obj.select_set(True)
    bpy.context.view_layer.objects.active=game
    tmp=folder/(role+".tmp.fbx")
    bpy.ops.export_scene.fbx(filepath=str(tmp),use_selection=True,object_types={"ARMATURE","MESH"},
        apply_scale_options="FBX_SCALE_NONE",use_tspace=True,mesh_smooth_type="FACE",
        add_leaf_bones=False,bake_anim=False,path_mode="STRIP")
    if role in CLIPS or role in ("Troll","StoneGiant"):
        # 기존 애니메이션 참조를 보존한다. 동작마다 한 파일만 내보낸다.
        if role in CLIPS:
            prefix,walk,attack,*_=CLIPS[role]
            clips=(walk,attack)
        else:
            prefix="Cyclops" if role=="Troll" else "Yeti"
            attack="Bite_InPlace"
            clips=("Idle","Walk",attack,"HitRecieve","Death")
        scene=bpy.context.scene
        bpy.context.view_layer.objects.active=arm
        game.select_set(False)
        for obj in gear:
            obj.select_set(False)
        for clip in clips:
            # 잔상 FBX는 선택 대상을 메시로 바꾼다. 다음 클립의 루트 골격을 다시 선택한다.
            bpy.context.view_layer.objects.active=arm
            arm.select_set(True)
            action=bpy.data.actions[clip]
            anim=arm.animation_data_create()
            anim.action=action
            anim.action_slot=action.slots[0]
            scene.frame_start,scene.frame_end=map(int,action.frame_range)
            scene.frame_set(scene.frame_start)
            path=folder/(prefix+"_Anim_"+arm.name+"_"+clip+".fbx")
            staged=path.with_suffix(".tmp.fbx")
            trail=trails.SETTINGS.get(role) if clip==attack else None
            bpy.ops.export_scene.fbx(filepath=str(staged),use_selection=True,object_types={"ARMATURE"},
                apply_scale_options="FBX_SCALE_NONE",add_leaf_bones=False,bake_anim=True,
                bake_anim_use_all_bones=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,
                bake_anim_simplify_factor=0.,bake_anim_step=1/trail["samples"] if trail and role in CLIPS else 1.)
            os.replace(staged,path)
            if trail:
                trails.export(role,gear[0],folder,accessory+"Trail")
        arm.animation_data_clear()
    for name,image in maps.items():
        path=folder/name
        staged=path.with_suffix(".tmp")
        staged.write_bytes(image.packed_file.data)
        os.replace(staged,path)
    os.replace(tmp,folder/(role+".fbx"))
    info = dict(high=high,low=low,equipment=equipment,resolution=2048)
    if accessory:
        info["accessory"] = accessory
    return info


def build(name):
    folder=OUT/name
    folder.mkdir(parents=True,exist_ok=True)
    if name=="Merchant" or (HERE/"tripo/source"/(name+".glb")).exists():
        return export_tripo(name,folder)
    arm,equipment=rig(name)
    parts=design(name)
    size=2048 if name in heroes else 1024
    # 기존 기사 v3의 본체 6,386개, 장비 포함 7,006개를 기준으로 한다.
    budget=min(6386,7006-sum(len(o.data.loop_triangles) for o in equipment))
    high,low,rects,atlas=bake(parts,size,patterns,budget)
    sculpt=mesh_object("High_"+name,[g for g,_ in high])
    color=sculpt.data.color_attributes.new(name="Pigment",type="BYTE_COLOR",domain="POINT")
    rgb=np.concatenate([s[:,:,:3].reshape(-1,3) for g,s in high])
    color.data.foreach_set("color_srgb",np.column_stack([rgb,np.ones(len(rgb))]).astype(np.float32).ravel())
    sculpt.hide_set(True)
    sculpt.hide_render=True
    game=mesh_object("Low_"+name,low)
    game.data.materials.append(material(name,atlas,folder))
    groups={}
    coords=[]
    caps=[]
    start=0
    for part,g,(x,y,w,h) in zip(parts,low,rects):
        bone=part.bone
        rows,cols=g.shape[:2]
        count=rows*cols
        assert bone in arm.data.bones,(name,bone)
        groups.setdefault(bone,[]).extend(range(start,start+count))
        start+=count
        u,v=np.meshgrid(np.linspace(x+.5,x+w-.5,cols+1),np.linspace(y+.5,y+h-.5,rows))
        uv=np.dstack([u,v])/size
        # 끝면은 옆면의 가장자리 색과 평평한 부분을 작은 원으로 공유한다.
        angle=np.arange(cols)*2*np.pi/cols
        for edge,direction in [(y+1,-1),(y+h-1,1)]:
            caps.append(np.stack((x+w*.5+np.cos(angle)*1.1,edge+np.sin(angle)*direction*.48),1)/size)
        coords.append(np.stack([uv[:-1,:-1],uv[:-1,1:],uv[1:,1:],uv[1:,:-1]],axis=2).reshape(-1,2))
    layer=game.data.uv_layers.new()
    layer.data.foreach_set("uv",np.concatenate(coords+caps).astype(np.float32).ravel())
    for bone,indices in groups.items():
        game.vertex_groups.new(name=bone).add(indices,1,"REPLACE")
    if name in familiars.catalog:
        familiars.catalog[name].skin(game)
    # 로브 밑단의 앞뒤와 옆선이 허벅지 및 정강이를 따라 움직이게 한다.
    start=0
    for part,g in zip(parts,low):
        if name=="Mage" and part.bone=="pelvis" and part.loops[1]==44:
            for i,(px,py,pz) in enumerate(g.reshape(-1,3)/4.2):
                side="_L" if px>0 else "_R"
                blend=min(1,abs(px)/.045)*max(0,min(1,(.55-pz)/.22))
                shin=max(0,min(1,(.30-pz)/.2))
                for bone,value in (("pelvis",1-blend),("leg_upper"+side,blend*(1-shin)),("leg_lower"+side,blend*shin)):
                    game.vertex_groups[bone].add([start+i],float(value),"REPLACE")
        start+=g.shape[0]*g.shape[1]
    game.parent=arm
    game.matrix_parent_inverse=arm.matrix_world.inverted()
    game.modifiers.new("Rig","ARMATURE").object=arm
    bpy.ops.object.select_all(action="DESELECT")
    for obj in [game,arm,*equipment]:
        obj.select_set(True)
    bpy.context.view_layer.objects.active=game
    tmp=folder/"export.tmp.fbx"
    bpy.ops.export_scene.fbx(filepath=str(tmp),use_selection=True,object_types={"ARMATURE","MESH"},
        apply_scale_options="FBX_SCALE_ALL" if name in heroes else "FBX_SCALE_NONE",
        mesh_smooth_type="FACE",add_leaf_bones=False,bake_anim=False,path_mode="STRIP")
    os.replace(tmp,folder/(name+".fbx"))
    if name in familiars.catalog:
        familiars.animate(name,game,arm,folder)
    bpy.context.preferences.filepaths.save_version=0
    for image in bpy.data.images:
        if image.source=="FILE" and image.filepath:
            image.filepath="//"+os.path.relpath(image.filepath,HERE)
    tmp=HERE/(name+".tmp.blend")
    bpy.ops.wm.save_as_mainfile(filepath=str(tmp),compress=True,relative_remap=True)
    os.replace(tmp,HERE/(name+".blend"))
    info=dict(high=len(sculpt.data.loop_triangles),low=len(game.data.loop_triangles),
              equipment=sum(len(o.data.loop_triangles) for o in equipment),resolution=size)
    assert info["low"]<=budget and info["low"]<info["high"]
    print("BAKED",name,info,flush=True)
    return info


roles=sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else list(sources)
patterns={} if all(name in familiars.catalog for name in roles) else sheets(HERE/"sheets")
summary=HERE/"triangles.json"
stats=json.loads(summary.read_text()) if summary.exists() else {}
for name in roles:
    stats[name]=build(name)
    temp=summary.with_suffix(".tmp")
    temp.write_text(json.dumps(stats,indent=2,sort_keys=True)+"\n")
    os.replace(temp,summary)
