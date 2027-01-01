# Blender에서 만든 배경의 로우폴리 FBX만 가져온다. 크기는 맵의 발자국에, 원점은 바닥 가운데에 맞춘다.
# 먼저 create_content.py를 실행하고 이 스크립트 다음에 MmoBuildMap을 실행한다.
import json
import math
import os
import runpy
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from leaf_light import fold_leaf_light

ART = Path(__file__).resolve().parents[2] / "art"
ROCKS = runpy.run_path(str(ART / "models/field/outcrops.py"))["ROCKS"]
ATLAS = "/Game/Environment/Frontier"
# (메시의 키 또는 변형, 맞출 것, m, 발자국(가로 Y, 세로 X. 길쭉한 것만), 바람에 흔들리는 cm(없으면 None)). 키와 발자국은
# mmo/data/MapObjectKinds.xlsx와 같고, <키>_<무엇>은 MmoBuildMap이 칸마다 고르는 같은 종류의 변형이다(102. MmoMapDecoration.cpp의 표).
ENVIRONMENT = [
    ("house_small", "width", 6.0, (6, 4), None),
    ("house_large", "width", 10.0, (10, 6), None),
    ("fence", "width", 4.0, (4, 1), None),
    ("tree", "height", 6.0, None, 18),
    ("tree_2", "height", 6.0, None, 18),
    ("tree_3", "height", 6.5, None, 18),
    ("tree_4", "height", 5.5, None, 18),
    ("tree_5", "height", 6.0, None, 18),
    ("tree_pine_1", "height", 6.5, None, 12),
    ("tree_pine_2", "height", 7.5, None, 12),
    ("tree_pine_3", "height", 7.0, None, 12),
    ("tree_birch_1", "height", 7.0, None, 18),
    ("tree_birch_2", "height", 7.5, None, 18),
    ("tree_dead_1", "height", 5.0, None, 6),
    ("tree_dead_2", "height", 5.5, None, 6),
    ("tree_dead_3", "height", 5.0, None, 6),
    ("mountain", "width", 10.0, None, None),
    ("mountain_2", "width", 10.0, None, None),
    ("mountain_3", "width", 10.0, None, None),
    ("grass", "height", 0.6, None, 6),
    ("grass_2", "height", 0.7, None, 6),
    ("grass_3", "height", 0.35, None, 4),
    ("rock", "height", 1.4, None, None),
    ("rock_2", "height", 1.2, None, None),
    ("rock_3", "height", 1.2, None, None),
    ("rock_4", "height", 1.3, None, None),
    ("rock_5", "height", 1.1, None, None),
    ("rock_large", "width", 4.0, (4, 3), None),
    ("rock_large_2", "width", 4.0, (4, 3), None),
    ("rock_large_3", "width", 4.0, (4, 3), None),
    ("rock_large_4", "width", 4.0, (4, 3), None),
    ("flower", "height", 0.6, None, 6),
    ("flower_2", "height", 0.7, None, 6),
    ("flower_planter", "height", 0.81, None, 3),
    # 마을의 소품(102).
    ("well", "width", 2.0, None, None),
    ("market_stand", "width", 3.0, (3, 2), None),
    ("market_stall", "width", 3.0, (3, 1), None),
    ("barrel", "height", 1.1, None, None),
    ("crate", "width", 0.9, None, None),
    ("cart", "width", 3.0, (2, 3), None),
    ("bench", "width", 2.0, (2, 1), None),
    ("hay", "height", 1.4, None, None),
    ("bags", "width", 0.9, None, None),
    ("cauldron", "width", 0.9, None, None),
    ("bonfire", "width", 1.8, None, None),
    ("bell_tower", "width", 3.0, None, None),
]
# 흩는 풀과 덤불(102. MmoBuildMap이 인스턴스 메시로 흩음): (이름, 맞출 것, m, 바람에 흔들리는 cm). 바람이 있으면 M_FrontierWind의 인스턴스를 쓴다.
MARKET = {"market_stand", "market_stall"}
SHRUBS = {"bush_1", "bush_2", "berries", "plant_1", "plant_4"}
TUFTS = {"plant_3", "meadow", "wheat"}
RUSTIC = {"fence", "stump", "log", "pebble", "barrel", "cart", "bags", "cauldron", "bonfire", "bench"}
# 채집 광맥. 광석의 깎인 면마다 노멀이 다르다.
LODES = {"gather_copper", "gather_iron"}
FOLIAGE_MESHES = [
    ("bush_1", "height", 1.2, 4),
    ("bush_2", "height", 1.1, 4),
    ("berries", "height", 1.2, 4),
    ("plant_1", "width", 1.0, 5),
    ("plant_3", "height", 0.8, 5),
    ("plant_4", "width", 1.4, 5),
    ("stump", "width", 1.1, 0),
    ("log", "width", 2.4, 0),
    ("pebble", "width", 0.5, 0),
    ("twig", "height", 0.9, 3),
    ("wheat", "height", 1.0, 8),
    ("meadow", "height", 0.42, 4),
]
# 채집물과 바닥 아이템은 게임이 구별하는 경로를 유지한다.
PROPS = [
    ("gather_pine", "height", 6.0, 12),
    ("gather_oak", "height", 5.5, 18),
    ("gather_copper", "width", 1.6, 0),
    ("gather_iron", "width", 1.6, 0),
    ("gather_mugwort", "height", 0.8, 4),
    ("gather_ginseng", "width", 0.9, 4),
    ("ground_item", "width", 0.6, 0),
    ("SM_GoldPile", "width", .52, 0),
]

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def save(asset):
    if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def texture(path, folder, kind, *, ground=False):
    name = path.stem
    task = unreal.AssetImportTask()
    task.filename = str(path)
    task.destination_path = folder
    task.automated = True
    task.replace_existing = True
    tools.import_asset_tasks([task])
    tex = unreal.load_asset(f"{folder}/{name}")
    if not tex:
        raise RuntimeError(name)
    if kind == "Normal":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("flip_green_channel", True)
    if kind in ("ORME", "ORM"):
        # 지면의 네 채널은 서로 다른 값이다. 물가와 금속 경계가 색 블록으로 깨지는 것을 줄인다.
        settings = unreal.TextureCompressionSettings
        tex.set_editor_property("compression_settings", settings.TC_BC7 if ground else settings.TC_MASKS)
    tex.set_editor_property("srgb", kind == "BaseColor")
    if kind == "BaseColor":
        # 비스듬히 보는 지면과 나뭇잎의 무늬를 보존한다. 법선과 마스크에는 적용하지 않는다.
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SHARPEN2)
    if ground or folder == ATLAS:
        # Android에서 1024로 줄이지 않는 무리(DefaultDeviceProfiles.ini).
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PROJECT01)
    save(tex)
    return tex


# 스스로 빛나는 소품. 양수는 불꽃, 음수는 초록 유리다(M_BattleProp의 Fire).
PROP_FIRE = {"SM_BattleFireBowl": 1., "SM_BattleWispCage": -1.}
CANOPY_MATERIALS = ("M_Frontier", "M_FrontierWind", "M_BattleProp", "M_Cherry", "M_Willow", "M_Fir")


def configure_aperture(mat, mask):
    """캐릭터의 화면상 크기에 맞춘다. 여러 겹의 나뭇가지도 같은 경계를 공유한다."""
    canopy = mat.get_name() in CANOPY_MATERIALS
    profile = canopy or mat.get_name() in ("M_AstralRelic", "M_SunPillar")
    # 가지는 위쪽으로 갈수록 넓게 걷는다. 닫힌 타원으로 자르면 수관 위에 고리가 남는다.
    crown = """
if (Silhouette > .5 && Silhouette < 1.5) {
    float2 P = Delta / Scale;
    float2 Q = (Delta - Foe.xy) / (Scale * Wide);
    P.x *= 1.14 + clamp(P.y, -.22, 0.);
    Q.x *= .93 + clamp(Q.y, -.18, 0.);
    Aperture = 1. - smoothstep(.066, .158, length(float2(P.x, max(0., P.y) * .81)));
    Window = 1. - smoothstep(.071, .163, length(float2(Q.x, max(0., Q.y) * .85)));
}
""" if canopy else ""
    # 좁은 독립 기둥은 밑동만 남긴다. 꼭대기와 몸통이 한꺼번에 흐려진다.
    column = """
if (Silhouette > 1.5) {
    float ColumnZ = GetTranslatedWorldPosition(Parameters).z - GetActorTranslatedWorldPosition(Parameters).z;
    Reveal = max(Reveal, max(Gone, Shown) * smoothstep(48., 125., ColumnZ));
}
""" if mat.get_name() in ("M_BattleProp", "M_AstralRelic", "M_SunPillar") else ""
    # 발아래 나루 판자와 별문 문턱은 남기고 그 위로 솟은 기둥이나 장식만 걷어 낸다.
    footing = """
float Height = GetTranslatedWorldPosition(Parameters).z - GetActorTranslatedWorldPosition(Parameters).z;
Reveal *= smoothstep(23., 52., Height);
""" if mat.get_name() in ("M_BattleProp", "M_SunPillar", "M_Pharaoh") else ""
    # 장터의 바구니와 진열대는 남기고 머리를 가리는 천막에만 좁은 창을 낸다.
    awning = """
if (Silhouette > 2.5 && Silhouette < 3.5) {
    float AwningZ = GetTranslatedWorldPosition(Parameters).z - GetActorTranslatedWorldPosition(Parameters).z;
    float2 AwningXY = Delta / Scale;
    float Slit = 1. - smoothstep(.052, .088, length(float2(AwningXY.x * 1.39, (AwningXY.y + .011) * .90)));
    Reveal = Gone * Slit * smoothstep(128., 188., AwningZ);
}
""" if mat.get_name() == "M_Frontier" else ""
    mask.set_editor_property("code", """
#if SHADOW_DEPTH_SHADER
return Shape - .35;
#else
float3 Nearby = """ + ("Branch" if canopy else "float3(0., 0., 0.)") + """;
if ((Gone <= 0. && Foe.z <= 0. && Nearby.z <= 0.) || Shape < .35) return Shape - .35;
float2 Size = View.ViewSizeAndInvSize.xy;
float2 Pixel = Parameters.SvPosition.xy - View.ViewRectMin.xy;
float2 Delta = (Pixel - .5 * Size) / Size.y;
float Scale = clamp(abs(ResolvedView.ViewToClip[1][1]) * 667. / max(PivotDepth, 1100.), .71, 3.3);
float Aperture = 1. - smoothstep(.064, .095, length(Delta * float2(1.27,.815)) / Scale);
// Foe.z는 1까지 걷히는 정도, 그 위로는 큰 대상에 맞춘 구멍의 배율이다.
float Wide = max(1., Foe.z);
float Shown = saturate(Foe.z);
float Window = 1. - smoothstep(.069, .106, length((Delta - Foe.xy) * float2(.937,.85)) / (Scale * Wide));
""" + crown + """
float Reveal = max(Gone * Aperture, Shown * Window);
if (Nearby.z > 0.) {
    float2 D = (Delta - Nearby.xy) / Scale;
    float Radius = length(float2(D.x * .91, max(0., D.y) * .98));
    Reveal = max(Reveal, Nearby.z * (1. - smoothstep(.096, .164, Radius)));
}
""" + column + footing + awning + """
float Phase = View.TemporalAAParams.y > 1. ? frac(View.TemporalAAParams.x * .61803399) : 0.;
float Noise = frac(52.982 * frac(dot(floor(Pixel), float2(.06711056,.00583715))) + Phase);
return min(Shape - .35, 1. - Reveal - (.001 + .998 * Noise));
#endif
""")
    # 기존 에셋은 앞쪽 입력부터 연결돼 있다. 새 입력만 뒤에 붙여 이전 재질 참조를 보존한다.
    slots = [("PivotDepth", "CameraToBody", 4), ("Foe", "CombatOpening", 5)]
    if canopy:
        slots.append(("Branch", "BranchOpening", 9))
    if profile:
        slots.append(("Silhouette", "OccluderProfile", 13))
    pins = list(mask.get_editor_property("inputs"))
    names = ["Shape", "Gone", *(row[0] for row in slots)]
    if len(pins) < 2 or [str(pin.get_editor_property("input_name")) for pin in pins] != names[:len(pins)]:
        raise RuntimeError(f"Unexpected fade inputs on {mat.get_name()}")
    for index, (name, parameter, start) in enumerate(slots, 2):
        if index < len(pins):
            continue
        vector = name not in ("PivotDepth", "Silhouette")
        kind = unreal.MaterialExpressionVectorParameter if vector else unreal.MaterialExpressionScalarParameter
        node = materials.create_material_expression(mat, kind, -840, 325 + 235 * index)
        node.set_editor_property("parameter_name", parameter)
        node.set_editor_property("use_custom_primitive_data", True)
        node.set_editor_property("primitive_data_index", start)
        if vector:
            node.set_editor_property("default_value", unreal.LinearColor(0., 0., 0., 0.))
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        mask.set_editor_property("inputs", [*pins, pin])
        if not materials.connect_material_expressions(node, "", mask, name):
            raise RuntimeError(f"Cannot connect {name} on {mat.get_name()}")
        pins = list(mask.get_editor_property("inputs"))


def connect_fade(mat, pigment):
    """카메라를 가린 건물과 나무가 캐릭터를 드러내도록 3번 슬롯의 페이드를 읽는다."""
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", 0.0)
    fade = materials.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -840, 560)
    fade.set_editor_property("parameter_name", "Fade")
    fade.set_editor_property("use_custom_primitive_data", True)
    fade.set_editor_property("primitive_data_index", 3)
    mask = materials.create_material_expression(mat, unreal.MaterialExpressionCustom, -350, 550)
    mask.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    pins = [unreal.CustomInput(), unreal.CustomInput()]
    pins[0].set_editor_property("input_name", "Shape")
    pins[1].set_editor_property("input_name", "Gone")
    mask.set_editor_property("inputs", pins)
    configure_aperture(mat, mask)
    if not (materials.connect_material_expressions(pigment, "A", mask, "Shape")
            and materials.connect_material_expressions(fade, "", mask, "Gone")
            and materials.connect_material_property(mask, "", unreal.MaterialProperty.MP_OPACITY_MASK)):
        raise RuntimeError("Cannot connect occlusion fade")


def make_material(textures, wind):
    name = "M_FrontierWind" if wind else "M_Frontier"
    path = f"{ATLAS}/{name}"
    if assets.does_asset_exist(path):
        mat = unreal.load_asset(path)
        materials.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, ATLAS, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)

    def node(cls, x, y):
        return materials.create_material_expression(mat, cls, x, y)

    def link(source, pin, dest, socket):
        if not materials.connect_material_expressions(source, pin, dest, socket):
            raise RuntimeError(f"Cannot link {pin} to {socket}")

    def wire(source, pin, output):
        if not materials.connect_material_property(source, pin, output):
            raise RuntimeError(f"Cannot connect {pin} to {output}")

    def formula(code, inputs, y, scalar=False):
        expr = node(unreal.MaterialExpressionCustom, -350, y)
        expr.set_editor_property("code", code)
        kind = unreal.CustomMaterialOutputType
        expr.set_editor_property("output_type", kind.CMOT_FLOAT1 if scalar else kind.CMOT_FLOAT3)
        pins = []
        for key, _, _ in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", key)
            pins.append(pin)
        expr.set_editor_property("inputs", pins)
        for key, src, port in inputs:
            link(src, port, expr, key)
        return expr

    def sample(kind, sampler, y):
        expr = node(unreal.MaterialExpressionTextureSample, -1120, y)
        expr.set_editor_property("texture", textures[kind])
        expr.set_editor_property("sampler_type", sampler)
        if wind and kind != "ORME":
            # 카메라가 멀어 두 단계 흐린 밉을 읽으면 잎이 뭉개진다. 시간축 안티에일리어싱이 깜박임을 거르므로 한 단계 또렷하게 읽는다.
            expr.set_editor_property("mip_value_mode", unreal.TextureMipValueMode.TMVM_MIP_BIAS)
            expr.set_editor_property("const_mip_value", -1)
        return expr

    channels = unreal.MaterialSamplerType
    outputs = unreal.MaterialProperty
    pigment = sample("BaseColor", channels.SAMPLERTYPE_COLOR, -650)
    normal = sample("Normal", channels.SAMPLERTYPE_NORMAL, -280)
    packed = sample("ORME", channels.SAMPLERTYPE_MASKS, 40)
    vertex = node(unreal.MaterialExpressionVertexColor, -850, -380)
    # 같은 풀과 나무도 위치에 따라 색을 달리하고, 지면에 가까운 잎의 밝기는 낮춘다.
    coord = node(unreal.MaterialExpressionTextureCoordinate, -840, 700)
    pos = node(unreal.MaterialExpressionWorldPosition, -840, 890)
    foot = node(unreal.MaterialExpressionActorPositionWS, -840, 990)
    size = node(unreal.MaterialExpressionObjectRadius, -840, 1190)
    # 쑥처럼 잎이 은빛인 식물(MI_Herb)만 1로 둔다.
    silver = node(unreal.MaterialExpressionScalarParameter, -840, 1290)
    silver.set_editor_property("parameter_name", "Silver")
    # 투명한 잎 묶음에 구운 가림은 줄기보다 완화한다. 구멍을 포함한 사각 면끼리의 가림이기 때문이다.
    shaded = formula("""
float Band = (1.-UV.y)*8.;
float Leaf = step(5.,Band)*(1.-step(7.,Band));
float2 M = Pos.xy*.01;
float Patch = saturate(.5 + .29*sin(M.x*.8+M.y*.4) + .25*sin(M.y*1.37-M.x*.41));
float3 Tint = lerp(float3(.46,.78,.60),float3(.72,.90,.50),Patch);
// 흰 꽃과 마른 줄기, 회벽이 햇빛에서 하얗게 뭉치지 않게 밝은 안료를 누른다.
float Y = dot(Color,float3(.2126,.7152,.0722));
Color *= lerp(1.04,.50,smoothstep(.12,.62,Y))*lerp(1.,.62,smoothstep(.42,.75,Y));
// 매끈한 줄기와 돌기둥에 세로로 갈라진 결과 얼룩을 새긴다. 폭은 화면의 서너 픽셀이다.
float Fissure = sin(Pos.x*.62+1.7*sin(Pos.z*.043+Pos.y*.05))*sin(Pos.y*.66+1.5*sin(Pos.z*.051+Pos.x*.04));
float Blot = sin(Pos.x*.071+Pos.z*.049+2.*sin(Pos.y*.037))*sin(Pos.y*.063-Pos.z*.058);
Color *= lerp(1.,(.62+.46*smoothstep(-.55,.35,Fissure))*(.86+.22*Blot),(1.-Leaf)*smoothstep(.10,.30,Y));
// 바위 조각과 그루터기의 단면은 흙빛으로 가라앉힌다. 칸 번호는 surfaces.py의 NAMES와 같다.
float Slot = floor(frac(UV.x)*8.)+8.*floor(Band);
if (Slot >= 32. && Slot < 37.) Color *= .56;
if (Slot == 14.) Color = lerp(Y.xxx,Color,.50)*.34;
#if !LEAFY
// 호두·참·삼나무 껍질은 햇빛에서 벽돌처럼 붉어진다.
if (Slot >= 8. && Slot < 12.) Color = lerp(Y.xxx,Color,.46)*float3(.74,.80,.74);
#endif
#if LEAFY
// 나무의 줄기는 젖은 껍질처럼 어둡고 덜 붉다. 열매(포도주색 칸)는 제 색을 지킨다.
Color = lerp(Color, lerp(Y.xxx,Color,.34)*float3(1.,.97,.90)*lerp(.70,.26,smoothstep(.08,.42,Y))*lerp(.55,1.,smoothstep(-.6,.5,Fissure)), (1.-Leaf)*(Slot != 24.));
if (Slot == 24.) Color *= 1.2;
#endif
float3 Base = Color * lerp(.19,1.,Contact) * (.50 + .50 * Cavity*Cavity);
float Rise = smoothstep(.05,.92,frac(Band));
float3 Crown = lerp(dot(Color,float3(.3,.59,.11)),Color,.95) * Tint * (.62 + .34*Rise) * lerp(.69,1.,Contact);
// 나무의 수관은 잎 덩어리마다 속과 아래가 어둡고 겉이 밝다(정점 색의 초록, forms.py의 crown). 흩은 덤불과 풀(액터가 멀리 있거나 작음)은 그대로 둔다.
float3 D = Pos-Foot;
// 바늘잎 사이의 짙은 틈을 더 벌린다. 멀리서 수관이 회녹색 한 덩어리로 뭉개지지 않는다.
if (dot(D,D) < 810000. && Size > 170.) Crown *= clamp(pow(Y/.085,.75),.30,1.35)*Cavity * (.24 + 1.75*Lobe);
else {
    // 들꽃의 색은 풀과 함께 누르지 않는다. 풀빛보다 붉거나 푸른 안료와 흰 안료만 꽃으로 본다.
    float Petal = smoothstep(.03,.11,max(Color.r,Color.b)-Color.g)*smoothstep(.10,.26,max(Color.r,Color.b));
    Petal = max(Petal, smoothstep(.13,.22,Color.b));
    // 옅은 연두 잎은 풀밭에서 상추처럼 하얗게 뜬다. 밝은 잎일수록 누르고 밑동을 그늘지게 한다.
    float Pale = smoothstep(.07,.24,dot(Color,float3(.2126,.7152,.0722)))*(1.-Petal);
    Crown = lerp(Crown*.80*lerp(1.,lerp(.30,.66,Rise),Pale), Color*1.25*lerp(.69,1.,Contact), Petal);
    Crown = lerp(Crown, lerp(Y.xxx,Color,.42)*float3(.74,1.16,.92)*(.50+.72*Rise)*lerp(.5,1.,Contact), Silver);
}
return lerp(Base,Crown,Leaf);
""".replace("LEAFY", str(int(wind))), [("Color", pigment, "RGB"), ("Contact", vertex, "R"), ("Lobe", vertex, "G"), ("Cavity", packed, "R"), ("UV", coord, ""), ("Pos", pos, ""), ("Foot", foot, ""), ("Size", size, ""), ("Silver", silver, "")], -660)
    wire(shaded, "", outputs.MP_BASE_COLOR)
    mat.set_editor_property("tangent_space_normal", not wind)
    if wind:
        # 잎 판마다 따로 빛을 받으면 나무가 판지 묶음처럼 보인다. 나무의 정점 노멀은 잎 덩어리의 바깥을 보므로 앞뒤를 뒤집지 않고 쓰고, 풀은 땅과 같은 쪽을 본다.
        bent = formula("""
float Band = (1.-UV.y)*8.;
float Leaf = step(5.,Band)*(1.-step(7.,Band));
float3 W = normalize(mul(Bump,Parameters.TangentToWorld))*Parameters.TwoSidedSign;
float3 D = Pos-Foot;
if (dot(D,D) < 810000. && Size > 170.) return normalize(mul(Bump*float3(.75,.75,1.),Parameters.TangentToWorld));
return normalize(lerp(W,float3(0.,0.,1.),Leaf*(Band < 6. ? .46 : .55)));
""", [("Bump", normal, "RGB"), ("UV", coord, ""), ("Pos", pos, ""), ("Foot", foot, ""), ("Size", size, "")], -290)
        wire(bent, "", outputs.MP_NORMAL)
    else:
        wire(normal, "RGB", outputs.MP_NORMAL)
    wire(packed, "R", outputs.MP_AMBIENT_OCCLUSION)
    wire(packed, "G", outputs.MP_ROUGHNESS)
    wire(packed, "B", outputs.MP_METALLIC)
    lit = formula("return Color * Glow * 2.55;",
                  [("Color", pigment, "RGB"), ("Glow", packed, "A")], -430)
    wire(lit, "", outputs.MP_EMISSIVE_COLOR)
    connect_fade(mat, pigment)
    if wind:
        # 잎의 뒷면을 밝히는 빛은 줄기와 수관을 가르고 잎맥에서는 덜 통과한다.
        # 모바일 렌더러는 투과광을 그림자로 줄이지 않아 수관 안쪽이 평평해진다. 그래서 양을 낮춘다(다른 나무도 같음).
        scatter = formula("""
float Band = (1.-UV.y)*8.;
float Leaf = step(5.,Band)*(1.-step(7.,Band));
float Thin = lerp(.32,.82,smoothstep(.1,.97,frac(Band))) * lerp(.48,1.,Occlusion);
return saturate(Skin*float3(.92,.90,.50)) * Leaf * Thin * (FEATURE_LEVEL > FEATURE_LEVEL_ES3_1 ? 1. : .30);
""", [("Skin", shaded, ""), ("UV", coord, ""), ("Occlusion", packed, "R")], -119)
        wire(scatter, "", outputs.MP_SUBSURFACE_COLOR)
        sway = node(unreal.MaterialExpressionScalarParameter, -840, 500)
        sway.set_editor_property("parameter_name", "Sway")
        time = node(unreal.MaterialExpressionTime, -840, 1090)
        offset = formula("""
float Band = (1.-UV.y)*8.;
float Tip = step(5.,Band)*(1.-step(7.,Band))*frac(Band);
float Phase = dot(Pos.xy,float2(.013,.009));
float Wave = sin(Clock*1.7+Phase)+.27*sin(Clock*3.8+Phase*1.7);
return float3(.58,.32,.09)*Wave*Sway*Tip*Tip;
""", [("Sway", sway, ""), ("UV", coord, ""), ("Pos", pos, ""), ("Clock", time, "")], 630)
        wire(offset, "", outputs.MP_WORLD_POSITION_OFFSET)
        fold_leaf_light(mat)
    materials.recompile_material(mat)
    save(mat)
    return mat


def wind_material(parent, value):
    name = f"MI_Wind_{value}"
    path = f"{ATLAS}/{name}"
    if assets.does_asset_exist(path):
        inst = unreal.load_asset(path)
    else:
        inst = tools.create_asset(name, ATLAS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(inst, parent)
    materials.set_material_instance_scalar_parameter_value(inst, "Sway", float(value))
    save(inst)
    return inst


def import_mesh(path, folder, scale=1.0, yaw=0.0, translation=(0.0, 0.0, 0.0), *, tangents=False):
    if not os.path.isfile(path):
        raise RuntimeError(f"{path} is missing")
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("import_animations", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = options.get_editor_property("static_mesh_import_data")
    authored_normals = path.stem in ROCKS or path.stem in MARKET or path.stem in SHRUBS | TUFTS or path.stem in RUSTIC | LODES or path.stem.startswith(("tree", "gather_oak", "gather_pine")) or path.stem in (
        "SM_Detail02", "SM_Detail03", "SM_Detail04", "SM_Detail07", "SM_Detail08", "SM_Detail09", "SM_Detail10")
    if authored_normals:
        data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    elif tangents:
        data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    data.set_editor_property("combine_meshes", True)
    # 충돌과 이동은 맵의 상자 및 서버 격자가 담당한다.
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("import_uniform_scale", scale)
    data.set_editor_property("import_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    data.set_editor_property("import_translation", unreal.Vector(*translation))
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    data.set_editor_property("generate_lightmap_u_vs", False)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(path))
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    # FBX 재임포트는 새 옵션보다 에셋에 이미 저장된 노멀 설정을 우선한다.
    if (tangents or authored_normals) and assets.does_asset_exist(f"{folder}/{path.stem}"):
        stored = unreal.load_asset(f"{folder}/{path.stem}").get_editor_property("asset_import_data")
        stored.set_editor_property("normal_import_method", data.get_editor_property("normal_import_method"))
    task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    meshes = [p for p in task.get_editor_property("imported_object_paths") if isinstance(unreal.load_asset(p), unreal.StaticMesh)]
    if len(meshes) != 1:
        raise RuntimeError(f"{path} did not import as one static mesh: {meshes}")
    return unreal.load_asset(meshes[0])


LOOT = ("ground_item", "SM_GoldPile")


def battle_distances(mesh):
    # 0번은 bake.py가 이미 줄인 모델로, 카메라를 30 m 안으로 당겼을 때만 쓴다. 기본 거리(36.5 m)에서는 1번과 그림이 같다.
    # 5.47은 화각 36도에서 (공 반지름 ÷ 거리)를 화면 크기로 바꾸는 값이다. 엔진은 화각 90도를 기준으로 거리를 재서
    # 90/36을 곱하지 않으면 75 m에서야 바뀐다. 휴대폰의 그림자는 거리와 상관없이 2번이 그린다(AMmoMapObject).
    # 나무는 잎이 많아 그림자가 가장 무거우므로 더 줄인다. 전나무의 잎은 화면에서 42%로 줄이면 각져 보여 70%를 남긴다.
    tree = mesh.get_name() in ("SM_BattleCherry", "SM_BattleWillow", "SM_BattleFir")
    near = 5.47 * mesh.get_bounds().sphere_radius / 3000. * 90. / 36.
    set_distances(mesh, ((1., 2. * near), (.7 if mesh.get_name() == "SM_BattleFir" else .42 if tree else .6, near), (.2 if tree else .28, .1), (.1, .045)))


def shadow_steps(mesh):
    # 마을 건물과 우물은 화면에 늘 원본으로 나온다. 1번과 2번은 휴대폰의 그림자가 쓴다(AMmoMapObject).
    set_distances(mesh, ((1., 1.), (.5, .1), (.28, .045)))


def set_distances(mesh, levels):
    options = unreal.StaticMeshReductionOptions()
    options.set_editor_property("auto_compute_lod_screen_size", False)
    settings = []
    for fraction, screen in levels:
        lod = unreal.StaticMeshReductionSettings()
        lod.set_editor_property("percent_triangles", fraction)
        lod.set_editor_property("screen_size", screen)
        settings.append(lod)
    options.set_editor_property("reduction_settings", settings)
    editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    (editor or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)).set_lods(mesh, options)
    if mesh.get_num_lods() != len(levels):
        raise RuntimeError(f"Missing LODs: {mesh.get_name()}")


# 잎의 알파가 실제로 뚫려 있는 재질과 메시. 나머지는 알파가 모두 1이라 몸을 가릴 때만 구멍이 필요하다.
CUTOUTS = ("M_FrontierWind", "M_Cherry", "M_Willow", "M_Fir", "hay", "house_large", "house_small")


def solid(material, key):
    """같은 그림의 불투명한 자식. 마스크 재질은 휴대폰이 가려진 픽셀을 미리 버리지 못한다. 몸을 가릴 때만 부모로 바꾼다(AMmoMapObject::SetOpening)."""
    base = material.get_base_material()
    if base.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_MASKED or base.get_name() in CUTOUTS or key in CUTOUTS:
        return material
    folder, name = material.get_path_name().split(".")[0].rsplit("/", 1)
    name = name.removeprefix("MI_").removeprefix("M_")
    path = f"{folder}/MI_{name}_Solid"
    inst = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        f"MI_{name}_Solid", folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(inst, material)
    overrides = inst.get_editor_property("base_property_overrides")
    overrides.set_editor_property("override_blend_mode", True)
    overrides.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    inst.set_editor_property("base_property_overrides", overrides)
    materials.update_material_instance(inst)
    save(inst)
    return inst


def bind_single_material(mesh, material):
    """FBX가 한 섹션을 쓸 때 옛 슬롯을 비우고 실제 면에 재질을 적용한다."""
    if mesh.get_num_sections(0) != 1:
        raise RuntimeError(f"Expected a single material section on {mesh.get_name()}")
    slots = mesh.get_editor_property("static_materials")
    editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    editor = editor or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    index = editor.get_lod_material_slot(mesh, 0, 0)
    if index not in range(len(slots)):
        raise RuntimeError(f"Invalid material index on {mesh.get_name()}: {index}")
    if len(slots) != 1:
        unreal.log(f"Retaining slot {index} of {len(slots)} on {mesh.get_name()}")
        mesh.set_editor_property("static_materials", [slots[index]])
        editor.set_lod_material_slot(mesh, 0, 0, 0)
    mesh.set_material(0, solid(material, mesh.get_name()))


def bring(path, root, name, fit, meters, footprint, material):
    # 임시 경로에서 크기부터 잰 뒤 기존 메시의 경로에 저장한다.
    target = f"{root}/{name}"
    folder = "/Game/FrontierMeasure"
    first = import_mesh(path, folder)
    bounds = first.get_bounds()
    extent = bounds.box_extent
    origin = bounds.origin
    size = extent.z * 2.0 if fit == "height" else max(extent.x, extent.y) * 2.0
    scale = meters * 100.0 / size
    # 발자국의 긴 변(가로 = Y)과 모델의 긴 변이 다르면 90° 돈다.
    yaw = 90.0 if footprint and (footprint[0] > footprint[1]) != (extent.y > extent.x) else 0.0
    # 바닥의 가운데를 원점으로: 크기 배수를 곱하고 돈 뒤의 자리를 뺀다(가져오기는 v' = R(s v) + T).
    # 나무는 수관이 한쪽으로 기울어도 서버의 자리에 밑동이 서야 한다.
    trunk = 0. if name.startswith(("tree", "gather_oak", "gather_pine")) else 1.
    cx, cy, bottom = origin.x * scale * trunk, origin.y * scale * trunk, (origin.z - extent.z) * scale
    radians = math.radians(yaw)
    rx, ry = cx * math.cos(radians) - cy * math.sin(radians), cx * math.sin(radians) + cy * math.cos(radians)
    unreal.EditorAssetLibrary.delete_asset(first.get_path_name())
    # 기존 레벨의 참조를 유지하면서 새 높이와 피벗을 재임포트 설정에도 반영한다.
    if assets.does_asset_exist(target):
        original = unreal.load_asset(target)
        stored = original.get_editor_property("asset_import_data")
        # 엔진에서 직접 만들었던 금화는 첫 FBX 임포트에 쓸 경로가 없다. 무인 실행에서 파일 대화상자를 띄우지 않는다.
        if name == "SM_GoldPile" and (not stored or not Path(stored.get_first_filename()).is_file()):
            stored = unreal.FbxStaticMeshImportData(outer=original)
            stored.scripted_add_filename(str(path), 0, "")
            stored.set_editor_property("combine_meshes", True)
            stored.set_editor_property("generate_lightmap_u_vs", False)
            original.set_editor_property("asset_import_data", stored)
            if not Path(stored.get_first_filename()).is_file():
                raise RuntimeError(f"Missing FBX reimport source for {target}")
        if isinstance(stored, unreal.FbxStaticMeshImportData):
            stored.set_editor_property("import_uniform_scale", scale)
            stored.set_editor_property("import_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
            stored.set_editor_property("import_translation", unreal.Vector(-rx, -ry, -bottom))
            stored.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    mesh = import_mesh(path, root, scale, yaw, (-rx, -ry, -bottom))
    bind_single_material(mesh, material)
    if name in LOOT:
        # 동전과 주머니는 화면에서 작아질 때만 주름과 각인을 줄인다.
        set_distances(mesh, ((1., 1.), (.47, .095), (.18, .044)))
    if name in SHRUBS:
        # 잎 외곽이 사라지지 않도록 가까운 범위는 유지하고 멀리서 가지 단계를 줄인다.
        set_distances(mesh, ((1., 1.), (.69, .109), (.41, .054)))
    if name in MARKET:
        # 기본 시점에서는 얇은 처마와 진열품을 보존한다.
        set_distances(mesh, ((1., 1.), (.58, .128), (.21, .059)))
    if name == "hay":
        set_distances(mesh, ((1., 1.), (.46, .128), (.18, .054)))
    if name in ROCKS:
        set_distances(mesh, ((1., 1.), (.54, .128), (.22, .049)))
    save(mesh)
    final = mesh.get_bounds()
    actual = final.box_extent.z if fit == "height" else max(final.box_extent.x, final.box_extent.y)
    if abs(actual * 2 - meters * 100) > 1 or abs(final.origin.z - final.box_extent.z) > 1:
        raise RuntimeError(f"Unexpected scale or pivot on {target}: {actual}, {final.origin.z}")
    if name == "hay" and max(final.box_extent.x, final.box_extent.y) > 49.:
        raise RuntimeError("Sheaf exceeds the one-metre footprint")
    unreal.log(f"[frontier] {target} {mesh.get_num_triangles(0)} triangles {material.get_name()}")


def graph(mat):
    def node(cls, x, y):
        return materials.create_material_expression(mat, cls, x, y)

    def connect(start, pin, end, target):
        if not materials.connect_material_expressions(start, pin, end, target):
            raise RuntimeError(f"Cannot connect {pin} to {target}")

    def output(start, pin, target):
        if not materials.connect_material_property(start, pin, target):
            raise RuntimeError(f"Cannot connect {target}")

    def code(x, y, result, shader, **links):
        expr = node(unreal.MaterialExpressionCustom, x, y)
        expr.set_editor_property("output_type", result)
        expr.set_editor_property("code", shader)
        pins = []
        for key in links:
            item = unreal.CustomInput()
            item.set_editor_property("input_name", key)
            pins.append(item)
        expr.set_editor_property("inputs", pins)
        for key, (source, channel) in links.items():
            connect(source, channel, expr, key)
        return expr

    return node, connect, output, code


ASTRAL_PROPS = ("SM_BattleOrrery", "SM_BattleStarColumn")
QUARRY_PROPS = ("SM_BattleOutcrop", "SM_BattleOreCart")


def astral_finish(mat, vertex, base, normal, orm, grit, weathered):
    """천구의와 기둥에서만 청금석·금상감·수정의 표면을 나눈다. 위치는 소품 밑면 기준 cm다."""
    node, connect, output, code = graph(mat)
    types = unreal.CustomMaterialOutputType
    armillary = node(unreal.MaterialExpressionScalarParameter, -1240, -1350)
    armillary.set_editor_property("parameter_name", "Armillary")
    # 복원한 두 단은 별도 UV 구간에 있다. 이곳에 원본 고리의 바탕이나 법선이 반복되지 않게 한다.
    uv = node(unreal.MaterialExpressionTextureCoordinate, -1270, -1490)
    zones = code(-870, -1310, types.CMOT_FLOAT4, """
float blue = smoothstep(.043,.20,Paint.b - max(Paint.r, Paint.g));
float stone = smoothstep(1.25,1.75,Coord.x);
float trim = smoothstep(3.25,3.75,Coord.x);
// 기둥 위 수정의 아랫부분에는 금색이 섞여 있다. 원석과 받침의 높이를 함께 확인한다.
float foot = smoothstep(561.8,563.4,P.z)*(1.-smoothstep(30.,36.,length(P.xy)));
float jewel = (1.-Sphere)*max(foot,blue*smoothstep(558.,564.,P.z));
float star = Sphere * (1.-stone) * smoothstep(.43,.69,Paint.b) * (1.-smoothstep(111.,142.,length(P.xy)));
float r = length(P.xy);
float aa = clamp(fwidth(r), .4, 4.);
float d = min(abs(r-208.)-2.6, min(abs(r-222.)-1.3, abs(r-300.)-2.2));
float2 oct = abs(P.xy);
float axis = min(min(oct.x,oct.y), abs(oct.y-oct.x)*.7071);
float arrow = axis + .48*abs(r-246.) - 9.;
d = min(d, min(arrow, max(axis-1.1,abs(r-263.)-37.)));
float inlay = max(trim, stone * (1.-smoothstep(-aa,aa,d)));
// 대리석 접시에 바깥 테 두 줄과 방위 눈금을 새긴다. 천구의의 원형 받침은 그대로 둔다.
float bowl = (1.-Sphere)*(1.-smoothstep(.37,1.37,abs(P.z-561.58)))*(1.-smoothstep(70.,74.,r));
float spoke = abs(axis-.38*(57.-r))-.65;
float rose = max(max(33.-r,r-58.),spoke);
float circle = min(abs(r-62.)-1.16,abs(r-67.5)-.59);
float starRing = min(min(rose,circle),abs(r-35.)-1.);
float stroke = 1.-smoothstep(-aa*.7,aa*.7,starRing);
inlay = max(inlay,bowl*stroke);
return float4(stone,jewel,star,inlay);
""", Paint=(base, "RGB"), P=(vertex, ""), Sphere=(armillary, ""), Coord=(uv, ""))
    # 6면체의 옆면과 끝면을 나눠 기존의 작은 파편과 함께 탄젠트 공간에 합성한다.
    planes = code(-991, -1685, types.CMOT_FLOAT3, """
float2 xy = P.xy + float2(1.75,0.);
float angle = (floor(atan2(xy.y,xy.x+.001)*.95492966+.34)+.16)*1.04719755;
float tip = smoothstep(622.,626.,P.z);
return normalize(float3(cos(angle),sin(angle),lerp(.025,.72,tip)));
""", P=(vertex, ""))
    basis = node(unreal.MaterialExpressionTransform, -745, -1690)
    basis.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    basis.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    connect(planes, "", basis, "")
    clean = code(-555, 235, types.CMOT_FLOAT3, """
float3 localFace = mul(Parameters.TangentToWorld,Axis);
float weight = Z.y*smoothstep(.24,.86,localFace.z)*smoothstep(567.,597.,P.z);
float3 original = lerp(Bump,float3(0.,0.,1.),Z.x);
return normalize(lerp(original,localFace,.88*weight));
""", Bump=(normal, "RGB"), P=(vertex, ""), Axis=(basis, ""), Z=(zones, ""))
    output(clean, "", unreal.MaterialProperty.MP_NORMAL)
    metal = code(-385, -890, types.CMOT_FLOAT1, """
float gilt = smoothstep(.11,.5,Paint.r-Paint.b)*smoothstep(.015,.085,Paint.g);
float normalMetal = max(smoothstep(.18,.62,M),gilt);
return saturate(normalMetal * (1.-saturate(Z.x+Z.y+Z.z)) + Z.w);
""", Paint=(base, "RGB"), M=(orm, "B"), Z=(zones, ""))
    output(metal, "", unreal.MaterialProperty.MP_METALLIC)
    polished = code(-410, -440, types.CMOT_FLOAT4, """
float n = smoothstep(.08,.26,Grain);
float q = .029*P.x+.043*P.y+.008*P.z + .76*sin(P.x*.046+P.y*.026) + .6*n;
float vein = 1.-smoothstep(.004,.105,abs(sin(q)));
float cloud = saturate(.31+.34*n+.24*sin(.4*q));
float3 stone = lerp(float3(.004,.009,.023),float3(.028,.057,.126),cloud);
stone += float3(.027,.045,.072)*vein;
stone *= .48+.52*smoothstep(6.,27.,P.z);
// 햇빛 받은 흰 기둥이 하얗게 뭉치지 않게 돌만 누른다.
float3 pigment = lerp(Surface.rgb*lerp(1.,.58,(1.-Metal)*smoothstep(.12,.42,dot(Surface.rgb,.333))),stone,Z.x);
pigment = lerp(pigment, float3(.65,.397,.128)*(.76+.3*n), Z.w);
pigment = lerp(pigment, float3(.004,.045,.134)*(.48+.45*Paint.b), Z.y);
float rough = max(Surface.a,lerp(.35,.253,Metal)+.054*(n-.5));
rough = lerp(rough,.40+.113*n,Z.x);
rough = lerp(rough,.239+.059*n,saturate(Z.z+Z.w));
rough = lerp(rough,.137+.07*n,Z.y);
return float4(pigment,rough);
""", Paint=(base, "RGB"), Surface=(weathered, ""), Grain=(grit, "G"), Metal=(metal, ""), Z=(zones, ""), P=(vertex, ""))
    glow = code(-335, -1280, types.CMOT_FLOAT3,
                Path(__file__).with_name("StarCrystal.ush").read_text(encoding="utf-8"),
                Z=(zones, ""), Surface=(polished, ""), P=(vertex, ""),
                N=(node(unreal.MaterialExpressionPixelNormalWS, -771, -1505), ""),
                V=(node(unreal.MaterialExpressionCameraVectorWS, -771, -1620), ""),
                Seconds=(node(unreal.MaterialExpressionTime, -770, -1740), ""))
    output(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return polished


def crucible_finish(mat, vertex, base, weathered):
    """가마의 화구와 쇳물의 깊이를 구별하고, 옆 가마와 표면 흐름의 위상을 달리한다."""
    node, _, output, code = graph(mat)
    types = unreal.CustomMaterialOutputType
    pattern = node(unreal.MaterialExpressionTextureObject, -1660, -1640)
    pattern.set_editor_property("texture", unreal.load_asset("/Game/Environment/Battles/T_FurnaceFlow"))
    pattern.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    melt = code(-780, -1170, types.CMOT_FLOAT4,
                Path(__file__).with_name("Crucible.ush").read_text(encoding="utf-8"),
                Pattern=(pattern,""), P=(vertex,""), Original=(base,"RGB"),
                Center=(node(unreal.MaterialExpressionObjectPositionWS, -1680, -1310),""),
                Seconds=(node(unreal.MaterialExpressionTime, -1160, -1510),""))
    # 원래 노란색이 거듭 더해져 표면이 하얗게 날아가지 않도록 발광과 반사광을 분리한다.
    surface = code(-521, -875, types.CMOT_FLOAT4, """
return lerp(Paint,float4(.107,.031,.011,.34),Melt.a);
""", Paint=(weathered, ""), Melt=(melt, ""))
    radiance = code(-263, -803, types.CMOT_FLOAT3, """
return .092*sqrt(max(.0,Paint.rgb))*float3(.85,.96,1.12) + Melt.rgb;
""", Paint=(surface, ""), Melt=(melt, ""))
    output(radiance, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return surface


def finish_outputs(pattern, output):
    """표면 색과 거칠기는 기본 핀, 금속성과 노멀 등 나머지는 이름으로 연결한다."""
    prop = unreal.MaterialProperty
    types = unreal.CustomMaterialOutputType
    extra = [("Highlight", prop.MP_METALLIC), ("Cavity", prop.MP_AMBIENT_OCCLUSION),
             ("Relief", prop.MP_NORMAL), ("Bounce", prop.MP_EMISSIVE_COLOR)]
    pins = []
    for key, dest in extra:
        pin = unreal.CustomOutput()
        pin.set_editor_property("output_name", key)
        pin.set_editor_property("output_type", types.CMOT_FLOAT3 if dest in (prop.MP_NORMAL, prop.MP_EMISSIVE_COLOR) else types.CMOT_FLOAT1)
        pins.append(pin)
    pattern.set_editor_property("additional_outputs", pins)
    for key, dest in extra:
        output(pattern, key, dest)
    return pattern


def foundry_drive(mat, local, vertex, normal, orm, weathered, grit):
    """고정 받침과 두 기어의 위치, 반사 방향을 같은 축으로 움직인다."""
    node, connect, output, code = graph(mat)
    types = unreal.CustomMaterialOutputType
    prop = unreal.MaterialProperty
    mat.set_editor_property("tangent_space_normal", False)
    mask = node(unreal.MaterialExpressionVertexColor, -2130, -1560)
    time = node(unreal.MaterialExpressionTime, -2130, -1750)
    # 24초에 각각 3회와 5회 돌아 긴 플레이에서도 시간 정밀도를 유지한다.
    time.set_editor_property("override_period", True)
    time.set_editor_property("period", 24.)
    motion = code(-1800, -1550, types.CMOT_FLOAT3, """
float smallCog = step(.5,Drive.g);
float speed = lerp(step(.5,Drive.r)*3.,-5.,smallCog);
float s,c;
sincos(speed*Seconds*.2617993877991494,s,c);
return float3(c,s,lerp(-15.5,119.5,smallCog));
""", Drive=(mask, ""), Seconds=(time, ""))
    offset = code(-1410, -1630, types.CMOT_FLOAT3, """
float2 spoke = P.yz-float2(R.z,288.);
return float3(0.,spoke*(R.x-1.)+float2(-spoke.y,spoke.x)*R.y);
""", P=(local, ""), R=(motion, ""))

    def transform(expr, x, y, source, dest):
        basis = node(unreal.MaterialExpressionTransform, x, y)
        basis.set_editor_property("transform_source_type", source)
        basis.set_editor_property("transform_type", dest)
        connect(expr, "", basis, "")
        return basis

    src = unreal.MaterialVectorCoordTransformSource
    dst = unreal.MaterialVectorCoordTransform
    delta = transform(offset, -1090, -1650, src.TRANSFORMSOURCE_LOCAL, dst.TRANSFORM_WORLD)
    output(delta, "", prop.MP_WORLD_POSITION_OFFSET)
    tangent = code(-1030, -1260, types.CMOT_FLOAT3,
                   "return lerp(N,float3(0.,0.,1.),step(.015,Alloy));", N=(normal, "RGB"), Alloy=(mask, "B"))
    local_n = transform(tangent, -780, -1260, src.TRANSFORMSOURCE_TANGENT, dst.TRANSFORM_LOCAL)
    rotated = code(-540, -1260, types.CMOT_FLOAT3, """
return normalize(float3(N.x,N.yz*R.x+float2(-N.z,N.y)*R.y));
""", N=(local_n, ""), R=(motion, ""))
    world_n = transform(rotated, -230, -1260, src.TRANSFORMSOURCE_LOCAL, dst.TRANSFORM_WORLD)
    world = node(unreal.MaterialExpressionWorldPosition, -1430, -740)
    eye = node(unreal.MaterialExpressionCameraVectorWS, -1430, -620)
    pattern = code(-465, -890, types.CMOT_FLOAT4, Path(__file__).with_name("SmelterDrive.ush").read_text(encoding="utf-8"),
                   Surface=(weathered, ""), Drive=(mask, ""), Grain=(grit, "G"), P=(vertex, ""), R=(motion, ""),
                   Packed=(orm, "RGB"), N=(world_n, ""), World=(world, ""), Sight=(eye, ""))
    return finish_outputs(pattern, output)


# 건물 원점에서 잰 렌즈의 중심(cm). 창살·회전축·수면 반사에 같은 값을 쓴다.
LENS_CENTER = (8.8, -1.65)


def beacon_rate(node):
    """두 반사판이 등실과 수면에서 매 8초에 한 바퀴를 돈다."""
    rate = node(unreal.MaterialExpressionConstant, -1080, -1890)
    rate.set_editor_property("r", math.tau / 8.)
    return rate


def beacon_location():
    # 배치 원본을 따르므로 등대를 다른 칸에 세우면 지면 셰이더도 갱신한다.
    placements = runpy.run_path(str(ART / "models/field/battle/layout.py"))["placements_with_yaw"]
    (tower,) = [item for item in placements(4) if item[0] == "SM_BattleTideBeacon"]
    _, x, z, _, _, _, yaw = tower
    angle = math.radians(yaw)
    dx, dy = LENS_CENTER
    z += (math.cos(angle)*dx - math.sin(angle)*dy) * .01
    x += (math.sin(angle)*dx + math.cos(angle)*dy) * .01
    return f"return float3({z:.5f}, {x:.5f}, {angle:.7f});"


def thatch_finish(mat, base, weathered):
    """짚으로 이은 지붕과 건초에 경사를 따라 흐르는 가닥과 겹쳐 이은 층을 준다."""
    node, connect, output, code = graph(mat)
    types = unreal.CustomMaterialOutputType
    noise = node(unreal.MaterialExpressionTextureObject, -900, -560)
    noise.set_editor_property("texture", unreal.load_asset("/Game/Environment/Ground/noise"))
    noise.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    return code(-560, -470, types.CMOT_FLOAT4, """
float straw = smoothstep(.70,.86,(Paint.r-Paint.b)/max(Paint.r,.001))*smoothstep(.10,.24,Paint.r);
if (straw < .01) return Surface;
// 처마와 나란한 쪽은 촘촘하고 물매를 따라서는 긴 무늬라 짚이 흘러내린다.
float2 eave = normalize(float2(N.y,-N.x)+float2(.001,0.));
float2 q = float2(dot(W.xy,eave),W.z);
float4 wide = Texture2DSample(Noise,NoiseSampler,q/float2(310.,520.));
float4 stalk = Texture2DSample(Noise,NoiseSampler,q/float2(46.,620.)+wide.rg*.12);
float fibre = saturate((stalk.r-.30)*1.9), thick = saturate((stalk.g-.30)*1.9);
float course = frac(q.y/58.+wide.b*.55);
float lap = lerp(.40,1.,smoothstep(0.,.34,course));
float3 dry = lerp(float3(.095,.058,.026),float3(.43,.285,.115),saturate(.18+.75*fibre*(.45+.8*thick)));
dry = lerp(dry,float3(.17,.15,.085),smoothstep(.50,.72,wide.g)*.55);
return lerp(Surface,float4(dry*lap,.93),straw);
""", Paint=(base, "RGB"), Surface=(weathered, ""), Noise=(noise, ""), W=(node(unreal.MaterialExpressionWorldPosition, -900, -400), ""),
                N=(node(unreal.MaterialExpressionVertexNormalWS, -900, -300), ""))


def reef_finish(mat, vertex, base, normal, orm, grit, weathered):
    """같은 암초라도 해안선 안쪽에서는 물때가 빠지고 모래와 밝은 석회질이 남는다."""
    node, connect, output, code = graph(mat)
    prop, types = unreal.MaterialProperty, unreal.CustomMaterialOutputType
    world, center, mask = surface_mask(node, connect, code, "ShoreMask")
    x, z = runpy.run_path(str(ART / "models/field/battle/layout.py"))["zones"][4]
    center.set_editor_property("default_value", unreal.LinearColor(z*100., x*100., 4., 1.))
    # 원화의 불가사리와 산호는 암석의 균열을 받지 않는다. 어두운 표면도 채도 비율로 구분한다.
    parts = code(-820, -2260, types.CMOT_FLOAT4, """
float peak = max(Paint.r,max(Paint.g,Paint.b));
float chroma = (peak-min(Paint.r,min(Paint.g,Paint.b)))/max(.022,peak);
float stone = 1.-smoothstep(.27,.60,chroma);
float sea = smoothstep(.405,.546,Depth);
float wet = smoothstep(.477,.538,Depth);
return float4(stone,sea,wet,1.-smoothstep(14.,74.,P.z));
""", P=(vertex, ""), Paint=(base, "RGB"), Depth=(mask, "B"))
    coverage = code(-530, -2190, types.CMOT_FLOAT1, "return Parts.x;", Parts=(parts, ""))
    # 마른 부분에도 바위의 결은 필요하므로 물기만 따로 줄인다.
    stone = shore_finish(mat, vertex, (normal, "RGB"), orm, grit, weathered, coverage, tide=parts)
    output(orm, "B", prop.MP_METALLIC)
    tone = code(-239, -2544, types.CMOT_FLOAT4, """
float grain = smoothstep(.065,.28,Dust);
float exposure = .5+.5*cos(W.x*.019+W.y*.027+W.z*.06+grain*1.75);
float3 chalk = float3(.48,.374,.255)*(.65+.47*grain);
float3 sand = float3(.22,.16,.094)*(.75+.56*grain);
float age = saturate(.11+.23*exposure+.29*Parts.w);
float3 salts = chalk*(.62+.69*sqrt(max(Original.rgb,.0)));
float3 shell = lerp(Original.rgb*.87,salts,age);
float3 weathering = lerp(shell,lerp(Shore.rgb,sand,.31+.42*Parts.w),Parts.x);
float3 color = lerp(weathering,Shore.rgb,Parts.y);
return float4(color,lerp(.70+.16*grain,Shore.a,Parts.y));
""", Dust=(grit,"G"), W=(world,""), Parts=(parts,""), Shore=(stone,""), Original=(weathered,""))
    glow = code(-32, -2073, types.CMOT_FLOAT3, """
return sqrt(max(.0,Tint.rgb))*float3(.85,.96,1.12)*lerp(.092,.045,Parts.x);
""", Tint=(tone, ""), Parts=(parts,""))
    output(glow, "", prop.MP_EMISSIVE_COLOR)
    return tone


def shore_finish(mat, vertex, normal_pin, orm, grit, surface, coverage, *, tide=None):
    """원래 요철에 바위 스캔의 작은 균열만 얹는다. 젖을 부위는 소품별로 고른다."""
    _, _, output, code = graph(mat)
    prop, types = unreal.MaterialProperty, unreal.CustomMaterialOutputType
    mat.set_editor_property("tangent_space_normal", False)
    _, up, weights, planes, rock, masks = rock_planes(mat, True)
    water = code(-845, -2180, types.CMOT_FLOAT1, "return Parts.z;", Parts=(tide, "")) if tide else code(
        -845, -2180, types.CMOT_FLOAT1, "return 1.;")
    wet = code(-400, -2120, types.CMOT_FLOAT4, Path(__file__).with_name("ShoreStone.ush").read_text(encoding="utf-8"),
               Water=(water, ""),
               Original=(surface, ""), P=(vertex, ""), Mineral=(masks, ""), Rock=(rock, ""), Dust=(grit, "G"))
    tone = code(-111, -778, types.CMOT_FLOAT4, "return lerp(Base,Wet,Stone);",
                Base=(surface, ""), Wet=(wet, ""), Stone=(coverage, ""))
    normal = code(-200, 113, types.CMOT_FLOAT3, """
float3 relief = W.x*float3(0.,A.xy)+W.y*float3(B.x,0.,B.y)+W.z*float3(C.xy,0.);
float3 n = mul(Source,Parameters.TangentToWorld);
return normalize(n + Stone*.56*(relief-N*dot(N,relief)));
""", Source=normal_pin, Stone=(coverage, ""), W=(weights, ""), N=(up, ""),
                A=planes[0][1], B=planes[1][1], C=planes[2][1])
    cavity = code(-110, 283, types.CMOT_FLOAT1, "return saturate(Original*lerp(1.,Mineral.r,.76*Stone));",
                  Original=(orm, "R"), Mineral=(masks, ""), Stone=(coverage, ""))
    output(cavity, "", prop.MP_AMBIENT_OCCLUSION)
    output(normal, "", prop.MP_NORMAL)
    return tone


def beacon_finish(mat, vertex, base, normal, orm, grit, weathered):
    """등실 안에서 도는 빛은 창살과 난간을 통과하지 않는다."""
    node, _, output, code = graph(mat)
    prop, types = unreal.MaterialProperty, unreal.CustomMaterialOutputType
    center = code(-1070, -1570, types.CMOT_FLOAT2, f"return float2{LENS_CENTER};")
    zones = code(-811, -1382, types.CMOT_FLOAT4, Path(__file__).with_name("Beacon.ush").read_text(encoding="utf-8"),
                 P=(vertex, ""), Paint=(base, "RGB"), Center=(center, ""))
    bump = code(-310, 80, types.CMOT_FLOAT3, """
return normalize(lerp(N,float3(0.,0.,1.),.81*Z.x));
""", N=(normal,"RGB"), Z=(zones,""))
    alloy = code(-311, -1209, types.CMOT_FLOAT1, "return max(Original,Z.w);", Original=(orm, "B"), Z=(zones, ""))
    tone = code(-403, -484, types.CMOT_FLOAT4, """
float grain = smoothstep(.065,.256,Dust);
float weather = smoothstep(.51,.89,grain+.17*sin(P.x*.074+P.y*.157+.067*P.z));
float3 lacquer = float3(.153,.017,.012)*(.67+grain*.34+.92*Paint.r);
float3 bronze = float3(.246,.135,.058)*(.52+.53*grain+.65*Paint.r);
bronze = lerp(bronze,float3(.057,.107,.09),weather*.43);
float3 color = lerp(Source.rgb, lacquer, Z.y);
color = lerp(color,bronze,Z.z);
color = lerp(color,float3(.028,.052,.067), Z.x);
float roughness = lerp(Source.a,.33+grain*.11+.14*weather,saturate(Z.z+Z.y));
return float4(color,lerp(roughness,.127,Z.x));
""", Source=(weathered, ""), Paint=(base,"RGB"), Z=(zones, ""), Dust=(grit,"G"), P=(vertex, ""))
    # 청록 문짝은 지면에서 11~114cm, 등실 난간은 5.3m 위에 있다.
    coverage = code(-785, -2290, types.CMOT_FLOAT1, """
float door = smoothstep(.014,.059,Paint.g-Paint.r)*(1.-smoothstep(114.,128.,P.z));
return (1.-door)*(1.-smoothstep(514.,531.,P.z));
""", P=(vertex, ""), Paint=(base, "RGB"))
    tone = shore_finish(mat, vertex, (bump, ""), orm, grit, tone, coverage)
    glow = code(-276, -1023, types.CMOT_FLOAT3, """
// 8초에 한 바퀴 도는 두 반사판과 안쪽의 동심 렌즈. 멀리서 가느다란 굴절 띠가 떨리지 않도록 한다.
float angle = Seconds*LightRate;
float2 ray = float2(cos(angle),sin(angle));
float2 side = normalize(P.xy-Center);
float aligned = abs(dot(ray,side));
float lensHeight = saturate(1.-abs(P.z-655.)/51.);
float power = pow(aligned,8.);
float focus = pow(aligned,46.)*lensHeight*lensHeight;
float edge = 1.-saturate(dot(N,V));
float grooves = (1.-smoothstep(1.4,4.2,fwidth(P.z)))*sin(P.z*1.092);
float3 light = float3(1.,.374,.093) * (.218+power*.98)*(.38+.62*lensHeight)*(.89+.11*grooves);
light += float3(1.,.706,.314)*focus*4.3 + float3(.13,.22,.34)*edge*edge;
float3 fill = .068*sqrt(max(.0,Color.rgb))*float3(.78,.92,1.17);
return fill + light*Z.x;
""", Color=(tone, ""), Z=(zones,""), P=(vertex,""), Center=(center,""),
                N=(node(unreal.MaterialExpressionPixelNormalWS, -780, -1612),""),
                V=(node(unreal.MaterialExpressionCameraVectorWS, -780, -1740),""),
                LightRate=(beacon_rate(node), ""), Seconds=(node(unreal.MaterialExpressionTime,-780,-1880),""))
    output(alloy, "", prop.MP_METALLIC)
    output(glow, "", prop.MP_EMISSIVE_COLOR)
    return tone


FROST_PROPS = ("SM_BattleWolfGate", "SM_BattleFrostRampart")


def frost_finish(mat, vertex, normal, base, orm, grit, weathered):
    """푸른 화강암 결을 성문과 방벽에 이어 주고 눈과 얼음이 빛을 다르게 받게 한다."""
    node, _, output, code = graph(mat)
    prop, types = unreal.MaterialProperty, unreal.CustomMaterialOutputType
    v3, real = types.CMOT_FLOAT3, types.CMOT_FLOAT1
    mat.set_editor_property("tangent_space_normal", False)
    world, up, weights, planes, paint, masks = rock_planes(mat, True)
    gate = node(unreal.MaterialExpressionScalarParameter, -1450, -2040)
    gate.set_editor_property("parameter_name", "Gatehouse")
    coords = node(unreal.MaterialExpressionTextureCoordinate, -1430, -2270)
    tile = code(-1090, -2270, real, "return UV.x;", UV=(coords, ""))
    layer = code(-703, -1530, types.CMOT_FLOAT4, Path(__file__).with_name("RimeWall.ush").read_text(encoding="utf-8"),
                 P=(world, ""), N=(up, ""), Rock=(paint, ""), Local=(vertex, ""), Packed=(orm,"RGB"),
                 Paint=(base, "RGB"), Dust=(grit, "G"), Gate=(gate, ""), U=(tile, ""))
    finish = code(-389, -1030, types.CMOT_FLOAT4, """
float grain = smoothstep(.044,.23,Rock.g);
float rough = .61+.164*M.g+.067*grain;
float soot = saturate((1.-M.r)*1.77);
float grit = smoothstep(.057,.285,Dust);
float shade = .774+.395*grain+.165*grit-.378*soot;
float foot = 1.-smoothstep(8.,76.+42.*grit,L.z);
float worn = saturate(frac(U)*1.46+.22*grit-.17*soot);
float3 added = lerp(float3(.049,.078,.148)*(.52+.81*worn),float3(.149,.242,.354),step(3.5,U));
float3 body = lerp(Surface.rgb,added,step(1.5,U));
float3 slate = dot(body,float3(.27,.57,.16))*float3(.794,.981,1.302);
float3 granite = lerp(body,slate,.74)*shade*(1.-.228*foot);
float3 snow = lerp(body,float3(.68,.80,.94),.52)*(.80+.18*grain+.139*grit);
float3 frost = lerp(Surface.rgb,float3(.197,.438,.686),step(5.5,U));
float3 ice = max(frost*float3(.84,.98,1.04),float3(.097,.226,.325))*(.78+.41*grain);
float3 color = lerp(lerp(granite,snow,Layer.x),ice,Layer.y);
rough = lerp(lerp(rough-.163*foot,.69+.183*grit,Layer.x),.152+.119*grain,Layer.y);
float grainU = L.y*1.31+sin(L.y*.35+L.z*.041+grit*.46)*1.68;
float lines = (sin(grainU)+.64*sin(grainU*2.32))*(1.-smoothstep(.41,2.7,fwidth(grainU)));
float3 wood = Surface.rgb*float3(1.81,1.24,.96)*(.93+.17*grain+.11*lines);
float3 iron = max(float3(.056,.064,.081),Surface.rgb*1.21)*(.83+.28*grain);
color = lerp(lerp(color,wood,Layer.z),iron,Layer.w);
rough = lerp(lerp(rough,.69+.08*grit,Layer.z),.318+.19*soot+.084*grit,Layer.w);
return float4(saturate(color),rough);
""", Surface=(weathered, ""), Rock=(paint, ""), Layer=(layer, ""), M=(masks, ""), L=(vertex, ""), Dust=(grit, "G"), U=(tile, ""))
    bump = code(-310, -626, v3, """
float3 relief = W.x*float3(0.,A.xy)+W.y*float3(B.x,0.,B.y)+W.z*float3(C.xy,0.);
float3 authored = mul(Source,Parameters.TangentToWorld);
authored = lerp(authored,N,step(1.5,U));
float strength = lerp(.592,.291,Layer.x)*(1.-.83*Layer.y)*(1.-.96*max(Layer.z,Layer.w));
return normalize(authored + strength*(relief-N*dot(N,relief)));
""", Source=(normal,"RGB"), W=(weights,""), N=(up,""), Layer=(layer,""), U=(tile,""),
                A=planes[0][1], B=planes[1][1], C=planes[2][1])
    metal = code(-359, -1645, real, "return .84*Layer.w;", Layer=(layer,""))
    contact = code(-193, -39, real, """
float relief = 1.-saturate(.52*Layer.x+Layer.y+Layer.z+Layer.w);
return saturate(lerp(Original,.887,step(1.5,U))*lerp(1.,M.r,.73*relief));
""", Original=(orm,"R"), Layer=(layer,""), M=(masks,""), U=(tile,""))
    fill = code(-268, -1461, v3, """
return sqrt(max(.0,Color.rgb))*float3(.83,.96,1.09)*(.049+.035*Layer.y+.017*Layer.x+.023*Layer.w);
""", Color=(finish,""), Layer=(layer,""))
    output(bump, "", prop.MP_NORMAL)
    output(metal, "", prop.MP_METALLIC)
    output(contact, "", prop.MP_AMBIENT_OCCLUSION)
    output(fill, "", prop.MP_EMISSIVE_COLOR)
    return finish



def quarry_finish(mat, vertex, normal, base, orm, grit, weathered):
    """월드 좌표를 공유해 광맥과 층이 옆면에서 윗면까지 이어지도록 한다."""
    node, _, output, code = graph(mat)
    prop, types = unreal.MaterialProperty, unreal.CustomMaterialOutputType
    v3, real = types.CMOT_FLOAT3, types.CMOT_FLOAT1
    mat.set_editor_property("tangent_space_normal", False)
    world, up, weights, planes, paint, masks = rock_planes(mat, True)
    cargo = node(unreal.MaterialExpressionScalarParameter, -1450, -2040)
    cargo.set_editor_property("parameter_name", "LooseOre")
    # 광차의 나무판, 고정쇠와 차륜은 기존 소품 재질의 값을 쓴다.
    weight = code(-925, -2040, real, """
float rock = smoothstep(.072,.184,Original.r-Original.g)*smoothstep(.083,.223,Original.r-Original.b);
return lerp(1.,rock*smoothstep(112.,142.,Local.z),Load);
""", Original=(base,"RGB"), Local=(vertex,""), Load=(cargo,""))
    strata = code(-601, -1350, types.CMOT_FLOAT4, Path(__file__).with_name("Quarry.ush").read_text(encoding="utf-8"),
                  P=(world,""), N=(up,""), Albedo=(paint,""), Occlusion=(orm,"R"), Original=(base,"RGB"), Dust=(grit,"G"), Load=(cargo,""))
    stone = code(-372, -1130, types.CMOT_FLOAT4, """
float3 tone = lerp(float3(1.05,1.22,1.39),float3(1.14,.93,.76),Layer.y);
float3 raw = lerp(Surface.rgb*tone,float3(.191,.071,.028)*(.72+Surface.r*.56),Load);
float3 rock = raw*Layer.x;
float3 chalk = float3(.43,.238,.104)*Layer.x;
rock = lerp(rock,chalk,.18*smoothstep(.57,.94,N.z));
rock = lerp(rock,float3(.047,.122,.09)*Layer.x,Layer.w*.87);
rock = lerp(rock,float3(.583,.248,.091)*Layer.x,Layer.z);
float roughness = lerp(clamp(.29*Surface.a+.49*M.g+.19*(1.-Layer.y),.49,.89),.233+.18*M.g,Layer.z);
return lerp(Surface,float4(rock,roughness),StoneMask);
""", Layer=(strata,""), Surface=(weathered,""), M=(masks,""), N=(up,""), Load=(cargo,""), StoneMask=(weight,""))
    bump = code(-314, -660, v3, """
float3 relief = W.x*float3(0.,A.xy)+W.y*float3(B.x,0.,B.y)+W.z*float3(C.xy,0.);
float3 authored = mul(Source,Parameters.TangentToWorld);
return normalize(authored + StoneMask*(.853-.344*Layer.z)*(relief-N*dot(N,relief)));
""", Source=(normal,"RGB"), StoneMask=(weight,""), W=(weights,""), N=(up,""), Layer=(strata,""),
                A=planes[0][1], B=planes[1][1], C=planes[2][1])
    metal = code(-335, -1672, real, "return lerp(Original,max(Original*(1.-Load),.928*Layer.z),StoneMask);",
                 Layer=(strata,""), Original=(orm,"B"), Load=(cargo,""), StoneMask=(weight,""))
    contact = code(-336, -9, real, "return saturate(Original*lerp(1.,M.r,.70*StoneMask));",
                   Original=(orm,"R"), M=(masks,""), StoneMask=(weight,""))
    fill = code(-270, -1510, v3, """
return sqrt(max(.0,Rock.rgb))*lerp(.092*float3(.85,.96,1.12),.029*float3(.94,.82,.69),StoneMask);
""", Rock=(stone,""), StoneMask=(weight,""))
    output(bump,"",prop.MP_NORMAL)
    output(metal,"",prop.MP_METALLIC)
    output(contact,"",prop.MP_AMBIENT_OCCLUSION)
    output(fill,"",prop.MP_EMISSIVE_COLOR)
    return stone


def pharaoh_finish(mat, vertex, normal, orm, grit, weathered):
    """정면을 향한 석상의 두건과 이마 띠에만 광물 무늬를 넣는다."""
    node, _, output, code = graph(mat)
    world = node(unreal.MaterialExpressionWorldPosition, -1555, -1500)
    pattern = code(-570, -1365, unreal.CustomMaterialOutputType.CMOT_FLOAT4,
                   Path(__file__).with_name("Pharaoh.ush").read_text(encoding="utf-8"),
                   P=(vertex, ""), Surface=(weathered, ""), Packed=(orm, "RGB"), Source=(normal, "RGB"),
                   World=(world, ""), Grit=(grit, "G"))
    return finish_outputs(pattern, output)


def papyrus_finish(mat, vertex, normal, orm, grit, weathered):
    """기둥의 석재 단면과 둘레를 기준으로 풍화된 태양 문양을 겹친다."""
    node, _, output, code = graph(mat)
    types = unreal.CustomMaterialOutputType
    origin = node(unreal.MaterialExpressionActorPositionWS, -1555, -1310)
    world = node(unreal.MaterialExpressionWorldPosition, -1555, -1500)
    pattern = code(-570, -1365, types.CMOT_FLOAT4, Path(__file__).with_name("SunPillar.ush").read_text(encoding="utf-8"),
                   P=(vertex, ""), Surface=(weathered, ""), Packed=(orm, "RGB"), Source=(normal, "RGB"),
                   OriginWS=(origin, ""), World=(world, ""), Grit=(grit, "G"))
    return finish_outputs(pattern, output)


def zone_mask(node, x, y):
    """지면의 구역 마스크와, 월드 좌표를 그 UV로 바꾸는 (시작, 크기)."""
    ground = node(unreal.MaterialExpressionTextureObject, x, y)
    ground.set_editor_property("texture", unreal.load_asset("/Game/Environment/T_GroundOcclusion"))
    ground.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    field = unreal.load_asset("/Game/Environment/MI_Ground")
    bounds = [materials.get_material_instance_scalar_parameter_value(field, k) for k in ("FieldMin", "FieldSize")]
    if bounds[1] <= 0.:
        raise RuntimeError("Invalid field mask scale")
    return ground, bounds


# 나무 재질: (잎인 UV의 식, 밑동에서 잰 잎 무리의 중심 식, 둥근 법선을 섞는 정도)
CANOPY = {
    "M_Cherry": ("step(.751,UV.x)*step(.251,UV.y)", "R-float3(0.,0.,430.)", .82),
    "M_Fir": ("step(.751,UV.x)", "float3(R.xy,.62*length(R.xy)+30.)", .62),
}


def canopy_normal(mat, master, node, output, code, normal):
    """잎 카드의 법선을 나무 전체의 둥근 면으로 돌린다. 카드마다 다른 쪽을 보면 잎 무리가 바늘처럼 갈라져 보인다."""
    leaf, outward, amount = CANOPY[master]
    output(code(-310, -30, unreal.CustomMaterialOutputType.CMOT_FLOAT3, f"""
float3 R = P-OriginWS;
float3 own = normalize(mul(Map,Parameters.TangentToWorld));
return normalize(lerp(own, normalize({outward}), {amount}*{leaf}));
""", Map=(normal, "RGB"), UV=(node(unreal.MaterialExpressionTextureCoordinate, -1230, 1400), ""),
                P=(node(unreal.MaterialExpressionWorldPosition, -1230, 1500), ""),
                OriginWS=(node(unreal.MaterialExpressionActorPositionWS, -1230, 1600), "")), "", unreal.MaterialProperty.MP_NORMAL)


def prop_shader(mat, master, maps, fade):
    """기초와 지면 사이에는 얼룩과 먼지가 모이고 위쪽에는 재료 고유의 반사가 남는다."""
    prop = unreal.MaterialProperty
    types = unreal.CustomMaterialOutputType
    sampler = unreal.MaterialSamplerType
    node, connect, output, code = graph(mat)
    base, normal, orm = [
        node(unreal.MaterialExpressionTextureSampleParameter2D, -1180, -410 + j * 330) for j in range(3)]
    for expr, name, kind in ((base, "BaseColor", sampler.SAMPLERTYPE_COLOR),
                             (normal, "Normal", sampler.SAMPLERTYPE_NORMAL),
                             (orm, "ORM", sampler.SAMPLERTYPE_MASKS)):
        expr.set_editor_property("parameter_name", name)
        expr.set_editor_property("texture", maps[name])
        expr.set_editor_property("sampler_type", kind)
    if master in ("M_Cherry", "M_Willow", "M_Fir"):
        mat.set_editor_property("two_sided", True)
    if master == "M_Cherry":
        # 벚꽃은 바로 옆 등불의 빛이 꽃잎을 통과해 분홍으로 밝아진다. 기본 음영은 그 빛을 통과시키지 못해 이 나무만 잎 음영으로 둔다.
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    if master not in ("M_SmelterDrive", "M_QuarryWall", "M_TideBeacon", "M_TideReef", "M_RimeWall", "M_SunPillar", "M_Pharaoh"):
        output(orm, "R", prop.MP_AMBIENT_OCCLUSION)
    if master not in ("M_AstralRelic", "M_SmelterDrive", "M_QuarryWall", "M_TideBeacon", "M_TideReef", "M_RimeWall", "M_SunPillar", "M_Pharaoh"):
        output(normal, "RGB", prop.MP_NORMAL)
        output(orm, "B", prop.MP_METALLIC)
    mat.set_editor_property("tangent_space_normal", master not in CANOPY)
    if master in CANOPY:
        canopy_normal(mat, master, node, output, code, normal)
    if fade:
        connect_fade(mat, base)

    # 모든 소품의 원점은 밑면 중앙이다. 개별 인스턴스가 기울어도 얼룩이 소품을 따라간다.
    local = node(unreal.MaterialExpressionPreSkinnedPosition, -1790, -910)
    vertex = node(unreal.MaterialExpressionVertexInterpolator, -1570, -910)
    connect(local, "", vertex, "")
    texcoord = code(-1320, -910, types.CMOT_FLOAT2, """
return float2(.84*P.x+.54*P.y+.31*P.z, .84*P.y-.54*P.x+.86*P.z)/187.;
""", P=(vertex, ""))
    folder = "/Game/Environment/Battles/Surface"
    name = "gravelly_sand_diff"
    relief = (unreal.load_asset(f"{folder}/{name}") if assets.does_asset_exist(f"{folder}/{name}")
              else texture(ART / "ground/detail" / (name + ".jpg"), folder, "BaseColor"))
    grit = node(unreal.MaterialExpressionTextureSample, -1010, -920)
    grit.set_editor_property("texture", relief)
    grit.set_editor_property("sampler_type", sampler.SAMPLERTYPE_COLOR)
    connect(texcoord, "", grit, "UVs")
    weathered = code(-670, -370, types.CMOT_FLOAT4, """
half grain = smoothstep(.08,.24,Grain);
half masonry = 1.-smoothstep(.17,.68,Packed.b);
half shade = 1.-smoothstep(1.,23.,P.z);
half dirt = (1.-smoothstep(4.,34.+44.*grain,P.z))*masonry;
half speckle = (grain-.5)*masonry;
half stain = dirt*(.24+.46*grain);
half3 dark = lerp(1.,half3(.48,.405,.32),stain);
// 빗물이 흘러내린 자국과 틈의 때, 윗면에 앉은 먼지로 벽과 기둥의 큰 면을 나눈다.
float2 Run = float2(P.x*.8+P.y*.6,P.y*.8-P.x*.6)*.045;
half streak = sin(Run.x+2.3*sin(Run.y*.43))*.5+.5; streak *= sin(Run.y*1.7+1.9*sin(Run.x*.37)+P.z*.004)*.5+.5;
half crevice = lerp(.52,1.,smoothstep(.25,.95,Packed.r));
half Y = dot(Paint,half3(.2126,.7152,.0722));
half3 pigment = Paint * dark * (1. - .43*shade + speckle*.30) * crevice;
// 색이 옅은 돌벽과 천은 햇빛에서 하얗게 뭉친다. 밝은 안료를 더 누르고 돌마다의 명암 차를 벌린다.
half peak = max(Paint.r,max(Paint.g,Paint.b)), hue = (peak-min(Paint.r,min(Paint.g,Paint.b)))/max(peak,.001);
half pale = masonry*smoothstep(.24,.60,Y)*(1.-smoothstep(.30,.62,hue));
pigment *= lerp(1.,.70*pow(saturate(Y*1.35),.75)*(.80+.40*grain),pale);
pigment *= lerp(1.06,.64,smoothstep(.14,.66,Y)) * (1.-.30*streak*masonry*(.4+.6*grain));
half rough = Packed.g + speckle*.20 - .10*streak*masonry + (.86-Packed.g)*stain;
return half4(saturate(pigment), saturate(rough));
""", P=(vertex, ""), Paint=(base, "RGB"), Packed=(orm, "RGB"), Grain=(grit, "G"))
    if master == "M_BattleProp":
        weathered = thatch_finish(mat, base, weathered)
    if master == "M_FieldProp":
        # 갓 켠 듯한 통나무의 주황색 단면을 비에 젖어 잿빛이 된 나무로 가라앉힌다.
        weathered = code(-480, -470, types.CMOT_FLOAT4, """
float cut = smoothstep(.22,.42,Paint.r)*smoothstep(.34,.58,(Paint.r-Paint.b)/max(Paint.r,.001));
float Y = dot(Worn.rgb,float3(.2126,.7152,.0722));
return float4(lerp(Worn.rgb, lerp(Y.xxx,Worn.rgb,.55)*float3(.56,.52,.48), cut), Worn.a);
""", Paint=(base, "RGB"), Worn=(weathered, ""))
        # 설원에 놓인 바위는 위를 본 면에 눈을 얹고 옆면을 눈빛에 바랜 회청색으로 밝힌다. 그대로 두면 흰 바닥에서 혼자 검게 뚫려 보인다.
        up = node(unreal.MaterialExpressionVertexNormalWS, -1230, 780)
        spot = node(unreal.MaterialExpressionWorldPosition, -1230, 920)
        ground, bounds = zone_mask(node, -1230, 1070)
        weathered = code(-300, -470, types.CMOT_FLOAT4, f"""
float2 Land = Texture2DSampleLevel(Areas,AreasSampler,(P.yx*.01 - ({bounds[0]})) / {bounds[1]},0).gb;
""" + """
float cold = round(Land.x*(255./22.))==7. ? smoothstep(.12,.64,Land.y) : 0.;
float cap = cold*smoothstep(.42,.70,N.z+.55*(Grain-.17)+.10*sin(P.x*.043+1.7*sin(P.y*.037)));
float Y = dot(Worn.rgb,float3(.2126,.7152,.0722));
float3 stone = lerp(Worn.rgb, (.055+1.55*Y)*float3(.80,.93,1.12), cold);
return float4(lerp(stone, float3(.60,.70,.84)*(.80+.9*Grain), cap), lerp(Worn.a,.86,cap));
""", P=(spot, ""), N=(up, ""), Areas=(ground, ""), Grain=(grit, "G"), Worn=(weathered, ""))
    if master == "M_TownBuilding":
        # 마을의 붉은 기와색을 지키면서 기와마다 명암을 벌리고, 위를 본 면에 이끼와 그을음을 조금 앉힌다. 창의 색(짙은 호박색)만 골라 불을 켠다.
        up = node(unreal.MaterialExpressionVertexNormalWS, -1230, 920)
        noise = node(unreal.MaterialExpressionTextureObject, -1230, 1070)
        noise.set_editor_property("texture", unreal.load_asset("/Game/Environment/Ground/noise"))
        noise.set_editor_property("sampler_type", sampler.SAMPLERTYPE_LINEAR_COLOR)
        hues = """
float peak = max(max(Paint.r,Paint.g),max(Paint.b,.001)), sat = (peak-min(Paint.r,min(Paint.g,Paint.b)))/peak, warm = Paint.g/max(Paint.r,.001);
"""
        weathered = code(-480, -470, types.CMOT_FLOAT4, hues + """
float tile = smoothstep(.62,.80,sat)*(1.-smoothstep(.20,.32,warm))*smoothstep(.06,.20,Paint.r);
float2 Q = float2(P.x+.37*P.z,P.y-.61*P.z);
float patch = Texture2DSample(NoiseTex,NoiseTexSampler,Q*.0011).r*.62+Texture2DSample(NoiseTex,NoiseTexSampler,Q*.0043).g*.38;
float3 c = Worn.rgb;
float Y = dot(c,float3(.2126,.7152,.0722));
c = lerp(c, lerp(Y.xxx,c,.94)*float3(.80,.62,.56)*lerp(.55,1.30,smoothstep(.25,.75,patch)), tile);
c = lerp(c, lerp(Y.xxx,c,.92)*.90, (1.-tile)*smoothstep(.45,.80,sat));
// 테라스와 발코니의 넓은 바닥은 원본에 이음이 없어 햇빛에서 하얀 판이 된다. 돌판의 줄눈과 판마다의 색을 새긴다.
float slab = smoothstep(.78,.94,N.z)*(1.-smoothstep(.40,.60,sat));
float2 S = P.xy/float2(94.,58.); S.x += .5*fmod(abs(floor(S.y)),2.);
float2 E = (.5-abs(frac(S)-.5))*float2(94.,58.);
float joint = 1.-smoothstep(1.4,4.6,min(E.x,E.y)+(patch-.5)*5.);
float own = frac(sin(dot(floor(S),float2(12.9898,78.233)))*43758.5453);
c *= lerp(1., (.50+.34*own)*(.46+.90*patch)*(1.-.74*joint), slab);
float moss = smoothstep(.50,.62,patch)*smoothstep(.30,.62,N.z);
c = lerp(c, float3(.050,.062,.022)*(.55+1.5*Y), moss*.50);
return float4(c, lerp(Worn.a,.92,moss));
""", P=(vertex, ""), N=(up, ""), Paint=(base, "RGB"), Worn=(weathered, ""), NoiseTex=(noise, ""))
        lit = code(-320, -650, types.CMOT_FLOAT3, hues + """
float pane = smoothstep(.945,.985,sat)*smoothstep(.20,.34,warm)*(1.-smoothstep(.66,.80,warm))*smoothstep(.25,.50,Paint.r);
return pane*float3(1.,.47,.13)*(1.5+2.2*Paint.g);
""", Paint=(base, "RGB"))
        output(lit, "", prop.MP_EMISSIVE_COLOR)
    if master == "M_Fir":
        # 위를 본 가지 끝에 눈을 얹는다. 원본의 어두운 잎만으로는 설원의 나무로 보이지 않는다.
        up = node(unreal.MaterialExpressionVertexNormalWS, -1230, 780)
        weathered = code(-480, -470, types.CMOT_FLOAT4, """
// 눈은 가지마다 등줄기를 따라 두툼하게 얹히고, 양옆과 끝에는 짙은 바늘잎이 톱니처럼 남는다.
float needle = step(.751,UV.x);
float along = frac(UV.y*4.), side = abs(UV.x-.875)*8.;
float clump = sin(P.x*.061+2.*sin(P.y*.043))*sin(P.y*.057+1.7*sin(P.z*.05))*.5+.5;
float edge = side*1.15+.55*smoothstep(.45,1.,along)+.9*(.20-Grain)+.34*(.5-clump);
float load = 1.-smoothstep(.34,.52,edge);
float bough = smoothstep(.46,.80,N.z+.70*(Grain-.18));
float cap = lerp(bough,load,needle)*smoothstep(30.,130.,P.z);
float3 snow = lerp(float3(.30,.42,.66),float3(.62,.73,.88),smoothstep(.50,.05,edge))*(.80+.9*Grain);
return float4(lerp(Worn.rgb*.85,snow,cap*.95), lerp(Worn.a,.72,cap));
""", P=(vertex, ""), N=(up, ""), Grain=(grit, "G"), Worn=(weathered, ""),
                         UV=(node(unreal.MaterialExpressionTextureCoordinate, -1230, 640), ""))
        # 침엽만 역광을 받는다. 눈이 두텁게 덮인 지점과 줄기에는 빛을 통과시키지 않는다.
        coord = node(unreal.MaterialExpressionTextureCoordinate, -1230, 920)
        time = node(unreal.MaterialExpressionTime, -1230, 1070)
        scatter = code(-320, -871, types.CMOT_FLOAT3, """
float leaf = step(.751,UV.x)*(1.-smoothstep(.087,.42,Color.r));
return leaf*Color*float3(.43,.58,.61)*(FEATURE_LEVEL > FEATURE_LEVEL_ES3_1 ? 1. : .30);
""", UV=(coord, ""), Color=(base, "RGB"))
        output(scatter, "", prop.MP_SUBSURFACE_COLOR)
        # 겹친 가지 사이에는 기존 소품의 차가운 하늘빛을 약하게 남긴다.
        sky = code(-320, -650, types.CMOT_FLOAT3, """
return .058*sqrt(max(.0,Color))*float3(.81,.93,1.15);
""", Color=(base, "RGB"))
        output(sky, "", prop.MP_EMISSIVE_COLOR)
        # 한겨울의 무거운 큰 가지와 잔가지의 흔들리는 폭을 구분한다.
        wind = code(-466, 922, types.CMOT_FLOAT3, """
float phase = dot(P.xy,float2(.008,.013))+dot(OriginWS.xy,float2(.0031,.0017));
float rise = smoothstep(70.,700.,P.z);
float breeze = sin(T*1.27+phase)+.37*sin(T*2.33+phase*1.94);
float tip = step(.751, UV.x)*frac(UV.y*4.);
float bend = (sin(T*2.63+phase*1.28+tip)+.21*cos(T*4.4+phase*3.1))*tip*tip;
return float3(1.78,1.22,.52)*rise*breeze+float3(1.63,-.96,1.17)*bend;
""", P=(local, ""), T=(time, ""), UV=(coord, ""),
             OriginWS=(node(unreal.MaterialExpressionActorPositionWS, -1230, 1240), ""))
        output(wind, "", prop.MP_WORLD_POSITION_OFFSET)
    if master == "M_Willow":
        # 잎자루는 오른쪽 두 열이다. 원본 색이 녹색인 금속 등불은 유리에서만 빛을 낸다.
        coord = node(unreal.MaterialExpressionTextureCoordinate, -1230, 920)
        time = node(unreal.MaterialExpressionTime, -1230, 1070)
        leaves = code(-705, -611, types.CMOT_FLOAT1, """
return max(step(.751,UV.x),smoothstep(.017,.069,Color.g-Color.b)*(1.-smoothstep(.15,.37,Color.g)));
""", UV=(coord, ""), Color=(base, "RGB"))
        scatter = code(-320, -871, types.CMOT_FLOAT3, """
return Leaf*Color*float3(.71,.69,.47)*(FEATURE_LEVEL > FEATURE_LEVEL_ES3_1 ? 1. : .30);
""", Leaf=(leaves, ""), Color=(base, "RGB"))
        lamp = code(-320, -688, types.CMOT_FLOAT3, """
float glass = step(UV.x,.75)*smoothstep(.275,.51,Color.g)*saturate((Color.g-Color.b)*2.6);
float breath = .89+.08*sin(Time*1.61)+.03*sin(Time*3.25);
return Color*Leaf*.032+float3(.47,1.31,.25)*glass*breath;
""", UV=(coord, ""), Time=(time, ""), Color=(base, "RGB"), Leaf=(leaves, ""))
        output(scatter, "", prop.MP_SUBSURFACE_COLOR)
        output(lamp, "", prop.MP_EMISSIVE_COLOR)
        # 가지와 잎자루가 만나는 점은 함께 흔들고 매달린 잎끝으로 갈수록 휘게 한다.
        drape = code(-466, 922, types.CMOT_FLOAT3, """
float phase = dot(P.xy,float2(.008,.013))+dot(OriginWS.xy,float2(.0031,.0017));
float rise = smoothstep(141.,615.,P.z);
float breeze = sin(T*1.37+phase)+.38*sin(T*2.2+phase*1.94);
float end = step(.751, UV.x)*frac(UV.y*2.);
float swing = (sin(T*2.43+phase*1.28+end)+.21*cos(T*4.4+phase*3.1))*end*end;
return float3(3.27,2.13,.81)*rise*breeze+float3(5.63,-3.64,1.12)*swing;
""", P=(local, ""), T=(time, ""), UV=(coord, ""),
             OriginWS=(node(unreal.MaterialExpressionActorPositionWS, -1230, 1240), ""))
        output(drape, "", prop.MP_WORLD_POSITION_OFFSET)
    if master == "M_Cherry":
        # 오른쪽 열의 윗칸은 나무껍질, 나머지 세 칸은 꽃이다. 갈색 가지에는 투과광이 없다.
        coord = node(unreal.MaterialExpressionTextureCoordinate, -1230, 920)
        time = node(unreal.MaterialExpressionTime, -1230, 1070)
        petals = code(-710, -593, types.CMOT_FLOAT1, """
return step(.751, UV.x)*step(.251, UV.y)*smoothstep(.08, .36, Color.r);
""", UV=(coord, ""), Color=(base, "RGB"))
        # 꽃은 돌에 쓰는 눌림을 받지 않고 제 연분홍으로 남는다. 겹친 송이 사이만 어둡다.
        weathered = code(-480, -470, types.CMOT_FLOAT4, """
float Y = dot(Color,float3(.2126,.7152,.0722));
return float4(lerp(Worn.rgb, lerp(Y.xxx,Color,.86)*float3(1.10,1.13,1.02)*lerp(.62,1.,smoothstep(.10,.42,Y)), Petals), Worn.a);
""", Petals=(petals, ""), Color=(base, "RGB"), Worn=(weathered, ""))
        transmit = code(-310, -799, types.CMOT_FLOAT3, """
return Petals*1.15*float3(1.,.72,.74)*Color*(FEATURE_LEVEL > FEATURE_LEVEL_ES3_1 ? 1. : .30);
""", Petals=(petals, ""), Color=(base, "RGB"))
        fill = code(-310, -642, types.CMOT_FLOAT3, """
return .084*sqrt(max(.0,Color))*float3(.91,.96,1.04) + Petals*(FEATURE_LEVEL > FEATURE_LEVEL_ES3_1 ? .42 : .17)*float3(1.,.76,.82)*Color;
""", Petals=(petals, ""), Color=(base, "RGB"))
        output(transmit, "", prop.MP_SUBSURFACE_COLOR)
        output(fill, "", prop.MP_EMISSIVE_COLOR)
        # 굵은 가지와 꽃자루 밑부분이 함께 움직인다. 가장자리의 떨림만 꽃 끝에 더한다.
        sway = code(-478, 940, types.CMOT_FLOAT3, """
float rise = smoothstep(212., 647., P.z);
float phase = dot(P.xy,float2(.0072,.0091))+dot(OriginWS.xy,float2(.0023,.0031));
float move = sin(T*1.54+phase)+.34*sin(T*2.69+phase*1.53);
float tip = step(.751, UV.x)*step(.251, UV.y)*(1.-frac(UV.y*4.));
float flutter = sin(T*3.8+phase*4.23)*tip*tip;
return float3(4.4,2.3,.81)*move*rise + float3(1.05,-.74,.61)*flutter;
""", P=(local, ""), T=(time, ""), UV=(coord, ""),
             OriginWS=(node(unreal.MaterialExpressionActorPositionWS, -1230, 1240), ""))
        output(sway, "", prop.MP_WORLD_POSITION_OFFSET)
    if master == "M_AstralRelic":
        weathered = astral_finish(mat, vertex, base, normal, orm, grit, weathered)
    elif master == "M_TideReef":
        weathered = reef_finish(mat, vertex, base, normal, orm, grit, weathered)
    elif master == "M_TideBeacon":
        weathered = beacon_finish(mat, vertex, base, normal, orm, grit, weathered)
    elif master == "M_Pharaoh":
        weathered = pharaoh_finish(mat, vertex, normal, orm, grit, weathered)
    elif master == "M_SunPillar":
        weathered = papyrus_finish(mat, vertex, normal, orm, grit, weathered)
    elif master == "M_RimeWall":
        weathered = frost_finish(mat, vertex, normal, base, orm, grit, weathered)
    elif master == "M_QuarryWall":
        weathered = quarry_finish(mat, vertex, normal, base, orm, grit, weathered)
    elif master == "M_Crucible":
        weathered = crucible_finish(mat, vertex, base, weathered)
    elif master == "M_SmelterDrive":
        weathered = foundry_drive(mat, local, vertex, normal, orm, weathered, grit)
    for i, target in enumerate((prop.MP_BASE_COLOR, prop.MP_ROUGHNESS)):
        mask = node(unreal.MaterialExpressionComponentMask, -280, -240 + i * 160)
        for k in "rgba":
            mask.set_editor_property(k, (k == "a") == (i == 1))
        connect(weathered, "", mask, "")
        output(mask, "", target)
        if i == 0 and master == "M_BattleProp":
            # 어두운 목재와 암석에 약한 하늘색을 남기고, 불꽃과 쇳물은 밝은 부분만 발광한다.
            heat = node(unreal.MaterialExpressionScalarParameter, -520, -750)
            heat.set_editor_property("parameter_name", "Fire")
            fill = code(-250, -640, types.CMOT_FLOAT3, """
float fire = smoothstep(.41,.86,Original.r)*smoothstep(.12,.37,Original.g)*saturate(1.-Original.b*4.);
// 도깨비불 등은 초록 유리 칸이 안에서 빛난다. 마주 보는 가운데가 가장 희다. Heat가 음수면 불꽃 대신 유리를 켠다.
float pane = saturate((Original.g-max(Original.r,Original.b)-.10)*4.), front = saturate(dot(Parameters.WorldNormal,Parameters.CameraVector)), beat = .88+.12*sin(ResolvedView.GameTime*5.3+Original.r*9.);
return .092*sqrt(max(.0,Paint))*float3(.85,.96,1.12) + max(Heat,0.)*fire*Original*2.7
	+ max(-Heat,0.)*pane*beat*(float3(.16,1.,.05)*1.1+float3(.62,1.,.36)*pow(front,7.)*11.);
""", Original=(base, "RGB"), Paint=(mask, ""), Heat=(heat, ""))
            output(fill, "", prop.MP_EMISSIVE_COLOR)
    if master in ("M_Willow", "M_Fir"):
        fold_leaf_light(mat)
    materials.recompile_material(mat)
    save(mat)


def field_props(master, keys, *, fade=False, shader_only=False, rebind=False, reuse=False):
    # 반복 소품은 불투명 머티리얼, 카메라를 가릴 수 있는 건물은 마스크 머티리얼을 쓴다.
    root = "/Game/Environment/Tripo"
    if assets.does_asset_exist(f"{root}/{master}"):
        mat = unreal.load_asset(f"{root}/{master}")
        # 일부 모델만 갱신할 때는 공용 재질의 기본 텍스처와 그래프를 그대로 둔다.
        if not reuse:
            materials.delete_all_material_expressions(mat)
    else:
        reuse = False
        mat = tools.create_asset(master, root, unreal.Material, unreal.MaterialFactoryNew())
    if not reuse:
        mat.set_editor_property("used_with_instanced_static_meshes", not fade)
    for i, key in enumerate(keys):
        source = ART / "field_props" / key
        folder = f"{root}/{key}"
        maps = {kind: (unreal.load_asset(f"{folder}/{kind}") if shader_only or rebind
                       else texture(source / (kind + ".png"), folder, kind))
                for kind in ("BaseColor", "Normal", "ORM")}
        if not all(maps.values()):
            raise RuntimeError(f"Missing PBR maps for {key}")
        if i == 0 and not reuse:
            prop_shader(mat, master, maps, fade)
            if shader_only:
                return

        name = "MI_" + key.removeprefix("SM_")
        if assets.does_asset_exist(f"{root}/{name}"):
            instance = unreal.load_asset(f"{root}/{name}")
        else:
            instance = tools.create_asset(name, root, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        materials.set_material_instance_parent(instance, mat)
        for kind, value in maps.items():
            materials.set_material_instance_texture_parameter_value(instance, kind, value)
        if master == "M_BattleProp":
            materials.set_material_instance_scalar_parameter_value(instance, "Fire", PROP_FIRE.get(key, 0.))
        if master == "M_RimeWall":
            materials.set_material_instance_scalar_parameter_value(instance, "Gatehouse", float(key == "SM_BattleWolfGate"))
        if master == "M_QuarryWall":
            materials.set_material_instance_scalar_parameter_value(instance, "LooseOre", float(key == "SM_BattleOreCart"))
        if master == "M_AstralRelic":
            materials.set_material_instance_scalar_parameter_value(instance, "Armillary", float(key == "SM_BattleOrrery"))
        save(instance)
        if rebind:
            continue
        mesh = import_mesh(source / f"{key}.fbx", root, tangents=True)
        bind_single_material(mesh, instance)
        if key.startswith("SM_Battle"):
            battle_distances(mesh)
        elif key.startswith("SM_Town") or key == "SM_FieldWell":
            shadow_steps(mesh)
        if key in ("SM_BattleCherry", "SM_BattleWillow", "SM_BattleFir"):
            # 반복해서 쓴 잎과 꽃의 UV 때문에 줄기까지 128픽셀로 내려가지 않도록 줄기 표면을 기준으로 계산한다.
            slots = list(mesh.get_editor_property("static_materials"))
            uv = slots[0].get_editor_property("uv_channel_data")
            uv.set_editor_property("override_densities", True)
            uv.set_editor_property("local_uv_densities", [1600., 0., 0., 0.])
            mesh.set_editor_property("static_materials", slots)
        save(mesh)
        unreal.log(f"[review] {key}: {mesh.get_num_triangles(0)} triangles, {mesh.get_bounding_box()}")


def loot_material():
    """작은 동전과 주머니의 장식은 공용 아틀라스 중 금속에만 빛을 준다."""
    name = "M_DroppedLoot"
    path = f"{ATLAS}/{name}"
    mat = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, ATLAS, unreal.Material, unreal.MaterialFactoryNew())
    materials.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", 0.)
    node, _, output, code = graph(mat)
    samples = {}
    channels = unreal.MaterialSamplerType
    for j, (key, kind) in enumerate((("BaseColor", channels.SAMPLERTYPE_COLOR), ("Normal", channels.SAMPLERTYPE_NORMAL),
                                     ("ORME", channels.SAMPLERTYPE_MASKS))):
        tex = node(unreal.MaterialExpressionTextureSample, -1410, -620 + 330*j)
        tex.set_editor_property("texture", unreal.load_asset(f"{ATLAS}/T_Frontier_{key}"))
        tex.set_editor_property("sampler_type", kind)
        samples[key] = tex
    dye, packed = samples["BaseColor"], samples["ORME"]
    types = unreal.CustomMaterialOutputType
    prop = unreal.MaterialProperty
    # 금화 더미의 인스턴스만 1이다. 아틀라스의 동전 칸에는 금속값이 없다.
    coin = node(unreal.MaterialExpressionScalarParameter, -1010, -380)
    coin.set_editor_property("parameter_name", "Coin")
    alloy = code(-540, -60, types.CMOT_FLOAT1, "return max(Metal, .9*Coin);", Metal=(packed, "B"), Coin=(coin, ""))
    luster = code(-540, 60, types.CMOT_FLOAT1, "return lerp(Rough, .30, Coin);", Rough=(packed, "G"), Coin=(coin, ""))
    tone = code(-540, -710, types.CMOT_FLOAT3, """
// 천과 가죽은 때 탄 갈색으로 가라앉히고 동전만 짙은 금빛으로 남긴다.
float L = dot(Dye,float3(.3,.59,.11));
float3 Hide = lerp(L.xxx,Dye,.38)*float3(.62,.43,.27)*lerp(1.,.5,smoothstep(.25,.75,L));
float3 Alloy = float3(.70,.36,.045)*lerp(.55,1.,smoothstep(.1,.6,L));
return lerp(Hide, Alloy, max(Metal,Coin)) * (.25+.75*Contact*Contact);
""", Dye=(dye, "RGB"), Metal=(packed, "B"), Coin=(coin, ""), Contact=(node(unreal.MaterialExpressionVertexColor,-1010,-520),"R"))
    output(tone, "", prop.MP_BASE_COLOR)
    output(samples["Normal"], "RGB", prop.MP_NORMAL)
    output(packed, "R", prop.MP_AMBIENT_OCCLUSION)
    output(luster, "", prop.MP_ROUGHNESS)
    output(alloy, "", prop.MP_METALLIC)
    # 바닥색이 비치는 그늘에서도 금빛을 남긴다. 반짝임은 물체마다 시점을 어긋나게 한다.
    sheen = code(-540, 190, types.CMOT_FLOAT3, """
float3 Local = Pos - Center;
float Phase = frac(Clock*.31 + dot(Center.xy, float2(.0091,.0137)));
float Sweep = dot(Local, float3(.76,.51,.3)) + (Phase-.5)*258.;
float Gleam = exp2(-.14*Sweep*Sweep);
float Sky = saturate(.45+.55*Up.z);
return Metal*AO*Sky*Dye * (float3(.34,.17,.02) + float3(3.2,2.1,.7)*Gleam);
""", Dye=(dye, "RGB"), Metal=(alloy, ""), AO=(packed, "R"),
                 Pos=(node(unreal.MaterialExpressionWorldPosition,-1140,345),""),
                 Center=(node(unreal.MaterialExpressionObjectPositionWS,-1140,510),""),
                 Up=(node(unreal.MaterialExpressionPixelNormalWS,-1140,695),""),
                 Clock=(node(unreal.MaterialExpressionTime,-1140,880),""))
    output(sheen, "", prop.MP_EMISSIVE_COLOR)
    fade = node(unreal.MaterialExpressionScalarParameter,-1040,1120)
    fade.set_editor_property("parameter_name", "Fade")
    fade.set_editor_property("use_custom_primitive_data", True)
    fade.set_editor_property("primitive_data_index", 3)
    mask = code(-540, 865, types.CMOT_FLOAT1, """
float Salt = frac(52.982 * frac(dot(floor(Parameters.SvPosition.xy),float2(.06711056,.00583715))));
return 1. - Gone - (.001+.998*Salt);
""", Gone=(fade,""))
    output(mask, "", prop.MP_OPACITY_MASK)
    materials.recompile_material(mat)
    save(mat)
    path = f"{ATLAS}/MI_GoldPile"
    gold = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        "MI_GoldPile", ATLAS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(gold, mat)
    materials.set_material_instance_scalar_parameter_value(gold, "Coin", 1.)
    save(gold)
    return {"ground_item": mat, "SM_GoldPile": gold}


def rock_planes(mat, shader_only):
    """돌 표면의 세 방향 투영과 혼합 비율을 계산한다."""
    node, connect, _, code = graph(mat)
    types, sampler = unreal.CustomMaterialOutputType, unreal.MaterialSamplerType
    v2, v3 = types.CMOT_FLOAT2, types.CMOT_FLOAT3
    world = node(unreal.MaterialExpressionWorldPosition, -2470, -710)
    up = code(-1700, -500, v3, "return normalize(Parameters.TangentToWorld[2].xyz);")
    weights = code(-1040, -880, v3, """
float3 W = pow(abs(N),4.);
return W / max(W.x+W.y+W.z,.001);
""", N=(up, ""))
    maps = []
    for suffix, kind, channel in [("diff", "BaseColor", sampler.SAMPLERTYPE_COLOR),
                                   ("nor_gl", "Normal", sampler.SAMPLERTYPE_NORMAL),
                                   ("arm", "ORM", sampler.SAMPLERTYPE_MASKS)]:
        key = "rock_face_03_" + suffix
        source = unreal.load_asset(f"{ATLAS}/{key}") if shader_only else texture(
            ART / "ground/detail" / f"{key}.jpg", ATLAS, kind)
        maps.append((source, channel))
    # 2.7 m 스캔을 세 방향에서 투영한다. 위치를 월드에 고정해 같은 메시를 돌려도 무늬가 달라진다.
    planes = []
    for j, plane in enumerate(("P.yz", "P.xz", "P.xy")):
        uv = code(-2080, -1460 + j*620, v2, f"return {plane} / 270.;", P=(world, ""))
        layer = []
        for k, (asset, sample) in enumerate(maps):
            tex = node(unreal.MaterialExpressionTextureSample, -1790 + k*258, -1460 + j*620)
            tex.set_editor_property("texture", asset)
            tex.set_editor_property("sampler_type", sample)
            connect(uv, "", tex, "UVs")
            layer.append((tex, "RGB"))
        planes.append(layer)

    def project(row, y):
        return code(-940, y, v3, "return W.x*A + W.y*B + W.z*C;", W=(weights, ""),
                    A=planes[0][row], B=planes[1][row], C=planes[2][row])

    paint, masks = project(0, -1200), project(2, 0)
    return world, up, weights, planes, paint, masks


def rock_material(*, shader_only=False):
    """옆면과 윗면의 돌결 크기를 맞추고 지면의 구역 마스크로 풍화와 퇴적을 정한다."""
    name = "M_FracturedRock"
    path = f"{ATLAS}/{name}"
    mat = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, ATLAS, unreal.Material, unreal.MaterialFactoryNew())
    materials.delete_all_material_expressions(mat)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("tangent_space_normal", False)
    node, connect, output, code = graph(mat)
    types, prop, sampler = unreal.CustomMaterialOutputType, unreal.MaterialProperty, unreal.MaterialSamplerType
    v2, v3, real = types.CMOT_FLOAT2, types.CMOT_FLOAT3, types.CMOT_FLOAT1
    vertex = node(unreal.MaterialExpressionVertexColor, -1580, 520)
    connect_fade(mat, vertex)
    world, up, weights, planes, paint, masks = rock_planes(mat, shader_only)
    ground, bounds = zone_mask(node, -1440, 1070)
    noise = node(unreal.MaterialExpressionTextureObject, -1440, 760)
    noise.set_editor_property("texture", unreal.load_asset("/Game/Environment/Ground/noise"))
    noise.set_editor_property("sampler_type", sampler.SAMPLERTYPE_LINEAR_COLOR)
    weather = code(-660, -960, types.CMOT_FLOAT4, f"""
float2 UV = (P.yx*.01 - ({bounds[0]})) / {bounds[1]};
""" + """
float2 Land = Texture2DSampleLevel(Areas,AreasSampler,UV,0).gb;
float Zone = round(Land.x*(255./22.));
float Weight = smoothstep(.12,.64, Land.y);
float2 Q = (P.xy+P.z*float2(.28,.86))*.002;
float Grain = Texture2DSample(NoiseTex,NoiseTexSampler,Q).r;
float Detail = Texture2DSample(NoiseTex,NoiseTexSampler,Q*3.25).b;
float Density = .58*Grain+.42*Detail;
float Damp = (Zone==4. || Zone==6.) ? Weight : 0.;
float Snow = Zone==7. ? Weight*smoothstep(.55,.85,N.z+Density*.66-.29) : 0.;
return float4(Zone,Weight,Density,Snow+Damp*(1.-smoothstep(9.,24.+Density*30.,P.z)));
""", P=(world, ""), N=(up, ""), Areas=(ground, ""), NoiseTex=(noise, ""))
    tint = code(-375, -1080, v3, """
float Zone = Wear.x;
float L = dot(Dye,float3(.27,.64,.09));
float Stain = smoothstep(.07,.28,Dye.r-Dye.b);
float3 Colour = float3(.95,1.,1.065);
float Lichen = smoothstep(.402,.651,Wear.z+.18*(L-.16)+.087*N.z);
if (Zone==1. || Zone==2. || Zone==6.) Colour = lerp(float3(.92,.947,.99), float3(.6,.778,.364), Lichen);
if (Zone==3.) Colour = lerp(float3(.84,.715,.666),float3(1.49,.709,.298),Stain);
if (Zone==4.) Colour = lerp(float3(.47,.656,.79), float3(1.586,1.42,1.142),smoothstep(.52,.84,Lichen));
if (Zone==6.) Colour *= float3(.723,.71,.85);
if (Zone==5.) Colour = float3(1.14,.947,.897);
if (Zone==7.) Colour = float3(.68,.82,.98);
if (Zone==8.) Colour = float3(1.42,1.15,.781);
if (Zone==9.) Colour = float3(.251,.214,.245);
if (Zone==10.) Colour = float3(.606,.597,.883);
float3 Stone = lerp(L.xxx,Dye,.13)*lerp(float3(.91,.967,1.),Colour,Wear.y);
Stone *= (.87+Wear.z*.32)*(.46+.54*Contact)*(.66+.34*smoothstep(0.,34.,P.z));
// 풀밭의 바위는 하얗게 뜨지 않게 가라앉히고 위를 본 면과 틈에 이끼를 앉힌다.
if (Zone==1. || Zone==2. || Zone==6. || Zone==10.) Stone *= .44;
if (Zone==0.) Stone *= lerp(.46, float3(.40,.48,.19), smoothstep(.56,.80,N.z*.56+Wear.z*.52));
float3 Cover = Zone==7. ? float3(.664,.74,.82)*(.85+.29*Wear.z) : Stone*float3(.43,.49,.57);
return lerp(Stone,Cover,Wear.w);
""", Dye=(paint, ""), Wear=(weather, ""), Contact=(vertex, "R"), N=(up, ""), P=(world, ""))
    normal = code(-340, -502, v3, """
float3 Relief = W.x*float3(0.,A.xy) + W.y*float3(B.x,0.,B.y) + W.z*float3(C.xy,0.);
return normalize(N+(.78-.42*Wear.w)*(Relief-N*dot(N,Relief)));
""", A=planes[0][1], B=planes[1][1], C=planes[2][1], W=(weights, ""), N=(up, ""), Wear=(weather, ""))
    rough = code(-352, -744, real, """
return lerp(clamp(M.g,.42,.96), Wear.x==7. ? .89 : .274, Wear.w);
""", M=(masks, ""), Wear=(weather, ""))
    ao = code(-360, 192, real, "return saturate(M.r*Contact);", M=(masks, ""), Contact=(vertex, "R"))
    output(tint, "", prop.MP_BASE_COLOR)
    output(normal, "", prop.MP_NORMAL)
    output(rough, "", prop.MP_ROUGHNESS)
    output(ao, "", prop.MP_AMBIENT_OCCLUSION)
    output(node(unreal.MaterialExpressionConstant, -355, -923), "", prop.MP_METALLIC)
    materials.recompile_material(mat)
    save(mat)
    return mat


def frontier():
    sources = [(ART / "environment", "/Game/Environment", *item) for item in ENVIRONMENT]
    for directory, root, items in [("environment/foliage", "/Game/Environment/Foliage", FOLIAGE_MESHES),
                                   ("entities", "/Game/Props", PROPS)]:
        sources.extend((ART / directory, root, name, fit, meters, None, sway) for name, fit, meters, sway in items)
    for directory, _, name, *_ in sources:
        if not (directory / f"{name}.fbx").is_file():
            raise FileNotFoundError(name)

    textures = {kind: texture(ART / "environment/textures" / f"T_Frontier_{kind}.png", ATLAS, kind) for kind in ("BaseColor", "Normal", "ORME")}
    solid = make_material(textures, False)
    stone = rock_material()
    spoils = loot_material()
    wind = make_material(textures, True)
    instances = {v: wind_material(wind, v) for v in sorted({entry[-1] for entry in sources if entry[-1]})}
    for directory, root, name, fit, meters, footprint, sway in sources:
        material = stone if name in ROCKS else spoils[name] if name in LOOT else instances.get(sway, solid)
        bring(directory / f"{name}.fbx", root, name, fit, meters, footprint, material)
    unreal.log(f"[frontier] Imported {len(sources)} low-poly meshes")

# 구운 땅의 이름: (한 장이 덮는 m, 색의 평균 밝기). bake.py가 내는 값과 같다.
GROUND_SCALE = {"grass": (7.74, .086), "forest": (7.74, .054), "dirt": (4.32, .107), "scorched": (6., .068),
                "rock": (5., .154), "sand": (6., .266), "snow": (7., .829)}
# 전투 구역의 번호: (바탕이 되는 땅, 섞이는 땅).
ZONE_LAYERS = {1: ("grass", "dirt"), 2: ("forest", "dirt"), 3: ("dirt", "rock"), 4: ("sand", "rock"), 5: ("rock", "forest"),
               6: ("rock", "forest"), 7: ("snow", "rock"), 8: ("sand", "rock"), 9: ("rock", "scorched"), 10: ("rock", "scorched")}


def ground_layer(name, loaded):
    """바탕 지형과 전투 지면이 함께 쓰는 땅 텍스처. loaded면 이미 가져온 것을 쓴다."""
    path = f"/Game/Environment/Ground/{name}"
    if loaded and assets.does_asset_exist(path):
        return unreal.load_asset(path)
    result = texture(ART / "ground" / (name + ".png"), "/Game/Environment/Ground", "ORM" if name.endswith("_surface") else "BaseColor")
    result.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    save(result)
    return result


def battle_ground(directory=None, *, shader_only=False):
    """전투 지표면의 위치 기반 좌표와 PBR, 발광, 가장자리 혼합을 만든다."""
    # 바탕 지형도 같은 색상 필터를 사용해 구역 경계에서 선명도가 달라지지 않게 한다.
    if directory:
        for tile in ("grass", "cobble", "forest", "dirt", "scorched"):
            terrain = unreal.load_asset("/Game/Environment/Ground/" + tile)
            terrain.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SHARPEN2)
            save(terrain)
    root = "/Game/Environment/Battles"
    # 같은 512² 기울기·굴절·거품 한 장을 여울과 늪이 공유한다.
    if directory:
        for flow in ("T_SurfaceWaves", "T_FurnaceFlow", "T_MarshMirror"):
            texture(directory / (flow+".png"), root, "ORM", ground=True)
    name = "M_BattleGround"
    mat = unreal.load_asset(f"{root}/{name}") if assets.does_asset_exist(f"{root}/{name}") else tools.create_asset(
        name, root, unreal.Material, unreal.MaterialFactoryNew())
    materials.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    prop = unreal.MaterialProperty
    sampler = unreal.MaterialSamplerType

    node, connect, output, code = graph(mat)
    types = unreal.CustomMaterialOutputType
    # 경계 상자가 비대칭인 눈더미와 지면이 같은 원점을 쓰도록 액터 위치를 사용한다.
    uv = code(-1100, 0, types.CMOT_FLOAT2, "return (Pos.yx-OriginWS.yx)*float2(1,-1)/6000.0+.5;",
              Pos=(node(unreal.MaterialExpressionWorldPosition, -1550, 0), ""),
              OriginWS=(node(unreal.MaterialExpressionActorPositionWS, -1550, 240), ""))
    # 구역 번호를 인스턴스마다 컴파일할 때 정한다. 값으로 넘기면 휴대폰이 픽셀마다 열 구역의 계산을 모두 들고 다닌다.
    mode = node(unreal.MaterialExpressionConstant, -1700, 1480)
    mode.set_editor_property("r", 10.)
    for k in range(9, 0, -1):
        here = node(unreal.MaterialExpressionConstant, -1700, 1480 + k * 60)
        here.set_editor_property("r", float(k))
        switch = node(unreal.MaterialExpressionStaticSwitchParameter, -1500, 1480 + k * 60)
        switch.set_editor_property("parameter_name", f"Zone{k:02}")
        connect(here, "", switch, "True")
        connect(mode, "", switch, "False")
        mode = switch
    flow = code(-660, 1290, types.CMOT_FLOAT1, "return Region == 4. || Region == 6. ? 1. : 0.;", Region=(mode, ""))
    fringe = node(unreal.MaterialExpressionTextureObject, -1560, 610)
    fringe.set_editor_property("texture", unreal.load_asset("/Game/Environment/Ground/noise"))
    fringe.set_editor_property("sampler_type", sampler.SAMPLERTYPE_LINEAR_COLOR)
    soil_tint = Path(__file__).with_name("ZoneSoil.ush").read_text(encoding="utf-8")
    margin = code(-850, 830, types.CMOT_FLOAT1, """
float2 P = (TexCoord-.5)*60.;
float2 D = abs(P);
float Distance = max(D.x,D.y);
if (Distance < 19.) return 10.;
// 경계 모양은 지면에 고정한다. 큰 침식과 날카로운 흙 조각의 방향을 서로 다르게 한다.
float3 Wash = Texture2DSampleLevel(NoiseTex,NoiseTexSampler,P/17.5,0).rgb;
float2 R = float2(.8*P.x-.6*P.y,.6*P.x+.8*P.y);
float3 Marks = Texture2DSampleLevel(NoiseTex,NoiseTexSampler,R/6.47+Wash.gb*.85,0).rgb;
float3 Chips = Texture2DSampleLevel(NoiseTex,NoiseTexSampler,P/1.32+Marks.gb*.97+Wash.rg*2.05,0).rgb;
float Cut = (Wash.r-.48)*4.3+(Wash.b-.42)*2.1+(Marks.b-.42)*2.9+(Chips.g-.47)*1.56;
float RoundCorner = smoothstep(17.,27.,min(D.x,D.y))*2.5;
float Limit = lerp(26.65,28.15,Liquid);
float Drift = (Cut-RoundCorner)*(1.-Liquid*.54);
float Inside = min(Limit + Drift,29.82) - Distance;
if (Liquid > .5) Inside = max(Inside,26.6-Distance);
return Inside;
""", TexCoord=(uv, ""), Liquid=(flow, ""), NoiseTex=(fringe, ""))
    core = node(unreal.MaterialExpressionStaticSwitchParameter, -700, 830)
    core.set_editor_property("parameter_name", "Core")
    deep = node(unreal.MaterialExpressionConstant, -850, 1010)
    deep.set_editor_property("r", 10.)
    connect(deep, "", core, "True")
    connect(margin, "", core, "False")
    margin = core
    mask = code(-580, 820, types.CMOT_FLOAT1, "return step(0.,Bank);", Bank=(margin, ""))
    output(mask, "", prop.MP_OPACITY_MASK)
    channels = {
        "BaseColor": sampler.SAMPLERTYPE_COLOR,
        "Normal": sampler.SAMPLERTYPE_NORMAL,
        "ORM": sampler.SAMPLERTYPE_MASKS,
    }
    # 60 m 지도 위에 제 크기로 구운 땅 두 겹(art/ground/source/bake.py)을 입힌다. 이름은 (바탕, 섞이는 것)이다.
    layers = {name: (ground_layer(name, False), ground_layer(name + "_surface", False)) for name in GROUND_SCALE}
    for i in range(1, 11):
        zone = f"Battle{i:02}"
        maps = {k: (texture(directory / f"{i:02}" / (k + ".png"), f"{root}/{zone}", k, ground=True)
                    if directory else unreal.load_asset(f"{root}/{zone}/{k}")) for k in channels}
        if not all(maps.values()):
            raise RuntimeError(f"Missing base maps: {zone}")
        for side, layer in zip("AB", ZONE_LAYERS[i]):
            maps["Grain" + side], maps["Data" + side] = layers[layer]
        if i == 1:
            nodes = {}
            periods = [" : ".join(f"Region == {k}. ? {GROUND_SCALE[ZONE_LAYERS[k][s]][0]}" for k in range(1, 10)) + f" : {GROUND_SCALE[ZONE_LAYERS[10][s]][0]}" for s in (0, 1)]
            means = [" : ".join(f"Region == {k}. ? {GROUND_SCALE[ZONE_LAYERS[k][s]][1]}" for k in range(1, 10)) + f" : {GROUND_SCALE[ZONE_LAYERS[10][s]][1]}" for s in (0, 1)]
            # 좌표의 작은 굴곡으로 반복을 분산한다. 같은 좌표를 색과 표면 값에 함께 쓴다.
            for s, side in enumerate("AB"):
                coords = code(-1080, -690 - s * 300, types.CMOT_FLOAT2, """
float2 p = (UV-.5)*60.;
p += float2(sin(p.y*.42+p.x*.24),cos(p.x*.45-p.y*.17))*.31;
return p/(""" + periods[s] + ");", UV=(uv, ""), Region=(mode, ""))
                for name, kind, y in (("Grain" + side, sampler.SAMPLERTYPE_COLOR, -1440), ("Data" + side, sampler.SAMPLERTYPE_MASKS, -1100)):
                    sample = node(unreal.MaterialExpressionTextureSampleParameter2D, -700, y - s * 700)
                    sample.set_editor_property("parameter_name", name)
                    sample.set_editor_property("texture", maps[name])
                    sample.set_editor_property("sampler_type", kind)
                    connect(coords, "", sample, "UVs")
                    nodes[name] = sample
            for j, (key, sample_type) in enumerate(channels.items()):
                sample = node(unreal.MaterialExpressionTextureSampleParameter2D, -700, j*345-300)
                sample.set_editor_property("parameter_name", key)
                sample.set_editor_property("texture", maps[key])
                sample.set_editor_property("sampler_type", sampler.SAMPLERTYPE_LINEAR_COLOR if key == "ORM" else sample_type)
                connect(uv, "", sample, "UVs")
                nodes[key] = sample
            # 같은 지도를 1 m쯤으로 흐린 것. 길과 풀이 만나는 띠를 찾는다.
            around = node(unreal.MaterialExpressionTextureSampleParameter2D, -700, -450)
            around.set_editor_property("parameter_name", "BaseColor")
            around.set_editor_property("texture", maps["BaseColor"])
            around.set_editor_property("sampler_type", sampler.SAMPLERTYPE_COLOR)
            around.set_editor_property("mip_value_mode", unreal.TextureMipValueMode.TMVM_MIP_LEVEL)
            around.set_editor_property("const_mip_value", 5)
            connect(uv, "", around, "UVs")
            # 큰 얼룩은 공용 노이즈를 돌린 축으로 읽는다. 모든 표면 채널에서 같은 마모 위치를 쓴다.
            stain = code(-310, -1910, types.CMOT_FLOAT1, """
float2 q = (UV-.5)*60.;
float3 n = Texture2DSample(NoiseTex,NoiseTexSampler,float2(.8*q.x-.6*q.y,.6*q.x+.8*q.y)/24.7+.205).rgb;
float3 m = Texture2DSample(NoiseTex,NoiseTexSampler,q/7.1+.37).rgb;
return smoothstep(.30,.66,n.r*.62+m.g*.38);
""", UV=(uv, ""), NoiseTex=(fringe, ""))
            # 물결은 젖은 곳에서만 읽고 기울기·집광·포말을 여러 표면 출력에서 공유한다.
            waves = node(unreal.MaterialExpressionTextureObject, -1560, 1790)
            field = unreal.load_asset(f"{root}/T_SurfaceWaves")
            if not field:
                raise RuntimeError("Import T_SurfaceWaves before refreshing M_BattleGround")
            waves.set_editor_property("texture", field)
            waves.set_editor_property("sampler_type", sampler.SAMPLERTYPE_LINEAR_COLOR)
            clock = node(unreal.MaterialExpressionTime, -1540, 2130)
            water = code(-990, 1790, types.CMOT_FLOAT4,
                         Path(__file__).with_name("WaterSurface.ush").read_text(encoding="utf-8"),
                         TexCoord=(uv, ""), Seconds=(clock, ""), Biome=(mode, ""), Liquid=(flow, ""),
                         DepthMask=(nodes["ORM"], "B"), Waves=(waves, ""))
            mirror = node(unreal.MaterialExpressionTextureObject, -1550, 3150)
            field = unreal.load_asset(f"{root}/T_MarshMirror")
            if not field:
                raise RuntimeError("Import T_MarshMirror before refreshing M_BattleGround")
            mirror.set_editor_property("texture", field)
            mirror.set_editor_property("sampler_type", sampler.SAMPLERTYPE_LINEAR_COLOR)
            eye = node(unreal.MaterialExpressionCameraVectorWS, -1540, 2990)
            fen = code(-940, 3240, types.CMOT_FLOAT4,
                       Path(__file__).with_name("MarshMirror.ush").read_text(encoding="utf-8"),
                       TexCoord=(uv, ""), Eye=(eye, ""), Biome=(mode, ""), Shore=(nodes["ORM"], "B"),
                       Current=(water, ""), Mirror=(mirror, ""))
            slag = node(unreal.MaterialExpressionTextureObject, -1560, 2400)
            field = unreal.load_asset(f"{root}/T_FurnaceFlow")
            if not field:
                raise RuntimeError("Import T_FurnaceFlow before refreshing M_BattleGround")
            slag.set_editor_property("texture", field)
            slag.set_editor_property("sampler_type", sampler.SAMPLERTYPE_LINEAR_COLOR)
            foundry = code(-985, 2370, types.CMOT_FLOAT4,
                           Path(__file__).with_name("FurnaceFlow.ush").read_text(encoding="utf-8"),
                           TexCoord=(uv, ""), Seconds=(clock, ""), Biome=(mode, ""),
                           LightMask=(nodes["ORM"], "A"), FlowTex=(slag, ""))
            # x: 두 겹이 섞이는 정도(높은 쪽이 이기게 하여 돌은 돌대로, 풀은 풀대로 끊어진다), y: 결의 세기.
            layer = code(-310, -1100, types.CMOT_FLOAT2, """
half y = max(dot(Tint,half3(.26,.63,.11)),.004);
half k = 0.;
if (Region == 1.) k = 1.-smoothstep(-.034,.068,Tint.g-Tint.r);
else if (Region == 2.) k = .8*smoothstep(.62,.38,(Tint.g-Tint.r)/y);
else if (Region == 3.) k = lerp(smoothstep(.42,.86,Wear)*.86,1.,smoothstep(.16,.09,y));
else if (Region == 4.) k = smoothstep(.55,.95,Wear)*.8;
else if (Region == 5.) k = smoothstep(.62,1.,1.-Wear)*.52;
else if (Region == 6.) k = smoothstep(.02,.22,(Tint.g-Tint.b)/y);
else if (Region == 7.) k = smoothstep(.40,.20,y)*(1.-smoothstep(.55,.8,(Tint.b-Tint.r)/y))*.8;
else if (Region == 8.) k = 1.-smoothstep(.2,.7,Mask.a);
else if (Region == 9.) k = smoothstep(.45,.85,Wear)*.8;
half high = (B.b-A.b)*.9;
k = saturate(lerp(k, smoothstep(.32,.68,k+high*.45), step(.02,k)*step(k,.98)));
half dry = lerp(1.-saturate(Mask.b), 1.-smoothstep(.47,.535,Mask.b), Liquid);
half lit = Region == 10. || Region == 9. ? saturate(Mask.a*2.) : 0.;
half ice = Region == 7. ? smoothstep(.42,.54,(Tint.b-Tint.r)/y) : 0.;
return half2(k, dry*(1.-lit)*(1.-ice*.75));
""", Region=(mode, ""), Liquid=(flow, ""), Mask=(nodes["ORM"], "RGBA"), Tint=(nodes["BaseColor"], "RGB"),
                         Wear=(stain, ""), A=(nodes["DataA"], "RGB"), B=(nodes["DataB"], "RGB"))
            # 표면 값의 순서를 거칠기, 가림, 경사 X, 경사 Y로 바꾸고 경사를 되돌린다.
            surface = code(-310, -900, types.CMOT_FLOAT4, """
half4 S = lerp(A,B,Layer.x);
return half4(S.r, S.b, (S.a-.5)*3.2, (S.g-.5)*3.2);
""", A=(nodes["DataA"], "RGBA"), B=(nodes["DataB"], "RGBA"), Layer=(layer, ""))
            # 비가 마르지 않은 자리: 낮은 틈부터 젖는다. 포장된 구역과 늪에만 넓다.
            damp = code(-310, -760, types.CMOT_FLOAT1, """
half reach = Region == 5. ? .78 : Region == 6. ? .62 : Region == 10. ? .5 : Region == 9. ? .62 : Region == 2. ? .42 : Region == 8. ? .30 : Region == 3. ? .16 : 0.;
return smoothstep(.62,.30,Wear+(Surface.y-.8)*.5)*reach*smoothstep(1.,4.,Bank);
""", Region=(mode, ""), Wear=(stain, ""), Surface=(surface, ""), Bank=(margin, ""))
            pigment = code(-40, -790, types.CMOT_FLOAT3,
                           "half MeanA = " + means[0] + ";\nhalf MeanB = " + means[1] + ";\n"
                           + Path(__file__).with_name("ZoneGround.ush").read_text(encoding="utf-8").replace(
                               '#include "Lawn.ush"\n', Path(__file__).with_name("Lawn.ush").read_text(encoding="utf-8")) + soil_tint + """
    c = lerp(c, SoilTint*clamp(.82*Relief+.22*Wear,.4,1.6), erosion);
}
// 마른 모래만 볕에 데운다. 물과 젖은 가장자리는 차갑게 남겨 물가의 색을 가른다.
if (Region == 4.) c *= lerp(half3(1.30,1.06,.80),1.,smoothstep(.42,.52,Packed.b));
return saturate(c);
""", Region=(mode, ""), Bank=(margin, ""), GrainA=(nodes["GrainA"], "RGB"), GrainB=(nodes["GrainB"], "RGB"),
                            Tint=(nodes["BaseColor"], "RGB"), Around=(around, "RGB"), Layer=(layer, ""), Packed=(nodes["ORM"], "RGBA"), Water=(flow, ""),
                            Wear=(stain, ""), Current=(water, ""), Reflection=(fen, ""), Damp=(damp, ""), Surface=(surface, ""),
                            WorldPos=(node(unreal.MaterialExpressionWorldPosition, -1550, -500), ""), TexNoise=(fringe, ""))
            output(pigment, "", prop.MP_BASE_COLOR)
            for channel, target, shader in (
                    ("G", prop.MP_ROUGHNESS, """
half wet = Liquid * smoothstep(.47,.535,Mask);
half inlay = (1.-Liquid)*smoothstep(.24,.63,Mask);
half rough = lerp(Base,Surface.x,.72*Layer.y);
rough = lerp(.82,rough,smoothstep(.04,2.,Bank));
rough += (Wear-.58)*.12;
if (Biome == 5. || Biome >= 8.) rough -= Biome == 9. ? .18 : .14;
half worn = lerp(clamp(rough,.34,.95),.16,Damp);
half polished = clamp(rough*.8,.2,.42);
half chop = saturate(length(Current.xy)*3.1);
half surface = lerp(.159,.286,chop) + .09*Current.w + (Biome == 6. ? .034 : .0);
return lerp(lerp(worn,polished,inlay),surface,wet);
"""),
                    ("R", prop.MP_AMBIENT_OCCLUSION, """
return Base*lerp(1.,Surface.y,Layer.y);
""")):
                extra = {"Current": (water, ""), "Biome": (mode, ""), "Bank": (margin, ""), "Wear": (stain, ""), "Mask": (nodes["ORM"], "B"), "Liquid": (flow, ""), "Damp": (damp, "")} if channel == "G" else {}
                result = code(-40, -530 if channel == "G" else -280, types.CMOT_FLOAT1, shader,
                              Base=(nodes["ORM"], channel), Surface=(surface, ""), Layer=(layer, ""), **extra)
                output(result, "", target)
            normal = code(-305, 180, types.CMOT_FLOAT3, """
half Wet = FlowAmount * smoothstep(.492,.539,Depth);
// 수면 아래의 큰 지형을 조금 남기고 바람이 바뀌는 방향에 따라 반사각을 바꾼다.
// 포장된 바닥은 줄눈을 깊게 판다.
half Cut = Region == 5. || Region == 6. || Region >= 8. ? 2.1 : 1.3;
half2 slope = Bump.xy * lerp(Cut,.32,Wet) + Current.xy*Wet;
return normalize(half3(slope + Surface.zw*Layer.y*lerp(Region == 5. ? .55 : Region == 7. ? 1. : Region == 2. ? 1.6 : 1.05,.5,Damp) + Slag.xy, Bump.z));
""", Bump=(nodes["Normal"], "RGB"), Depth=(nodes["ORM"], "B"), Current=(water, ""),
                          Surface=(surface, ""), Layer=(layer, ""), Damp=(damp, ""), Region=(mode, ""), FlowAmount=(flow, ""), Slag=(foundry, ""))
            output(normal, "", prop.MP_NORMAL)
            # 물은 ORM의 B에 해안으로부터의 부호 있는 거리를 저장한다. 같은 높이에서 파도와 거품을 함께 갱신한다.
            metallic = code(-350, 920, types.CMOT_FLOAT1, "return PackedMetal*(1.-WetArea)*smoothstep(.04,2.6,Bank);", Bank=(margin, ""),
                            PackedMetal=(nodes["ORM"], "B"), WetArea=(flow, ""))
            output(metallic, "", prop.MP_METALLIC)
            emission = code(-300, 620, types.CMOT_FLOAT3, """
float2 p = (TexCoord-.5)*float2(60.,-60.);
float u = (p.x-p.y)*.7071;
float v = (p.x+p.y)*.7071;
float t = Seconds;
// 광원과 장식의 발광만 남긴다. 모래와 눈, 흙도 그림자 안이면 어두워진다.
float3 radiance = Tint * LightMask * .85;
if (Biome == 3. || Biome == 7.) radiance = 0.;
if (Biome == 5.) radiance = Tint * max(LightMask-.095,0.) * .62;
if (Biome == 7.) {
    // 볕을 받은 눈 알갱이가 보는 방향에 따라 하나씩 반짝인다.
    float2 g = p*13.; float2 cell = floor(g);
    float h = frac(sin(dot(cell,float2(127.1,311.7)))*43758.5453);
    float2 o = frac(g)-.5;
    float wink = pow(.5+.5*sin(h*412.+t*(.6+h)+dot(Eye.xy,float2(160.,120.))),16.);
    float white = smoothstep(.34,.58,dot(Tint,.333))*(1.-smoothstep(.03,.12,Tint.b-Tint.r));
    radiance = step(.90,frac(h*37.))*exp2(-15.*dot(o,o))*wink*white*float3(3.4,3.9,4.6);
}
// 왕릉은 모래를 나타내는 알파를 제외하고 금박이 남은 곳만 희미하게 빛난다.
if (Biome == 8.) radiance = Tint * DepthMask * .21;
if (Biome == 4. || Biome == 6.) {
""" + Path(__file__).with_name("WaterLight.ush").read_text(encoding="utf-8") + """
} else if (Biome == 9.) {
    float q = Slag.z;
    float q2 = q*q;
    float3 heat = q2*float3(3.15, .631*q2, .046*q2*q2);
    float3 glow = float3(.157,.015,.001)*smoothstep(.014,.263,LightMask)*(.66+q*.64);
    radiance = heat*smoothstep(.31,.724,LightMask) + glow;
    radiance += float3(1.61,.619,.084)*Slag.w*Slag.w*smoothstep(.51,.92,LightMask);
} else if (Biome == 10.) {
    radiance *= 1.22 + .46*cos(length(p)*2.1-t*1.7);
    float arc = dot(normalize(p+.0001), float2(sin(t*.38),cos(t*.38)));
    radiance += pow(saturate(arc),42.)*LightMask*float3(1.5,1.05,.45);
}
if (Biome == 2. || Biome == 5.) {
    float light = sin(u*.83+v*.28+t*.19+.32*sin(v+t*.21));
    float slit = pow(saturate(.5+.5*light),8.) * (.74+.26*sin(v*1.52+u+t*.32));
    radiance += slit*sqrt(max(Tint,0.))*float3(.26,.33,.15);
}
return max(radiance,0.) * smoothstep(.08, Biome==4. || Biome==6. ? .73 : 2.64,Bank);
""", Bank=(margin, ""), Tint=(nodes["BaseColor"], "RGB"), LightMask=(nodes["ORM"], "A"), DepthMask=(nodes["ORM"], "B"),
                            TexCoord=(uv, ""), Biome=(mode, ""), Seconds=(clock, ""), Current=(water, ""), Slag=(foundry, ""),
                            Lamp=(code(-1100, 2850, types.CMOT_FLOAT3, beacon_location()), ""),
                            LightRate=(beacon_rate(node), ""), Eye=(eye, ""), Reflection=(fen, ""))
            output(emission, "", prop.MP_EMISSIVE_COLOR)
            materials.recompile_material(mat)
            save(mat)
        path = f"{root}/MI_{zone}"
        instance = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
            "MI_" + zone, root, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        materials.set_material_instance_parent(instance, mat)
        for key, value in maps.items():
            materials.set_material_instance_texture_parameter_value(instance, key, value)
            if materials.get_material_instance_texture_parameter_value(instance, key) != value:
                raise RuntimeError(f"Missing {key} for {zone}")
        for k in range(1, 10):
            materials.set_material_instance_static_switch_parameter_value(instance, f"Zone{k:02}", k == i)
        save(instance)
        # 경계에서 11 m 안쪽은 언제나 땅이다. 불투명하게 그리고 가장자리 계산을 뺀 자식을 바닥의 가운데에 쓴다(MmoBuildMap의 AddBattleSurface).
        core = solid(instance, zone)
        materials.set_material_instance_static_switch_parameter_value(core, "Core", True)
        save(core)
        unreal.log(f"[battle] Imported {zone}")


def step_material(key):
    """지면의 발자국과 파문에 수명, 강도, 무늬를 같은 슬롯으로 전달한다."""
    path = f"/Game/Effects/{key}"
    mat = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        key, "/Game/Effects", unreal.Material, unreal.MaterialFactoryNew())
    materials.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    node, connect, output, code = graph(mat)
    params = {}
    for i, name in enumerate(("Life", "Gain", "Seed")):
        value = node(unreal.MaterialExpressionPerInstanceCustomData, -1160, 140+i*220)
        value.set_editor_property("data_index", i)
        interp = node(unreal.MaterialExpressionVertexInterpolator, -740, 140+i*220)
        connect(value, "", interp, "")
        params[name] = (interp, "")
        if name == "Life":
            life = value
    return mat, node, connect, output, code, params, life


def finish_step(mat, node, connect, output, radiance):
    for coverage, target in ((False, unreal.MaterialProperty.MP_EMISSIVE_COLOR), (True, unreal.MaterialProperty.MP_OPACITY)):
        channels = node(unreal.MaterialExpressionComponentMask, -75, 130 if coverage else -75)
        for k in "rgba":
            channels.set_editor_property(k, (k == "a") == coverage)
        connect(radiance, "", channels, "")
        output(channels, "", target)
    materials.recompile_material(mat)
    save(mat)


def surface_mask(node, connect, code, parameter):
    """지면과 발자국, 암초가 동일한 구역의 ORM을 월드 좌표로 읽는다."""
    center = node(unreal.MaterialExpressionVectorParameter, -1410, -470)
    center.set_editor_property("parameter_name", "SurfaceOrigin")
    world = node(unreal.MaterialExpressionWorldPosition, -1410, -690)
    uv = code(-1020, -470, unreal.CustomMaterialOutputType.CMOT_FLOAT2, """
return saturate((P.yx-OriginWS.yx)*float2(1,-1)/6000.0+.5);
""", P=(world, ""), OriginWS=(center, ""))
    mask = node(unreal.MaterialExpressionTextureSampleParameter2D, -730, -460)
    mask.set_editor_property("parameter_name", parameter)
    mask.set_editor_property("texture", unreal.load_asset("/Game/Environment/Battles/Battle04/ORM"))
    mask.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    connect(uv, "", mask, "UVs")
    return world, center, mask


def powder_step():
    mat, node, connect, output, code, params, _ = step_material("M_PowderStep")
    _, center, mask = surface_mask(node, connect, code, "GroundMask")
    radiance = code(-320, -45, unreal.CustomMaterialOutputType.CMOT_FLOAT4,
                    Path(__file__).with_name("PowderStep.ush").read_text(encoding="utf-8"),
                    Zone=(center, ""), Rough=(mask, "G"), Sand=(mask, "A"),
                    UV=(node(unreal.MaterialExpressionTextureCoordinate, -710, -40), ""), **params)
    finish_step(mat, node, connect, output, radiance)


def water_step():
    """발자국이 물을 벗어난 부분은 지면과 같은 물가 마스크로 자른다."""
    mat, node, connect, output, code, params, life = step_material("M_WaterStep")
    world, center, mask = surface_mask(node, connect, code, "ShoreMask")
    clock = node(unreal.MaterialExpressionTime, -750, 1010)
    # 두 발이 같은 위치와 시각에서 같은 물높이를 보도록 월드 좌표를 쓴다.
    height = code(-285, 450, unreal.CustomMaterialOutputType.CMOT_FLOAT3, """
if (Life >= 0.) return 0.;
float surge = .98*sin(dot(W.xy,float2(.038,-.021))+Seconds*2.71)
            + .53*cos(dot(W.xy,float2(.053,.065))-Seconds*3.84);
return float3(0.,0.,surge*(OriginWS.z < 5. ? 1. : .54));
""", Life=(life, ""), W=(world, ""), OriginWS=(center, ""), Seconds=(clock, ""))
    output(height, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    # 물막이 발등과 맞닿은 픽셀에서만 색을 입힌다. 이동 후 파문은 기존처럼 빛만 더한다.
    depth = node(unreal.MaterialExpressionDepthFade, -740, 790)
    depth.set_editor_property("fade_distance_default", 24.)
    radiance = code(-330, -60, unreal.CustomMaterialOutputType.CMOT_FLOAT4, """
float wet = smoothstep(.506,.55,Shore.b)*(1.-smoothstep(.86,.99,Solid));
float2 p = UV*2.-1.;
if (wet < .001 || Gain < .001) return 0.;
// 물이 밝은 맵은 자동 노출이 내려가 같은 빛이 절반도 남지 않는다. 내려간 만큼 되돌린다.
float regain = clamp(1./max(ResolvedView.PreExposure,.05),1.,2.8);
if (Life < -.5) {
    // 서 있어도 발목에서 고리가 천천히 퍼진다. 판을 넓힌 만큼 안쪽 무늬의 좌표를 되돌린다.
    float r = length(p);
    float spread = frac(Seconds*.42+Seed);
    float ring = (1.-smoothstep(.0,.075,abs(r-(.16+.76*spread))))*(1.-spread)*smoothstep(0.,.14,spread);
    float again = frac(spread+.5);
    ring += .7*(1.-smoothstep(.0,.065,abs(r-(.16+.76*again))))*(1.-again)*smoothstep(0.,.14,again);
    ring *= .45+.55*smoothstep(-.7,.8,sin(atan2(p.y,p.x)*3.+Seed*19.+Seconds*.8));
    p *= 1.6;
    float sea = OriginWS.z < 5. ? 1. : 0.;
    float pulse = Seconds*(1.71+sea*1.83) + Seed*24.;
    float chop = sin(dot(p,float2(16.7,8.3)) + pulse) + .68*cos(dot(p,float2(-13.7,21.2))-pulse);
    float radius = length(p*float2(1.03,.89)) + .035*chop;
    float weight = saturate(wet*Gain)*(1.-smoothstep(.51,.96,radius));
    float edge = 1.-smoothstep(.004,.061,Depth);
    float under = 1.-smoothstep(.37,.58,Depth);
    float bands = 1.-smoothstep(.015,.113,abs(radius-.46-.062*sin(pulse+p.y*4.)));
    float sparkle = smoothstep(-.26,1.49,chop);
    float fleck = .5+.5*sin(p.x*53.+p.y*29.+pulse+chop*2.6);
    float glint = edge*(.13+.42*sparkle+.33*fleck) + (.21*bands+.027)*(sparkle+.05)*(.26+fleck*.94);
    float3 sky = lerp(float3(.39,.198,.59),float3(.57,1.,1.13),sea);
    float3 tint = lerp(float3(.049,.019,.089),float3(.034,.204,.281),sea);
    float opacity = weight*(.80*under+.10*(1.-smoothstep(.17,.63,radius)));
    float halo = saturate(wet*Gain)*ring*(1.-smoothstep(.80,.98,r));
    return float4(tint*opacity + sky*regain*(weight*glint*1.5 + halo*.46),opacity);
}
float2 current = float2(p.x, p.y*.89);
// 스킬이 만든 큰 물결은 발자국의 무늬를 늘리면 뭉툭한 얼룩이 된다. 커진 만큼 촘촘히 하고 얇은 거품 그물로 바꾼다.
float2 ground = WSDemote(GetWorldPosition(Parameters)).xy;
float grain = clamp(length(ddx(ground))/max(length(ddx(UV)),1e-5)/150.,1.,6.), wide = saturate(grain-1.);
float2 q = current*float2(16.,11.)*lerp(1.,grain*.8,wide) + Seed*31.;
q += wide*(1.3*sin(q.yx*.37+Life*2.)+.7*sin(q.yx*.83-Life*3.));
float forward = sin(q.y*1.3 + q.x*.58 - Life*4.5);
float swirl = cos(q.x*1.14 - q.y*.9 + Life*6.3);
float breakup = sin(q.x*2.3 + q.y*1.64 + forward) + cos(q.y*2.65+swirl) + .84*forward;
float radius = length(current) + .019*forward + .016*swirl;
float cycle = Life*(1.35-Life*.35);
float phase = radius - (.096 + .655*cycle);
float crest = 1.-smoothstep(.007/grain,.062/lerp(1.,grain*.8,wide),abs(phase));
float tail = 1.-smoothstep(.005,.038,abs(phase + .173 + swirl*.025));
float flecks = lerp(smoothstep(-.25,1.7,breakup),pow(1.-smoothstep(0.,.62,abs(breakup-.2)),1.6),wide);
float sides = smoothstep(.16,.84,abs(p.x)/max(.01,radius));
float pulse = (crest+.38*tail*smoothstep(.15,.35,Life))*(.1+.90*flecks)*(.25+.75*sides);
float edge = smoothstep(.014,.105,Life)*(1.-smoothstep(.2,.96,Life));
float foam = (1.-smoothstep(.04,.45,radius))*(1.-smoothstep(.06,.42,Life))*(.03+.65*flecks);
float3 color = OriginWS.z < 5. ? float3(.53,1.22,1.38) : float3(.38,.23,.67);
return float4(color * regain * Gain * wet * (pulse*edge + foam),0.);
""", UV=(node(unreal.MaterialExpressionTextureCoordinate, -710, -40), ""),
                    OriginWS=(center, ""), Shore=(mask, "RGB"), Solid=(mask, "A"), Depth=(depth, ""),
                    Seconds=(clock, ""), **params)
    finish_step(mat, node, connect, output, radiance)


def fire_material(root):
    """화염과 불티를 별도 섹션에 모아 불투명한 풀과 돌에 반투명 비용을 더하지 않는다."""
    key = "M_FieldFire"
    path = f"{root}/{key}"
    mat = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        key, root, unreal.Material, unreal.MaterialFactoryNew())
    materials.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    node, connect, output, code = graph(mat)
    types = unreal.CustomMaterialOutputType
    prop = unreal.MaterialProperty
    uv = node(unreal.MaterialExpressionTextureCoordinate, -1090, -20)
    pigment = node(unreal.MaterialExpressionVertexColor, -1090, -260)
    time = node(unreal.MaterialExpressionTime, -1090, 260)
    pins = dict(Tags=(uv, ""), Seconds=(time, ""), H=(pigment, "A"))
    motion = code(-530, 310, types.CMOT_FLOAT3, """
float k = floor(Tags.x);
float phase = Tags.y;
float t = Seconds;
if (k == 5.) {
    // 숯에 닿은 면을 고정하고 불꽃 중심에서 끝까지 굽힘과 높이 변화를 누적한다.
    float sway = sin(t*5.6 - H*6. + phase);
    float gust = cos(t*3.7 + H*3. + phase*.36);
    float lift = sin(t*8.3 + phase*2.) + .46*sin(t*14.5 - phase);
    return float3(sway*7. + gust*4.,gust*8. - sway*2.,lift*12.) * H * H;
}
float wind = t*.89 + phase;
float3 delta = float3(34.*sin(wind), 27.*cos(wind*1.7), 15.*sin(wind*1.4));
if (k == 4.) {
    float rise = frac(t*.34 + phase);
    delta = float3(12.*sin(wind*1.21),14.*cos(wind*1.72) + 51.*rise,(rise-.46)*198.);
}
return delta;
""", **pins)
    output(motion, "", prop.MP_WORLD_POSITION_OFFSET)
    radiance = code(-570, -200, types.CMOT_FLOAT3, """
float k = floor(Tags.x);
float x = frac(Tags.x)*4.-1.;
float seed = Tags.y;
float t = Seconds;
if (k == 5.) {
    float flow = H * 11. - t*9. + seed*2.;
    float tongue = x + (sin(flow + x*.7) + .46*cos(flow*1.71 + seed)) * (.085+.25*H);
    float advection = .56 + .24*sin(flow+3.*x) + .16*sin(flow*2.17+7.*x+seed);
    float burn = 1.-smoothstep(.53,1.,H+.29*(.55-advection));
    float envelope = saturate(1.-x*x) * saturate(1.14-abs(tongue)) * burn;
    float core = saturate((1.-abs(tongue)) * (1.-H) * 1.54 + advection*.35);
    float3 light = lerp(float3(1.82,.102,.006),float3(3.4,1.31,.089),core*core);
    return light*envelope*(.28+.58*advection)*smoothstep(0.,.14,H);
}
float2 d = float2(x,2.*H-1.);
float bright = saturate(1.-dot(d,d));
float gain = (k == 2. ? 4.4 : 5.6)*(.78+.22*sin(seed*9.+t*2.7));
if (k == 4.) {
    float cycle = frac(t*.34 + seed);
    gain *= smoothstep(.0,.13,cycle)*(1.-smoothstep(.56,1.,cycle));
}
return Paint.rgb*gain*bright*bright;
""", Paint=(pigment, ""), **pins)
    output(radiance, "", prop.MP_EMISSIVE_COLOR)
    materials.recompile_material(mat)
    save(mat)
    return mat


def brush_positions(root):
    path = root + "/MPC_FieldTouch"
    names = ("PlayerBrush", "TargetBrush")
    if assets.does_asset_exist(path):
        field = unreal.load_asset(path)
    else:
        vectors = []
        for name in names:
            value = unreal.CollectionVectorParameter()
            value.set_editor_property("parameter_name", name)
            value.set_editor_property("default_value", unreal.LinearColor(0., 0., 0., 0.))
            vectors.append(value)
        field = tools.create_asset("MPC_FieldTouch", root, unreal.MaterialParameterCollection,
                                   unreal.MaterialParameterCollectionFactoryNew())
        field.set_editor_property("vector_parameters", vectors)
        save(field)
    if tuple(str(v.get_editor_property("parameter_name")) for v in field.get_editor_property("vector_parameters")) != names:
        raise RuntimeError("Unexpected brush parameters")
    return field


def battle_details(directory=None):
    """풀과 돌, 떨어지는 꽃잎은 불투명하게 두고 불꽃과 빛에만 가산 재질을 쓴다."""
    root = "/Game/Environment/Battles"
    field = brush_positions(root)
    path = root + "/M_FieldDetails"
    mat = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        "M_FieldDetails", root, unreal.Material, unreal.MaterialFactoryNew())
    materials.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)

    def node(cls, x, y):
        return materials.create_material_expression(mat, cls, x, y)

    pigment = node(unreal.MaterialExpressionVertexColor, -900, -300)
    uv = node(unreal.MaterialExpressionTextureCoordinate, -900, 0)
    time = node(unreal.MaterialExpressionTime, -900, 200)
    pos = node(unreal.MaterialExpressionWorldPosition, -900, 400)
    prop = unreal.MaterialProperty

    def brush(label, y):
        param = node(unreal.MaterialExpressionCollectionParameter, -900, y)
        param.set_editor_property("collection", field)
        param.set_editor_property("parameter_name", label)
        return param

    def expression(output, y, src, links):
        part = node(unreal.MaterialExpressionCustom, -400, y)
        kind = unreal.CustomMaterialOutputType
        part.set_editor_property("output_type", kind.CMOT_FLOAT1 if output in (prop.MP_ROUGHNESS, prop.MP_METALLIC) else kind.CMOT_FLOAT3)
        part.set_editor_property("code", src)
        pins = []
        for label in links:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", label)
            pins.append(pin)
        part.set_editor_property("inputs", pins)
        for label, value in links.items():
            channel = "A" if label == "RootHeight" else ""
            if not materials.connect_material_expressions(value, channel, part, label):
                raise RuntimeError(f"Missing input {label}")
        if output is None:
            return part
        if not materials.connect_material_property(part, "", output):
            raise RuntimeError(f"Missing output {output}")

    # 돌에는 사면의 높이까지 포함한 좌표로 잔결을 더한다. 흔들리는 식물과 공중 입자는 원래 색을 유지한다.
    coords = node(unreal.MaterialExpressionCustom, -1470, -670)
    coords.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    coords.set_editor_property("code", "return (PositionWS.xy + PositionWS.z*float2(.58,.32))/192.;")
    pin = unreal.CustomInput()
    pin.set_editor_property("input_name", "PositionWS")
    coords.set_editor_property("inputs", [pin])
    grain = node(unreal.MaterialExpressionTextureSample, -900, -720)
    grain.set_editor_property("texture", unreal.load_asset(root + "/Surface/gravelly_sand_diff"))
    if not (materials.connect_material_expressions(pos, "", coords, "PositionWS")
            and materials.connect_material_expressions(coords, "", grain, "UVs")):
        raise RuntimeError("Missing debris texture coordinates")
    # 면의 법선과 가장 가까운 투영면을 고른다. 접선 공간에 되돌려 잎의 양면 셰이딩은 그대로 둔다.
    split = node(unreal.MaterialExpressionTextureObject, -910, -1450)
    split.set_editor_property("texture", unreal.load_asset(root + "/Surface/rocky_terrain_02_nor_gl"))
    split.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    expression(prop.MP_NORMAL, -1440, """
float3 dx = ddx(P.xyz);
float3 dy = ddy(P.xyz);
[branch] if (Tags.x < 6.5) return float3(0.,0.,1.);
float3 n = abs(Parameters.TangentToWorld[2].xyz);
float3 u = (n.x>max(n.y,n.z)) ? float3(0.,1.,0.) : float3(1.,0.,0.);
float3 v = n.z>=max(n.x,n.y) ? float3(0.,1.,0.) : float3(0.,0.,1.);
float2 q = float2(dot(P.xyz,u),dot(P.xyz,v)) / 94.;
float2 gx = float2(dot(dx,u),dot(dx,v)) / 94.;
float2 gy = float2(dot(dy,u),dot(dy,v)) / 94.;
float2 bump = Texture2DSampleGrad(RockMap,RockMapSampler,q,gx,gy).rg*2.-1.;
float3 relief = u*bump.x + v*bump.y;
float2 local = float2(dot(Parameters.TangentToWorld[0].xyz, relief), dot(Parameters.TangentToWorld[1].xyz, relief));
float amount = Tags.x < 7.5 ? 1.27 : (Tags.x<8.5 ? .68 : (Tags.x>10.5 ? .86 : 1.05));
return normalize(float3(local*amount,1.));
""", {"P": pos, "Tags": uv, "RockMap": split})
    # 같은 돌 위의 광맥, 반사와 거칠기가 일치하도록 세 값을 한 번에 계산한다.
    strata = expression(None, -1120, """
float seam = dot(P.xyz, float3(.036,-.015,.068));
float damp = 1.-smoothstep(.034,.168,fwidth(seam));
if (Tags.x < 6.5) return float3(1.,0.,.78);
float dust = saturate(dot(Grain.rgb,float3(.47,1.45,.28)));
float bend = sin(dot(P.xyz, float3(.128,.166,-.21)));
float plane = seam + dust*.382 + .12*bend;
float split = abs(frac(plane)-.5);
float trace = (1.-smoothstep(.012,.152,split))*damp;
float flake = smoothstep(.51,.77,dust)*(.44+.56*trace);
float gloss = 0.;
float shade = .46+1.33*dust;
float rough = .792-.17*dust;
if (Tags.x<7.5) {
    // 광산 돌 속의 얇은 동광맥만 금속으로 반사한다.
    float lode = Tags.x>7.16 ? 1. : 0.;
    gloss = saturate(.76*trace+.49*flake)*lode;
    shade *= (.96+.15*bend)+.23*gloss-.18*trace*(1.-lode);
    rough = lerp(.777-.19*dust,.312,gloss);
} else if (Tags.x<8.5) {
    float wet = 1.-smoothstep(2.,14.,P.z+3.*(dust-.4));
    shade *= 1.-.287*wet+.18*trace;
    rough = lerp(rough,.29+.09*dust,wet);
} else if (Tags.x<9.5) {
    gloss = .39*flake;
    shade *= .77+.39*trace;
    rough = .64-.31*gloss;
} else if (Tags.x<10.5) {
    shade *= .89+.48*trace;
    rough = .53+.16*dust-.21*trace;
} else {
    // 압축된 사암의 층을 따라 침식된 홈과 밝게 드러난 속살을 같은 간격으로 넣는다.
    float layer = .109*P.z+.018*P.x-.007*P.y + .91*dust+.079*bend;
    float scatter = saturate(.42+.68*dust+.31*sin(seam*1.32+bend));
    float edge = frac(layer);
    float hollow = 1.-smoothstep(.012,.138,abs(edge-.49));
    float band = smoothstep(.52,.665,edge)*(1.-smoothstep(.69,.91,edge));
    shade *= .97+.103*bend+.059*trace+scatter*damp*(.196*band-.259*hollow);
    rough = .843-.136*dust+.082*hollow*scatter;
}
return float3(shade,gloss,rough);
""", {"P": pos, "Tags": uv, "Grain": grain})
    expression(prop.MP_BASE_COLOR, -480, """
float coarse = clamp(dot(Grain.rgb,float3(.27,.64,.09))/.184,.49,1.68);
float2 p = (Tags-float2(1.66,.5))/float2(.116,.46);
float detail = 1.-smoothstep(.039,.155,max(length(ddx(p)),length(ddy(p))));
if (Tags.x > 6.5) {
    // 채도 높은 조각이 색종이처럼 떠 보이지 않게 흙빛으로 가라앉히고, 옆면은 틈새처럼 어둡게 둔다.
    float3 stone = lerp(dot(Dye.rgb,float3(.3,.59,.11)).xxx,Dye.rgb,Tags.x<7.5 ? .88 : .94)*RockLayer.x
                 * lerp(.42,Tags.x<7.5 ? .84 : .94,smoothstep(-.1,.85,Parameters.TangentToWorld[2].z));
    if (Tags.x>10.5) {
        // 돌 아랫단에 모인 황토와 표면의 옅은 먼지에는 금속 반사가 없다.
        float silt = smoothstep(.63,.945,Tags.y)*.51+.23*saturate(coarse-.75);
        return lerp(stone, float3(.53,.315,.133)*RockLayer.x, silt);
    }
    float3 mineral = Tags.x<7.5 ? float3(.356,.125,.037) : float3(.15,.124,.102);
    return lerp(stone,min(1.,stone+mineral),RockLayer.y);
}
if (Tags.x < -2.8) {
    float facetDistance = abs(frac(Tags.y * 3.7 + .29*coarse + Tags.x * 1.53)-.5);
    float fault = (1.-smoothstep(.009,.056,facetDistance)) * smoothstep(.15,.52,Tags.y);
    return Dye.rgb*(.81+.19*coarse) + float3(.22,.31,.34)*fault;
}
if (Tags.x>2.16 && Tags.x<2.84) {
    // 잎 끝에 가까워질수록 양쪽 잔맥을 가늘게 한다. 한 픽셀보다 작은 선은 걷어 낸다.
    float mid = abs(Tags.x-2.5)/.26;
    float along = 1.-Tags.y;
    float nearLeaf = 1.-smoothstep(.048,.175,max(length(ddx(Tags)),length(ddy(Tags))));
    float stepY = along*(8.-along*1.6) - mid*(1.32-along*.55)+.068*sin(13.*mid+along*21.);
    float vein = abs(frac(stepY+.5)-.5);
    float spine = 1.-smoothstep(.026,.124,mid);
    float twig = (1.-smoothstep(.018,.13,vein)) * (1.-smoothstep(.46,.99,mid));
    float rim = smoothstep(.78,.986,mid);
    float3 tint = Dye.rgb*lerp(.87,1.08,coarse*.52);
    tint *= 1.+nearLeaf*(.37*twig+.64*spine-.18+.095*sin(stepY*6.283));
    return tint+float3(.012,.022,.001)*rim*along;
}
if (Tags.x>1.51 && Tags.x<1.81) {
    // 수련 잎 가장자리와 중심에서 뻗어 나간 잎맥. 멀어지면 작은 줄부터 걷어 낸다.
    float r = length(p);
    float a = atan2(p.y,p.x+.0001);
    float thin = abs(frac(a*2.54648+.034*sin(r*9.)+.016*coarse+.5)-.5)*r;
    float vein = (1.-smoothstep(.002,.036,thin))*smoothstep(.08,.37,r);
    float rim = smoothstep(.77,.976,r);
    return Dye.rgb*(.73+.26*coarse+detail*.36*vein) + float3(.061,.048,.007)*rim;
}
if (Tags.x == 4. || abs(Tags.x-5.) < .15) {
    float grit = smoothstep(.32,1.65,coarse);
    return Dye.rgb*(coarse*.77+.31)*lerp(float3(.62,.49,.39),float3(.928,1.,1.09),grit);
}
return Dye.rgb*lerp(coarse,1.,saturate(Tags.x*2.));
""", {"Dye": pigment, "Tags": uv, "Grain": grain, "RockLayer": strata})
    expression(prop.MP_METALLIC, -594, "return (Tags.x == 4. || abs(Tags.x-5.) < .15) ? .76 : RockLayer.y;",
               {"Tags": uv, "RockLayer": strata})
    expression(prop.MP_ROUGHNESS, 40, """
if (Tags.x > 6.5) return RockLayer.z;
if (Tags.x < -2.8) return .18+.25*(1.-saturate(Tags.y));
if (Tags.x>2.16 && Tags.x<2.84) return .49+.1*abs(Tags.x-2.5);
if (abs(Tags.x-5.) < .15) return .316+.19*saturate(1.-Grain.g*4.4);
if (Tags.x == 4.) return .329+.29*saturate(1.-Grain.g*4.4);
float r = Tags.x>1.51 && Tags.x<1.81 ? .34 : (Tags.x>1.81 && Tags.x<1.93 ? .56 : .78);
return r;
""", {"Tags": uv, "Grain": grain, "RockLayer": strata})
    base = node(unreal.MaterialExpressionTextureCoordinate, -900, 1200)
    base.set_editor_property("coordinate_index", 1)
    motion = expression(None, 200, """
float k = Tags.x;
float phase = Tags.y;
float t = Seconds;
float cycle = frac(t*.21+phase);
float3 delta = 0.;
if (k > .1 && k < 1.5) {
    float gust = .66 + .32*sin(dot(P.xy,float2(.003,.006)) - t*1.2);
    float sway = sin(dot(P.xy,float2(.006,.012)) + t*2.2)+.31*cos(P.x*.023+t*3.);
    delta = float3(3.5, 2.3, -.55) * sway * gust * saturate(k*1.12);
} else if (k > 1.51 && k < 1.93) {
    // 잎과 꽃의 뿌리를 분리하지 않고 늪의 수면을 따라 수 mm씩 움직인다.
    delta.z = .30*sin(dot(P.xy,float2(.038,-.021))+t*2.71)+.15*cos(dot(P.xy,float2(.053,.065))-t*3.84);
} else if (k>2.16 && k<2.84) {
    float wind = t*1.52+dot(P.xy,float2(.014,.011));
    float gust = sin(wind)*.88+.32*sin(wind*2.17+t*.35);
    // FBX의 V좌표는 가져오면서 반전되므로 1이 뿌리다.
    delta = float3(2.43,1.55,-.45)*gust*(1.-phase)*(1.-phase);
} else if (k == 3.5) {
    // 바닥에 구운 물결에 직각으로 이동하고, 반복 경계에서는 땅 밑으로 가라앉는다.
    float run = frac(t*(.25+.043*cos(phase*5.)) + phase);
    float arc = sin(3.14159*run);
    float crosswind = sin(phase*6.+run*8.)*39.;
    delta.xy = (run-.5)*float2(342.,646.) + crosswind*float2(.884,-.468);
    delta.z = 23.*arc*arc - 149.*(1.-smoothstep(.019,.23,arc));
} else if (k == 3.) {
    float wind = t*.89 + phase;
    delta = float3(34.*sin(wind), 27.*cos(wind*1.7) + 54.*(cycle-.5), (.5-cycle)*235.);
}
// 카메라 위치에 상관없이 발밑과 선택한 대상 근처의 잎만 휜다. 뿌리는 움직이지 않는다.
bool blade = k > 2.16 && k < 2.84;
if (blade || (k > .1 && k < 1.5)) {
    // 통잎과 야자는 같은 뿌리에서 난 잎이 함께 기울도록 두 번째 UV의 거리로 뿌리를 복원한다.
    float2 offset = blade ? (RootUV-.5)*100. : 0.;
    float2 da = (P.xy-offset) - Player.xy;
    float2 db = (P.xy-offset) - Foe.xy;
    float a = (1.-smoothstep(34.,129.,length(da)))*Player.z;
    float b = (1.-smoothstep(28.,117.,length(db)))*Foe.z;
    float2 away = a>b ? da : db;
    float bend = max(a,b)*(blade ? 1. : saturate(k*1.59)*.44);
    float lift = max(P.z-1.-(blade ? RootHeight*100. : 0.),0.);
    float2 outward = away*rsqrt(dot(away,away)+499.);
    delta.xy += (outward*min(46.,.58*lift)+offset*.164)*bend;
    delta.z -= lift*.672*bend;
}
return delta;
""", {"Tags": uv, "P": pos, "Seconds": time, "Player": brush("PlayerBrush", 750), "Foe": brush("TargetBrush", 990),
      "RootUV": base, "RootHeight": pigment})
    # 움직이는 것이 없는 칸(MmoMapCommandlets의 ShapeBattleDetails)은 흔들림 계산과 움직임 벡터 패스를 통째로 건너뛴다.
    still = node(unreal.MaterialExpressionStaticSwitchParameter, -100, 200)
    still.set_editor_property("parameter_name", "Still")
    rest = node(unreal.MaterialExpressionConstant3Vector, -400, 330)
    if not (materials.connect_material_expressions(rest, "", still, "True") and materials.connect_material_expressions(motion, "", still, "False")
            and materials.connect_material_property(still, "", prop.MP_WORLD_POSITION_OFFSET)):
        raise RuntimeError("Missing still switch")
    expression(prop.MP_EMISSIVE_COLOR, -150, """
float k = Tags.x;
float t = Seconds;
if (k > 6.5) return float3(0.,0.,0.);
float gain = k < -2.8 ? .025 : .10;
if (k == 4.) return Dye.rgb*float3(.58,.16,.046)*(.65+.16*sin(t*1.75+P.y*.066-P.x*.031));
if (k == 3.5) return Dye.rgb*(.31+.17*sin(Tags.y*5.+t*2.6));
if (k == 3.) {
    float cycle = frac(t*.21+Tags.y);
    gain = .10*smoothstep(.0,.12,min(cycle,1.-cycle));
} else if (k > 5.5) {
    gain = 2.5*(.75+.24*sin(Tags.y*9.+t*4.));
}
return Dye.rgb * gain;
""", {"Dye": pigment, "Tags": uv, "Seconds": time, "P": pos})
    materials.recompile_material(mat)
    save(mat)
    calm = root + "/MI_FieldStill"
    calm = unreal.load_asset(calm) if assets.does_asset_exist(calm) else tools.create_asset(
        "MI_FieldStill", root, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(calm, mat)
    materials.set_material_instance_static_switch_parameter_value(calm, "Still", True)
    materials.update_material_instance(calm)
    save(calm)
    flame = fire_material(root)
    if directory is not None:
        import_details(directory, root, mat, flame)


def import_details(directory, root, mat, flame):
    """재질이 바뀌지 않은 구역은 장식 메시만 교체해도 된다."""
    if not mat or not flame:
        raise RuntimeError("Missing field detail materials")
    area = int(os.environ.get("MMO_BATTLE_DETAIL", "0"))
    if not 0 <= area <= 10:
        raise ValueError("Invalid MMO_BATTLE_DETAIL value")
    for i in ([area] if area else range(1, 11)):
        name = f"SM_Detail{i:02}"
        mesh = import_mesh(directory / (name + ".fbx"), root)
        # 단일 재질이었던 FBX를 재임포트하면 쓰지 않는 기본 슬롯이 맨 앞에 남을 수 있다.
        editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        editor = editor or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
        slots = mesh.get_editor_property("static_materials")
        names = [str(slot.get_editor_property("material_slot_name")) for slot in slots]
        sections = range(mesh.get_num_sections(0))
        active = [names[editor.get_lod_material_slot(mesh, 0, j)] for j in sections]
        expected = ["Field"] if i in (1, 5, 8) else ["Field", "Flame"]
        if i in (7, 8):
            expected.append("Ground")
        if sorted(active) != expected:
            raise RuntimeError(f"Unexpected detail sections: {name}, {active}")
        ordered = sorted(active)
        if names != ordered:
            mesh.set_editor_property("static_materials", [slots[names.index(key)] for key in ordered])
            for j, key in enumerate(active):
                editor.set_lod_material_slot(mesh, ordered.index(key), 0, j)
        mesh.set_material(0, mat)
        if "Flame" in ordered:
            mesh.set_material(ordered.index("Flame"), flame)
        if "Ground" in ordered:
            mesh.set_material(ordered.index("Ground"), unreal.load_asset(f"{root}/MI_Battle{i:02}"))
        for j, key in enumerate(active):
            if editor.get_lod_material_slot(mesh, 0, j) != ordered.index(key):
                raise RuntimeError(f"Wrong detail section assignment: {name}, {j}")
        save(mesh)
        unreal.log(f"[details] {name} {mesh.get_num_triangles(0)} triangles")


group = os.environ.get("MMO_TRIPO_PROPS_ONLY", "")
if group not in ("", "frontier", "1", "town", "battle", "ground", "surface", "soil", "shader", "foundry", "crucible", "smelter", "quarry", "beacon", "reef", "cherry", "willow", "fir", "rime", "papyrus", "pharaoh", "mirror", "water", "waves", "steps", "powder", "weather", "astral", "crystal", "aperture", "awning", "loot", "harvest", "rocks", "rock_shader", "effects", "details", "detail_mesh", "contacts", "leaves", "frontier_shader", "shrubs", "trees", "herb", "rustic", "market", "solid", "distance"):
    raise ValueError("Invalid MMO_TRIPO_PROPS_ONLY value")
if group in ("", "frontier"):
    frontier()
if group in ("leaves", "frontier_shader"):
    maps = {k: texture(ART / "environment/textures" / f"T_Frontier_{k}.png", ATLAS, k) if group == "leaves"
            else unreal.load_asset(f"{ATLAS}/T_Frontier_{k}") for k in ("BaseColor", "Normal", "ORME")}
    if not all(maps.values()):
        raise RuntimeError("Missing foliage textures")
    make_material(maps, False)
    make_material(maps, True)
if group == "shrubs":
    for name, fit, meters, sway in FOLIAGE_MESHES:
        if name in SHRUBS | TUFTS:
            mat = unreal.load_asset(f"{ATLAS}/MI_Wind_{sway}")
            if not mat:
                raise RuntimeError("Missing shrub wind material")
            bring(ART / "environment/foliage" / f"{name}.fbx", "/Game/Environment/Foliage",
                  name, fit, meters, None, mat)
    for name, fit, meters, sway in PROPS:
        if name == "gather_ginseng":
            bring(ART / "entities" / f"{name}.fbx", "/Game/Props", name, fit, meters, None, unreal.load_asset(f"{ATLAS}/MI_Wind_{sway}"))
if group == "herb":
    leaf = make_material({k: unreal.load_asset(f"{ATLAS}/T_Frontier_{k}") for k in ("BaseColor", "Normal", "ORME")}, True)
    path = f"{ATLAS}/MI_Herb"
    herb = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        "MI_Herb", ATLAS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(herb, leaf)
    materials.set_material_instance_scalar_parameter_value(herb, "Sway", 4.)
    materials.set_material_instance_scalar_parameter_value(herb, "Silver", 1.)
    save(herb)
    for name, fit, meters, sway in PROPS:
        if name == "gather_mugwort":
            bring(ART / "entities" / f"{name}.fbx", "/Game/Props", name, fit, meters, None, herb)
if group == "trees":
    make_material({k: unreal.load_asset(f"{ATLAS}/T_Frontier_{k}") for k in ("BaseColor", "Normal", "ORME")}, True)
    for name, fit, meters, footprint, sway in ENVIRONMENT:
        if name.startswith("tree"):
            bring(ART / "environment" / f"{name}.fbx", "/Game/Environment", name, fit, meters, footprint, unreal.load_asset(f"{ATLAS}/MI_Wind_{sway}"))
    for name, fit, meters, sway in PROPS:
        if name in ("gather_oak", "gather_pine"):
            bring(ART / "entities" / f"{name}.fbx", "/Game/Props", name, fit, meters, None, unreal.load_asset(f"{ATLAS}/MI_Wind_{sway}"))
if group == "rustic":
    plain = unreal.load_asset(f"{ATLAS}/M_Frontier")
    for name, fit, meters, footprint, sway in ENVIRONMENT:
        if name in RUSTIC:
            bring(ART / "environment" / f"{name}.fbx", "/Game/Environment", name, fit, meters, footprint, plain)
    for name, fit, meters, sway in FOLIAGE_MESHES:
        if name in RUSTIC:
            bring(ART / "environment/foliage" / f"{name}.fbx", "/Game/Environment/Foliage", name, fit, meters, None, plain)
    for name, fit, meters, _ in PROPS:
        if name in LODES:
            bring(ART / "entities" / f"{name}.fbx", "/Game/Props", name, fit, meters, None, plain)
if group in ("harvest", "market"):
    solid = unreal.load_asset(f"{ATLAS}/M_Frontier")
    if not solid:
        raise RuntimeError("Missing frontier material")
    selected = MARKET if group == "market" else {"hay"}
    for name, fit, meters, footprint, _ in ENVIRONMENT:
        if name in selected:
            bring(ART / "environment" / f"{name}.fbx", "/Game/Environment", name, fit, meters, footprint, solid)
if group == "loot":
    solid = loot_material()
    for name, fit, meters, _ in PROPS:
        if name in LOOT:
            bring(ART / "entities" / f"{name}.fbx", "/Game/Props", name, fit, meters, None, solid[name])
if group in ("rocks", "rock_shader"):
    stone = rock_material(shader_only=group == "rock_shader")
    if group == "rocks":
        for name, fit, meters, footprint, _ in ENVIRONMENT:
            if name in ROCKS:
                bring(ART / "environment" / f"{name}.fbx", "/Game/Environment", name, fit, meters, footprint, stone)
if group in ("aperture", "awning"):
    for name in ("Frontier/M_Frontier", "Frontier/M_FrontierWind", "Frontier/M_FracturedRock", "Tripo/M_Crucible",
                 "Tripo/M_SmelterDrive", "Tripo/M_TownBuilding", "Tripo/M_BattleProp", "Tripo/M_AstralRelic", "Tripo/M_QuarryWall", "Tripo/M_TideBeacon", "Tripo/M_TideReef", "Tripo/M_Cherry", "Tripo/M_Willow", "Tripo/M_Fir", "Tripo/M_RimeWall", "Tripo/M_SunPillar", "Tripo/M_Pharaoh"):
        if group == "awning" and name != "Frontier/M_Frontier":
            continue
        mat = unreal.load_asset(f"/Game/Environment/{name}")
        mask = materials.get_material_property_input_node(mat, unreal.MaterialProperty.MP_OPACITY_MASK)
        if not isinstance(mask, unreal.MaterialExpressionCustom):
            raise RuntimeError(f"Missing fade mask: {name}")
        configure_aperture(mat, mask)
        expected = 6 if mat.get_name() in CANOPY_MATERIALS else 5 if mat.get_name() in ("M_AstralRelic", "M_SunPillar") else 4
        if len(materials.get_inputs_for_material_expression(mat, mask)) != expected:
            raise RuntimeError(f"Incomplete fade mask: {name}")
        materials.recompile_material(mat)
        save(mat)
if group == "solid":
    for data in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_paths(["/Game/Environment", "/Game/Environment/Tripo"]):
        mesh = data.get_asset()
        current = mesh.get_material(0) if isinstance(mesh, unreal.StaticMesh) else None
        if current and not current.get_name().endswith("_Solid") and solid(current, mesh.get_name()) != current:
            mesh.set_material(0, solid(current, mesh.get_name()))
            save(mesh)
if group == "distance":
    for path in assets.list_assets("/Game/Environment/Tripo"):
        mesh = unreal.load_asset(path)
        if isinstance(mesh, unreal.StaticMesh) and mesh.get_name().startswith("SM_Battle"):
            battle_distances(mesh)
            save(mesh)
        elif isinstance(mesh, unreal.StaticMesh) and (mesh.get_name().startswith("SM_Town") or mesh.get_name() == "SM_FieldWell"):
            shadow_steps(mesh)
            save(mesh)
if group == "weather":
    # 기존 메시, 인스턴스와 텍스처에는 손대지 않고 마스터만 갱신한다.
    field_props("M_FieldProp", ["SM_FieldWell"], shader_only=True)
    field_props("M_TownBuilding", ["SM_TownCottage"], fade=True, shader_only=True)
    field_props("M_BattleProp", ["SM_BattleWindmill"], fade=True, shader_only=True)
    field_props("M_AstralRelic", ASTRAL_PROPS, fade=True, shader_only=True)
    field_props("M_QuarryWall", QUARRY_PROPS, fade=True, shader_only=True)
    field_props("M_TideBeacon", ["SM_BattleTideBeacon"], fade=True, shader_only=True)
    field_props("M_TideReef", ["SM_BattleReef"], fade=True, shader_only=True)
    field_props("M_Cherry", ["SM_BattleCherry"], fade=True, shader_only=True)
    field_props("M_Willow", ["SM_BattleWillow"], fade=True, shader_only=True)
    field_props("M_Fir", ["SM_BattleFir"], fade=True, shader_only=True)
    field_props("M_RimeWall", FROST_PROPS, fade=True, shader_only=True)
    field_props("M_SunPillar", ["SM_BattleSunPillar"], fade=True, shader_only=True)
    field_props("M_Pharaoh", ["SM_BattleKing"], fade=True, shader_only=True)
if group == "pharaoh":
    field_props("M_Pharaoh", ["SM_BattleKing"], fade=True, rebind=True)
if group == "papyrus":
    field_props("M_SunPillar", ["SM_BattleSunPillar"], fade=True, rebind=True)
if group == "rime":
    field_props("M_RimeWall", FROST_PROPS, fade=True, rebind=True)
if group == "fir":
    field_props("M_Fir", ["SM_BattleFir"], fade=True, rebind=True)
if group == "willow":
    field_props("M_Willow", ["SM_BattleWillow"], fade=True, rebind=True)
if group == "cherry":
    field_props("M_Cherry", ["SM_BattleCherry"], fade=True, rebind=True)
if group == "reef":
    field_props("M_TideReef", ["SM_BattleReef"], fade=True, rebind=True)
if group == "beacon":
    field_props("M_TideBeacon", ["SM_BattleTideBeacon"], fade=True, rebind=True)
if group == "quarry":
    field_props("M_QuarryWall", QUARRY_PROPS, fade=True, rebind=True)
if group == "smelter":
    field_props("M_SmelterDrive", ["SM_BattleSmelterWheel"], fade=True, rebind=True)
if group == "crucible":
    field_props("M_Crucible", ["SM_BattleCrucible"], fade=True, rebind=True)
if group == "crystal":
    field_props("M_AstralRelic", ASTRAL_PROPS, fade=True, shader_only=True)
if group == "astral":
    field_props("M_AstralRelic", ASTRAL_PROPS, fade=True, rebind=True)
if group in ("", "1"):
    field_props("M_FieldProp", ("SM_FieldWell", "SM_FieldLog", "SM_FieldCrag"))
if group in ("", "town"):
    buildings = json.loads((ART / "models/field/tripo/buildings.json").read_text())
    field_props("M_TownBuilding", [b["mesh"] for b in buildings.values()], fade=True)
if group == "battle":
    fields = json.loads((ART / "models/field/battle/models.json").read_text())
    fields.update(json.loads((ART / "models/field/reserve/landmarks.json").read_text()))
    selected = os.environ.get("MMO_BATTLE_MODELS", "").split() or list(fields)
    if set(selected) - fields.keys():
        raise ValueError("Unknown battle model")
    by_master = {}
    for key in selected:
        name = "SM_Battle" + key
        master = "M_AstralRelic" if name in ASTRAL_PROPS else "M_Crucible" if key == "Crucible" else "M_BattleProp"
        if key == "SmelterWheel":
            master = "M_SmelterDrive"
        elif name in ("SM_BattleCherry", "SM_BattleWillow", "SM_BattleFir"):
            master = "M_" + key
        elif name == "SM_BattleReef":
            master = "M_TideReef"
        elif name == "SM_BattleTideBeacon":
            master = "M_TideBeacon"
        elif name == "SM_BattleKing":
            master = "M_Pharaoh"
        elif name == "SM_BattleSunPillar":
            master = "M_SunPillar"
        elif name in FROST_PROPS:
            master = "M_RimeWall"
        elif name in QUARRY_PROPS:
            master = "M_QuarryWall"
        by_master.setdefault(master, []).append(name)
    for master, keys in by_master.items():
        field_props(master, keys, fade=True, reuse=bool(os.environ.get("MMO_BATTLE_MODELS", "").split()))
if group == "effects":
    battle_details()
if group == "detail_mesh":
    root = "/Game/Environment/Battles"
    import_details(Path(os.environ["MMO_BATTLE_DETAILS"]), root, unreal.load_asset(root + "/M_FieldDetails"),
                   unreal.load_asset(root + "/M_FieldFire"))
if group == "details":
    battle_details(Path(os.environ["MMO_BATTLE_DETAILS"]))
if group in ("water", "foundry", "soil", "contacts"):
    ground_dir = Path(os.environ["MMO_BATTLE_GROUND"])
    if group == "contacts":
        # 자갈과 풀뿌리 밑의 그림자를 갱신할 때 수면, 용암과 노멀은 다시 가져오지 않는다.
        selection = (1, 3, 4, 5, 6, 9, 10)
        if os.environ.get("MMO_BATTLE_DETAIL"):
            zone = int(os.environ["MMO_BATTLE_DETAIL"])
            if zone not in selection:
                raise ValueError("Select a field with contact shadows")
            selection = (zone,)
    elif group == "soil":
        zone = int(os.environ["MMO_BATTLE_DETAIL"])
        if zone not in range(1,11) or zone in (4,6,9):
            raise ValueError("Select a dry zone without a flow map")
        selection = (zone,)
    else:
        selection = (4,6) if group == "water" else (9,)
    channels = ("BaseColor", "ORM") if group == "contacts" else ("BaseColor", "Normal", "ORM")
    for i in selection:
        for channel in channels:
            texture(ground_dir / f"{i:02}" / (channel + ".png"), f"/Game/Environment/Battles/Battle{i:02}", channel, ground=True)
if group in ("water", "waves"):
    texture(Path(os.environ["MMO_BATTLE_GROUND"]) / "T_SurfaceWaves.png", "/Game/Environment/Battles", "ORM", ground=True)
if group == "foundry":
    texture(ground_dir / "T_FurnaceFlow.png", "/Game/Environment/Battles", "ORM", ground=True)
if group == "mirror":
    texture(Path(os.environ["MMO_BATTLE_GROUND"]) / "T_MarshMirror.png", "/Game/Environment/Battles", "ORM", ground=True)
if group in ("water", "shader", "waves", "foundry", "beacon", "mirror"):
    battle_ground(shader_only=True)
if group in ("ground", "surface"):
    battle_ground(Path(os.environ["MMO_BATTLE_GROUND"]) if group == "ground" else None)
if group in ("ground", "water", "steps"):
    water_step()
if group in ("ground", "powder"):
    powder_step()
