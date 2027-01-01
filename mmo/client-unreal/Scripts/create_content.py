# Field 레벨의 땅, 해, 하늘, 하늘빛, 안개, 포스트 프로세스와 머티리얼(땅, 하늘, 풀과 나무, 맵 액터의 자리 표시)을 처음부터 만든다.
# 에셋을 손으로 고치지 않고 이 스크립트를 고쳐 다시 만든다. 맵에 놓인 것(건물, 나무 등)은 그 뒤에 에디터 모듈의 MmoBuildMap이
# 놓인 것의 목록에서 놓고, 땅의 마스크를 구워 땅 머티리얼의 인스턴스(MI_Ground)를 바닥에 입히며 풀과 덤불을 흩는다(102).
# 레벨을 다시 만드는 차례: 이 스크립트 → import_props.py → MmoBuildMap -AllowCommandletRendering. 조명은 모두 동적이다(라이트맵 없음).
#
#   "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/mmo/client-unreal/PortfolioMmo.uproject" \
#     -run=pythonscript -script="$PWD/mmo/client-unreal/Scripts/create_content.py" -unattended -nosplash -nullrhi
import os
import runpy
from pathlib import Path

import unreal

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

GROUND = "/Game/Materials/M_Ground"
TOWN_GROUND = "/Game/Materials/M_TownGround"
FOLIAGE = "/Game/Materials/M_Foliage"
GROUND_TEXTURES = "/Game/Environment/Ground"
GROUND_ART = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../art/ground"))
OLD_GRID = "/Game/Materials/M_Grid"
SKY = "/Game/Materials/M_Sky"
PLACEHOLDER = "/Game/Materials/M_Placeholder"
LEVEL = "/Game/Maps/Field"
# 맵은 ±1,024 m(packets.proto의 CONSTANT_MAP_HALF_EXTENT_METERS)이고 엔진 평면은 1 m 너비다.
MAP_SIZE_METERS = 2048

# 땅(103): MmoBuildMap이 구운 마스크(R 흙, G 돌길, B 그을린 땅, A 숲 바닥. 필드의 작은 모서리가 텍스처 (0, 0)이고 u가 x, v가 z)로
# 풀밭 위에 네 땅을 섞는다. 마스크의 가장자리는 노이즈로 들쭉날쭉하게 자르고, 풀과 흙은 돌린 두 크기를 섞어 되풀이를 감추며,
# 큰 노이즈로 밝기와 색을 얼룩지게 한다. 구름은 field_sun.py가 태양에 한 번만 얹는다. 월드의 X가 패킷의 z, Y가 x다.
# 60 m 조각마다 쓰지 않는 층(HasTown, HasCobble, HasScorch, HasVerge)은 스위치로 꺼서 셰이더에서 통째로 뺀다(MmoBuildMap이 고름).
# 휴대폰은 16비트 계산이 32비트보다 두 배쯤 빠르다. 자리와 미분, 칸 번호만 float로 두고 색과 비중은 half로 계산한다.
GROUND_WEIGHTS = """
float2 Meters = WorldPos.xy / 100.0;
float2 FieldUV = (Meters.yx - FieldMin) / FieldSize;
// 전투 지역의 포장이 끊긴 자리부터 공용 식생이 시작되는 곳까지 흙의 성분을 이어 준다.
// R은 원래 접지값, G는 22 간격으로 저장한 구역 번호, B는 모퉁이를 둥글린 경계까지의 거리다.
half3 Land = Texture2DSample(TexOcclusion, TexOcclusionSampler, FieldUV).rgb;
// 경계에서 11.8 m 안쪽은 전투 지면이 빈틈없이 덮는다. 폰은 잘라 낸 재질 아래의 땅도 그리므로 여기서 끝낸다.
[branch] if (HasVerge > 0. && Land.b > .99) { Pigment = 0.; Metal = 0.; return half4(.5,.5,1.,1.); }
// 분기 안에서는 미분을 쓸 수 없어 먼저 구해 둔다.
float2 Mx = ddx(Meters), My = ddy(Meters);
// 필드 밖(바닥은 2,048 m)은 마스크를 쓰지 않는다(가장자리 픽셀이 지평선까지 늘어나 줄무늬가 됨).
half4 Roads = Texture2DSample(TexMask, TexMaskSampler, FieldUV);
half4 Mask = Roads * (1.0 - smoothstep(0.49, 0.5, max(abs(FieldUV.x - 0.5), abs(FieldUV.y - 0.5))));
// 한 장의 노이즈를 여러 크기로 비틀어 숲과 흙의 경계가 격자처럼 반복되지 않게 한다.
half3 Big = Texture2DSample(TexNoise, TexNoiseSampler, Meters / 97.0).rgb;
float2 Sweep = sin(float2(dot(Meters,float2(.13,.084)),dot(Meters,float2(-.07,.177))) + Big.gr * 2.);
half3 Drift = Texture2DSample(TexNoise, TexNoiseSampler, Meters / 18.7 + Big.bg * .68 + Sweep * .12).rgb;
float2 Warp = (Drift.rg - .5) * .88 + (Big.gb - .5) * .74;
half3 Grain = Texture2DSample(TexNoise, TexNoiseSampler, Meters / 3.7 + Warp * .46 + Sweep * .26).rgb;
// 자갈이 카메라에서 같은 간격으로 찍히지 않도록 큰 결에 따라 두 크기의 위상과 비중을 바꾼다.
float2 Across = float2(.894*Meters.x-.448*Meters.y, .448*Meters.x+.894*Meters.y);
half3 Specks = Texture2DSample(TexNoise, TexNoiseSampler, Meters*1.37 + Warp + Grain.gr*.79).rgb;
half3 Scree = Texture2DSample(TexNoise, TexNoiseSampler, Across*.857 + Sweep*.31 - Grain.bg*.87).gbr;
half3 Gravel = saturate(.5 + 1.22*(lerp(Specks,Scree,.19+.66*smoothstep(.23,.71,Drift.b))-.5));
half Jag = dot(half3(Drift.b,Grain.r,Gravel.g)-.5,half3(.21,.28,.18));
half Forest = smoothstep(.13,.84,Mask.a + Jag*.7);
// 풀에서 길로 넘어가는 좁은 띠에만 잔돌과 풀뿌리의 그늘을 남긴다.
half Dirt = smoothstep(.21,.79,Mask.r + Jag);
half VergeGravel = (4.*Dirt*(1.-Dirt)) * smoothstep(.34,.66,Gravel.g+.32*(Grain.g-.5));
half Cobble = HasCobble * smoothstep(.105,.76,Mask.g + Jag*.76);
half Scorch = HasScorch * saturate((Mask.b + Jag - 0.3) * 2.5);
"""
PLAZA = """
// 도시에만 쓰는 지름 11.7 m의 상감. 광장을 벗어나면 아틀라스를 읽지 않는다.
float2 Local = WorldPos.yx * .01 - Plaza.yx;
float2 TileUV = Local / 12. + .5;
float2 U = ddx(TileUV), V = ddy(TileUV);
if (HasTown <= 0. || dot(Local, Local) >= 36.) return float4(.5, .5, .0, .0);
return Texture2DSampleGrad(Stone, StoneSampler, TileUV, U, V);
"""
# 석판의 밝기, 모서리 경사 두 성분, 석판 비중을 한 벡터에 담는다. 색·법선·거칠기가 같은 줄눈을 사용한다.
PAVING = """
float2 P = Meters.yx;
half Road = Roads.g;
// 광장 중심에서 바깥까지 큰 판석을 깔고 외곽 두 줄만 방사형 경계석을 쓴다.
float2 Offset = P - Plaza.yx;
float Radial = length(Offset);
float Edge = Radial - (Plaza.z - 1.55);
// 석판이 놓이지 않는 자갈길에서는 줄눈을 계산하지 않는다.
[branch] if (Road >= .59 || Radial <= Plaza.z) {
float2 Reach = abs(Mx) + abs(My);
float AA = min(.056, max(Reach.x,Reach.y)*.35);
half3 Chips = Texture2DSampleGrad(TexNoise, TexNoiseSampler, P*.82, Mx.yx*.82, My.yx*.82).rgb;
float2 Axis = Offset / max(.001, Radial);
float2 Cell = (P + (Chips.rg - .5) * .076) / float2(1.37,1.18);
Cell.x += .5 * frac(floor(Cell.y) * .5) * 2.;
half Curb = step(0.,Edge) * (1. - step(.84,Edge));
[branch] if (Curb > 0.) {
float2 Arc = float2(atan2(Offset.y, Offset.x + .0001) * (112. / 6.2831853), Edge / .42);
Arc.x += step(1.,Arc.y)*.5;
Cell = Arc + (Chips.rg-.5)*.028;
}
float2 Tile = floor(Cell);
// 낮은 정밀도에서도 소수부를 잃지 않도록 해시의 중간값을 작게 유지한다.
float2 Seed = frac(Tile.x * float2(.1573, .5217) + Tile.y * float2(.618, .341));
Seed = frac((Seed + .17) * (Seed.yx + half2(2.17,3.27)) * 3.13);
float2 Local = frac(Cell) - .5;
half2 Margin = .5 - abs(Local);
// 모서리가 조금씩 깨져 있고 일부 판석에만 금이 간다.
half Joint = min(min(Margin.x, Margin.y), (Margin.x + Margin.y) * .7071 - .014);
Joint -= .037 * saturate((Chips.b - .56) * 4.) + .006 * Seed.y;
half Gap = 1. - smoothstep(.003-AA, .046+AA, Joint);
half Fracture = abs(Local.x + Local.y * (Seed.y - .61) * 2.8 + (Chips.b - .5) * .16 - .24);
half Crack = (1. - smoothstep(.002-AA, .019+AA, Fracture)) * (.017/(.017+AA)) * step(.82, Seed.x) * smoothstep(-.28, .38, Local.y);
half Chip = smoothstep(.56,.73, Chips.g) * (1.-smoothstep(.015,.15,Joint));
half Shade = (.78 + .47 * Seed.x) * (1. - .75 * Gap) * (1. - .68 * Crack) * (1. - .42 * Chip);
Shade *= lerp(1.,.75+.45*step(.42,Edge),Curb);
half2 Slope = sign(Local) * (1. - smoothstep(.016, .082, Margin)) * (1. - Gap * .67);
Slope = lerp(Slope, half2(-Axis.y, Axis.x)*Slope.x + Axis*Slope.y, Curb);
half Slabs = max(Curb, smoothstep(.70, .98, Road + (Chips.g - .5) * .20));
Paving = half4(Shade, Slope * .74 + (Seed - .5) * .065, Slabs);
}
"""
GROUND_COMMON = GROUND_WEIGHTS + """
// 1차 타일과 돌아간 2차 타일은 색, 법선, 거칠기에서 같은 좌표를 쓴다.
// 먼 거리에는 지면 결을 따라 서로 다른 방향으로 위상을 흩어 같은 잔디 무늬가 줄지어 보이지 않게 한다.
float2 UV = (Meters + Warp * .94 + Sweep * 1.52) / 4.8;
// 보이지 않는 층의 텍스처는 분기 안에서 건너뛴다.
float2 Ux = ddx(UV), Uy = ddy(UV);
half Biome = round(Land.g * (255. / 22.));
half Verge = HasVerge * smoothstep(.10,.50,Land.b + Jag*1.42 + (Big.g-.48)*.31) * smoothstep(.045,.14,Land.b);
Verge *= 1. - smoothstep(.485,.5,max(abs(FieldUV.x-.5),abs(FieldUV.y-.5)));
half GravelEdge = smoothstep(.32,.71,Gravel.b*.52+Grain.r*.48);
half Scattered = smoothstep(.16,.76,.54*Drift.r+.28*Grain.r+.18*GravelEdge+.48*(Big.b-.48));
half Snow = HasVerge > 0. && Biome == 7. ? smoothstep(.17,.33,Land.b+.84*Jag+.27*(Big.r-.46)) : 0.;
half AshWeight = HasVerge > 0. && (Biome == 9. || Biome == 10.) ? 1. : 0.;
half Wear = Drift.g*.51 + Grain.b*.23 + Gravel.b*.14 + Big.b*.12;
half Trample = smoothstep(.52,.79,Wear) * (1. - Cobble) * (1. - Scorch);
Dirt = max(Dirt,Trample * lerp(.51,.21,Forest));
half Patina = smoothstep(.40,.67,Drift.r*.68+Gravel.g*.32);
float2 Turned = float2(UV.x * 0.8 - UV.y * 0.6, UV.x * 0.6 + UV.y * 0.8) * 0.37 + Drift.bg * .22;
half Cover = smoothstep(.2,.76, Big.r*.54 + Drift.g*.46);
float2 Mosaic = Meters - Plaza.xy;
float DistanceToCenter = length(Mosaic);
// 광장의 상감과 우물·가판대의 자국은 중심에서 17 m를 넘지 않는다. 그 밖의 필드에서는 계산하지 않는다.
half Rim = 0., Medallion = 0., Abraded = 0., LeafGold = 0., Tessera = 0., Border = 0., Gold = 0., Wet = 0., Traffic = 0., WornRim = 0.;
[branch] if (HasTown > 0. && DistanceToCenter < max(Plaza.z, 17.)) {
float OuterBand = abs(DistanceToCenter - (Plaza.z - 1.13));
Rim = 1.-smoothstep(.38,.43,OuterBand);
Cobble = max(Cobble,Rim);
// 황동과 이음매의 마모는 색상과 금속도, 표면 기울기에서 같은 위치에 둔다.
Medallion = 1. - smoothstep(5.8, 5.89, DistanceToCenter + (Gravel.g - .5) * .046);
Abraded = smoothstep(.46,.77,Grain.b*.43 + Gravel.r*.35 + Drift.g*.22);
LeafGold = saturate(Setting.a * (1.18 - .62 * Abraded));
Tessera = Setting.b;
float Radius = abs(DistanceToCenter - 9.35);
float Band = abs(Radius-2.27);
Border = 1.-smoothstep(.34,.39,Band);
float2 Dir = Mosaic/max(.01,DistanceToCenter);
half2 Turn = abs(Dir);
half2 Wedge = half2(max(Turn.x,Turn.y),min(Turn.x,Turn.y));
float Along = min(Wedge.y, (Wedge.x-Wedge.y)*.7071)*DistanceToCenter;
half Arrow = abs(Band + abs(frac(Along*1.3)-.5)*.58 - .255);
Gold = max(1.-smoothstep(.018,.046,Arrow),1.-smoothstep(.024,.054,abs(Band-.311)));
// 우물의 물기와 가판대 앞 마모. 현재 광장 중심에서 본 월드 X, Y 오프셋이다.
Wet = Cobble * (1. - smoothstep(1.35,3.4,length(Mosaic-half2(5.,5.)) + Jag*3. + Gravel.r*.45));
Traffic = Cobble * (1. - smoothstep(.5,1.6,length((Mosaic-half2(-4.5,9.))*half2(.34,.64)) + Jag*1.7));
// 바깥쪽의 옛 금실은 통행이 많은 곳과 줄눈에서 끊긴다.
WornRim = lerp(.47,1.,smoothstep(8.,11.,DistanceToCenter)) * (1.-.77*Abraded);
}
// 거인의 주위에 파손된 이중 석환을 묻고 마모된 틈으로 그을린 흙이 드러나게 한다.
float2 LocalStone = Meters - Arena.xy;
float R = length(LocalStone);
float2 Heading = 0.;
half Ring = 0., Broken = 0., Bevel = 0., Carving = 0.;
[branch] if (HasScorch > 0. && R < 9.1) {
Heading = LocalStone / max(.001, R);
float Seam = min(abs(R-6.9), abs(R-8.45));
Ring = Scorch * (1. - smoothstep(.43,.53,Seam + Jag*.24)) * smoothstep(.24,.56,Drift.g + Jag*.7);
float Sector = atan2(Heading.y, Heading.x + .00001) * 3.81972;
half Fracture = abs(frac(Sector + step(7.7,R)*.5 + Jag*.09) - .5);
Broken = (1.-smoothstep(.008,.034,Fracture)) * Ring;
Bevel = smoothstep(.34,.47,Seam) * Ring;
Carving = (1.-smoothstep(.018,.051,abs(Seam-.29))) * Ring;
}
// 경계는 흐리게 섞지 않는다. 풀 포기 사이의 낮은 자리부터 흙이 드러나고, 돌은 솟은 윗면부터 풀 위로 나온다(가림을 높이로 쓴다).
half4 Turf = Texture2DSample(GrassData, GrassDataSampler, UV);
half Blade = Turf.b;
#if FEATURE_LEVEL > FEATURE_LEVEL_ES3_1
Blade = lerp(Blade, Texture2DSample(GrassData, GrassDataSampler, Turned).b, .17+.61*Cover);
#endif
half4 Earth = .8;
half4 Pavers = .82;
half4 Paving = half4(1.,0.,0.,0.);
[branch] if (Cobble > 0.) {
Pavers = Texture2DSampleGrad(CobbleData, CobbleDataSampler, Meters/12., Mx/12., My/12.).agrb;
""" + PAVING + """}
// 정점 간격보다 가는 결로 가장자리를 끊는다. 길이 자로 그은 듯 곧게 보이지 않는다.
Dirt = saturate(Dirt + (Grain.r*.55 + Gravel.b*.45 - .5 + Jag*.6) * 5.2 * Dirt * (1.-Dirt));
half Loam = Dirt;
// 흙덩이의 높이가 가장 커도(.07) 풀을 넘지 못하는 자리는 흙을 읽지 않는다.
[branch] if (Cobble + Verge + Medallion > 0. || Dirt + (.40-Blade)*.85 > .27) Earth = Texture2DSampleGrad(DirtData, DirtDataSampler, UV*.9, Ux*.9, Uy*.9);
Dirt = smoothstep(.34,.66, Dirt + (.40-Blade)*.85 + (Earth.b-.8)*.35);
half Damp = smoothstep(.40,.62, Drift.g*.46 + Grain.b*.32 + Big.r*.22);
// 바퀴 자국은 다져져 짙고 물기가 남는다(MmoMapDecoration.cpp가 .84 위에 깊이를 적는다).
half Rutted = smoothstep(.86,.98,Mask.r + Jag*.10) * (1.-Cobble);
Damp = max(Damp, Rutted*.8);
Cobble = max(Rim, smoothstep(.33,.67, Cobble + (Pavers.w-.82)*.55 + (.40-Blade)*.35));
half InlayMask = Gold * Border * Cobble * (1.-Scorch) * smoothstep(.21,.68,Paving.x) * WornRim;
"""
GROUND_CONTACT = """
float2 Mosaic = WorldPos.xy / 100.0 - Plaza.xy;
// 같은 지도의 알파에는 광장 중심 80 m의 국소 가림을 담는다. 가장자리는 기존 가림과 섞는다.
float2 ContactUV = Mosaic.yx / 80.0 + .5;
float2 U = ddx(ContactUV), V = ddy(ContactUV);
float NearTown = 1. - smoothstep(36.,39.,max(abs(Mosaic.x),abs(Mosaic.y)));
[branch] if (HasTown <= 0. || NearTown <= 0.) return 0.;
float LocalAO = Texture2DSampleGrad(TexOcclusion, TexOcclusionSampler, ContactUV, U, V).a;
return (1. - LocalAO) * NearTown;
"""
ZONE_SOIL = Path(__file__).with_name("ZoneSoil.ush").read_text(encoding="utf-8")
LAWN = Path(__file__).with_name("Lawn.ush").read_text(encoding="utf-8")
# 표면(GROUND_SURFACE)과 같은 노드에서 이어 계산한다. 공통 계산을 채널마다 되풀이하면 땅이 휴대폰 GPU 시간의 3분의 1을 쓴다.
GROUND_CODE = """
{
float2 Tx = ddx(Turned), Ty = ddy(Turned);
// 돌의 무늬와 이끼가 낄 자리를 먼저 정한다. 석판이 온전히 덮은 자리에서는 아래의 풀과 숲, 흙을 읽지 않는다.
half3 Pebbles = 0.;
half Value = 0., Moss = 0.;
[branch] if (Cobble > 0.) {
Pebbles = Texture2DSampleGrad(TexCobble, TexCobbleSampler, Meters / 12., Mx/12., My/12.).rgb;
Value = dot(Pebbles, half3(.3,.59,.11));
half Dark = lerp(smoothstep(.05,.29,Value), smoothstep(.16,.69,Paving.x), Paving.w);
Moss = smoothstep(.38,.68,Grain.b+Jag*.47) * (1.-Dark) * (.31+.64*(1.-Cobble));
}
half Bare = Cobble * saturate(Mask.r * 1.5 + Jag);
bool HasTurf = Cobble < 1. || Moss > 0.;
// 2% 아래로 비치는 흙은 색 한 단계에도 못 미친다.
bool HasSoil = Dirt * (1.-Cobble) + Traffic + Medallion + Verge > 0. || Bare > .02;
half3 Grass = 0., ForestFloor = 0.;
// 눈밭 둘레의 서리. 풀에만 앉으면 옆의 맨흙이 그대로 갈색이라 경계가 칼로 자른 듯 드러난다.
half Frost = HasVerge > 0. && Biome == 7. ? smoothstep(.0,.34,Land.b) : 0.;
[branch] if (HasTurf || Biome == 1.) {
// 풀의 색은 그 위에 심은 풀잎(M_Turf)과 같은 식에서 나온다. 텍스처는 잎 사이의 명암만 준다.
float2 LawnAt = Meters;
half3 LawnWide = Big;
half LawnHill = HasVerge > 0. && Biome == 1. ? smoothstep(.40,.72,Land.b) : 0.;
half LawnFleck = 0., LawnFrost = Frost;
""" + LAWN + """
Grass = Lawn * clamp(dot(Texture2DSampleGrad(TexGrass, TexGrassSampler, UV, Ux, Uy).rgb, half3(3.6,7.1,1.3)), .3, 1.9) * .82;
}
[branch] if (HasTurf || HasSoil) ForestFloor = Texture2DSampleGrad(TexForest, TexForestSampler, UV * .62, Ux*.62, Uy*.62).rgb * lerp(.80, 1.22, Big.g);
half3 DirtColor = 0.;
[branch] if (HasSoil) {
DirtColor = lerp(Texture2DSampleGrad(TexDirt, TexDirtSampler, UV * 0.9, Ux*.9, Uy*.9).rgb, Texture2DSampleGrad(TexDirt, TexDirtSampler, Turned * 1.6, Tx*1.6, Ty*1.6).rgb, 0.36);
DirtColor = lerp(DirtColor, dot(DirtColor, half3(0.3, 0.59, 0.11)).xxx, .16);
DirtColor *= half3(.82,.735,.585) * (.80 + .40 * Gravel.b);
// 흙 위에 포장용 자갈이 같은 간격으로 찍히지 않도록 모래와 잔돌의 밝기를 따로 섞는다.
half Grit = smoothstep(.58,.84,Grain.g*.55+Gravel.g*.45);
DirtColor *= lerp(.9,1.13,Drift.b) + Grit*.16;
// 젖어 다져진 짙은 흙과 볕에 마른 흙을 나누고, 그 사이에 마른 잎과 풀 부스러기를 섞는다.
DirtColor *= lerp(half3(1.10,1.05,.93), half3(.50,.50,.49), Damp);
DirtColor = lerp(DirtColor, ForestFloor * half3(1.12,.98,.80), smoothstep(.44,.70,Gravel.r*.55+Grain.g*.45) * .58);
DirtColor = lerp(DirtColor, half3(.36,.40,.43)*(.55+.70*Gravel.b), .78*Frost*smoothstep(.05,.62,Frost+Grain.r-.5));
}
half3 Fleck = Gravel;
half3 CobbleColor = 0.;
[branch] if (Cobble > 0.) {
// 길의 경계석은 작게, 마을 중앙과 길의 안쪽은 큰 석판으로 깐다.
half3 Rock = Texture2DSampleGrad(TexScorched, TexScorchedSampler, Across / 7.3, float2(.894*Mx.x-.448*Mx.y,.448*Mx.x+.894*Mx.y)/7.3, float2(.894*My.x-.448*My.y,.448*My.x+.894*My.y)/7.3).rgb;
half StoneGrain = dot(Rock, half3(.3,.59,.11)) * 1.75 + .035;
half Face = (.086 + StoneGrain * .47) * (.71 + Grain.r * .48) * (.61 + Fleck.g * .84);
// 석회질 밝은 면과 짙은 골재를 같은 돌 안에서도 구분한다.
half Mineral = smoothstep(.10,.42,Value) * .31 + .82;
Face *= Mineral * lerp(.81,1.24,Patina);
// 사람이 모이는 광장은 전투 지역보다 밝게 둔다. 마을의 색은 청회색 석판이고, 닳은 자리만 등불 쪽으로 따뜻해진다.
CobbleColor = lerp(lerp(Pebbles,Value.xxx*half3(.92,1.,1.08),.55) * .76, Face * Paving.x * half3(1.14,1.29,1.34), Paving.w);
CobbleColor *= lerp(half3(.66,.73,.84),half3(1.02,.92,.88),smoothstep(.23,.74,Big.g*.7+Grain.b*.3));
// 광장 중심에는 놋쇠와 청회색 석재를 번갈아 깔고 닳은 이음매는 남긴다.
half3 Inlay = lerp(half3(.38,.45,.53),half3(2.35,1.52,.62),Gold);
CobbleColor *= lerp(1.,Inlay,Border*.93);
CobbleColor *= lerp(1.,half3(.60,.69,.76),Rim*.63);
half3 EdgeMoss = lerp(Grass, ForestFloor, .31);
CobbleColor = lerp(CobbleColor,EdgeMoss,Moss);
// 볕을 받은 돌길이 하얗게 뜨지 않게 밝은 돌만 누른다. 어두운 줄눈과 문양은 그대로다.
CobbleColor /= 1. + 2.8*max(dot(CobbleColor,half3(.3,.59,.11))-.10,0.);
}
half3 Color = 0.;
[branch] if (Cobble < 1.) {
// 풀이 성긴 자리에는 풀뿌리의 흙이 조금 비친다.
half Worn = smoothstep(.54,.77,Big.r * .34 + Grain.b * .39 + Fleck.r * .27);
Grass = lerp(Grass, ForestFloor * half3(1.02,.92,.78), Worn*.18);
// 풀과 흙은 한 줄의 경계로 갈리지 않는다. 흙에 닿은 풀은 밟혀 누렇게 마르고, 풀에 닿은 흙은 뿌리의 그늘에 젖어 짙다.
Grass = lerp(Grass, Grass*half3(2.05,1.22,.86) + half3(.016,.010,.003), smoothstep(.07,.42,Loam)*(.45+.5*Grain.r)*(1.-Frost));
half3 Rooted = DirtColor * (1.-.46*Rutted) * lerp(half3(.40,.41,.42), 1., smoothstep(.46,.93,Loam + (Gravel.b-.5)*.22));
// 나무 아래는 덩어리진 그늘에 이끼와 마른 잎의 밝은 부분을 남긴다.
half Patches = smoothstep(.42, .73, Grain.r * .52 + Fleck.g * .48);
ForestFloor *= lerp(half3(.69,.75,.86), half3(1.22,1.08,.88), Patches);
ForestFloor *= lerp(half3(.52,.62,.65),half3(1.07,.96,.89),Patina);
Color = lerp(Grass, ForestFloor, Forest);
Color = lerp(Color, Rooted, Dirt) * (1.-.18*VergeGravel);
}
Color = lerp(Color, CobbleColor, Cobble);
// 광장의 닳은 자리: 돌길 위에 흙이 조금 비친다.
Color = lerp(Color, DirtColor, Bare * 0.4);
[branch] if (Wet + Traffic > 0.) {
Color *= lerp(1.,half3(.44,.52,.57), Wet);
Color = lerp(Color,DirtColor*1.22,Traffic*(.23+.34*Patina));
}
half3 ScorchColor = 0.;
[branch] if (Scorch + AshWeight > 0.) {
ScorchColor = Texture2DSampleGrad(TexScorched, TexScorchedSampler, UV*.8, Ux*.8, Uy*.8).rgb * lerp(.70,1.32,Drift.b);
ScorchColor = lerp(ScorchColor, dot(ScorchColor, half3(0.3, 0.59, 0.11)).xxx, 0.35);
Color = lerp(Color, ScorchColor, Scorch);
half3 Relic = half3(.22,.177,.137) * (.44 + .64 * Grain.g + .4 * Gravel.r);
Color = lerp(Color, Relic, Ring * .83);
Color *= 1. - .65 * max(Broken, Bevel * .64);
Color = lerp(Color, half3(.55,.276,.078), Carving * .76);
}
Color = lerp(Color, half3(.68,.387,.131) * (.7+.48*Grain.b), InlayMask*.78);
[branch] if (Medallion > 0.) {
    half3 BlueSlate = half3(.043,.067,.094);
    half3 LightStone = half3(.37,.285,.185);
    half3 Piece = lerp(BlueSlate, LightStone, smoothstep(.287,.783,Tessera));
    Piece *= lerp(.23, 1.05, smoothstep(.055,.334,Tessera));
    Piece = lerp(Piece, half3(.78,.398,.093), LeafGold);
    Piece *= .56+.39*Grain.g+.32*Gravel.r+.12*Tessera;
    Piece = lerp(Piece, DirtColor, .234 * Abraded);
    Color = lerp(Color, Piece, Medallion);
}
// 노면의 밝기 분포는 아래에 남겨 둔다. 눈과 잔해, 젖은 흙은 넓이와 입자가 다르다.
[branch] if (Verge > 0.) {
    half3 Turfed = Grass;
""" + ZONE_SOIL + """
    half3 Parent = lerp(DirtColor,ScorchColor*1.36,AshWeight*.53);
    half Lum = dot(Parent,half3(.24,.64,.12));
    half SoilDetail = lerp(clamp(.70+Lum*4.2,.80,1.5),.98,Snow*.78);
    // 구역의 바닥(ZoneGround.ush)이 마른 모래를 볕에 데우는 만큼 바깥의 모래도 데운다.
    if (Biome == 4.) SoilTint *= half3(1.42,1.16,.88);
    if (Biome == 8.) SoilTint *= 1.5;
    half CoverAmount = (Biome==1. ? (1.-Dirt) : .96) * (1.-.42*Cobble);
    Color = lerp(Color, SoilTint*SoilDetail*lerp(.77+.34*Grain.g+.14*GravelEdge,.80+.17*Grain.g,Snow),Verge*CoverAmount);
}
Pigment = Color * lerp(.74,1.,MaterialData.w) * (1. - .52 * Contact);
}
"""
# 표면의 XY 기울기, 거칠기, 가림을 색상과 동일한 좌표와 가중치로 합성한다.
GROUND_SURFACE = """
half4 G = Turf.agrb;
half4 Soil = Earth.agrb;
// 휴대폰은 돌려 겹친 두 번째 결을 색에만 쓰고 요철에서는 뺀다. 되풀이를 감추는 것은 색이다.
#if FEATURE_LEVEL > FEATURE_LEVEL_ES3_1
half4 G2 = Texture2DSample(GrassData, GrassDataSampler, Turned).agrb;
half4 Soil2 = Texture2DSample(DirtData, DirtDataSampler, Turned*1.6).agrb;
// 회전해 읽은 노멀을 원래 방향으로 되돌린다.
G2.xy = mul(half2x2(.8,.6,-.6,.8),G2.xy-.5)+.5;
Soil2.xy = mul(half2x2(.8,.6,-.6,.8),Soil2.xy-.5)+.5;
G = lerp(G,G2,.17+.61*Cover);
Soil = lerp(Soil,Soil2,.36);
#endif
half4 Leaves = G, Ash = Soil;
[branch] if (Forest * (1.-Cobble) > 0.) Leaves = Texture2DSampleGrad(ForestData, ForestDataSampler, UV*.62, Ux*.62, Uy*.62).agrb;
[branch] if (Scorch + AshWeight > 0.) Ash = Texture2DSampleGrad(ScorchedData, ScorchedDataSampler, UV*.8, Ux*.8, Uy*.8).agrb;
half4 MaterialData = lerp(lerp(G,Leaves,Forest),Soil,Dirt);
MaterialData.xy = .5 + (MaterialData.xy-.5)*(1.12+.19*VergeGravel);
MaterialData.z = lerp(MaterialData.z, .46, Damp * Dirt * .55);
MaterialData.z = saturate(MaterialData.z + .08*VergeGravel);
MaterialData.w *= 1.-.11*VergeGravel;
[branch] if (Cobble > 0.) {
half4 Stone = Pavers;
[branch] if (Paving.w > 0.) {
half Joint = 1.-smoothstep(.14,.76,Paving.x);
half4 Slab = half4(.5+Paving.zy*.31+(Soil.xy-.5)*.18,clamp(.55+(Soil.z-.76)*.7-.16*Paving.x+.39*Joint,.26,.93),(.99-.52*Joint)*Soil.w);
// 석재의 닳은 부분에는 빛이 좁게 맺히고 줄눈과 깨진 곳은 거칠게 남긴다.
Slab.z = clamp(Slab.z + .16 - .32 * Patina + .08 * (Gravel.r-.5),.23,.94);
half4 Rock = Texture2DSampleGrad(ScorchedData, ScorchedDataSampler, Across / 7.3, float2(.894*Mx.x-.448*Mx.y,.448*Mx.x+.894*Mx.y)/7.3, float2(.894*My.x-.448*My.y,.448*My.x+.894*My.y)/7.3).agrb;
Slab.xy += mul(half2x2(.894,.448,-.448,.894),Rock.xy-.5) * .62;
Slab.w *= lerp(.72,1.,Rock.w);
Stone = lerp(Pavers,Slab,Paving.w);
}
MaterialData = lerp(MaterialData,Stone,Cobble);
MaterialData = lerp(MaterialData,Soil,Cobble*saturate(Mask.r*1.5+Jag)*.4);
}
MaterialData.z = lerp(MaterialData.z,.22, Wet * .8);
MaterialData.z = lerp(MaterialData.z,.69, Traffic * .55);
[branch] if (Scorch > 0.) {
MaterialData = lerp(MaterialData,Ash,Scorch);
MaterialData.z = lerp(MaterialData.z,.52, Ring);
MaterialData.xy += Heading * sign(R - (R < 7.7 ? 6.9 : 8.45)) * Bevel * .13;
MaterialData.w *= 1. - .64 * Broken;
}
MaterialData.z = lerp(MaterialData.z,.29,max(InlayMask,Carving));
[branch] if (Medallion > 0.) {
    half2 Tilt = Setting.rg + .49 * (Soil.xy - .5) + .13 * (Pavers.xy - .5);
    half Finish = lerp(.71 - .22*Tessera, .26, LeafGold) + .112*(Grain.g-.5) + .14*Abraded;
    half Occlusion = lerp(.48,.99,smoothstep(.02,.284,Tessera))*Soil.w;
    MaterialData = lerp(MaterialData, half4(Tilt, Finish, Occlusion), Medallion);
}
// 광원과 무관한 물체 아래의 가림은 흙과 포장에만 한 번 곱한다.
half Occluded = Land.r;
Occluded *= 1. - smoothstep(.495,.5,max(abs(FieldUV.x-.5),abs(FieldUV.y-.5)));
// 전투 구역의 바닥에는 이 가림이 없다. 경계에서 옅어지지 않으면 나무 그늘이 두 땅의 이음매에서 톱니처럼 갈린다.
if (HasVerge > 0.) Occluded *= 1. - smoothstep(.40,.60,Land.b);
[branch] if (Verge > 0.) {
half4 BorderData = lerp(Soil, Ash, AshWeight);
// 모래는 흙덩이처럼 울퉁불퉁하지 않다.
BorderData.xy = lerp(BorderData.xy,.5,max(Snow*.92,Biome == 4. || Biome == 8. ? .52 : 0.));
BorderData.w = lerp(BorderData.w,1.,Snow);
BorderData.z = lerp(BorderData.z, Biome == 6. ? .44 : .81,.58);
MaterialData = lerp(MaterialData,BorderData,Verge*(1.-.64*Cobble)*lerp(.8,1.,Snow));
}
MaterialData.w *= 1. - Occluded;
MaterialData.w *= 1. - Contact;
"""
# 이전 버전의 풀과 나무의 바람(103): 바닥(높이 0)은 그대로이고 높이의 제곱만큼 흔든다. Wind는 메시마다 꼭대기가 흔들리는 cm / 높이(m)²다.
# 맵의 것과 풀은 모두 땅(높이 0)에 서 있어 월드 높이를 메시의 높이로 쓴다(인스턴스 메시도 같음).
WIND_CODE = """
float Height = max(WorldPos.z, 0.0) / 100.0;
float Phase = dot(WorldPos.xy, float2(0.0011, 0.0007)) * 6.2831;
float Sway = sin(Time * 1.6 + Phase) + 0.35 * sin(Time * 3.7 + Phase * 2.3);
float Bend = Wind * Height * Height;
return float3(Sway * Bend, Sway * Bend * 0.5, 0.0);
"""
# 하늘: 아래(지평선)는 옅고 위는 짙은 파랑. 하늘 메시의 바깥 방향(월드 자리 - 카메라)의 z로 섞는다.
SKY_CODE = """
float Up = saturate(normalize(Direction).z);
return lerp(float3(0.62, 0.74, 0.86), float3(0.22, 0.42, 0.75), pow(Up, 0.6));
"""


def recreate(path, asset_class, factory):
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    folder, name = path.rsplit("/", 1)
    return tools.create_asset(name, folder, asset_class, factory)


def fresh(path):
    """머티리얼이 있으면 노드를 비우고, 없으면 만든다. 인스턴스(MI_Ground, 풀과 나무)가 가리키는 부모를 지우지 않는다."""
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        materials.delete_all_material_expressions(material)
        return material
    folder, name = path.rsplit("/", 1)
    return tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())


def save(asset):
    if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def custom(material, code, input_name, x, y):
    node = materials.create_material_expression(material, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom_input = unreal.CustomInput()
    custom_input.set_editor_property("input_name", input_name)
    node.set_editor_property("inputs", [custom_input])
    return node


def custom_inputs(material, code, sources, x, y):
    """입력이 여럿인 커스텀 노드. sources는 (입력 이름, 식)이다."""
    node = materials.create_material_expression(material, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs = []
    for name, _ in sources:
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property("input_name", name)
        inputs.append(custom_input)
    node.set_editor_property("inputs", inputs)
    for name, source in sources:
        materials.connect_material_expressions(source, "", node, name)
    return node


def import_ground_texture(name, kind):
    """mmo/art/ground/<name>.png를 가져온다. kind: color(sRGB), linear(마스크·노이즈), surface(선형 표면 데이터)."""
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(GROUND_ART, f"{name}.png"))
    task.set_editor_property("destination_path", GROUND_TEXTURES)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(f"{GROUND_TEXTURES}/{name}")
    if texture is None:
        raise RuntimeError(f"Could not import {name}.png from {GROUND_ART}")
    if kind == "inlay":
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_no_alpha", False)
    elif kind == "surface":
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        texture.set_editor_property("srgb", False)
    elif kind == "linear":
        texture.set_editor_property("srgb", False)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    save(texture)
    return texture


def texture_object(material, texture, sampler, x, y):
    node = materials.create_material_expression(material, unreal.MaterialExpressionTextureObject, x, y)
    node.set_editor_property("texture", texture)
    node.set_editor_property("sampler_type", sampler)
    return node


def scalar(material, name, value, x, y):
    node = materials.create_material_expression(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def constant(material, value, x, y):
    node = materials.create_material_expression(material, unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", value)
    return node


def layer_switch(material, name, x, y):
    """켜면 1, 끄면 0인 정적 스위치. 꺼진 층의 코드는 셰이더에 남지 않는다."""
    node = materials.create_material_expression(material, unreal.MaterialExpressionStaticSwitchParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", True)
    for pin, value in (("True", 1.0), ("False", 0.0)):
        if not materials.connect_material_expressions(constant(material, value, x - 200, y + int(value) * 60), "", node, pin):
            raise RuntimeError(f"Cannot connect the {name} switch")
    return node


def roughness(material, value):
    node = materials.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 200)
    node.set_editor_property("r", value)
    materials.connect_material_property(node, "", unreal.MaterialProperty.MP_ROUGHNESS)


if assets.does_asset_exist(OLD_GRID):
    assets.delete_asset(OLD_GRID)

COLOR = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
LINEAR = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
MASKS = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
layers = ("grass", "forest", "dirt", "cobble", "scorched")
ground_textures = {name: import_ground_texture(name, "color") for name in layers}
ground_textures["noise"] = import_ground_texture("noise", "linear")
ground_textures["plaza"] = import_ground_texture("plaza", "inlay")
ground_surfaces = {name: import_ground_texture(name + "_surface", "surface") for name in layers}

ground = fresh(GROUND)
# 마스크는 MmoBuildMap이 인스턴스(MI_Ground)에 끼운다. 기본값(검정)이면 온통 풀밭이다.
ground_mask = materials.create_material_expression(ground, unreal.MaterialExpressionTextureObjectParameter, -900, -300)
ground_mask.set_editor_property("parameter_name", "GroundMask")
ground_mask.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/Black"))
ground_mask.set_editor_property("sampler_type", LINEAR)
# 가림값 0은 물체가 없는 지면이다. 레벨을 다시 만들 때 MmoBuildMap이 실제 텍스처를 연결한다.
ground_ao = materials.create_material_expression(ground, unreal.MaterialExpressionTextureObjectParameter, -900, 1260)
ground_ao.set_editor_property("parameter_name", "GroundOcclusion")
ground_ao.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/Black"))
ground_ao.set_editor_property("sampler_type", LINEAR)
ground_position = materials.create_material_expression(ground, unreal.MaterialExpressionWorldPosition, -900, -400)
field_min = scalar(ground, "FieldMin", -300.0, -900, -200)
field_size = scalar(ground, "FieldSize", 600.0, -900, -100)
ground_noise = texture_object(ground, ground_textures["noise"], LINEAR, -900, 0)
weight_inputs = [("WorldPos", ground_position), ("FieldMin", field_min), ("FieldSize", field_size), ("TexMask", ground_mask), ("TexNoise", ground_noise)]
has = {name: layer_switch(ground, name, -1200, 0 + index * 160) for index, name in enumerate(("HasTown", "HasCobble", "HasScorch", "HasVerge"))}
weight_inputs.extend(has.items())
center = materials.create_material_expression(ground, unreal.MaterialExpressionVectorParameter, -900, -550)
center.set_editor_property("parameter_name", "PlazaCenter")
weight_inputs.append(("Plaza", center))
inlay = custom_inputs(ground, PLAZA, [("WorldPos", ground_position), ("Plaza", center), ("HasTown", has["HasTown"]),
    ("Stone", texture_object(ground, ground_textures["plaza"], LINEAR, -1200, -760))], -670, -740)
inlay.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
weight_inputs.append(("Setting", inlay))
arena = materials.create_material_expression(ground, unreal.MaterialExpressionVectorParameter, -900, -690)
arena.set_editor_property("parameter_name", "ArenaCenter")
weight_inputs.extend([("Arena", arena), ("TexOcclusion", ground_ao)])
contact = custom_inputs(ground, GROUND_CONTACT, [
    ("WorldPos", ground_position), ("Plaza", center), ("TexOcclusion", ground_ao), ("HasTown", has["HasTown"]),
], -660, 1360)
contact.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
surface_data = {name: (name.capitalize() + "Data", texture_object(ground, ground_surfaces[name], MASKS, -900, 700 + index * 100))
                for index, name in enumerate(layers)}
# 경계의 높낮이를 정하는 세 장은 색·표면·금속도가 함께 읽는다.
weight_inputs.extend(surface_data[name] for name in ("grass", "dirt", "cobble"))
surface = custom_inputs(ground, GROUND_COMMON + GROUND_SURFACE + GROUND_CODE + """
Metal = .84 * lerp(max(InlayMask, Carving), LeafGold, Medallion);
return MaterialData;
""", weight_inputs + [
    ("Contact", contact), surface_data["forest"], surface_data["scorched"],
    ("TexGrass", texture_object(ground, ground_textures["grass"], COLOR, -900, 200)),
    ("TexForest", texture_object(ground, ground_textures["forest"], COLOR, -900, 300)),
    ("TexDirt", texture_object(ground, ground_textures["dirt"], COLOR, -900, 400)),
    ("TexCobble", texture_object(ground, ground_textures["cobble"], COLOR, -900, 500)),
    ("TexScorched", texture_object(ground, ground_textures["scorched"], COLOR, -900, 600)),
], -470, 440)
surface.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
extra = []
for name, kind in (("Pigment", unreal.CustomMaterialOutputType.CMOT_FLOAT3), ("Metal", unreal.CustomMaterialOutputType.CMOT_FLOAT1)):
    channel = unreal.CustomOutput()
    channel.set_editor_property("output_name", name)
    channel.set_editor_property("output_type", kind)
    extra.append(channel)
surface.set_editor_property("additional_outputs", extra)
# 지형의 접선 U가 월드 Y, V가 월드 X다. 월드 XY에서 계산한 경사를 여기서 한 번 바꾼다.
def ground_channel(code, y, vector=False):
    expr = custom_inputs(ground, code, [("Surface", surface)], -220, y)
    if not vector:
        expr.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    return expr


for expr, pin, output in (
    (surface, "Pigment", unreal.MaterialProperty.MP_BASE_COLOR),
    (ground_channel("return normalize(float3((Surface.yx - .5) * 3.2, 1.));", 240, True), "", unreal.MaterialProperty.MP_NORMAL),
    (ground_channel("return Surface.z;", 380), "", unreal.MaterialProperty.MP_ROUGHNESS),
    (ground_channel("return Surface.w;", 530), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION),
    (surface, "Metal", unreal.MaterialProperty.MP_METALLIC),
):
    if not materials.connect_material_property(expr, pin, output):
        raise RuntimeError(f"Cannot connect terrain output {output}")
materials.recompile_material(ground)
save(ground)

# 휴대폰의 마을 땅. 위의 재질을 광장이 든 땅 조각에 미리 구운 두 장만 읽는다. MmoBuildMap이 구워 인스턴스(MI_TownGround)에 끼운다.
town_ground = fresh(TOWN_GROUND)
town_rect = materials.create_material_expression(town_ground, unreal.MaterialExpressionVectorParameter, -1100, 160)
town_rect.set_editor_property("parameter_name", "Rect")
town_rect.set_editor_property("default_value", unreal.LinearColor(-3000.0, -3000.0, 6000.0, 0.0))
town_place = custom_inputs(town_ground, "return (WorldPos.yx - Rect.yx) / Rect.z;", [
    ("WorldPos", materials.create_material_expression(town_ground, unreal.MaterialExpressionWorldPosition, -1100, 0)),
    ("Rect", town_rect)], -900, 60)
town_place.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
# 자리는 정점에서 한 번만 구한다. 픽셀은 보간한 값으로 바로 읽는다.
town_uv = materials.create_material_expression(town_ground, unreal.MaterialExpressionVertexInterpolator, -700, 60)
materials.connect_material_expressions(town_place, "", town_uv, "VS")
# 구운 그림의 밉은 무늬의 경계를 평균해 M_Ground보다 부드럽다. 픽셀마다 경계를 자르던 그림만큼 또렷하게 한 단계 덜 줄인 밉을 읽는다.
town_bias = scalar(town_ground, "MipBias", -1.0, -700, 260)
town_maps = {}
for name, sampler, y in (("Color", COLOR, -160), ("Surface", LINEAR, 200)):
    node = materials.create_material_expression(town_ground, unreal.MaterialExpressionTextureSampleParameter2D, -480, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("texture", unreal.load_asset(f"{GROUND_TEXTURES}/noise" if sampler == LINEAR else "/Engine/EngineResources/DefaultTexture"))
    node.set_editor_property("sampler_type", sampler)
    node.set_editor_property("mip_value_mode", unreal.TextureMipValueMode.TMVM_MIP_BIAS)
    if not materials.connect_material_expressions(town_uv, "", node, "UVs") or not materials.connect_material_expressions(town_bias, "", node, "Bias"):
        raise RuntimeError("Cannot connect the town ground coordinate")
    town_maps[name] = node
town_normal = custom_inputs(town_ground, "return normalize(float3((Surface.yx - .5) * 3.2, 1.));", [("Surface", town_maps["Surface"])], -200, 200)
for expr, pin, output in (
    (town_maps["Color"], "RGB", unreal.MaterialProperty.MP_BASE_COLOR),
    (town_normal, "", unreal.MaterialProperty.MP_NORMAL),
    (town_maps["Surface"], "B", unreal.MaterialProperty.MP_ROUGHNESS),
    (town_maps["Surface"], "A", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION),
    (town_maps["Color"], "A", unreal.MaterialProperty.MP_METALLIC),
):
    if not materials.connect_material_property(expr, pin, output):
        raise RuntimeError(f"Cannot connect town ground output {output}")
materials.recompile_material(town_ground)
save(town_ground)
# 땅의 텍스처와 재질만 고칠 때는 레벨과 다른 재질을 건드리지 않는다(MMO_GROUND_ONLY=1).
if os.environ.get("MMO_GROUND_ONLY"):
    raise SystemExit

# 풀과 나무(103): 가져온 원본의 색(Color, 가져오기가 칸마다 채움)에 바람의 흔들림(Wind)을 더한 머티리얼. 흩는 풀은 인스턴스 메시다.
foliage = fresh(FOLIAGE)
foliage.set_editor_property("two_sided", True)
foliage.set_editor_property("used_with_instanced_static_meshes", True)
foliage_color = materials.create_material_expression(foliage, unreal.MaterialExpressionVectorParameter, -300, 0)
foliage_color.set_editor_property("parameter_name", "Color")
foliage_color.set_editor_property("default_value", unreal.LinearColor(0.3, 0.5, 0.2, 1.0))

roughness(foliage, 0.85)
foliage_position = materials.create_material_expression(foliage, unreal.MaterialExpressionWorldPosition, -700, 300)
foliage_position.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
# 땅에 가까운 잎은 어둡게 하고, 군락마다 끝 색과 채도를 달리한다.
leaves = custom_inputs(foliage, """
float3 P = WorldPos * .01;
float3 J = Texture2DSample(NoiseMap, NoiseMapSampler, (P.xy+P.z*.38)/6.).rgb;
float Tip = smoothstep(.01,.71,P.z);
float3 Variation = lerp(float3(.59,.73,.74),float3(1.07,1.02,.68),smoothstep(.2,.72,J.r));
float3 C = lerp(Pigment.rgb, dot(Pigment.rgb,float3(.24,.64,.12)).xxx, .15);
// 잎이 모인 부분만 밝고 어두운 무늬를 겹친다. 꽃과 나무줄기의 색은 그대로 둔다.
float Green = smoothstep(.008, .055, Pigment.g - Pigment.b) * smoothstep(-.014, .018, Pigment.g - Pigment.r * .84);
// 가파른 옆면에도 무늬가 늘어지지 않게 면 방향에 따라 세 평면의 표본을 섞는다.
float3 Area = abs(cross(ddx(WorldPos), ddy(WorldPos)));
float3 W = Area / max(dot(Area, float3(1.,1.,1.)), .0001);
float3 Q = P * .20;
float3 Detail = Texture2DSample(LeavesMap, LeavesMapSampler, Q.yz).rgb * W.x
              + Texture2DSample(LeavesMap, LeavesMapSampler, Q.xz).rgb * W.y
              + Texture2DSample(LeavesMap, LeavesMapSampler, Q.xy).rgb * W.z;
float Sunlit = smoothstep(.029, .113, dot(Detail, float3(.34,.56,.10)) + (J.b-.5) * .09);
float3 Crown = lerp(float3(.24,.35,.46), float3(1.02,.98,.70), Sunlit);
return C * Variation * (.46 + .62 * Tip) * (.77 + .46 * J.g) * lerp(1., Crown, Green);
""", [("WorldPos", foliage_position), ("Pigment", foliage_color),
       ("LeavesMap", texture_object(foliage, ground_textures["forest"], COLOR, -900, -390)),
       ("NoiseMap", texture_object(foliage, ground_textures["noise"], LINEAR, -900, -220))], -150, -150)
materials.connect_material_property(leaves, "", unreal.MaterialProperty.MP_BASE_COLOR)
wind = custom_inputs(foliage, WIND_CODE, [
    ("WorldPos", foliage_position),
    ("Time", materials.create_material_expression(foliage, unreal.MaterialExpressionTime, -700, 400)),
    ("Wind", scalar(foliage, "Wind", 0.0, -700, 500)),
], -400, 300)
materials.connect_material_property(wind, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
materials.recompile_material(foliage)
save(foliage)

# 모바일 렌더러는 하늘 메시가 없으면 하늘을 그리지 않는다. 빛을 받지 않는 IsSky 머티리얼을 큰 구에 입혀 모든 플랫폼에 같은 하늘을 그린다.
sky = recreate(SKY, unreal.Material, unreal.MaterialFactoryNew())
sky.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
sky.set_editor_property("is_sky", True)
sky.set_editor_property("two_sided", True)
sky_direction = materials.create_material_expression(sky, unreal.MaterialExpressionCameraVectorWS, -600, 0)
sky_color = custom(sky, SKY_CODE, "Direction", -300, 0)
negate = materials.create_material_expression(sky, unreal.MaterialExpressionMultiply, -450, 0)
negate.set_editor_property("const_b", -1.0)
materials.connect_material_expressions(sky_direction, "", negate, "A")
materials.connect_material_expressions(negate, "", sky_color, "Direction")
materials.connect_material_property(sky_color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
materials.recompile_material(sky)
save(sky)

# 맵 액터의 자리 표시 도형: 색을 컴포넌트의 커스텀 프리미티브 데이터 0–2에서 읽어, 머티리얼 하나로 종류마다 다른 색을 입힌다(MmoBuildMap).
placeholder = recreate(PLACEHOLDER, unreal.Material, unreal.MaterialFactoryNew())
placeholder_color = materials.create_material_expression(placeholder, unreal.MaterialExpressionVectorParameter, -300, 0)
placeholder_color.set_editor_property("parameter_name", "Color")
placeholder_color.set_editor_property("use_custom_primitive_data", True)
placeholder_color.set_editor_property("primitive_data_index", 0)
placeholder_color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.0, 1.0, 1.0))
materials.connect_material_property(placeholder_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
roughness(placeholder, 0.85)
materials.recompile_material(placeholder)
save(placeholder)

# 열려 있는 레벨은 지울 수 없으므로, 이미 있으면 열어서 액터를 비운다. 지우지 못하는 것은 월드 설정과 기본 브러시뿐이다(볼륨도 브러시의
# 자식이라 브러시를 통째로 남기면 포스트 프로세스 볼륨이 돌릴 때마다 하나씩 늘었음. 105에서 고침).
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if assets.does_asset_exist(LEVEL):
    if not levels.load_level(LEVEL):
        raise RuntimeError(f"Could not load {LEVEL}")
    actors.destroy_actors([a for a in actors.get_all_level_actors()
                           if not isinstance(a, unreal.WorldSettings) and (not isinstance(a, unreal.Brush) or isinstance(a, unreal.Volume))])
elif not levels.new_level(LEVEL):
    raise RuntimeError(f"Could not create {LEVEL}")


def spawn(actor_class, label, location=unreal.Vector(0, 0, 0), rotation=unreal.Rotator(0, 0, 0)):
    actor = actors.spawn_actor_from_class(actor_class, location, rotation)
    actor.set_actor_label(label)
    return actor


# 바닥은 먼 지평선까지의 평면이다. 필드와 둘레는 MmoBuildMap이 만드는 땅(106. 높이 0 이상)이 덮으므로 그 아래(−20 cm)에 둬 겹쳐 깜빡이지 않게 한다.
floor = spawn(unreal.StaticMeshActor, "Floor", unreal.Vector(0, 0, -20))
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane.Plane"))
floor.static_mesh_component.set_material(0, ground)
floor.set_actor_scale3d(unreal.Vector(MAP_SIZE_METERS, MAP_SIZE_METERS, 1))

# 방향은 field_sun.py가 정한다. 최대 줌 거리에서도 원경이 그림자 범위에 든다.
sun = spawn(unreal.DirectionalLight, "Sun", unreal.Vector(0, 0, 1000))
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_editor_property("atmosphere_sun_light", True)
sun.light_component.set_editor_property("light_source_angle", 1.05)
sun.light_component.set_editor_property("dynamic_shadow_distance_movable_light", 7800.0)

# 화면 길이에 비례하면 줌에 따라 그림자가 늘어나므로 실제 길이를 쓴다.
sun.light_component.set_editor_property("contact_shadow_length_in_ws", True)
sun.light_component.set_editor_property("contact_shadow_length", 32.0)
sun.light_component.set_editor_property("contact_shadow_casting_intensity", 0.83)
runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "field_sun.py"))["apply"](sun)

spawn(unreal.SkyAtmosphere, "Sky")

sky_light = spawn(unreal.SkyLight, "SkyLight")
sky_light.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky_light.light_component.set_editor_property("real_time_capture", True)

# 하늘 메시(엔진 구, 지름 1 m)는 맵보다 크게 둔다. 그림자를 드리우지 않고 충돌도 없다.
sky_sphere = spawn(unreal.StaticMeshActor, "SkySphere")
sky_sphere.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere"))
sky_sphere.static_mesh_component.set_material(0, sky)
sky_sphere.static_mesh_component.set_editor_property("cast_shadow", False)
# 단단한 구라 충돌이 있으면 그 안에서 시작하는 카메라(스프링 암)의 선이 막혀 카메라가 캐릭터 안으로 당겨진다.
sky_sphere.static_mesh_component.set_collision_profile_name("NoCollision")
sky_sphere.set_actor_scale3d(unreal.Vector(MAP_SIZE_METERS * 2, MAP_SIZE_METERS * 2, MAP_SIZE_METERS * 2))

fog = spawn(unreal.ExponentialHeightFog, "Fog")

# 필드와 선택 회랑 모두 같은 볼륨을 쓴다. 색수차는 화면 외곽에서만 보인다.
post = spawn(unreal.PostProcessVolume, "PostProcess")
post.set_editor_property("unbound", True)
# 밝기와 색은 field_light.py에 모아 레벨을 다시 만들지 않고도 고친다.
runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "field_light.py"))["apply"](sun, sky_light, fog, post)

if not levels.save_current_level():
    raise RuntimeError(f"Could not save {LEVEL}")
unreal.log(f"Created {GROUND}, {SKY}, {PLACEHOLDER}, {LEVEL}")
