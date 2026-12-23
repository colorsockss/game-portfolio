"""버드나무와 전나무의 줄기를 언리얼의 메시 축소로 반으로 줄인다.

잎 덩어리에 구멍이 수천 개 뚫려 있어 구멍을 지키는 블렌더의 축소로는 뿌리가 뭉개진다. 언리얼은 구멍을 합치며 줄인다.
bake.py -- --core Willow Fir 다음에 실행하고, 이어서 bake.py -- Willow Fir로 굽는다. 에셋은 저장하지 않는다.

  UnrealEditor-Cmd <uproject> -run=pythonscript -script=reduce_core.py -unattended -nosplash -nullrhi
"""
from pathlib import Path

import unreal

PROPS = Path(__file__).resolve().parents[3] / "field_props"


def configured(obj, **values):
    for key, value in values.items():
        obj.set_editor_property(key, value)
    return obj


for key in ("Willow", "Fir"):
    folder = PROPS / f"SM_Battle{key}" / "high"
    options = configured(unreal.FbxImportUI(), import_mesh=True, import_textures=False, import_materials=False,
                         import_as_skeletal=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH)
    options.get_editor_property("static_mesh_import_data").set_editor_property("auto_generate_collision", False)
    task = configured(unreal.AssetImportTask(), filename=str(folder / "Core.fbx"), destination_path="/Game/Reduced",
                      destination_name=key, automated=True, replace_existing=True, save=False, options=options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = unreal.load_asset(task.get_editor_property("imported_object_paths")[0])
    before = mesh.get_num_triangles(0)
    half = configured(unreal.StaticMeshReductionSettings(), percent_triangles=.5, screen_size=1.)
    editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    (editor or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)).set_lods(
        mesh, configured(unreal.StaticMeshReductionOptions(), auto_compute_lod_screen_size=False, reduction_settings=[half]))
    task = configured(unreal.AssetExportTask(), object=mesh, filename=str(folder / "Core.obj"), automated=True, prompt=False,
                      replace_identical=True)
    if not unreal.Exporter.run_asset_export_task(task):
        raise RuntimeError(f"Failed to export {key}")
    # 내보내기가 함께 쓰는 라이트맵 UV와 내부 노멀 파일은 쓰지 않는다.
    for extra in folder.glob("Core_*.obj"):
        extra.unlink()
    unreal.log(f"[review] {key} core: {before} -> {mesh.get_num_triangles(0)}")
