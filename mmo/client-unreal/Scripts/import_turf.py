# 초원의 풀밭 조각과 잔돌(art/models/field/turf)을 가져오고 잔디 셰이더 M_Turf를 만든다. create_content.py 뒤, MmoBuildMap 앞에 실행한다.
# MMO_TURF_SHADER=1이면 메시는 두고 셰이더만 다시 만든다.
import os
import sys
from pathlib import Path

import unreal

ROOT = "/Game/Environment/Turf"
HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[1] / "art/models/field/turf"
sys.path.insert(0, str(HERE.parents[1] / "art/models/field/battle"))
from layout import zones
LAWN = (HERE / "Lawn.ush").read_text(encoding="utf-8")
assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
kinds = unreal.CustomMaterialOutputType
outputs = unreal.MaterialProperty


def save(asset):
    if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def material():
    path = ROOT + "/M_Turf"
    if assets.does_asset_exist(path):
        mat = unreal.load_asset(path)
        library.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset("M_Turf", ROOT, unreal.Material, unreal.MaterialFactoryNew())
    for name, value in (("two_sided", True), ("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE),
                        ("used_with_instanced_static_meshes", True), ("tangent_space_normal", False)):
        mat.set_editor_property(name, value)

    def node(cls, y, **values):
        expression = library.create_material_expression(mat, cls, -900, y)
        for name, value in values.items():
            expression.set_editor_property(name, value)
        return expression

    def code(shader, target, kind, y, **sources):
        expression = library.create_material_expression(mat, unreal.MaterialExpressionCustom, -350, y)
        expression.set_editor_property("code", shader)
        expression.set_editor_property("output_type", kind)
        pins = []
        for name in sources:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        expression.set_editor_property("inputs", pins)
        for name, source in sources.items():
            origin, channel = source if isinstance(source, tuple) else (source, "")
            if not library.connect_material_expressions(origin, channel, expression, name):
                raise RuntimeError(f"Cannot connect {name}")
        if target is not None and not library.connect_material_property(expression, "", target):
            raise RuntimeError(f"Cannot connect {target}")
        return expression

    vertex = node(unreal.MaterialExpressionVertexColor, -300)
    uv = node(unreal.MaterialExpressionTextureCoordinate, -100)
    position = node(unreal.MaterialExpressionWorldPosition, 50, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    chance = node(unreal.MaterialExpressionPerInstanceRandom, 200)
    noise = node(unreal.MaterialExpressionTextureObject, 350, texture=unreal.load_asset("/Game/Environment/Ground/noise"),
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    # 구역의 번호와 경계까지의 거리, 길과 맨흙의 자리는 땅과 같은 두 텍스처에서 읽는다.
    maps = {name: node(unreal.MaterialExpressionTextureObject, 480 + i * 130, texture=unreal.load_asset(path), sampler_type=kind)
            for i, (name, path, kind) in enumerate((
                ("Areas", "/Game/Environment/T_GroundOcclusion", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
                ("Roads", "/Game/Environment/T_GroundMask", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),
                ("Hill", "/Game/Environment/Battles/Battle01/BaseColor", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)))}
    field = unreal.load_asset("/Game/Environment/MI_Ground")
    low, span = (library.get_material_instance_scalar_parameter_value(field, k) for k in ("FieldMin", "FieldSize"))
    if span <= 0. or not all(e.get_editor_property("texture") for e in maps.values()):
        raise RuntimeError("Invalid field masks")
    hill_x, hill_z = zones[1]
    clock = node(unreal.MaterialExpressionTime, 900)
    touch = unreal.load_asset("/Game/Environment/Battles/MPC_FieldTouch")
    brush = {pin: node(unreal.MaterialExpressionCollectionParameter, 1000 + i * 100, collection=touch, parameter_name=name)
             for i, (pin, name) in enumerate((("Player", "PlayerBrush"), ("Foe", "TargetBrush")))}
    # 색과 마스크는 몇 미터짜리라 정점에서 구해 보간한다. 풀잎은 픽셀에서 텍스처를 읽지 않는다.
    place = f"""
float2 At = WorldPos.yx*.01;
float2 Cell = (At - ({low})) / {span};
// 번호는 이웃 칸과 섞이면 다른 구역이 되므로 칸의 한가운데만 읽는다.
half3 Land = Texture2DSampleLevel(Areas, AreasSampler, (floor(Cell*2048.)+.5)/2048., 0.).rgb;
half Zone = Land.b > .02 ? round(Land.g*(255./22.)) : 0.;
float2 Local = At - float2({hill_x}, {hill_z});
float Inside = 30. - max(abs(Local.x), abs(Local.y));
"""
    keep = code(place + """
if (Zone > 1. && Land.b > .55) return 1.;
half4 Road = Texture2DSampleLevel(Roads, RoadsSampler, Cell, 0.);
half Keep = (1.-smoothstep(.20,.44,Road.r))*(1.-smoothstep(.05,.20,Road.g))*(1.-smoothstep(.05,.20,Road.b));
if (Zone == 1. && Inside > 2.) {
    // 바람결 구릉의 길과 마당은 그 구역의 지도에서 풀색이 아닌 곳이다.
    half3 Tint = Texture2DSampleLevel(Hill, HillSampler, Local*float2(1.,-1.)/60.+.5, 1.).rgb;
    Keep = smoothstep(-.004,.052,Tint.g-Tint.r);
}
// 눈과 재, 모래 구역의 둘레는 그 구역의 흙이 덮는다.
if (Zone > 2.) Keep *= 1.-smoothstep(.16,.38,Land.b);
return Keep;
""", None, kinds.CMOT_FLOAT1, 480, WorldPos=position, **maps)
    tint = code(place + """
half3 C = Pigment*Pigment;
if (UV.x > .95) {
    C *= lerp(.78,1.20,Chance);
    half Stone = dot(C, half3(.3,.59,.11));
    if (Zone == 3.) C = Stone*half3(1.42,.74,.42);
    if (Zone == 8.) C = Stone*half3(1.70,1.30,.84);
    if (Zone == 9.) C = Stone*half3(.40,.36,.38);
    return half4(C, 0.);
}
float2 LawnAt = WorldPos.xy*.01;
half3 LawnWide = Texture2DSampleLevel(TexNoise, TexNoiseSampler, LawnAt/97., 0.).rgb;
half Hue = frac(UV.x*7.31+Chance*3.7), LawnFleck = (Hue-.5)*.20;
half LawnHill = Zone == 1. ? smoothstep(.40,.72,Land.b) : 0., LawnFrost = Zone == 7. ? smoothstep(.0,.34,Land.b) : 0.;
""" + LAWN + """
// 고목림의 풀은 푸르고 어둡다.
if (Zone == 2.) Lawn *= lerp(1., half3(.52,.84,.86), smoothstep(.42,.62,Land.b));
// 정점 색은 잔디 색에 곱하는 값이다(1이면 .5로 저장). 잎마다 밝기와 누런 정도가 다르다.
C = C*4.*Lawn*lerp(half3(.74,.78,.90), half3(1.26,1.22,1.04), Hue);
return half4(C, Texture2DSampleLevel(TexNoise, TexNoiseSampler, LawnAt/33. - float2(.86,.51)*T*.075, 2.).r);
""", None, kinds.CMOT_FLOAT4, -300, Pigment=vertex, UV=uv, WorldPos=position, Chance=chance, TexNoise=noise, T=clock, Areas=maps["Areas"])
    shade = node(unreal.MaterialExpressionVertexInterpolator, -200)
    if not library.connect_material_expressions(tint, "", shade, "VS"):
        raise RuntimeError("Cannot interpolate the grass colour")
    # V는 가져오면서 뒤집혀 1이 뿌리다. 뿌리는 이웃 풀의 그늘에 묻히고 끝은 볕을 받아 밝고 누렇다. 바람이 누른 잎은 등을 보여 한 번 더 밝다.
    color = code("""
half Tip = 1.-UV.y;
half3 C = Shade.rgb * lerp(half3(.26,.31,.40), half3(1.50,1.70,1.30), Tip*Tip*.6+Tip*.4);
C *= 1.+.55*Tip*smoothstep(.42,.64,Shade.a);
return lerp(C, Shade.rgb, step(.95,UV.x));
""", outputs.MP_BASE_COLOR, kinds.CMOT_FLOAT3, -300, Shade=shade, UV=uv)
    code("return Skin*half3(1.05,1.,.45)*(1.-UV.y)*(1.-step(.95,UV.x))*.7;", outputs.MP_SUBSURFACE_COLOR, kinds.CMOT_FLOAT3, -120, Skin=color, UV=uv)
    # 풀은 거의 땅의 법선으로 빛을 받아 잎마다 번쩍이지 않고, 돌은 깎인 면이 그대로 드러난다.
    code("return normalize(lerp(lerp(float3(0,0,1), N, .30), N, step(.95, UV.x)));", outputs.MP_NORMAL, kinds.CMOT_FLOAT3, 60,
         N=node(unreal.MaterialExpressionVertexNormalWS, 1200), UV=uv)
    code("return lerp(.58, .70, step(.95, UV.x));", outputs.MP_ROUGHNESS, kinds.CMOT_FLOAT1, 200, UV=uv)
    code("return lerp(lerp(.42, 1., 1.-UV.y), 1., step(.95, UV.x));", outputs.MP_AMBIENT_OCCLUSION, kinds.CMOT_FLOAT1, 330, UV=uv)
    code("return .24;", outputs.MP_SPECULAR, kinds.CMOT_FLOAT1, 440)
    code("float Tip = 1.-UV.y, Kind = UV.x, Tall = Rise*100.;\n" + (HERE / "Grass.ush").read_text(encoding="utf-8"),
         outputs.MP_WORLD_POSITION_OFFSET, kinds.CMOT_FLOAT3, 700, WorldPos=position, UV=uv, Rise=(vertex, "A"), Keep=keep, TexNoise=noise, T=clock, **brush)
    library.recompile_material(mat)
    save(mat)
    return mat


def bring(path, mat):
    options = unreal.FbxImportUI()
    for name, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_animations", False), ("import_textures", False),
                        ("import_materials", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        options.set_editor_property(name, value)
    data = options.get_editor_property("static_mesh_import_data")
    for name, value in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False),
                        ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS),
                        ("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)):
        data.set_editor_property(name, value)
    task = unreal.AssetImportTask()
    for name, value in (("filename", str(path)), ("destination_path", ROOT), ("automated", True), ("replace_existing", True), ("options", options)):
        task.set_editor_property(name, value)
    tools.import_asset_tasks([task])
    mesh = unreal.load_asset(f"{ROOT}/{path.stem}")
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError(f"Could not import {path}")
    mesh.set_material(0, mat)
    save(mesh)
    unreal.log(f"[turf] {path.stem}: {mesh.get_num_triangles(0)} triangles, {mesh.get_bounding_box()}")


shared = material()
for source in () if os.environ.get("MMO_TURF_SHADER") else sorted(SOURCE.glob("*.fbx")):
    bring(source, shared)
