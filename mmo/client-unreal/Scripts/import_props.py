# Blender에서 만든 배경의 로우폴리 FBX만 가져온다. 크기는 맵의 발자국에, 원점은 바닥 가운데에 맞춘다.
# 먼저 create_content.py를 실행하고 이 스크립트 다음에 MmoBuildMap을 실행한다.
import json
import math
import os
from pathlib import Path

import unreal

ART = Path(__file__).resolve().parents[2] / "art"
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
]

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def save(asset):
    if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def texture(path, folder, kind):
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
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    tex.set_editor_property("srgb", kind == "BaseColor")
    save(tex)
    return tex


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
    mask.set_editor_property("code", """
// 카메라가 바라보는 캡슐 주변만 비우고 경계에서만 화면에 고정된 미세한 점으로 섞는다.
float2 Size = View.ViewSizeAndInvSize.xy;
float2 Pixel = Parameters.SvPosition.xy - View.ViewRectMin.xy;
float2 Delta = (Pixel - .5 * Size) / Size.y;
float Aperture = 1. - smoothstep(.074, .158, length(Delta * float2(1.14,.86)));
float Noise = frac(52.982 * frac(dot(floor(Pixel), float2(.06711056,.00583715))));
return min(Shape - .35, 1. - Gone * Aperture - (.001 + .998 * Noise));
""")
    pins = [unreal.CustomInput(), unreal.CustomInput()]
    pins[0].set_editor_property("input_name", "Shape")
    pins[1].set_editor_property("input_name", "Gone")
    mask.set_editor_property("inputs", pins)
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
    shaded = formula("""
float Band = (1.-UV.y)*8.;
float Leaf = step(5.,Band)*(1.-step(7.,Band));
float2 M = Pos.xy*.01;
float Patch = saturate(.5 + .29*sin(M.x*.8+M.y*.4) + .25*sin(M.y*1.37-M.x*.41));
float3 Tint = lerp(float3(.43,.64,.63),float3(.98,.87,.56),Patch);
float3 Base = Color * lerp(.19,1.,Contact) * (.58 + .42 * Cavity);
return Base * lerp(1., Tint * (.67 + .33 * frac(Band)), Leaf);
""", [("Color", pigment, "RGB"), ("Contact", vertex, "R"), ("Cavity", packed, "R"), ("UV", coord, ""), ("Pos", pos, "")], -660)
    wire(shaded, "", outputs.MP_BASE_COLOR)
    wire(normal, "RGB", outputs.MP_NORMAL)
    wire(packed, "R", outputs.MP_AMBIENT_OCCLUSION)
    wire(packed, "G", outputs.MP_ROUGHNESS)
    wire(packed, "B", outputs.MP_METALLIC)
    # 잎의 뒷면에도 하늘빛이 비치게 하되 나무껍질과 석재에는 더하지 않는다.
    lit = formula("""
float Band = (1.-UV.y)*8.;
float Leaf = step(5.,Band)*(1.-step(7.,Band));
return Color * (Glow * 2.55 + Leaf * .095);
""", [("Color", pigment, "RGB"), ("Glow", packed, "A"), ("UV", coord, "")], -430)
    wire(lit, "", outputs.MP_EMISSIVE_COLOR)
    connect_fade(mat, pigment)
    if wind:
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
    if tangents:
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
    if tangents and assets.does_asset_exist(f"{folder}/{path.stem}"):
        stored = unreal.load_asset(f"{folder}/{path.stem}").get_editor_property("asset_import_data")
        stored.set_editor_property("normal_import_method", data.get_editor_property("normal_import_method"))
    task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    meshes = [p for p in task.get_editor_property("imported_object_paths") if isinstance(unreal.load_asset(p), unreal.StaticMesh)]
    if len(meshes) != 1:
        raise RuntimeError(f"{path} did not import as one static mesh: {meshes}")
    return unreal.load_asset(meshes[0])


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
    cx, cy, bottom = origin.x * scale, origin.y * scale, (origin.z - extent.z) * scale
    radians = math.radians(yaw)
    rx, ry = cx * math.cos(radians) - cy * math.sin(radians), cx * math.sin(radians) + cy * math.cos(radians)
    unreal.EditorAssetLibrary.delete_asset(first.get_path_name())
    if assets.does_asset_exist(target) and not assets.delete_asset(target):
        raise RuntimeError(f"Could not replace {target}")
    mesh = import_mesh(path, root, scale, yaw, (-rx, -ry, -bottom))
    if len(mesh.get_editor_property("static_materials")) != 1:
        raise RuntimeError(f"Unexpected material slots on {target}")
    mesh.set_material(0, material)
    save(mesh)
    final = mesh.get_bounds()
    actual = final.box_extent.z if fit == "height" else max(final.box_extent.x, final.box_extent.y)
    if abs(actual * 2 - meters * 100) > 1 or abs(final.origin.z - final.box_extent.z) > 1:
        raise RuntimeError(f"Unexpected scale or pivot on {target}: {actual}, {final.origin.z}")
    unreal.log(f"[frontier] {target} {mesh.get_num_triangles(0)} triangles {material.get_name()}")


def field_props(master, keys, *, fade=False):
    # 반복 소품은 불투명 머티리얼, 카메라를 가릴 수 있는 건물은 마스크 머티리얼을 쓴다.
    root = "/Game/Environment/Tripo"
    if assets.does_asset_exist(f"{root}/{master}"):
        mat = unreal.load_asset(f"{root}/{master}")
        materials.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(master, root, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_instanced_static_meshes", not fade)
    prop = unreal.MaterialProperty
    samplers = unreal.MaterialSamplerType
    channels = [
        ("BaseColor", samplers.SAMPLERTYPE_COLOR, [("RGB", prop.MP_BASE_COLOR)]),
        ("Normal", samplers.SAMPLERTYPE_NORMAL, [("RGB", prop.MP_NORMAL)]),
        ("ORM", samplers.SAMPLERTYPE_MASKS, [("R", prop.MP_AMBIENT_OCCLUSION), ("G", prop.MP_ROUGHNESS), ("B", prop.MP_METALLIC)]),
    ]
    for i, key in enumerate(keys):
        source = ART / "field_props" / key
        folder = f"{root}/{key}"
        maps = {kind: texture(source / (kind + ".png"), folder, kind) for kind, _, _ in channels}
        if i == 0:
            for j, (kind, sampler, outputs) in enumerate(channels):
                node = materials.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -480, -400 + j * 320)
                node.set_editor_property("parameter_name", kind)
                node.set_editor_property("texture", maps[kind])
                node.set_editor_property("sampler_type", sampler)
                if fade and kind == "BaseColor":
                    connect_fade(mat, node)
                for channel, output in outputs:
                    if not materials.connect_material_property(node, channel, output):
                        raise RuntimeError(f"Missing material input: {output}")
            materials.recompile_material(mat)
            save(mat)

        name = "MI_" + key.removeprefix("SM_")
        if assets.does_asset_exist(f"{root}/{name}"):
            instance = unreal.load_asset(f"{root}/{name}")
        else:
            instance = tools.create_asset(name, root, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        materials.set_material_instance_parent(instance, mat)
        for kind, value in maps.items():
            materials.set_material_instance_texture_parameter_value(instance, kind, value)
        save(instance)
        mesh = import_mesh(source / f"{key}.fbx", root, tangents=True)
        mesh.set_material(0, instance)
        save(mesh)
        unreal.log(f"[review] {key}: {mesh.get_num_triangles(0)} triangles, {mesh.get_bounding_box()}")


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
    wind = make_material(textures, True)
    instances = {v: wind_material(wind, v) for v in sorted({entry[-1] for entry in sources if entry[-1]})}
    for directory, root, name, fit, meters, footprint, sway in sources:
        bring(directory / f"{name}.fbx", root, name, fit, meters, footprint, instances.get(sway, solid))
    unreal.log(f"[frontier] Imported {len(sources)} low-poly meshes")

group = os.environ.get("MMO_TRIPO_PROPS_ONLY", "")
if group not in ("", "1", "town"):
    raise ValueError("Invalid MMO_TRIPO_PROPS_ONLY value")
if not group:
    frontier()
if group != "town":
    field_props("M_FieldProp", ("SM_FieldWell", "SM_FieldLog", "SM_FieldCrag"))
if group != "1":
    buildings = json.loads((ART / "models/field/tripo/buildings.json").read_text())
    field_props("M_TownBuilding", [b["mesh"] for b in buildings.values()], fade=True)
