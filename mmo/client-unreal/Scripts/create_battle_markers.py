"""대상과 공격 예고에 쓰는 반투명 평면 및 내 캐릭터의 가려진 부분을 표시하는 재질을 만든다."""
import os
from pathlib import Path

import unreal

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
factory = unreal.AssetToolsHelpers.get_asset_tools()


def marker_material(name):
    path = '/Game/Effects/' + name
    if assets.does_asset_exist(path):
        mat = unreal.load_asset(path)
        materials.delete_all_material_expressions(mat)
    else:
        mat = factory.create_asset(name, '/Game/Effects', unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided', False)
    return mat, path


def build(name, code, *, warning=False):
    if "1" in (os.environ.get("MMO_COVER_ONLY"), os.environ.get("MMO_OUTLINE_ONLY"), os.environ.get("MMO_AURA_ONLY"), os.environ.get("MMO_NUMBER_ONLY")):
        return
    mat, path = marker_material(name)
    uv = materials.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -720, 0)
    surface = materials.create_material_expression(mat, unreal.MaterialExpressionCustom, -480, 0)
    surface.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    surface.set_editor_property('code', """
float2 p = 2.0 * Coord - 1.0;
float r = length(p);
float w = clamp(fwidth(r) * .60, .002, .06);
""" + code)
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', 'Coord')
    pins = [pin]
    if warning:
        # 바깥 경계는 고정하고 열기가 번진 거리만 서버의 진행률로 올린다.
        progress = materials.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -720, 210)
        progress.set_editor_property("parameter_name", "WarningProgress")
        progress.set_editor_property("use_custom_primitive_data", True)
        progress.set_editor_property("primitive_data_index", 0)
        clock = unreal.CustomInput()
        clock.set_editor_property("input_name", "Countdown")
        pins.append(clock)
        picture = unreal.CustomInput()
        picture.set_editor_property("input_name", "Streaks")
        pins.append(picture)
    surface.set_editor_property('inputs', pins)
    if warning:
        picture = materials.create_material_expression(mat, unreal.MaterialExpressionTextureObject, -720, 330)
        picture.set_editor_property("texture", unreal.load_asset("/Game/Effects/Textures/streaks"))
        if not materials.connect_material_expressions(picture, "", surface, "Streaks"):
            raise RuntimeError("Missing warning texture")
    if warning and not materials.connect_material_expressions(progress, "", surface, "Countdown"):
        raise RuntimeError("Missing attack timing input")
    if not materials.connect_material_expressions(uv, '', surface, 'Coord'):
        raise RuntimeError('Missing marker UV')
    save_marker(mat, surface, path)


def save_marker(mat, surface, path):
    for i, prop in enumerate((unreal.MaterialProperty.MP_EMISSIVE_COLOR, unreal.MaterialProperty.MP_OPACITY)):
        mask = materials.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -230, i * 190)
        for k in 'rgba':
            mask.set_editor_property(k, (k == 'a') == (i == 1))
        if not (materials.connect_material_expressions(surface, '', mask, '') and
                materials.connect_material_property(mask, '', prop)):
            raise RuntimeError(f'Invalid marker channel {prop}')
    materials.recompile_material(mat)
    if not assets.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError(f'Failed to save {path}')


def player_silhouette():
    """가려진 곳에만 깊이 차로 외곽선을 그리고 피격 중에도 유지한다."""
    gleam = Path(__file__).with_name("HitGleam.ush").read_text(encoding="utf-8")
    name = 'M_OccludedPlayer'
    mat, path = marker_material(name)
    mat.set_editor_property('disable_depth_test', True)
    mat.set_editor_property('used_with_skeletal_mesh', True)
    surface = materials.create_material_expression(mat, unreal.MaterialExpressionCustom, -460, 0)
    surface.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    surface.set_editor_property('code', """
#if SHADING_PATH_MOBILE
// 휴대폰에서는 내 몸의 깊이를 따로 그리지 않는다. 팔이나 망토가 제 몸에 가린 것과 헷갈리지 않게 몸 두께보다 멀리 앞에 있는 것에 가렸을 때만 그린다.
float gap = FragmentDepth - MainDepth;
float hidden = smoothstep(80.,122.,gap);
float front = max(hidden, 1.-smoothstep(2.,7.,gap));
#else
float front = 1. - smoothstep(1.15,3.65,abs(FragmentDepth - BodyDepth.r));
float hidden = smoothstep(14.,34.,BodyDepth.r - MainDepth);
#endif
float mask = front*hidden;
if (front <= .002 || (mask <= .002 && Flash <= .001 && Glow.a <= .001)) return float4(0.,0.,0.,0.);
""" + gleam + """
// 스킬을 받은 몸이 그 색으로 달아올랐다가 식는 빛. M_HitFlash와 같은 식이다.
float ember = saturate(Glow.a*(.16+1.5*rim)), whole = ember+intensity*(1.-ember);
gleam = (gleam*intensity*(1.-ember)+Glow.rgb*(.55+1.9*rim*Glow.a)*ember)/max(whole,.001); intensity = whole;
float lit = front*intensity*(1.-hidden);
if (mask <= .002) return float4(gleam,lit);
float edge = 0.;
#if !SCENE_TEXTURES_DISABLED && !SHADING_PATH_MOBILE
    float2 uv = GetDefaultSceneTextureUV(Parameters, PPI_CustomDepth);
    float2 pixel = GetSceneTextureBufferSize(PPI_CustomDepth).zw;
    pixel *= (pixel.y < .0011 ? 2. : 1.);
    float2 dx = float2(pixel.x,0.), dy = float2(0.,pixel.y);
    float4 depth = float4(
        SceneTextureLookup(Parameters,ClampSceneTextureUV(uv+dx,PPI_CustomDepth),PPI_CustomDepth,false).r,
        SceneTextureLookup(Parameters,ClampSceneTextureUV(uv-dx,PPI_CustomDepth),PPI_CustomDepth,false).r,
        SceneTextureLookup(Parameters,ClampSceneTextureUV(uv+dy,PPI_CustomDepth),PPI_CustomDepth,false).r,
        SceneTextureLookup(Parameters,ClampSceneTextureUV(uv-dy,PPI_CustomDepth),PPI_CustomDepth,false).r);
    // 몸 밖과 맞닿은 테두리만 그린다. 망토와 팔의 깊이 차까지 그으면 몸 안쪽이 낙서처럼 어지럽다.
    float4 relief = smoothstep(180.,420.,depth-BodyDepth.r);
    edge = saturate(dot(relief,float4(.9,.9,.9,.9)));
#elif SHADING_PATH_MOBILE
    // 이웃한 화소의 깊이가 없으므로 카메라를 비껴 보는 면을 테두리로 삼는다.
    edge = smoothstep(.36,.78,rim); // 넓게 켜면 옷 주름마다 금줄이 그어져 낙서가 된다.
#endif
float band = max(edge,.30*rim);
float3 shade = lerp(float3(.37,.163,.048),float3(2.86,1.81,.653),band);
// 가려진 부분은 실루엣을 유지하고 테두리와 내부만 따뜻하게 밝힌다.
float pulse = saturate(Flash*5.);
// 안쪽까지 함께 켜면 앞에 선 몬스터에 크림색 종이를 오려 붙인 것처럼 보인다. 맞는 순간에는 테두리만 번쩍인다.
shade += float3(1.48,.67,.201)*pulse*1.5*band*band;
float body = .24;
#if SHADING_PATH_MOBILE
// 속을 밝게 칠하면 살빛 몬스터 위에서 오려 붙인 크림색 종이가 된다. 속은 그늘로 비치고 테두리가 사람의 형태를 그린다.
body = .70; shade = lerp(shade,float3(.010,.014,.030),1.-edge); // 갈색 몸 위에서도 읽히게 바탕은 남색으로 식힌다.
#endif
float veil = mask*(body+(.917-body)*band);
float alpha = saturate(veil+lit);
return float4((veil*shade+lit*gleam)/max(.001,alpha),alpha);
""")
    links = {
        'Flash': unreal.MaterialExpressionScalarParameter,
        'Glow': unreal.MaterialExpressionVectorParameter,
        'FragmentDepth': unreal.MaterialExpressionPixelDepth,
        'BodyDepth': unreal.MaterialExpressionSceneTexture,
        'MainDepth': unreal.MaterialExpressionSceneDepth,
        'N': unreal.MaterialExpressionVertexNormalWS,
        'V': unreal.MaterialExpressionCameraVectorWS,
    }
    pins = []
    for label in links:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', label)
        pins.append(pin)
    surface.set_editor_property('inputs', pins)
    for j, (label, cls) in enumerate(links.items()):
        part = materials.create_material_expression(mat, cls, -790, (j-2)*200)
        if label == 'Flash':
            part.set_editor_property('parameter_name', label)
            part.set_editor_property('default_value', 0.0)
        if label == 'Glow':
            part.set_editor_property('parameter_name', label)
            part.set_editor_property('default_value', unreal.LinearColor(0., 0., 0., 0.))
            color, part = part, materials.create_material_expression(mat, unreal.MaterialExpressionAppendVector, -620, (j-2)*200)
            if not (materials.connect_material_expressions(color, '', part, 'A')
                    and materials.connect_material_expressions(color, 'A', part, 'B')):
                raise RuntimeError('Missing player glow')
        if label == 'BodyDepth':
            part.set_editor_property('scene_texture_id', unreal.SceneTextureId.PPI_CUSTOM_DEPTH)
            desktop, part = part, materials.create_material_expression(mat, unreal.MaterialExpressionFeatureLevelSwitch, -620, (j-2)*200)
            none = materials.create_material_expression(mat, unreal.MaterialExpressionConstant4Vector, -790, (j-2)*200+90)
            if not (materials.connect_material_expressions(desktop, '', part, 'Default')
                    and materials.connect_material_expressions(none, '', part, 'ES3_1')):
                raise RuntimeError('Missing player depth switch')
        if not materials.connect_material_expressions(part, '', surface, label):
            raise RuntimeError(f'Missing player depth input {label}')
    save_marker(mat, surface, path)


def ground_contact():
    """발이 높아지거나 화면에서 사라질수록 접촉 그림자도 흐려진다."""
    mat, path = marker_material("M_GroundContact")
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    uv = materials.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -960, 0)
    strength = materials.create_material_expression(mat, unreal.MaterialExpressionPerInstanceCustomData, -960, 250)
    strength.set_editor_property("data_index", 0)
    fade = materials.create_material_expression(mat, unreal.MaterialExpressionVertexInterpolator, -720, 240)
    surface = materials.create_material_expression(mat, unreal.MaterialExpressionCustom, -460, 0)
    surface.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    surface.set_editor_property("code", """
float2 p = UV * 2. - 1.;
float radial = saturate(1. - dot(p,p));
float core = radial*radial;
return float4(.006,.004,.009, Weight*core*lerp(.36,1.,core));
""")
    pins = [unreal.CustomInput(), unreal.CustomInput()]
    for pin, name in zip(pins, ("UV", "Weight")):
        pin.set_editor_property("input_name", name)
    surface.set_editor_property("inputs", pins)
    if not (materials.connect_material_expressions(strength, "", fade, "")
            and materials.connect_material_expressions(fade, "", surface, "Weight")
            and materials.connect_material_expressions(uv, "", surface, "UV")):
        raise RuntimeError("Missing contact inputs")
    save_marker(mat, surface, path)


def target_outline():
    """고른 대상의 몸을 한 번 더 그려 두르는 윤곽선. 법선 쪽으로 부풀린 몸의 뒷면만 남기므로 화면 전체를 읽지 않는다."""
    mat, path = marker_material("M_TargetOutline")
    for name, value in (("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT), ("two_sided", True), ("used_with_skeletal_mesh", True)):
        mat.set_editor_property(name, value)

    def custom(code, prop, kind, y, **links):
        node = materials.create_material_expression(mat, unreal.MaterialExpressionCustom, -400, y)
        node.set_editor_property("output_type", kind)
        node.set_editor_property("code", code)
        pins = []
        for label in links:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", label)
            pins.append(pin)
        node.set_editor_property("inputs", pins)
        for i, (label, cls) in enumerate(links.items()):
            part = materials.create_material_expression(mat, cls, -720, y + i * 110)
            if not materials.connect_material_expressions(part, "", node, label):
                raise RuntimeError(f"Missing outline input {label}")
        if not materials.connect_material_property(node, "", prop):
            raise RuntimeError(f"Invalid outline channel {prop}")

    outputs, kinds = unreal.MaterialProperty, unreal.CustomMaterialOutputType
    # 자동 노출이 어두워진 밝은 맵에서도 같은 붉은빛이다.
    custom("return half3(.80,.008,.010)*clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6);", outputs.MP_EMISSIVE_COLOR, kinds.CMOT_FLOAT3, 0)
    # 뒷면만 남긴다. 부풀린 껍질의 끝(법선이 시선과 직각)으로 갈수록 옅게 해, 잘린 화소가 계단으로 서지 않게 한다. 이 화면에는 다중 표본이 없다.
    custom("return Side < 0. ? .96*smoothstep(.02,.20,abs(dot(normalize(N),V))) : 0.;", outputs.MP_OPACITY, kinds.CMOT_FLOAT1, 200,
           Side=unreal.MaterialExpressionTwoSidedSign, N=unreal.MaterialExpressionVertexNormalWS, V=unreal.MaterialExpressionCameraVectorWS)
    # 가까이서나 멀리서나 화면 높이의 0.23%쯤 되는 굵기다. 더 굵으면 번지는 붉은빛이 작은 몬스터의 몸빛까지 덮는다. 몸 뒤로 밀어 겹친 팔과 옷의 선이 몸 안에 그어지지 않는다.
    custom("return N*clamp(length(At-Eye)*.0045/ResolvedView.ViewToClip[1][1], .3, 4.) + normalize(At-Eye)*30.;", outputs.MP_WORLD_POSITION_OFFSET, kinds.CMOT_FLOAT3, 400,
           N=unreal.MaterialExpressionVertexNormalWS, At=unreal.MaterialExpressionWorldPosition, Eye=unreal.MaterialExpressionCameraPositionWS)
    materials.recompile_material(mat)
    if not assets.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError(f"Failed to save {path}")


def weapon_aura():
    """강화한 무기에 덧씌우는 빛. 무기의 재질 칸만 법선 쪽으로 조금 부풀려 한 번 더 그린다. 결이 날을 따라 흐른다."""
    mat, path = marker_material("M_WeaponAura")
    for name, value in (("blend_mode", unreal.BlendMode.BLEND_ADDITIVE), ("used_with_skeletal_mesh", True)):
        mat.set_editor_property(name, value)
    # 가만히 들고 있는 자세의 위치라, 뛰거나 휘둘러도 결이 무기 위에서 미끄러지지 않는다.
    rest = materials.create_material_expression(mat, unreal.MaterialExpressionPreSkinnedPosition, -1000, 0)
    place = materials.create_material_expression(mat, unreal.MaterialExpressionVertexInterpolator, -800, 0)
    parts = {"P": place}
    for y, (label, cls) in enumerate((("N", unreal.MaterialExpressionVertexNormalWS), ("V", unreal.MaterialExpressionCameraVectorWS),
                                      ("Seconds", unreal.MaterialExpressionTime), ("Light", unreal.MaterialExpressionVectorParameter), ("Power", unreal.MaterialExpressionScalarParameter),
                                      ("Grip", unreal.MaterialExpressionVectorParameter), ("Spine", unreal.MaterialExpressionVectorParameter))):
        parts[label] = materials.create_material_expression(mat, cls, -800, 150 + y * 130)
    for y, (label, cls) in enumerate((("At", unreal.MaterialExpressionWorldPosition), ("Eye", unreal.MaterialExpressionCameraPositionWS), ("Depth", unreal.MaterialExpressionPixelDepth))):
        parts[label] = materials.create_material_expression(mat, cls, -1000, 150 + y * 130)
    parts["Light"].set_editor_property("parameter_name", "Light")
    parts["Power"].set_editor_property("parameter_name", "Power")
    # 손잡이의 자리(가만히 든 자세). 손과 손잡이는 빛나지 않는다.
    parts["Grip"].set_editor_property("parameter_name", "Grip")
    # 등의 자리. 화살통은 활과 같은 재질 칸이라 손보다 등에 가까운 곳을 뺀다.
    parts["Spine"].set_editor_property("parameter_name", "Spine")

    def custom(code, prop, y, labels):
        node = materials.create_material_expression(mat, unreal.MaterialExpressionCustom, -400, y)
        node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        node.set_editor_property("code", code)
        pins = []
        for label in labels:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", label)
            pins.append(pin)
        node.set_editor_property("inputs", pins)
        if not (all(materials.connect_material_expressions(parts[label], "", node, label) for label in labels)
                and materials.connect_material_property(node, "", prop)):
            raise RuntimeError(f"Invalid aura channel {prop}")

    if not materials.connect_material_expressions(rest, "", place, ""):
        raise RuntimeError("Missing aura position")
    custom("""
float3 arm = P-Grip.xyz;
float along = length(arm);
float blade = smoothstep(9.,20.,along)*smoothstep(-13.,-7.,distance(P,Spine.xyz)-along);
if (blade <= .001) return float3(0.,0.,0.);
// 날의 가장자리가 가장 밝고 가운데의 쇠는 비친다.
float rim = pow(1.-saturate(abs(dot(normalize(N),V))),2.2);
float weave = arm.x*.31+arm.y*.27;
float flow = pow(saturate(.5+.5*sin(along*.105-Seconds*3.1+1.4*sin(weave+Seconds*1.3))),6.);
float vein = pow(saturate(1.-abs(sin(along*.17+weave*1.9-Seconds*1.7))),10.);
// 활처럼 가는 무기는 어디나 가장자리다. 가장자리를 고르게 태우면 통째로 흰 막대가 되므로, 빛깔을 지키고 흐르는 줄기의 한가운데만 희게 태운다.
float surge = flow*flow*rim;
float heat = .14+.62*rim+flow*(.42+.5*rim)+.50*vein*Power+3.2*surge*Power;
float3 hot = lerp(Light.rgb,float3(1.,1.,1.),.62*saturate(1.6*surge));
// 전투 카메라의 거리에서는 칼이 몇 픽셀뿐이다. 날 전체를 고르게 밝히면 쇠가 사라지고 색칠한 막대로 보인다.
// 쇠에는 제 빛만 옅게 얹고, 날을 타고 끝으로 달리는 한 줄기만 희게 넘쳐 쨍하게 번지게 한다.
float far = smoothstep(700.,2600.,Depth);
// 지팡이 머리나 활의 넓은 날개를 통째로 덮지 않게 줄기를 짧게 하고, 면보다 모서리에 싣는다.
float run = pow(saturate(.5+.5*sin(along*.052-Seconds*3.4)),46.)*(.30+.95*rim);
heat = lerp(heat,.08+1.1*rim*rim+(6.+9.*Power)*run,far);
hot = lerp(hot,lerp(Light.rgb,float3(1.,1.,1.),.60*run),far*.85);
return hot*heat*blade*Power*clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6);
""", unreal.MaterialProperty.MP_EMISSIVE_COLOR, 0, ("P", "N", "V", "Seconds", "Light", "Power", "Grip", "Spine", "Depth"))
    custom("return N*(.2+.35*Power)*lerp(1.,4.,smoothstep(700.,2600.,length(At-Eye)));", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET, 400, ("N", "Power", "At", "Eye"))
    materials.recompile_material(mat)
    if not assets.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError(f"Failed to save {path}")


def number_ink():
    """대미지 숫자의 글자에 입히는 빛. 위는 밝고 아래로 갈수록 제 색이 짙어진다. 검은 그림자는 검은 채로 남는다."""
    mat, path = marker_material("M_NumberInk")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)
    node = materials.create_material_expression(mat, unreal.MaterialExpressionCustom, -400, 0)
    node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    # 글자의 세로는 줄 상자의 위에서 0, 아래에서 1이다. 숫자는 그 가운데 .30~.80에 선다.
    node.set_editor_property("code", """
float3 c = Tint.rgb; float k = saturate((Coord.y-.30)/.50), m = max(c.r,max(c.g,c.b));
float3 ink = lerp(lerp(c,m,.80),c,smoothstep(0.,.52,k));
return lerp(ink,c*c*.80,smoothstep(.46,1.,k));
""")
    pins = []
    for label in ("Coord", "Tint"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", label)
        pins.append(pin)
    node.set_editor_property("inputs", pins)
    place = materials.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -720, 0)
    tint = materials.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -720, 160)
    if not (materials.connect_material_expressions(place, "", node, "Coord") and materials.connect_material_expressions(tint, "", node, "Tint")
            and materials.connect_material_property(node, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
            and materials.connect_material_property(tint, "A", unreal.MaterialProperty.MP_OPACITY)):
        raise RuntimeError("Invalid number ink")
    materials.recompile_material(mat)
    if not assets.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError(f"Failed to save {path}")


if os.environ.get("MMO_AURA_ONLY") == "1":
    weapon_aura()
elif os.environ.get("MMO_NUMBER_ONLY") == "1":
    number_ink()
elif os.environ.get("MMO_OUTLINE_ONLY") == "1":
    target_outline()
elif os.environ.get("MMO_COVER_ONLY") == "1":
    player_silhouette()
elif os.environ.get("MMO_RINGS_ONLY") != "1":
    number_ink()
    weapon_aura()
    target_outline()
    ground_contact()
    player_silhouette()

# 네 방향의 금제 마름모에 청록색 돌을 물리고 천천히 돌린다. 고르게 닫힌 테두리는 도형으로 보이므로, 돌에서 가장 굵고 사이에서 끊어지는 초승달 네 조각으로 잇는다.
# 먼 시점에서는 작은 홈을 줄이고 금테를 남긴다. 큰 몬스터에서는 고리만 넓어지고 테의 굵기와 돌의 크기는 사람 크기의 고리(지름 1.62 m)와 같다.
build('M_TargetSigil', """
float sn = sin(ResolvedView.GameTime*.4), cs = cos(ResolvedView.GameTime*.4); float2 o = float2(p.x*cs-p.y*sn,p.x*sn+p.y*cs);
float2 q = float2(max(abs(o.x),abs(o.y)), min(abs(o.x),abs(o.y)));
float wide = max(length(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.)))/1.62,1.), fw = w*wide;
float span = (q.x-q.y)/max(r,.01), thick = (.004+.024*smoothstep(.02,.85,span))/wide, open_ = smoothstep(.03,.14,span);
float2 local = float2(q.x-.811, q.y*1.36)*wide; float facet = abs(local.x) + local.y;
float fine = 1. - smoothstep(.008,.032,w);
float rim = (1.-smoothstep(thick-w,thick+w,abs(r-.807)))*open_;
float cut = smoothstep(.024,.088,abs(q.x-q.y));
float thread = (1.-smoothstep(.005/wide-w,.005/wide+w,abs(r-.74))) * cut;
float setting = 1.-smoothstep(.114-fw,.114+fw,facet);
float shoulders = 1.-smoothstep(.024-fw,.024+fw,abs(facet-.134));
shoulders *= 1.-smoothstep(.03,.078,abs(local.x-.003));
float face = max(setting,max(.83*shoulders,max(rim,.73*thread)));
float backing = (1.-smoothstep(.047/wide-w,.047/wide+w,abs(r-.80)))*open_;
float warm = exp2(-pow((r-.80)*13.*wide,2.))*open_*(1.-face);
float ink = 1.-smoothstep(.135-fw,.135+fw,facet);
float edge = .58-.34*p.y+.15*p.x;
float bevel = saturate(.5+(.807-r)*39.*wide);
float3 brass = lerp(float3(.83,.32,.044),float3(2.55,1.72,.56),saturate(edge+.64*bevel-.28));
brass = lerp(brass,lerp(float3(1.28,.48,.04),float3(3.1,2.28,.99),saturate(.5-local.x*10.)),setting);
float seat = 1.-smoothstep(.079-fw,.079+fw,facet);
float stone = 1.-smoothstep(.055-fw,.055+fw,facet);
float glint = saturate(1.-abs(local.x+.019)*32.-local.y*16.2);
float slope = smoothstep(-fw,fw,abs(local.x)-local.y);
float lightSide = 1.-smoothstep(-fw,fw,local.x);
float reflecting = lerp(.24,.69*lightSide+.11,slope);
float table = 1.-smoothstep(.022-fw,.022+fw,facet);
float3 jewel = lerp(float3(.004,.018,.039),float3(.027,.57,.68),stone*reflecting);
jewel = lerp(jewel,float3(.01,.18,.24),table);
jewel += stone*glint*float3(.28,.64,.66);
float3 metal = lerp(brass,jewel,seat*(.26+.74*fine));
float shadow = max(ink,backing*.81);
float core_ = exp2(-pow((r-.807)/max(thick*.42,w*.75),2.))*smoothstep(.10,.80,span);
metal += float3(6.,3.6,1.25)*core_*1.4;
return float4(lerp(float3(.018,.008,.004),metal,face)+warm*float3(.60,.30,.07),max(shadow,face));
""")

# 불씨가 타들어 가는 경계. 서버 반경에서 끝난다. 고르게 그은 테두리는 도형처럼 보이므로 굵기와 밝기를 각도마다 흔들고, 재를 깔아 밝은 땅에서도 읽히게 한다.
build('M_WarningBoundary', """
float a = atan2(p.y,p.x)*.1591549, T = ResolvedView.GameTime;
float3 n = Texture2DSampleLevel(Streaks,StreaksSampler,float2(a*3.+T*.05,r*.35),0.).rgb;
float3 k = Texture2DSampleLevel(Streaks,StreaksSampler,float2(r*1.1-T*.55,a*5.),0.).rgb;
float d = abs(r-.970+(n.g-.4)*.030), body = lerp(.45,1.,n.b);
float ember = exp2(-pow(d/max(.0085*(.6+n.r),w*.8),2.))*body;
float lick = smoothstep(.80,.965,r)*(1.-smoothstep(.965,.99,r))*k.r*k.g*2.2;
float ash = smoothstep(.86,.955,r)*(1.-smoothstep(.985,1.,r));
float heat = .55+.45*Countdown+6.*smoothstep(.84,1.,Countdown);
float3 color = float3(.018,.004,.002)+heat*(lick*float3(1.7,.13,.012)+ember*lerp(float3(3.4,.34,.03),float3(6.5,2.6,.62),ember*ember));
return float4(color,saturate(.52*ash+.5*lick+ember)*(1.-smoothstep(1.-2.*w,1.,r)));
""", warning=True)

# 달아오른 기운이 가운데에서 고르게 번지고, 그 끝이 경계에 닿을 때 내려찍는다. 끝나기 직전에는 경계가 하얗게 타올라 피할 때를 알린다.
# 안쪽을 고르게 밝히면 바닥을 가린 납작한 원판이 된다. 가장자리에서만 결을 따라 달아오르고 안에는 바닥 무늬가 비친다.
# 갈라진 금은 넣지 않는다. 사용자가 두 번 빼라고 했다(2026-12-28, 2026-12-29). check_environment.py가 다시 들어왔는지 본다.
build('M_WarningProgress', """
float3 n = Texture2DSample(Streaks,StreaksSampler,p*.17+float2(ResolvedView.GameTime*.02,.2)).rgb;
float gap = Countdown*1.10-r-(n.b-.4)*.08, open = smoothstep(0.,.16,gap), front = exp2(-pow(gap*8.,2.)), edge = smoothstep(.30,1.,r); edge *= edge;
float heat = .55+.45*Countdown+.8*smoothstep(.86,1.,Countdown), rim = pow(saturate(r),10.);
float3 color = float3(.020,.004,.003)+heat*(open*(.7+.5*n.b)*float3(.13,.008,.0015)+front*(.45+.9*n.r)*float3(.95,.085,.010)+open*rim*(.30+1.5*n.r*n.r)*float3(1.9,.17,.018));
return float4(color,saturate(.08+open*(.26+.14*rim)+front*.24)*(1.-smoothstep(.93,.985,r)));
""", warning=True)
