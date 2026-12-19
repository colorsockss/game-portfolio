#include "UI/MmoMapDrawing.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Misc/Crc.h"
#include "UI/MmoMapStamp.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/Texture2D.h"
#include "Game/MmoTerrain.h"

namespace
{
	/** 클라이언트의 표현 표: 구역 번호 → 색(0 구역 없음, 1 마을, 2–4 사냥터, 5 채집지, 6 성좌궁, 7–15 전투 지역). 막힌 칸은 어둡다. */
	FColor ColorOf(uint8 Pixel)
	{
		static const FColor Zones[] = {
			FColor(60, 64, 54), FColor(77, 65, 54), FColor(70, 85, 62), FColor(53, 79, 76), FColor(66, 72, 55), FColor(102, 98, 57), FColor(45, 67, 140),
			FColor(117, 158, 65), FColor(23, 89, 72), FColor(179, 91, 42), FColor(27, 142, 159), FColor(169, 95, 125),
			FColor(99, 58, 132), FColor(146, 184, 213), FColor(187, 146, 51), FColor(104, 55, 39),
		};
		if (Pixel == MmoWorld::FMapView::Blocked)
		{
			return FColor(24, 22, 23);
		}
		return Pixel < UE_ARRAY_COUNT(Zones) ? Zones[Pixel] : Zones[0];
	}

	/** 파티원의 점 색(42). */
	const FLinearColor MemberColor(0.3f, 0.95f, 0.45f);
	/** 나와 있는 보스의 점 색(43). */
	const FLinearColor BossColor(1.0f, 0.2f, 0.6f);
	/** 퀘스트 목표의 색(50). */
	const FLinearColor GoalColor(1.0f, 0.9f, 0.2f);

	/** NPC 역할의 점 색. */
	FLinearColor DotColor(int32 Role)
	{
		return Role == portfolio::mmo::data::NPC_ROLE_GUARD ? FLinearColor(0.9f, 0.3f, 0.25f) : FLinearColor(0.35f, 0.6f, 1.0f);
	}
}

UTexture2D* MmoMapDrawing::MakeTexture(UObject* Outer, const MmoWorld::FFieldMap& Field)
{
	const std::vector<uint8_t> Pixels = MmoWorld::FMapView::Pixels(Field);
	if (UTexture2D* Chart = LoadObject<UTexture2D>(nullptr, UMmoMapStamp::Path, nullptr, LOAD_NoWarn))
	{
		const auto* Stamp = Cast<UMmoMapStamp>(Chart->GetAssetUserDataOfClass(UMmoMapStamp::StaticClass()));
		if (Stamp && Stamp->GridCrc == FCrc::MemCrc32(Pixels.data(), static_cast<int32>(Pixels.size())))
		{
			return Chart;
		}
	}
	UE_LOG(LogTemp, Warning, TEXT("Field chart missing or outdated. Using live grid. Run MmoBuildMap -ChartOnly."));
	const int32 Size = Field.GridSize();
	const TConstArrayView<int8> Relief = AMmoTerrain::GetMapRelief();
	UTexture2D* Texture = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
	Texture->Filter = TF_Nearest;
	Texture->AddressX = TA_Clamp;
	Texture->AddressY = TA_Clamp;
	Texture->SRGB = true;
	FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
	FColor* Data = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Index = 0; Index < Size * Size; ++Index)
	{
		// 통행 정보는 그대로 두고 장애물 윤곽에 북서쪽 빛과 남동쪽 그늘을 준다.
		const int32 X = Index % Size;
		const int32 Y = Index / Size;
		const auto Blocked = [&](int32 U, int32 V)
		{
			return U >= 0 && U < Size && V >= 0 && V < Size && Pixels[V * Size + U] == MmoWorld::FMapView::Blocked;
		};
		FColor Color = ColorOf(Pixels[Index]);
		if (Pixels[Index] != MmoWorld::FMapView::Blocked)
		{
			const bool bRim = Blocked(X + 1, Y) || Blocked(X, Y + 1);
			const bool bShade = Blocked(X - 1, Y) || Blocked(X, Y - 1);
			const int32 Grain = static_cast<int32>((static_cast<uint32>(Index) * 2654435761u) >> 29) - 4;
			const int32 Land = Relief.Num() == Size * Size ? Relief[Index] : 0;
			const int32 Light = (bRim ? 29 : bShade ? -17 : 0) + Grain + Land;
			Color.R = FMath::Clamp(int32(Color.R) + Light, 0, 255);
			Color.G = FMath::Clamp(int32(Color.G) + Light, 0, 255);
			Color.B = FMath::Clamp(int32(Color.B) + Light, 0, 255);
		}
		Data[Index] = Color;
	}
	Mip.BulkData.Unlock();
	Texture->UpdateResource();
	return Texture;
}

void MmoMapDrawing::PlaceDots(UCanvasPanel& Canvas, TArray<TObjectPtr<UBorder>>& Pool, const std::vector<MmoWorld::FMapPoint>& Points, double MinU, double MinV, double Span, float Size)
{
	using EKind = MmoWorld::FMapPoint::EKind;
	const FLinearColor Ink(0.015f, 0.009f, 0.006f);
	int32 Used = 0;
	for (const MmoWorld::FMapPoint& Point : Points)
	{
		const double X = (Point.U - MinU) / Span;
		const double Y = (Point.V - MinV) / Span;
		if (Point.Kind == MmoWorld::FMapPoint::EKind::Self || X < 0 || X > 1 || Y < 0 || Y > 1)
		{
			continue;
		}
		if (Used == Pool.Num())
		{
			UBorder* Dot = NewObject<UBorder>(&Canvas);
			Dot->SetVisibility(ESlateVisibility::HitTestInvisible);
			UCanvasPanelSlot* Slot = Canvas.AddChildToCanvas(Dot);
			Slot->SetAlignment(FVector2D(0.5, 0.5));
			Pool.Add(Dot);
		}
		UBorder* Dot = Pool[Used++];
		const bool bBoss = Point.Kind == EKind::Boss;
		const bool bGoal = Point.Kind == EKind::Goal;
		const bool bMember = Point.Kind == EKind::Member;
		const float Diameter = (bGoal || bBoss ? 13.0f : bMember ? 11.0f : 8.0f) * (Span < 1 ? 0.8f : 1.0f);
		const FLinearColor Tint = bGoal ? GoalColor : bBoss ? BossColor : bMember ? MemberColor : DotColor(Point.Role);
		Dot->SetBrush(FSlateRoundedBoxBrush(Tint, bGoal ? 1.0f : Diameter * 0.5f, Ink, bGoal || bBoss ? 2.0f : 1.0f));
		Dot->SetRenderTransformAngle(bGoal ? 45.0f : 0.0f);
		Dot->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* Slot = CastChecked<UCanvasPanelSlot>(Dot->Slot);
		Slot->SetSize(FVector2D(Diameter, Diameter));
		Slot->SetZOrder(bGoal ? 4 : bBoss ? 3 : bMember ? 2 : 1);
		Slot->SetPosition(FVector2D(X * Size, Y * Size));
	}
	for (int32 Index = Used; Index < Pool.Num(); ++Index)
	{
		Pool[Index]->SetVisibility(ESlateVisibility::Collapsed);
	}
}
