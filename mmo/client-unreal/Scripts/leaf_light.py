"""풀과 나무가 쓰는 잎 음영(양면 잎)을 기본 음영으로 옮긴다.

모바일 디퍼드는 기본 음영이 아닌 재질이 화면에 하나라도 있으면 화면 전체의 하늘빛·반사 패스를 무거운 것으로 바꾸고 햇빛 패스를 두 번 그린다.
Galaxy Z Flip5에서 프레임 전체의 3~6%였다(2027-01-01). 잎 음영이 기본 음영과 다른 것을 재질에서 그대로 맞춘다.
 - 뒷면으로 드는 하늘빛: 엔진의 SkyLightDiffuseMobile과 같은 식. 정점에서 구해 발광에 더한다.
 - 뒷면으로 드는 햇빛: 모바일에서는 양을 줄여 두어(재질의 .30) 보이지 않는다. 데스크톱에서만 햇빛을 받는 바탕색에 얹어 그림자를 따르게 한다.
 - AO와 금속성: 모바일의 잎 음영은 담을 자리가 없어 1과 0으로 읽는다. 기본 음영에서도 모바일에서는 그 값을 낸다.
"""
import unreal


def fold_leaf_light(mat):
    library, prop, kinds = unreal.MaterialEditingLibrary, unreal.MaterialProperty, unreal.CustomMaterialOutputType

    def source(target):
        return library.get_material_property_input_node(mat, target), library.get_material_property_input_node_output_name(mat, target)

    def code(text, kind, y, **sources):
        node = library.create_material_expression(mat, unreal.MaterialExpressionCustom, 200, y)
        node.set_editor_property("code", text)
        node.set_editor_property("output_type", kind)
        pins = []
        for name in sources:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        node.set_editor_property("inputs", pins)
        for name, (origin, channel) in sources.items():
            if not library.connect_material_expressions(origin, channel, node, name):
                raise RuntimeError(f"Cannot connect {name} on {mat.get_name()}")
        return node

    skin, normal, base, glow = (source(p) for p in (prop.MP_SUBSURFACE_COLOR, prop.MP_NORMAL, prop.MP_BASE_COLOR, prop.MP_EMISSIVE_COLOR))
    if not (skin[0] and normal[0] and base[0]):
        raise RuntimeError(f"Missing leaf inputs on {mat.get_name()}")
    facing = library.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -400, 2200)
    sky = code("return max(0., GetSkySHDiffuseSimple(-N))*View.SkyLightColor.rgb;", kinds.CMOT_FLOAT3, 2200, N=(facing, ""))
    sky.set_editor_property("include_file_paths", ["/Engine/Private/ReflectionEnvironmentShared.ush"])
    through = library.create_material_expression(mat, unreal.MaterialExpressionVertexInterpolator, 300, 2200)
    if not library.connect_material_expressions(sky, "", through, "VS"):
        raise RuntimeError(f"Cannot interpolate the sky light on {mat.get_name()}")
    inputs = {"Skin": skin, "Sky": (through, "")}
    if glow[0]:
        inputs["Glow"] = glow
    emissive = code(f"return {'Glow + ' if glow[0] else ''}saturate(Skin)*Sky;", kinds.CMOT_FLOAT3, 2350, **inputs)
    lit = code("""
#if FEATURE_LEVEL > FEATURE_LEVEL_ES3_1
float3 L = ResolvedView.DirectionalLightDirection.xyz;
float D = dot(N, L), Away = saturate(dot(Parameters.CameraVector, -L)), Spread = 1.-.64*Away*Away;
return Base + saturate(Skin)*(.36/(Spread*Spread))*saturate((.5-D)/2.25)/max(D, .15);
#else
return Base;
#endif
""", kinds.CMOT_FLOAT3, 2500, Base=base, Skin=skin, N=normal)
    if not (library.connect_material_property(emissive, "", prop.MP_EMISSIVE_COLOR) and library.connect_material_property(lit, "", prop.MP_BASE_COLOR)):
        raise RuntimeError(f"Cannot connect the leaf light on {mat.get_name()}")
    for y, target, fixed in ((2650, prop.MP_AMBIENT_OCCLUSION, 1), (2750, prop.MP_METALLIC, 0)):
        origin = source(target)
        if origin[0]:
            kept = code(f"return FEATURE_LEVEL > FEATURE_LEVEL_ES3_1 ? V : {fixed}.;", kinds.CMOT_FLOAT1, y, V=origin)
            if not library.connect_material_property(kept, "", target):
                raise RuntimeError(f"Cannot connect {target} on {mat.get_name()}")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
