"""직업과 마을 NPC, 동물형 몬스터가 공유하는 텍스처 축소 설정과 직업별 무기 재질."""
import unreal


def finish_surface(save, color, normal, orm, *, embroidery=False, normal_power=.26,
                   quality=unreal.TextureCompressionQuality.TCQ_DEFAULT):
    # 거친 자수와 사슬의 법선이 한 픽셀에 섞이면 금속 광택이 튀므로 축소할 때만 거칠기를 보완한다.
    if not color or not normal or not orm:
        raise RuntimeError("Missing character PBR textures")
    if color.get_editor_property("srgb") is False or orm.get_editor_property("srgb") or normal.get_editor_property("srgb"):
        raise RuntimeError(f"Incorrect color space on {color.get_path_name()}")
    if embroidery:
        color.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SHARPEN2)
    for texture in (color, orm):
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        texture.set_editor_property("compression_quality", quality)
    orm.set_editor_property("composite_texture", normal)
    orm.set_editor_property("composite_texture_mode", unreal.CompositeTextureMode.CTM_NORMAL_ROUGHNESS_TO_GREEN)
    orm.set_editor_property("composite_power", normal_power)
    save(color)
    save(orm)


def _color_layer(material, links, parameter, shader, fallback, y):
    lib = unreal.MaterialEditingLibrary
    pigment = lib.create_material_expression(material, unreal.MaterialExpressionCustom, -298, y)
    pins = []
    for name, _, _ in links:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    pigment.set_editor_property("inputs", pins)
    pigment.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pigment.set_editor_property("code", shader)
    for name, src, channel in links:
        if not lib.connect_material_expressions(src, channel, pigment, name):
            raise RuntimeError(f"Could not connect {parameter} input {name}")
    switch = lib.create_material_expression(material, unreal.MaterialExpressionStaticSwitchParameter, -32, y+160)
    switch.set_editor_property("parameter_name", parameter)
    switch.set_editor_property("default_value", False)
    if not (lib.connect_material_expressions(pigment, "", switch, "True")
            and lib.connect_material_expressions(fallback, "", switch, "False")):
        raise RuntimeError(f"Missing {parameter} switch inputs")
    return switch


def connect_blink(material, painted, diffuse, orm):
    """선택 화면에만 시작 시각을 넣는다. 얼굴이 가려진 기사와 다른 개체에서는 노드를 컴파일하지 않는다."""
    lib = unreal.MaterialEditingLibrary
    start = lib.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -623, -1430)
    start.set_editor_property("parameter_name", "BlinkStart")
    start.set_editor_property("use_custom_primitive_data", True)
    start.set_editor_property("primitive_data_index", 4)
    start.set_editor_property("default_value", 0.)
    clock = lib.create_material_expression(material, unreal.MaterialExpressionTime, -623, -1270)
    links = (("Tinted", painted, ""), ("Coverage", diffuse, "A"), ("HeightInEye", orm, "A"),
             ("Epoch", start, ""), ("Seconds", clock, ""))
    # 눈을 감는 시간 72ms, 완전히 감은 시간 74ms, 뜨는 시간 125ms. 속눈썹은 아래로 따라간다.
    return _color_layer(material, links, "Eyelids", """
if (Epoch <= 0. || Seconds < Epoch || Coverage > .993) return Tinted;
float t = fmod(max(0., Seconds - Epoch), 11.73);
t -= t >= 7.42 ? 7.42 : (t >= 4.46 ? 4.46 : 0.);
float down = smoothstep(0., .072, t) * (1. - smoothstep(.146, .271, t));
float lid = .943 * down;
float amount = saturate((1. - Coverage)/.96) * (1. - smoothstep(lid-.068, lid+.105, HeightInEye));
float lash = 1. - smoothstep(.025, .225, abs(HeightInEye-lid+.014));
float3 skin = float3(.394, .212, .145) * (.81 + .21*HeightInEye);
return lerp(Tinted, lerp(skin, float3(.022,.012,.012), lash), amount*smoothstep(.02,.19,down));
""", painted, -1440)


def portrait_motion(instance, slug):
    lib = unreal.MaterialEditingLibrary
    enabled = slug in ("mage", "archer")
    if not instance:
        raise RuntimeError(f"Missing portrait material for {slug}")
    # TSR이 눈을 감을 때 이전 프레임의 홍채를 다시 그리는 것을 줄인다.
    overrides = instance.get_editor_property("base_property_overrides")
    if enabled or overrides.get_editor_property("override_b_has_pixel_animation"):
        overrides.set_editor_property("override_b_has_pixel_animation", enabled)
        overrides.set_editor_property("has_pixel_animation", enabled)
        instance.set_editor_property("base_property_overrides", overrides)
    if enabled != lib.get_material_instance_static_switch_parameter_value(instance, "Eyelids"):
        lib.set_material_instance_static_switch_parameter_value(instance, "Eyelids", enabled)
    if enabled != lib.get_material_instance_static_switch_parameter_value(instance, "Eyelids"):
        raise RuntimeError(f"Could not set portrait motion on {slug}")


def connect_markings(material, color, orm, diffuse):
    """피부와 문양을 함께 저장한 몬스터에만 개체별 색을 적용한다."""
    lib = unreal.MaterialEditingLibrary
    variant = lib.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -592, -539)
    variant.set_editor_property("parameter_name", "HideVariation")
    variant.set_editor_property("use_custom_primitive_data", True)
    variant.set_editor_property("primitive_data_index", 2)
    variant.set_editor_property("default_value", 0.)
    links = (("Tinted", color, ""), ("Pattern", orm, "A"), ("Stripes", diffuse, "A"), ("Variation", variant, ""))

    hide = _color_layer(material, links, "HideMarkings", """
float t = saturate(Variation);
float skin = smoothstep(0., .39, Pattern);
float notch = smoothstep(.47 + t*.12, .84 + t*.13, Pattern) * (1. - smoothstep(.47, .65, t));
float stripe = smoothstep(.16, .78, Stripes) * smoothstep(.27, .48, t);
float ink = max(notch, stripe);
float3 hide = lerp(float3(.51,.56,.59), float3(.99,.82,.72), t);
float3 pigment = lerp(float3(.095,.175,.226), float3(.564,.086,.022), t);
return Tinted * lerp(float3(1.,1.,1.), lerp(hide, pigment, ink), skin);
""", color, -539)
    # 붉은 갓에만 개체별 안료를 입히고 비늘 사이와 아래 테두리를 부분적으로 옅게 만든다.
    return _color_layer(material, links, "SporeCap", """
float t = saturate(Variation);
float3 hue = lerp(float3(1.37,.428,.048), float3(.958,.069,.031), smoothstep(0.,.55,t));
hue = lerp(hue,float3(.501,.018,.045),smoothstep(.47,1.,t));
hue = lerp(hue,float3(1.24,.334,.071),.56*smoothstep(.25,.88,Stripes));
float3 cap = Tinted.r*hue + Tinted*float3(0.,.41,.49);
return lerp(Tinted,cap,smoothstep(.06,.84,Pattern));
""", hide, -920)


def connect_embers(material, edge, orm):
    """용광로 몬스터 둘과 파쇄자의 이마등에 쓰는 정적 분기다. 나머지 재질의 기존 빛 계산을 그대로 둔다."""
    lib = unreal.MaterialEditingLibrary
    def node(cls, x, y):
        return lib.create_material_expression(material, cls, x, y)

    def link(src, channel, target, pin):
        if not lib.connect_material_expressions(src, channel, target, pin):
            raise RuntimeError(f"Could not connect forge input {pin}")

    time = node(unreal.MaterialExpressionTime, -408, 1550)
    center = node(unreal.MaterialExpressionObjectPositionWS, -399, 1720)
    ember = node(unreal.MaterialExpressionCustom, -135, 1415)
    # 판과 판 사이의 틈으로 새는 속불. 이마등만 켜는 파쇄자는 0으로 둔다.
    seam = node(unreal.MaterialExpressionScalarParameter, -399, 1840)
    seam.set_editor_property("parameter_name", "SeamHeat")
    seam.set_editor_property("default_value", 0.)
    links = (("Heat", orm, "A"), ("Glow", edge, ""), ("Seconds", time, ""), ("Center", center, ""), ("Cavity", orm, "R"), ("Seam", seam, ""))
    pins = []
    for name, _, _ in links:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    ember.set_editor_property("inputs", pins)
    ember.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ember.set_editor_property("code", """
float phase = Seconds*2.75+dot(Center.xy,float2(.00127,.00252));
float air = .91+.095*sin(phase)+.043*sin(phase*2.46+Heat*2.);
float t = saturate(max(Heat, Seam*smoothstep(.80,.30,Cavity))*air*1.35);
// 땅이 밝은 맵에서 노출이 내려가면 속불이 주황 페인트로 죽는다. 내려간 만큼 되돌려 어디서든 블룸의 문턱을 넘긴다.
float forge = 3.4*clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6);
float3 coal = lerp(float3(1.86,.078,.006),float3(3.43,1.22,.108),t*t);
return Glow + coal*t*forge;
""")
    for name, src, key in links:
        link(src, key, ember, name)
    enabled = node(unreal.MaterialExpressionStaticSwitchParameter, 97, 931)
    enabled.set_editor_property("parameter_name", "ForgeEmbers")
    enabled.set_editor_property("default_value", False)
    link(ember, "", enabled, "True")
    link(edge, "", enabled, "False")
    if not lib.connect_material_property(enabled, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Missing forge output")


def connect_jelly(material, edge, painted, normal, grazing, orm):
    """슬라임의 비치는 살. 두꺼운 가운데는 짙고 얇은 가장자리와 해를 등진 쪽으로 빛이 새며 겉은 젖어 있다. 정적 분기라 다른 개체의 계산은 늘지 않는다."""
    lib = unreal.MaterialEditingLibrary
    # 고르게 밝은 살은 마른 잎으로 보인다. 카메라를 보는 두꺼운 곳을 제 색으로 한 번 더 물들여 속이 깊어 보이게 한다.
    flesh = _color_layer(material, (("Tinted", painted, ""), ("WorldN", normal, "")), "Jelly", """
float peak = max(Tinted.r, max(Tinted.g, Tinted.b));
float3 hue = Tinted / max(peak, .02);
float thick = smoothstep(.10, .92, saturate(dot(WorldN, -ResolvedView.ViewForward)));
return Tinted * lerp(1.25, .85*hue*hue, thick);
""", painted, 2300)
    if not lib.connect_material_property(flesh, "", unreal.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError("Missing jelly flesh")
    wet = lib.create_material_expression(material, unreal.MaterialExpressionStaticSwitchParameter, -32, 2720)
    wet.set_editor_property("parameter_name", "Jelly")
    wet.set_editor_property("default_value", False)
    gloss = lib.create_material_expression(material, unreal.MaterialExpressionConstant, -298, 2720)
    gloss.set_editor_property("r", .13)
    if not (lib.connect_material_expressions(gloss, "", wet, "True") and lib.connect_material_expressions(orm, "G", wet, "False")
            and lib.connect_material_property(wet, "", unreal.MaterialProperty.MP_ROUGHNESS)):
        raise RuntimeError("Missing jelly gloss")
    links = (("Glow", edge, ""), ("Tinted", painted, ""), ("WorldN", normal, ""), ("Grazing", grazing, ""))
    # 몸을 지난 햇빛은 해(create_content.py의 Sun: 피치 -35, 요 69)의 반대쪽에서 새어 나온다.
    return _color_layer(material, links, "Jelly", """
float peak = max(Tinted.r, max(Tinted.g, Tinted.b));
float3 hue = Tinted / max(peak, .02);
float thin = 1. - smoothstep(.05, .80, saturate(dot(WorldN, -ResolvedView.ViewForward)));
float through = smoothstep(-.10, .90, dot(WorldN, float3(.336,.873,-.355)));
// 등의 청록 알갱이는 속에서 빛나는 핵이다.
float seed = smoothstep(.62, .88, hue.b);
return Glow*.4 + hue*sqrt(peak)*(.022 + .62*thin*thin + .12*through + .30*seed) + float3(.30,.36,.30)*Grazing*.35;
""", edge, 1900)


def connect_spirit(material, edge, painted, grazing):
    """정령의 옷자락에 흐르는 물빛. 색 그림의 청록 자락에만 켜고 어두운 천은 윤곽만 비춘다. 정적 분기라 다른 개체의 계산은 늘지 않는다."""
    lib = unreal.MaterialEditingLibrary
    time = lib.create_material_expression(material, unreal.MaterialExpressionTime, -820, 3100)
    place = lib.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -820, 3200)
    links = (("Glow", edge, ""), ("Tinted", painted, ""), ("Grazing", grazing, ""), ("Seconds", time, ""), ("World", place, ""))
    return _color_layer(material, links, "SpiritGlow", """
float peak = max(Tinted.r, max(Tinted.g, Tinted.b));
float hem = smoothstep(.42, .80, 1. - Tinted.r/max(peak, .01)) * smoothstep(.035, .17, peak);
// 아래에서 위로 오르는 물결. 가는 마루만 희게 타고 골은 짙은 물빛으로 남는다.
float wave = sin(World.z*.115 - Seconds*3.1 + sin(World.x*.07 + World.y*.05 + Seconds*.9)*1.4);
float crest = pow(saturate(.5 + .5*wave), 5.);
// 땅이 밝은 맵에서도 빛으로 보이게 내려간 노출을 되돌린다.
float lift = clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6);
return Glow + lift*(float3(.10,.92,1.75)*hem*(.42 + .9*crest) + float3(1.1,1.7,1.9)*hem*crest*crest + float3(.05,.42,.85)*Grazing*(1. - .6*hem));
""", edge, 3100)


def engrave(instance, class_name):
    """기본 자세의 무기 좌표계를 고른다. 활과 등 뒤 화살통은 한 재질을 공유한다."""
    materials = unreal.MaterialEditingLibrary
    style = {"Knight": 0., "Mage": 1., "Archer": 2.}[class_name]
    materials.set_material_instance_scalar_parameter_value(instance, "Engraving", style)
    materials.update_material_instance(instance)
    if materials.get_material_instance_scalar_parameter_value(instance, "Engraving") != style:
        raise RuntimeError(f"Could not select engraving for {class_name}")
