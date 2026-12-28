#include "MmoBattleLighting.h"

#include "Components/BoxComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	struct FLighting
	{
		// 위치(m), 광색, 광도(cd). 광색과 안개색은 sRGB로 지정한다.
		FVector Source;
		FColor Light;
		float Intensity;
		FColor Haze;
		float Radial;
		float Ground;
		float Start;
		// 노출 보정과 화이트 밸런스(플레이 카메라가 암부를 누르므로 어두운 지역은 여기서 캐릭터가 보일 만큼 올린다), 암부와 명부의 선형 RGB 배율.
		float Bias;
		float Kelvin;
		FLinearColor Shadow;
		FLinearColor Highlight;
		float Saturation;
		float Contrast;
		// 풍경은 문턱 아래에 두고 그보다 밝은 이펙트와 불빛만 번지게 한다. 1을 크게 넘으면 섬광의 심이 흰 안개로 번져 이펙트의 모양을 덮는다.
		float Bloom;
		float Threshold;
		float Vignette;
		float Occlusion;
		float ShadowGamma = 1.f;
	};

	const FLighting& Profile(int32 Index)
	{
		static const FLighting Lights[] = {
			// 구릉. 낮은 밀짚색 햇살과 푸른 풀 그늘.
			{ {12,-14,19}, {248,234,164}, 1640, {218,232,180}, .092f,.037f,3090,
				.06f,6480, {.84f,1.01f,1.10f}, {1.07f,1.035f,.94f}, .96f,1.10f,.68f,2.36f,.56f,1.12f },
			// 고목림. 기본 시점의 캐릭터 앞 4.3m에만 안개가 겹치고 먼 나무는 더 깊이 잠긴다.
			{ {8,11,22}, {158,248,232}, 1960, {98,178,190}, .200f,.092f,3220,
				-.08f,6250, {.72f,.95f,1.20f}, {.88f,1.06f,1.13f}, .93f,1.13f,.97f,2.05f,.64f,1.18f },
			// 채석장. 황토 먼지와 황색이 도는 주황빛.
			{ {-11,9,16}, {255,184,88}, 1400, {238,168,98}, .164f,.072f,2810,
				.04f,6960, {.82f,.89f,1.12f}, {1.12f,1.05f,.84f}, .93f,1.11f,.77f,2.42f,.60f,1.2f },
			// 여울. 물 위에서 돌아오는 청록색 반사광과 해무.
			{ {-10,-16,12}, {148,228,255}, 1980, {178,221,239}, .182f,.093f,2760,
				.16f,6260, {.80f,1.02f,1.17f}, {1.04f,1.05f,1.06f}, 1.0f,1.11f,.88f,2.32f,.52f,1.02f,1.06f },
			// 수도원. 장미창에서 비친 살구색과 라벤더색 그늘.
			{ {-11,-7,16}, {255,190,204}, 1580, {250,204,216}, .120f,.058f,3020,
				.12f,6560, {.97f,.92f,1.10f}, {1.13f,1.0f,1.0f}, .93f,1.13f,.9f,2.17f,.56f,1.16f,1.03f },
			// 늪지. 물가의 자줏빛 저층 안개와 옥색 도깨비불.
			{ {10,-9,13}, {100,246,206}, 980, {158,106,212}, .238f,.123f,2650,
				.34f,6100, {.90f,.82f,1.19f}, {.98f,1.05f,1.11f}, .90f,1.11f,1.1f,2.18f,.64f,1.16f },
			// 설원. 청회색 그림자를 두고, 자동 노출이 흰 눈을 회색으로 누르는 만큼 광량을 되돌린다.
			{ {-7,-8,21}, {199,229,255}, 2050, {202,226,252}, .213f,.086f,2860,
				1.22f,6150, {.77f,.96f,1.19f}, {1.03f,1.06f,1.11f}, .92f,1.12f,.79f,2.63f,.56f,1.12f,1.03f },
			// 왕릉. 뜨거운 모래빛과 청금석 음영.
			{ {14,-5,17}, {255,211,122}, 1380, {246,200,125}, .142f,.065f,2980,
				.02f,6880, {.84f,.94f,1.20f}, {1.12f,1.045f,.84f}, .98f,1.12f,.77f,2.48f,.56f,1.2f },
			// 용광로. 아래에서 반사된 용철의 주황색과 청회색 매연.
			{ {5,-10,9}, {255,104,40}, 1000, {134,146,165}, .241f,.056f,2780,
				-.04f,6600, {.80f,.90f,1.17f}, {1.13f,.95f,.81f}, .98f,1.13f,1.1f,2.76f,.62f,1.18f },
			// 성좌궁. 별자리의 금색 선을 보존하는 은청색 역광.
			{ {11,7,18}, {149,166,255}, 1960, {126,141,224}, .160f,.051f,3060,
				-.04f,6140, {.88f,.88f,1.19f}, {1.07f,1.035f,1.10f}, .93f,1.13f,.99f,2.32f,.58f,1.14f }
		};
		check(Index >= 1 && Index <= UE_ARRAY_COUNT(Lights));
		return Lights[Index - 1];
	}
}

void MmoBattleLighting::ApplyMist(ULocalFogVolumeComponent& Mist, int32 Index)
{
	const FLighting& P = Profile(Index);
	Mist.FogAlbedo = FLinearColor::FromSRGBColor(P.Haze);
	Mist.RadialFogExtinction = P.Radial;
	Mist.HeightFogExtinction = P.Ground;
	Mist.HeightFogFalloff = 320.f;
	Mist.FogPhaseG = .15f;
	Mist.FogStartDistance = P.Start;
}

void MmoBattleLighting::ConfigureFill(USpotLightComponent& Fill, int32 Index)
{
	const FLighting& P = Profile(Index);
	Fill.SetIntensity(P.Intensity);
	Fill.SetLightColor(FLinearColor::FromSRGBColor(P.Light));
	// 젖은 모래와 물에서 반사광이 한 덩어리로 번지지 않게 한다.
	Fill.SetSpecularScale(Index == 4 || Index == 6 ? .44f : .68f);
}

void MmoBattleLighting::Apply(AActor& Floor, int32 Index)
{
	const FLighting& P = Profile(Index);
	// 공통 태양으로 그림자를 통일하고 구역마다 그림자 없는 보조광 하나를 얹는다.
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
	Fill->SetInnerConeAngle(23.f);
	Fill->SetOuterConeAngle(56.f);
	Fill->SetAttenuationRadius(4620.f);
	Fill->SetSoftSourceRadius(140.f);
	Fill->SetMaxDrawDistance(9200.f);
	Floor.AddInstanceComponent(Fill);
	Fill->RegisterComponent();

	UBoxComponent* Box = NewObject<UBoxComponent>(&Floor, TEXT("GradeBounds"));
	Box->SetMobility(EComponentMobility::Static);
	Box->SetupAttachment(Floor.GetRootComponent());
	Box->SetAbsolute(false, false, true);
	Box->InitBoxExtent(FVector(4050., 4050., 6000.));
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
	Volume->Settings.AutoExposureBias = .07f;
	Volume->Settings.bOverride_VignetteIntensity = true;
	Volume->Settings.VignetteIntensity = .58f;
	Town.AddInstanceComponent(Volume);
	Volume->RegisterComponent();
}

void MmoBattleLighting::ConfigureGrade(UPostProcessComponent& Volume, UBoxComponent& Bounds, int32 Index)
{
	ConfigureBounds(Bounds);
	const FLighting& P = Profile(Index);
	Volume.bUnbound = false;
	Volume.Priority = 11.f;
	Volume.BlendRadius = 790.f;
	auto& PP = Volume.Settings;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = P.Bias;
	PP.bOverride_WhiteTemp = true;
	PP.WhiteTemp = P.Kelvin;
	PP.bOverride_ColorGammaShadows = true;
	PP.ColorGammaShadows = FVector4(1., 1., 1., P.ShadowGamma);
	PP.bOverride_ColorGainShadows = true;
	PP.ColorGainShadows = FVector4(P.Shadow.R, P.Shadow.G, P.Shadow.B, 1.);
	PP.bOverride_ColorGainHighlights = true;
	PP.ColorGainHighlights = FVector4(P.Highlight.R, P.Highlight.G, P.Highlight.B, 1.);
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(1., 1., 1., P.Saturation);
	PP.bOverride_ColorContrast = true;
	PP.ColorContrast = FVector4(1., 1., 1., P.Contrast);
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = P.Bloom;
	PP.bOverride_BloomThreshold = true;
	PP.BloomThreshold = P.Threshold;
	PP.bOverride_BloomSizeScale = true;
	PP.BloomSizeScale = 1.f;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = P.Vignette + .12f;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = .22f;
	PP.bOverride_ChromaticAberrationStartOffset = true;
	PP.ChromaticAberrationStartOffset = .78f;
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
	PP.LocalExposureDetailStrength = 1.14f;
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
