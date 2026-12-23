# 기존 필드의 빛만 갱신하거나 create_content.py가 새로 만든 태양에 같은 라이트 함수를 지정한다.
import unreal


def apply(sun):
    path = "/Game/Materials/M_SunVeil"
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    if assets.does_asset_exist(path):
        mat = unreal.load_asset(path)
        graph.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "M_SunVeil", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    mask = graph.create_material_expression(mat, unreal.MaterialExpressionCustom, -340, 20)
    mask.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    # 물체 높이만큼 태양 방향으로 투영해 한 그림자가 지붕과 인물, 지면을 함께 지나게 한다.
    # 회랑은 상공 200 m의 별도 조명을 쓴다. 하늘과 회랑에는 구름을 넣지 않는다.
    mask.set_editor_property("code", """
float2 M = (WorldPos.xy + WorldPos.z * SunSlope.xy) * .01;
float2 Drift = Seconds * float2(.79, .36);
float2 P = M + Drift;
float Bank = Texture2DSampleLevel(CloudMap,CloudMapSampler,P / 230.,0).r;
float Sheet = Texture2DSampleLevel(CloudMap,CloudMapSampler,(M + Drift*1.13) / 118.,0).g;
float Filament = Texture2DSampleLevel(CloudMap,CloudMapSampler,(M.yx + Drift.yx*.92) / 54.,0).b;
// 좁고 짙은 그림자는 풀밭에서 때가 낀 얼룩으로 보인다. 한 화면에 한두 덩어리만 지나게 넓고 옅게 둔다.
float Cover = smoothstep(.36,.62,Bank * .60 + Sheet * .29 + Filament * .11);
float Light = 1. - .52 * Cover * (1. - smoothstep(12000.,18000.,WorldPos.z));
return Light.xxx;
""")
    noise = graph.create_material_expression(mat, unreal.MaterialExpressionTextureObject, -850, 300)
    texture = unreal.load_asset("/Game/Environment/Ground/noise")
    if not texture or texture.get_editor_property("srgb"):
        raise RuntimeError("Expected linear terrain noise")
    noise.set_editor_property("texture", texture)
    noise.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    ray = sun.get_actor_forward_vector()
    if ray.z >= -.1:
        raise RuntimeError("Expected a downward sun")
    slope = graph.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -850, 80)
    slope.set_editor_property("constant", unreal.LinearColor(-ray.x/ray.z, -ray.y/ray.z, 0., 1.))
    sources = {"WorldPos": graph.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -850, -350),
               "Seconds": graph.create_material_expression(mat, unreal.MaterialExpressionTime, -850, -120),
               "SunSlope": slope, "CloudMap": noise}
    plugs = []
    for name in sources:
        plug = unreal.CustomInput()
        plug.set_editor_property("input_name", name)
        plugs.append(plug)
    mask.set_editor_property("inputs", plugs)
    for name, source in sources.items():
        if not graph.connect_material_expressions(source, "", mask, name):
            raise RuntimeError(f"Missing sun input: {name}")
    if not graph.connect_material_property(mask, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Cannot connect sun modulation")
    graph.recompile_material(mat)
    if not assets.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError("Cannot save sun material")
    light = sun.light_component
    if light.get_editor_property("light_function_material") != mat:
        light.set_editor_property("light_function_material", mat)
    unreal.log(f"Field sun projected along {ray}")


if __name__ == "__main__":
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not levels.load_level("/Game/Maps/Field"):
        raise RuntimeError("Cannot load field")
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    lights = [a for a in actors.get_all_level_actors() if isinstance(a, unreal.DirectionalLight)]
    if len(lights) != 1:
        raise RuntimeError(f"Expected one directional light, got {len(lights)}")
    old = lights[0].light_component.get_editor_property("light_function_material")
    apply(lights[0])
    if old != lights[0].light_component.get_editor_property("light_function_material") and not levels.save_current_level():
        raise RuntimeError("Cannot save field sun")
