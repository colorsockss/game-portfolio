"""마을 주민 다섯 명. 원본 FBX에서는 애니메이션과 호환되는 골격만 남긴다."""
import os
from math import cos, sin, tau
from pathlib import Path

import bpy
from mathutils import Vector

SOURCE = Path(os.environ.get("MMO_ART_SOURCE", Path.home()/".cache/mmo-art-sources"))/"character-pack"
OUT = Path(__file__).resolve().parents[2]/"characters/townsfolk"
# M_Townsfolk의 UV 열 순서. 한 메시의 모든 재질을 한 슬롯에 담는다.
ink, boot, hide, skin, beard, linen, wine, teal, navy, plum, rust, iron, steel, brass, gold, gem = range(16)
roles = {
    "Merchant": ("OldClassy_Male", wine, 1.08),
    "Keeper": ("Worker_Male", teal, .96),
    "Guard": ("Knight_Male", navy, 1.04),
    "Crafter": ("Viking_Male", rust, 1.14),
    "QuestGiver": ("Wizard", plum, .92),
}


def loft(bone, color, rings, x=0, y=0, n=12, pleat=0):
    """높이, 좌우 폭, 앞뒤 폭, 앞뒤 이동량으로 단면을 연결한다. 하단은 접촉 음영을 넣는다."""
    start = len(vertices)
    for j, (z, rx, ry, dy) in enumerate(rings):
        for i in range(n):
            a = tau*i/n
            r = 1-pleat*(i%2)
            vertices.append((x+rx*r*cos(a), y+dy+ry*r*sin(a), z))
            groups.setdefault(bone, []).append(len(vertices)-1)
            uv.append(((color+.5)/16, .16+.66*j/(len(rings)-1)+.07*cos(a*4)))
            if j:
                k = start+j*n
                p, q = k+i, k+(i+1)%n
                faces.append((p-n, q-n, q, p))
    faces.extend([tuple(reversed(range(start, start+n))), tuple(range(k, k+n))])


def band(bone, color, z, w, d, height, x=0, y=0, n=12):
    loft(bone, color, [(z-height/2,w,d,0),(z+height/2,w,d,0)], x,y,n)


def oval(bone, color, x,y,z, w,d,h, n=10):
    loft(bone,color,[(z+h*t,w*r,d*r,0) for t,r in [(-.98,.21),(-.49,.88),(.33,.98),(.86,.55),(.98,.21)]],x,y,n)


def outfit(role, cloth, size, loft=loft, band=band, oval=oval):
    guard, smith, merchant = role=="Guard", role=="Crafter", role=="Merchant"
    keeper, sage = role=="Keeper", role=="QuestGiver"
    seam = brass if guard or smith else gold
    coat = steel if guard else cloth
    hair = linen if sage else beard if smith or merchant else boot
    t, h, a = "Torso", "Head", "Abdomen"
    # 3단으로 포개진 상의, 가죽띠와 주머니. 허리와 어깨는 다른 뼈에 붙는다.
    loft("Hips",cloth,[(.73,.453,.281,0),(.98,.39,.284,0),(1.28,.33,.212,0)],n=20,pleat=.065)
    band("Hips",seam,.76,.451,.285,.031)
    loft(a,coat,[(1.06,.38,.243,0),(1.29,.342,.241,0),(1.64,.387*size,.263,0)])
    loft(t,coat,[(1.46,.37*size,.257,0),(1.75,.45*size,.291,-.016),(1.9,.413*size,.246,0),(2.041,.169,.19,0)],n=16)
    band(a,boot,1.218,.389,.273,.146)
    for z in (1.157,1.279):
        band(a,seam,z,.392,.276,.017)
    oval(a,brass,0,-.279,1.22,.105,.035,.088,6)
    oval(a,gem,0,-.306,1.22,.046,.023,.051,6)
    oval("Hips",hide,.341,-.169,1.059,.141,.116,.175)
    band("Hips",boot,1.128,.154,.131,.05,.341,-.169)
    oval("Hips",gold,.351,-.301,1.115,.027,.022,.033,6)
    band("Neck",skin,2.061,.135,.126,.29)
    # 망토의 주름과 금실 테두리.
    if not smith:
        for z,c in [(1.77,seam),(1.81,iron if guard else cloth)]:
            loft(t,c,[(z,.566,.351,.017),(z+.043,.556,.34,.017),(2.075,.21,.202,.017)],n=24,pleat=.077)
        for s in (-1,1):
            for i in range(5):
                oval(t,seam,s*(.051+i*.054),-.357+.016*i,1.794+.006*i*i,.034,.021,.029,6)
        oval(t,brass,0,-.367,1.763,.078,.042,.109,6)
        oval(t,gem,0,-.398,1.763,.046,.028,.07,6)
    if merchant or sage:
        loft("Hips",cloth,[(.255,.519,.354,.139),(.53,.474,.335,.119),(1.135,.416,.286,.04)],n=24,pleat=.104)
        band("Hips",seam,.284,.516,.348,.047,0,.139,20)
        for z in (1.41,1.53,1.65):
            oval(a if z<1.56 else t,seam,0,-.29,z,.034,.032,.034,6)
    if smith:
        loft(t,hide,[(1.41,.321,.111,-.21),(1.84,.217,.093,-.232),(1.97,.179,.068,-.183)])
        loft("Hips",hide,[(.583,.364,.101,-.233),(1.186,.331,.109,-.19)])
    # 팔다리의 무릎, 소매, 장화와 손목 고리.
    for side,suffix in [(-1,".R"),(1,".L")]:
        x=side*.255
        leg, shin, foot = [k+suffix for k in ("UpperLeg","LowerLeg","Foot")]
        arm, fore, hand = [k+suffix for k in ("UpperArm","LowerArm","Fist")]
        oval(leg,ink,x,.012,.831,.176,.193,.412)
        oval(shin,boot,x,.001,.345,.14,.152,.329)
        oval(foot,boot,x,-.068,.064,.151,.237,.124)
        band(foot,ink,-.004,.156,.238,.06,x,-.069)
        band(shin,iron if guard else hide,.443,.154,.172,.118,x)
        band(shin,seam,.492,.155,.175,.026,x)
        if guard:
            oval(shin,steel,x,-.125,.481,.142,.095,.159,8)
        oval(arm,cloth,.588*side,.028,1.869,.38,.175,.178)
        oval(arm,iron if guard else cloth,.434*side,.012,1.886,.243,.228,.222)
        if guard:
            for i in range(2):
                px = side*(.424+.142*i)
                oval(arm,steel,px,.022,1.926,.214,.252,.214-i*.042,8)
                band(arm,brass,1.894,.213,.255,.045,px,.022,8)
        oval(fore,skin if smith else boot,1.054*side,.031,1.87,.311,.129,.136)
        for px,r,c in [(.93,.154,seam),(1.197,.124,seam),(1.061,.143,steel if guard else hide)]:
            oval(fore,c,px*side,.027,1.87,.139 if px==1.061 else .048,r,r,8)
        oval(hand,boot if guard else skin,side*1.359,0,1.859,.152,.092,.108)
        oval(hand,boot if guard else skin,side*1.341,-.081,1.845,.081,.044,.056,6)
    # 등을 보이는 상점에서도 문장과 금속 가장자리를 볼 수 있는 덧옷.
    if guard or merchant or sage:
        drape = wine if guard else navy
        loft(t,drape,[(1.363,.246,.044,.274),(1.568,.357,.077,.27),(1.826,.365,.081,.282)],n=16,pleat=.08)
        for s in (-1,1):
            for i in range(4):
                oval(t,seam,s*(.042+.066*i),.344-.004*i*i,1.457+.052*i,.053,.024,.032,6)
            oval(t,brass,s*.254,.291,1.821,.066,.053,.066,8)
        oval(t,gold,0,.355,1.641,.112,.033,.15,6)
        oval(t,teal if sage else wine if merchant else navy,0,.381,1.641,.074,.024,.099,6)
        oval(t,gold,0,.399,1.641,.025,.016,.068,5)
    if merchant or sage:
        for s in (-1,1):
            loft("Hips",seam,[(.325,.027,.023,.432),(.681,.023,.018,.369),(1.099,.018,.016,.259)],s*.227,n=6)
        band("Hips",brass,.363,.508,.339,.021,0,.136,20)
    if smith:
        for i in range(6):
            oval(t,hide,.322-.123*i,.183+.026*min(i,5-i),1.441+.094*i,.105,.067,.088,7)
        band(h,boot,2.435,.24,.24,.057,0,.049)
    # 얼굴의 턱선, 코, 눈썹과 머리카락.
    loft(h,skin,[(2.092,.112,.131,-.057),(2.191,.189,.196,-.021),(2.37,.213,.213,0),(2.499,.174,.17,0),(2.563,.079,.082,0)])
    oval(h,hair,0,.079,2.367,.237,.214,.249)
    oval(h,skin,0,-.212,2.265,.042,.056,.066,6)
    for s in (-1,1):
        oval(h,skin,s*.197,0,2.271,.048,.039,.072,6)
        oval(h,ink,s*.084,-.201,2.313,.031,.012,.018,6)
        oval(h,hair,s*.085,-.203,2.356,.071,.022,.017,6)
        oval(h,hair,s*.178,-.074,2.324,.051,.089,.129,7)
        if smith:
            oval(h,brass,s*.102,-.198,2.452,.094,.052,.081,8)
            oval(h,teal,s*.102,-.231,2.452,.072,.039,.061,8)
    if merchant or sage or smith:
        loft(h,hair,[(1.877 if sage else 1.982,.052,.069,-.18),(2.085,.141,.162,-.111),(2.207,.204,.155,-.083)],n=14,pleat=.115)
        for s in (-1,1):
            oval(h,hair,s*.062,-.243,2.193,.086,.054,.042,7)
    # 시장에서 위쪽과 뒷모습으로도 직업을 읽을 수 있게 한다.
    if merchant or sage:
        band(h,cloth,2.447,.351,.324,.063,n=16)
        band(h,gold,2.471,.359,.331,.023,n=16)
        if merchant:
            oval(h,cloth,.036,.028,2.531,.327,.312,.151,16)
            for i in range(5):
                oval(h,linen,-.229-.046*i,.043*i,2.528+.063*i,.072,.061,.102,7)
            oval(h,gold,-.254,-.032,2.518,.071,.079,.07,8)
        else:
            loft(h,plum,[(2.45,.294,.276,0),(2.596,.236,.218,0),(2.774,.124,.135,.064),(2.884,.037,.053,.21)])
            band(h,brass,2.57,.259,.24,.052)
    if keeper or guard:
        oval(h,steel if guard else teal,0,.045,2.377,.269,.289,.291,12)
        band(h,brass,2.416,.279,.296,.042,0,.041)
        if guard:
            band(h,ink,2.309,.261,.299,.086)
            band(h,steel,2.199,.246,.283,.142)
            oval(h,brass,0,-.294,2.301,.041,.024,.168,6)
            for i in range(6):
                oval(h,wine,0,-.121+i*.099,2.704-.017*i*i,.061,.098,.144,8)
        else:
            loft(t,hide,[(1.276,.29,.17,0),(1.42,.384,.177,0),(1.828,.374,.19,0),(1.943,.282,.151,0)],0,.369,8)
            for s in (-1,1):
                band(t,boot,1.614,.049,.057,.566,s*.185,.527,6)
                band(t,linen,1.799,.082,.086,.567,s*.397,.414,8)
                band(t,brass,1.81,.086,.092,.067,s*.397,.414,8)
            oval(t,brass,0,.565,1.69,.086,.035,.092,6)


def export(role, source):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(next(SOURCE.rglob(source+".fbx"))),use_anim=False)
    arm = next(obj for obj in bpy.context.scene.objects if obj.type=="ARMATURE")
    for obj in list(bpy.context.scene.objects):
        if obj!=arm:
            bpy.data.objects.remove(obj,do_unlink=True)
    # 최초 임포트 때 메시와 동명인 Body 뼈를 언리얼이 Body1로 바꾸었다.
    arm.data.bones["Body"].name="Body1"
    for bone in arm.pose.bones:
        bone.matrix_basis.identity()
    bpy.context.view_layer.update()
    data=bpy.data.meshes.new(role)
    data.from_pydata(vertices,[],faces)
    assert not data.validate()
    obj=bpy.data.objects.new(role,data)
    bpy.context.collection.objects.link(obj)
    obj.parent=arm
    obj.matrix_parent_inverse=arm.matrix_world.inverted()
    obj.modifiers.new("Rig","ARMATURE").object=arm
    for bone,indices in groups.items():
        assert bone in arm.data.bones, bone
        obj.vertex_groups.new(name=bone).add(indices,1,"REPLACE")
    data.materials.append(bpy.data.materials.new("Guild"))
    layer=data.uv_layers.new()
    for loop in data.loops:
        layer.data[loop.index].uv=uv[loop.vertex_index]
    for poly in data.polygons:
        poly.use_smooth=len(poly.vertices)==4
    obj.select_set(True)
    arm.select_set(True)
    target=OUT/(role+".fbx")
    tmp=OUT/(role+".new.fbx")
    bpy.ops.export_scene.fbx(filepath=str(tmp),use_selection=True,object_types={'MESH','ARMATURE'},
                             add_leaf_bones=False,bake_anim=False,mesh_smooth_type='FACE',path_mode='STRIP')
    os.replace(tmp,target)
    print(role,len(data.loop_triangles))


if __name__ == "__main__":
    OUT.mkdir(parents=True,exist_ok=True)
    for role,(source,cloth,size) in roles.items():
        vertices,faces,uv,groups=[],[],[],{}
        outfit(role,cloth,size)
        export(role,source)
