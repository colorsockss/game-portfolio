#pragma once

#include "CoreMinimal.h"

namespace MmoPlayerCover
{
	/** 화면 높이 단위로 바꿔 해상도와 화면비가 달라도 같은 픽셀을 가리킨다. */
	inline TOptional<FVector2f> ScreenOffset(FVector2D Pixel, int32 Width, int32 Height)
	{
		if (Width <= 0 || Height <= 0 || Pixel.ContainsNaN() ||
			Pixel.X < 0. || Pixel.Y < 0. || Pixel.X > Width || Pixel.Y > Height)
		{
			return {};
		}
		return FVector2f((Pixel - FVector2D(Width, Height) * .5) / Height);
	}

	/** 통행 상자의 모서리만 스친 경우 원형 기둥까지 사라지지 않게 한다. */
	inline bool ColumnBetween(const FVector& Chest, const FVector& Eye, const FVector& Center, double Radius)
	{
		const FVector2D From(Chest);
		const FVector2D Ray = FVector2D(Eye) - From;
		const FVector2D Delta = FVector2D(Center) - From;
		const double Depth = FMath::Clamp(FVector2D::DotProduct(Delta, Ray) / FMath::Max(1., Ray.SizeSquared()), 0., 1.);
		return (Delta - Ray * Depth).SizeSquared() <= Radius * Radius;
	}

	/** 가지나 가판대 천막이 캐릭터의 흉부와 카메라 사이를 통과하는지 본다. */
	inline bool CrownBetween(const FVector& Chest, const FVector& Eye, const FBox& Crown)
	{
		const FVector Ray = Eye - Chest;
		if (!Crown.IsValid || FVector::DotProduct(Crown.GetCenter() - Chest, Ray.GetSafeNormal2D()) <= 20.)
		{
			return false;
		}
		return FMath::LineBoxIntersection(Crown.ExpandBy(32.), Chest, Eye, Ray);
	}

	/** 가까운 몬스터의 실제 메시 범위가 렌즈와 내 몸 사이를 지나는가. 깊이 비교 전의 싼 후보 검사다. */
	inline bool MayCover(const FVector& Body, const FVector& Eye, const FBox& Bounds)
	{
		if (!Bounds.IsValid || Bounds.ComputeSquaredDistanceToPoint(Body) > FMath::Square(680.)
			|| FVector::DistSquared(Body, Eye) < FMath::Square(100.))
		{
			return false;
		}
		// 카메라가 내려다보는 방향을 따라 어깨부터 발목까지의 폭을 남긴다.
		// 실제 표시는 깊이를 다시 비교하므로 빈 상자 안의 픽셀은 밝아지지 않는다.
		const FBox Area = Bounds.ExpandBy(FVector(38., 38., 76.));
		return FMath::LineBoxIntersection(Area, Body, Eye, Eye - Body);
	}
}
