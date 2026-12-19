#include "MmoMapChart.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Game/MmoFieldLayout.h"
#include "Misc/Crc.h"
#include "Misc/PackageName.h"
#include "UI/MmoMapStamp.h"
#include "UObject/SavePackage.h"

namespace
{
	// 미니맵은 60 m를 180 px에 보여 준다. 지도용 원화는 1 m당 2 px로 저장한다.
	constexpr int32 Samples = 2;
	struct FSource
	{
		TArray64<uint8> Pixels;
		int32 Width = 0;
		int32 Height = 0;

		bool Read(const FString& Path)
		{
			UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path);
			if (!Texture || Texture->Source.GetFormat() != TSF_BGRA8 || !Texture->Source.GetMipData(Pixels, 0))
			{
				UE_LOG(LogTemp, Error, TEXT("Expected a BGRA8 map source at %s"), *Path);
				return false;
			}
			Width = Texture->Source.GetSizeX();
			Height = Texture->Source.GetSizeY();
			return Width > 0 && Height > 0 && Pixels.Num() == int64(Width) * Height * 4;
		}

		FColor Sample(double U, double V) const
		{
			const int32 X = FMath::Clamp(FMath::FloorToInt(U * Width), 0, Width - 1);
			const int32 Y = FMath::Clamp(FMath::FloorToInt(V * Height), 0, Height - 1);
			const uint8* BGRA = Pixels.GetData() + (Y * Width + X) * 4;
			return FColor(BGRA[2], BGRA[1], BGRA[0], BGRA[3]);
		}
	};

	FColor Pigment(int32 R, int32 G, int32 B, int32 Delta = 0)
	{
		const auto Channel = [Delta](int32 C) { return static_cast<uint8>(FMath::Clamp(C + Delta, 0, 255)); };
		return FColor(Channel(R), Channel(G), Channel(B));
	}

	FColor Mix(FColor A, FColor B, int32 Amount)
	{
		const int32 Weight = FMath::Clamp(Amount, 0, 255);
		const auto Blend = [Weight](int32 X, int32 Y) { return (X * (255 - Weight) + Y * Weight) / 255; };
		return FColor(Blend(A.R, B.R), Blend(A.G, B.G), Blend(A.B, B.B));
	}

	bool BattleGround(TArray<FColor>& Land, const FMmoFieldLayout& Layout, const FMmoFieldLayout::FZone& Zone)
	{
		const FString Base = FString::Printf(TEXT("/Game/Environment/Battles/Battle%02d/"), Zone.Battle);
		FSource Paint, Packed;
		if (!Paint.Read(Base + TEXT("BaseColor.BaseColor")) || !Packed.Read(Base + TEXT("ORM.ORM")))
		{
			return false;
		}
		const int32 W = Zone.Rect.Width() * Samples;
		const int32 H = Zone.Rect.Height() * Samples;
		const int32 Left = (Zone.Rect.Min.X - Layout.Min) * Samples;
		const int32 Top = (Layout.Min + Layout.Size - Zone.Rect.Max.Y) * Samples;
		const int32 Side = Layout.Size * Samples;
		if (Left < 0 || Top < 0 || Left + W > Side || Top + H > Side)
		{
			return false;
		}
		for (int32 Y = 0; Y < H; ++Y)
		{
			for (int32 X = 0; X < W; ++X)
			{
				// 4×4 상자 필터로 모래알과 낙엽을 거르고 길, 석판, 물가만 남긴다.
				FIntVector Sum(0, 0, 0);
				int32 Light = 0;
				int32 Depth = 0;
				for (int32 V = 0; V < 4; ++V)
				{
					for (int32 U = 0; U < 4; ++U)
					{
						const double S = (X + (U + .5) / 4.) / W;
						const double T = (Y + (V + .5) / 4.) / H;
						const FColor C = Paint.Sample(S, T);
						const FColor ORM = Packed.Sample(S, T);
						Sum += FIntVector(C.R, C.G, C.B);
						Light += ORM.A;
						Depth += ORM.B;
					}
				}
				const FIntVector RGB = Sum / 16;
				const int32 Luma = (RGB.X * 3 + RGB.Y * 6 + RGB.Z) / 10;
				FColor Color = Pigment(23 + (RGB.X * 5 + Luma * 2) / 10, 27 + (RGB.Y * 5 + Luma * 2) / 10, 24 + (RGB.Z * 5 + Luma * 2) / 10);
				if (Zone.Battle == 4 || Zone.Battle == 6)
				{
					const int32 Shore = Depth / 16 - 128;
					const FColor Water = Zone.Battle == 4 ? FColor(43, 102, 125) : FColor(88, 64, 114);
					Color = Mix(Color, Water, 124 + Shore * 20);
					Color = Mix(Color, FColor(220, 219, 174), 151 - FMath::Abs(Shore) * 17);
				}
				else if (Zone.Battle == 7)
				{
					// 설원의 밝기 채널은 불빛이 아니다. 얼음길과 눈을 시원한 색조로 나눈다.
					const int32 Ice = FMath::Clamp((RGB.Z-RGB.X-22)*4, 0, 255);
					Color = Mix(Color, Mix(FColor(181, 197, 198), FColor(59, 129, 159), Ice), 136);
				}
				else
				{
					Color = Mix(Color, Zone.Battle == 9 ? FColor(241, 121, 41) : FColor(233, 190, 108), Light / 12);
				}
				const int32 Edge = FMath::Min(FMath::Min(X, W-1-X), FMath::Min(Y, H-1-Y));
				FColor& Cell = Land[(Top+Y)*Side + Left+X];
				Cell = Mix(Cell, Color, 55 + Edge * 20);
			}
		}
		return true;
	}

	// 통행이 막힌 사각형의 바깥 한 픽셀은 남겨 둔다. 이동 중인 표식보다 낮은 명도로 그린다.
	enum class ERelief : uint8
	{
		None, Roof, Pine, Tree, Mountain, Gate, Column, Furnace, Orrery, Boat
	};

	ERelief MarkOf(const FString& Mesh)
	{
		if (Mesh == TEXT("mountain") || Mesh == TEXT("SM_BattleOutcrop"))
		{
			return ERelief::Mountain;
		}
		if (Mesh == TEXT("house_small") || Mesh == TEXT("house_large") || Mesh == TEXT("bell_tower") ||
			Mesh == TEXT("SM_BattleWindmill") || Mesh == TEXT("SM_BattleHut") || Mesh == TEXT("SM_BattleHayBarn"))
		{
			return ERelief::Roof;
		}
		if (Mesh == TEXT("SM_BattleFir"))
		{
			return ERelief::Pine;
		}
		if (Mesh == TEXT("SM_BattleElderOak") || Mesh == TEXT("SM_BattleWillow") || Mesh == TEXT("SM_BattleCherry"))
		{
			return ERelief::Tree;
		}
		if (Mesh == TEXT("SM_BattleWolfGate") || Mesh == TEXT("SM_BattleSunGate") || Mesh == TEXT("SM_BattleMinePortal") ||
			Mesh == TEXT("SM_BattleRoseWall") || Mesh == TEXT("SM_BattleGroveShrine"))
		{
			return ERelief::Gate;
		}
		if (Mesh == TEXT("SM_BattleWreck"))
		{
			return ERelief::Boat;
		}
		if (Mesh == TEXT("SM_BattleKing") || Mesh == TEXT("SM_BattleSeraph") || Mesh == TEXT("SM_BattleTideBeacon"))
		{
			return ERelief::Column;
		}
		if (Mesh == TEXT("SM_BattleCrucible"))
		{
			return ERelief::Furnace;
		}
		return Mesh == TEXT("SM_BattleOrrery") || Mesh == TEXT("SM_BattleSmelterWheel") ? ERelief::Orrery : ERelief::None;
	}

	// U,V는 표식 안에서 -1..1이다. 작은 지도에서 알아볼 수 있도록 세부 장식은 생략한다.
	FColor MarkInk(ERelief Mark, int32 Battle, double U, double V, FColor Paper)
	{
		const FColor Dark(33, 29, 26);
		const FColor Rim(166, 135, 85);
		const double X = FMath::Abs(U);
		const double Y = FMath::Abs(V);
		switch (Mark)
		{
		case ERelief::Roof:
		{
			const double Ridge = FMath::Min(1.-Y, (1.-X)*1.4);
			if (Ridge > .77)
			{
				return Rim;
			}
			const bool bSun = 1.-Y < (1.-X)*1.4 ? V < 0 : U < 0;
			return bSun ? FColor(147, 77, 46) : FColor(79, 42, 33);
		}
		case ERelief::Pine:
		{
			// 시점에 따라 회전해도 나무가 옆으로 눕지 않도록 여덟 갈래를 위에서 본다.
			const double Radius = X*X + Y*Y;
			const double Tip = FMath::Min(FMath::Min(X, Y), .7071 * FMath::Abs(X-Y));
			if (Radius + 1.47*Tip > 1.03)
			{
				return Paper;
			}
			const FColor Shadow(30, 71, 73);
			const FColor Snow(156, 186, 191);
			const double Light = .73 - .46*(U+V) - .32*Radius - 1.7*Tip;
			return Mix(Shadow, Snow, FMath::RoundToInt(255*Light));
		}
		case ERelief::Tree:
		{
			const double Canopy = X*X + (V+.16)*(V+.16);
			if (Canopy > .82)
			{
				return X < .16 && V > 0 ? Rim : Paper;
			}
			const FColor Leaves = Battle == 5 ? FColor(184, 108, 127) : Battle == 6 ? FColor(69, 135, 119) : FColor(109, 145, 78);
			return Mix(Leaves, Dark, FMath::Clamp(FMath::RoundToInt(77+U*60+V*80), 0, 162));
		}
		case ERelief::Mountain:
		{
			const double Edge = FMath::Min(FMath::Abs(U+.17)*1.74-.89,FMath::Abs(U-.52)*1.91-.24);
			if (V < Edge || V > .84)
			{
				return Paper;
			}
			const FColor Face = V < -.28 ? FColor(164, 153, 125) : FColor(114, 95, 77);
			return U < -.17 || (U > .23 && U < .5 && V > Edge) ? Face : FColor(60, 49, 43);
		}
		case ERelief::Gate:
		{
			const FColor Wall = Battle == 7 ? FColor(111, 139, 158) : FColor(149, 103, 59);
			if (X < .243 && V > -.48+1.78*X*X)
			{
				return Dark;
			}
			if (X > .58 && V < -.48)
			{
				return Rim;
			}
			if (X > .58)
			{
				return V > .63 ? Mix(Wall, Dark, 101) : Wall;
			}
			return V < -.62 && X > .25 ? Paper : Mix(Wall, Dark, 93);
		}
		case ERelief::Column:
			return Y > .61 ? Rim : X < .63 ? (U < 0 ? FColor(165, 130, 76) : FColor(94, 74, 53)) : Paper;
		case ERelief::Furnace:
		case ERelief::Orrery:
		{
			const double R = X*X + Y*Y;
			if (R > .91)
			{
				return Paper;
			}
			if (R > .49)
			{
				return U+V < 0 ? Rim : FColor(107, 81, 55);
			}
			if (Mark == ERelief::Furnace)
			{
				return R < .28 ? FColor(181, 71, 29) : Dark;
			}
			return X < .13 || Y < .13 ? Rim : Dark;
		}
		case ERelief::Boat:
			return Y < .83-X*X*.79 ? (V < 0 ? Rim : FColor(101, 60, 41)) : Paper;
		default:
			return Paper;
		}
	}

	bool DrawLandmarks(TArray<FColor>& Land, const FMmoFieldLayout& Layout, const TMap<int32, FMmoMapObjectKind>& Kinds,
		TConstArrayView<MmoMapChart::FPlaced> Objects)
	{
		const int32 Side = Layout.Size * Samples;
		int32 Count = 0;
		for (const auto& Item : Objects)
		{
			const FMmoMapObjectKind* Kind = Kinds.Find(Item.Kind);
			if (!Kind)
			{
				UE_LOG(LogTemp, Error, TEXT("Unknown map object type %d"), Item.Kind);
				return false;
			}
			const ERelief Mark = MarkOf(Kind->MeshKey);
			if (!Kind->bBlocks || Mark == ERelief::None)
			{
				continue;
			}
			const FIntPoint Size = AMmoMapObject::Footprint(*Kind, Item.Rotation);
			const int32 W = Size.X * Samples;
			const int32 H = Size.Y * Samples;
			const int32 Left = (Item.X - Layout.Min) * Samples;
			const int32 Top = (Layout.Min + Layout.Size - Item.Z - Size.Y) * Samples;
			if (Left < 0 || Top < 0 || Left+W > Side || Top+H > Side || FMath::Min(W,H) <= 2)
			{
				UE_LOG(LogTemp, Error, TEXT("Invalid chart footprint for %s"), *Kind->MeshKey);
				return false;
			}
			const int32 Battle = Layout.BattleAt(Item.X + Size.X/2, Item.Z + Size.Y/2);
			const bool bTurn = H > W && (Mark == ERelief::Gate || Mark == ERelief::Roof || Mark == ERelief::Boat);
			for (int32 Y = 1; Y < H-1; ++Y)
			{
				for (int32 X = 1; X < W-1; ++X)
				{
					if (Layout.IsOpen(Item.X + X/Samples, Item.Z + Size.Y - 1 - Y/Samples))
					{
						UE_LOG(LogTemp, Error, TEXT("Landmark on open ground: %s"), *Kind->MeshKey);
						return false;
					}
					// 한 변 여덟 픽셀인 수관도 회전한 미니맵에 남도록 굽는 시점에 면적을 평균낸다.
					FColor& C = Land[(Top+Y)*Side+Left+X];
					FIntVector Sum(0, 0, 0);
					for (int32 J = 0; J < 4; ++J)
					{
						for (int32 I = 0; I < 4; ++I)
						{
							const double U = (2.*X + (I+.5)*.5 - W) / (W-2);
							const double V = (2.*Y + (J+.5)*.5 - H) / (H-2);
							const FColor Dye = MarkInk(Mark, Battle, bTurn ? V : U, bTurn ? U : V, C);
							Sum += FIntVector(Dye.R, Dye.G, Dye.B);
						}
					}
					C = Pigment(Sum.X/16, Sum.Y/16, Sum.Z/16);
				}
			}
			++Count;
		}
		UE_LOG(LogTemp, Display, TEXT("Painted %d field landmarks"), Count);
		return true;
	}

}

bool MmoMapChart::Bake(const FMmoFieldLayout& Layout, const TMap<int32, FMmoMapObjectKind>& Kinds, TConstArrayView<FPlaced> Objects)
{
	FSource Mask;
	if (!Mask.Read(TEXT("/Game/Environment/T_GroundMask.T_GroundMask")))
	{
		return false;
	}
	const int32 Side = Layout.Size * Samples;
	TArray<FColor> Land;
	Land.SetNumUninitialized(Side * Side);
	for (int32 Y = 0; Y < Side; ++Y)
	{
		for (int32 X = 0; X < Side; ++X)
		{
			const int32 Code = Layout.MapPixels[(Y / Samples) * Layout.Size + X / Samples];
			const FColor Dye = Mask.Sample((X+.5) / Side, 1. - (Y+.5) / Side);
			FColor Base = Code == 1 ? FColor(111, 86, 60) : Code == 5 ? FColor(126, 113, 68) : FColor(80, 98, 70);
			Base = Mix(Base, FColor(39, 66, 58), Dye.A);
			Base = Mix(Base, FColor(108, 79, 66), Dye.B);
			// 넓은 들판에서는 잔풀 명암을 누르고 길과 수림의 윤곽을 남긴다.
			if (Code != 1)
			{
				const float Ridge = FMath::PerlinNoise2D(FVector2D(X / 87., Y / 87.));
				const int32 Fiber = FMath::RoundToInt(15 * Ridge);
				Base = Mix(Base, Pigment(Code == 5 ? 98 : 62, Code == 5 ? 88 : 78, 58, Fiber), 115);
			}
			// 들판의 맨흙 값은 최대 0.74다. 수레길의 높은 값과 따로 다룬다.
			const int32 Dirt = Code == 1 ? Dye.R : Dye.R / 5 + FMath::Max(0, int32(Dye.R) - 177) * 3;
			Base = Mix(Base, FColor(202, 163, 103), Dirt);
			Land[Y*Side+X] = Mix(Base, FColor(155, 128, 92), Dye.G);
		}
	}
	for (const auto& Zone : Layout.Zones)
	{
		if (Zone.Battle && !BattleGround(Land, Layout, Zone))
		{
			return false;
		}
	}

	// 통행 경계 한쪽에 금속 빛을, 반대쪽에는 그늘을 놓는다. 막힌 칸은 채도 낮은 잉크로 채운다.
	const auto Block = [&](int32 X, int32 Y)
	{
		return X < 0 || Y < 0 || X >= Side || Y >= Side ||
			!Layout.IsOpen(Layout.Min + X / Samples, Layout.Min + Layout.Size - 1 - Y / Samples);
	};
	FRandomStream Paper(719);
	for (int32 Y = 0; Y < Side; ++Y)
	{
		for (int32 X = 0; X < Side; ++X)
		{
			FColor& C = Land[Y*Side+X];
			const bool bSolid = Block(X, Y);
			const bool bNorth = Block(X, Y-1) != bSolid || Block(X-1, Y) != bSolid;
			const bool bSouth = Block(X, Y+1) != bSolid || Block(X+1, Y) != bSolid;
			if (bSolid)
			{
				C = bNorth ? FColor(99, 79, 54) : bSouth ? FColor(30, 24, 20) : FColor(43, 39, 34);
			}
			else if (bNorth || bSouth)
			{
				C = bNorth ? Mix(C, FColor(31, 23, 19), 136) : Mix(C, FColor(243, 206, 139), 155);
			}
			else if (Block(X-2,Y-2) || Block(X-3,Y-3))
			{
				C = Mix(C, FColor(27, 25, 24), 70);
			}
			const int32 Hatch = bSolid && (X + Y) % 5 == 0 ? 11 : 0;
			C = Pigment(C.R, C.G, C.B, Paper.RandRange(-5, 5) + Hatch);
		}
	}

	if (!DrawLandmarks(Land, Layout, Kinds, Objects))
	{
		return false;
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
	Chart->CompressionSettings = TC_EditorIcon;
	Chart->MipGenSettings = TMGS_NoMipmaps;
	Chart->Filter = TF_Bilinear;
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
