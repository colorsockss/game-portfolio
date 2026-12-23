# 초원의 풀밭 조각과 잔돌(art/models/field/turf)을 가져오고 공용 머티리얼 M_Turf를 만든다. create_content.py 뒤, MmoBuildMap 앞에 실행한다.
from pathlib import Path

import unreal

ROOT = "/Game/Environment/Turf"
SOURCE = Path(__file__).resolve().parents[2] / "art/models/field/turf"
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
    position = node(unreal.MaterialExpressionWorldPosition, 50)
    chance = node(unreal.MaterialExpressionPerInstanceRandom, 200)
    noise = node(unreal.MaterialExpressionTextureObject, 350, texture=unreal.load_asset("/Game/Environment/Ground/noise"),
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    # 전투 구역의 번호는 지면의 구역 마스크에서 읽는다(M_FracturedRock과 같은 좌표).
    areas = node(unreal.MaterialExpressionTextureObject, 480, texture=unreal.load_asset("/Game/Environment/T_GroundOcclusion"),
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    field = unreal.load_asset("/Game/Environment/MI_Ground")
    low, span = (library.get_material_instance_scalar_parameter_value(field, k) for k in ("FieldMin", "FieldSize"))
    if span <= 0.:
        raise RuntimeError("Invalid field mask scale")
    # 땅(M_Ground)과 같은 97 m 얼룩을 읽어 마른 자리에서는 풀밭도 함께 마른다.
    color = code(f"""
float Zone = round(Texture2DSampleLevel(Areas, AreasSampler, (WorldPos.yx * .01 - ({low})) / {span}, 0).g * (255. / 22.));
""" + """
float3 Big = Texture2DSample(TexNoise, TexNoiseSampler, WorldPos.xy / 9700.).rgb;
float3 C = Pigment * Pigment * lerp(.78, 1.20, Chance);
float3 Grass = C * lerp(.80, 1.12, Big.g) * float3(.43,1.08,.92);
Grass = lerp(Grass, dot(Grass, float3(.3,.59,.11)) * float3(1.55,1.14,.52), smoothstep(.55,.85,Big.b) * .16);
// 고목림의 풀은 푸르고 어둡게, 부스러기는 그 구역의 돌색으로 물들인다.
if (Zone == 2.) Grass *= float3(.52,.84,.86);
float Stone = dot(C, float3(.3,.59,.11));
if (Zone == 3.) C = Stone * float3(1.42,.74,.42);
if (Zone == 8.) C = Stone * float3(1.70,1.30,.84);
if (Zone == 9.) C = Stone * float3(.40,.36,.38);
return lerp(Grass, C, step(.5, UV.x));
""", outputs.MP_BASE_COLOR, kinds.CMOT_FLOAT3, -300, Pigment=vertex, UV=uv, WorldPos=position, Chance=chance, TexNoise=noise, Areas=areas)
    code("return Skin * float3(.95,1.0,.55) * Sway * (1. - step(.5, UV.x)) * .8;", outputs.MP_SUBSURFACE_COLOR, kinds.CMOT_FLOAT3, -120,
         Skin=color, UV=uv, Sway=(vertex, "A"))
    # 풀은 거의 땅의 법선으로 빛을 받아 잎마다 번쩍이지 않고, 돌은 깎인 면이 그대로 드러난다.
    code("return normalize(lerp(lerp(float3(0,0,1), N, .38), N, step(.5, UV.x)));", outputs.MP_NORMAL, kinds.CMOT_FLOAT3, 60,
         N=node(unreal.MaterialExpressionVertexNormalWS, 500), UV=uv)
    code("return lerp(.62, .70, step(.5, UV.x));", outputs.MP_ROUGHNESS, kinds.CMOT_FLOAT1, 200, UV=uv)
    code("return lerp(lerp(.45, 1., Sway), 1., step(.5, UV.x));", outputs.MP_AMBIENT_OCCLUSION, kinds.CMOT_FLOAT1, 330, UV=uv, Sway=(vertex, "A"))
    code("return .28;", outputs.MP_SPECULAR, kinds.CMOT_FLOAT1, 440)
    code("""
float Phase = dot(WorldPos.xy, float2(.0061, .0043));
float Gust = sin(T * 1.55 + Phase) + .4 * sin(T * 3.4 + Phase * 2.7);
return float3(3.1, 1.9, -.5) * Gust * Sway * Sway;
""", outputs.MP_WORLD_POSITION_OFFSET, kinds.CMOT_FLOAT3, 560, WorldPos=position, T=node(unreal.MaterialExpressionTime, 650), Sway=(vertex, "A"))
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
for source in sorted(SOURCE.glob("*.fbx")):
    bring(source, shared)
