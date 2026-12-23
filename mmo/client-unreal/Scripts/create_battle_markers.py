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


def build(name, code, *, warning=False, ember=False):
    if os.environ.get("MMO_COVER_ONLY") == "1":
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
        # 바깥 경계는 고정하고 붉은 눈금의 열기만 서버의 진행률로 올린다.
        progress = materials.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -720, 210)
        progress.set_editor_property("parameter_name", "WarningProgress")
        progress.set_editor_property("use_custom_primitive_data", True)
        progress.set_editor_property("primitive_data_index", 0)
        clock = unreal.CustomInput()
        clock.set_editor_property("input_name", "Countdown")
        pins.append(clock)
    links = {}
    if ember:
        fissure = materials.create_material_expression(mat, unreal.MaterialExpressionTextureObject, -720, 330)
        fissure.set_editor_property("texture", unreal.load_asset("/Game/Effects/Textures/cracks"))
        links = {"Fissure": fissure}
        for label in links:
            entry = unreal.CustomInput()
            entry.set_editor_property("input_name", label)
            pins.append(entry)
    surface.set_editor_property('inputs', pins)
    for label, source in links.items():
        if not materials.connect_material_expressions(source, "", surface, label):
            raise RuntimeError(f"Missing marker input {label}")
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
float front = 1. - smoothstep(1.15,3.65,abs(FragmentDepth - BodyDepth.r));
float hidden = smoothstep(14.,34.,BodyDepth.r - MainDepth);
float mask = front*hidden;
if (front <= .002 || (mask <= .002 && Flash <= .001)) return float4(0.,0.,0.,0.);
""" + gleam + """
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
#endif
float band = max(edge,.30*rim);
float3 shade = lerp(float3(.37,.163,.048),float3(2.86,1.81,.653),band);
// 가려진 부분은 실루엣을 유지하고 테두리와 내부만 따뜻하게 밝힌다.
float pulse = saturate(Flash*5.);
shade += float3(1.48,.67,.201)*pulse*(.51+1.01*band);
float veil = mask*(.24+.677*band+.11*pulse*(1.-band));
float alpha = saturate(veil+lit);
return float4((veil*shade+lit*gleam)/max(.001,alpha),alpha);
""")
    links = {
        'Flash': unreal.MaterialExpressionScalarParameter,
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
        if label == 'BodyDepth':
            part.set_editor_property('scene_texture_id', unreal.SceneTextureId.PPI_CUSTOM_DEPTH)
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


if os.environ.get("MMO_COVER_ONLY") == "1":
    player_silhouette()
elif os.environ.get("MMO_RINGS_ONLY") != "1":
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

# 붉은 경계는 서버 반경에서 끝난다. 원 안쪽의 불꽃 모양 눈금은 중심을 가리킨다.
build('M_WarningBoundary', """
float2 q = float2(max(abs(p.x),abs(p.y)), min(abs(p.x),abs(p.y)));
// 팔분원 안에서 두 번 접어 각도 함수 없이 16방향의 간격을 구한다.
float sector = min(q.y,(q.x-q.y)*.707107);
float tooth = sector*1.72 + abs(r-.877);
float rune = 1.-smoothstep(.057-w,.057+w,tooth);
float inset = 1.-smoothstep(.021-w,.021+w,tooth);
rune *= 1.-.91*inset;
// 여덟 개의 큰 문양 사이에 한 칸씩 짧은 눈금을 둔다.
float mid = abs(q.x*.38268343-q.y*.92387953);
float tick = 1.-smoothstep(.021-w,.021+w,mid*1.52+abs(r-.905));
float vein = 1.-smoothstep(.015-w,.015+w,sector+abs(r-.934)*.32);
float ring = 1.-smoothstep(.014-w,.014+w,abs(r-.977));
float hairline = 1.-smoothstep(.006-w,.006+w,abs(r-.927));
float ash = 1.-smoothstep(.036-w,.036+w,abs(r-.959));
float coal = saturate(1.-abs(r-.926)*7.);
float heat = smoothstep(.48,1.,Countdown);
float fire = max(ring,max(hairline*.74,max(tick,max(rune,vein))*(.61+.39*heat)));
float3 bed = lerp(float3(.10,.004,.003),float3(.03,.001,.001),ash);
float3 core = lerp(float3(2.4,.10,.012),float3(4.2,.72,.12),saturate(.38*heat+.49*ring+.21*rune));
float opacity = max(fire,max(.83*ash, .20+coal*coal*.30));
float limit = 1.-smoothstep(1.-2.*w,1.,r);
return float4(lerp(bed,core,fire),opacity*limit);
""", warning=True)

# 확대되는 원의 맨 앞이 도달 시간을 보여 준다. 균열이 원과 함께 뻗어 나가고 지나간 땅은 그을려 발밑이 보인다.
build('M_WarningProgress', """
float3 ink = Texture2DSample(Fissure,FissureSampler,.5+.40*p).rgb;
float heat = smoothstep(.34,1.,r); heat *= heat;
float front = 1.-smoothstep(.007-w,.007+w,abs(r-.984));
float lick = smoothstep(.84,.99,r)*(.35+.65*ink.b);
float vein = ink.r*ink.r, core = smoothstep(.55,.95,ink.r);
float3 color = float3(.040,.003,.002)+float3(1.35,.060,.007)*heat+vein*(.30+heat)*float3(3.2,.30,.02)
    +core*(.22+heat)*float3(3.6,1.15,.12)+lick*float3(2.6,.34,.03)+front*float3(6.2,2.1,.42);
float alpha = saturate(.28+.24*heat+.55*vein+.40*lick+front);
return float4(color,alpha*(1.-smoothstep(1.-2.*w,1.,r)));
""", ember=True)
