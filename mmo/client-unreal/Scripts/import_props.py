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
    if kind == "BaseColor":
        # 비스듬히 보는 지면과 나뭇잎의 무늬를 보존한다. 법선과 마스크에는 적용하지 않는다.
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SHARPEN2)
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
    # 기존 레벨의 참조를 유지하면서 새 높이와 피벗을 재임포트 설정에도 반영한다.
    if assets.does_asset_exist(target):
        stored = unreal.load_asset(target).get_editor_property("asset_import_data")
        stored.set_editor_property("import_uniform_scale", scale)
        stored.set_editor_property("import_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        stored.set_editor_property("import_translation", unreal.Vector(-rx, -ry, -bottom))
        stored.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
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
                if master == "M_BattleProp" and kind == "BaseColor":
                    # 어두운 목재와 암석에도 하늘에서 반사된 색을 남긴다. 불꽃과 쇳물은 밝은 부분만 발광한다.
                    fill = materials.create_material_expression(mat, unreal.MaterialExpressionCustom, -230, -610)
                    fill.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                    fill.set_editor_property("code", """
float fire = smoothstep(.41,.86,Paint.r)*smoothstep(.12,.37,Paint.g)*saturate(1.-Paint.b*4.);
return .092*sqrt(max(.0,Paint))*float3(.85,.96,1.12) + Heat*fire*Paint*2.7;
""")
                    pins = [unreal.CustomInput(), unreal.CustomInput()]
                    for pin, title in zip(pins, ("Paint", "Heat")):
                        pin.set_editor_property("input_name", title)
                    fill.set_editor_property("inputs", pins)
                    strength = materials.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -550, -700)
                    strength.set_editor_property("parameter_name", "Fire")
                    if not (materials.connect_material_expressions(node, "RGB", fill, "Paint")
                            and materials.connect_material_expressions(strength, "", fill, "Heat")
                            and materials.connect_material_property(fill, "", prop.MP_EMISSIVE_COLOR)):
                        raise RuntimeError("Invalid battle fill")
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
        if master == "M_BattleProp":
            fire = key in ("SM_BattleFireBowl", "SM_BattleCrucible")
            materials.set_material_instance_scalar_parameter_value(instance, "Fire", float(fire))
        save(instance)
        mesh = import_mesh(source / f"{key}.fbx", root, tangents=True)
        mesh.set_material(0, instance)
        if key.startswith("SM_Battle"):
            options = unreal.StaticMeshReductionOptions()
            options.set_editor_property("auto_compute_lod_screen_size", False)
            levels = []
            # 작은 소품이 기본 카메라 거리에서 14% 메시로 떨어지는 것을 피한다.
            for fraction, screen in ((1., 1.), (.62, .32), (.26, .125), (.06, .045)):
                lod = unreal.StaticMeshReductionSettings()
                lod.set_editor_property("percent_triangles", fraction)
                lod.set_editor_property("screen_size", screen)
                levels.append(lod)
            options.set_editor_property("reduction_settings", levels)
            editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
            (editor or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)).set_lods(mesh, options)
            if mesh.get_num_lods() != 4:
                raise RuntimeError(f"Missing battle LODs: {key}")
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

def battle_ground(directory):
    """전투 지표면의 위치 기반 좌표와 PBR, 발광, 가장자리 혼합을 만든다."""
    # 바탕 지형도 같은 색상 필터를 사용해 구역 경계에서 선명도가 달라지지 않게 한다.
    for tile in ("grass", "cobble", "forest", "dirt", "scorched"):
        terrain = unreal.load_asset("/Game/Environment/Ground/" + tile)
        terrain.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SHARPEN2)
        save(terrain)
    root = "/Game/Environment/Battles"
    name = "M_BattleGround"
    mat = unreal.load_asset(f"{root}/{name}") if assets.does_asset_exist(f"{root}/{name}") else tools.create_asset(
        name, root, unreal.Material, unreal.MaterialFactoryNew())
    materials.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    prop = unreal.MaterialProperty
    sampler = unreal.MaterialSamplerType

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

    types = unreal.CustomMaterialOutputType
    uv = code(-1100, 0, types.CMOT_FLOAT2, "return (Pos.yx-OriginWS.yx)*float2(1,-1)/6000.0+.5;",
              Pos=(node(unreal.MaterialExpressionWorldPosition, -1550, 0), ""),
              OriginWS=(node(unreal.MaterialExpressionObjectPositionWS, -1550, 240), ""))
    mask = code(-580, 820, types.CMOT_FLOAT1, """
float2 D = abs(TexCoord - .5);
float Grain = frac(52.982 * frac(dot(floor(Parameters.SvPosition.xy),float2(.06711056,.00583715))));
return step(smoothstep(.409,.499,max(D.x,D.y)), Grain);
""", TexCoord=(uv, ""))
    output(mask, "", prop.MP_OPACITY_MASK)
    channels = {
        "BaseColor": (sampler.SAMPLERTYPE_COLOR, {"RGB": prop.MP_BASE_COLOR}),
        "Normal": (sampler.SAMPLERTYPE_NORMAL, {}),
        "ORM": (sampler.SAMPLERTYPE_MASKS, {"R": prop.MP_AMBIENT_OCCLUSION, "G": prop.MP_ROUGHNESS}),
    }
    for i in range(1, 11):
        zone = f"Battle{i:02}"
        maps = {k: texture(directory / f"{i:02}" / (k + ".png"), f"{root}/{zone}", k) for k in channels}
        if i == 1:
            nodes = {}
            for j, (key, (mode, outputs)) in enumerate(channels.items()):
                sample = node(unreal.MaterialExpressionTextureSampleParameter2D, -700, j*345-300)
                sample.set_editor_property("parameter_name", key)
                sample.set_editor_property("texture", maps[key])
                sample.set_editor_property("sampler_type", mode)
                connect(uv, "", sample, "UVs")
                nodes[key] = sample
                for pin, target in outputs.items():
                    output(sample, pin, target)
            # 여울과 늪의 얕은 수면에서만 잔물결이 반사광을 흔들도록 한다.
            flow = node(unreal.MaterialExpressionScalarParameter, -660, 1290)
            flow.set_editor_property("parameter_name", "Flow")
            normal = code(-305, 180, types.CMOT_FLOAT3, """
float2 P = TexCoord * 60.;
float Wet = FlowAmount * (1. - smoothstep(.32, .57, GlossInverse));
float2 Wave = float2(sin(P.x*7. + P.y*2.3 + Seconds*2.4 + sin(P.y*3.)),
                     cos(P.y*8. - P.x*3.2 - Seconds*1.5 + sin(P.x*4.)));
// 얕은 물의 반사각은 유지하고 마른 지면에서만 돌 모서리와 흙의 요철을 강조한다.
return normalize(float3(Bump.xy * lerp(1.24,1.,Wet) + Wave*Wet*.12, Bump.z));
""", Bump=(nodes["Normal"], "RGB"), TexCoord=(uv, ""), GlossInverse=(nodes["ORM"], "G"),
                          FlowAmount=(flow, ""), Seconds=(node(unreal.MaterialExpressionTime, -630, 1050), ""))
            output(normal, "", prop.MP_NORMAL)
            # 물은 ORM의 B에 해안으로부터의 부호 있는 거리를 저장한다. 같은 높이에서 파도와 거품을 함께 갱신한다.
            mode = node(unreal.MaterialExpressionScalarParameter, -650, 1480)
            mode.set_editor_property("parameter_name", "Biome")
            metallic = code(-350, 920, types.CMOT_FLOAT1, "return PackedMetal*(1.-WetArea);",
                            PackedMetal=(nodes["ORM"], "B"), WetArea=(flow, ""))
            output(metallic, "", prop.MP_METALLIC)
            emission = code(-300, 620, types.CMOT_FLOAT3, """
float2 p = (TexCoord-.5)*float2(60.,-60.);
float u = (p.x-p.y)*.7071;
float v = (p.x+p.y)*.7071;
float t = Seconds;
float3 radiance = Tint * LightMask * 2.2;
if (Biome == 4. || Biome == 6.) {
    float shore = (DepthMask-.5)*13.333;
    float sea = step(Biome, 4.5);
    float speed = lerp(.31,1.,sea);
    t *= speed;
    float2 warp = float2(sin(v*.92+t*.51)+.36*cos(4.3*v+u-t),cos(1.7*u+.8*t)+.54*sin(2.7*v-t*.73));
    float2 q = float2(u+.43*t,v-.21*t) + warp*.48;
    float eddy = sin(3.7*q.x+1.9*q.y+sin(q.y*3.1+t)) + cos(q.y*4.7-1.2*q.x+t*.7);
    float facets = sin(q.x*7.1-q.y*1.8+t) + cos(q.y*6.4+sin(q.x*5.-t));
    float caustic = pow(saturate(1.-abs(eddy+facets*.29)),7.);
    float distanceToWave = shore + .43*sin(1.72*t+.72*v) + .13*warp.x + .068*facets;
    float wet = smoothstep(-.21,.04,distanceToWave);
    float froth = 1.-smoothstep(.015,.265,abs(distanceToWave));
    float breaker = 1.-smoothstep(.05,.35,abs(shore-1.8+.59*sin(t*1.89+v*.64)+.31*warp.x+.18*eddy));
    froth += sea*breaker*saturate(facets*.53+.58);
    float foam = saturate(.74+.42*facets+.19*eddy) * exp(-max(0.,distanceToWave)*1.5);
    float crest = 1.-smoothstep(.04,.26,abs(sin(shore*1.52+t*1.7+warp.x*.46)));
    float glint = pow(saturate(.27*eddy+.28*facets+.08),6.);
    float3 sky = lerp(float3(.18,.038,.39),float3(.09,.92,1.),sea);
    float3 edge = lerp(float3(.29,.07,.64),float3(1.2,1.62,1.8),sea);
    radiance += edge*(froth*1.55 + wet*(foam*.95+crest*.35*exp(-max(0.,shore)*.39)));
    radiance += wet*sky*(.055+.075*sea+.52*caustic+1.95*glint+.065*eddy);
} else if (Biome == 9.) {
    float heat = .5+.25*sin(8.*v-2.2*t+sin(11.*u))+.25*sin(4.7*u+3.1*v-1.7*t);
    float core = smoothstep(.18,.84,LightMask);
    radiance = core*(float3(2.3,.12,.004)+Tint*heat*4.2) + Tint*LightMask*.19;
    radiance += float3(.58,.09,.005)*exp(-abs(abs(u)-6.)*1.25)*(.67+.33*heat);
} else if (Biome == 10.) {
    radiance *= 1.46 + .68*cos(length(p)*2.1-t*1.7);
    float arc = dot(normalize(p+.0001), float2(sin(t*.38),cos(t*.38)));
    radiance += pow(saturate(arc),42.)*LightMask*float3(1.5,1.05,.45);
}
if (Biome == 2. || Biome == 5.) {
    float light = sin(u*.83+v*.28+t*.19+.32*sin(v+t*.21));
    float slit = pow(saturate(.5+.5*light),8.) * (.74+.26*sin(v*1.52+u+t*.32));
    radiance += slit*sqrt(max(Tint,0.))*float3(.26,.33,.15);
}
return max(radiance,0.);
""", Tint=(nodes["BaseColor"], "RGB"), LightMask=(nodes["ORM"], "A"), DepthMask=(nodes["ORM"], "B"),
                            TexCoord=(uv, ""), Biome=(mode, ""), Seconds=(node(unreal.MaterialExpressionTime, -670, 1760), ""))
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
        materials.set_material_instance_scalar_parameter_value(instance, "Biome", float(i))
        materials.set_material_instance_scalar_parameter_value(instance, "Flow", 1. if i in (4, 6) else 0.)
        save(instance)
        unreal.log(f"[battle] Imported {zone}")


def battle_details(directory):
    """지면 장식의 정점색, 흔들리는 부위, 낙하·상승하는 입자 종류를 한 머티리얼로 처리한다."""
    root = "/Game/Environment/Battles"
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

    def expression(output, y, src, links):
        part = node(unreal.MaterialExpressionCustom, -400, y)
        part.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        part.set_editor_property("code", src)
        pins = []
        for label in links:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", label)
            pins.append(pin)
        part.set_editor_property("inputs", pins)
        for label, value in links.items():
            if not materials.connect_material_expressions(value, "", part, label):
                raise RuntimeError(f"Missing input {label}")
        if not materials.connect_material_property(part, "", output):
            raise RuntimeError(f"Missing output {output}")

    if not materials.connect_material_property(pigment, "", prop.MP_BASE_COLOR):
        raise RuntimeError("Missing foliage pigment")
    expression(prop.MP_WORLD_POSITION_OFFSET, 200, """
float k = Tags.x;
float phase = Tags.y;
float t = Seconds;
float cycle = frac(t*.21+phase);
float3 delta = 0.;
if (k > .1 && k < 1.5) {
    float sway = sin(dot(P.xy,float2(.006,.012)) + t*2.2)+.46*cos(P.x*.023+t*3.);
    delta = float3(3.6, 2.3, -.7) * sway;
} else if (k >= 1.5 && k < 4.5) {
    float wind = t*.89 + phase;
    delta = float3(34.*sin(wind), 27.*cos(wind*1.7), 15.*sin(wind*1.4));
    if (k > 2.5) {
        delta.z = (cycle-.5) * (k>3.5 ? 260. : -235.);
        delta.y += 54.*(cycle-.5);
    }
} else if (k > 4.5 && k < 5.5) {
    delta.z = sin(t*8.+phase)*12.+9.;
    delta.y = 5.*cos(t*7. + phase);
}
return delta;
""", {"Tags": uv, "P": pos, "Seconds": time})
    expression(prop.MP_EMISSIVE_COLOR, -150, """
float k = Tags.x;
float t = Seconds;
float gain = .10;
if (k > 1.5) {
    gain = (k<2.5 ? 6. : k<3.5 ? .84 : k<4.5 ? 3. : k<5.5 ? 7. : 2.5);
    gain *= .75+.24*sin(Tags.y*9.+t*(k>4.5 ? 4. : 1.7));
}
return Dye.rgb * gain;
""", {"Dye": pigment, "Tags": uv, "Seconds": time})
    materials.recompile_material(mat)
    save(mat)
    for i in range(1, 11):
        name = f"SM_Detail{i:02}"
        mesh = import_mesh(directory / (name + ".fbx"), root)
        mesh.set_material(0, mat)
        save(mesh)
        unreal.log(f"[details] {name} {mesh.get_num_triangles(0)} triangles")


group = os.environ.get("MMO_TRIPO_PROPS_ONLY", "")
if group not in ("", "frontier", "1", "town", "battle", "ground", "details"):
    raise ValueError("Invalid MMO_TRIPO_PROPS_ONLY value")
if group in ("", "frontier"):
    frontier()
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
    field_props("M_BattleProp", ["SM_Battle" + key for key in selected], fade=True)
if group == "details":
    battle_details(Path(os.environ["MMO_BATTLE_DETAILS"]))
if group == "ground":
    battle_ground(Path(os.environ["MMO_BATTLE_GROUND"]))
