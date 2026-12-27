# 직업마다 캐릭터(스켈레탈 메시, 스켈레톤, 애니메이션, 텍스처, 머티리얼)를 mmo/art/characters/<직업>.fbx에서 가져온다(backlog 98).
# FBX와 텍스처는 Blender로 내보내 저장소에 둔 것이다(docs/art.md): 기사는 export_knight.py(Blender의 모델과 UAL의 동작, PBR 텍스처),
# 마법사는 export_characters.py(직업별 본체와 동작, PBR 텍스처).
# 다시 돌리면 직업의 폴더를 지우고 새로 만든다. 캐릭터 머티리얼(M_Character, M_CharacterPBR, M_Celestial)은 먼저 create_entity_materials.py로 만든다.
#
#   "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/mmo/client-unreal/PortfolioMmo.uproject" \
#     -EnablePlugins=SkeletalReduction -run=pythonscript -script="$PWD/mmo/client-unreal/Scripts/import_characters.py" -unattended -nosplash -nullrhi
# 대기·달리기 블렌드 스페이스와 애니메이션 블루프린트, 표현 표의 줄은 그 뒤에 에디터 모듈의 MmoCreateCharacterAssets 커맨드렛이 만든다.
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mmo_surface import engrave, finish_surface, portrait_motion

# Android의 BC7 기본은 ASTC 6×6이다(DefaultEngine.ini의 DefaultASTCQualityBySizeHQ). 가장 크게 보이는 직업의 색과 ORM만 4×4로 둔다.
PLAYER_QUALITY = unreal.TextureCompressionQuality.TCQ_HIGHEST
ART = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../art/characters"))
CHARACTER = "/Game/Characters/M_Character"
CHARACTER_PBR = "/Game/Characters/M_CharacterPBR"
EQUIPMENT = "/Game/Characters/M_Celestial"

# 직업의 폴더 이름 → FBX 이름. 메시는 FBX의 이름, 스켈레톤은 <FBX>_Skeleton이 된다.
CLASSES = {"Knight": "knight", "Mage": "mage", "Archer": "archer"}
# 한 직업만 교체할 때 다른 직업의 에셋을 지웠다가 다시 만들지 않는다.
only = os.environ.get("MMO_CHARACTER")
if only:
    CLASSES = {only: CLASSES[only]}
# 에셋을 삭제하는 전체 가져오기와 저장된 PBR의 압축·밉맵만 바꾸는 작업을 구분한다.
mode = os.environ.get("MMO_PLAYER_TEXTURES_ONLY", "0")
if mode not in ("0", "1", "refresh"):
    raise RuntimeError("Expected MMO_PLAYER_TEXTURES_ONLY=0, 1 or refresh")
textures_only = mode != "0"
assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

for path in (CHARACTER, CHARACTER_PBR, EQUIPMENT):
    if unreal.load_asset(path) is None:
        raise RuntimeError(f"{path} is missing. Run create_entity_materials.py first.")


def import_file(path, destination, options=None):
    if not os.path.isfile(path):
        raise RuntimeError(f"{path} is missing. Run export_characters.py first.")
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", destination)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    if options is not None:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    imported = task.get_editor_property("imported_object_paths")
    if not imported:
        raise RuntimeError(f"Nothing was imported from {path}")
    return imported


def save(asset):
    if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def instance(name, folder, parent):
    path = f"{folder}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    created = tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(created, unreal.load_asset(parent))
    return created


def import_texture(path, folder, srgb=True, compression=None, flip_green=False):
    texture = unreal.load_asset(import_file(path, f"{folder}/Textures")[0])
    texture.set_editor_property("srgb", srgb)
    if compression is not None:
        texture.set_editor_property("compression_settings", compression)
    texture.set_editor_property("flip_green_channel", flip_green)
    # Android에서 1024로 줄이지 않는 무리(DefaultDeviceProfiles.ini).
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PROJECT01)
    save(texture)
    return texture


def normal_power(slug):
    # 전신 금속 갑옷은 축소했을 때 문양의 반짝임이 크다.
    return .55 if slug == "knight" else .26


def load_set(slot_name, folder):
    pbr = os.path.join(ART, "textures", f"{slot_name}_basecolor.png")
    color = import_texture(pbr, folder)
    # Blender의 노멀 맵은 OpenGL 방식(초록 = 위)이라 Unreal(DirectX 방식)에 맞게 초록을 뒤집는다.
    normal = import_texture(os.path.join(ART, "textures", f"{slot_name}_normal.png"), folder, False, unreal.TextureCompressionSettings.TC_NORMALMAP, True)
    orm = import_texture(os.path.join(ART, "textures", f"{slot_name}_orm.png"), folder, False, unreal.TextureCompressionSettings.TC_DEFAULT)
    finish_surface(save, color, normal, orm, normal_power=normal_power(slot_name), quality=PLAYER_QUALITY)
    return color, normal, orm


def slot_material(class_name, folder, slot_name):
    """칸 이름이 텍스처의 이름이면 그 텍스처를 끼운 M_Character의 인스턴스, PBR 셋(<칸>_basecolor, _normal, _orm)이 있으면 M_CharacterPBR의
    인스턴스, 무기면 M_Celestial의 인스턴스."""
    pbr = os.path.join(ART, "textures", f"{slot_name}_basecolor.png")
    if slot_name.startswith("Weapon_"):
        # 게임이 무기 칸을 머티리얼 이름(Weapon)으로 찾는다(MmoCharacterLook::ShowWeapon).
        created = instance(f"MI_{class_name}_Weapon", folder, EQUIPMENT)
        engrave(created, class_name)
    elif os.path.isfile(pbr):
        created = instance(f"MI_{slot_name}", folder, CHARACTER_PBR)
        portrait_motion(created, slot_name)
        color, normal, orm = load_set(slot_name, folder)
        for parameter, texture in (("BaseColor", color), ("Normal", normal), ("ORM", orm)):
            # UE 5.8의 설정 함수는 성공해도 false를 돌려주므로 실제 연결을 읽는다.
            materials.set_material_instance_texture_parameter_value(created, parameter, texture)
            if materials.get_material_instance_texture_parameter_value(created, parameter) != texture:
                raise RuntimeError(f"Could not set {parameter} on {created.get_name()}")
    else:
        texture = import_file(os.path.join(ART, "textures", f"{slot_name}.png"), f"{folder}/Textures")[0]
        created = instance(f"MI_{slot_name}", folder, CHARACTER)
        materials.set_material_instance_texture_parameter_value(created, "BaseColor", unreal.load_asset(texture))
    save(created)
    return created


if mode == "refresh":
    for slug in CLASSES.values():
        for kind in ("basecolor", "normal", "orm"):
            name = f"{slug}_{kind}.png"
            if not os.path.isfile(os.path.join(ART, "textures", name)):
                raise RuntimeError(f"Missing player image: {name}")

for class_name, source_name in CLASSES.items():
    if mode == "refresh":
        load_set(source_name, f"/Game/Characters/{class_name}")
        body = unreal.load_asset(f"/Game/Characters/{class_name}/MI_{source_name}")
        portrait_motion(body, source_name)
        save(body)
        unreal.log(f"Refreshed PBR textures for {class_name}")
        continue
    if textures_only:
        prefix = f"/Game/Characters/{class_name}/Textures/{source_name}_"
        finish_surface(save, *(unreal.load_asset(prefix + suffix) for suffix in ("basecolor", "normal", "orm")),
                       normal_power=normal_power(source_name), quality=PLAYER_QUALITY)
        unreal.log(f"Updated PBR mip settings for {class_name}")
        continue
    # 누락된 파일이 있으면 기존 에셋을 바꾸기 전에 중단한다.
    required = [f"{source_name}.fbx"]
    required.extend(f"textures/{source_name}_{kind}.png" for kind in ("basecolor", "normal", "orm"))
    for name in required:
        if not os.path.isfile(os.path.join(ART, name)):
            raise RuntimeError(f"Missing character source: {name}")
    folder = f"/Game/Characters/{class_name}"
    # 늘 새로 가져온다(지난 팩의 메시와 동작이 남지 않게). 블렌드 스페이스와 블루프린트는 커맨드렛이 다시 만든다.
    if assets.does_directory_exist(folder):
        assets.delete_directory(folder)

    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_as_skeletal", True)
    options.set_editor_property("import_animations", True)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("create_physics_asset", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    # FBX는 Blender의 1 단위를 1 cm로 담아(직업마다 키 1) 100배로 가져온다. 메시와 동작에 같은 배수를 주고, 게임의 키는 표현 표의 크기 배수가 맞춘다.
    options.get_editor_property("skeletal_mesh_import_data").set_editor_property("import_uniform_scale", 100.0)
    options.get_editor_property("anim_sequence_import_data").set_editor_property("import_uniform_scale", 100.0)
    if class_name == "Knight":
        # 기본 공격의 양손과 검끝이 키 사이에서 이탈하지 않도록 1/4프레임까지 유지한다.
        animation = options.get_editor_property("anim_sequence_import_data")
        animation.set_editor_property("use_default_sample_rate", False)
        animation.set_editor_property("custom_sample_rate", 120)
    import_file(os.path.join(ART, f"{source_name}.fbx"), folder, options)

    # 기사는 대기와 달리기의 골반 이동, 걷기·기본 공격·스킬·채집의 접지, 두 손의 파지, 죽을 때 바닥에 놓인 검을, 마법사는 스킬의 접지를 보존한다.
    precise = {
        "Knight": ("Idle", "Walk", "Run", "Attack", "Skill", "Bash", "Aegis", "Whirl", "Hamstring", "Fury", "Hit", "Gather", "Death"),
        "Mage": ("Bolt", "Meteor", "Heal", "Frost", "Pyro", "Spirit"),
    }.get(class_name, ())
    for name in precise:
        compression = unreal.load_asset("/Engine/Animation/DefaultRecorderBoneCompression")
        sequence = unreal.load_asset(f"{folder}/{source_name}_Anim_Armature_{name}")
        if not sequence or not compression:
            raise RuntimeError(f"Missing {class_name} {name} or recorder bone compression settings")
        sequence.set_editor_property("compression_error_threshold_scale", 18.0)
        sequence.set_editor_property("bone_compression_settings", compression)
        save(sequence)

    mesh = unreal.load_asset(f"{folder}/{source_name}")
    slots = []
    for slot in mesh.get_editor_property("materials"):
        slot.set_editor_property("material_interface", slot_material(class_name, folder, str(slot.get_editor_property("material_slot_name"))))
        slots.append(slot)
    mesh.modify()
    mesh.set_editor_property("materials", slots)
    # 프로젝트에서 활성화한 에디터 전용 SkeletalReduction으로 중거리와 원거리 메시를 만든다.
    reduction = unreal.SkeletalMeshEditorSubsystem
    if not reduction.regenerate_lod(mesh, 3, False, False) or reduction.get_lod_count(mesh) != 3:
        raise RuntimeError("Enable SkeletalReduction to generate player LODs")
    save(mesh)

# 가져오기 작업은 돌려준 에셋(메시)만 저장하므로, 함께 만든 스켈레톤과 애니메이션을 여기서 저장한다.
if not textures_only and not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(save_map_packages=False, save_content_packages=True):
    raise RuntimeError("Could not save the imported packages")
for class_name, source_name in CLASSES.items():
    if textures_only:
        continue
    folder = f"/Game/Characters/{class_name}"
    mesh = unreal.load_asset(f"{folder}/{source_name}")
    bounds = mesh.get_bounds()
    names = [slot.get_editor_property("material_interface").get_name() for slot in mesh.get_editor_property("materials")]
    clips = sorted(path.rsplit(".", 1)[-1] for path in assets.list_assets(folder) if isinstance(unreal.load_asset(path), unreal.AnimSequence))
    unreal.log_warning(f"[import] {folder}: height {bounds.box_extent.z * 2.0:.1f}, materials {names}, clips {clips}")
