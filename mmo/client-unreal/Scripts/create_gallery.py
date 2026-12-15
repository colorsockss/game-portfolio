# 캐릭터 선택 화면 회랑. import_props.py가 만든 공용 아틀라스 머티리얼을 쓴다.
from pathlib import Path

import unreal

folder = "/Game/Characters"
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
material = unreal.load_asset("/Game/Environment/Frontier/M_Frontier")
if not material:
    raise RuntimeError("Run import_props.py before creating the gallery")
path = f"{folder}/Rotunda"
options = unreal.FbxImportUI()
options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
options.set_editor_property("import_as_skeletal", False)
options.set_editor_property("import_materials", False)
options.set_editor_property("import_textures", False)
options.get_editor_property("static_mesh_import_data").set_editor_property("auto_generate_collision", False)
options.get_editor_property("static_mesh_import_data").set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
options.get_editor_property("static_mesh_import_data").set_editor_property("generate_lightmap_u_vs", False)
task = unreal.AssetImportTask()
task.set_editor_property("filename", str(Path(__file__).resolve().parents[2] / "art/environment/Rotunda.fbx"))
task.set_editor_property("destination_path", folder)
task.set_editor_property("options", options)
task.set_editor_property("automated", True)
task.set_editor_property("replace_existing", True)
if assets.does_asset_exist(path) and not assets.delete_asset(path):
    raise RuntimeError("Could not replace gallery")
tools.import_asset_tasks([task])
gallery = unreal.load_asset(path)
if not gallery or not 3190 < gallery.get_bounds().box_extent.x < 3210:
    raise RuntimeError("Invalid gallery scale")
gallery.set_material(0, material)
if not assets.save_loaded_asset(gallery, only_if_is_dirty=False):
    raise RuntimeError("Failed to save gallery")
unreal.log(f"[frontier] {path} {gallery.get_num_triangles(0)} triangles {material.get_name()}")
