#include "MmoBattleLighting.h"

#include "Components/BoxComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/LocalFogVolume.h"
#include "GameFramework/Actor.h"

namespace
{
	struct FLighting
	{
		// 위치(m), 광색, 광도(cd). 광색과 안개색은 sRGB로 지정한다.
		FVector Source;
		FColor Light;
		float Intensity;
		// 땅에 깔린 안개의 색과 바닥까지 내려다볼 때 잃는 빛(광학 두께).
		FColor Haze;
		float Veil;
		// 노출 보정과 화이트 밸런스(플레이 카메라가 암부를 누르므로 어두운 지역은 여기서 캐릭터가 보일 만큼 올린다), 암부와 명부의 선형 RGB 배율.
		float Bias;
		float Kelvin;
		FLinearColor Shadow;
		FLinearColor Highlight;
		float Saturation;
		float Contrast;
		float Occlusion;
		float ShadowGamma = 1.f;
		// 화면 전체의 색 배율. 풀밭의 초록을 ROM의 올리브빛으로 옮긴다.
		FLinearColor Tone = FLinearColor::White;
	};

	const FLighting& Profile(int32 Index)
	{
		// 구릉, 고목림, 수도원이 기준이다(사용자, 2027-01-01). 세 맵은 공기와 그늘이 그 맵의 주인공(꽃밭, 숲, 벚꽃) 색으로 묶이고, 밝은 곳은 땅보다 옅고, 빛줄기가 비껴든다.
		// 나머지의 안개와 빛도 docs/art-quality.md의 테마 색을 따른다. 안개를 한 가지 색으로 통일하면 맵이 서로 비슷해진다.
		static const FLighting Lights[] = {
			// 구릉. 낮은 밀짚색 햇살과 푸른 풀 그늘.
			{ {12,-14,19}, {248,234,164}, 490, {218,232,180}, .54f,
				-.26f,6480, {.84f,1.01f,1.10f}, {1.07f,1.035f,.94f}, .96f,1.10f,1.12f,1.f, {1.08f,.98f,.96f} },
			// 고목림. 먼 나무가 청록 안개에 잠긴다.
			{ {8,11,22}, {158,248,232}, 590, {98,178,190}, .20f,
				-.84f,6250, {.72f,.95f,1.20f}, {.88f,1.06f,1.13f}, .93f,1.13f,1.18f },
			// 채석장. 황토 먼지에 걸러진 볕. 빛까지 주황이면 땅의 붉은색이 타서 먼지가 보이지 않는다.
			{ {-11,9,16}, {255,222,178}, 420, {228,158,118}, .86f,
				-.36f,6560, {.82f,.89f,1.12f}, {1.06f,1.03f,.96f}, .80f,1.11f,1.2f },
			// 여울. 물 위에서 돌아오는 옅은 물빛 반사광과 해무.
			{ {-10,-16,12}, {220,238,242}, 590, {140,214,226}, .88f,
				.44f,6260, {.80f,1.02f,1.17f}, {1.04f,1.05f,1.06f}, .86f,1.11f,1.02f,1.06f },
			// 수도원. 장미창에서 비친 살구색과 라벤더색 그늘.
			{ {-11,-7,16}, {255,190,204}, 470, {250,204,216}, .84f,
				-.02f,6560, {.97f,.92f,1.10f}, {1.13f,1.0f,1.0f}, .93f,1.13f,1.16f,1.03f },
			// 늪지. 물가의 자줏빛 안개와 옥색 도깨비불.
			{ {10,-9,13}, {110,244,208}, 290, {146,98,220}, .98f,
				-.31f,6100, {.90f,.82f,1.19f}, {.96f,1.02f,1.15f}, .86f,1.11f,1.16f,1.f, {.96f,.95f,1.09f} },
			// 설원. 푸른 눈안개. 화면이 거의 눈이라 자동 노출이 회색으로 눌러, 여울·왕릉과 함께 노출을 올린다.
			{ {-7,-8,21}, {199,229,255}, 620, {178,206,246}, .81f,
				.94f,6150, {.77f,.96f,1.19f}, {1.05f,1.03f,1.0f}, .92f,1.12f,1.12f,1.03f, {.94f,.99f,1.05f} },
			// 왕릉. 모래 먼지에 바랜 볕과 청금석 음영. 설원처럼 화면이 거의 모래라 노출을 올린다.
			{ {14,-5,17}, {255,232,186}, 410, {242,206,140}, .90f,
				.38f,6580, {.84f,.94f,1.20f}, {1.07f,1.03f,.95f}, .80f,1.12f,1.2f },
			// 용광로. 아래에서 반사된 용철의 주황색이 매연을 물들인다.
			{ {5,-10,9}, {255,150,96}, 300, {206,112,70}, .75f,
				-.78f,6600, {.80f,.90f,1.17f}, {1.13f,.95f,.81f}, .89f,1.13f,1.18f },
			// 성좌궁. 별자리의 금색 선을 보존하는 은청색 역광.
			{ {11,7,18}, {149,166,255}, 8850, {132,152,244}, .95f,
				-.01f,6140, {.88f,.88f,1.19f}, {1.07f,1.035f,1.10f}, .93f,1.13f,1.14f }
		};
		check(Index >= 1 && Index <= UE_ARRAY_COUNT(Lights));
		return Lights[Index - 1];
	}
}

void MmoBattleLighting::ApplyMist(ULocalFogVolumeComponent& Mist, int32 Index)
{
	// 캐릭터의 뒤부터 쌓이는 공기다. 가까운 땅과 캐릭터는 또렷하고 화면 위쪽의 먼 곳만 옅게 묻힌다(ROM의 들판과 성). 시작 거리는 카메라를 따라간다(AMmoCharacter::Tick).
	const FTransform& Volume = Mist.GetComponentTransform();
	const double Radius = ULocalFogVolumeComponent::GetBaseVolumeSize() * Volume.GetMaximumAxisScale();
	constexpr double Layer = 400.;
	const double Base = Index == FieldMist ? 150. : 0.;
	Mist.HeightFogExtinction = .26f * (Index == FieldMist ? .76f : Index == TownMist ? .45f : Profile(Index).Veil);
	Mist.HeightFogFalloff = float(100. * Radius / Layer);
	Mist.HeightFogOffset = float((Base - Volume.GetLocation().Z) / Radius);
	// 공 모양의 농도는 높이 층과 곱해진다. 금방 가득 차게 두어 공의 가장자리에서만 옅어진다.
	Mist.RadialFogExtinction = 3.f;
	// 들판의 공기는 풀빛, 마을은 포석의 청회색이다.
	Mist.FogAlbedo = FLinearColor::FromSRGBColor(Index == FieldMist ? FColor(200, 226, 180) : Index == TownMist ? FColor(206, 218, 236) : Profile(Index).Haze) * .5f;
	Mist.FogPhaseG = .15f;
	Mist.FogStartDistance = 1400.f;
}

void MmoBattleLighting::KeepMistOut(ALocalFogVolume& Field, const FVector& Zone)
{
	// 들판의 밝은 안개가 더 낮고 어두운 전투 구역까지 들어오면 바닥이 보이지 않는다. 구역의 반지름(30 m) 앞까지 밀어낸다.
	const FVector2D Away(Field.GetActorLocation() - Zone);
	const double Overlap = Field.GetActorScale3D().X * ULocalFogVolumeComponent::GetBaseVolumeSize() + 3000. - Away.Size();
	if (Overlap > 0.)
	{
		Field.AddActorWorldOffset(FVector(Away.GetSafeNormal() * Overlap, 0.));
		Field.GetComponent()->MarkRenderStateDirty();
	}
}

void MmoBattleLighting::ConfigureFill(USpotLightComponent& Fill, int32 Index)
{
	const FLighting& P = Profile(Index);
	Fill.SetIntensity(P.Intensity);
	Fill.SetLightColor(FLinearColor::FromSRGBColor(P.Light));
	// 성좌궁만 좁게 모아 별자리 위에 달빛이 고이게 한다. ROM의 홀처럼 빛이 떨어지는 자리만 하얗게 뜨고 둘레는 가라앉는다.
	Fill.SetInnerConeAngle(Index == 10 ? 9.f : 23.f);
	Fill.SetOuterConeAngle(Index == 10 ? 17.f : 56.f);
	// 젖은 모래와 물에서 반사광이 한 덩어리로 번지지 않게 한다.
	Fill.SetSpecularScale(Index == 4 || Index == 6 ? .44f : .68f);
}

void MmoBattleLighting::Apply(AActor& Floor, int32 Index)
{
	const FLighting& P = Profile(Index);
	// 공통 태양으로 그림자를 통일하고 구역마다 그림자 없는 보조광 하나를 얹는다. 보조광이 세면 태양의 그림자가 묻힌다.
	// 바닥의 가로·세로 확대율을 광원의 거리나 원뿔에 적용하지 않는다.
	auto* Fill = NewObject<USpotLightComponent>(&Floor, TEXT("FieldFill"));
	Fill->SetupAttachment(Floor.GetRootComponent());
	Fill->SetAbsolute(false, true, true);
	Fill->SetRelativeLocation(P.Source * 100. / Floor.GetActorScale3D());
	Fill->SetWorldRotation((-P.Source).Rotation());
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetCastShadows(false);
	Fill->SetIntensityUnits(ELightUnits::Candelas);
	ConfigureFill(*Fill, Index);
	Fill->SetAttenuationRadius(4620.f);
	Fill->SetSoftSourceRadius(140.f);
	Fill->SetMaxDrawDistance(9200.f);
	Floor.AddInstanceComponent(Fill);
	Fill->RegisterComponent();

	UBoxComponent* Box = NewObject<UBoxComponent>(&Floor, TEXT("GradeBounds"));
	Box->SetMobility(EComponentMobility::Static);
	Box->SetupAttachment(Floor.GetRootComponent());
	Box->SetAbsolute(false, false, true);
	Floor.AddInstanceComponent(Box);
	auto* Volume = NewObject<UPostProcessComponent>(&Floor, TEXT("FieldGrade"));
	Volume->SetupAttachment(Box);
	ConfigureGrade(*Volume, *Box, Index);
	Box->RegisterComponent();
	Floor.AddInstanceComponent(Volume);
	Volume->RegisterComponent();
}

static void ConfigureBounds(UBoxComponent& Bounds)
{
	// 5.8의 EncompassesPoint는 부모의 물리 도형으로 거리를 잰다. 도형은 남기되 이동·카메라·조준을 막지 않는다.
	Bounds.SetCanEverAffectNavigation(false);
	Bounds.SetGenerateOverlapEvents(false);
	Bounds.SetCollisionResponseToAllChannels(ECR_Ignore);
	Bounds.SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

void MmoBattleLighting::ApplyTown(AActor& Town, const FVector& Extent)
{
	auto* Box = NewObject<UBoxComponent>(&Town, TEXT("GradeBounds"));
	Box->SetMobility(EComponentMobility::Static);
	Box->InitBoxExtent(Extent);
	ConfigureBounds(*Box);
	Town.SetRootComponent(Box);
	Town.AddInstanceComponent(Box);
	Box->RegisterComponent();
	auto* Volume = NewObject<UPostProcessComponent>(&Town, TEXT("TownGrade"));
	Volume->SetupAttachment(Box);
	Volume->bUnbound = false;
	Volume->Priority = 10.f;
	Volume->BlendRadius = 900.f;
	// 넓은 돌바닥은 자동 노출이 눌러 어둡다. 사람이 모이는 곳은 전투 지역보다 한 단계 밝게 둔다.
	Volume->Settings.bOverride_AutoExposureBias = true;
	Volume->Settings.AutoExposureBias = -.05f;
	// 그늘은 포석의 청회색, 밝은 곳은 등불의 노란색.
	Volume->Settings.bOverride_ColorGain = Volume->Settings.bOverride_ColorGainShadows = Volume->Settings.bOverride_ColorGainHighlights = true;
	Volume->Settings.ColorGain = FVector4(1.07, .985, .975, 1.);
	Volume->Settings.ColorGainShadows = FVector4(.86, .97, 1.14, 1.);
	Volume->Settings.ColorGainHighlights = FVector4(1.06, 1.02, .97, 1.);
	Town.AddInstanceComponent(Volume);
	Volume->RegisterComponent();
}

void MmoBattleLighting::ConfigureGrade(UPostProcessComponent& Volume, UBoxComponent& Bounds, int32 Index)
{
	ConfigureBounds(Bounds);
	Bounds.SetBoxExtent(FVector(3050., 3050., 6000.));
	Bounds.SetRelativeLocation(Bounds.GetAttachParent()->GetComponentTransform().InverseTransformVector(MmoBattleLighting::CameraOffset));
	const FLighting& P = Profile(Index);
	Volume.bUnbound = false;
	Volume.Priority = 11.f;
	// 지면이 섞이는 폭과 비슷하게 넓혀, 밝은 구역의 노출이 바깥 풀밭까지 남지 않게 한다.
	Volume.BlendRadius = 1700.f;
	auto& PP = Volume.Settings;
	// 풀·물·눈은 잔결을 눌러 공기가 낀 듯 부드럽게 하고, 돌과 바위는 결과 어두운 틈을 살린다. ROM도 들판은 부드럽고 성과 지하는 또렷하다.
	// 순서는 풀밭, 바위와 모래(광산·정원·유적), 돌로 지은 실내(용광로·성좌궁)다.
	const int32 Ground = Index >= 9 ? 2 : Index == 3 || Index == 5 || Index == 8 ? 1 : 0;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = P.Bias - (Ground == 2 ? .2f : Ground == 1 ? .25f : .4f);
	PP.bOverride_WhiteTemp = true;
	PP.WhiteTemp = P.Kelvin;
	PP.bOverride_ColorGammaShadows = true;
	PP.ColorGammaShadows = FVector4(1., 1., 1., P.ShadowGamma);
	PP.bOverride_ColorGainShadows = true;
	// 그늘은 땅의 색을 진하게 띤다. 푸르게 물들이거나 회색으로 띄우면 색이 죽는다. 빛이 적은 고목림·채석장·늪지·용광로는 ROM의 던전처럼 검게 가라앉힌다.
	const bool bDim = Index == 2 || Index == 3 || Index == 6 || Index == 9;
	const FLinearColor Shade = FMath::Lerp(FLinearColor::White, P.Shadow, .4f) * (bDim ? .7f : Index == 10 ? .8f : .95f);
	PP.ColorGainShadows = FVector4(Shade.R, Shade.G, Shade.B, 1.);
	PP.bOverride_ColorSaturationShadows = true;
	PP.ColorSaturationShadows = FVector4(1., 1., 1., 1.3);
	PP.bOverride_ColorGainHighlights = true;
	PP.ColorGainHighlights = FVector4(P.Highlight.R, P.Highlight.G, P.Highlight.B, 1.);
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(1., 1., 1., P.Saturation * .9f);
	PP.bOverride_ColorSaturationHighlights = true;
	PP.ColorSaturationHighlights = FVector4(1., 1., 1., 1.4);
	PP.bOverride_ColorGain = true;
	PP.ColorGain = FVector4(P.Tone.R, P.Tone.G, P.Tone.B, 1.);
	PP.bOverride_ColorContrast = true;
	PP.ColorContrast = FVector4(1., 1., 1., P.Contrast * (Ground == 2 ? 1.12f : Ground == 1 ? 1.03f : .9f));
	// 블룸과 비네팅은 모든 맵이 같으므로 field_light.py의 공용 설정에만 둔다. 같은 이펙트는 어디서나 같은 만큼 번지고, 어두운 맵의 또렷함은 노출에서 나온다.
	PP.bOverride_BloomIntensity = PP.bOverride_BloomThreshold = PP.bOverride_BloomSizeScale = false;
	PP.bOverride_VignetteIntensity = false;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = 0.f;
	PP.bOverride_AmbientOcclusionIntensity = true;
	PP.AmbientOcclusionIntensity = P.Occlusion;
	PP.bOverride_AmbientOcclusionRadius = true;
	PP.AmbientOcclusionRadius = 70.f + 20.f * P.Occlusion;
	PP.bOverride_AmbientOcclusionPower = true;
	PP.AmbientOcclusionPower = 1.95f;
	PP.bOverride_LocalExposureHighlightContrastScale = true;
	PP.LocalExposureHighlightContrastScale = Index == 9 || Index == 7 ? .72f : .88f;
	PP.bOverride_LocalExposureShadowContrastScale = true;
	PP.LocalExposureShadowContrastScale = Index == 2 || Index == 6 ? .78f : .84f;
	PP.bOverride_LocalExposureDetailStrength = true;
	// 눈은 밝아서 결을 누르면 발자국까지 지워진다.
	PP.LocalExposureDetailStrength = Index == 7 ? 1.f : Ground == 2 ? .7f : Ground == 1 ? .6f : .4f;
	PP.bOverride_ScreenSpaceReflectionIntensity = true;
	PP.ScreenSpaceReflectionIntensity = Index == 4 || Index == 6 ? 85.f : 53.f;
	PP.bOverride_ScreenSpaceReflectionMaxRoughness = true;
	PP.ScreenSpaceReflectionMaxRoughness = Index == 4 || Index == 6 ? .66f : .48f;
	PP.bOverride_MotionBlurAmount = true;
	PP.MotionBlurAmount = 0.f;
	PP.bOverride_LensFlareIntensity = true;
	PP.LensFlareIntensity = 0.f;
	PP.bOverride_FilmGrainIntensity = true;
	PP.FilmGrainIntensity = 0.f;
}
