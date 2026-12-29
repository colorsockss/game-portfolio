#include "MmoMapChart.h"

#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SceneCaptureComponent2D.h"
#include "ContentStreaming.h"
#include "Engine/DirectionalLight.h"
#include "Engine/LocalFogVolume.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Game/MmoFieldLayout.h"
#include "Misc/Crc.h"
#include "Misc/PackageName.h"
#include "UI/MmoMapStamp.h"
#include "UObject/SavePackage.h"

namespace
{
	/** 한 장이 담는 폭(m). */
	constexpr int32 Tile = 60;
	/** 미니맵은 60 m를 180 px에 보여 주므로 1 m당 4 px면 1440p까지 흐려지지 않는다. */
	constexpr int32 Samples = UMmoMapStamp::PixelsPerMetre;
	/** 찍을 때는 네 배로 찍어 평균낸다. */
	constexpr int32 Fine = 4;

	void Lens(USceneCaptureComponent2D& Capture)
	{
		Capture.ProjectionType = ECameraProjectionMode::Orthographic;
		Capture.OrthoWidth = Tile * 100.f;
		Capture.CaptureSource = SCS_FinalColorLDR;
		Capture.bCaptureEveryFrame = false;
		Capture.bCaptureOnMovement = false;
		// 화면 가장자리의 어둠, 번짐, 안개가 장마다 되풀이되면 이음매가 보인다.
		Capture.ShowFlags.SetFog(false);
		Capture.ShowFlags.SetBloom(false);
		Capture.ShowFlags.SetVignette(false);
		Capture.ShowFlags.SetSceneColorFringe(false);
		Capture.ShowFlags.SetDepthOfField(false);
		Capture.ShowFlags.SetMotionBlur(false);
		Capture.ShowFlags.SetLocalExposure(false);
		Capture.ShowFlags.SetAntiAliasing(false);
		Capture.ShowFlags.SetEyeAdaptation(false);
	}

	/**
	 * 전투 구역 1–10번을 게임에서 볼 때의 색. 위에서 찍은 그림에는 구역의 조명과 색 보정이 없어 모두 회색으로 보이므로 다시 입힌다.
	 * 게임 화면의 평균색을 밝기 1로 맞춘 값이다. 조명(MmoBattleLighting.cpp)의 색을 바꾸면 함께 고친다.
	 */
	const FLinearColor Moods[] =
	{
		FLinearColor(1.14f, 1.07f, .25f), FLinearColor(.60f, 1.25f, .76f), FLinearColor(2.05f, .62f, .16f), FLinearColor(.40f, 1.18f, 1.65f),
		FLinearColor(1.61f, .75f, .67f), FLinearColor(.96f, .75f, 2.46f), FLinearColor(1.45f, 1.75f, 2.1f), FLinearColor(1.80f, .75f, .16f),
		FLinearColor(1.88f, .66f, .42f), FLinearColor(.90f, .90f, 1.79f)
	};
}

bool MmoMapChart::Bake(UWorld& World, const FMmoFieldLayout& Layout)
{
	if (!FApp::CanEverRender() || !IsAllowCommandletRendering() || Layout.Size % Tile)
	{
		UE_LOG(LogTemp, Error, TEXT("The field chart needs -AllowCommandletRendering without -nullrhi."));
		return false;
	}
	const int32 Side = Layout.Size * Samples;
	const int32 Wide = Tile * Samples;
	auto* Target = NewObject<UTextureRenderTarget2D>();
	Target->RenderTargetFormat = RTF_RGBA8_SRGB;
	Target->InitAutoFormat(Wide * Fine, Wide * Fine);
	ASceneCapture2D* Eye = World.SpawnActor<ASceneCapture2D>();
	USceneCaptureComponent2D& Capture = *Eye->GetCaptureComponent2D();
	Lens(Capture);
	Capture.TextureTarget = Target;
	for (TActorIterator<ALocalFogVolume> It(&World); It; ++It)
	{
		Capture.HiddenActors.Add(*It);
	}

	// 게임의 낮은 해는 긴 그림자로 지붕과 나무를 덮는다. 찍는 동안만 북서쪽 높은 곳에 둔다(레벨은 저장하지 않는다).
	TActorIterator<ADirectionalLight> Sun(&World);
	const FRotator Low = Sun ? Sun->GetActorRotation() : FRotator::ZeroRotator;
	if (Sun)
	{
		Sun->SetActorRotation(FRotator(-58., 135., 0.));
	}

	TArray<FColor> Land;
	Land.SetNumUninitialized(Side * Side);
	TArray<FColor> Shot;
	const int32 Count = Layout.Size / Tile;
	// 첫 바퀴는 텍스처와 셰이더를 불러오는 데 쓴다.
	for (const bool bKeep : { false, true })
	{
		for (int32 Row = 0; Row < Count; ++Row)
		{
			for (int32 Column = 0; Column < Count; ++Column)
			{
				// 월드의 X가 북쪽, Y가 동쪽이고 그림은 북서쪽 모서리부터 시작한다.
				const double North = Layout.Min + Layout.Size - (Row + .5) * Tile;
				const double East = Layout.Min + (Column + .5) * Tile;
				Eye->SetActorLocationAndRotation(FVector(North, East, 60.) * 100., FRotator(-90., 0., 0.));
				Capture.CaptureScene();
				if (!bKeep)
				{
					continue;
				}
				if (!Target->GameThread_GetRenderTargetResource()->ReadPixels(Shot) || Shot.Num() != FMath::Square(Wide * Fine))
				{
					UE_LOG(LogTemp, Error, TEXT("Could not read the field capture."));
					Eye->Destroy();
					return false;
				}
				for (int32 Y = 0; Y < Wide; ++Y)
				{
					for (int32 X = 0; X < Wide; ++X)
					{
						FLinearColor Sum(0.f, 0.f, 0.f, 0.f);
						for (int32 I = 0; I < Fine * Fine; ++I)
						{
							Sum += FLinearColor(Shot[(Y * Fine + I / Fine) * Wide * Fine + X * Fine + I % Fine]);
						}
						Land[(Row * Wide + Y) * Side + Column * Wide + X] = (Sum / float(Fine * Fine)).ToFColor(true);
					}
				}
			}
		}
		FlushRenderingCommands();
		FAssetCompilingManager::Get().FinishAllCompilation();
		IStreamingManager::Get().StreamAllResources(5.f);
	}
	Eye->Destroy();
	if (Sun)
	{
		Sun->SetActorRotation(Low);
	}

	UTexture2D* Mask = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Environment/T_GroundMask.T_GroundMask"));
	TArray64<uint8> Paths;
	if (!Mask || Mask->Source.GetFormat() != TSF_BGRA8 || !Mask->Source.GetMipData(Paths, 0))
	{
		UE_LOG(LogTemp, Error, TEXT("Expected a BGRA8 ground mask."));
		return false;
	}
	const int32 Across = Mask->Source.GetSizeX(), Down = Mask->Source.GetSizeY();

	// 표식과 이름이 올라가는 바탕이라 화면보다 어둡고 가라앉은 색으로 누르고, 전체 지도에서도 읽히는 큰 음영과 경계를 그림처럼 입힌다.
	const auto Noise = [](double E, double N, double Scale) { return FMath::PerlinNoise2D(FVector2D(E, N) / Scale); };
	const auto Hill = [&](double E, double N) { return Noise(E, N, 74.) + .5 * Noise(E + 91., N, 33.) + .22 * Noise(E, N + 57., 14.); };
	// 네모난 구역의 가장자리를 흔들어 물감이 번진 것처럼 만든다. 안쪽이 양수(m).
	const auto Inside = [&](const FIntRect& Rect, double E, double N, double Sway)
	{
		const double Depth = FMath::Min(FMath::Min(E - Rect.Min.X, Rect.Max.X - E), FMath::Min(N - Rect.Min.Y, Rect.Max.Y - N));
		return Depth + Sway * (Noise(E, N, 11.) + .6 * Noise(E + 31., N, 4.7));
	};
	const auto Blocked = [&](double E, double N)
	{
		// 칸의 가운데 사이를 이어 막힌 자리의 계단을 없앤다.
		const int32 X = FMath::FloorToInt32(E - .5), Y = FMath::FloorToInt32(N - .5);
		const auto At = [&](int32 I, int32 J) { return Layout.IsOpen(X + I, Y + J) ? 0. : 1.; };
		return FMath::BiLerp(At(0, 0), At(1, 0), At(0, 1), At(1, 1), E - .5 - X, N - .5 - Y);
	};
	// 구역마다 바닥의 밝기가 여섯 배까지 다르다. 표식이 어디서나 읽히게 같은 밝기로 맞춘다.
	double Levels[UE_ARRAY_COUNT(Moods)] = {};
	for (const FMmoFieldLayout::FZone& Zone : Layout.Zones)
	{
		if (Zone.Battle > 0)
		{
			double Sum = 0.;
			int32 Texels = 0;
			for (int32 N = Zone.Rect.Min.Y; N < Zone.Rect.Max.Y; ++N)
			{
				for (int32 E = Zone.Rect.Min.X; E < Zone.Rect.Max.X; ++E, ++Texels)
				{
					Sum += FLinearColor(Land[(Layout.Min + Layout.Size - 1 - N) * Samples * Side + (E - Layout.Min) * Samples]).GetLuminance();
				}
			}
			Levels[Zone.Battle - 1] = .2 / FMath::Max(Sum / Texels, .01);
		}
	}
	for (int32 I = 0; I < Land.Num(); ++I)
	{
		const int32 X = I % Side, Y = I / Side;
		int32 Nearest = 0;
		const double East = Layout.Min + (X + .5) / Samples, North = Layout.Min + Layout.Size - (Y + .5) / Samples;
		double Battle = -100., Harvest = -100., Town = -100.;
		for (const FMmoFieldLayout::FZone& Zone : Layout.Zones)
		{
			if (Zone.Battle > 0)
			{
				const double Depth = Inside(Zone.Rect, East, North, 5.);
				if (Depth > Battle)
				{
					Battle = Depth;
					Nearest = Zone.Battle - 1;
				}
			}
			else if (Zone.Kind == 3)
			{
				Harvest = FMath::Max(Harvest, Inside(Zone.Rect, East, North, 16.));
			}
			else if (Zone.Kind == 1)
			{
				Town = FMath::Max(Town, Inside(Zone.Rect, East, North, 0.));
			}
		}
		const float Arena = float(FMath::SmoothStep(-1.5, 2.5, Battle));
		const float Shut = float(Blocked(East, North));
		const FLinearColor Seen(Land[I]);
		// 전투 지역은 이름표만 한 크기로 보이므로 색을 돋우고, 들판은 낮은 언덕의 음영과 마른 땅의 색으로 가라앉힌다.
		FLinearColor Field = Seen.Desaturate(.42f) * FLinearColor(.66f, .70f, .60f);
		const double Slope = Hill(East - 3., North + 3.) - Hill(East, North);
		Field *= 1.f + FMath::Clamp(float(Slope) * 2.2f, -.26f, .28f);
		Field = FMath::Lerp(Field, FLinearColor(1.12f, .96f, .68f) * Field.GetLuminance(), .4f * float(FMath::SmoothStep(.05, .7, double(Noise(East + 200., North, 58.)))));
		// 숲과 담은 검은 얼룩 대신 짙은 녹색 덩어리로 남긴다.
		const FLinearColor Grove = FLinearColor(.40f, .53f, .27f) * (.12f + .62f * FMath::Sqrt(Seen.GetLuminance()));
		Field = FMath::Lerp(Field, Grove, Shut * .8f);
		// 마스크의 빨강은 맨흙(최대 0.74)과 그보다 높은 수레길이고, 그림은 남쪽부터 시작한다.
		const int32 Column = FMath::Min(X * Across / Side, Across - 1), Row = FMath::Min((Side - 1 - Y) * Down / Side, Down - 1);
		const float Road = FMath::Clamp((Paths[(int64(Row) * Across + Column) * 4 + 2] / 255.f - .74f) * 5.f, 0.f, 1.f) * (1.f - Shut);
		Field = FMath::Lerp(Field, FLinearColor(.70f, .53f, .31f), Road * .8f);
		Field = FMath::Lerp(Field, Field * FLinearColor(1.16f, .98f, .66f), float(FMath::SmoothStep(-7., 9., Harvest)));
		// 마을의 붉은 지붕과 밝은 광장은 제 색으로 둔다.
		Field = FMath::Lerp(Field, Seen * 1.12f, float(FMath::SmoothStep(-2., 0., Town)));
		// 구역을 두른 먹빛 테두리.
		Field *= 1.f - .62f * float(FMath::Exp(-FMath::Square(FMath::Min(Battle, 0.) / 4.2)));
		// 구역은 밝은 바닥 위에 막힌 자리만 어두운 덩어리로 남겨 길이 먼저 읽히게 한다.
		const float Lift = float(Levels[Nearest]);
		const FLinearColor Ground = FMath::Lerp(Seen * Lift, Moods[Nearest] * FMath::Pow(FMath::Min(Seen.GetLuminance() * Lift, .6f), .8f) * .92f, .78f) * (1.f - .58f * Shut);
		FLinearColor Light = FMath::Lerp(Field, Ground, Arena);
		Light *= .62f;
		const auto Press = [](float C) { return FMath::Pow(FMath::Max(C, 0.f), 1.2f); };
		Land[I] = FLinearColor(Press(Light.R), Press(Light.G), Press(Light.B)).ToFColor(true);
	}

	const FString Path = UMmoMapStamp::Package;
	UPackage* Package = CreatePackage(*Path);
	UTexture2D* Chart = LoadObject<UTexture2D>(nullptr, UMmoMapStamp::Path, nullptr, LOAD_NoWarn);
	if (!Chart)
	{
		Chart = NewObject<UTexture2D>(Package, TEXT("T_FieldChart"), RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Chart);
	}
	Chart->PreEditChange(nullptr);
	Chart->Source.Init(Side, Side, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Land.GetData()));
	Chart->SRGB = true;
	Chart->NeverStream = true;
	// 네 배 많은 픽셀을 이전의 무압축 그림과 비슷한 메모리에 담는다. 전체 지도는 크게 줄여 보이므로 밉을 만든다.
	Chart->CompressionSettings = TC_BC7;
	Chart->MipGenSettings = TMGS_Sharpen2;
	Chart->Filter = TF_Trilinear;
	Chart->PowerOfTwoMode = ETexturePowerOfTwoSetting::None;
	Chart->LODGroup = TEXTUREGROUP_UI;
	Chart->AddressX = TA_Clamp;
	Chart->AddressY = TA_Clamp;
	UMmoMapStamp* Stamp = Cast<UMmoMapStamp>(Chart->GetAssetUserDataOfClass(UMmoMapStamp::StaticClass()));
	if (!Stamp)
	{
		Stamp = NewObject<UMmoMapStamp>(Chart);
		Chart->AddAssetUserData(Stamp);
	}
	Stamp->GridCrc = FCrc::MemCrc32(Layout.MapPixels.GetData(), Layout.MapPixels.Num());
	Chart->PostEditChange();
	Chart->MarkPackageDirty();
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
	UE_LOG(LogTemp, Display, TEXT("Field chart %dx%d, checksum %08x"), Side, Side, Stamp->GridCrc);
	return UPackage::SavePackage(Package, Chart, *Filename, Args);
}
