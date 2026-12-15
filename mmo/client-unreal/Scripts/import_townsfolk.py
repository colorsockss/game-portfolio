"""import_creatures.py가 만든 골격과 애니메이션에 마을 주민용 메시를 연결한다."""
from pathlib import Path

import unreal

sources = Path(__file__).resolve().parents[2] / "art/characters/townsfolk"
folder = "/Game/Creatures/Townsfolk"
material = unreal.load_asset("/Game/Characters/M_Townsfolk")
if not material:
    raise RuntimeError("Run create_entity_materials.py first")

for path in sorted(sources.glob("*.fbx")):
    name = path.stem
    skeletons = [p for p in unreal.EditorAssetLibrary.list_assets(f"/Game/Creatures/{name}") if p.endswith("_Skeleton")]
    if len(skeletons) != 1:
        raise RuntimeError(f"Missing or ambiguous skeleton for {name}")
    skeleton = unreal.load_asset(skeletons[0])
    options = unreal.FbxImportUI()
    options.set_editor_property("import_as_skeletal", True)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    options.set_editor_property("skeleton", skeleton)
    for key in ("import_animations", "import_materials", "import_textures", "create_physics_asset"):
        options.set_editor_property(key, False)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(path))
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    paths = task.get_editor_property("imported_object_paths")
    if len(paths) != 1:
        raise RuntimeError(f"Unexpected assets for {name}: {paths}")
    mesh = unreal.load_asset(paths[0])
    slots = list(mesh.get_editor_property("materials"))
    if mesh.get_editor_property("skeleton") != skeleton or len(slots) != 1 or mesh.get_name() != name:
        raise RuntimeError(f"Invalid mesh for {name}")
    slots[0].set_editor_property("material_interface", material)
    mesh.set_editor_property("materials", slots)
    if mesh.get_editor_property("materials")[0].get_editor_property("material_interface") != material:
        raise RuntimeError(f"Missing outfit material on {name}")
    if not unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False):
        raise RuntimeError(f"Cannot save {name}")
    unreal.log(f"[import] {name} bound to {skeleton.get_name()}")
