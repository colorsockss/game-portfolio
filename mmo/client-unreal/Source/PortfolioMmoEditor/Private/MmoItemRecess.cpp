#include "MmoItemRecess.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "UObject/SavePackage.h"

namespace
{
	// 칸 한 변을 64로 놓고 광원은 왼쪽 위에 둔다. 중앙의 압인과 분리된 네 귀만 밝힌다.
	FColor RecessSample(float X, float Y, float Grain)
	{
		const float U = FMath::Abs(X);
		const float V = FMath::Abs(Y);
		const float Corner = 58.f - U - V;
		const float Side = 32.f - FMath::Max(U, V);
		const float Distance = FMath::Min(Side, Corner * .7071f);
		const float Light = (U > V ? X : Y) > 0 ? 1.f : .23f;
		const float Well = FMath::SmoothStep(.5f, 11.f, Distance);
		const float Nap = 1.f - FMath::SmoothStep(6.f, 35.f, FMath::Sqrt(X * X + (Y - 8.f) * (Y - 8.f)));
		// 고정된 명암만 사용해 빈칸이 선택되거나 등급이 생긴 것처럼 보이지 않게 한다.
		const float Imprint = U + V;
		const float Ridge = 1.f - FMath::SmoothStep(.32f, 1.05f, FMath::Abs(Imprint - 8.f));
		const float Bud = 1.f - FMath::SmoothStep(1.f, 3.6f, Imprint);
		const float Relief = Ridge * (Y > -X ? .84f : -.56f) + .66f * Bud;
		const float Value = .42f + .45f * Well + .41f * Nap + .24f * Grain + .26f * Relief;
		FVector3f Color = FVector3f(23, 24, 27) * Value + FVector3f(4, 1, 0) * Well;
		const FVector3f Brass(146, 106, 61);
		if (Distance < 0)
		{
			Color = FVector3f(15, 12, 12);
		}
		else if (Distance < 1.4f)
		{
			const float Rim = .16f + Light * (.23f + .15f * Grain);
			Color = Brass * Rim;
		}
		else if (Distance < 2.5f)
		{
			Color = FVector3f(11, 9, 10);
		}
		// 사선 모서리의 금속 쐐기는 등급색을 표시하는 테두리 안쪽에 놓는다.
		const float Dart = FMath::Abs(Corner - 4.5f) + .23f * FMath::Abs(U - V);
		if (Dart < 2.8f)
		{
			Color = Brass * (.41f + .19f * (1.f - Light) + .37f * (1.f - Dart / 2.8f));
		}
		return FColor(FMath::RoundToInt(Color.X), FMath::RoundToInt(Color.Y), FMath::RoundToInt(Color.Z));
	}

	/** 구운 그림을 /Game/UI/Art/<Name>에 저장한다. */
	UTexture2D* SaveArt(const TCHAR* Name, int32 Side, const TArray<FColor>& Pixels)
	{
		const FString Path = FString(TEXT("/Game/UI/Art/")) + Name;
		UPackage* Package = CreatePackage(*Path);
		Package->FullyLoad();
		UTexture2D* Texture = FindObject<UTexture2D>(Package, Name);
		if (!Texture)
		{
			Texture = NewObject<UTexture2D>(Package, Name, RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Texture);
		}
		Texture->PreEditChange(nullptr);
		Texture->Source.Init(Side, Side, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
		Texture->SRGB = true;
		Texture->LODGroup = TEXTUREGROUP_UI;
		Texture->Filter = TF_Trilinear;
		Texture->NeverStream = true;
		Texture->CompressionSettings = TC_EditorIcon;
		Texture->MipGenSettings = TMGS_SimpleAverage;
		Texture->AddressX = Texture->AddressY = TA_Clamp;
		Texture->PostEditChange();
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
		return UPackage::SavePackage(Package, Texture, *Filename, Args) ? Texture : nullptr;
	}

	// 한 변이 64인 금속 판. 네 귀(16)는 늘어나지 않고 가운데만 늘어난다. 빛은 칸과 같이 왼쪽 위에서 온다.
	FColor PlateSample(float X, float Y, float Grain, const FVector3f& Body, const FVector3f& Rim)
	{
		const float U = FMath::Abs(X);
		const float V = FMath::Abs(Y);
		const float Cut = (59.f - U - V) * .7071f;
		const float Distance = FMath::Min(32.f - FMath::Max(U, V), Cut);
		if (Distance < 0.f)
		{
			return FColor(0, 0, 0, 0);
		}
		// 테두리가 보는 방향: 위와 왼쪽이 밝고 아래와 오른쪽이 어둡다.
		const FVector2f Face = Cut < 32.f - FMath::Max(U, V) ? FVector2f(FMath::Sign(X), FMath::Sign(Y)) * .7071f : U > V ? FVector2f(FMath::Sign(X), 0.f) : FVector2f(0.f, FMath::Sign(Y));
		const float Lit = .62f - .30f * Face.X - .42f * Face.Y;
		const FVector3f Ink(6, 5, 6);
		FVector3f Color = Body * ((1.18f - .0135f * (Y + 32.f)) * FMath::Lerp(.62f, 1.f, FMath::SmoothStep(3.f, 9.f, Distance)) + .10f * Grain);
		if (Distance < .8f || (Distance > 2.5f && Distance < 3.4f))
		{
			Color = Ink;
		}
		else if (Distance <= 2.5f)
		{
			Color = Rim * (Lit + .10f * Grain);
		}
		else if (Distance < 4.5f)
		{
			// 안쪽 단: 위에서 오는 빛이 아랫단에 걸린다.
			Color = Color * (Face.Y < -.5f ? .7f : 1.f) + Rim * (Face.Y > .5f ? .20f : .05f);
		}
		const float Stud = FMath::Abs(U - 25.6f) + FMath::Abs(V - 25.6f);
		if (Stud < 2.6f)
		{
			Color = Stud > 1.8f ? Ink : Rim * (Y < 0.f ? 1.15f : .72f);
		}
		const auto Byte = [](float Value) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Value), 0, 255)); };
		return FColor(Byte(Color.X), Byte(Color.Y), Byte(Color.Z), 245);
	}

	// 유리관에 찬 액체. 위에서 받은 빛이 좁은 띠로 맺히고 속은 짙으며, 바닥에는 되비친 빛이 돈다. 오른쪽 끝(16)은 늘어나지 않는 밝은 앞면이다.
	FColor GaugeSample(float X, float Y, const FVector3f& Deep, const FVector3f& Body, const FVector3f& Hot)
	{
		const float V = (Y + 32.f) / 64.f;
		const auto Band = [V](float At, float Width) { return FMath::Exp(-FMath::Square((V - At) / Width)); };
		FVector3f Color = FMath::Lerp(Body, Deep, FMath::SmoothStep(.26f, .74f, V));
		Color = FMath::Lerp(Color, Hot, .78f * Band(.19f, .10f) + .20f * Band(.93f, .10f));
		Color *= FMath::Lerp(.42f, 1.f, FMath::SmoothStep(0.f, .10f, V)) * FMath::Lerp(.62f, 1.f, FMath::SmoothStep(-32.f, -24.f, X));
		const float Front = FMath::SmoothStep(16.f, 30.f, X);
		Color = FMath::Lerp(Color, Hot, Front * Front * .86f * FMath::Lerp(.55f, 1.f, Band(.42f, .40f)));
		const auto Byte = [](float Value) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Value), 0, 255)); };
		return FColor(Byte(Color.X), Byte(Color.Y), Byte(Color.Z));
	}

	template <typename FSample>
	TArray<FColor> Bake(int32 Side, FSample Sample)
	{
		TArray<FColor> Pixels;
		Pixels.Reserve(Side * Side);
		FRandomStream Pattern(47013);
		const float Step = 64.f / Side;
		for (int32 Y = 0; Y < Side; ++Y)
		{
			for (int32 X = 0; X < Side; ++X)
			{
				Pixels.Add(Sample((X + .5f) * Step - 32.f, (Y + .5f) * Step - 32.f, Pattern.FRand() - .5f));
			}
		}
		return Pixels;
	}
}

UTexture2D* BakeItemRecess()
{
	return SaveArt(TEXT("T_ItemRecess"), 128, Bake(128, RecessSample));
}

bool BakePlates()
{
	// 9분할의 여백은 그림의 픽셀 수로 정해진다. 화면에서 쓸 크기(40, 귀 16)대로 구워야 귀가 늘어나지 않는다.
	constexpr int32 Side = 40;
	constexpr int32 Fine = 4;
	const auto Plate = [](const TCHAR* Name, const FVector3f& Body, const FVector3f& Rim)
	{
		// 귀 안쪽은 1:1로 두고 가운데(8)만 판의 나머지(32)를 접어 담는다.
		const auto Fold = [](float T) { const float A = FMath::Abs(T) * Side / 64.f; return FMath::Sign(T) * (A < 4.f ? A * 4.f : A + 12.f); };
		const TArray<FColor> Wide = Bake(Side * Fine, [&](float X, float Y, float Grain) { return PlateSample(Fold(X), Fold(Y), Grain * .5f, Body, Rim); });
		TArray<FColor> Pixels;
		for (int32 Index = 0; Index < Side * Side; ++Index)
		{
			FVector4f Sum(0.f, 0.f, 0.f, 0.f);
			for (int32 Sub = 0; Sub < Fine * Fine; ++Sub)
			{
				const FColor& C = Wide[(Index / Side * Fine + Sub / Fine) * Side * Fine + Index % Side * Fine + Sub % Fine];
				Sum += FVector4f(C.R * C.A, C.G * C.A, C.B * C.A, C.A);
			}
			const float A = FMath::Max(Sum.W, 1.f);
			Pixels.Add(FColor(FMath::RoundToInt(Sum.X / A), FMath::RoundToInt(Sum.Y / A), FMath::RoundToInt(Sum.Z / A), FMath::RoundToInt(Sum.W / (Fine * Fine))));
		}
		return SaveArt(Name, Side, Pixels) != nullptr;
	};
	return Plate(TEXT("T_PlateIron"), FVector3f(50, 47, 47), FVector3f(196, 154, 96))
		&& Plate(TEXT("T_PlateGold"), FVector3f(146, 98, 42), FVector3f(255, 220, 146))
		&& Plate(TEXT("T_PlateBlood"), FVector3f(92, 34, 30), FVector3f(222, 118, 88));
}

bool BakeGauges()
{
	const auto Gauge = [](const TCHAR* Name, const FVector3f& Deep, const FVector3f& Body, const FVector3f& Hot)
	{
		return SaveArt(Name, 64, Bake(64, [&](float X, float Y, float) { return GaugeSample(X, Y, Deep, Body, Hot); })) != nullptr;
	};
	return Gauge(TEXT("T_GaugeHp"), FVector3f(92, 4, 12), FVector3f(206, 24, 22), FVector3f(255, 176, 138))
		&& Gauge(TEXT("T_GaugeMp"), FVector3f(8, 30, 104), FVector3f(28, 98, 220), FVector3f(168, 222, 255))
		&& Gauge(TEXT("T_GaugeCast"), FVector3f(112, 52, 6), FVector3f(226, 142, 32), FVector3f(255, 240, 188))
		&& Gauge(TEXT("T_GaugeExp"), FVector3f(38, 72, 10), FVector3f(116, 176, 38), FVector3f(232, 255, 170));
}
