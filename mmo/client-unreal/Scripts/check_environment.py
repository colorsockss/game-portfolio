"""저장된 게임용 메시와 Blender 삼각형 명세 및 공용 텍스처를 대조한다."""
import json
from pathlib import Path

import unreal

art = Path(__file__).resolve().parents[2] / "art"
stats = json.loads((art / "models/field/triangles.json").read_text())
sources = {p.relative_to(art / "environment").with_suffix("").as_posix()
           for p in (art / "environment").rglob("*.fbx")}
sources.update("entities/" + p.stem for p in (art / "entities").glob("*.fbx"))
if set(stats) != sources:
    raise RuntimeError(f"Source mismatch: {set(stats) ^ sources}")

atlas = "/Game/Environment/Frontier/"
total = 0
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
    total += pair["low"]
    slots = mesh.get_editor_property("static_materials")
    if len(slots) != 1 or not mesh.get_material(0) or not mesh.get_material(0).get_path_name().startswith(atlas):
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
for name in ("M_Frontier", "M_FrontierWind"):
    # NullRHI에서도 셰이더 컴파일 없이 저장한 패키지 참조를 검사한다.
    dependencies = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
        atlas + name, unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
    used = {str(path).split("/")[-1] for path in dependencies or []}
    if not {f"T_Frontier_{k}" for k in ("BaseColor", "Normal", "ORME")}.issubset(used):
        raise RuntimeError(f"Missing textures for {name}: {used}")
unreal.log(f"[frontier] Verified {len(stats)} game meshes, {total} triangles, two PBR materials")


def check_terrain():
    """레벨에 저장된 16개 조각부터 마스크와 셰이더 입력까지 실제 참조를 따라간다."""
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
    if not occlusion or occlusion.get_name() != "T_GroundOcclusion" or occlusion.get_editor_property("srgb"):
        raise RuntimeError("Missing or non-linear ground occlusion")
    for channel in ("BASE_COLOR", "NORMAL", "ROUGHNESS", "AMBIENT_OCCLUSION", "METALLIC"):
        prop = getattr(unreal.MaterialProperty, "MP_" + channel)
        if not library.get_material_property_input_node(parent, prop):
            raise RuntimeError(f"Missing terrain input: {channel}")

    refs = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(
        "/Game/Materials/M_Ground", unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
    packages = {str(path) for path in refs}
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
    if len(chunks) != 16 or any(chunk.get_material(0) != floor for chunk in chunks):
        raise RuntimeError(f"Invalid terrain assignments: {len(chunks)} chunks")
    unreal.log("[ground] Verified 16 terrain meshes, 5 layers, 10 layer textures, ground occlusion, 5 PBR inputs")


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

    limits = {"SM_FieldWell": (5000, 200), "SM_FieldCrag": (1300, 392), "SM_FieldLog": (800, 240)}
    for key, info in specs.items():
        limits[key] = (info["budget"], info["size"][0] * 100)
    for key, (budget, span) in limits.items():
        mesh = unreal.load_asset(f"{root}/{key}")
        if not mesh or not placements.get(key) or not 0 < mesh.get_num_triangles(0) <= budget:
            raise RuntimeError(f"Invalid field prop: {key}")
        box = mesh.get_bounding_box()
        if abs(max(box.max.x - box.min.x, box.max.y - box.min.y) - span) > 1 or abs(box.min.z) > 0.1:
            raise RuntimeError(f"Invalid field prop bounds: {key}")
        if key in specs:
            width, depth, height = specs[key]["size"]
            # 언리얼 로컬 X는 깊이, Y는 정면 폭이다. 바닥 중앙을 충돌 상자에 맞춘다.
            actual = (box.min.x, box.max.x, box.min.y, box.max.y, box.max.z)
            expected = (-depth * 50, depth * 50, -width * 50, width * 50, height * 100)
            if any(abs(a - b) > 1 for a, b in zip(actual, expected)):
                raise RuntimeError(f"Building bounds mismatch: {key}, {actual} vs {expected}")
        data = mesh.get_editor_property("asset_import_data")
        if data.get_editor_property("normal_import_method") != unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS:
            raise RuntimeError(f"Missing imported tangents: {key}")
        instance = mesh.get_material(0)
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
    floors = {f"Battle{i:02}" for i in range(1, 11)}
    found = set()
    details = set(floors)
    library = unreal.MaterialEditingLibrary
    for actor in actors:
        level = actor.get_path_name().split(".", 1)[0].split("/")[-1]
        if not level.startswith("Battle"):
            continue
        if actor.get_actor_label() == level + "_Details":
            details.remove(level)
            mesh = actor.get_component_by_class(unreal.StaticMeshComponent).get_editor_property("static_mesh")
            if mesh.get_name() != "SM_Detail" + level[-2:] or not 0 < mesh.get_num_triangles(0) <= 105000:
                raise RuntimeError(f"Invalid detail mesh: {level}")
            material = mesh.get_material(0)
            for attr in ("MP_WORLD_POSITION_OFFSET", "MP_EMISSIVE_COLOR", "MP_BASE_COLOR"):
                if not library.get_material_property_input_node(material, getattr(unreal.MaterialProperty, attr)):
                    raise RuntimeError(f"Missing detail channel: {level} {attr}")
            continue
        if actor.get_actor_label() == level + "_Surface":
            volume = actor.get_component_by_class(unreal.PostProcessComponent)
            if not volume or volume.get_editor_property("unbound"):
                raise RuntimeError(f"Missing bounded field grading: {level}")
            floors.remove(level)
            component = actor.get_component_by_class(unreal.StaticMeshComponent)
            folder = f"/Game/Environment/Battles/{level}"
            master = "M_BattleGround"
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
            folder = f"/Game/Environment/Tripo/{key}"
            master = "M_BattleProp"
        else:
            continue
        material = component.get_material(0)
        parent = material.get_editor_property("parent")
        if master == "M_BattleGround":
            if library.get_material_instance_scalar_parameter_value(material, "Biome") != int(level[-2:]):
                raise RuntimeError(f"Wrong biome: {level}")
            if library.get_material_instance_scalar_parameter_value(material, "Flow") != float(level in ("Battle04", "Battle06")):
                raise RuntimeError(f"Wrong water setting: {level}")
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
        bounds = actor.get_component_by_class(unreal.BoxComponent).get_scaled_box_extent()
        if min(bounds.x, bounds.y) < 3500 or max(bounds.x, bounds.y) + volume.get_editor_property("blend_radius") > 5050 or bounds.z < 5000:
            raise RuntimeError(f"Invalid battle grade bounds: {zone}")
        settings = volume.get_editor_property("settings")
        for name in ("auto_exposure_bias", "white_temp", "color_gamma_shadows", "color_gain_shadows", "color_gain_highlights",
                     "color_saturation", "color_contrast", "bloom_intensity", "bloom_threshold", "vignette_intensity",
                     "scene_fringe_intensity", "ambient_occlusion_intensity", "ambient_occlusion_radius",
                     "local_exposure_highlight_contrast_scale", "local_exposure_shadow_contrast_scale",
                     "local_exposure_detail_strength", "screen_space_reflection_intensity", "motion_blur_amount"):
            if not settings.get_editor_property("override_" + name):
                raise RuntimeError(f"Missing {zone} override: {name}")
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
    if (not sun.get_editor_property("contact_shadow_length_in_ws")
            or sun.get_editor_property("contact_shadow_length") <= 0
            or sun.get_editor_property("contact_shadow_casting_intensity") <= 0):
        raise RuntimeError("Inactive directional contact shadows")
    probes = [actor for actor in actors if actor.get_class().get_name() == "SphereReflectionCapture"]
    mist = [actor for actor in actors if actor.get_class().get_name() == "LocalFogVolume"]
    if len(probes) != 16 or len(mist) != 14:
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
                "scene_fringe_intensity", "chromatic_aberration_start_offset", "color_gain_shadows",
                "color_gamma_midtones", "color_gain_highlights", "color_saturation", "color_contrast",
                "local_exposure_highlight_contrast_scale", "local_exposure_shadow_contrast_scale",
                "ambient_occlusion_intensity", "ambient_occlusion_radius_in_ws", "ambient_occlusion_radius",
                "ambient_occlusion_quality", "ambient_occlusion_power", "ambient_occlusion_bias",
                "ambient_occlusion_fade_distance", "ambient_occlusion_fade_radius"):
        if not settings.get_editor_property("override_" + key):
            raise RuntimeError(f"Missing post process override: {key}")
    for key in ("bloom_intensity", "vignette_intensity", "scene_fringe_intensity"):
        if settings.get_editor_property(key) <= 0:
            raise RuntimeError(f"Inactive lens effect: {key}")
    if not 0 < settings.get_editor_property("chromatic_aberration_start_offset") < 1:
        raise RuntimeError("Expected chromatic aberration only near screen edges")
    for key in ("local_exposure_highlight_contrast_scale", "local_exposure_shadow_contrast_scale"):
        if not 0 < settings.get_editor_property(key) < 1:
            raise RuntimeError(f"Inactive local exposure: {key}")
    fade = settings.get_editor_property("ambient_occlusion_fade_distance")
    if (not settings.get_editor_property("ambient_occlusion_radius_in_ws")
            or settings.get_editor_property("ambient_occlusion_intensity") <= 0
            or settings.get_editor_property("ambient_occlusion_radius") <= 0
            or fade - settings.get_editor_property("ambient_occlusion_fade_radius") < 3950):
        raise RuntimeError("AO inactive or fading at the field camera distance")
    unreal.log("[lighting] Verified lights, lens, grading, local exposure, AO, contact shadows, 16 probes and 14 fog volumes")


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


check_terrain()
check_knight()
