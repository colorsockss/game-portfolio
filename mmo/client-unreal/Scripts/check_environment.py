"""저장된 게임용 메시와 Blender 삼각형 명세 및 공용 텍스처를 대조한다."""
import json
import runpy
from pathlib import Path

import unreal

art = Path(__file__).resolve().parents[2] / "art"
rocks = runpy.run_path(str(art / "models/field/outcrops.py"))["ROCKS"]
stats = json.loads((art / "models/field/triangles.json").read_text())
sources = {p.relative_to(art / "environment").with_suffix("").as_posix()
           for p in (art / "environment").rglob("*.fbx")}
sources.update("entities/" + p.stem for p in (art / "entities").glob("*.fbx"))
if set(stats) != sources:
    raise RuntimeError(f"Source mismatch: {set(stats) ^ sources}")

atlas = "/Game/Environment/Frontier/"
total = 0


def drawn(material):
    """평소에 그리는 불투명한 자식(import_props.py의 solid())이면 그림과 매개변수를 가진 부모를 준다."""
    if material and material.get_name().endswith("_Solid"):
        if material.get_editor_property("base_property_overrides").get_editor_property("blend_mode") != unreal.BlendMode.BLEND_OPAQUE:
            raise RuntimeError(f"Solid material is not opaque: {material.get_name()}")
        return material.get_editor_property("parent")
    return material


for name, pair in stats.items():
    if name.startswith("entities/"):
        path = "/Game/Props/" + name.split("/")[1]
    elif name == "Rotunda":
        path = "/Game/Characters/Rotunda"
    else:
        path = "/Game/Environment/" + name.replace("foliage/", "Foliage/")
    mesh = unreal.load_asset(path)
    if not isinstance(mesh, unreal.StaticMesh) or mesh.get_num_triangles(0) != pair["low"] or pair["low"] >= pair["high"]:
        raise RuntimeError(f"Invalid triangle count: {path}")
    if name in ("entities/ground_item", "entities/SM_GoldPile"):
        if drawn(mesh.get_material(0)).get_name() != ("MI_GoldPile" if name.endswith("SM_GoldPile") else "M_DroppedLoot"):
            raise RuntimeError(f"Missing loot material on {path}")
        counts = [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
        if len(counts) != 3 or not (counts[0] > counts[1] > counts[2] > 0):
            raise RuntimeError(f"Invalid loot LODs: {path} {counts}")
        editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        editor = editor or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
        if any(mesh.get_num_sections(i) != 1 or editor.get_lod_material_slot(mesh, i, 0) != 0 for i in range(len(counts))):
            raise RuntimeError(f"Unexpected loot material sections: {path}")
        source = mesh.get_editor_property("asset_import_data").get_first_filename()
        if Path(source).resolve() != (art / (name + ".fbx")).resolve():
            raise RuntimeError(f"Invalid loot source on {path}: {source}")
        unreal.log(f"[loot] {path} {counts}")
    if name in ("foliage/bush_1", "foliage/bush_2", "foliage/berries"):
        counts = [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
        if (len(counts) != 3 or not (counts[0] > counts[1] > counts[2] > 0)
                or drawn(mesh.get_material(0)).get_name() != "MI_Wind_4" or any(mesh.get_num_sections(i) != 1 for i in range(3))):
            raise RuntimeError(f"Invalid shrub LODs: {path} {counts}")
        unreal.log(f"[shrub] {path} {counts}")
    if name in ("market_stand", "market_stall"):
        counts = [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
        bounds = mesh.get_bounds()
        if (len(counts) != 3 or not (counts[0] > counts[1] > counts[2] > 0)
                or abs(bounds.box_extent.y - 150.) > 1. or drawn(mesh.get_material(0)).get_name() != "M_Frontier"
                or any(mesh.get_num_sections(i) != 1 for i in range(3))):
            raise RuntimeError(f"Invalid market LODs: {path} {counts} {bounds}")
        unreal.log(f"[market] {path} {counts}")
    if name == "hay":
        counts = [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
        bounds = mesh.get_bounds()
        if (len(counts) != 3 or not (counts[0] > counts[1] > counts[2] > 0)
                or max(bounds.box_extent.x, bounds.box_extent.y) * 1.04 > 50.
                or drawn(mesh.get_material(0)).get_name() != "M_Frontier" or any(mesh.get_num_sections(k) != 1 for k in range(3))):
            raise RuntimeError(f"Invalid sheaf mesh {counts}")
        unreal.log(f"[harvest] Sheaf LODs {counts}, bounds {bounds.box_extent}")
    if name in rocks:
        counts = [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
        data = mesh.get_editor_property("asset_import_data")
        if (len(counts) != 3 or not (counts[0] > counts[1] > counts[2] > 0)
                or data.get_editor_property("normal_import_method") != unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
                or Path(data.get_first_filename()).resolve() != (art / "environment" / f"{name}.fbx").resolve()
                or drawn(mesh.get_material(0)).get_name() != "M_FracturedRock"):
            raise RuntimeError(f"Invalid outcrop: {path} {counts}")
        unreal.log(f"[rock] {name} {counts}")
    total += pair["low"]
    slots = mesh.get_editor_property("static_materials")
    if len(slots) != 1 or not drawn(mesh.get_material(0)) or not drawn(mesh.get_material(0)).get_path_name().startswith(atlas):
        raise RuntimeError(f"Invalid material: {path}")
    if name != "Rotunda":
        bounds = mesh.get_bounds()
        if abs(bounds.origin.z - bounds.box_extent.z) > 1:
            raise RuntimeError(f"Invalid pivot: {path}")
for kind in ("BaseColor", "Normal", "ORME"):
    texture = unreal.load_asset(atlas + "T_Frontier_" + kind)
    if not texture or texture.get_editor_property("srgb") != (kind == "BaseColor"):
        raise RuntimeError(f"Invalid color space: {kind}")
    if kind == "Normal" and not texture.get_editor_property("flip_green_channel"):
        raise RuntimeError("Expected a converted OpenGL normal map")
for name in ("M_Frontier", "M_FrontierWind", "M_DroppedLoot"):
    # NullRHI에서도 셰이더 컴파일 없이 저장한 패키지 참조를 검사한다.
    dependencies = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
        atlas + name, unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
    used = {str(path).split("/")[-1] for path in dependencies or []}
    if not {f"T_Frontier_{k}" for k in ("BaseColor", "Normal", "ORME")}.issubset(used):
        raise RuntimeError(f"Missing textures for {name}: {used}")
# 가림은 저장된 마스터의 커스텀 프리미티브 데이터 번호까지 런타임과 일치해야 한다.
for path in ("Frontier/M_Frontier", "Frontier/M_FrontierWind", "Frontier/M_FracturedRock",
             "Tripo/M_TownBuilding", "Tripo/M_BattleProp", "Tripo/M_Crucible", "Tripo/M_SmelterDrive", "Tripo/M_AstralRelic", "Tripo/M_QuarryWall", "Tripo/M_TideBeacon", "Tripo/M_TideReef", "Tripo/M_Cherry", "Tripo/M_Willow", "Tripo/M_Fir", "Tripo/M_RimeWall", "Tripo/M_SunPillar", "Tripo/M_Pharaoh"):
    master = unreal.load_asset("/Game/Environment/" + path)
    library = unreal.MaterialEditingLibrary
    mask = library.get_material_property_input_node(master, unreal.MaterialProperty.MP_OPACITY_MASK)
    if not isinstance(mask, unreal.MaterialExpressionCustom):
        raise RuntimeError(f"Missing aperture: {path}")
    if master.get_name() == "M_Frontier" and "AwningZ" not in mask.get_editor_property("code"):
        raise RuntimeError("Missing market awning profile")
    required = {"Fade": 3, "CameraToBody": 4, "CombatOpening": 5}
    if master.get_name() in ("M_Frontier", "M_FrontierWind", "M_BattleProp", "M_Cherry", "M_Willow", "M_Fir"):
        required["BranchOpening"] = 9
    if "BranchOpening" in required or master.get_name() in ("M_AstralRelic", "M_SunPillar"):
        required["OccluderProfile"] = 13
    actual = {str(node.get_editor_property("parameter_name")): node.get_editor_property("primitive_data_index")
              for node in library.get_inputs_for_material_expression(master, mask)
              if isinstance(node, (unreal.MaterialExpressionScalarParameter, unreal.MaterialExpressionVectorParameter))
              and node.get_editor_property("use_custom_primitive_data")}
    if actual != required:
        raise RuntimeError(f"Invalid primitive data on {path}: {actual}")
wind = unreal.load_asset(atlas + "M_FrontierWind")
if (not wind or not wind.get_editor_property("two_sided")
        or wind.get_editor_property("shading_model") != unreal.MaterialShadingModel.MSM_DEFAULT_LIT):
    raise RuntimeError("Leaves must use the default shading model (leaf_light.py)")
for channel in ("SUBSURFACE_COLOR", "WORLD_POSITION_OFFSET", "OPACITY_MASK", "NORMAL", "AMBIENT_OCCLUSION"):
    if not unreal.MaterialEditingLibrary.get_material_property_input_node(wind, getattr(unreal.MaterialProperty, "MP_" + channel)):
        raise RuntimeError(f"Missing foliage input: {channel}")
stone = unreal.load_asset(atlas + "M_FracturedRock")
if not stone or stone.get_editor_property("tangent_space_normal") or not stone.get_editor_property("used_with_instanced_static_meshes"):
    raise RuntimeError("Missing world-space stone material")
for channel in ("BASE_COLOR", "NORMAL", "AMBIENT_OCCLUSION", "ROUGHNESS", "METALLIC", "OPACITY_MASK"):
    if not unreal.MaterialEditingLibrary.get_material_property_input_node(stone, getattr(unreal.MaterialProperty, "MP_" + channel)):
        raise RuntimeError(f"Missing stone input: {channel}")
refs = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
    atlas + "M_FracturedRock", unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
packages = {str(path) for path in refs}
if "/Game/Environment/T_GroundOcclusion" not in packages:
    raise RuntimeError("Missing biome mask for rocks")
settings = unreal.TextureCompressionSettings
for suffix, codec in [("diff", settings.TC_DEFAULT), ("nor_gl", settings.TC_NORMALMAP), ("arm", settings.TC_MASKS)]:
    path = atlas + "rock_face_03_" + suffix
    tex = unreal.load_asset(path)
    if (path not in packages or not tex or tex.get_editor_property("srgb") != (suffix == "diff")
            or tex.get_editor_property("compression_settings") != codec
            or (suffix == "nor_gl" and not tex.get_editor_property("flip_green_channel"))):
        raise RuntimeError(f"Invalid rock map: {path}")
unreal.log(f"[frontier] Verified {len(stats)} game meshes, {total} triangles, four PBR materials")


def check_terrain():
    """레벨에 저장된 16개 조각부터 마스크와 셰이더 입력까지 실제 참조를 따라간다."""
    chart = unreal.load_asset("/Game/UI/Art/T_FieldChart")
    if not chart or chart.blueprint_get_size_x() != 2400 or chart.blueprint_get_size_y() != 2400:
        raise RuntimeError("Field chart missing or not at four pixels per metre")

    floor = unreal.load_asset("/Game/Environment/MI_Ground")
    parent = unreal.load_asset("/Game/Materials/M_Ground")
    if not floor or not parent or floor.get_editor_property("parent") != parent:
        raise RuntimeError("Invalid MI_Ground parent")
    library = unreal.MaterialEditingLibrary
    plaza = library.get_material_instance_vector_parameter_value(floor, "PlazaCenter")
    if not plaza or plaza.b <= 1.55:
        raise RuntimeError("Missing plaza curb radius")
    mask = library.get_material_instance_texture_parameter_value(floor, "GroundMask")
    if not mask or mask.get_name() != "T_GroundMask":
        raise RuntimeError("Invalid ground layer mask")
    occlusion = library.get_material_instance_texture_parameter_value(floor, "GroundOcclusion")
    if not occlusion or occlusion.get_name() != "T_GroundOcclusion" or occlusion.get_editor_property("srgb") or occlusion.get_editor_property("compression_no_alpha"):
        raise RuntimeError("Missing or non-linear ground occlusion")
    for channel in ("BASE_COLOR", "NORMAL", "ROUGHNESS", "AMBIENT_OCCLUSION", "METALLIC"):
        prop = getattr(unreal.MaterialProperty, "MP_" + channel)
        if not library.get_material_property_input_node(parent, prop):
            raise RuntimeError(f"Missing terrain input: {channel}")

    refs = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
        "/Game/Materials/M_Ground", unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
    packages = {str(path) for path in refs}
    inlay = "/Game/Environment/Ground/plaza"
    tile = unreal.load_asset(inlay)
    if (inlay not in packages or not tile or tile.get_editor_property("srgb")
            or tile.get_editor_property("compression_no_alpha")
            or tile.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_BC7):
        raise RuntimeError("Missing plaza relief or metal channel")
    for layer in ("grass", "dirt", "forest", "cobble", "scorched"):
        for suffix in ("", "_surface"):
            path = "/Game/Environment/Ground/" + layer + suffix
            tex = unreal.load_asset(path)
            if path not in packages or not tex or tex.get_editor_property("srgb") != (not suffix):
                raise RuntimeError(f"Invalid terrain texture: {path}")
            if suffix and tex.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_MASKS:
                raise RuntimeError(f"Invalid surface compression: {path}")

    world = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not world.load_level("/Game/Maps/Field"):
        raise RuntimeError("Cannot load Field")
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    check_lighting(actors)
    check_field_props(actors)
    check_battles(actors)
    check_battle_lighting(actors)
    chunks = [component for actor in actors if actor.get_class().get_name() == "MmoTerrain"
              for component in actor.get_components_by_class(unreal.StaticMeshComponent)]
    # 60 m 조각 13×13. 가파른 곳이 둘레에 없는 조각은 그림자를 드리우지 않는다(MmoMapDecoration의 AddChunks).
    casting = sum(chunk.get_editor_property("cast_shadow") for chunk in chunks)
    if len(chunks) != 169 or not 0 < casting < 169 or any(chunk.get_material(0).get_editor_property("parent") != floor for chunk in chunks):
        raise RuntimeError(f"Invalid terrain assignments: {len(chunks)} chunks, {casting} casting")
    # 조각의 재질은 쓰지 않는 층을 끈 MI_Ground의 자식이다(MmoMapDecoration의 DressTerrain). 광장은 켜져 있고 들판은 꺼져 있어야 한다.
    layers_on = lambda chunk: [library.get_material_instance_static_switch_parameter_value(chunk.get_material(0), name)
                               for name in ("HasTown", "HasCobble", "HasScorch", "HasVerge")]
    plaza_chunk = next(chunk for chunk in chunks if chunk.static_mesh.get_name() == "SM_Terrain_6_6")
    wild = sum(not any(layers_on(chunk)) for chunk in chunks)
    if not all(layers_on(plaza_chunk)[:2]) or wild < 100:
        raise RuntimeError(f"Invalid ground layer switches: plaza {layers_on(plaza_chunk)}, {wild} plain chunks")
    unreal.log(f"[ground] Verified 169 terrain meshes, 5 layers, 10 layer textures, ground occlusion, 5 PBR inputs, {wild} plain chunks")


def check_town_ground():
    """휴대폰이 읽는 구운 마을 땅이 줄어들지 않은 크기로, 광장이 든 조각의 자리에 맞게 있는지 검사한다."""
    library = unreal.MaterialEditingLibrary
    town = unreal.load_asset("/Game/Environment/Town/MI_TownGround")
    if not town or town.get_editor_property("parent") != unreal.load_asset("/Game/Materials/M_TownGround"):
        raise RuntimeError("Invalid baked town ground")
    for name, srgb in (("Color", True), ("Surface", False)):
        tex = library.get_material_instance_texture_parameter_value(town, name)
        # 게임이 쓰는 크기다. 텍스처 무리의 상한(DefaultDeviceProfiles.ini)에 걸리면 작아진다.
        if (not tex or tex.get_name() != "T_TownGround" + name or tex.get_editor_property("srgb") != srgb
                or tex.get_editor_property("lod_group") != unreal.TextureGroup.TEXTUREGROUP_PROJECT01
                or tex.get_editor_property("compression_no_alpha") or tex.blueprint_get_size_x() != 8192):
            raise RuntimeError(f"Invalid baked town ground texture: {name}")
    box = unreal.load_asset("/Game/Environment/Terrain/SM_Terrain_6_6").get_bounding_box()
    rect = library.get_material_instance_vector_parameter_value(town, "Rect")
    if max(abs(rect.r - box.min.x), abs(rect.g - box.min.y), abs(rect.b - (box.max.x - box.min.x)), abs(rect.b - (box.max.y - box.min.y))) > 1:
        raise RuntimeError(f"Baked town ground does not cover its terrain chunk: {rect}")
    unreal.log("[ground] Verified the baked town ground, 2 textures at 8192")


def check_turf():
    """풀잎이 바람과 발에 움직이는 재질을 쓰고, 땅과 같은 풀색의 노이즈와 구역 마스크를 읽는지 검사한다."""
    root = "/Game/Environment/Turf/"
    turf = unreal.load_asset(root + "M_Turf")
    library = unreal.MaterialEditingLibrary
    if (not turf or turf.get_editor_property("shading_model") != unreal.MaterialShadingModel.MSM_DEFAULT_LIT
            or not turf.get_editor_property("used_with_instanced_static_meshes")
            or not library.get_material_property_input_node(turf, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)):
        raise RuntimeError("Missing grass shading or motion")
    refs = {str(ref) for ref in unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
        root + "M_Turf", unreal.AssetRegistryDependencyOptions(include_hard_package_references=True)) or []}
    missing = {"/Game/Environment/Ground/noise", "/Game/Environment/T_GroundMask", "/Game/Environment/T_GroundOcclusion",
               "/Game/Environment/Battles/MPC_FieldTouch"} - refs
    if missing:
        raise RuntimeError(f"Missing grass inputs: {missing}")
    for index in range(1, 6):
        mesh = unreal.load_asset(f"{root}SM_Turf{index}")
        if not mesh or mesh.get_num_triangles(0) > 600 or mesh.get_material(0) != turf:
            raise RuntimeError(f"Invalid grass mesh: SM_Turf{index}")
    unreal.log("[turf] Verified the grass shader and 5 blade meshes")


def check_field_props(actors):
    """필드에 빠진 메시가 없는지, 새 소품이 실제로 배치되어 각자의 PBR 맵을 쓰는지 검사한다."""
    root = "/Game/Environment/Tripo"
    master = unreal.load_asset(f"{root}/M_FieldProp")
    library = unreal.MaterialEditingLibrary
    if not master or not master.get_editor_property("used_with_instanced_static_meshes"):
        raise RuntimeError("Invalid field prop material")
    for channel in ("BASE_COLOR", "NORMAL", "AMBIENT_OCCLUSION", "ROUGHNESS", "METALLIC"):
        if not library.get_material_property_input_node(master, getattr(unreal.MaterialProperty, "MP_" + channel)):
            raise RuntimeError(f"Missing field prop input: {channel}")

    town = unreal.load_asset(f"{root}/M_TownBuilding")
    if not town or town.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_MASKED:
        raise RuntimeError("Invalid town building material")
    for channel in ("BASE_COLOR", "NORMAL", "AMBIENT_OCCLUSION", "ROUGHNESS", "METALLIC", "OPACITY_MASK"):
        if not library.get_material_property_input_node(town, getattr(unreal.MaterialProperty, "MP_" + channel)):
            raise RuntimeError(f"Missing town building input: {channel}")
    buildings = json.loads((art / "models/field/tripo/buildings.json").read_text())
    specs = {info["mesh"]: info for info in buildings.values()}
    kinds = {
        "house_small": {buildings[k]["mesh"] for k in ("cottage", "lodge")},
        "house_large": {buildings[k]["mesh"] for k in ("hall", "manor")},
        "bell_tower": {buildings["belfry"]["mesh"]},
    }
    placements = {}
    outcrops = {}
    bundles = []
    objects = 0
    for actor in actors:
        placed = actor.get_class().get_name() == "MmoMapObject"
        components = actor.get_components_by_class(unreal.StaticMeshComponent if placed else unreal.HierarchicalInstancedStaticMeshComponent)
        if placed:
            objects += 1
            if not components:
                raise RuntimeError(f"Missing component: {actor.get_actor_label()}")
        for component in components:
            mesh = component.get_editor_property("static_mesh")
            if not mesh or mesh.get_path_name().startswith("/Engine/BasicShapes/"):
                raise RuntimeError(f"Missing field mesh: {actor.get_actor_label()}")
            key = mesh.get_name()
            if key == "hay" and placed:
                yaw = component.get_editor_property("relative_rotation").yaw
                scale = component.get_editor_property("relative_scale3d")
                if not (.919 <= scale.x <= 1.041 and abs(scale.x - scale.y) < .001 and .789 <= scale.z <= 1.061):
                    raise RuntimeError(f"Invalid scale on {actor.get_actor_label()}: {scale}")
                bundles.append((round(yaw, 1), round(scale.z, 3)))
            if key in rocks:
                if drawn(component.get_material(0)) != stone:
                    raise RuntimeError(f"Material override on {key}")
                outcrops[key] = outcrops.get(key, 0) + (1 if placed else component.get_instance_count())
            if placed:
                kind = actor.get_actor_label().rsplit("_", 2)[0]
                if kind in kinds and key not in kinds[kind]:
                    raise RuntimeError(f"Invalid building assignment: {actor.get_actor_label()} -> {key}")
                if key in specs:
                    rot = component.get_editor_property("relative_rotation")
                    scale = component.get_editor_property("relative_scale3d")
                    if (max(abs(rot.roll), abs(rot.pitch), abs(rot.yaw)) > .01 or
                            max(abs(v - 1) for v in (scale.x, scale.y, scale.z)) > .001):
                        raise RuntimeError(f"Building transform mismatch: {actor.get_actor_label()}")
            if mesh.get_path_name().startswith(root + "/"):
                if component.get_material(0) != mesh.get_material(0) or (key == "SM_FieldLog") == placed:
                    raise RuntimeError(f"Invalid placement: {key}")
                placements[key] = placements.get(key, 0) + (1 if placed else component.get_instance_count())

    if not bundles or len(bundles) > 1 and len(set(bundles)) == 1:
        raise RuntimeError(f"Invalid harvest variants: {bundles}")
    unreal.log(f"[harvest] {len(bundles)} sheaves, yaw and height factors {bundles}")
    if not all(outcrops.get(k) for k in rocks):
        raise RuntimeError(f"Missing field rock variants: {outcrops}")
    unreal.log(f"[rock] Placements {outcrops}")
    limits = {"SM_FieldWell": (5000, 200), "SM_FieldCrag": (1300, 392), "SM_FieldLog": (800, 240)}
    for key, info in specs.items():
        limits[key] = (info["budget"], info["size"][0] * 100)
    for key, (budget, span) in limits.items():
        mesh = unreal.load_asset(f"{root}/{key}")
        if not mesh or not placements.get(key) or not 0 < mesh.get_num_triangles(0) <= budget:
            raise RuntimeError(f"Invalid field prop: {key}")
        # 상자에는 휴대폰의 그림자만 쓰는 단순한 단계(LOD 1, 2)의 정점도 들어가 3 cm까지 벗어난다.
        shadowed = key in specs or key == "SM_FieldWell"
        slack = 3 if shadowed else 1
        if shadowed and mesh.get_num_lods() != 3:
            raise RuntimeError(f"Missing shadow LODs: {key}")
        box = mesh.get_bounding_box()
        if abs(max(box.max.x - box.min.x, box.max.y - box.min.y) - span) > slack or abs(box.min.z) > (slack if shadowed else 0.1):
            raise RuntimeError(f"Invalid field prop bounds: {key}")
        if key in specs:
            width, depth, height = specs[key]["size"]
            # 언리얼 로컬 X는 깊이, Y는 정면 폭이다. 바닥 중앙을 충돌 상자에 맞춘다.
            actual = (box.min.x, box.max.x, box.min.y, box.max.y, box.max.z)
            expected = (-depth * 50, depth * 50, -width * 50, width * 50, height * 100)
            if any(abs(a - b) > slack for a, b in zip(actual, expected)):
                raise RuntimeError(f"Building bounds mismatch: {key}, {actual} vs {expected}")
        data = mesh.get_editor_property("asset_import_data")
        if data.get_editor_property("normal_import_method") != unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS:
            raise RuntimeError(f"Missing imported tangents: {key}")
        instance = drawn(mesh.get_material(0))
        if not instance or instance.get_editor_property("parent") != (town if key in specs else master):
            raise RuntimeError(f"Invalid field prop parent: {key}")
        for kind in ("BaseColor", "Normal", "ORM"):
            tex = library.get_material_instance_texture_parameter_value(instance, kind)
            if not tex or tex != unreal.load_asset(f"{root}/{key}/{kind}") or tex.get_editor_property("srgb") != (kind == "BaseColor"):
                raise RuntimeError(f"Invalid field prop texture: {key}/{kind}")
            compression = tex.get_editor_property("compression_settings")
            if kind == "Normal" and (compression != unreal.TextureCompressionSettings.TC_NORMALMAP or not tex.get_editor_property("flip_green_channel")):
                raise RuntimeError(f"Invalid field prop normal map: {key}")
            if kind == "ORM" and compression != unreal.TextureCompressionSettings.TC_MASKS:
                raise RuntimeError(f"Invalid field prop ORM: {key}")
    unreal.log(f"[field] Verified {objects} objects and field prop PBR assignments: {placements}")


def check_battles(actors):
    """월드에서 로드한 서브레벨, 지표면과 배치한 소품의 재질과 LOD를 검사한다."""
    expected = {"SM_Battle" + key for key in json.loads((art / "models/field/battle/models.json").read_text())}
    expected.update("SM_Battle" + key for key in json.loads((art / "models/field/reserve/landmarks.json").read_text()))
    root = "/Game/Environment/Battles/"
    contact = unreal.load_asset(root + "MPC_FieldTouch")
    names = {str(v.get_editor_property("parameter_name")) for v in contact.get_editor_property("vector_parameters")} if contact else set()
    if not {"PlayerBrush", "TargetBrush"}.issubset(names):
        raise RuntimeError("Missing brush positions")
    dependencies = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
        root + "M_FieldDetails", unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
    if root + "MPC_FieldTouch" not in {str(ref) for ref in dependencies or []}:
        raise RuntimeError("Missing foliage interaction")
    references = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
        root + "M_BattleGround", unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
    crucible = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
        "/Game/Environment/Tripo/M_Crucible", unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
    if root + "T_FurnaceFlow" not in {str(ref) for ref in crucible or []}:
        raise RuntimeError("Missing crucible flow")
    for key, size in (("T_SurfaceWaves",512), ("T_FurnaceFlow",512), ("T_MarshMirror",1024)):
        tex = unreal.load_asset(root + key)
        if (not tex or root + key not in {str(ref) for ref in references or []}
                or tex.blueprint_get_size_x() != size or tex.blueprint_get_size_y() != size
                or tex.get_editor_property("srgb") or tex.get_editor_property("compression_no_alpha")
                or tex.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_BC7):
            raise RuntimeError(f"Invalid ground map: {key}")
    floors = {f"Battle{i:02}" for i in range(1, 11)}
    found = set()
    rails, carts = [], []
    details = set(floors)
    library = unreal.MaterialEditingLibrary
    editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    editor = editor or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    field = unreal.load_asset(root + "M_FieldDetails")
    fire = unreal.load_asset(root + "M_FieldFire")
    still = unreal.load_asset(root + "MI_FieldStill")
    if (fire.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_ADDITIVE or not fire.get_editor_property("two_sided")
            or still.get_editor_property("parent") != field
            or not library.get_material_instance_static_switch_parameter_value(still, "Still")):
        raise RuntimeError("Invalid detail materials")
    for material, attrs in ((fire, ("WORLD_POSITION_OFFSET", "EMISSIVE_COLOR")),
                            (field, ("WORLD_POSITION_OFFSET", "EMISSIVE_COLOR", "BASE_COLOR", "ROUGHNESS", "METALLIC", "NORMAL"))):
        for attr in attrs:
            if not library.get_material_property_input_node(material, getattr(unreal.MaterialProperty, "MP_" + attr)):
                raise RuntimeError(f"Missing detail channel: {material.get_name()} {attr}")
    for actor in actors:
        level = actor.get_path_name().split(".", 1)[0].split("/")[-1]
        if not level.startswith("Battle"):
            continue
        if actor.get_actor_label() == level + "_Details":
            details.remove(level)
            # 카메라에 걸리는 칸만 그리게 12 m 칸(26번은 불꽃과 불티)으로 나눈 조각들이다(MmoBuildMap의 ShapeBattleDetails). 꽃잎·눈·떠도는 빛은 나눌 때 버린다.
            whole = unreal.load_asset(root + "SM_Detail" + level[-2:])
            parts = actor.get_components_by_class(unreal.StaticMeshComponent)
            meshes = [part.get_editor_property("static_mesh") for part in parts]
            triangles = sum(mesh.get_num_triangles(0) for mesh in meshes)
            if (not 10 < len(parts) <= 26 or not 0 < triangles <= 105000 or triangles > whole.get_num_triangles(0)
                    or any(not mesh.get_name().startswith(f"SM_Detail{level[-2:]}_") for mesh in meshes)):
                raise RuntimeError(f"Invalid detail meshes: {level}, {len(parts)} parts, {triangles} triangles")
            # 고목림의 반딧불이(2)와 불티·화로의 불꽃(3·6·7·9)만 발광 재질로 남는다.
            expected_slots = {"Field", "Flame"} if level in ("Battle02", "Battle03", "Battle06", "Battle07", "Battle09") else {"Field"}
            if level in ("Battle07", "Battle08"):
                expected_slots.add("Ground")
            seen = set()
            for part, mesh in zip(parts, meshes):
                if level in ("Battle01", "Battle02", "Battle04", "Battle05", "Battle08") and editor.get_num_uv_channels(mesh, 0) < 2:
                    raise RuntimeError(f"Missing leaf anchors: {mesh.get_name()}")
                names = [str(slot.get_editor_property("material_slot_name")) for slot in mesh.get_editor_property("static_materials")]
                slots = {names[editor.get_lod_material_slot(mesh, 0, j)] for j in range(mesh.get_num_sections(0))}
                seen |= slots
                # 돌의 면마다 저장한 법선을 다시 계산하면 모서리가 모두 각지게 보인다.
                if level in ("Battle03", "Battle04", "Battle08", "Battle09", "Battle10") and editor.get_lod_build_settings(mesh, 0).get_editor_property("recompute_normals"):
                    raise RuntimeError(f"Recomputed debris normals: {mesh.get_name()}")
                for slot in slots:
                    # 흔들리는 풀이 없는 칸은 바람을 뺀 MI_FieldStill로 그린다.
                    allowed = {"Field": ("M_FieldDetails", "MI_FieldStill"), "Flame": ("M_FieldFire",), "Ground": ("MI_" + level,)}[slot]
                    material = part.get_material(names.index(slot))
                    if not material or material.get_name() not in allowed:
                        raise RuntimeError(f"Invalid detail material: {mesh.get_name()} {slot}")
            if seen != expected_slots:
                raise RuntimeError(f"Invalid detail sections: {level}, {seen}")
            continue
        if actor.get_actor_label() == level + "_Surface":
            volume = actor.get_component_by_class(unreal.PostProcessComponent)
            if not volume or volume.get_editor_property("unbound"):
                raise RuntimeError(f"Missing bounded field grading: {level}")
            floors.remove(level)
            component = actor.get_component_by_class(unreal.StaticMeshComponent)
            folder = f"/Game/Environment/Battles/{level}"
            master = "M_BattleGround"
            # 테두리만 잘라 내는 재질이고 가운데 38 m는 불투명하다(MmoBuildMap의 ShapeBattleSurface).
            center = next((c for c in actor.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == "Core"), None)
            if (not center or center.get_material(0).get_name() != f"MI_{level}_Solid" or drawn(center.get_material(0)) != component.get_material(0)
                    or component.get_editor_property("static_mesh").get_name() != "SM_BattleFrame"
                    or not library.get_material_instance_static_switch_parameter_value(center.get_material(0), "Core")):
                raise RuntimeError(f"Invalid battle floor: {level}")
        elif actor.get_class().get_name() == "MmoMapObject":
            component = actor.get_component_by_class(unreal.StaticMeshComponent)
            mesh = component.get_editor_property("static_mesh")
            key = mesh.get_name()
            if not key.startswith("SM_Battle"):
                continue
            found.add(key)
            counts = [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
            if len(counts) != 4 or not 0 < counts[3] < counts[2] < counts[1] < counts[0]:
                raise RuntimeError(f"Invalid LOD chain: {key} {counts}")
            # 0번 슬롯의 재질이 맞아도 렌더 섹션이 다른 슬롯을 쓰면 실제 게임에서는 보이지 않는다.
            for lod in range(len(counts)):
                slots = [editor.get_lod_material_slot(mesh, lod, j) for j in range(mesh.get_num_sections(lod))]
                if slots != [0]:
                    raise RuntimeError(f"Unexpected battle material slots: {key} LOD{lod} {slots}")
            if key == "SM_BattleRails":
                box = mesh.get_bounding_box()
                if (counts[0] > 2200 or abs(box.max.x-box.min.x-400) > 3.
                        or not 190 < box.max.y-box.min.y <= 200 or abs(box.max.z-19.) > .1):
                    raise RuntimeError(f"Invalid cart track bounds: {box} {counts}")
                rails.append(actor.get_actor_location())
            if key == "SM_BattleFenJetty":
                box = mesh.get_bounding_box()
                # 크기 상자에는 가장 먼 LOD의 몇 cm 어긋난 점도 들어간다.
                if abs(box.min.z + 137.) > 2. or abs(box.max.z - 293.) > 2.:
                    raise RuntimeError(f"Unexpected jetty deck pivot: {box}")
            if key == "SM_BattleOreCart":
                carts.append(actor.get_actor_location())
            folder = f"/Game/Environment/Tripo/{key}"
            master = "M_AstralRelic" if key in ("SM_BattleOrrery", "SM_BattleStarColumn") else "M_BattleProp"
            if key == "SM_BattleCrucible":
                master = "M_Crucible"
            if key in ("SM_BattleCherry", "SM_BattleWillow", "SM_BattleFir"):
                master = "M_" + key.removeprefix("SM_Battle")
                uv = mesh.get_editor_property("static_materials")[0].get_editor_property("uv_channel_data")
                if not uv.get_editor_property("override_densities") or uv.get_editor_property("local_uv_densities")[0]<1500.:
                    raise RuntimeError(f"Lost bark texture density: {key}")
                if counts[0] > {"M_Willow": 54000, "M_Fir": 51000, "M_Cherry": 66000}[master]:
                    raise RuntimeError(f"{key} exceeded geometry budget: {counts}")
            if key == "SM_BattleReef":
                master = "M_TideReef"
            if key == "SM_BattleTideBeacon":
                master = "M_TideBeacon"
            if key in ("SM_BattleWolfGate", "SM_BattleFrostRampart"):
                master = "M_RimeWall"
                if key == "SM_BattleWolfGate":
                    box = mesh.get_bounding_box()
                    if counts[0] > 54000 or not 645. <= box.max.y <= 675.:
                        raise RuntimeError(f"Missing wall joint or excess triangles: {key} {box} {counts}")
            if key in ("SM_BattleOutcrop", "SM_BattleOreCart"):
                master = "M_QuarryWall"
            if key == "SM_BattleKing":
                master = "M_Pharaoh"
                box = mesh.get_bounding_box()
                if not (695. < box.max.z < 705. and -290. < box.min.x < -272. and 318. < box.max.y < 331.):
                    raise RuntimeError("Check the pharaoh brow band against the head dimensions")
            if key == "SM_BattleSunPillar":
                master = "M_SunPillar"
                if not 399. < mesh.get_bounding_box().max.z < 415.:
                    raise RuntimeError("Check the height of the column capital")
            if key == "SM_BattleSmelterWheel":
                master = "M_SmelterDrive"
                if not editor.has_vertex_colors(mesh) or counts[0] > 47390:
                    raise RuntimeError(f"Missing wheel groups or oversized rotor: {key} {counts}")
        else:
            continue
        material = drawn(component.get_material(0))
        parent = material.get_editor_property("parent")
        if master in ("M_SunPillar", "M_SmelterDrive", "M_Pharaoh"):
            for pin, label in (("NORMAL", "Relief"), ("METALLIC", "Highlight"), ("AMBIENT_OCCLUSION", "Cavity"),
                               ("EMISSIVE_COLOR", "Bounce")):
                dest = getattr(unreal.MaterialProperty, "MP_" + pin)
                if str(library.get_material_property_input_node_output_name(parent, dest)) != label:
                    raise RuntimeError(f"Missing {master} output: {label}")
        if master == "M_SmelterDrive":
            if (parent.get_editor_property("tangent_space_normal")
                    or not library.get_material_property_input_node(parent, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)):
                raise RuntimeError("Missing smelter rotation or normal transform")
        if master in ("M_Cherry", "M_Willow", "M_Fir"):
            pigment = library.get_material_instance_texture_parameter_value(material, "BaseColor")
            if (not parent.get_editor_property("two_sided") or not pigment
                    or pigment.get_editor_property("compression_no_alpha")
                    or parent.get_editor_property("shading_model") != (unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE if master == "M_Cherry"
                                                                       else unreal.MaterialShadingModel.MSM_DEFAULT_LIT)):
                raise RuntimeError(f"Missing foliage shading: {master}")
            for pin in ("MP_SUBSURFACE_COLOR", "MP_WORLD_POSITION_OFFSET", "MP_NORMAL", "MP_OPACITY_MASK"):
                if not library.get_material_property_input_node(parent, getattr(unreal.MaterialProperty, pin)):
                    raise RuntimeError(f"Missing {master} input: {pin}")
        if master == "M_TideReef":
            shore = library.get_material_instance_texture_parameter_value(material, "ShoreMask")
            origin = library.get_material_instance_vector_parameter_value(material, "SurfaceOrigin")
            if not shore or shore.get_path_name() != "/Game/Environment/Battles/Battle04/ORM.ORM":
                raise RuntimeError("Missing reef shore mask")
            center = actor.get_actor_location()
            if max(abs(center.x-origin.r), abs(center.y-origin.g)) > 3000.:
                raise RuntimeError("Incorrect reef surface origin")
        if master in ("M_TideBeacon", "M_TideReef"):
            if parent.get_editor_property("tangent_space_normal"):
                raise RuntimeError("Expected world-space coast normals")
            for pin in ("MP_NORMAL", "MP_BASE_COLOR", "MP_AMBIENT_OCCLUSION", "MP_METALLIC", "MP_ROUGHNESS", "MP_EMISSIVE_COLOR"):
                if not library.get_material_property_input_node(parent, getattr(unreal.MaterialProperty, pin)):
                    raise RuntimeError(f"Missing coast channel: {pin}")
        if master == "M_RimeWall":
            gate = library.get_material_instance_scalar_parameter_value(material, "Gatehouse")
            if gate != float(key == "SM_BattleWolfGate") or parent.get_editor_property("tangent_space_normal"):
                raise RuntimeError(f"Incorrect frost wall surface: {key}")
        if master == "M_QuarryWall":
            if library.get_material_instance_scalar_parameter_value(material, "LooseOre") != float(key == "SM_BattleOreCart"):
                raise RuntimeError(f"Incorrect quarry layer: {key}")
            if parent.get_editor_property("tangent_space_normal"):
                raise RuntimeError("Expected world-space quarry normals")
            for pin in ("MP_NORMAL", "MP_BASE_COLOR", "MP_AMBIENT_OCCLUSION", "MP_METALLIC", "MP_ROUGHNESS"):
                if not library.get_material_property_input_node(parent, getattr(unreal.MaterialProperty, pin)):
                    raise RuntimeError(f"Missing quarry channel: {pin}")
        if master == "M_AstralRelic":
            if key == "SM_BattleStarColumn" and not 654. < mesh.get_bounding_box().max.z < 661.:
                raise RuntimeError("Check the height of the star crystal")
            glow = library.get_material_property_input_node(parent, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
            if not isinstance(glow, unreal.MaterialExpressionCustom) or "returnLight" not in glow.get_editor_property("code"):
                raise RuntimeError(f"Missing star crystal highlight: {key}")
            sphere = library.get_material_instance_scalar_parameter_value(material, "Armillary")
            if sphere != float(key == "SM_BattleOrrery"):
                raise RuntimeError(f"Unexpected armillary inlay: {key}")
        if master == "M_BattleGround":
            zones = [k for k in range(1, 10)
                     if library.get_material_instance_static_switch_parameter_value(material, f"Zone{k:02}")]
            if zones != [int(level[-2:])] and not (level == "Battle10" and not zones):
                raise RuntimeError(f"Wrong zone switch: {level} {zones}")
            packed = library.get_material_instance_texture_parameter_value(material, "ORM")
            if not packed or packed.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_BC7:
                raise RuntimeError(f"Unexpected packed surface format: {level}")
            # 섞이는 두 겹은 같은 땅의 색과 표면값이 짝이어야 한다.
            pair = set()
            for side in "AB":
                grain, data = (library.get_material_instance_texture_parameter_value(material, kind + side) for kind in ("Grain", "Data"))
                if (not grain or not data or not grain.get_path_name().startswith("/Game/Environment/Ground/")
                        or data.get_name() != grain.get_name() + "_surface"
                        or not grain.get_editor_property("srgb") or data.get_editor_property("srgb")):
                    raise RuntimeError(f"Wrong ground layer {side} for {level}")
                pair.add(grain.get_name())
            if len(pair) != 2:
                raise RuntimeError(f"Expected two different ground layers: {level}")
        if not library.get_material_property_input_node(parent, unreal.MaterialProperty.MP_EMISSIVE_COLOR):
            raise RuntimeError(f"Missing emissive input: {master}")
        if parent.get_name() != master:
            raise RuntimeError(f"Wrong parent: {folder}")
        for kind in ("BaseColor", "Normal", "ORM"):
            tex = library.get_material_instance_texture_parameter_value(material, kind)
            if not tex or tex.get_path_name() != f"{folder}/{kind}.{kind}" or tex.get_editor_property("srgb") != (kind == "BaseColor"):
                raise RuntimeError(f"Wrong {kind} texture: {folder}")
        for pin in ("BASE_COLOR", "NORMAL", "ROUGHNESS", "METALLIC", "AMBIENT_OCCLUSION", "OPACITY_MASK"):
            if not library.get_material_property_input_node(parent, getattr(unreal.MaterialProperty, "MP_" + pin)):
                raise RuntimeError(f"Missing {pin}: {master}")
    # 본선은 로컬 X 축으로 이어진다. 선로 위에 있는 광차만 바퀴 높이와 중심을 대조한다.
    on_track = 0
    for wheel in carts:
        under = next((p for p in rails if abs(p.x-wheel.x) <= 200 and abs(p.y-wheel.y) < 100), None)
        if under:
            if abs(under.y-wheel.y) > .1 or abs(under.z+19.-wheel.z) > .1:
                raise RuntimeError(f"Misaligned cart at {wheel} on rail {under}")
            on_track += 1
    if len(rails) != 12 or on_track != 2:
        raise RuntimeError(f"Unexpected main line layout: {len(rails)} track sections, {on_track} carts")
    if details:
        raise RuntimeError(f"Missing dressing: {details}")
    if floors or found != expected:
        raise RuntimeError(f"Battle mismatch: {floors}, {found ^ expected}")
    unreal.log(f"[battle] Verified 10 sublevels with animated details, bounded grading, flow, {len(found)} PBR models and LOD chains")


def check_battle_lighting(actors):
    """저장한 구역마다 보조광과 안개, 후처리가 실제 카메라 높이에 있는지 검사한다."""
    mist = [a for a in actors if isinstance(a, unreal.LocalFogVolume)]
    signatures = set()
    for actor in actors:
        zone = actor.get_path_name().split(".", 1)[0].split("/")[-1]
        if not zone.startswith("Battle") or actor.get_actor_label() != zone + "_Surface":
            continue
        center = actor.get_actor_location()
        def nearby(a):
            p = a.get_actor_location()
            return (p.x - center.x)**2 + (p.y - center.y)**2 < 1800**2

        matches = [a for a in mist if nearby(a)]
        if len(matches) != 1:
            raise RuntimeError(f"Expected one fog volume in {zone}, got {len(matches)}")
        fog = matches[0].get_component_by_class(unreal.LocalFogVolumeComponent)
        start = fog.get_editor_property("fog_start_distance")
        if not 0 < start < 3650 or fog.get_editor_property("height_fog_extinction") <= 0:
            raise RuntimeError(f"Invalid battle haze: {zone}")
        # 땅에 깔린 안개는 가장 가까운 시점(18 m)의 발밑에도 남아야 한다.
        if start > 1800:
            raise RuntimeError(f"Unexpected haze distance: {zone} {start}")

        lights = actor.get_components_by_class(unreal.SpotLightComponent)
        if len(lights) != 1 or not lights[0].is_visible() or lights[0].get_editor_property("intensity") <= 0:
            raise RuntimeError(f"Missing fill light: {zone}")
        light = lights[0]
        position = light.get_world_location()
        delta = center - position
        distance = (delta.x**2 + delta.y**2 + delta.z**2)**.5
        axis = light.get_forward_vector()
        if (not 600 < position.z < 3000 or distance >= light.get_editor_property("attenuation_radius")
                or delta.x * axis.x + delta.y * axis.y + delta.z * axis.z < .99 * distance or light.get_editor_property("cast_shadows")):
            raise RuntimeError(f"Unexpected fill direction or shadow cost: {zone}")

        volume = actor.get_component_by_class(unreal.PostProcessComponent)
        box = actor.get_component_by_class(unreal.BoxComponent)
        if (not box or volume.get_attach_parent() != box or not volume.get_editor_property("enabled")
                or volume.get_editor_property("blend_weight") != 1 or box.get_collision_enabled() != unreal.CollisionEnabled.QUERY_ONLY
                or box.get_editor_property("generate_overlap_events")):
            raise RuntimeError(f"Invalid battle volume collision or weight: {zone}")
        bounds = box.get_scaled_box_extent()
        if min(bounds.x, bounds.y) < 3000 or max(bounds.x, bounds.y) + volume.get_editor_property("blend_radius") > 5050 or bounds.z < 5000:
            raise RuntimeError(f"Invalid battle grade bounds: {zone}")
        settings = volume.get_editor_property("settings")
        for name in ("auto_exposure_bias", "white_temp", "color_gamma_shadows", "color_gain_shadows", "color_gain_highlights",
                     "color_saturation", "color_contrast",
                     "scene_fringe_intensity", "ambient_occlusion_intensity", "ambient_occlusion_radius",
                     "local_exposure_highlight_contrast_scale", "local_exposure_shadow_contrast_scale",
                     "local_exposure_detail_strength", "screen_space_reflection_intensity", "motion_blur_amount"):
            if not settings.get_editor_property("override_" + name):
                raise RuntimeError(f"Missing {zone} override: {name}")
        for name in ("vignette_intensity", "bloom_intensity", "bloom_threshold", "bloom_size_scale"):
            if settings.get_editor_property("override_" + name):
                raise RuntimeError(f"Must stay shared by every map: {zone} {name}")
        signatures.add((start, fog.get_editor_property("radial_fog_extinction"), light.get_editor_property("intensity"),
                        settings.get_editor_property("white_temp"), settings.get_editor_property("auto_exposure_bias")))
        unreal.log(f"[mood] {zone}: {start:.0f} cm, {light.get_editor_property('intensity'):.0f} cd, "
                   f"{settings.get_editor_property('white_temp'):.0f} K")
    if len(signatures) != 10:
        raise RuntimeError(f"Expected 10 distinct battle lighting profiles, got {len(signatures)}")



def check_lighting(actors):
    """재생성 뒤 볼륨 중복이나 오버라이드 누락으로 화면 효과가 바뀌는 것을 잡는다."""
    def single(cls):
        found = [actor for actor in actors if isinstance(actor, cls)]
        if len(found) != 1:
            raise RuntimeError(f"Expected one {cls.__name__}, found {len(found)}")
        return found[0]

    for cls in (unreal.DirectionalLight, unreal.SkyLight):
        light = single(cls).light_component
        if not light.is_visible() or light.get_editor_property("intensity") <= 0:
            raise RuntimeError(f"Inactive light: {cls.__name__}")

    sun = single(unreal.DirectionalLight).light_component
    shadow = sun.get_editor_property("light_function_material")
    if (not shadow or shadow.get_name() != "M_SunVeil"
            or shadow.get_editor_property("material_domain") != unreal.MaterialDomain.MD_LIGHT_FUNCTION):
        raise RuntimeError("Missing field cloud shadows")
    if (not sun.get_editor_property("contact_shadow_length_in_ws")
            or sun.get_editor_property("contact_shadow_length") <= 0
            or sun.get_editor_property("contact_shadow_casting_intensity") <= 0):
        raise RuntimeError("Inactive directional contact shadows")
    probes = [actor for actor in actors if actor.get_class().get_name() == "SphereReflectionCapture"]
    mist = [actor for actor in actors if actor.get_class().get_name() == "LocalFogVolume"]
    if len(probes) != 16 or len(mist) != 15:
        raise RuntimeError(f"Unexpected field lighting: {len(probes)} captures, {len(mist)} fog volumes")
    for actor in mist:
        fog = actor.get_component_by_class(unreal.LocalFogVolumeComponent)
        if not fog.is_visible() or fog.get_editor_property("radial_fog_extinction") <= 0:
            raise RuntimeError(f"Inactive fog: {actor.get_actor_label()}")

    volume = single(unreal.PostProcessVolume)
    if not all(volume.get_editor_property(key) for key in ("enabled", "unbound", "blend_weight")):
        raise RuntimeError("Inactive field post process")
    settings = volume.get_editor_property("settings")
    for key in ("bloom_intensity", "bloom_threshold", "bloom_size_scale", "vignette_intensity",
                "scene_fringe_intensity", "color_gain_shadows",
                "color_gamma_midtones", "color_gain_highlights", "color_saturation", "color_contrast",
                "local_exposure_highlight_contrast_scale", "local_exposure_shadow_contrast_scale",
                "ambient_occlusion_intensity", "ambient_occlusion_radius_in_ws", "ambient_occlusion_radius",
                "ambient_occlusion_quality", "ambient_occlusion_power", "ambient_occlusion_bias",
                "ambient_occlusion_fade_distance", "ambient_occlusion_fade_radius"):
        if not settings.get_editor_property("override_" + key):
            raise RuntimeError(f"Missing post process override: {key}")
    if settings.get_editor_property("vignette_type") != unreal.VignetteType.OVAL:
        raise RuntimeError("Expected the oval vignette measured from ROM")
    for key in ("bloom_intensity", "vignette_intensity"):
        if settings.get_editor_property(key) <= 0:
            raise RuntimeError(f"Inactive lens effect: {key}")
    if settings.get_editor_property("scene_fringe_intensity") != 0:
        raise RuntimeError("Expected no chromatic aberration")
    for key in ("local_exposure_highlight_contrast_scale", "local_exposure_shadow_contrast_scale"):
        if not 0 < settings.get_editor_property(key) < 1:
            raise RuntimeError(f"Inactive local exposure: {key}")
    fade = settings.get_editor_property("ambient_occlusion_fade_distance")
    if (not settings.get_editor_property("ambient_occlusion_radius_in_ws")
            or settings.get_editor_property("ambient_occlusion_intensity") <= 0
            or settings.get_editor_property("ambient_occlusion_radius") <= 0
            or fade - settings.get_editor_property("ambient_occlusion_fade_radius") < 3950):
        raise RuntimeError("AO inactive or fading at the field camera distance")
    unreal.log("[lighting] Verified lights, lens, grading, local exposure, AO, contact shadows, 16 probes and 15 fog volumes")


def check_knight():
    """기사 인스턴스에서 광택과 가장자리 반사광 입력까지 확인한다."""
    armor = unreal.load_asset("/Game/Characters/Knight/MI_knight")
    parent = unreal.load_asset("/Game/Characters/M_CharacterPBR")
    if not armor or not parent or armor.get_editor_property("parent") != parent:
        raise RuntimeError("Invalid knight PBR instance")
    for channel in ("BASE_COLOR", "NORMAL", "METALLIC", "ROUGHNESS", "AMBIENT_OCCLUSION", "EMISSIVE_COLOR"):
        prop = getattr(unreal.MaterialProperty, "MP_" + channel)
        if not unreal.MaterialEditingLibrary.get_material_property_input_node(parent, prop):
            raise RuntimeError(f"Missing knight input: {channel}")
    unreal.log("[knight] Verified armor PBR and edge light")


def check_battle_markers():
    """대상 선택과 공격 예고는 조명의 영향을 받지 않는 반투명 평면이다."""
    outline = unreal.load_asset("/Game/Effects/M_TargetOutline")
    if (not outline or outline.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_TRANSLUCENT or not outline.get_editor_property("two_sided")
            or not outline.get_editor_property("used_with_skeletal_mesh")):
        raise RuntimeError("Invalid target outline")
    for name in ("M_TargetSigil", "M_WarningBoundary", "M_WarningProgress", "M_OccludedPlayer", "M_HitFlash"):
        marker = unreal.load_asset("/Game/Effects/" + name)
        if (not marker or marker.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_TRANSLUCENT
                or marker.get_editor_property("shading_model") != unreal.MaterialShadingModel.MSM_UNLIT):
            raise RuntimeError(f"Invalid battle marker: {name}")
        # 경고 원에는 갈라진 금을 넣지 않기로 했다. 흐르는 결 말고 다른 그림이 들어오면 막는다.
        if name.startswith("M_Warning"):
            # get_used_textures는 -nullrhi에서 늘 비어 있어 참조 목록을 읽는다.
            used = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies("/Game/Effects/" + name, unreal.AssetRegistryDependencyOptions())
            extra = {str(u) for u in used or () if str(u).startswith("/Game/")} - {"/Game/Effects/Textures/streaks"}
            if extra:
                raise RuntimeError(f"Unexpected picture in the attack warning {name}: {sorted(extra)}")
        silhouette = name == "M_OccludedPlayer"
        if (marker.get_editor_property("disable_depth_test") != silhouette
                or (silhouette and not marker.get_editor_property("used_with_skeletal_mesh"))):
            raise RuntimeError(f"Invalid battle marker depth settings: {name}")
        if silhouette or name == "M_HitFlash":
            library = unreal.MaterialEditingLibrary
            if (not marker.get_editor_property("used_with_skeletal_mesh")
                    or "Flash" not in map(str, library.get_scalar_parameter_names(marker))
                    or library.get_material_default_scalar_parameter_value(marker, "Flash") != 0.):
                raise RuntimeError(f"Invalid initial hit flash on {name}")
            if not silhouette and ("Frost" not in map(str, library.get_scalar_parameter_names(marker))
                                   or library.get_material_default_scalar_parameter_value(marker, "Frost") != 0.):
                raise RuntimeError(f"Invalid initial frost on {name}")
            mask = library.get_material_property_input_node(marker, unreal.MaterialProperty.MP_OPACITY)
            common = Path(__file__).with_name("HitGleam.ush").read_text(encoding="utf-8").strip()
            if not any(isinstance(node, unreal.MaterialExpressionCustom)
                       and common in node.get_editor_property("code").replace("\r", "")
                       for node in library.get_inputs_for_material_expression(marker, mask)):
                raise RuntimeError(f"Missing shared hit shading on {name}")
        for prop in (unreal.MaterialProperty.MP_EMISSIVE_COLOR, unreal.MaterialProperty.MP_OPACITY):
            if not unreal.MaterialEditingLibrary.get_material_property_input_node(marker, prop):
                raise RuntimeError(f"Missing marker input: {name} {prop}")
    contact = unreal.load_asset("/Game/Effects/M_GroundContact")
    if (not contact or not contact.get_editor_property("used_with_instanced_static_meshes")
            or contact.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_TRANSLUCENT
            or not unreal.MaterialEditingLibrary.get_material_property_input_node(contact, unreal.MaterialProperty.MP_OPACITY)):
        raise RuntimeError("Missing instanced ground contacts")
    print_mat = unreal.load_asset("/Game/Effects/M_PowderStep")
    if (not print_mat or not print_mat.get_editor_property("used_with_instanced_static_meshes")
            or print_mat.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_ALPHA_COMPOSITE
            or not unreal.MaterialEditingLibrary.get_material_property_input_node(print_mat, unreal.MaterialProperty.MP_OPACITY)
            or not unreal.MaterialEditingLibrary.get_material_property_input_node(print_mat, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
            or "GroundMask" not in map(str, unreal.MaterialEditingLibrary.get_texture_parameter_names(print_mat))
            or "SurfaceOrigin" not in map(str, unreal.MaterialEditingLibrary.get_vector_parameter_names(print_mat))):
        raise RuntimeError("Missing compressed snow or sand inputs")
    water = unreal.load_asset("/Game/Effects/M_WaterStep")
    if (not water or not water.get_editor_property("used_with_instanced_static_meshes")
            or water.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_ALPHA_COMPOSITE
            or not unreal.MaterialEditingLibrary.get_material_property_input_node(water, unreal.MaterialProperty.MP_OPACITY)
            or not unreal.MaterialEditingLibrary.get_material_property_input_node(water, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
            or "ShoreMask" not in map(str, unreal.MaterialEditingLibrary.get_texture_parameter_names(water))
            or "SurfaceOrigin" not in map(str, unreal.MaterialEditingLibrary.get_vector_parameter_names(water))):
        raise RuntimeError("Missing water contact inputs")
    unreal.log("[battle] Verified ground contacts, footprints, ripples, selection and attack warning materials")


check_terrain()
check_town_ground()
check_turf()
check_knight()
check_battle_markers()
