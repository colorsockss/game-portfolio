#pragma once

#include "CoreMinimal.h"

/** 동행 개체의 표시 위치만 조정한다. 이동 좌표와 줍기·전투 판정에는 쓰지 않는다. */
namespace MmoCompanionPlacement
{
	/** 소환이 발동하고 빛의 틈이 벌어지기까지(초). 그때까지 소환수의 몸을 감춘다. */
	inline constexpr double RevealSeconds = .22;
	/** 틈이 벌어진 뒤 제 크기를 찾는 시간(초)과, 달아오른 몸이 제 색으로 식는 시간(초). */
	inline constexpr double SettleSeconds = .28;
	inline constexpr double CoolSeconds = .4;

	/** 소환수가 틈에서 나오는 크기. 작게 나타나 제 크기를 살짝 넘었다가 돌아온다. */
	inline float Swell(double Age)
	{
		const float Left = 1.f - static_cast<float>(FMath::Clamp((Age - RevealSeconds) / SettleSeconds, 0., 1.));
		return FMath::Lerp(.5f, 1.f, 1.f - 2.70158f * Left * Left * Left + 1.70158f * Left * Left);
	}

	/** 평소 폭, 좁은 폭 순서로 빈 쪽을 찾는다. 반대로 비킬 때도 겹침이 늘어서는 안 된다. */
	inline float Clearance(float Gap, float Lateral, float Preferred, TFunctionRef<bool(float)> CanPlace)
	{
		if (Gap > 0.f)
		{
			for (const float Size : { Gap, Gap * .68f })
			{
				for (const float Shift : { Preferred * Size, -Preferred * Size })
				{
					if (FMath::Abs(Lateral + Shift) > FMath::Abs(Lateral) && CanPlace(Shift))
					{
						return Shift;
					}
				}
			}
		}
		return 0.f;
	}

	/** 정령은 화면 가로 방향으로 주인의 윤곽과 겹치는 만큼 벌린다. */
	inline float Slide(const FVector& Delta, const FVector& Right, TOptional<float> Previous, float Seconds,
		TFunctionRef<bool(float)> CanPlace)
	{
		const float Lateral = FVector::DotProduct(Delta, Right);
		const float Depth = FMath::Abs(Delta.X * Right.Y - Delta.Y * Right.X);
		const float Span = 108.f * (1.f - FMath::SmoothStep(24.f, 118.f, Depth));
		const float Sign = FMath::Abs(Lateral) < 12.f ? (Previous.Get(0.f) < 0.f ? -1.f : 1.f) : FMath::Sign(Lateral);
		const float Target = Clearance(Span - FMath::Abs(Lateral), Lateral, Sign, CanPlace);
		const float Result = FMath::FInterpConstantTo(Previous.Get(Target), Target, Seconds, 640.f);
		// 이탈 중에도 장애물 반대편으로 튀지 않게 중간점까지 확인한다.
		return Result == 0.f || Result == Target || CanPlace(Result) ? Result : Target;
	}

	/** 펫은 주인의 진행 방향에 있는 주민에게 접근하기 전부터 옆으로 비킨다. */
	inline FVector Detour(const FVector& Point, const FVector& Right, TConstArrayView<FVector> People,
		float Radius, const FVector& Previous, float Seconds, TFunctionRef<bool(const FVector&)> CanPlace)
	{
		// 경로에 가장 깊이 들어온 주민을 기준으로 한다.
		float Gap = 0.f;
		float Side = 0.f;
		for (const FVector& Person : People)
		{
			const FVector Offset = Point - Person;
			const float Across = FVector::DotProduct(Offset, Right);
			const float Along = Offset.X * Right.Y - Offset.Y * Right.X;
			// 이미 비키던 펫은 주민 머리 위 이름표를 지날 때까지 복귀를 조금 늦춘다.
			const float Depth = FMath::Abs(Along) - (Along > 0.f && !Previous.IsZero() ? 145.f : 0.f);
			if (Depth >= 270.f || FMath::Abs(Across) >= Radius)
			{
				continue;
			}
			const float Span = Radius * (1.f - FMath::SmoothStep(35.f, 270.f, Depth));
			if (Span - FMath::Abs(Across) > Gap)
			{
				Gap = Span - FMath::Abs(Across);
				Side = Across;
			}
		}

		// 중심 부근에서는 비키던 쪽을 지킨다. 방향을 바꿔도 지난 이동량을 월드 기준으로 이어 간다.
		const float Prior = FVector::DotProduct(Previous, Right);
		const float Sign = FMath::Abs(Side) < 16.f && FMath::Abs(Prior) > 2.f ? FMath::Sign(Prior) : Side < 0.f ? -1.f : 1.f;
		const FVector Goal = Right * Clearance(Gap, Side, Sign, [&](float Shift) { return CanPlace(Right * Shift); });
		const FVector Result = FMath::VInterpConstantTo(Previous, Goal, Seconds, 470.f);
		return Result.IsZero() || Result == Goal || CanPlace(Result) ? Result : FVector::ZeroVector;
	}
}

