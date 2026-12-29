#include "MmoItemRecess.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Game/MmoFieldLayout.h"
#include "UI/MmoMapStamp.h"
#include "UObject/SavePackage.h"

namespace
{
	/** 둥근 귀(반지름 Radius)를 가진 한 변 64의 판에서 가장자리까지의 거리. 밖이면 음수다. */
	float Inside(float X, float Y, float Radius)
	{
		const FVector2f Q(FMath::Abs(X) - 32.f + Radius, FMath::Abs(Y) - 32.f + Radius);
		return Radius - FVector2f(FMath::Max(Q.X, 0.f), FMath::Max(Q.Y, 0.f)).Size() - FMath::Min(FMath::Max(Q.X, Q.Y), 0.f);
	}

	// 아이템 칸의 명암. 등급의 색을 곱해 쓰므로 무채색이다. 등급의 색은 테두리와 아래쪽 빛에만 두고 속은 어둡게 해 물건이 바탕에 묻히지 않는다.
	FColor TileSample(float X, float Y, float)
	{
		const float Distance = Inside(X, Y, 3.f);
		const float Glow = FMath::Exp(-(FMath::Square(X / 25.f) + FMath::Square((Y - 20.f) / 24.f)));
		const float Light = Distance < 1.5f ? FMath::Lerp(236.f, 150.f, (Y + 32.f) / 64.f) : Distance < 2.6f ? 22.f : FMath::Lerp(40.f, 148.f, Glow);
		const uint8 Value = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Light), 0, 255));
		return FColor(Value, Value, Value);
	}

	/** 구운 그림을 /Game/UI/Art/<Name>에 저장한다. */
	UTexture2D* SaveArt(const TCHAR* Name, int32 Side, const TArray<FColor>& Pixels, TextureCompressionSettings Compression = TC_EditorIcon)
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
		Texture->CompressionSettings = Compression;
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

bool BakeRounds()
{
	// 원형 버튼의 유리: 어두운 속, 아래에서 올라오는 빛, 위의 옅은 반사, 가는 두 겹 고리.
	const auto Round = [](const TCHAR* Name, const FVector3f& Deep, const FVector3f& Ember, const FVector3f& Ring, float Opacity)
	{
		const auto Sample = [&](float X, float Y, float)
		{
			const float R = FVector2f(X, Y).Size() / 32.f;
			const auto Line = [R](float At, float Width) { return FMath::Clamp(1.f - FMath::Abs(R - At) / Width, 0.f, 1.f); };
			const float Rise = FMath::Exp(-(FMath::Square(X / 21.f) + FMath::Square((Y - 21.f) / 17.f)));
			const float Shine = .30f * FMath::Exp(-(FMath::Square(X / 17.f) + FMath::Square((Y + 22.f) / 5.f)));
			FVector3f Color = FMath::Lerp(Deep, Ember, Rise) * FMath::Lerp(1.f, .45f, FMath::SmoothStep(.62f, .90f, R)) + FVector3f(255.f, 246.f, 226.f) * Shine;
			const float Rim = FMath::Max(Line(.925f, .045f), .42f * Line(.80f, .022f));
			Color = FMath::Lerp(Color, Ring * FMath::Lerp(1.12f, .62f, (Y + 32.f) / 64.f), Rim);
			// 고리 밖은 옅은 그림자로 풀밭과 떨어진다.
			const float Alpha = R < .95f ? FMath::Max(Opacity, Rim) : .55f * FMath::Clamp((1.f - R) / .05f, 0.f, 1.f);
			const auto Byte = [](float Value) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Value), 0, 255)); };
			return R < .95f ? FColor(Byte(Color.X), Byte(Color.Y), Byte(Color.Z), Byte(255.f * Alpha)) : FColor(0, 0, 0, Byte(255.f * Alpha));
		};
		return SaveArt(Name, 256, Bake(256, Sample)) != nullptr;
	};
	// 등급의 빛이 왼쪽 위에서 오른쪽 아래로 옅어지는 머리띠. 색은 놓는 쪽이 곱한다.
	const auto Band = [](float X, float Y, float)
	{
		const float U = (X + 32.f) / 64.f, V = (Y + 32.f) / 64.f;
		return FColor(255, 255, 255, static_cast<uint8>(255.f * .62f * FMath::Square(1.f - V) * FMath::Lerp(1.f, .22f, U) + (V > .985f ? 60.f : 0.f)));
	};
	return Round(TEXT("T_RoundIron"), FVector3f(17, 18, 22), FVector3f(74, 72, 72), FVector3f(196, 180, 148), .80f)
		&& Round(TEXT("T_RoundEmber"), FVector3f(44, 10, 8), FVector3f(226, 74, 22), FVector3f(255, 206, 128), .90f)
		&& Round(TEXT("T_RoundJade"), FVector3f(6, 40, 32), FVector3f(38, 214, 150), FVector3f(168, 255, 214), .88f)
		&& Round(TEXT("T_RoundFlame"), FVector3f(84, 18, 6), FVector3f(255, 150, 44), FVector3f(255, 236, 176), .94f)
		&& SaveArt(TEXT("T_GradeBand"), 128, Bake(128, Band));
}

bool BakeMapVeil()
{
	const auto Layout = FMmoFieldLayout::Load();
	if (!Layout)
	{
		return false;
	}
	constexpr int32 Side = 1024;
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(Side * Side);
	const auto Noise = [](double E, double N, double Scale) { return FMath::PerlinNoise2D(FVector2D(E, N) / Scale); };
	// 전투 지역마다 항공 사진의 평균색. 그 색이 지역 밖의 땅으로 번져 맵의 테마가 지도에서도 이어진다.
	TArray<FLinearColor> Themes;
	UTexture2D* Chart = LoadObject<UTexture2D>(nullptr, UMmoMapStamp::Path);
	TArray64<uint8> Photo;
	if (!Chart || !Chart->Source.GetMipData(Photo, 0) || Chart->Source.GetFormat() != TSF_BGRA8)
	{
		UE_LOG(LogTemp, Error, TEXT("Could not read the field chart for the map veil."));
		return false;
	}
	const int32 Wide = Chart->Source.GetSizeX();
	const FColor* const Land = reinterpret_cast<const FColor*>(Photo.GetData());
	for (const FMmoFieldLayout::FZone& Zone : Layout->Zones)
	{
		FLinearColor Sum(ForceInitToZero);
		int32 Count = 0;
		for (int32 N = Zone.Rect.Min.Y + 4; Zone.Battle > 0 && N < Zone.Rect.Max.Y - 4; N += 2)
		{
			for (int32 E = Zone.Rect.Min.X + 4; E < Zone.Rect.Max.X - 4; E += 2, ++Count)
			{
				const int32 X = (E - Layout->Min) * Wide / Layout->Size, Y = (Layout->Min + Layout->Size - N) * Wide / Layout->Size;
				Sum += FLinearColor(Land[Y * Wide + X]);
			}
		}
		Themes.Add(Count ? Sum / Count : FLinearColor::Black);
	}
	for (int32 I = 0; I < Pixels.Num(); ++I)
	{
		const double East = Layout->Min + (I % Side + .5) * Layout->Size / Side, North = Layout->Min + Layout->Size - (I / Side + .5) * Layout->Size / Side;
		const double Ragged = 5. * Noise(East, North, 13.) + 2.2 * Noise(East + 70., North, 4.7);
		double Lit = -400., Region = -400.;
		FLinearColor Theme = FLinearColor::Black;
		for (int32 Index = 0; Index < Layout->Zones.Num(); ++Index)
		{
			const FMmoFieldLayout::FZone& Zone = Layout->Zones[Index];
			const FVector2D Half(Zone.Rect.Width() * .5, Zone.Rect.Height() * .5);
			const FVector2D Out = (FVector2D(East, North) - FVector2D(Zone.Rect.Min) - Half).GetAbs() - Half;
			const double Depth = -FMath::Max(Out.X, Out.Y);
			if (Zone.Battle == 0 && Zone.Kind != 1)
			{
				Region = FMath::Max(Region, Depth);
				continue;
			}
			// 모서리를 둥글리고 가장자리를 흔들어, 네모 딱지가 아니라 땅의 한 구역으로 보인다. 마을은 길이 이어지므로 덜 흔든다.
			const double Round = 16.;
			const double Inside = -(FVector2D::Max(Out + FVector2D(Round), FVector2D::ZeroVector).Size() + FMath::Min(FMath::Max(Out.X, Out.Y) + Round, 0.) - Round)
				- 3.5 + Ragged * (Zone.Battle > 0 ? 1. : .4);
			if (Inside > Lit)
			{
				Lit = Inside;
				Theme = Zone.Battle > 0 ? Themes[Index] : FLinearColor(.030f, .036f, .014f);
			}
		}
		// 들판: 먹빛 그늘에 구름 같은 얼룩. 사냥터와 채집지는 조금 밝혀 갈 만한 땅임을 보인다.
		double Shade = .60 - .17 * FMath::SmoothStep(-6., 10., Region) + .16 * Noise(East, North, 63.) + .08 * Noise(East + 40., North, 21.);
		Shade *= 1. - FMath::SmoothStep(-3., 1., Lit);
		// 지역의 색이 밖으로 번진다. 멀수록 그늘에 묻힌다.
		const double Spread = (1. - FMath::SmoothStep(-1., 1., Lit)) * FMath::Exp(-FMath::Square(FMath::Min(Lit, 0.) / 17.)) * (.86 + .5 * Noise(East, North, 9.));
		FLinearColor Color = FMath::Lerp(FLinearColor(.0035f, .0045f, .0065f), Theme * .42f, float(FMath::Clamp(Spread, 0., 1.)));
		Shade = FMath::Max(Shade, .88 * Spread);
		// 필드의 끝은 찢긴 종이처럼 판으로 사라진다.
		const double Border = FMath::Min(FMath::Min(East - Layout->Min, Layout->Min + Layout->Size - East), FMath::Min(North - Layout->Min, Layout->Min + Layout->Size - North));
		const double Torn = 1. - FMath::SmoothStep(2., 20., Border + 7. * Noise(East, North, 17.) + 3. * Noise(East, North, 6.));
		Color = FMath::Lerp(Color, FLinearColor(.0035f, .0045f, .0065f), float(Torn));
		Color.A = float(FMath::Clamp(FMath::Max(Shade, Torn), 0., 1.));
		// 가는 금빛 윤곽 한 줄. 지역 안쪽은 가장자리만 살짝 눌러 윤곽이 뜨게 한다.
		const double Line = FMath::Clamp(1.15 - FMath::Abs(Lit) / .75, 0., 1.) * .85;
		Color.A = FMath::Max(Color.A, float(.42 * FMath::Exp(-FMath::Square(FMath::Max(Lit, 0.) / 4.5)) * (Lit > -1. ? 1. : 0.)));
		Color = FMath::Lerp(Color, FLinearColor(.78f, .58f, .30f, 1.f), float(Line));
		Pixels[I] = Color.ToFColor(true);
	}
	return SaveArt(TEXT("T_MapVeil"), Side, Pixels, TC_BC7) != nullptr;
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
	return SaveArt(TEXT("T_TabOn"), 64, Bake(64, TabSample)) && Plate(TEXT("T_PlateIron"), FVector3f(46, 47, 52), FVector3f(30, 31, 35), FVector3f(104, 97, 84))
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
		&& Gauge(TEXT("T_GaugeExp"), FVector3f(74, 50, 20), FVector3f(190, 146, 74), FVector3f(255, 236, 184));
}
