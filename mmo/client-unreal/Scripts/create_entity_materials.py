# 개체(캐릭터와 몬스터·NPC·소환수의 메시, 그 자리 표시, 손의 무기, 펫)를 그리는 머티리얼을 만든다. 모두 디더 마스크라, 개체마다
# 커스텀 프리미티브 데이터의 한 칸(사라진 정도: 0 다 보임 ~ 1 안 보임)으로 0.3초 동안 서서히 나타나고 사라진다(59). 칸이 비면 0이라 다 보인다.
# 에셋이 있으면 지우지 않고 노드를 다시 만들어(머티리얼 인스턴스와 표현 표의 참조가 그대로) 다시 돌려도 된다.
# 캐릭터를 가져오는 import_characters.py보다 먼저 돌린다(M_Character를 부모로 인스턴스를 만듦).
#
#   "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/mmo/client-unreal/PortfolioMmo.uproject" \
#     -run=pythonscript -script="$PWD/mmo/client-unreal/Scripts/create_entity_materials.py" -unattended -nosplash -nullrhi
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mmo_surface import connect_blink, connect_embers, connect_jelly, connect_markings, connect_spirit, engrave

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

CHARACTER = "/Game/Characters/M_Character"
CHARACTER_PBR = "/Game/Characters/M_CharacterPBR"
# 텍스처 없이 머티리얼 색만 쓰는 팩(91)의 기본 머티리얼. FBX를 가져올 때 원본의 머티리얼마다 인스턴스를 만들어 Color에 원본의 색을 넣는다.
ENTITY_COLOR = "/Game/Characters/M_EntityColor"
ENTITY_PLACEHOLDER = "/Game/Materials/M_EntityPlaceholder"
# 이전 버전의 배경과 채집물용이다. 현재 배경은 import_props.py에서 만든다. 색은 M_EntityColor처럼
# 원본의 색이고, 개체는 자리 표시와 같은 컴포넌트에 그려 사라진 정도는 3번 칸이다(맵의 것도 같은 칸).
ENTITY_PROP = "/Game/Materials/M_EntityProp"
# 사라진 정도를 읽는 커스텀 프리미티브 데이터의 칸. 자리 표시는 0–2가 색이라 3이다(UMmoEntitySubsystem과 같은 수).
CHARACTER_FADE_INDEX = 0
PLACEHOLDER_FADE_INDEX = 3


def fresh(path):
    """머티리얼이 있으면 노드를 비우고, 없으면 만든다."""
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        materials.delete_all_material_expressions(material)
        return material
    folder, name = path.rsplit("/", 1)
    return tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())


def constant(material, value, x, y):
    node = materials.create_material_expression(material, unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", value)
    return node


# 4×4 순서 디더: 픽셀마다 문턱을 달리해 보이는 비율만큼만 남긴다(마스크의 기준은 0).
DITHER_CODE = """
const float Order[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
int2 Cell = int2(fmod(floor(Parameters.SvPosition.xy), 4.0));
return Shown - (Order[Cell.y * 4 + Cell.x] + 0.5) / 16.0;
"""


def fade(material, index):
    """마스크: 1 - (칸 index의 사라진 정도)를 디더로 거른다. 그림자도 같은 마스크를 따른다."""
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property("opacity_mask_clip_value", 0.0)
    gone = materials.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -700, 400)
    gone.set_editor_property("parameter_name", "Fade")
    gone.set_editor_property("use_custom_primitive_data", True)
    gone.set_editor_property("primitive_data_index", index)
    gone.set_editor_property("default_value", 0.0)
    shown = materials.create_material_expression(material, unreal.MaterialExpressionOneMinus, -500, 400)
    materials.connect_material_expressions(gone, "", shown, "")
    dither = materials.create_material_expression(material, unreal.MaterialExpressionCustom, -300, 400)
    dither.set_editor_property("code", DITHER_CODE)
    dither.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    shown_input = unreal.CustomInput()
    shown_input.set_editor_property("input_name", "Shown")
    dither.set_editor_property("inputs", [shown_input])
    materials.connect_material_expressions(shown, "", dither, "Shown")
    materials.connect_material_property(dither, "", unreal.MaterialProperty.MP_OPACITY_MASK)


def save(material):
    materials.recompile_material(material)
    if not assets.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {material.get_path_name()}")


# 텍스처 하나를 받는 캐릭터 머티리얼. 직업과 몬스터마다 인스턴스가 텍스처와 색조를 바꾼다(import_characters.py, import_creatures.py).
character = fresh(CHARACTER)
# 스켈레탈 메시 사용 표시가 없으면 게임에서는(에디터만 자동으로 켬) 엔진의 기본 머티리얼로 그린다.
character.set_editor_property("used_with_skeletal_mesh", True)
texture = materials.create_material_expression(character, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
texture.set_editor_property("parameter_name", "BaseColor")
# 텍스처 파라미터는 기본 텍스처가 있어야 컴파일된다.
texture.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/DefaultTexture.DefaultTexture"))
# 색조: 텍스처에 곱한다(기본 흰색이라 그대로). 같은 모델을 다른 몬스터로 쓸 때 색을 바꾼다(돼지 → 멧돼지, 예티 → 돌거인. 91).
tint = materials.create_material_expression(character, unreal.MaterialExpressionVectorParameter, -600, 250)
tint.set_editor_property("parameter_name", "Tint")
tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
tinted = materials.create_material_expression(character, unreal.MaterialExpressionMultiply, -300, 0)
materials.connect_material_expressions(texture, "RGB", tinted, "A")
materials.connect_material_expressions(tint, "", tinted, "B")
materials.connect_material_property(tinted, "", unreal.MaterialProperty.MP_BASE_COLOR)
materials.connect_material_property(constant(character, 0.8, -300, 250), "", unreal.MaterialProperty.MP_ROUGHNESS)
fade(character, CHARACTER_FADE_INDEX)
save(character)

# PBR 텍스처 셋(색, 노멀, ORM: R 가림, G 거칠기, B 금속)을 받는 캐릭터 머티리얼. 세 직업이 쓴다(import_characters.py).
# 기본 텍스처는 샘플러 종류에 맞는 엔진의 것(노멀 맵, 선형)이라야 컴파일된다.
character_pbr = fresh(CHARACTER_PBR)
character_pbr.set_editor_property("used_with_skeletal_mesh", True)
pbr_color = materials.create_material_expression(character_pbr, unreal.MaterialExpressionTextureSampleParameter2D, -700, -200)
pbr_color.set_editor_property("parameter_name", "BaseColor")
pbr_color.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/DefaultTexture.DefaultTexture"))
pbr_tint = materials.create_material_expression(character_pbr, unreal.MaterialExpressionVectorParameter, -700, 50)
pbr_tint.set_editor_property("parameter_name", "Tint")
pbr_tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
pbr_tinted = materials.create_material_expression(character_pbr, unreal.MaterialExpressionMultiply, -400, -200)
materials.connect_material_expressions(pbr_color, "RGB", pbr_tinted, "A")
materials.connect_material_expressions(pbr_tint, "", pbr_tinted, "B")
pbr_normal = materials.create_material_expression(character_pbr, unreal.MaterialExpressionTextureSampleParameter2D, -700, 250)
pbr_normal.set_editor_property("parameter_name", "Normal")
pbr_normal.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
pbr_normal.set_editor_property("texture", unreal.load_asset("/Engine/EngineMaterials/DefaultNormal.DefaultNormal"))
materials.connect_material_property(pbr_normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
pbr_orm = materials.create_material_expression(character_pbr, unreal.MaterialExpressionTextureSampleParameter2D, -700, 550)
pbr_orm.set_editor_property("parameter_name", "ORM")
pbr_orm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
pbr_orm.set_editor_property("texture", unreal.load_asset("/Engine/EngineMaterials/T_Default_Material_Grid_M.T_Default_Material_Grid_M"))
painted = connect_markings(character_pbr, pbr_tinted, pbr_orm, pbr_color)
painted = connect_blink(character_pbr, painted, pbr_color, pbr_orm)
# 밝은 안료를 눌러 햇빛에서 형태의 음영이 남게 하고, 천·가죽·피부의 형광빛을 덜고, 틈과 주름의 때를 짙게 한다.
raw = painted
patina = materials.create_material_expression(character_pbr, unreal.MaterialExpressionCustom, 40, -200)
patina.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
patina_pins = []
for key in ("Paint", "Cavity", "Metal", "WorldN", "Gleam"):
    pin = unreal.CustomInput()
    pin.set_editor_property("input_name", key)
    patina_pins.append(pin)
patina.set_editor_property("inputs", patina_pins)
patina.set_editor_property("code", """
float Y = dot(Paint, float3(.2126,.7152,.0722));
float peak = max(Paint.r,max(Paint.g,Paint.b)), chroma = (peak-min(Paint.r,min(Paint.g,Paint.b)))/max(peak,.001);
// 초록·청록이 가장 센 살갗만 더 누른다. 붉은 천과 가죽은 그대로다.
float acid = (1.-Metal)*smoothstep(.25,.75,chroma)*smoothstep(.0,.14,Paint.g-Paint.r);
float3 C = lerp(Paint, Y.xxx, .10*acid)*(1.-.42*acid);
// 살갗, 깃, 자수처럼 밝은 천은 땅의 돌보다 밝아지지 않게 누르고, 누른 만큼 색을 짙게 한다.
float bright = smoothstep(.07,.46,Y)*(1.-.45*Metal);
C = max(lerp(Y.xxx, C, 1.+.30*bright*(1.-Metal)), 0.) * lerp(1.04, .40, bright);
// 색이 없는 밝은 겉(돌, 뼈, 흰 털)은 햇빛에서 하얗게 날아간다. 더 누르고 틈을 깊게 판다.
float pale = (1.-Metal)*smoothstep(.22,.62,Y)*(1.-smoothstep(.12,.34,chroma));
C *= lerp(1., .62, pale)*lerp(1., .35+.65*smoothstep(.45,1.,Cavity), pale);
// 갑옷은 비추는 것이 색이다. 하늘을 비추는 면은 밝고 땅을 비추는 면은 어두워야 석고가 아니라 쇠로 보인다.
float3 R = reflect(ResolvedView.ViewForward, WorldN);
#if FEATURE_LEVEL > FEATURE_LEVEL_ES3_1
C *= lerp(1., lerp(lerp(.18,.70,Gleam),1.10,smoothstep(-.24,.70,R.z)), Metal);
#else
// 휴대폰은 화면 가림이 약해 아래를 보는 면과 겨드랑이까지 하늘빛이 고르게 든다.
C *= lerp(1., lerp(lerp(.19,.70,Gleam),1.08,smoothstep(-.30,.74,R.z)), Metal) * lerp(lerp(.50,1.,Gleam),1.,smoothstep(-.62,.30,WorldN.z));
#endif
return C * lerp(float3(.42,.36,.33), float3(1.,1.,1.), smoothstep(.15,.92,Cavity));
""")
up = materials.create_material_expression(character_pbr, unreal.MaterialExpressionPixelNormalWS, -700, 1040)
# 손에 쥔 칼은 날이 아래를 보아 늘 땅을 비춘다. 그대로 두면 게임 시점에서 검은 막대로 보이므로 무기 재질만 1로 켠다.
gleam = materials.create_material_expression(character_pbr, unreal.MaterialExpressionScalarParameter, -720, 1460)
gleam.set_editor_property("parameter_name", "Gleam")
gleam.set_editor_property("default_value", 0.)
for source, channel, key in ((painted, "", "Paint"), (pbr_orm, "R", "Cavity"), (pbr_orm, "B", "Metal"), (up, "", "WorldN"), (gleam, "", "Gleam")):
    if not materials.connect_material_expressions(source, channel, patina, key):
        raise RuntimeError(f"Missing patina input: {key}")
painted = patina
materials.connect_material_property(painted, "", unreal.MaterialProperty.MP_BASE_COLOR)
materials.connect_material_property(pbr_orm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
materials.connect_material_property(pbr_orm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
materials.connect_material_property(pbr_orm, "B", unreal.MaterialProperty.MP_METALLIC)
# 금속의 날과 천·가죽의 윤곽을 분리한다. 아래를 향한 면과 접촉부의 광량은 줄인다.
fresnel = materials.create_material_expression(character_pbr, unreal.MaterialExpressionFresnel, -700, 820)
fresnel.set_editor_property("exponent", 3.0)
fresnel.set_editor_property("base_reflect_fraction", 0.0)
edge = materials.create_material_expression(character_pbr, unreal.MaterialExpressionCustom, -320, 830)
# 캐릭터의 0번은 출현·퇴장, 1번은 광역기를 쓸 때 청록빛 수정에 모이는 빛이다.
charge = materials.create_material_expression(character_pbr, unreal.MaterialExpressionScalarParameter, -720, 1220)
charge.set_editor_property("parameter_name", "CrystalCharge")
charge.set_editor_property("use_custom_primitive_data", True)
charge.set_editor_property("primitive_data_index", 1)
charge.set_editor_property("default_value", 0.)
# 내 캐릭터의 보조 광원은 데스크톱의 높은 품질에만 있다. 모바일과 낮은 품질에서는 5번에 1을 넣어 같은 빛을 재질로 채운다.
# 1을 넘는 만큼은 캐릭터 창을 열어 앞에서 가까이 볼 때 얼굴과 가슴을 비추는 빛이다.
hero = materials.create_material_expression(character_pbr, unreal.MaterialExpressionScalarParameter, -720, 1340)
hero.set_editor_property("parameter_name", "HeroLight")
hero.set_editor_property("use_custom_primitive_data", True)
hero.set_editor_property("primitive_data_index", 5)
hero.set_editor_property("default_value", 0.)
edge.set_editor_property("code", """
float sky = smoothstep(-.48,.66,WorldN.z);
float3 pigment = sqrt(saturate(Paint));
// 검은 쇠는 빛을 덜 되비춘다. 은과 같은 세기로 두르면 모서리만 하얗게 떠 철사 뼈대처럼 보인다.
float shine = lerp(.14,1.,smoothstep(.05,.30,max(Raw.r,max(Raw.g,Raw.b))));
float3 steel = lerp(float3(.56,.76,1.),pigment,.24) * (1.2 - Roughness) * 1.25 * shine;
// 천의 빛은 안료의 색을 지킨다. 제곱근을 채널마다 씌우면 진홍 망토가 분홍으로 뜬다.
float3 dye = Paint/sqrt(max(Paint.r,max(Paint.g,Paint.b))+.03);
// 윤곽의 빛은 어두운 천과 가죽을 땅에서 떼어 놓는 데만 쓴다. 흰 머리와 금자수에 같은 세기로 더하면 스스로 빛나 음영이 지워진다.
dye *= lerp(1., .16, smoothstep(.018,.15,dot(Paint,float3(.2126,.7152,.0722))));
float3 fiber = (.05 + .30*dye) * lerp(.64,1.,Roughness);
float3 fill = lerp(fiber,steel,Metal) * (.34 + .66*sky);
float aqua = smoothstep(.013,.125,min(Paint.g,Paint.b)-Paint.r*1.56);
float3 facets = float3(.14,1.38,2.42) * (1.38*Paint.g+.39*Grazing+.18*sky);
// 화면의 오른쪽 위 뒤에서 오는 찬 빛. 햇빛의 반대쪽 윤곽을 어두운 땅에서 떼어 놓는다.
float kick = smoothstep(.30,.95,dot(WorldN,normalize(ResolvedView.ViewRight*.72+ResolvedView.ViewUp*.62+ResolvedView.ViewForward*.42)));
fill += lerp(float3(.05,.07,.10)+.46*dye,float3(.55,.72,1.)*(1.25-Roughness)*shine,Metal)*kick*1.6;
float side = smoothstep(-.05,.95,dot(WorldN,normalize(ResolvedView.ViewRight*.86-ResolvedView.ViewForward*.16+float3(0.,0.,.42))));
float3 lamp = min(Hero,1.)*side*lerp(.012+.74*dye,side*(.03+.55*pigment*pigment+.30*pigment)*(1.25-Roughness)*.80,Metal)*float3(.80,.90,1.04);
float3 edge = Gleam*Metal*pigment*Raw*(.34+.75*side+.80*kick)*(1.25-Roughness);
// 모래, 눈, 물, 흰 돌처럼 땅이 밝은 맵에서는 자동 노출이 내려가 캐릭터까지 검게 묻힌다. 노출이 내려간 만큼만 햇빛 쪽에서 되돌린다.
float lift = clamp(1.05/max(ResolvedView.PreExposure,.05)-1.,0.,2.);
float3 sun = normalize(float3(0.,0.,.80)-ResolvedView.ViewRight*.62-ResolvedView.ViewForward*.34);
float lit = .22+.78*saturate(dot(WorldN,sun)*.85+.15);
float shot = pow(saturate(dot(reflect(ResolvedView.ViewForward,WorldN),sun)),lerp(12.,3.,Roughness));
float3 regain = lift*Paint*lerp(lit,.35*lit+1.6*shot,Metal)*2.4;
// 쇠는 햇빛 쪽으로 도는 면 몇 곳이 하얗게 번쩍여야 쇠로 읽힌다. 칼(Gleam)은 제 빛이 따로 있어 반만 더한다.
float3 glint = Metal*shine*(1.-.5*Gleam)*pow(saturate(dot(reflect(ResolvedView.ViewForward,WorldN),sun)),lerp(30.,7.,Roughness))*float3(3.6,3.3,2.9);
float3 front = normalize(float3(0.,0.,.62)-ResolvedView.ViewRight*.50-ResolvedView.ViewForward*.62);
float faced = saturate(dot(WorldN,front)*.8+.2);
float gloss = pow(saturate(dot(reflect(ResolvedView.ViewForward,WorldN),front)),lerp(14.,3.,Roughness));
float3 portrait = saturate(Hero-1.)*(1.+lift)*Paint*lerp(faced*faced,.3*faced+1.5*gloss,Metal)*float3(1.,.95,.87)*1.7;
return (fill * Grazing + Charge * aqua * facets + lamp + edge + glint + regain + portrait) * Cavity;
""")
edge.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
links = [("Grazing", fresnel, ""), ("Metal", pbr_orm, "B"), ("Roughness", pbr_orm, "G"), ("Cavity", pbr_orm, "R"),
         ("Paint", painted, ""), ("Raw", raw, ""), ("WorldN", up, ""), ("Charge", charge, ""), ("Hero", hero, ""), ("Gleam", gleam, "")]
pins = []
for key, _, _ in links:
    pin = unreal.CustomInput()
    pin.set_editor_property("input_name", key)
    pins.append(pin)
edge.set_editor_property("inputs", pins)
for key, src, port in links:
    if not materials.connect_material_expressions(src, port, edge, key):
        raise RuntimeError(f"Missing edge lighting input: {key}")
connect_embers(character_pbr, connect_spirit(character_pbr, connect_jelly(character_pbr, edge, painted, up, fresnel, pbr_orm), painted, fresnel), pbr_orm)
fade(character_pbr, CHARACTER_FADE_INDEX)
save(character_pbr)

# 머티리얼 색만 쓰는 팩의 머티리얼: 색은 인스턴스의 Color(가져오기가 원본의 색을 넣음)이고, 나타나고 사라지는 것은 캐릭터와 같은 칸이다.
entity_color = fresh(ENTITY_COLOR)
entity_color.set_editor_property("used_with_skeletal_mesh", True)
body_color = materials.create_material_expression(entity_color, unreal.MaterialExpressionVectorParameter, -300, 0)
body_color.set_editor_property("parameter_name", "Color")
body_color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
materials.connect_material_property(body_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
materials.connect_material_property(constant(entity_color, 0.8, -300, 250), "", unreal.MaterialProperty.MP_ROUGHNESS)
fade(entity_color, CHARACTER_FADE_INDEX)
save(entity_color)

# 천체 문양 장비는 UV의 가로 8칸으로 재질을 구분한다. 텍스처를 늘리지 않고 한 칸에서 금속과 수정의 반사를 나눈다.
equipment = fresh("/Game/Characters/M_Celestial")
equipment.set_editor_property("used_with_skeletal_mesh", True)
uv = materials.create_material_expression(equipment, unreal.MaterialExpressionTextureCoordinate, -800, 0)


def palette_output(target, uv, columns, prop, code, y, scalar=False):
    node = materials.create_material_expression(target, unreal.MaterialExpressionCustom, -400, y)
    param = unreal.CustomInput()
    param.set_editor_property("input_name", "Coord")
    node.set_editor_property("inputs", [param])
    node.set_editor_property("code", f"float Band = floor(Coord.x * {columns}.0);\n" + code)
    node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1 if scalar else unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    materials.connect_material_expressions(uv, "", node, "Coord")
    materials.connect_material_property(node, "", prop)


# 기본 자세로 옮긴 좌표는 검, 활과 지팡이를 움직일 때도 표면에 고정된다.
local = materials.create_material_expression(equipment, unreal.MaterialExpressionPreSkinnedPosition, -1340, -300)
position = materials.create_material_expression(equipment, unreal.MaterialExpressionVertexInterpolator, -1010, -300)
if not materials.connect_material_expressions(local, "", position, ""):
    raise RuntimeError("Missing equipment coordinates")
style = materials.create_material_expression(equipment, unreal.MaterialExpressionScalarParameter, -830, 225)
style.set_editor_property("parameter_name", "Engraving")
tooling = materials.create_material_expression(equipment, unreal.MaterialExpressionCustom, -436, -250)
# 노멀을 출력하는 같은 노드에서 프레넬을 구하므로 픽셀 노멀을 다시 읽지 않는다.
sight = materials.create_material_expression(equipment, unreal.MaterialExpressionCameraVectorWS, -830, 490)
position_ws = materials.create_material_expression(equipment, unreal.MaterialExpressionWorldPosition, -830, 710)
slots = [("Rest", position), ("Coord", uv), ("Style", style), ("Sight", sight), ("World", position_ws)]
pins = []
for key, source in slots:
    pin = unreal.CustomInput()
    pin.set_editor_property("input_name", key)
    pins.append(pin)
tooling.set_editor_property("inputs", pins)
types = unreal.CustomMaterialOutputType
prop = unreal.MaterialProperty
outputs = [("MicroRoughness", prop.MP_ROUGHNESS), ("MetalAmount", prop.MP_METALLIC),
           ("Occluded", prop.MP_AMBIENT_OCCLUSION), ("Radiance", prop.MP_EMISSIVE_COLOR), ("Relief", prop.MP_NORMAL)]
channels = []
for label, dest in outputs:
    channel = unreal.CustomOutput()
    channel.set_editor_property("output_name", label)
    channel.set_editor_property("output_type", types.CMOT_FLOAT3 if dest in (prop.MP_EMISSIVE_COLOR, prop.MP_NORMAL) else types.CMOT_FLOAT1)
    channels.append(channel)
tooling.set_editor_property("additional_outputs", channels)
tooling.set_editor_property("output_type", types.CMOT_FLOAT3)
tooling.set_editor_property("code", Path(__file__).with_name("Celestial.ush").read_text(encoding="utf-8"))
for key, source in slots:
    if not materials.connect_material_expressions(source, "", tooling, key):
        raise RuntimeError(f"Missing equipment material input: {key}")
for label, dest in [("", prop.MP_BASE_COLOR), *outputs]:
    if not materials.connect_material_property(tooling, label, dest):
        raise RuntimeError(f"Missing equipment material output: {dest}")
fade(equipment, CHARACTER_FADE_INDEX)
save(equipment)

# 기사의 검은 그림에서 만든 PBR 셋을 쓴다(import_characters.py).
for hero in ("Archer", "Mage"):
    path = f"/Game/Characters/{hero}/MI_{hero}_Weapon"
    if assets.does_asset_exist(path):
        instance = unreal.load_asset(path)
        engrave(instance, hero)
        if not assets.save_loaded_asset(instance, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {path}")
path = "/Game/Characters/Knight/MI_Knight_Weapon"
if assets.does_asset_exist(path):
    instance = unreal.load_asset(path)
    materials.set_material_instance_scalar_parameter_value(instance, "Gleam", 1.)
    materials.update_material_instance(instance)
    if not assets.save_loaded_asset(instance, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {path}")

# 주민의 옷감, 가죽, 금속, 보석. 열 번호는 art/models/townsfolk/build.py에서 지정한다.
folk = fresh("/Game/Characters/M_Townsfolk")
folk.set_editor_property("used_with_skeletal_mesh", True)
fabric_uv = materials.create_material_expression(folk, unreal.MaterialExpressionTextureCoordinate, -800, 0)
palette_output(folk, fabric_uv, 16, unreal.MaterialProperty.MP_BASE_COLOR, """
float3 C = float3(.018,.023,.04);
if (Band == 1) C = float3(.079,.031,.019);
if (Band == 2) C = float3(.26,.088,.03);
if (Band == 3) C = float3(.66,.346,.196);
if (Band == 4) C = float3(.228,.104,.048);
if (Band == 5) C = float3(.88,.766,.548);
if (Band == 6) C = float3(.361,.013,.046);
if (Band == 7) C = float3(.014,.198,.192);
if (Band == 8) C = float3(.025,.063,.179);
if (Band == 9) C = float3(.151,.033,.295);
if (Band == 10) C = float3(.432,.074,.019);
if (Band == 11) C = float3(.106,.142,.211);
if (Band == 12) C = float3(.416,.539,.645);
if (Band == 13) C = float3(.651,.286,.066);
if (Band == 14) C = float3(.98,.618,.205);
if (Band == 15) C = float3(.014,.654,.81);
return C * (1.15 - .47 * Coord.y);
""", -400)
palette_output(folk, fabric_uv, 16, unreal.MaterialProperty.MP_METALLIC, "return Band >= 11 && Band <= 14 ? .84 : .02;", -200, True)
palette_output(folk, fabric_uv, 16, unreal.MaterialProperty.MP_ROUGHNESS, "return Band >= 11 ? .21 + .17 * Coord.y : Band <= 2 ? .49 : .76;", 0, True)
fade(folk, CHARACTER_FADE_INDEX)
save(folk)

entity_prop = fresh(ENTITY_PROP)
prop_color = materials.create_material_expression(entity_prop, unreal.MaterialExpressionVectorParameter, -960, 0)
prop_color.set_editor_property("parameter_name", "Color")
prop_color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
# 집의 각 표면은 좌표를 월드에 투영해 돌줄눈, 기와, 나뭇결을 그린다. 일반 소품은 원래 색을 유지한다.
surface_id = materials.create_material_expression(entity_prop, unreal.MaterialExpressionScalarParameter, -960, -200)
surface_id.set_editor_property("parameter_name", "Surface")
position = materials.create_material_expression(entity_prop, unreal.MaterialExpressionWorldPosition, -960, -380)
masonry = materials.create_material_expression(entity_prop, unreal.MaterialExpressionCustom, -390, -140)
masonry.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
masonry.set_editor_property("code", """
if (Kind < .5) return Pigment.rgb;
float3 P = Pos * .01;
float H = P.x + P.y;
float3 Painted = Pigment.rgb;
float2 Cell = float2(H / .46, P.z / .205);
Cell.x += floor(Cell.y)*.5;
float Hash = frac(52.982 * frac(dot(floor(Cell),float2(.06711,.00584))));
float2 TileUV = frac(Cell);
float Edge = min(min(TileUV.x,1.-TileUV.x)*1.8, min(TileUV.y,1.-TileUV.y));
float Rake = sin(61.*H + 1.57*sin(11.*P.z) + sin(H*127.));
float Relief = .92+.08*Rake;
if (Kind == 1) {
    float Row = smoothstep(.008,.095,Edge);
    Relief = (.7 + .43*Hash) * (.43 + .57*Row);
    Painted = lerp(Painted, float3(.21,.19,.162), .25);
}
if (Kind == 2) {
    float Seam = smoothstep(.005,.046,min(TileUV.x,1.-TileUV.x));
    float Lap = frac(Cell.y + .29*pow(abs(TileUV.x-.5)*2.,2.));
    Relief = (.7+.49*Hash) * (.53+.47*Seam)*(.5+.45*smoothstep(.016,.14,Lap)+.22*Lap);
    Painted = lerp(Painted, float3(.12,.185,.248), .23);
}
if (Kind == 3) {
    Painted = lerp(Painted, float3(.172,.064,.025), .38);
    Relief = .82+.065*Rake+.068*sin(H*151.+P.z*7.+2.*Rake);
}
if (Kind == 4) {
    float2 Lattice = abs(frac(float2(H+P.z,H-P.z)*5.)-.5);
    return lerp(float3(.048,.036,.023),float3(1.,.48,.12),smoothstep(.02,.105,min(Lattice.x,Lattice.y)));
}
if (Kind == 5) Painted = float3(.68,.545,.352);
return Painted * Relief * (.55+.45*smoothstep(0.,1.15,P.z));
""")
pins = []
for key, src in [("Pigment", prop_color), ("Kind", surface_id), ("Pos", position)]:
    pin = unreal.CustomInput()
    pin.set_editor_property("input_name", key)
    pins.append((key, src, pin))
masonry.set_editor_property("inputs", [pin for _, _, pin in pins])
for key, src, _ in pins:
    materials.connect_material_expressions(src, "", masonry, key)
materials.connect_material_property(masonry, "", unreal.MaterialProperty.MP_BASE_COLOR)
window = materials.create_material_expression(entity_prop, unreal.MaterialExpressionCustom, -350, -440)
window.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
window.set_editor_property("inputs", [pins[0][2], pins[1][2]])
window.set_editor_property("code", "return Pigment * (Kind == 4 ? 1.45 : 0.0);")
materials.connect_material_expressions(masonry, "", window, "Pigment")
materials.connect_material_expressions(surface_id, "", window, "Kind")
materials.connect_material_property(window, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
materials.connect_material_property(constant(entity_prop, 0.85, -300, 250), "", unreal.MaterialProperty.MP_ROUGHNESS)
fade(entity_prop, PLACEHOLDER_FADE_INDEX)
save(entity_prop)

# 개체의 자리 표시와 손의 무기·펫: 색은 커스텀 프리미티브 데이터 0–2(맵의 M_Placeholder와 같음), 사라진 정도는 3.
# 맵의 자리 표시는 불투명한 M_Placeholder로 두어(마스크는 그리기가 더 비쌈) 나누었다.
placeholder = fresh(ENTITY_PLACEHOLDER)
color = materials.create_material_expression(placeholder, unreal.MaterialExpressionVectorParameter, -300, 0)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("use_custom_primitive_data", True)
color.set_editor_property("primitive_data_index", 0)
color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.0, 1.0, 1.0))
materials.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
materials.connect_material_property(constant(placeholder, 0.85, -300, 250), "", unreal.MaterialProperty.MP_ROUGHNESS)
fade(placeholder, PLACEHOLDER_FADE_INDEX)
save(placeholder)
unreal.log(f"[materials] {CHARACTER}, {CHARACTER_PBR}, {ENTITY_COLOR}, {ENTITY_PLACEHOLDER} and {ENTITY_PROP} are masked with the fade in custom primitive data {CHARACTER_FADE_INDEX} and {PLACEHOLDER_FADE_INDEX}")
