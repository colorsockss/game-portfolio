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
		// 노출 보정과 화이트 밸런스, 암부와 명부의 선형 RGB 배율.
		float Bias;
		float Kelvin;
		FLinearColor Shadow;
		FLinearColor Highlight;
		float Saturation;
		float Contrast;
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
			{ {12,-14,19}, {255,226,155}, 1750, {252,230,176}, .105f,.043f,2850,
				.27f,6710, {.87f,1.03f,1.11f}, {1.10f,1.035f,.91f}, .89f,1.06f,.86f,1.08f,.47f,.90f },
			// 고목림. 기본 시점의 캐릭터 앞 5.1m에만 안개가 겹치고 먼 나무는 더 깊이 잠긴다.
			{ {8,11,22}, {158,255,204}, 1880, {104,192,174}, .323f,.143f,3140,
				-.39f,6150, {.72f,.97f,1.12f}, {.86f,1.12f,1.06f}, .80f,1.09f,1.23f,.74f,.63f,1.f },
			// 채석장. 황토 먼지와 황색이 도는 주황빛.
			{ {-11,9,16}, {255,182,82}, 1630, {241,167,93}, .183f,.084f,2520,
				.09f,7080, {.91f,.89f,1.04f}, {1.15f,1.065f,.80f}, .88f,1.085f,.91f,1.13f,.54f,1.f },
			// 여울. 물 위에서 돌아오는 청록색 반사광과 해무.
			{ {-10,-16,12}, {145,228,255}, 2980, {180,224,241}, .204f,.115f,2410,
				.48f,6210, {.81f,1.035f,1.17f}, {1.04f,1.07f,1.10f}, .93f,1.065f,1.07f,.94f,.42f,.79f,1.12f },
			// 수도원. 장미창에서 비친 살구색과 라벤더색 그늘.
			{ {-11,-7,16}, {255,184,204}, 1890, {255,203,217}, .149f,.068f,2680,
				.39f,6610, {.99f,.92f,1.13f}, {1.14f,.995f,1.08f}, .84f,1.05f,1.19f,.84f,.51f,.90f,1.055f },
			// 늪지. 물가의 자줏빛 저층 안개와 옥색 도깨비불.
			{ {10,-9,13}, {92,248,205}, 860, {164,105,218}, .253f,.132f,2260,
				-.39f,6010, {.91f,.81f,1.18f}, {.96f,1.06f,1.13f}, .78f,1.085f,1.25f,.88f,.65f,.96f },
			// 설원. 청회색 그림자에 눈의 광량을 되돌려 얼음의 윤곽을 남긴다.
			{ {-7,-8,21}, {199,229,255}, 2840, {202,226,252}, .233f,.098f,2330,
				1.03f,6150, {.78f,.96f,1.19f}, {1.035f,1.065f,1.12f}, .76f,1.09f,1.02f,1.32f,.46f,.85f,1.065f },
			// 왕릉. 뜨거운 모래빛과 청금석 음영.
			{ {14,-5,17}, {255,210,119}, 1740, {248,200,123}, .166f,.076f,2610,
				.38f,6910, {.92f,.965f,1.16f}, {1.13f,1.045f,.86f}, .86f,1.105f,.93f,1.16f,.51f,1.f },
			// 용광로. 아래에서 반사된 용철의 주황색과 청회색 매연.
			{ {5,-10,9}, {255,101,37}, 840, {134,146,165}, .259f,.065f,2490,
				-.63f,6700, {.86f,.91f,1.09f}, {1.14f,.94f,.81f}, .89f,1.12f,1.35f,1.42f,.60f,1.f },
			// 성좌궁. 별자리의 금색 선을 보존하는 은청색 역광.
			{ {11,7,18}, {147,164,255}, 2120, {126,141,229}, .196f,.061f,2690,
				-.30f,6120, {.89f,.88f,1.19f}, {1.075f,1.04f,1.14f}, .84f,1.095f,1.28f,.95f,.58f,.93f }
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
	Fill->SetIntensity(P.Intensity);
	Fill->SetLightColor(FLinearColor::FromSRGBColor(P.Light));
	Fill->SetInnerConeAngle(23.f);
	Fill->SetOuterConeAngle(56.f);
	Fill->SetAttenuationRadius(4620.f);
	Fill->SetSoftSourceRadius(140.f);
	Fill->SetSpecularScale(.55f);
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

void MmoBattleLighting::ConfigureGrade(UPostProcessComponent& Volume, UBoxComponent& Bounds, int32 Index)
{
	// 5.8의 EncompassesPoint는 부모의 물리 도형으로 거리를 잰다. 도형은 남기되 이동·카메라·조준을 막지 않는다.
	Bounds.SetCanEverAffectNavigation(false);
	Bounds.SetGenerateOverlapEvents(false);
	Bounds.SetCollisionResponseToAllChannels(ECR_Ignore);
	Bounds.SetCollisionEnabled(ECollisionEnabled::QueryOnly);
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
	PP.BloomSizeScale = 1.08f;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = P.Vignette;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = .14f;
	PP.bOverride_ChromaticAberrationStartOffset = true;
	PP.ChromaticAberrationStartOffset = .78f;
	PP.bOverride_AmbientOcclusionIntensity = true;
	PP.AmbientOcclusionIntensity = P.Occlusion;
	PP.bOverride_AmbientOcclusionRadius = true;
	PP.AmbientOcclusionRadius = 70.f + 20.f * P.Occlusion;
	PP.bOverride_AmbientOcclusionPower = true;
	PP.AmbientOcclusionPower = 1.95f;
	PP.bOverride_LocalExposureHighlightContrastScale = true;
	PP.LocalExposureHighlightContrastScale = Index == 9 || Index == 7 ? .69f : .83f;
	PP.bOverride_LocalExposureShadowContrastScale = true;
	PP.LocalExposureShadowContrastScale = .76f;
	PP.bOverride_LocalExposureDetailStrength = true;
	PP.LocalExposureDetailStrength = 1.10f;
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
