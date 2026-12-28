"""캐릭터별 본체와 PBR 세 장을 가져온다. 몬스터는 게임용 동작도 함께 가져온다."""
import json
import os
import sys
from pathlib import Path

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mmo_surface import finish_surface

art = Path(__file__).resolve().parents[2] / "art"
root = "/Game/Characters/Cast"
companions = {"Cat", "Owl", "Spirit"}
townsfolk = ("Merchant", "Keeper", "Guard", "Crafter", "QuestGiver")
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
parent = unreal.load_asset("/Game/Characters/M_CharacterPBR")
manifest = json.loads((art / "models/cast/triangles.json").read_text())
# 예전 마법사 기록은 보관하되 직업별 골격을 덮어쓰지 않는다.
manifest.pop("Mage", None)
trails = json.loads((art / "models/cast/tripo/trails.json").read_text())
weapons = json.loads((art / "models/field/reserve/rig/weapons.json").read_text())


def save(asset):
    if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Save failed: {asset.get_path_name()}")


def bring(path, folder, options=None, asset_type=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(path))
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    paths = task.get_editor_property("imported_object_paths")
    if asset_type:
        paths = [p for p in paths if isinstance(unreal.load_asset(p), asset_type)]
    if len(paths) != 1:
        raise RuntimeError(f"Unexpected output for {path}: {paths}")
    return unreal.load_asset(paths[0])


def outfit(name, folder, source, prefix=""):
    path = f"{folder}/MI_{name}"
    if assets.does_asset_exist(path):
        instance = unreal.load_asset(path)
    else:
        instance = tools.create_asset(f"MI_{name}", folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(instance, parent)
    if name == "Merchant":
        # 깃털과 망토 가장자리는 한 겹이므로 상인 인스턴스에서만 뒷면도 그린다.
        overrides = instance.get_editor_property("base_property_overrides")
        overrides.set_editor_property("override_two_sided", True)
        overrides.set_editor_property("two_sided", True)
        instance.set_editor_property("base_property_overrides", overrides)
    detailed = name in townsfolk or name in coats or name in fine_weapons or name in companions
    surfaces = []
    for key in ("BaseColor", "Normal", "ORM"):
        texture = bring(source / (prefix + key + ".png"), folder)
        texture.set_editor_property("srgb", key == "BaseColor")
        texture.set_editor_property("flip_green_channel", key == "Normal")
        compression = unreal.TextureCompressionSettings
        texture.set_editor_property("compression_settings", compression.TC_NORMALMAP if key == "Normal" else compression.TC_DEFAULT)
        if key == "ORM" and name in REGIONAL:
            # 세 채널의 경계가 서로 다른 곳에서 AO 때문에 금속이나 거칠기까지 변하지 않게 한다.
            texture.set_editor_property("compression_settings", compression.TC_BC7)
        surfaces.append(texture)
        if not detailed or key == "Normal":
            save(texture)
        materials.set_material_instance_texture_parameter_value(instance, key, texture)
        if materials.get_material_instance_texture_parameter_value(instance, key) != texture:
            raise RuntimeError(f"Missing {key} for {name}")
    if detailed:
        finish_surface(save, *surfaces, embroidery=True)
    for parameter, models in surface_switches.items():
        if name in models or materials.get_material_instance_static_switch_parameter_value(instance, parameter):
            materials.set_material_instance_static_switch_parameter_value(instance, parameter, name in models)
    finish(instance, name)
    return instance


def finish(instance, name):
    """텍스처를 다시 굽지 않고 색조와 젤리 분기만 맞춘다."""
    materials.set_material_instance_vector_parameter_value(instance, "Tint", unreal.LinearColor(*tints.get(name, (1., 1., 1.)), 1.))
    if (name == "Slime") != materials.get_material_instance_static_switch_parameter_value(instance, "Jelly"):
        materials.set_material_instance_static_switch_parameter_value(instance, "Jelly", name == "Slime")
    materials.set_material_instance_scalar_parameter_value(instance, "SeamHeat", seams.get(name, 0.))
    materials.set_material_instance_scalar_parameter_value(instance, "Gleam", 1. if name in fine_weapons else 0.)
    materials.update_material_instance(instance)
    save(instance)


def merchant_arms(mesh, apply):
    # 동작 팩의 긴 팔이 새 메시의 어깨 위치와 팔 길이를 덮어쓰지 않게 한다.
    # 회전은 기존 클립을 따르고 양팔의 로컬 이동만 메시의 기준 자세를 사용한다.
    skeleton = mesh.get_editor_property("skeleton")
    names = [str(name) for name in skeleton.get_reference_pose().get_bone_names()]
    tree = skeleton.get_editor_property("bone_tree")
    arms = [f"{bone}_{side}" for side in ("L", "R") for bone in ("Shoulder", "UpperArm", "LowerArm", "Fist")]
    if len(tree) != len(names) or not set(arms).issubset(names):
        raise RuntimeError("Unexpected Merchant skeleton")
    mode = unreal.BoneTranslationRetargetingMode.SKELETON
    changed = False
    for bone in arms:
        index = names.index(bone)
        node = tree[index]
        if node.get_editor_property("translation_retargeting_mode") == mode:
            continue
        if not apply:
            raise RuntimeError(f"Merchant arm retargeting mismatch: {bone}")
        if not changed:
            skeleton.modify()
        node.set_editor_property("translation_retargeting_mode", mode)
        tree[index] = node
        changed = True
    if changed:
        save(skeleton)


def effect_mesh(name, file, material, apply):
    folder = f"{root}/{name}"
    if apply:
        options = unreal.FbxImportUI()
        options.automated_import_should_detect_type = False
        options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        options.import_as_skeletal = False
        options.import_animations = options.import_materials = options.import_textures = False
        data = options.static_mesh_import_data
        data.combine_meshes = True
        data.auto_generate_collision = data.generate_lightmap_u_vs = False
        mesh = bring(art / "characters/cast" / name / (file + ".fbx"), folder, options)
        mesh.set_material(0, material)
        save(mesh)
    mesh = unreal.load_asset(f"{folder}/{file}")
    if not material or not mesh or mesh.get_material(0) != material or not mesh.get_num_vertices(0):
        raise RuntimeError(f"Invalid effect mesh: {file}")
    return mesh


def weapon_trail(name, clip, character_mesh, apply):
    # 원본 FBX를 다시 가져와도 다른 노티파이 트랙과 기존 동작은 유지한다.
    library = unreal.AnimationLibrary
    config = weapons[name] if name in weapons else trails[name]
    track = (config["name"] if name in weapons else manifest[name]["accessory"]) + "Trail"
    folder = f"{root}/{name}"
    material = unreal.load_asset("/Game/Effects/M_ArrowWake" if "projectile" in config else "/Game/Effects/Fx/MI_Fx_smoke_01_Trail")
    mesh = effect_mesh(name, track, material, apply)
    if "projectile" in config:
        # 활에 남던 잔상 트랙을 제거한다. 발사 이후에는 전투 모델이 화살과 잔상을 함께 옮긴다.
        if track in map(str, library.get_animation_notify_track_names(clip)):
            if not apply:
                raise RuntimeError(f"Unexpected bow trail: {track}")
            library.remove_animation_notify_track(clip, track)
            save(clip)
        bow = unreal.load_asset(f"{folder}/MI_{manifest[name]['accessory']}")
        arrow = effect_mesh(name, config["projectile"], bow, apply)
        for part in (arrow, mesh):
            box = part.get_bounding_box()
            unreal.log(f"[cast] {part.get_name()} vertices={part.get_num_vertices(0)} min={box.min} max={box.max}")
            if abs(box.max.x) > .1 or box.min.x > -40 or box.max.y - box.min.y > 35:
                raise RuntimeError(f"Invalid projectile axis or scale: {part.get_name()}")
        check_vertices(name, character_mesh, arrow.get_num_vertices(0) + mesh.get_num_vertices(0))
        return
    # 공격마다 다른 길이의 UV를 M_Fx의 머리가 0~1.3을 이동하는 시간에 맞춘다.
    start = config["start"] / 30
    duration = (config["end"] - config["start"]) * 1.3 / 30
    if not 0 <= start < start + duration <= clip.get_play_length():
        raise RuntimeError(f"Invalid trail interval: {name}")
    if apply:
        if track in map(str, library.get_animation_notify_track_names(clip)):
            library.remove_animation_notify_events_by_track(clip, track)
        else:
            library.add_animation_notify_track(clip, track)
        state = library.add_animation_notify_state_event(clip, track, start, duration, unreal.MmoBladeTrail)
        state.set_editor_property("trail_mesh", mesh)
        state.set_editor_property("trail_color", unreal.LinearColor(*config["color"], 1.0))
        save(clip)
    event, = library.get_animation_notify_events_for_track(clip, track)
    if (abs(library.get_anim_notify_event_trigger_time(event) - start) > .001 or
            abs(library.get_anim_notify_event_duration(event) - duration) > .001):
        raise RuntimeError(f"Invalid {track} timing")
    state = event.get_editor_property("notify_state_class")
    if not isinstance(state, unreal.MmoBladeTrail) or state.get_editor_property("trail_mesh") != mesh:
        raise RuntimeError(f"Invalid {track} binding")
    color = state.get_editor_property("trail_color")
    if any(abs(a - b) > .001 for a, b in zip((color.r, color.g, color.b), config["color"])):
        raise RuntimeError(f"Unexpected trail color: {track}")
    check_vertices(name, character_mesh, mesh.get_num_vertices(0))


def motion_clip(file, folder, skeleton, apply, samples=1):
    path = f"{folder}/{file.stem}"
    if apply:
        options = unreal.FbxImportUI()
        options.set_editor_property("automated_import_should_detect_type", False)
        options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
        options.set_editor_property("import_mesh", False)
        options.set_editor_property("import_animations", True)
        options.set_editor_property("skeleton", skeleton)
        data = options.get_editor_property("anim_sequence_import_data")
        # 빠른 동작은 블렌더에서 구운 시간 간격을 유지한다.
        data.set_editor_property("use_default_sample_rate", samples == 1)
        if samples > 1:
            data.set_editor_property("custom_sample_rate", 30 * samples)
        clip = bring(file, folder, options)
        if clip.get_name() != file.stem:
            raise RuntimeError(f"Unexpected clip: {clip.get_name()}")
        if file.stem.startswith("Slime_Anim_"):
            # 원본 팩과 동일하게 바인드 자세의 루트 스케일(100)을 유지한다.
            clip.get_editor_property("controller").remove_bone_track("Root")
        save(clip)
    clip = unreal.load_asset(path)
    if not clip or clip.get_editor_property("skeleton") != skeleton:
        raise RuntimeError(f"Invalid animation: {path}")
    return clip


# 팩의 동작 대신 새로 만든 피격과 사망(cast/tripo/reaction.py). 해골과 슬라임의 피격은 팩에 없던 클립이다.
reactions = {"Slime": ("Slime_Hit",), "Mushroom": ("HitRecieve",), "Boar": ("Idle_HitReact_Left",), "Wolf": ("Idle_HitReact_Left",),
             "Goblin": ("RecieveHit", "Defeat"), "GoblinArcher": ("RecieveHit", "Defeat"),
             "Orc": ("HitReact", "Death"), "Skeleton": ("Skeleton_Hit", "Skeleton_Death")}


def monster_motion(name, mesh, apply, only=()):
    # 기존 스켈레톤, 블렌드 스페이스와 표현 표가 가리키는 클립만 교체한다.
    source = art / "characters/cast" / name
    folder = f"/Game/Creatures/{name}"
    skeleton = mesh.get_editor_property("skeleton")
    files = list(source.glob("*_Anim_*.fbx"))
    react = {file for file in files if file.stem.endswith(tuple("_" + clip for clip in reactions[name]))}
    if len(files) != 2 + len(reactions[name]) or len(react) != len(reactions[name]):
        raise RuntimeError(f"Expected movement, attack and {reactions[name]} for {name}")
    if only:
        files = [file for file in files if file.stem.endswith(tuple("_" + clip for clip in only))]
        if not files:
            raise RuntimeError(f"No {only} for {name}")
    for file in files:
        if file not in react and not assets.does_asset_exist(f"{folder}/{file.stem}"):
            raise RuntimeError(f"Missing animation target: {file.stem}")
        walk = file.stem.endswith(("_Walk", "_Running"))
        trail = trails.get(name) if not walk and file not in react else None
        clip = motion_clip(file, folder, skeleton, apply, trail["samples"] if trail else 1)
        if trail:
            weapon_trail(name, clip, mesh, apply)
        if apply:
            continue
        # 일반 공격은 0.30초, 걷기와 달리기는 한 주기의 시작과 끝을 확인한다. 사망은 쓰러진 자세로 끝난다.
        options = unreal.AnimPoseEvaluationOptions()
        options.optional_skeletal_mesh = mesh
        options.should_retarget = True
        frames = round(clip.get_play_length() * 30)
        joints = skeleton.get_reference_pose().get_bone_names()
        samples = []
        for i in range(frames + 1):
            pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, i * clip.get_play_length() / frames, options)
            samples.append([pose.get_bone_pose(b, unreal.AnimPoseSpaces.WORLD).translation for b in joints])
        travel = [max((v - start).length() for v, start in zip(row, samples[0])) for row in samples]
        fallen = file in react and "Hit" not in file.stem
        if frames < 10 or max(travel) < 1 or fallen != (travel[-1] > 1) or (not walk and file not in react and travel[9] < 1):
            raise RuntimeError(f"Animation range mismatch: {file.stem} {travel}")
        unreal.log(f"[motion] {name} {file.stem} frames={frames} max={max(travel):.2f} contact={travel[9]:.2f} seam={travel[-1]:.3f}")


def giant_motion(name, mesh, apply, only=(), *, quake_only=False):
    skeleton = mesh.get_editor_property("skeleton")
    folder = f"/Game/Creatures/{name}"
    source = art / "characters/cast" / name
    bones = {str(key) for key in skeleton.get_reference_pose().get_bone_names()}
    limbs = {f"{bone}_{side}" for side in ("L", "R")
             for bone in ("Clavicle", "UpperArm", "Forearm", "Hand", "Thigh", "Shin", "Foot")}
    if not (limbs | {"Pelvis", "Spine", "Skull"}).issubset(bones):
        raise RuntimeError(f"Missing limb joints: {name} {bones}")
    if apply and not quake_only and not only:
        save(skeleton)
    actions = ["Idle", "Walk", "Bite_InPlace", "HitRecieve", "Death"]
    if name == "StoneGiant":
        actions.append("Quake")
    for action in (only or (["Quake"] if quake_only else actions)):
        file, = source.glob(f"*_Anim_MonsterArmature_{action}.fbx")
        clip = motion_clip(file, folder, skeleton, apply, 2 if action == "Quake" else 1)
        if action == "Bite_InPlace":
            weapon_trail(name, clip, mesh, apply)
        if not apply and action in ("Walk", "Bite_InPlace", "Quake"):
            # 실제 메시로 평가해 기존 몸통 전용 클립이 다시 들어온 경우도 찾아낸다.
            opts = unreal.AnimPoseEvaluationOptions()
            opts.optional_skeletal_mesh = mesh
            opts.should_retarget = True
            joints = ("Hand_L", "Hand_R", "Foot_L", "Foot_R")
            frames = round(clip.get_play_length() * 30)
            samples = []
            for i in range(frames + 1):
                pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, clip.get_play_length() * i / frames, opts)
                samples.append([pose.get_bone_pose(key, unreal.AnimPoseSpaces.WORLD).translation for key in joints])
            travel = [[(v - start).length() for v, start in zip(row, samples[0])] for row in samples]
            extent = [max(axis) for axis in zip(*travel)]
            if action == "Quake":
                if frames != 48 or max(extent[2:]) > 1 or max(travel[-1]) > 1:
                    raise RuntimeError(f"Invalid slam cycle: {extent}")
                for j in (0, 1):
                    z = [pose[j].z for pose in samples]
                    if z[16] - z[24] < 140 or z[24] - min(z) > 1.5:
                        raise RuntimeError(f"Invalid slam peak or contact: {j}, {z}")
            elif action == "Walk":
                if min(extent) < 12 or max(travel[-1]) > 1:
                    raise RuntimeError(f"Invalid walk cycle: {name} {extent}")
            else:
                hit = 9 if name == "Troll" else 12
                hands = [1] if name == "Troll" else [0, 1]
                if max(extent[2:]) > 1 or any(travel[hit][j] < 60 for j in hands):
                    raise RuntimeError(f"Invalid impact pose: {name} {extent}")
        unreal.log(f"[motion] {name} {action} {clip.get_play_length():.3f}s")


GIANTS = {"Troll", "StoneGiant"}
STANDARD_MONSTERS = {"Slime", "Mushroom", "Boar", "Goblin", "Wolf", "GoblinArcher", "Orc", "Skeleton"}


def check_vertices(name, mesh, extra=0):
    # 본체와 장비가 한 메시다. UV와 법선 경계에서 분리된 렌더 정점까지 합산한다.
    if name not in STANDARD_MONSTERS and name not in GIANTS and name not in REGIONAL and name not in companions:
        return
    editor = unreal.get_default_object(unreal.SkeletalMeshEditorSubsystem)
    total = editor.get_num_verts(mesh, 0) + extra
    unreal.log(f"[cast] {name} LOD0 vertices including equipment: {total} (trail: {extra})")
    if not 0 < total <= 10000:
        raise RuntimeError(f"Invalid LOD0 vertex count for {name}: {total} (expected 1..10000)")


def distant(mesh, apply):
    """기본 카메라 거리부터 쓰는 LOD 1. 이음새를 잠가야 삼각형을 35%로 줄여도 몸에 틈이 생기지 않는다."""
    editor = unreal.get_default_object(unreal.SkeletalMeshEditorSubsystem)
    path = f"{root}/LOD_Cast"
    if apply:
        plan = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
            "LOD_Cast", root, unreal.SkeletalMeshLODSettings, unreal.DataAssetFactory())
        groups = []
        for size, share in ((1., 1.), (.6, .35)):
            group = unreal.SkeletalMeshLODGroupSettings()
            screen = unreal.PerPlatformFloat()
            screen.set_editor_property("default", size)
            group.set_editor_property("screen_size", screen)
            reduction = group.get_editor_property("reduction_settings")
            reduction.set_editor_property("num_of_triangles_percentage", share)
            reduction.set_editor_property("lock_edges", share < 1)
            group.set_editor_property("reduction_settings", reduction)
            groups.append(group)
        plan.set_editor_property("lod_groups", groups)
        save(plan)
        mesh.set_editor_property("lod_settings", plan)
        if not editor.regenerate_lod(mesh, 2, False, False):
            raise RuntimeError(f"Enable SkeletalReduction to generate the distant mesh of {mesh.get_name()}")
        save(mesh)
    count = [editor.get_num_verts(mesh, i) for i in range(editor.get_lod_count(mesh))]
    if len(count) != 2 or not 0 < count[1] < count[0] * .65 or mesh.get_editor_property("lod_settings") != unreal.load_asset(path):
        raise RuntimeError(f"Missing distant mesh: {mesh.get_name()} {count}")
    unreal.log(f"[cast] {mesh.get_name()} LOD vertices {count}")


def character(name):
    library = f"/Game/Creatures/{name}"
    paths = [p for p in assets.list_assets(library) if p.endswith("_Skeleton") and isinstance(unreal.load_asset(p), unreal.Skeleton)]
    if len(paths) != 1:
        raise RuntimeError(f"Expected one skeleton for {name}: {paths}")
    skeleton = unreal.load_asset(paths[0])
    folder = f"{root}/{name}"
    source = art / "characters/cast" / name
    options = unreal.FbxImportUI()
    options.set_editor_property("import_as_skeletal", True)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    options.set_editor_property("skeleton", skeleton)
    for key in ("import_animations", "import_materials", "import_textures", "create_physics_asset"):
        options.set_editor_property(key, False)
    data = options.get_editor_property("skeletal_mesh_import_data")
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    mesh = bring(source / (name + ".fbx"), folder, options)
    check_vertices(name, mesh)
    slots = list(mesh.get_editor_property("materials"))
    accessory = manifest[name].get("accessory")
    if mesh.get_editor_property("skeleton") != skeleton or len(slots) != (2 if accessory else 1):
        raise RuntimeError(f"Invalid rig or section count for {name}")
    instance = outfit(name, folder, source)
    equipment = outfit(accessory, folder, source, accessory + "_") if accessory else None
    if name in GIANTS:
        giant_motion(name, mesh, True)
    elif name in STANDARD_MONSTERS:
        monster_motion(name, mesh, True)
    for slot in slots:
        key = str(slot.get_editor_property("material_slot_name"))
        material = unreal.load_asset(f"{library}/MI_{name}_Weapon") if key.startswith("Weapon_") else instance
        if accessory and key == accessory:
            material = equipment
        slot.set_editor_property("material_interface", material)
    mesh.set_editor_property("materials", slots)
    distant(mesh, True)
    if name == "Merchant":
        merchant_arms(mesh, apply=True)
    verify(name)


def check_maps(name, folder, instance, prefix=""):
    for parameter, models in surface_switches.items():
        if materials.get_material_instance_static_switch_parameter_value(instance, parameter) != (name in models):
            raise RuntimeError(f"Unexpected {parameter} state: {name}")
    for key in ("BaseColor", "Normal", "ORM"):
        tex = materials.get_material_instance_texture_parameter_value(instance, key)
        if not tex or tex.get_path_name() != f"{folder}/{prefix}{key}.{prefix}{key}" or tex.get_editor_property("srgb") != (key == "BaseColor"):
            raise RuntimeError(f"Invalid {key}: {name}")
        if key == "Normal" and (not tex.get_editor_property("flip_green_channel") or
                                tex.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_NORMALMAP):
            raise RuntimeError(f"Bad tangent normal: {name}")
        if name in REGIONAL and key == "ORM" and tex.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_BC7:
            raise RuntimeError(f"Missing regional ORM compression: {name}")
        if (name in townsfolk or name in coats or name in fine_weapons or name in companions) and key != "Normal":
            if tex.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_BC7:
                raise RuntimeError(f"Missing BC7 for {key}: {name}")
            if name in packed and (key == "ORM" or name not in embers) and tex.get_editor_property("compression_no_alpha"):
                raise RuntimeError(f"Missing {key} alpha: {name}")
            if key == "BaseColor" and tex.get_editor_property("mip_gen_settings") != unreal.TextureMipGenSettings.TMGS_SHARPEN2:
                raise RuntimeError(f"Unexpected diffuse mips: {name}")
            if key == "ORM" and (tex.get_editor_property("composite_texture") != unreal.load_asset(f"{folder}/{prefix}Normal") or
                                 tex.get_editor_property("composite_texture_mode") != unreal.CompositeTextureMode.CTM_NORMAL_ROUGHNESS_TO_GREEN or
                                 abs(tex.get_editor_property("composite_power") - .26) > .001):
                raise RuntimeError(f"Missing roughness composite: {name}")


def verify(name):
    folder = f"{root}/{name}"
    mesh = unreal.load_asset(f"{folder}/{name}")
    instance = unreal.load_asset(f"{folder}/MI_{name}")
    slots = [s.get_editor_property("material_interface") for s in mesh.get_editor_property("materials")]
    check_vertices(name, mesh)
    distant(mesh, False)
    count = manifest[name]
    if name in GIANTS:
        giant_motion(name, mesh, False)
    elif name in STANDARD_MONSTERS:
        monster_motion(name, mesh, False)
    if name == "Merchant":
        merchant_arms(mesh, apply=False)
        overrides = instance.get_editor_property("base_property_overrides")
        if not (overrides.get_editor_property("override_two_sided") and overrides.get_editor_property("two_sided")):
            raise RuntimeError("Merchant feather requires a two-sided material")
    if slots.count(instance) != 1 or any(not m for m in slots) or instance.get_editor_property("parent") != parent:
        raise RuntimeError(f"Invalid PBR material: {name}")
    check_maps(name, folder, instance)
    accessory = count.get("accessory")
    if accessory:
        equipment = unreal.load_asset(f"{folder}/MI_{accessory}")
        if not equipment or slots.count(equipment) != 1 or equipment.get_editor_property("parent") != parent:
            raise RuntimeError(f"Missing {accessory} material")
        if count["equipment"] <= 0:
            raise RuntimeError(f"Missing equipment geometry for {name}")
        check_maps(accessory, folder, equipment, accessory + "_")
    elif count["equipment"] and not any("Weapon" in m.get_name() for m in slots):
        raise RuntimeError(f"Missing equipment: {name}")
    height = mesh.get_bounds().box_extent.z * 2
    unreal.log(f"[cast] {name} height {height:.2f}, skeleton {mesh.get_editor_property('skeleton').get_name()}, PBR verified")


REGIONAL = json.loads((art / "models/field/reserve/rig/cast.json").read_text())
classic = json.loads((art / "models/cast/tripo/finishes.json").read_text())
if not set(classic).issubset(manifest) or set(classic).intersection(REGIONAL):
    raise ValueError("Invalid legacy surface keys")
fine_weapons = {item["name"] for item in weapons.values()}
fine_weapons.update(manifest[name]["accessory"] for name in classic if manifest[name].get("accessory"))
coats = set(classic) | {name for name, meta in REGIONAL.items() if "coat" in meta}
embers = {name for name, meta in REGIONAL.items() if meta.get("ember")}
# 같은 ORM 알파를 쓰는 무늬와 발광 효과는 모델마다 한 가지만 켠다.
surface_switches = {"HideMarkings": {"Troll"}, "SporeCap": {"Mushroom"}, "ForgeEmbers": embers}
# 다른 몬스터보다 밝고 선명하게 구운 색을 덜어 같은 세계의 톤에 맞춘다.
tints = {"Slime": (.62, .66, .58), "Mushroom": (.74, .56, .50), "Cat": (.42, .44, .52),
         "MireOracle": (.60, .84, .52), "GlacierYeti": (.92, .80, .74), "ZenithWarden": (1.02, .92, .66)}
# 판 사이의 틈으로 새는 속불(SeamHeat). 이마등만 켜는 파쇄자는 넣지 않는다.
seams = {"CinderGolem": 1., "SlagMastiff": .8}
packed = set().union(*surface_switches.values())
if not packed.issubset(coats) or len(packed) != sum(map(len,surface_switches.values())):
    raise ValueError("Expected disjoint packed coat maps")


def refresh_regional_orm(name):
    # 기존 본체의 머티리얼과 애니메이션 참조는 유지하고 같은 경로의 묶음 텍스처만 덮어쓴다.
    folder = f"{root}/{name}"
    tex = bring(art / "characters/cast" / name / "ORM.png", folder)
    if tex.get_path_name() != f"{folder}/ORM.ORM":
        raise RuntimeError(f"Unexpected ORM destination: {name}")
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    if name in coats:
        finish_surface(save, unreal.load_asset(folder + "/BaseColor"), unreal.load_asset(folder + "/Normal"), tex, embroidery=True)
    else:
        save(tex)


def regional(name, apply):
    # 동행 모델은 예전 공용 골격과 섞이지 않게 본체와 전용 골격을 함께 저장한다.
    folder = f"{root}/{name}/Familiar" if name in companions else f"{root}/{name}"
    source = art / "characters/cast" / name
    if apply:
        options = unreal.FbxImportUI()
        options.set_editor_property("automated_import_should_detect_type", False)
        options.set_editor_property("import_as_skeletal", True)
        options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        for attr in ("import_animations", "import_materials", "import_textures", "create_physics_asset"):
            options.set_editor_property(attr, False)
        if assets.does_asset_exist(f"{folder}/{name}_Skeleton"):
            options.set_editor_property("skeleton", unreal.load_asset(f"{folder}/{name}_Skeleton"))
        data = options.get_editor_property("skeletal_mesh_import_data")
        data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        mesh = bring(source / (name + ".fbx"), folder, options, unreal.SkeletalMesh)
    else:
        mesh = unreal.load_asset(f"{folder}/{name}")
    check_vertices(name, mesh)
    skeleton = mesh.get_editor_property("skeleton")
    if not skeleton or skeleton.get_name() != name + "_Skeleton":
        raise RuntimeError(f"Unexpected skeleton for {name}")
    bones = list(skeleton.get_reference_pose().get_bone_names())
    if len(bones) < 16:
        raise RuntimeError(f"Incomplete rig: {name}")
    accessory = weapons[name]["name"] if name in weapons else None
    slots = list(mesh.get_editor_property("materials"))
    # 기존 본체를 재임포트할 때 재질 슬롯의 순서가 달라질 수 있다.
    seen = set()
    for slot in slots:
        gear = accessory and str(slot.get_editor_property("material_slot_name")) == accessory
        part = accessory if gear else name
        prefix = accessory + "_" if gear else ""
        if apply:
            slot.set_editor_property("material_interface", outfit(part, folder, source, prefix))
        instance = slot.get_editor_property("material_interface")
        if (part in seen or not instance or instance.get_name() != "MI_" + part or
                instance.get_editor_property("parent") != parent):
            raise RuntimeError(f"Unexpected material: {name} {part}")
        check_maps(part, folder, instance, prefix)
        seen.add(part)
    if name not in seen or (accessory and accessory not in seen):
        raise RuntimeError(f"Incomplete equipment: {name} {seen}")
    # 접힌 날개보다 바깥깃이 44 cm 더 벌어지고, 정령은 공격할 때 앞으로 1.16 m 더 뻗는다.
    margins = {
        "Owl": ((48., 14., 69.), (48., 14., 0.)),
        "Spirit": ((12., 122., 12.), (12., 52., 6.)),
    }
    if name in margins:
        for field, length in zip(("positive_bounds_extension", "negative_bounds_extension"), margins[name]):
            extent = unreal.Vector(*length)
            if apply:
                mesh.set_editor_property(field, extent)
            if (mesh.get_editor_property(field) - extent).length() > .01:
                raise RuntimeError(f"Missing motion bounds: {name} {field}")
    if apply:
        save(skeleton)
        mesh.set_editor_property("materials", slots)
    distant(mesh, apply)
    clips = ("Idle", "Walk") if name in companions and name != "Spirit" else ("Idle", "Walk", "Attack", "Hit", "Death")
    for clip in clips:
        file = source / f"{name}_Anim_Armature_{clip}.fbx"
        motion = motion_clip(file, folder, skeleton, apply)
        if accessory and clip == "Attack":
            weapon_trail(name, motion, mesh, apply)
        if motion.get_play_length() < .3:
            raise RuntimeError(f"Short clip: {file.name}")
        if not apply:
            opts = unreal.AnimPoseEvaluationOptions()
            opts.optional_skeletal_mesh = mesh
            opts.should_retarget = True
            frames = round(motion.get_play_length()*30)
            samples = []
            for frame in sorted({0, frames//4, 9, frames//2, frames}):
                pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(motion, motion.get_play_length()*frame/frames, opts)
                samples.append([pose.get_bone_pose(b, unreal.AnimPoseSpaces.WORLD).translation for b in bones])
            if name in companions:
                poses = [point for sample in samples for point in sample]
                unreal.log(f"[cast] {name} {clip} Y {min(p.y for p in poses):.2f}..{max(p.y for p in poses):.2f} cm")
            travel = [max((v-p).length() for v,p in zip(row,samples[0])) for row in samples]
            if max(travel) < .2 or (clip != "Death" and travel[-1] > 1.0):
                raise RuntimeError(f"Invalid motion: {file.name} {travel}")
            unreal.log(f"[regional] {name} {clip} frames={frames} travel={max(travel):.2f} end={travel[-1]:.2f}")
    unreal.log(f"[regional] Verified {name} skeleton={len(bones)} clips={len(clips)} PBR")


requested = os.environ.get("MMO_CHARACTER")
roles = list(dict.fromkeys(name.strip() for name in requested.split(","))) if requested is not None else list(manifest)
if requested is None:
    roles.extend(REGIONAL)
unknown = set(roles) - manifest.keys() - REGIONAL.keys()
if unknown:
    raise RuntimeError(f"Unknown cast: {unknown}")
surface = os.environ.get("MMO_CAST_SURFACE", "")
if surface:
    # 텍스처만 갱신할 때는 FBX, 골격과 동작을 다시 가져오지 않는다.
    allowed = {"finish": sorted(set(tints) | set(seams) | set(weapons) | set(classic)), "town": townsfolk, "regional": REGIONAL, "coat": sorted(coats), "armament": weapons,
               "distance": roles}.get(surface)
    if not allowed or os.environ.get("MMO_CAST_VERIFY") == "1":
        raise RuntimeError(f"Invalid surface update: {surface}")
    if requested is None:
        roles = list(allowed)
    if not set(roles).issubset(allowed):
        raise RuntimeError(f"Unexpected roles for {surface}: {roles}")
walk_only = os.environ.get("MMO_CAST_WALK_ONLY") == "1"
if walk_only and (surface or not requested or not set(roles).issubset(REGIONAL)
                  or os.environ.get("MMO_CAST_VERIFY") == "1" or os.environ.get("MMO_CAST_MOTION_ONLY") == "1"):
    raise RuntimeError("Walk-only import requires explicit regional monsters")
# 지역 몬스터의 동작만 다시 만들었을 때(rig/retake.py) 가져올 클립. 본체와 재질은 그대로 둔다.
takes = [clip for clip in os.environ.get("MMO_CAST_CLIPS", "").split(",") if clip]
if takes and (walk_only or surface or not requested or not set(roles).issubset(REGIONAL.keys() | STANDARD_MONSTERS | set(GIANTS))):
    raise RuntimeError("Clip-only import requires explicit monsters")
for role in roles:
    if takes:
        mesh = unreal.load_asset(f"{root}/{role}/{role}")
        if role in STANDARD_MONSTERS or role in GIANTS:
            importer = giant_motion if role in GIANTS else monster_motion
            importer(role, mesh, True, takes)
            importer(role, mesh, False)
            continue
        for clip in takes:
            motion = motion_clip(art / "characters/cast" / role / f"{role}_Anim_Armature_{clip}.fbx", f"{root}/{role}", mesh.get_editor_property("skeleton"), True)
            if clip == "Attack" and role in weapons:
                weapon_trail(role, motion, mesh, True)
        regional(role, False)
    elif walk_only:
        folder = f"{root}/{role}"
        mesh = unreal.load_asset(f"{folder}/{role}")
        skeleton = mesh.get_editor_property("skeleton")
        file = art / "characters/cast" / role / f"{role}_Anim_Armature_Walk.fbx"
        motion = motion_clip(file, folder, skeleton, True)
        if abs(motion.get_play_length()*30 - REGIONAL[role]["frames"]) > .01:
            raise RuntimeError(f"Incorrect walk duration: {role}")
        regional(role, False)
    elif surface == "distance":
        distant(unreal.load_asset(f"{root}/{role}/Familiar/{role}" if role in companions else f"{root}/{role}/{role}"), True)
    elif surface == "finish":
        finish(unreal.load_asset(f"{root}/{role}/MI_{role}"), role)
        part = weapons[role]["name"] if role in weapons else manifest.get(role, {}).get("accessory")
        if part:
            finish(unreal.load_asset(f"{root}/{role}/MI_{part}"), part)
    elif surface == "regional":
        refresh_regional_orm(role)
        regional(role, False)
    elif surface == "armament":
        accessory = weapons[role]["name"]
        outfit(accessory, f"{root}/{role}", art / "characters/cast" / role, accessory + "_")
        regional(role, False)
    elif surface == "coat":
        outfit(role, f"{root}/{role}", art / "characters/cast" / role)
        if role in REGIONAL:
            regional(role, False)
        else:
            # 기존 몬스터의 독립 장비에도 본체와 같은 압축·거칠기 설정을 적용한다.
            part = manifest[role].get("accessory")
            if part:
                outfit(part, f"{root}/{role}", art / "characters/cast" / role, part + "_")
            verify(role)
    elif surface == "town":
        finish_surface(save, *(unreal.load_asset(f"{root}/{role}/{key}") for key in ("BaseColor", "Normal", "ORM")), embroidery=True)
        verify(role)
    elif role in REGIONAL or role in companions:
        regional(role, os.environ.get("MMO_CAST_VERIFY") != "1")
    elif os.environ.get("MMO_CAST_VERIFY") == "1":
        verify(role)
    elif os.environ.get("MMO_CAST_QUAKE_ONLY") == "1":
        if roles != ["StoneGiant"]:
            raise RuntimeError("Quake requires MMO_CHARACTER=StoneGiant")
        mesh = unreal.load_asset(f"{root}/{role}/{role}")
        giant_motion(role, mesh, True, quake_only=True)
        verify(role)
    elif os.environ.get("MMO_CAST_MOTION_ONLY") == "1":
        mesh = unreal.load_asset(f"{root}/{role}/{role}")
        if role not in STANDARD_MONSTERS:
            raise RuntimeError(f"Unsupported motion-only import: {role}")
        monster_motion(role, mesh, True)
        verify(role)
    else:
        character(role)
