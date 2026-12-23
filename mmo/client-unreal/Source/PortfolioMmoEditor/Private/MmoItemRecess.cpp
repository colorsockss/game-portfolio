#include "MmoItemRecess.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "UObject/SavePackage.h"

namespace
{
	/** 둥근 귀(반지름 Radius)를 가진 한 변 64의 판에서 가장자리까지의 거리. 밖이면 음수다. */
	float Inside(float X, float Y, float Radius)
	{
		const FVector2f Q(FMath::Abs(X) - 32.f + Radius, FMath::Abs(Y) - 32.f + Radius);
		return Radius - FVector2f(FMath::Max(Q.X, 0.f), FMath::Max(Q.Y, 0.f)).Size() - FMath::Min(FMath::Max(Q.X, Q.Y), 0.f);
	}

	// 아이템 칸의 명암. 등급의 색을 곱해 쓰므로 무채색이고, 아래로 갈수록 밝아져 등급의 색이 물건 아래에서 올라온다.
	FColor TileSample(float X, float Y, float)
	{
		const float Distance = Inside(X, Y, 3.f);
		const float Drop = FMath::Square((Y + 32.f) / 64.f);
		const float Light = Distance < 1.5f ? FMath::Lerp(150.f, 226.f, Drop) : Distance < 3.f ? 26.f : FMath::Lerp(62.f, 158.f, Drop) - 16.f * FMath::Square(X / 32.f);
		const uint8 Value = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Light), 0, 255));
		return FColor(Value, Value, Value);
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

	// 버튼의 판: 위에서 아래로 어두워지는 면과 가는 테두리. 네 귀(16)는 늘어나지 않고 가운데만 늘어난다.
	FColor PlateSample(float X, float Y, const FVector3f& Top, const FVector3f& Bottom, const FVector3f& Rim)
	{
		const float Distance = Inside(X, Y, 3.f);
		if (Distance < 0.f)
		{
			return FColor(0, 0, 0, 0);
		}
		const float Drop = (Y + 32.f) / 64.f;
		const FVector3f Face = FMath::Lerp(Top, Bottom, Drop);
		const FVector3f Color = Distance < 1.4f ? Rim * FMath::Lerp(1.f, .72f, Drop) : Distance < 2.6f && Y < -28.f ? FMath::Lerp(Face, Rim, .3f) : Face;
		const auto Byte = [](float Value) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Value), 0, 255)); };
		return FColor(Byte(Color.X), Byte(Color.Y), Byte(Color.Z), 245);
	}

	// 바에 찬 액체. 위가 조금 밝고 속은 짙다. 오른쪽 끝(16)은 늘어나지 않는 밝은 앞면이다.
	FColor GaugeSample(float X, float Y, const FVector3f& Deep, const FVector3f& Body, const FVector3f& Hot)
	{
		const float V = (Y + 32.f) / 64.f;
		const auto Band = [V](float At, float Width) { return FMath::Exp(-FMath::Square((V - At) / Width)); };
		FVector3f Color = FMath::Lerp(Body, Deep, FMath::SmoothStep(.26f, .74f, V));
		Color = FMath::Lerp(Color, Hot, .30f * Band(.16f, .12f));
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

UTexture2D* BakeItemTile()
{
	return SaveArt(TEXT("T_ItemTile"), 128, Bake(128, TileSample));
}

bool BakePlates()
{
	// 9분할의 여백은 그림의 픽셀 수로 정해진다. 화면에서 쓸 크기(40, 귀 16)대로 구워야 귀가 늘어나지 않는다.
	constexpr int32 Side = 40;
	constexpr int32 Fine = 4;
	const auto Plate = [](const TCHAR* Name, const FVector3f& Top, const FVector3f& Bottom, const FVector3f& Rim)
	{
		// 귀 안쪽은 1:1로 두고 가운데(8)만 판의 나머지(32)를 접어 담는다.
		const auto Fold = [](float T) { const float A = FMath::Abs(T) * Side / 64.f; return FMath::Sign(T) * (A < 4.f ? A * 4.f : A + 12.f); };
		const TArray<FColor> Wide = Bake(Side * Fine, [&](float X, float Y, float) { return PlateSample(Fold(X), Fold(Y), Top, Bottom, Rim); });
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
	// 고른 탭: 아래의 금빛 선에서 빛이 올라온다. 늘려 쓰므로 가로로는 고르다.
	const auto TabSample = [](float, float Y, float)
	{
		return Y > 28.f ? FColor(236, 196, 124, 255) : FColor(206, 146, 70, static_cast<uint8>(110.f * FMath::Square(FMath::Clamp((Y + 24.f) / 52.f, 0.f, 1.f))));
	};
	// 터치 조이스틱의 손잡이: 메뉴 기호와 같은 뼈색의 옅은 원판과 밝은 테.
	const auto ThumbSample = [](float X, float Y, float)
	{
		const float Radius = FVector2f(X, Y).Size();
		const float Rim = FMath::Clamp(1.f - FMath::Abs(Radius - 29.f) / 1.6f, 0.f, 1.f);
		const float Face = FMath::Clamp(30.f - Radius, 0.f, 1.f) * FMath::Lerp(.34f, .62f, FMath::Clamp((24.f - Y) / 56.f, 0.f, 1.f));
		return FColor(238, 230, 212, static_cast<uint8>(255.f * FMath::Max(Face, Rim * .95f)));
	};
	return SaveArt(TEXT("T_JoystickThumb"), 128, Bake(128, ThumbSample)) && SaveArt(TEXT("T_TabOn"), 64, Bake(64, TabSample)) && Plate(TEXT("T_PlateIron"), FVector3f(46, 47, 52), FVector3f(30, 31, 35), FVector3f(104, 97, 84))
		&& Plate(TEXT("T_PlateGold"), FVector3f(164, 126, 70), FVector3f(98, 68, 32), FVector3f(224, 188, 122))
		&& Plate(TEXT("T_PlateBlood"), FVector3f(100, 32, 28), FVector3f(56, 18, 17), FVector3f(172, 82, 66));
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
