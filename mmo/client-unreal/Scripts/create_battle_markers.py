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
    if "1" in (os.environ.get("MMO_COVER_ONLY"), os.environ.get("MMO_OUTLINE_ONLY"), os.environ.get("MMO_AURA_ONLY")):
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
        # 바깥 경계는 고정하고 열기와 갈라진 금이 번진 거리만 서버의 진행률로 올린다.
        progress = materials.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -720, 210)
        progress.set_editor_property("parameter_name", "WarningProgress")
        progress.set_editor_property("use_custom_primitive_data", True)
        progress.set_editor_property("primitive_data_index", 0)
        clock = unreal.CustomInput()
        clock.set_editor_property("input_name", "Countdown")
        pins.append(clock)
        for source in ("cracks", "streaks"):
            picture = unreal.CustomInput()
            picture.set_editor_property("input_name", source.capitalize())
            pins.append(picture)
    surface.set_editor_property('inputs', pins)
    for y, source in enumerate(("cracks", "streaks") if warning else ()):
        picture = materials.create_material_expression(mat, unreal.MaterialExpressionTextureObject, -720, 330 + y * 200)
        picture.set_editor_property("texture", unreal.load_asset("/Game/Effects/Textures/" + source))
        if not materials.connect_material_expressions(picture, "", surface, source.capitalize()):
            raise RuntimeError(f"Missing warning texture {source}")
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
float hidden = smoothstep(80.,190.,gap);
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
    edge = .62*smoothstep(.34,.86,rim);
#endif
float band = max(edge,.30*rim);
float3 shade = lerp(float3(.37,.163,.048),float3(2.86,1.81,.653),band);
// 가려진 부분은 실루엣을 유지하고 테두리와 내부만 따뜻하게 밝힌다.
float pulse = saturate(Flash*5.);
shade += float3(1.48,.67,.201)*pulse*(.51+1.01*band);
float body = .24;
#if SHADING_PATH_MOBILE
body = .40; // 테두리가 끊기는 만큼 안쪽을 채워 사람의 형태로 읽히게 한다.
shade = lerp(shade,float3(1.35,.70,.23),.6*(1.-band));
#endif
float veil = mask*(body+(.917-body)*band+.11*pulse*(1.-band));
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
    for name, value in (("blend_mode", unreal.BlendMode.BLEND_MASKED), ("two_sided", True), ("used_with_skeletal_mesh", True)):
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
    custom("return Side < 0. ? 1. : 0.;", outputs.MP_OPACITY_MASK, kinds.CMOT_FLOAT1, 200, Side=unreal.MaterialExpressionTwoSidedSign)
    # 가까이서나 멀리서나 화면 높이의 0.35%쯤 되는 굵기다. 몸 뒤로 밀어 겹친 팔과 옷의 선이 몸 안에 그어지지 않는다.
    custom("return N*clamp(length(At-Eye)*.0068/ResolvedView.ViewToClip[1][1], .4, 6.) + normalize(At-Eye)*30.;", outputs.MP_WORLD_POSITION_OFFSET, kinds.CMOT_FLOAT3, 400,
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
float heat = .20+1.7*rim+flow*(.80+.9*rim)+.80*vein*Power;
float3 hot = lerp(Light.rgb,lerp(Light.rgb,float3(1.,1.,1.),.72),saturate(rim*.45+flow*.4)*Power);
// 전투 카메라의 거리에서는 칼이 몇 픽셀뿐이라 멀수록 더 밝고 두껍다.
float far = smoothstep(700.,2600.,Depth);
heat = lerp(heat,1.3+1.1*flow,far);
hot = lerp(hot,Light.rgb*Light.rgb*1.5,far*.85);
return hot*heat*blade*Power*clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6);
""", unreal.MaterialProperty.MP_EMISSIVE_COLOR, 0, ("P", "N", "V", "Seconds", "Light", "Power", "Grip", "Spine", "Depth"))
    custom("return N*(.2+.35*Power)*lerp(1.,7.,smoothstep(700.,2600.,length(At-Eye)));", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET, 400, ("N", "Power", "At", "Eye"))
    materials.recompile_material(mat)
    if not assets.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError(f"Failed to save {path}")


if os.environ.get("MMO_AURA_ONLY") == "1":
    weapon_aura()
elif os.environ.get("MMO_OUTLINE_ONLY") == "1":
    target_outline()
elif os.environ.get("MMO_COVER_ONLY") == "1":
    player_silhouette()
elif os.environ.get("MMO_RINGS_ONLY") != "1":
    weapon_aura()
    target_outline()
    ground_contact()
    player_silhouette()

# 네 방향의 금제 마름모에 청록색 돌을 물린다. 먼 시점에서는 작은 홈을 줄이고 금테를 남긴다.
build('M_TargetSigil', """
float2 q = float2(max(abs(p.x),abs(p.y)), min(abs(p.x),abs(p.y)));
float facet = abs(q.x - .811) + q.y*1.36;
float fine = 1. - smoothstep(.008,.032,w);
float rim = 1. - smoothstep(.016-w,.016+w,abs(r-.807));
float cut = smoothstep(.024,.088,abs(q.x-q.y));
float thread = (1.-smoothstep(.005-w,.005+w,abs(r-.74))) * cut;
float setting = 1.-smoothstep(.114-w,.114+w,facet);
float shoulders = 1.-smoothstep(.024-w,.024+w,abs(facet-.134));
shoulders *= 1.-smoothstep(.03,.078,abs(q.x-.814));
float face = max(setting,max(.83*shoulders,max(rim,.73*thread)));
float backing = 1.-smoothstep(.047-w,.047+w,abs(r-.80));
float ink = 1.-smoothstep(.135-w,.135+w,facet);
float edge = .58-.34*p.y+.15*p.x;
float bevel = saturate(.5+(.807-r)*39.);
float3 brass = lerp(float3(.83,.32,.044),float3(2.55,1.72,.56),saturate(edge+.64*bevel-.28));
brass = lerp(brass,lerp(float3(1.28,.48,.04),float3(3.1,2.28,.99),saturate(.5+(q.x-.811)*-10.)),setting);
float seat = 1.-smoothstep(.079-w,.079+w,facet);
float stone = 1.-smoothstep(.055-w,.055+w,facet);
float glint = saturate(1.-abs(q.x-.792)*32.-q.y*22.);
float2 local = float2(q.x-.811, q.y*1.36);
float slope = smoothstep(-w,w,abs(local.x)-local.y);
float lightSide = 1.-smoothstep(-w,w,local.x);
float reflecting = lerp(.24,.69*lightSide+.11,slope);
float table = 1.-smoothstep(.022-w,.022+w,facet);
float3 jewel = lerp(float3(.004,.018,.039),float3(.027,.57,.68),stone*reflecting);
jewel = lerp(jewel,float3(.01,.18,.24),table);
jewel += stone*glint*float3(.28,.64,.66);
float3 metal = lerp(brass,jewel,seat*(.26+.74*fine));
float shadow = max(ink,backing*.81);
return float4(lerp(float3(.018,.008,.004),metal,face),max(shadow,face));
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
float heat = .55+.45*Countdown+.8*smoothstep(.86,1.,Countdown);
float3 color = float3(.018,.004,.002)+heat*(lick*float3(1.7,.13,.012)+ember*lerp(float3(3.4,.34,.03),float3(6.5,2.6,.62),ember*ember));
return float4(color,saturate(.52*ash+.5*lick+ember)*(1.-smoothstep(1.-2.*w,1.,r)));
""", warning=True)

# 가운데에서 갈라진 금이 달아오르며 번지고, 그 끝이 경계에 닿을 때 내려찍는다. 끝나기 직전에 한 번 더 달아올라 피할 때를 알린다.
build('M_WarningProgress', """
float T = ResolvedView.GameTime;
float3 one = Texture2DSample(Cracks,CracksSampler,p*.355+.5).rgb, two = Texture2DSample(Cracks,CracksSampler,float2(p.y,-p.x)*.30+float2(.52,.49)).rgb;
float3 n = Texture2DSample(Streaks,StreaksSampler,p*.31+float2(T*.03,.2)).rgb;
float gap = Countdown*1.06-r-(n.g-.4)*.16, open = smoothstep(0.,.10,gap), front = exp2(-pow(gap*13.,2.));
float seam = max(one.r,two.r*.72), glow = saturate(max(one.b,two.b)*1.2)*open;
float heat = .55+.45*Countdown+1.1*smoothstep(.86,1.,Countdown);
float breath = .72+.28*sin(T*7.-r*9.);
float hot = seam*open*(.45+.85*front)*breath;
float3 color = float3(.016,.004,.003)+heat*(glow*float3(.42,.030,.004)+front*n.r*float3(1.6,.15,.015)+hot*lerp(float3(2.6,.24,.020),float3(6.8,2.7,.60),hot*hot));
return float4(color,saturate(open*(.34+.18*glow)+hot+front*n.r*.55)*(1.-smoothstep(.93,.985,r)));
""", warning=True)
