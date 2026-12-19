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
}

UTexture2D* BakeItemRecess()
{
	constexpr int32 Side = 128;
	TArray<FColor> Pixels;
	Pixels.Reserve(Side * Side);
	FRandomStream Pattern(47013);
	for (int32 Y = 0; Y < Side; ++Y)
	{
		for (int32 X = 0; X < Side; ++X)
		{
			Pixels.Add(RecessSample((X + .5f) * .5f - 32.f, (Y + .5f) * .5f - 32.f, Pattern.FRand() - .5f));
		}
	}
	const FString Path = TEXT("/Game/UI/Art/T_ItemRecess");
	UPackage* Package = CreatePackage(*Path);
	Package->FullyLoad();
	UTexture2D* Texture = FindObject<UTexture2D>(Package, TEXT("T_ItemRecess"));
	if (!Texture)
	{
		Texture = NewObject<UTexture2D>(Package, TEXT("T_ItemRecess"), RF_Public | RF_Standalone);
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

